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

/**
 * display_pro — RV1106 DRM/KMS 显示后端，进程内单实例，不保证线程安全。
 * 多个窗口共用一个 primary 图层，由 RGA 按 zpos 合成。
 */

#ifndef DISPLAY_PRO_H
#define DISPLAY_PRO_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

// 屏幕操作接口:
// 返回值: 0-成功，非0-失败
int  screen_init(void);
// 返回值: 0-成功，非0-失败
int  screen_info(int *width, int *height, int *refresh);
void screen_exit(void);

// 显示区域操作接口:
typedef struct {
    int x_off;   //水平偏移，固定为 0
    int y_off;   //垂直偏移，固定为 0
    int width;   //屏幕宽度，单位为像素
    int height;  //屏幕高度，单位为像素
} display_t;
// 返回值: 0-成功，非0-失败
int uiLayer_init_pro(display_t *pDisplay);
void uiLayer_release_pro(void);

// 窗口操作接口:
#define UILAYER 1              //主图层，layer 参数传 UILAYER
#define DISPLAY_WIN_REG_MAX 16 //最多可添加的窗口数
typedef struct {
    int zpos;   //窗口层级，zpos越大，窗口越靠前
    int win_x;  //窗口相对于显示区域的起始X坐标
    int win_y;  //窗口相对于显示区域的起始Y坐标
    int win_w;  //窗口宽度，单位为像素，须大于 0
    int win_h;  //窗口高度，单位为像素，须大于 0
} window_t;
// 返回值: 成功返回窗口索引，失败返回[负值]
int add_window_to(int layer, window_t *window);
// 返回值: 0-成功，非0-失败
int remove_window_from(int layer, int win_chn);
bool window_is_used(int layer, int win_chn);
/* win_chn 为窗口索引，范围是 0..DISPLAY_WIN_REG_MAX-1 */

/**
 * Zero-copy 显示帧描述（DMA-BUF + RGA 像素格式）。
 * 提交成功后可关闭自己的 fd。窗口重绘仍会读取原图，替换该帧或移除窗口前请勿覆盖图像数据。
 */
typedef struct display_dmabuf_frame {
    int dmabuf_fd;       //DMA-BUF 文件描述符
    int width;           //原图宽度，单位为像素
    int height;          //原图高度，单位为像素
    int pitch_bytes;     //每行字节数，含行尾填充，须为单个像素字节数的整数倍
    int rotation;        //旋转标志，0 表示不旋转，其余使用 HAL_TRANSFORM_ROT_* 常量
    uint32_t rga_format; //支持 RK_FORMAT_BGR_888 和 RK_FORMAT_BGRX_8888
} display_dmabuf_frame_t;

/**
 * 单 plane 多窗口：
 * uiLayer_commit_pro 仅登记窗口图像，不做 RGA 合成。
 * uiLayer_refresh_pro 按 zpos 从低到高合成各窗口，再提交到主图层显示。
 */
int uiLayer_commit_pro(int win_chn, const display_dmabuf_frame_t *frame);
int uiLayer_refresh_pro(void);  //内部调用RGA，多线程使用时需要加锁

// 以下是公共接口，允许在调用display.h接口时被混合调用：
void set_alpha_blend_mode(int mode);  //仅对直接提交的ARGB8888图像有效，0-预乘，1-非预乘

// 返回值: 成功返回窗口参数的只读指针，失败返回NULL
const window_t *dp_win_get(int layer, int chn);

/**
 * 将已使用的窗口索引按 zpos 从低到高写入 chns，先画底层，后画顶层。
 * 成功返回 0，*out_count 为窗口个数，空间不足返回 -ENOSPC。
 */
int dp_win_list_sorted_by_z(int layer, int *chns, int max_chn, int *out_count);

/* ---------- 可选：脏矩形（wm_* 实现） ---------- */
typedef struct win_dirty_rect {
    int x;  //相对于窗口左上角的X坐标
    int y;  //相对于窗口左上角的Y坐标
    int w;  //矩形宽度，单位为像素
    int h;  //矩形高度，单位为像素
} win_dirty_rect_t;

// 返回值: 成功返回窗口索引，失败返回[负值]
int wm_window_add(int layer, const window_t *desc);
void wm_window_remove(int layer, int win_chn);
void wm_invalidate_full(int layer, int win_chn);
void wm_invalidate(int layer, int win_chn, const win_dirty_rect_t *rect);
int wm_is_dirty(int layer, int win_chn);
void wm_clear_dirty(int layer, int win_chn);
int wm_layer_any_dirty(int layer);
// 返回值: 1-已获取脏区范围，0-无脏区，负值-参数无效
int wm_get_dirty_bounds(int layer, int win_chn, win_dirty_rect_t *out);
int wm_uilayer_commit(int win_chn, const display_dmabuf_frame_t *frame);
// 返回值: 0-提交成功，1-无脏区跳过提交，负值-提交失败
int wm_uilayer_commit_if_dirty(int win_chn, const display_dmabuf_frame_t *frame);

#ifdef __cplusplus
}
#endif
#endif
