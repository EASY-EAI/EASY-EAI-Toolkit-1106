/**
 *
 * Copyright 2025 by Guangzhou Easy EAI Technologny Co.,Ltd.
 * website: www.easy-eai.com
 *
 * Author: ZJH <zhongjiehao@easy-eai.com>
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * License file for more details.
 *
 */

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/dma-buf.h>

#include "display.h"
#include "display_pro_win.h"
#include "rga_wrapper.h"

static int g_primary_last_commit_idx;
static int g_fullscreen_win = -1;
static Drmbuff_t g_image;
static Display_dev_t gScreen = {0};
static bool g_bDispIsInit = false;

static Display_dev_t *pScreen(void)
{
    if (!g_bDispIsInit)
        return NULL;
    return &gScreen;
}

// 初始化屏幕
int screen_init(void)
{
    if (g_bDispIsInit)
        return 0;

    int ret = display_primary_init();
    if (ret != 0) {
        return ret;
    }
    display_primary_get_size(&gScreen.screenWidth, &gScreen.screenHeight);
    gScreen.screenRefresh = display_primary_get_refresh();
    g_bDispIsInit = true;
    return 0;
}

void screen_exit(void)
{
    if (g_bDispIsInit) {
        uiLayer_release_pro();
        display_primary_uninit();
        g_bDispIsInit = false;
    }
}

int screen_info(int *width, int *height, int *refresh)
{
    Display_dev_t *dev = pScreen();
    if (!dev) {
        return -1;
    }

    if (width) {
        *width = dev->screenWidth;
    }
    if (height) {
        *height = dev->screenHeight;
    }
    if (refresh) {
        *refresh = gScreen.screenRefresh;
    }
    return 0;
}

// 清空背景
static int clear_buffer(Drmbuff_t *b)
{
    struct dma_buf_sync sync = { .flags = DMA_BUF_SYNC_START | DMA_BUF_SYNC_WRITE };
    if (ioctl(b->dmabuf_fd, DMA_BUF_IOCTL_SYNC, &sync) != 0) {
        return -errno;
    }
    memset(b->pFramebuffer, 0, b->fbSize);
    sync.flags = DMA_BUF_SYNC_END | DMA_BUF_SYNC_WRITE;
    if (ioctl(b->dmabuf_fd, DMA_BUF_IOCTL_SYNC, &sync) != 0) {
        return -errno;
    }
    return 0;
}

// 为主图层申请双缓冲
int uiLayer_init_pro(display_t *pDisplay)
{
    Display_dev_t *dev = pScreen();
    if (!dev || !pDisplay || pDisplay->x_off || pDisplay->y_off ||
        pDisplay->width != dev->screenWidth || pDisplay->height != dev->screenHeight) {
        return -EINVAL;
    }
    Plane_t *plane = &dev->primary;
    if (plane->width) {
        return -EBUSY;
    }

    plane->width = pDisplay->width;
    plane->height = pDisplay->height;
    for (int i = 0; i < BUF_COUNT; i++) {
        Drmbuff_t *b = &plane->drmBuff[i];
        b->fbStride = plane->width * 4;
        b->fbSize = (size_t)b->fbStride * plane->height;
        if (alloc_dmabuf(b->fbSize, &b->dmabuf_fd, &b->pFramebuffer) != 0) {
            int ret = -errno;
            uiLayer_release_pro();
            return ret;
        }
    }
    g_primary_last_commit_idx = 0;
    return 0;
}

void uiLayer_release_pro(void)
{
    Display_dev_t *dev = pScreen();
    if (!dev) {
        return;
    }
    dp_win_clear_layer(UILAYER);
    g_fullscreen_win = -1;
    if (g_image.pFramebuffer) {
        munmap(g_image.pFramebuffer, g_image.fbSize);
        close(g_image.dmabuf_fd);
        memset(&g_image, 0, sizeof(g_image));
    }
    for (int i = 0; i < BUF_COUNT; i++) {
        Drmbuff_t *b = &dev->primary.drmBuff[i];
        if (b->pFramebuffer) {
            munmap(b->pFramebuffer, b->fbSize);
            close(b->dmabuf_fd);
        }
    }
    memset(&dev->primary, 0, sizeof(dev->primary));
}

int uiLayer_commit_pro(int win_chn, const display_dmabuf_frame_t *frame)
{
    if (!pScreen()) {
        DP_LOG_ERR("获取屏幕对象失败\n");
        return -EINVAL;
    }
    if (!window_is_used(UILAYER, win_chn) || !frame) {
        return -EINVAL;
    }

    return dp_win_commit_frame(win_chn, UILAYER, frame);
}

