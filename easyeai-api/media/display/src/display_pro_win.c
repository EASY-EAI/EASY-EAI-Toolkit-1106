#define _GNU_SOURCE
// 主图层多窗口合成
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
#include <rga/RgaApi.h>

#include "display_pro_win.h"

// 将源图像缩放到指定的窗口
static int rga_blit_dmabuf_to_plane_region(Display_dev_t *dev, int buf_idx,
    const display_dmabuf_frame_t *frame, int dst_x, int dst_y, int dst_w, int dst_h)
{
    Plane_t *plane = &dev->primary;

    if (!frame || frame->dmabuf_fd < 0 || frame->width <= 0 || frame->height <= 0) {
        return -EINVAL;
    }
    if (plane->drmBuff[buf_idx].dmabuf_fd < 0) {
        DP_LOG_ERR("主图层缓冲区无效\n");
        return -EIO;
    }

    int pw = (int)plane->width;
    int ph = (int)plane->height;
    if (dst_w <= 0 || dst_h <= 0) {
        return -EINVAL;
    }

    rga_info_t src = {0};
    src.fd = frame->dmabuf_fd;
    src.virAddr = NULL;
    src.mmuFlag = 0;
    src.rotation = frame->rotation;

    {
        int bpp = frame->rga_format == RK_FORMAT_BGR_888 ? 3 : 4;
        int sw = frame->pitch_bytes / bpp;
        rga_set_rect(&src.rect, 0, 0, frame->width, frame->height, sw, frame->height, (int)frame->rga_format);
    }

    rga_info_t dst = {0};
    dst.fd = plane->drmBuff[buf_idx].dmabuf_fd;
    dst.virAddr = NULL;
    dst.mmuFlag = 0;
    dst.rotation = 0;
    int dst_stride_w = pw;
    if (plane->drmBuff[buf_idx].fbStride > 0) {
        dst_stride_w = plane->drmBuff[buf_idx].fbStride / 4;
    }
    rga_set_rect(&dst.rect, dst_x, dst_y, dst_w, dst_h, dst_stride_w, ph, DEFAULT_DISPLAY_FMT);

    if (c_RkRgaBlit(&src, &dst, NULL)) {
        DP_LOG_ERR("RGA绘制窗口失败\n");
        return -EIO;
    }
    return 0;
}

// 复制上一帧，保留未更新的区域
int dp_win_copy_plane_fb(Display_dev_t *dev, int layer, int src_idx, int dst_idx)
{
    if (layer != UILAYER || src_idx < 0 || src_idx >= BUF_COUNT ||
        dst_idx < 0 || dst_idx >= BUF_COUNT || src_idx == dst_idx) {
        return -EINVAL;
    }
    Plane_t *plane = &dev->primary;
    display_dmabuf_frame_t frame = {0};

    frame.dmabuf_fd = plane->drmBuff[src_idx].dmabuf_fd;
    frame.width = plane->width;
    frame.height = plane->height;
    frame.pitch_bytes = plane->drmBuff[src_idx].fbStride;
    frame.rga_format = DEFAULT_DISPLAY_FMT;
    return rga_blit_dmabuf_to_plane_region(dev, dst_idx, &frame, 0, 0, plane->width, plane->height);
}

typedef struct {
    bool used;
    window_t w;
    display_dmabuf_frame_t frame;
    bool has_frame;
    bool pending;      // 已提交，等待合成
    bool dirty_full;   // 整窗待更新
    bool has_rect;
    win_dirty_rect_t dirty_rect;
} DpWinSlot;

static DpWinSlot g_dp_win_uilayer[DISPLAY_WIN_REG_MAX];
static bool g_need_clear = true;

static DpWinSlot *dp_slots_for_layer(int layer)
{
    return layer == UILAYER ? g_dp_win_uilayer : NULL;
}

bool dp_win_need_clear(void)
{
    return g_need_clear;
}

