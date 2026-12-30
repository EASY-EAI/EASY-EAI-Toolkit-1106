/**
 * @file  test-face-recognition.cpp
 * @brief 人脸识别示例：两图检测 -> 5 点对齐 -> 提取特征 -> 比对相似度。
 * @note  检测得到的 5 点关键点是原图坐标，5 点对齐与 face_detect 的模型输入尺寸无关，
 *        因此检测模型换成 256x256 / 320x320 都不需要改这边的代码。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include <vector>

#include <rga/im2d.h>

#include "face_alignment.h"
#include "face_detect.h"
#include "face_recognition.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

/**
 * @brief 读取图片到 dma-buf 图像缓冲（紧凑 RGB888）。
 * @param[in]  path 图片路径。
 * @param[out] img  图像缓冲，成功后必须 rga_image_free。
 * @return 0 成功，-1 失败。
 */
static int load_rgb_image(const char *path, rga_image_t *img) {
    int width = 0, height = 0, channels = 0;
    unsigned char *px = stbi_load(path, &width, &height, &channels, 3);
    if (px == NULL) {
        printf("stbi_load(%s) failed: %s\n", path, stbi_failure_reason());
        return -1;
    }
    printf("image %s: %dx%d, %d ch\n", path, width, height, channels);

    if (rga_image_create(width, height, RK_FORMAT_RGB_888, img) != 0) {
        printf("rga_image_create failed\n");
        stbi_image_free(px);
        return -1;
    }
    int ret = rga_image_copy_in(img, px, width * 3);
    stbi_image_free(px);
    if (ret != 0) {
        printf("rga_image_copy_in failed\n");
        rga_image_free(img);
        return -1;
    }
    return 0;
}

/**
 * @brief 检测最大的一张人脸并取出 5 个关键点。
 * @param[in]  ctx  人脸检测上下文。
 * @param[in]  img  输入图像。
 * @param[out] pts  5 个关键点。
 * @return 0 成功，-1 未检测到人脸或失败。
 */
static int detect_landmarks(face_detect_ctx *ctx, const rga_image_t *img, face_point_t pts[5]) {
    std::vector<det> result;

    int ret = face_detect_run(ctx, img, result);
    if (ret < 0 || result.empty()) {
        printf("face_detect_run failed or no face, ret=%d\n", ret);
        return -1;
    }

    printf("faces: %d, use the first one (score %f)\n", (int)result.size(), result[0].score);
    for (int i = 0; i < 5 && i < (int)result[0].landmarks.size(); i++) {
        pts[i].x = result[0].landmarks[i].x;
        pts[i].y = result[0].landmarks[i].y;
    }
    return 0;
}

int main(int argc, char **argv) {
    int ret = -1;

    if (argc != 3) {
        printf("%s <image_1> <image_2>\n", argv[0]);
        return -1;
    }

    /* 统一出口时即使未初始化也能安全释放：结构体全零，fd 置 -1 */
    face_detect_ctx det_ctx;
    memset(&det_ctx, 0, sizeof(det_ctx));

    face_recognition_ctx rec_ctx;
    memset(&rec_ctx, 0, sizeof(rec_ctx));

    rga_image_t img_1, img_2, aligned_1, aligned_2;
    memset(&img_1, 0, sizeof(img_1));
    memset(&img_2, 0, sizeof(img_2));
    memset(&aligned_1, 0, sizeof(aligned_1));
    memset(&aligned_2, 0, sizeof(aligned_2));
    img_1.fd = img_2.fd = aligned_1.fd = aligned_2.fd = -1;

    face_point_t pts_1[5], pts_2[5];
    memset(pts_1, 0, sizeof(pts_1));
    memset(pts_2, 0, sizeof(pts_2));

    float feature_1[512], feature_2[512];

    struct timeval start;
    struct timeval end;

    /* 1. 读入两张图片 */
    ret = load_rgb_image(argv[1], &img_1);
    if (ret != 0) {
        goto out;
    }
    ret = load_rgb_image(argv[2], &img_2);
    if (ret != 0) {
        goto out;
    }

    /* 2. 模型初始化：检测模型 256x256（约 2.7 MB）+ 识别模型（约 44 MB）可以同时驻留
     *    （板端 CMA 66 MB），因此这里不释放检测模型。 */
    ret = face_detect_init(&det_ctx, "face_detect.model");
    if (ret != 0) {
        printf("face_detect_init failed, ret=%d\n", ret);
        goto out;
    }
    ret = face_recognition_init(&rec_ctx, "face_recognition.model");
    if (ret != 0) {
        printf("face_recognition_init failed, ret=%d\n", ret);
        goto out;
    }

    /* 3. 检测关键点 */
    ret = detect_landmarks(&det_ctx, &img_1, pts_1);
    if (ret != 0) {
        goto out;
    }
    ret = detect_landmarks(&det_ctx, &img_2, pts_2);
    if (ret != 0) {
        goto out;
    }

    /* 4. 5 点对齐到 112x112 */
    ret = face_alignment(&img_1, pts_1, &aligned_1);
    if (ret != 0) {
        printf("face_alignment(1) failed, ret=%d\n", ret);
        goto out;
    }
    ret = face_alignment(&img_2, pts_2, &aligned_2);
    if (ret != 0) {
        printf("face_alignment(2) failed, ret=%d\n", ret);
        goto out;
    }

    /* 5. 提取特征 */
    gettimeofday(&start, NULL);
    ret = face_recognition_run(&rec_ctx, &aligned_1, feature_1);
    gettimeofday(&end, NULL);
    printf("time_use is %f\n", ((end.tv_sec - start.tv_sec) * 1000000 + (end.tv_usec - start.tv_usec)) / 1000.0f);
    if (ret != 0) {
        printf("face_recognition_run(1) failed, ret=%d\n", ret);
        goto out;
    }

    ret = face_recognition_run(&rec_ctx, &aligned_2, feature_2);
    if (ret != 0) {
        printf("face_recognition_run(2) failed, ret=%d\n", ret);
        goto out;
    }

    /* 6. 特征比对 */
    printf("similarity: %f\n", face_recognition_comparison(feature_1, feature_2, 512));
    ret = 0;

out:
    rga_image_free(&aligned_1);
    rga_image_free(&aligned_2);
    rga_image_free(&img_1);
    rga_image_free(&img_2);
    face_recognition_release(&rec_ctx);
    face_detect_release(&det_ctx);
    return ret;
}
