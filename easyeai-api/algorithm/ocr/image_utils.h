#ifndef IMAGE_UTILS_H
#define IMAGE_UTILS_H

#include <stddef.h>
#include <stdint.h>

#include "rga/im2d.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 物理连续的图像缓冲，由 dma-heap 分配 dma-buf，可直接交给 RGA。
 *
 * 支持五种格式：RK_FORMAT_RGB_888、RK_FORMAT_BGR_888、RK_FORMAT_YCbCr_420_SP（NV12）、
 * RK_FORMAT_YCrCb_420_SP（NV21）、RK_FORMAT_YCbCr_400（8bit 灰度）。
 * RGA 为 NONE_MMU 模式时只能访问物理连续内存，因此应用不应把 malloc 缓冲直接交给 RGA。
 */
typedef struct {
    rga_buffer_t rga_buf;     /**< RGA 缓冲句柄。 */
    unsigned char *virt_addr; /**< CPU 可写地址。 */
    int width;                /**< 图像宽度（像素）。 */
    int height;               /**< 图像高度（像素）。 */
    int stride_px;            /**< 行宽（像素），RGB 为 4 像素对齐，NV12 为 16 像素对齐。 */
    unsigned int format;      /**< 像素格式（RK_FORMAT_*）。 */
    size_t size;              /**< 缓冲字节数。 */
    int fd;                   /**< dma-buf 文件描述符。 */
    int uncached;             /**< 1 表示 uncached 堆，无需 cache 同步。 */
} rga_image_t;

/**
 * @brief 申请一块物理连续的图像缓冲。
 * @param[in]  width  图像宽度（像素）。
 * @param[in]  height 图像高度（像素）。
 * @param[in]  format 像素格式：RK_FORMAT_RGB_888 / RK_FORMAT_BGR_888 / RK_FORMAT_YCbCr_420_SP /
 *                     RK_FORMAT_YCrCb_420_SP / RK_FORMAT_YCbCr_400（8bit 灰度）。
 * @param[out] img    图像缓冲，成功后必须调用 rga_image_free 释放。
 * @return 0 成功，-1 失败。
 * @note NV12 要求 width 与 height 均为偶数。
 */
int rga_image_create(int width, int height, unsigned int format, rga_image_t *img);

/**
 * @brief 把 CPU 侧像素数据拷入图像缓冲（CPU -> dma-buf）。
 * @param[in,out] img          图像缓冲。
 * @param[in]     data         像素数据，格式与缓冲一致。
 * @param[in]     stride_bytes 源数据行宽（字节）：RGB/BGR 一般为 width * 3，NV12 一般为 width。
 * @return 0 成功，-1 失败。
 */
int rga_image_copy_in(rga_image_t *img, const void *data, int stride_bytes);

/**
 * @brief 从裸 YUV 文件加载图像到 dma-buf 图像缓冲（无文件头，尺寸由调用方给出）。
 * @param[in]  path         文件路径。
 * @param[in]  width        图像宽度（像素）。
 * @param[in]  height       图像高度（像素）。
 * @param[in]  stride_bytes 源数据行宽（字节），传 0 表示等于 width。
 * @param[in]  format       像素格式：RK_FORMAT_YCbCr_420_SP(NV12) / RK_FORMAT_YCrCb_420_SP(NV21)。
 * @param[in]  offset       数据起始偏移（字节），用于跳过文件头；无文件头时传 0。
 * @param[out] img          图像缓冲，成功后必须调用 rga_image_free 释放。
 * @return 0 成功，-1 失败。
 * @note 读取长度为 stride * height * 1.5 字节；NV12/NV21 要求宽高为偶数。
 */
int load_yuv_image(const char *path, int width, int height, int stride_bytes, unsigned int format, long offset,
    rga_image_t *img);

/**
 * @brief 把图像缓冲的内容拷出到 CPU 侧（dma-buf -> CPU）。
 * @param[in]  img          图像缓冲。
 * @param[out] data         输出缓冲，格式与图像缓冲一致。
 * @param[in]  stride_bytes 输出缓冲行宽（字节）。
 * @return 0 成功，-1 失败。
 * @note 内部会完成 dma-buf 缓存同步，保证 CPU 能看到设备写入的数据。
 */
int rga_image_copy_out(const rga_image_t *img, void *data, int stride_bytes);

/**
 * @brief 释放图像缓冲持有的 dma-buf，可重复调用。
 * @param[in] img 图像缓冲。
 */
void rga_image_free(rga_image_t *img);

#ifdef __cplusplus
}
#endif

#endif
