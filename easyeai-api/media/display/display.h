/**
 * display — RV1106 主图层全屏显示接口。
 *
 * 进程内单实例，不保证线程安全。多线程调用时请在外部加锁。
 * 根据图像所在的内存选择一套接口，同一时间只使用一套初始化和释放流程。
 *
 * - DMA-BUF 直接送显：display_primary_init() → display_primary_commit() → display_primary_uninit()。
 * - 普通内存全屏显示：uiLayer_init() → uiLayer_commit() → disp_exit()。
 * - 多窗口合成与刷新见 display_pro.h。
 */

#ifndef DISPLAY_H
#define DISPLAY_H

#include "display_pro.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    DISPLAY_FMT_ARGB8888 = 0, // 32bpp，每像素 A/R/G/B 各 8 位
    DISPLAY_FMT_XRGB8888,     // 32bpp，每像素 X/R/G/B 各 8 位
    DISPLAY_FMT_NV12          // 8 位 Y 平面 + UV 交织平面（4:2:0 半平面）
} DisplayFmt_t;

/**
 * @brief 初始化 Primary 主图层
 * @return 0 成功，< 0 失败（-EBUSY 已初始化，-ENODEV 无可用显示资源，
 *         打开设备失败时返回负的 errno）
 * @note 打开 /dev/dri/card0，选择首个已连接且有可用显示模式的连接器，
 *       采用该连接器的第一个显示模式。
 */
int display_primary_init(void);

// 获取屏幕宽度和高度，单位为像素
void display_primary_get_size(int *width, int *height);

// 返回值: 屏幕标称刷新率，单位为 Hz
int display_primary_get_refresh(void);

/**
 * @brief 提交一帧到 Primary 主图层
 * @param dmabuf_fd DMA-BUF 文件描述符，调用后仍由调用方持有
 * @param width     图像宽度，单位为像素，须与屏幕宽度一致
 * @param height    图像高度，单位为像素，须与屏幕高度一致
 * @param format    像素格式，支持 DISPLAY_FMT_XRGB8888 和 DISPLAY_FMT_ARGB8888
 * @param pitch     每行字节数，含行尾填充，至少为 width × 4
 * @return 0 成功，< 0 失败（-ENODEV 未初始化，-EINVAL 尺寸、格式或行跨度无效，
 *         其余为 DMA-BUF 导入或 DRM 提交错误）
 * @note 每次提交都创建新的 DRM 帧缓冲，成功后释放上一帧。图像从缓冲区起始处读取，
 *       按原尺寸全屏显示。提交成功后调用方可关闭自己的 fd，DRM 仍持有当前帧。
 *       在下一帧提交成功或释放主图层前，请勿覆盖正在显示的图像数据。
 */
int display_primary_commit(int dmabuf_fd, int width, int height, DisplayFmt_t format, int pitch);

/** @brief 释放 primary 图层，未初始化时为空操作 */
void display_primary_uninit(void);

// primary层操作接口:
int uiLayer_init(void);
void uiLayer_commit(void *ptr, int imgWidth, int imgHeight);  //输入BGR888图像，内部调用RGA缩放至全屏
void uiLayer_release(void);

//释放主图层并关闭屏幕设备
void disp_exit(void);

#ifdef __cplusplus
}
#endif

#endif /* DISPLAY_H */