void dp_win_clear_layer(int layer)
{
    for (int i = 0; i < DISPLAY_WIN_REG_MAX; i++) {
        dp_win_remove(layer, i);
    }
}

int dp_win_add(int layer, const window_t *w)
{
    DpWinSlot *arr;

    if (!w) {
        DP_LOG_ERR("窗口为空\n");
        return -EINVAL;
    }
    arr = dp_slots_for_layer(layer);
    if (!arr) {
        DP_LOG_ERR("图层无效：%d\n", layer);
        return -EINVAL;
    }
    for (int i = 0; i < DISPLAY_WIN_REG_MAX; i++) {
        if (!arr[i].used) {
            memset(&arr[i], 0, sizeof(arr[i]));
            arr[i].used = true;
            arr[i].w = *w;
            return i;
        }
    }
    DP_LOG_ERR("窗口数量已达上限：%d\n", DISPLAY_WIN_REG_MAX);
    return -ENOMEM;
}

void dp_win_remove(int layer, int chn)
{
    DpWinSlot *arr = dp_slots_for_layer(layer);
    if (!arr || chn < 0 || chn >= DISPLAY_WIN_REG_MAX) {
        return;
    }
    if (arr[chn].has_frame) {
        close(arr[chn].frame.dmabuf_fd);
    }
    memset(&arr[chn], 0, sizeof(arr[chn]));
    g_need_clear = true;
}

bool dp_win_used(int layer, int chn)
{
    DpWinSlot *arr = dp_slots_for_layer(layer);
    if (!arr || chn < 0 || chn >= DISPLAY_WIN_REG_MAX) {
        return false;
    }
    return arr[chn].used;
}

// 按zpos从低到高排序
int dp_win_list_sorted_by_z(int layer, int *chns, int max_chn, int *out_count)
{
    int tmp[DISPLAY_WIN_REG_MAX];
    int n = 0;
    DpWinSlot *arr = dp_slots_for_layer(layer);

    if (!chns || !out_count || max_chn < 0) {
        DP_LOG_ERR("窗口列表参数无效\n");
        return -EINVAL;
    }
    if (!arr) {
        DP_LOG_ERR("图层无效：%d\n", layer);
        return -EINVAL;
    }

    for (int i = 0; i < DISPLAY_WIN_REG_MAX; i++) {
        if (arr[i].used) {
            if (n >= DISPLAY_WIN_REG_MAX) {
                break;
            }
            tmp[n++] = i;
        }
    }

    for (int a = 0; a < n; a++) {
        for (int b = a + 1; b < n; b++) {
            if (arr[tmp[b]].w.zpos < arr[tmp[a]].w.zpos) {
                int t = tmp[a];
                tmp[a] = tmp[b];
                tmp[b] = t;
            }
        }
    }

    if (max_chn < n) {
        DP_LOG_ERR("需要%d个窗口，当前容量为%d\n", n, max_chn);
        return -ENOSPC;
    }
    for (int i = 0; i < n; i++) {
        chns[i] = tmp[i];
    }
    *out_count = n;
    return 0;
}

int dp_win_commit_frame(int win_chn, int layer, const display_dmabuf_frame_t *frame)
{
    DpWinSlot *arr = dp_slots_for_layer(layer);

    if (!frame || frame->dmabuf_fd < 0 || frame->width <= 0 || frame->height <= 0) {
        DP_LOG_ERR("图像参数无效\n");
        return -EINVAL;
    }
    if (!arr || !dp_win_used(layer, win_chn)) {
        DP_LOG_ERR("窗口%d或图层%d无效\n", win_chn, layer);
        return -EINVAL;
    }

    int bpp;
    if (frame->rga_format == RK_FORMAT_BGR_888) {
        bpp = 3;
    } else if (frame->rga_format == DEFAULT_DISPLAY_FMT) {
        bpp = 4;
    } else {
        return -EINVAL;
    }
    if (frame->pitch_bytes % bpp || frame->pitch_bytes / bpp < frame->width) {
        return -EINVAL;
    }

    // 保留源缓冲区，窗口重叠时需要重绘
    int fd = fcntl(frame->dmabuf_fd, F_DUPFD_CLOEXEC, 3);
    if (fd < 0) {
        return -errno;
    }
    if (arr[win_chn].has_frame) {
        close(arr[win_chn].frame.dmabuf_fd);
    }
    arr[win_chn].frame = *frame;
    arr[win_chn].frame.dmabuf_fd = fd;
    arr[win_chn].has_frame = true;
    arr[win_chn].pending = true;
    return 0;
}

