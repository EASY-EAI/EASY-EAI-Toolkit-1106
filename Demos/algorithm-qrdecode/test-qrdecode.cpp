/**
 * @file  test-qrdecode.cpp
 * @brief 二维码解码示例：读取图片、解码、绘制二维码框并保存结果。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include <vector>

#include <rga/im2d.h>

#include "image_utils.h"
#include "qrdecode.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

/** @brief 在 RGB888 图像上画二维码框（im2d 硬件绘制）。 */
static int plot_one_box(rga_buffer_t src, int x, int y, int w, int h) {
    im_rect box;
    box.x      = x;
    box.y      = y;
    box.width  = w;
    box.height = h;
    if (box.width <= 0 || box.height <= 0) {
        return -1;
    }

    int tl = (int)(0.002f * (src.width + src.height) / 2.0f + 0.5f) + 1;
    if (tl < 2) {
        tl = 2; /* RGA2 画不了宽/高为 1 像素的线，下限取 2 */
    }

    imrectangle(src, box, 0x00FF00, tl);
    return 0;
}

int main(int argc, char **argv) {
    int ret = -1;

    if (argc != 2) {
        printf("%s <image_path>\n", argv[0]);
        return -1;
    }

    struct timeval start;
    struct timeval end;
    float time_use = 0;

    struct qrcode_info info;
    memset(&info, 0, sizeof(info));

    rga_image_t src;
    memset(&src, 0, sizeof(src));
    src.fd = -1;

    unsigned char *px  = NULL; /* stb 解码缓冲 */
    unsigned char *out = NULL; /* 结果图拷出缓冲 */

    const char *image_path = argv[1];

    /* 1. 读图：stb 解码成紧凑 RGB888 */
    int img_width = 0, img_height = 0, channels = 0;
    px = stbi_load(image_path, &img_width, &img_height, &channels, 3);
    if (px == NULL) {
        printf("stbi_load(%s) failed: %s\n", image_path, stbi_failure_reason());
        goto out;
    }
    printf("image: %dx%d, %d ch\n", img_width, img_height, channels);

    /* 2. 申请 dma-buf 图像缓冲并拷入像素 */
    ret = rga_image_create(img_width, img_height, RK_FORMAT_RGB_888, &src);
    if (ret != 0) {
        printf("rga_image_create failed, ret=%d\n", ret);
        goto out;
    }

    ret = rga_image_copy_in(&src, px, img_width * 3);
    if (ret != 0) {
        printf("rga_image_copy_in failed, ret=%d\n", ret);
        goto out;
    }
    stbi_image_free(px);
    px = NULL;

    printf("src buffer: %dx%d, stride=%d px, format=0x%x, fd=%d, uncached=%d\n", src.width, src.height, src.stride_px,
        src.format, src.fd, src.uncached);

    /* 3. 解码：内部用 RGA 转灰度后交给 zbar */
    gettimeofday(&start, NULL);
    ret = qr_decode(src, &info);
    gettimeofday(&end, NULL);
    time_use = (end.tv_sec - start.tv_sec) * 1000000 + (end.tv_usec - start.tv_usec);
    printf("time_use is %f, ret=%d\n", time_use / 1000, ret);
    if (ret != 0) {
        printf("no qrcode found\n");
        goto out;
    }

    printf("x1:%d\n", info.x1);
    printf("x2:%d\n", info.x2);
    printf("y1:%d\n", info.y1);
    printf("y2:%d\n", info.y2);
    printf("type:%s\n", info.type);
    printf("result:%s\n", info.result);

    /* 4. 画二维码框（im2d 硬件绘制） */
    plot_one_box(src.rga_buf, info.x1, info.y1, info.x2 - info.x1, info.y2 - info.y1);

    /* 5. 拷出到紧凑缓冲并保存结果图（内部含 cache 同步与 stride 处理） */
    out = (unsigned char *)malloc((size_t)img_width * img_height * 3);
    if (out == NULL) {
        printf("malloc output buffer failed\n");
        ret = -1;
        goto out;
    }
    ret = rga_image_copy_out(&src, out, img_width * 3);
    if (ret != 0) {
        printf("rga_image_copy_out failed, ret=%d\n", ret);
        goto out;
    }
    if (stbi_write_jpg("result.jpg", img_width, img_height, 3, out, 90) == 0) {
        printf("stbi_write_jpg failed\n");
        ret = -1;
        goto out;
    }
    printf("result.jpg saved (%dx%d)\n", img_width, img_height);
    ret = 0;

out:
    free(px);
    free(out);
    rga_image_free(&src);
    return ret;
}
