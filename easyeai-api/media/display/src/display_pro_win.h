/**
 * display_pro_win — display_pro 内部使用的单 plane 多窗口登记与脏区管理。
 * 仅被 display_pro.c / display_pro_win.c 包含。
 */

#ifndef DISPLAY_PRO_WIN_H
#define DISPLAY_PRO_WIN_H

#include <stdio.h>
#include "display_pro.h"

#define DP_LOG_ERR(...) fprintf(stderr, __VA_ARGS__)
#define BUF_COUNT 2                             //前台显示与后台合成交替使用
#define DEFAULT_DISPLAY_FMT RK_FORMAT_BGRX_8888 //对应 DRM 的 XRGB8888 格式

typedef struct {
    size_t fbSize;      //映射长度，单位为字节
    int fbStride;       //每行字节数，含行尾填充
    int dmabuf_fd;      //由主图层申请和释放的 DMA-BUF 文件描述符
    void *pFramebuffer; //CPU 映射地址，用于清空背景
} Drmbuff_t;

typedef struct {
    int width;                    //图层宽度，单位为像素
    int height;                   //图层高度，单位为像素
    Drmbuff_t drmBuff[BUF_COUNT]; //交替使用的合成缓冲区
} Plane_t;

typedef struct {
    int screenWidth;   //屏幕宽度，单位为像素
    int screenHeight;  //屏幕高度，单位为像素
    int screenRefresh; //标称刷新率，单位为 Hz
    Plane_t primary;   //供所有软件窗口共用的主图层
} Display_dev_t;

/* ---------- 窗口槽：win_chn 为主图层内的下标 0..DISPLAY_WIN_REG_MAX-1 ---------- */
int dp_win_add(int layer, const window_t *w);
void dp_win_remove(int layer, int chn);
bool dp_win_used(int layer, int chn);
void dp_win_clear_layer(int layer);

/** 仅登记帧并标记窗口待更新，不写显存 */
int dp_win_commit_frame(int win_chn, int layer, const display_dmabuf_frame_t *frame);

/**
 * 按 zpos 从低到高将待更新的窗口绘制到后备缓冲区。
 * 底层窗口更新时，一起重绘上层窗口，保持遮挡关系。
 */
int dp_win_refresh_layer(Display_dev_t *dev, int layer, int dst_buf_idx);

/** DRM 提交成功后清除更新标记，保留各窗口的源图像供后续重绘 */
void dp_win_clear_dirty_after_refresh(int layer);

/**
 * 使用 RGA 将上一帧从 drmBuff[src_idx] 复制到 drmBuff[dst_idx]。
 * 切换缓冲区时保留未更新的画面，两个下标不能相同。
 */
int dp_win_copy_plane_fb(Display_dev_t *dev, int layer, int src_idx, int dst_idx);

// 首次显示或删除窗口后需要清屏
bool dp_win_need_clear(void);

#endif