int dp_win_refresh_layer(Display_dev_t *dev, int layer, int dst_buf_idx)
{
    int chns[DISPLAY_WIN_REG_MAX];
    int n = 0;
    DpWinSlot *arr = dp_slots_for_layer(layer);
    bool redraw = g_need_clear;

    int ret = dp_win_list_sorted_by_z(layer, chns, DISPLAY_WIN_REG_MAX, &n);
    if (ret != 0) {
        return ret;
    }

    // 底层窗口更新时，一起重绘上层窗口
    for (int i = 0; i < n; i++) {
        DpWinSlot *s = &arr[chns[i]];
        if (!s->has_frame) {
            continue;
        }
        if (!redraw && !s->pending && !s->dirty_full && !s->has_rect) {
            continue;
        }
        redraw = true;
        ret = rga_blit_dmabuf_to_plane_region(dev, dst_buf_idx, &s->frame,
                s->w.win_x, s->w.win_y, s->w.win_w, s->w.win_h);
        if (ret != 0) {
            return ret;
        }
    }
    return 0;
}

void dp_win_clear_dirty_after_refresh(int layer)
{
    DpWinSlot *arr = dp_slots_for_layer(layer);
    if (!arr) {
        return;
    }
    for (int i = 0; i < DISPLAY_WIN_REG_MAX; i++) {
        if (arr[i].has_frame) {
            arr[i].pending = false;
            wm_clear_dirty(layer, i);
        }
    }
    g_need_clear = false;
}

const window_t *dp_win_get(int layer, int chn)
{
    if (!dp_win_used(layer, chn)) {
        return NULL;
    }
    return &dp_slots_for_layer(layer)[chn].w;
}

// 窗口管理与普通接口共用同一组窗口
static DpWinSlot *slot_get(int layer, int win_chn)
{
    if (!dp_win_used(layer, win_chn)) {
        return NULL;
    }
    return &dp_slots_for_layer(layer)[win_chn];
}

static int imin(int a, int b)
{
    return a < b ? a : b;
}

static int imax(int a, int b)
{
    return a > b ? a : b;
}

static void clip_rect(const win_dirty_rect_t *r, int ww, int wh, win_dirty_rect_t *out)
{
    int x = r->x;
    int y = r->y;
    int w = r->w;
    int h = r->h;

    if (w <= 0 || h <= 0 || ww <= 0 || wh <= 0) {
        out->w = 0;
        out->h = 0;
        return;
    }
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (x >= ww || y >= wh) {
        out->w = 0;
        out->h = 0;
        return;
    }
    w = imin(w, ww - x);
    h = imin(h, wh - y);
    out->x = x;
    out->y = y;
    out->w = w;
    out->h = h;
}

