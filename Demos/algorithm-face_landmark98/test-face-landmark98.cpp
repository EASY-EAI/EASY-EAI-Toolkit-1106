/**
 * @file  test-face-landmark98.cpp
 * @brief 人脸检测 + 98 点关键点 demo：stb 读图 -> rga_image_t -> 检测 -> 关键点 -> 绘制 -> stb 写图。
 *
 * 依赖 face_detect（人脸框）、face_landmark98（98 点）、image_utils（图像缓冲）。
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include <vector>

#include "rga/im2d.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#include "image_utils.h"

#include "face_detect.h"
#include "face_landmark98.h"

/** @brief 模型输入尺寸未知时的默认裁剪边长（关键点模型自己会再缩放）。 */
#define FACE_LANDMARK_DEMO_MAX_BOX 512

/**
 * @brief 从图像里裁一块矩形到独立缓冲（用于把人脸 ROI 交给关键点模型）。
 * @param[in]  src 源图像（RGB888）。
 * @param[in]  x,y 左上角。
 * @param[in]  w,h 宽高。
 * @param[out] dst 结果图像，成功后由调用方 rga_image_free。
 * @return 0 成功，-1 失败。
 */
static int crop_rect(const rga_image_t *src, int x, int y, int w, int h, rga_image_t *dst) {
    if (src == NULL || dst == NULL || w <= 0 || h <= 0) {
        return -1;
    }

    if (rga_image_create(w, h, RK_FORMAT_RGB_888, dst) != 0) {
        return -1;
    }

    im_rect src_rect;
    src_rect.x      = x;
    src_rect.y      = y;
    src_rect.width  = w;
    src_rect.height = h;

    im_rect dst_rect;
    dst_rect.x      = 0;
    dst_rect.y      = 0;
    dst_rect.width  = w;
    dst_rect.height = h;

    im_rect pat_rect;
    pat_rect.x      = 0;
    pat_rect.y      = 0;
    pat_rect.width  = 0;
    pat_rect.height = 0;

    rga_buffer_t pat;
    memset(&pat, 0, sizeof(pat));

    IM_STATUS status = improcess(src->rga_buf, dst->rga_buf, pat, src_rect, dst_rect, pat_rect, -1, NULL, NULL, IM_SYNC);
    if (status != IM_STATUS_SUCCESS) {
        printf("crop_rect: improcess failed, %s\n", imStrError(status));
        rga_image_free(dst);
        return -1;
    }
    return 0;
}

/**
 * @brief 在图像上画一个点（im2d 无圆形接口，用小块填充代替）。
 * @param[in] img   图像缓冲（RGB888）。
 * @param[in] cx,cy 坐标。
 * @param[in] r     半径（像素）。
 * @param[in] color 0xRRGGBB。
 */
static void plot_point(rga_image_t *img, int cx, int cy, int r, unsigned int color) {
    im_rect dot;
    dot.x      = cx - r;
    dot.y      = cy - r;
    dot.width  = 2 * r + 1;
    dot.height = 2 * r + 1;

    if (dot.x < 0) {
        dot.width += dot.x;
        dot.x = 0;
    }
    if (dot.y < 0) {
        dot.height += dot.y;
        dot.y = 0;
    }
    if (dot.x + dot.width > img->width) {
        dot.width = img->width - dot.x;
    }
    if (dot.y + dot.height > img->height) {
        dot.height = img->height - dot.y;
    }
    if (dot.width <= 0 || dot.height <= 0) {
        return;
    }

    imfill(img->rga_buf, dot, color);
}

/**
 * @brief 在图像上画框（im2d 硬件绘制）。
 */
static void plot_box(rga_image_t *img, int x, int y, int w, int h, unsigned int color) {
    im_rect box;
    box.x = x;
    box.y = y;
    box.width  = w;
    box.height = h;
    if (box.width <= 0 || box.height <= 0) {
        return;
    }

    int tl = (int)(0.002f * (img->width + img->height) / 2.0f + 0.5f) + 1;
    if (tl < 2) {
        tl = 2; /* RGA2 画不了宽/高为 1 像素的线，下限取 2 */
    }
    imrectangle(img->rga_buf, box, color, tl);
}

