/**
 * @file  test-ocr.cpp
 * @brief OCR 示例：检测文字框 -> 透视矫正 -> 逐框识别 -> 画框并保存结果。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include <vector>

/* rga / im2d 头依赖 stdio / string / stddef，必须放在它们之后 */
#include <rga/im2d.h>

#include "ocr.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#define THRESHOLD 0.3       /**< 概率图像素阈值。 */
#define BOX_THRESHOLD 0.9   /**< 文本框得分阈值。 */
#define USE_DILATION false  /**< 是否做 2x2 膨胀。 */
#define DB_UNCLIP_RATIO 1.5 /**< poly 类型的外扩比例。 */

/**
 * @brief 在 RGB888 图像上画文字框（im2d 硬件绘制）。
 * @param[in] src    图像缓冲（RGB888）。
 * @param[in] box    四个角点（左上、右上、右下、左下）。
 * @param[in] colour RGB888 颜色。
 * @return 0 成功，-1 参数非法。
 * @note im2d 没有画线接口，这里画四点框的轴对齐外接矩形。
 */
static int plot_box(rga_buffer_t src, const box4i_t *box, uint32_t colour) {
    int xmin = box->left_top.x;
    int ymin = box->left_top.y;
    int xmax = box->left_top.x;
    int ymax = box->left_top.y;

    const point2i_t pts[4] = {box->left_top, box->right_top, box->right_bottom, box->left_bottom};
    for (int i = 1; i < 4; i++) {
        xmin = (pts[i].x < xmin) ? pts[i].x : xmin;
        ymin = (pts[i].y < ymin) ? pts[i].y : ymin;
        xmax = (pts[i].x > xmax) ? pts[i].x : xmax;
        ymax = (pts[i].y > ymax) ? pts[i].y : ymax;
    }

    im_rect rect;
    rect.x      = xmin;
    rect.y      = ymin;
    rect.width  = xmax - xmin;
    rect.height = ymax - ymin;
    if (rect.width <= 0 || rect.height <= 0) {
        return -1;
    }

    /* RGA2 画不了宽/高为 1 像素的线，线宽取 2 */
    IM_STATUS st = imrectangle(src, rect, colour, 2);
    if (st != IM_STATUS_SUCCESS) {
        printf("plot_box: imrectangle failed, %s\n", imStrError(st));
        return -1;
    }
    return 0;
}