static void dirty_union_rect(DpWinSlot *s, const win_dirty_rect_t *r)
{
    int ww = s->w.win_w;
    int wh = s->w.win_h;
    win_dirty_rect_t c;

    clip_rect(r, ww, wh, &c);
    if (c.w <= 0 || c.h <= 0) {
        return;
    }

    if (!s->has_rect) {
        s->dirty_rect = c;
        s->has_rect = true;
        return;
    }

    int x1 = s->dirty_rect.x;
    int y1 = s->dirty_rect.y;
    int x2 = x1 + s->dirty_rect.w;
    int y2 = y1 + s->dirty_rect.h;
    int rx1 = c.x;
    int ry1 = c.y;
    int rx2 = rx1 + c.w;
    int ry2 = ry1 + c.h;

    int nx1 = imin(x1, rx1);
    int ny1 = imin(y1, ry1);
    int nx2 = imax(x2, rx2);
    int ny2 = imax(y2, ry2);

    s->dirty_rect.x = nx1;
    s->dirty_rect.y = ny1;
    s->dirty_rect.w = nx2 - nx1;
    s->dirty_rect.h = ny2 - ny1;
}

int wm_window_add(int layer, const window_t *desc)
{
    if (!desc) {
        return -EINVAL;
    }
    window_t wcopy = *desc;
    int chn = add_window_to(layer, &wcopy);
    if (chn >= 0) {
        wm_invalidate_full(layer, chn);
    }
    return chn;
}

void wm_window_remove(int layer, int win_chn)
{
    (void)remove_window_from(layer, win_chn);
}

void wm_invalidate_full(int layer, int win_chn)
{
    DpWinSlot *s = slot_get(layer, win_chn);
    if (!s) {
        return;
    }
    s->dirty_full = true;
    s->has_rect = false;
}

void wm_invalidate(int layer, int win_chn, const win_dirty_rect_t *rect)
{
    DpWinSlot *s = slot_get(layer, win_chn);
    if (!s) {
        return;
    }

    if (!rect || rect->w <= 0 || rect->h <= 0) {
        wm_invalidate_full(layer, win_chn);
        return;
    }

    if (s->dirty_full) {
        return;
    }

    dirty_union_rect(s, rect);
}

int wm_is_dirty(int layer, int win_chn)
{
    DpWinSlot *s = slot_get(layer, win_chn);
    if (!s) {
        return 0;
    }
    return (s->dirty_full || s->has_rect) ? 1 : 0;
}

void wm_clear_dirty(int layer, int win_chn)
{
    DpWinSlot *s = slot_get(layer, win_chn);
    if (!s) {
        return;
    }
    s->dirty_full = false;
    s->has_rect = false;
}

int wm_layer_any_dirty(int layer)
{
    DpWinSlot *arr = dp_slots_for_layer(layer);
    if (!arr) {
        return 0;
    }
    for (int i = 0; i < DISPLAY_WIN_REG_MAX; i++) {
        if (!arr[i].used) {
            continue;
        }
        if (arr[i].dirty_full || arr[i].has_rect) {
            return 1;
        }
    }
    return 0;
}

int wm_get_dirty_bounds(int layer, int win_chn, win_dirty_rect_t *out)
{
    DpWinSlot *s = slot_get(layer, win_chn);
    if (!s || !out) {
        DP_LOG_ERR("窗口编号或输出参数无效\n");
        return -EINVAL;
    }

    if (!s->dirty_full && !s->has_rect) {
        return 0;
    }

    if (s->dirty_full) {
        out->x = 0;
        out->y = 0;
        out->w = s->w.win_w;
        out->h = s->w.win_h;
        return 1;
    }

    *out = s->dirty_rect;
    return 1;
}

int wm_uilayer_commit(int win_chn, const display_dmabuf_frame_t *frame)
{
    int ret = uiLayer_commit_pro(win_chn, frame);
    if (ret == 0) {
        wm_clear_dirty(UILAYER, win_chn);
    }
    return ret;
}

int wm_uilayer_commit_if_dirty(int win_chn, const display_dmabuf_frame_t *frame)
{
    if (!slot_get(UILAYER, win_chn) || !frame) {
        return -EINVAL;
    }
    if (!wm_is_dirty(UILAYER, win_chn)) {
        return 1;
    }
    return wm_uilayer_commit(win_chn, frame);
}