int main(int argc, char **argv) {
    if (argc != 2) {
        printf("./test-face-landmark98 <image> \n");
        return -1;
    }

    const char *image_path = argv[1];

    struct timeval start;
    struct timeval end;
    float time_use = 0;

    int img_width = 0, img_height = 0, channels = 0;
    unsigned char *px = stbi_load(image_path, &img_width, &img_height, &channels, 3);
    if (px == NULL) {
        printf("stbi_load(%s) failed: %s\n", image_path, stbi_failure_reason());
        return -1;
    }
    printf("image: %s (%dx%d)\n", image_path, img_width, img_height);

    rga_image_t src;
    int ret = rga_image_create(img_width, img_height, RK_FORMAT_RGB_888, &src);
    if (ret != 0) {
        printf("rga_image_create failed, ret=%d\n", ret);
        stbi_image_free(px);
        return -1;
    }
    ret = rga_image_copy_in(&src, px, img_width * 3);
    stbi_image_free(px);
    if (ret != 0) {
        printf("rga_image_copy_in failed, ret=%d\n", ret);
        rga_image_free(&src);
        return -1;
    }

    /* 人脸检测初始化 */
    face_detect_ctx detect_ctx;
    ret = face_detect_init(&detect_ctx, "./face_detect.model");
    if (ret != 0) {
        printf("face_detect_init fail! ret=%d\n", ret);
        rga_image_free(&src);
        return -1;
    }

    /* 人脸关键点初始化 */
    rknn_face_landmark_context_t face_landmark;
    ret = face_landmark98_init(&face_landmark, "./face_landmark98.model");
    if (ret != 0) {
        printf("face_landmark98_init fail! ret=%d\n", ret);
        face_detect_release(&detect_ctx);
        rga_image_free(&src);
        return -1;
    }

    gettimeofday(&start, NULL);
    std::vector<det> dets;
    ret = face_detect_run(&detect_ctx, &src, dets);
    gettimeofday(&end, NULL);
    time_use = (end.tv_sec - start.tv_sec) * 1000000 + (end.tv_usec - start.tv_usec);
    printf("face_detect time_use is %f ms, faces: %zu\n", time_use / 1000, dets.size());

    if (ret < 0) {   /* face_detect_run 返回的是人脸个数，不是错误码 */
        printf("face_detect_run fail! ret=%d\n", ret);
    }

    for (size_t i = 0; i < dets.size(); i++) {
        int x = (int)dets[i].box.x;
        int y = (int)dets[i].box.y;
        int w = (int)dets[i].box.width;
        int h = (int)dets[i].box.height;

        /* 裁剪越界检查 */
        if (x < 0 || y < 0 || w <= 0 || h <= 0 || (x + w) > src.width || (y + h) > src.height) {
            printf("face %zu box out of range: (%d,%d,%d,%d)\n", i, x, y, w, h);
            continue;
        }
        if (w > FACE_LANDMARK_DEMO_MAX_BOX || h > FACE_LANDMARK_DEMO_MAX_BOX) {
            printf("face %zu box too large: (%d,%d,%d,%d), skip\n", i, x, y, w, h);
            continue;
        }

        /* 人脸位置 */
        rga_image_t face_roi;
        if (crop_rect(&src, x, y, w, h, &face_roi) != 0) {
            printf("face %zu crop fail\n", i);
            continue;
        }

        gettimeofday(&start, NULL);
        std::vector<landmark_t> keys = face_landmark98_run(&face_landmark, &face_roi);
        gettimeofday(&end, NULL);
        time_use = (end.tv_sec - start.tv_sec) * 1000000 + (end.tv_usec - start.tv_usec);
        printf("face %zu: landmark time_use is %f ms, points: %zu\n", i, time_use / 1000, keys.size());

        rga_image_free(&face_roi);

        if (keys.size() != FACE_LANDMARK98_POINT_NUM) {
            printf("face %zu: unexpected landmark count %zu\n", i, keys.size());
            continue;
        }

        /* 画框 + 关键点（关键点是相对 ROI 的坐标，需要加上 ROI 左上角） */
        plot_box(&src, x, y, w, h, 0x00FF00);
        for (size_t k = 0; k < keys.size(); k++) {
            int kx = (int)(keys[k].x + x);
            int ky = (int)(keys[k].y + y);
            plot_point(&src, kx, ky, 1, 0xFF0000);

            if (k < 6) { /* 前几个点打日志方便核对 */
                printf("  keyPoint %zu: [%d, %d]\n", k, kx, ky);
            }
        }
    }

    /* 保存结果 */
    unsigned char *out = (unsigned char *)malloc((size_t)img_width * img_height * 3);
    if (out == NULL) {
        printf("malloc output buffer failed\n");
    } else if (rga_image_copy_out(&src, out, img_width * 3) != 0) {
        printf("rga_image_copy_out failed\n");
    } else if (stbi_write_jpg("result.jpg", img_width, img_height, 3, out, 90) == 0) {
        printf("stbi_write_jpg failed\n");
    } else {
        printf("结果已保存到 result.jpg\n");
    }
    free(out);

    face_landmark98_release(&face_landmark);
    face_detect_release(&detect_ctx);
    rga_image_free(&src);

    return 0;
}