int uiLayer_refresh_pro(void)
{
    Display_dev_t *dev = pScreen();
    if (!dev || !dev->primary.width) {
        return -EINVAL;
    }
    Plane_t *plane = &dev->primary;
    int front = g_primary_last_commit_idx;
    int buf_idx = (front + 1) % BUF_COUNT;
    Drmbuff_t *b = &plane->drmBuff[buf_idx];
    int ret;

    // 首次显示或删除窗口后清屏，其余情况保留上一帧
    if (dp_win_need_clear()) {
        ret = clear_buffer(b);
    } else {
        ret = dp_win_copy_plane_fb(dev, UILAYER, front, buf_idx);
    }
    if (ret != 0) {
        return ret;
    }

    // 合成所有待更新的窗口
    ret = dp_win_refresh_layer(dev, UILAYER, buf_idx);
    if (ret != 0) {
        return ret;
    }

    ret = display_primary_commit(b->dmabuf_fd, plane->width, plane->height,
                                 DISPLAY_FMT_XRGB8888, b->fbStride);
    if (ret != 0) {
        return ret;
    }
    g_primary_last_commit_idx = buf_idx;
    dp_win_clear_dirty_after_refresh(UILAYER);
    return 0;
}

int add_window_to(int layer, window_t *window)
{
    Display_dev_t *dev = pScreen();
    if (!dev || !window || layer != UILAYER) {
        return -EINVAL;
    }
    if (window->win_w <= 0 || window->win_h <= 0 || window->win_x < 0 || window->win_y < 0 ||
        window->win_x > dev->primary.width - window->win_w ||
        window->win_y > dev->primary.height - window->win_h) {
        DP_LOG_ERR("窗口超出主图层范围\n");
        return -EINVAL;
    }
    return dp_win_add(layer, window);
}

bool window_is_used(int layer, int win_chn)
{
    return dp_win_used(layer, win_chn);
}

int remove_window_from(int layer, int win_chn)
{
    if (!window_is_used(layer, win_chn)) {
        return -EINVAL;
    }
    if (win_chn == g_fullscreen_win) {
        g_fullscreen_win = -1;
    }
    dp_win_remove(layer, win_chn);
    return 0;
}

// 普通内存接口复用主图层的全屏窗口
int uiLayer_init(void)
{
    display_t display = {0};
    int ret = screen_init();
    if (ret != 0) {
        return ret;
    }

    screen_info(&display.width, &display.height, NULL);
    ret = uiLayer_init_pro(&display);
    if (ret != 0) {
        return ret;
    }

    window_t window = {0, 0, 0, display.width, display.height};
    g_fullscreen_win = add_window_to(UILAYER, &window);
    if (g_fullscreen_win < 0) {
        ret = g_fullscreen_win;
        uiLayer_release_pro();
        return ret;
    }
    return 0;
}

// 将BGR888逐行复制到连续内存
static int copy_bgr_image(void *ptr, int width, int height)
{
    if (width > INT_MAX / 3 - 3) {
        return -EOVERFLOW;
    }
    int pitch = ((width + 3) & ~3) * 3;
    if ((size_t)height > SIZE_MAX / pitch) {
        return -EOVERFLOW;
    }
    size_t size = (size_t)pitch * height;

    if (g_image.fbSize < size) {
        Drmbuff_t buf = {0};
        if (alloc_dmabuf(size, &buf.dmabuf_fd, &buf.pFramebuffer) != 0) {
            return -errno;
        }
        if (g_image.pFramebuffer) {
            munmap(g_image.pFramebuffer, g_image.fbSize);
            close(g_image.dmabuf_fd);
        }
        g_image = buf;
        g_image.fbSize = size;
    }
    g_image.fbStride = pitch;

    struct dma_buf_sync sync = { .flags = DMA_BUF_SYNC_START | DMA_BUF_SYNC_WRITE };
    if (ioctl(g_image.dmabuf_fd, DMA_BUF_IOCTL_SYNC, &sync) != 0) {
        return -errno;
    }
    for (int y = 0; y < height; y++) {
        memcpy((char *)g_image.pFramebuffer + (size_t)y * pitch,
               (char *)ptr + (size_t)y * width * 3, width * 3);
    }
    sync.flags = DMA_BUF_SYNC_END | DMA_BUF_SYNC_WRITE;
    if (ioctl(g_image.dmabuf_fd, DMA_BUF_IOCTL_SYNC, &sync) != 0) {
        return -errno;
    }
    return 0;
}

void uiLayer_commit(void *ptr, int imgWidth, int imgHeight)
{
    if (g_fullscreen_win < 0 || !ptr || imgWidth <= 0 || imgHeight <= 0) {
        DP_LOG_ERR("全屏窗口或图像参数无效\n");
        return;
    }

    int ret = copy_bgr_image(ptr, imgWidth, imgHeight);
    if (ret != 0) {
        DP_LOG_ERR("复制图像失败：%s\n", strerror(-ret));
        return;
    }

    display_dmabuf_frame_t frame = {0};
    frame.dmabuf_fd = g_image.dmabuf_fd;
    frame.width = imgWidth;
    frame.height = imgHeight;
    frame.pitch_bytes = g_image.fbStride;
    frame.rga_format = RK_FORMAT_BGR_888;
    ret = uiLayer_commit_pro(g_fullscreen_win, &frame);
    if (ret == 0) {
        ret = uiLayer_refresh_pro();
    }
    if (ret != 0) {
        DP_LOG_ERR("显示图像失败：%s\n", strerror(-ret));
    }
}

void uiLayer_release(void)
{
    uiLayer_release_pro();
}

void disp_exit(void)
{
    screen_exit();
}
