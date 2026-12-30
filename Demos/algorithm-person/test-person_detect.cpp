/**
 * @file  test-person_detect.cpp
 * @brief 人员检测示例：读取图片、执行检测、绘制检测框并保存结果。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include <vector>

/* rga / im2d 头依赖 stdio / string / stddef，必须放在它们之后 */
#include <rga/im2d.h>

#include "person_detect.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

/** @brief 调色板：RGB888 颜色，按检测序号轮流使用。 */
static uint32_t colorArray[10] = {
    0x0000FF,  /**< 蓝 */
    0x00FF00,  /**< 绿 */
    0x8B0000,  /**< 暗红 */
    0x006400,  /**< 深绿 */
    0x8B8B00,  /**< 橄榄 */
    0xD1CE00,  /**< 金黄 */
    0xFF7F00,  /**< 橙 */
    0x483D8B,  /**< 暗紫 */
    0x00FF00,  /**< 绿 */
    0x0000FF,  /**< 蓝 */
};

/**
 * @brief 在 RGB888 图像上画一个检测框（im2d 硬件绘制）。
 * @param[in] src    图像缓冲（RGB888）。
 * @param[in] x1     框左上角 X 坐标。
 * @param[in] y1     框左上角 Y 坐标。
 * @param[in] x2     框右下角 X 坐标。
 * @param[in] y2     框右下角 Y 坐标。
 * @param[in] label  标签文字（im2d 无文字渲染接口，文字由上层 printf 输出）。
 * @param[in] colour 调色板索引。
 * @return 0 成功，-1 参数非法。
 */
static int plot_one_box(rga_buffer_t src, int x1, int y1, int x2, int y2, char *label, char colour) {
    (void)label;

    /* 线宽：等价原 OpenCV 版的 round(0.002 * (rows + cols) / 2) + 1 */
    int tl = (int)(0.002f * (src.width + src.height) / 2.0f + 0.5f) + 1;
    if (tl < 2) {
        tl = 2; /* RGA2 画不了宽/高为 1 像素的线，下限取 2 */
    }

    im_rect box;
    box.x      = x1;
    box.y      = y1;
    box.width  = x2 - x1;
    box.height = y2 - y1;
    if (box.width <= 0 || box.height <= 0) {
        return -1;
    }

    /* 线宽为正值：画空心矩形边框（与原版 rectangle(..., 3) 等价） */
    imrectangle(src, box, colorArray[(unsigned char)colour], tl);
    return 0;
}

int main(int argc, char **argv) {
    int ret = -1;

    if (argc != 3) {
        printf("%s <model_path> <image_path>\n", argv[0]);
        return -1;
    }

    const char *model_path = argv[1];
    const char *image_path = argv[2];

    /* 统一出口时即使未初始化也能安全释放：结构体全零，fd 置 -1 */
    person_detect_ctx ctx;
    memset(&ctx, 0, sizeof(ctx));

    rga_image_t src;
    memset(&src, 0, sizeof(src));
    src.fd = -1;

    unsigned char *px = NULL; /* 结果图拷出缓冲 */
    int img_width     = 0;
    int img_height    = 0;

    detect_result_group_t detect_result_group;
    memset(&detect_result_group, 0, sizeof(detect_result_group));

    struct timeval start;
    struct timeval end;

    /* 1. 读图：stb 解码成紧凑 RGB888 */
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

    /* 3. 模型初始化：张量内存在 init 中一次性分配并绑定 */
    ret = person_detect_init(&ctx, model_path);
    if (ret != 0) {
        printf("person_detect_init failed, ret=%d\n", ret);
        goto out;
    }

    /* 4. 推理：源缓冲直接喂，letter_box 内部一次 RGA 完成缩放 + 补边 */
    gettimeofday(&start, NULL);
    ret = person_detect_run(&ctx, &src, &detect_result_group);
    gettimeofday(&end, NULL);
    printf("time_use is %f, ret=%d, count=%d\n",
        ((end.tv_sec - start.tv_sec) * 1000000 + (end.tv_usec - start.tv_usec)) / 1000.0f, ret,
        detect_result_group.count);
    if (ret != 0) {
        printf("person_detect_run failed\n");
        goto out;
    }

    /* 5. 画出检测框 */
    for (int i = 0; i < detect_result_group.count; i++) {
        detect_result_t *det_result = &(detect_result_group.results[i]);
        if (det_result->prop < 0.4) {
            continue;
        }

        char text[256];
        snprintf(text, sizeof(text), "%s %.1f%%", det_result->name, det_result->prop * 100);
        printf("%s @ (%d %d %d %d) %f\n", det_result->name, det_result->box.left, det_result->box.top,
            det_result->box.right, det_result->box.bottom, det_result->prop);

        plot_one_box(src.rga_buf, det_result->box.left, det_result->box.top, det_result->box.right,
            det_result->box.bottom, text, i % 10);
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
    person_detect_release(&ctx);
    return ret;
}