int main(int argc, char **argv) {
    int ret = -1;

    if (argc != 2) {
        printf("%s <image_path>\n", argv[0]);
        return -1;
    }

    const char *image_path = argv[1];

    /* 统一出口时即使未初始化也能安全释放：结构体全零，fd 置 -1 */
    ocr_ctx det_ctx;
    memset(&det_ctx, 0, sizeof(det_ctx));

    ocr_ctx rec_ctx;
    memset(&rec_ctx, 0, sizeof(rec_ctx));

    rga_image_t src;
    memset(&src, 0, sizeof(src));
    src.fd = -1;

    unsigned char *px = NULL; /* 结果图拷出缓冲 */
    int img_width     = 0;
    int img_height    = 0;

    ocr_det_result results;
    memset(&results, 0, sizeof(results));

    ocr_rec_result rec_result;
    memset(&rec_result, 0, sizeof(rec_result));

    struct timeval start;
    struct timeval end;

    /* 1. 读图：stb 解码成紧凑 RGB888（OCR 模型按 RGB 训练） */
    int channels       = 0;
    unsigned char *raw = stbi_load(image_path, &img_width, &img_height, &channels, 3);
    if (raw == NULL) {
        printf("stbi_load(%s) failed: %s\n", image_path, stbi_failure_reason());
        goto out;
    }
    printf("image: %dx%d, %d ch\n", img_width, img_height, channels);

    /* 2. 申请 dma-buf 图像缓冲并拷入像素 */
    ret = rga_image_create(img_width, img_height, RK_FORMAT_RGB_888, &src);
    if (ret != 0) {
        printf("rga_image_create failed, ret=%d\n", ret);
        stbi_image_free(raw);
        goto out;
    }
    ret = rga_image_copy_in(&src, raw, img_width * 3);
    stbi_image_free(raw);
    if (ret != 0) {
        printf("rga_image_copy_in failed, ret=%d\n", ret);
        goto out;
    }

    printf("src buffer: %dx%d, stride=%d px, format=0x%x, fd=%d, uncached=%d\n", src.width, src.height, src.stride_px,
        src.format, src.fd, src.uncached);

    /* 3. 检测、识别模型初始化 */
    ret = ocr_det_init(&det_ctx, "ocr-det.model");
    if (ret != 0) {
        printf("ocr_det_init failed, ret=%d\n", ret);
        goto out;
    }
    ret = ocr_rec_init("ocr-rec.model", &rec_ctx);
    if (ret != 0) {
        printf("ocr_rec_init failed, ret=%d\n", ret);
        goto out;
    }

    /* 4. 文字检测 */
    ocr_det_postprocess_params params;
    params.threshold       = THRESHOLD;
    params.box_threshold   = BOX_THRESHOLD;
    params.use_dilate      = USE_DILATION;
    params.db_score_mode   = (char *)"slow";
    params.db_box_type     = (char *)"poly";
    params.db_unclip_ratio = DB_UNCLIP_RATIO;

    gettimeofday(&start, NULL);
    ret = ocr_det_run(&det_ctx, &src, &params, &results);
    gettimeofday(&end, NULL);
    printf("det time_use is %f, ret=%d, count=%d\n",
        ((end.tv_sec - start.tv_sec) * 1000000 + (end.tv_usec - start.tv_usec)) / 1000.0f, ret, results.count);
    if (ret != 0) {
        printf("ocr_det_run failed\n");
        goto out;
    }

    /* 5. 逐框：画框 -> 透视矫正 -> 识别 */
    for (int i = 0; i < results.count; i++) {
        printf("[%d]: [(%d, %d), (%d, %d), (%d, %d), (%d, %d)] %f\n", i, results.box[i].left_top.x,
            results.box[i].left_top.y, results.box[i].right_top.x, results.box[i].right_top.y,
            results.box[i].right_bottom.x, results.box[i].right_bottom.y, results.box[i].left_bottom.x,
            results.box[i].left_bottom.y, results.box[i].score);

        plot_box(src.rga_buf, &results.box[i], 0x00FF00);

        /* GetRotateCropImage 返回的缓冲按尺寸复用，调用方无需释放 */
        rga_image_t crop = GetRotateCropImage(src.rga_buf, results.box[i]);
        if (crop.rga_buf.vir_addr == NULL) {
            printf("GetRotateCropImage failed\n");
            continue;
        }

        gettimeofday(&start, NULL);
        ret = ocr_rec_run(&rec_ctx, &crop, &rec_result);
        gettimeofday(&end, NULL);
        printf("rec time_use is %f, ret=%d\n",
            ((end.tv_sec - start.tv_sec) * 1000000 + (end.tv_usec - start.tv_usec)) / 1000.0f, ret);
        if (ret != 0) {
            printf("ocr_rec_run failed, ret=%d\n", ret);
            continue;
        }

        printf("recognize result: %s, score=%f\n", rec_result.str, rec_result.score);
    }

    /* 6. 拷出到紧凑缓冲并保存结果图（内部含 cache 同步与 stride 处理） */
    px = (unsigned char *)malloc((size_t)img_width * img_height * 3);
    if (px == NULL) {
        printf("malloc output buffer failed\n");
        goto out;
    }
    ret = rga_image_copy_out(&src, px, img_width * 3);
    if (ret != 0) {
        printf("rga_image_copy_out failed, ret=%d\n", ret);
        goto out;
    }
    if (stbi_write_jpg("result.jpg", img_width, img_height, 3, px, 90) == 0) {
        printf("stbi_write_jpg failed\n");
        goto out;
    }
    printf("result.jpg saved (%dx%d)\n", img_width, img_height);
    ret = 0;

out:
    free(px);
    rga_image_free(&src);
    ocr_rec_release(&rec_ctx);
    ocr_det_release(&det_ctx);
    return ret;
}
