/**
 * @file  test-face-detect.cpp
 * @brief 人脸检测示例：读取图片、执行检测、绘制人脸框与关键点并保存结果。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include <vector>

#include <rga/im2d.h>

#include "face_detect.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

/** @brief 调色板：RGB888 颜色，按检测序号轮流使用。 */
static uint32_t colorArray[10] = {
    0x00FF00,  /**< 绿 */
    0x0000FF,  /**< 蓝 */
    0xFF0000,  /**< 红 */
    0x00FFFF,  /**< 青 */
    0xFF00FF,  /**< 品红 */
    0xFFFF00,  /**< 黄 */
    0xFF7F00,  /**< 橙 */
    0x8B00FF,  /**< 紫 */
    0x00CED1,  /**< 深青 */
    0xFF69B4,  /**< 粉 */
};

/**
 * @brief 在 RGB888 图像上画人脸框（im2d 硬件绘制）。
 * @param[in] src    图像缓冲（RGB888）。
 * @param[in] x      框左上角 X 坐标。
 * @param[in] y      框左上角 Y 坐标。
 * @param[in] w      框宽度。
 * @param[in] h      框高度。
 * @param[in] colour 调色板索引。
 * @return 0 成功，-1 参数非法。
 */
static int plot_one_box(rga_buffer_t src, int x, int y, int w, int h, char colour) {
    im_rect box;
    box.x      = x;
    box.y      = y;
    box.width  = w;
    box.height = h;
    if (box.width <= 0 || box.height <= 0) {
        return -1;
    }

    /* 线宽与 fire_detect demo 保持一致 */
    int tl = (int)(0.002f * (src.width + src.height) / 2.0f + 0.5f) + 1;
    if (tl < 2) {
        tl = 2; /* RGA2 画不了宽/高为 1 像素的线，下限取 2 */
    }

    imrectangle(src, box, colorArray[(unsigned char)colour], tl);
    return 0;
}

/**
 * @brief 画单个关键点（im2d 无圆形接口，用小方块填充代替）。
 * @param[in] src    图像缓冲（RGB888）。
 * @param[in] cx     关键点 X 坐标。
 * @param[in] cy     关键点 Y 坐标。
 * @param[in] colour 调色板索引。
 */
static void plot_landmark(rga_buffer_t src, int cx, int cy, char colour) {
    const int r = 2;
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
    if (dot.x + dot.width > src.width) {
        dot.width = src.width - dot.x;
    }
    if (dot.y + dot.height > src.height) {
        dot.height = src.height - dot.y;
    }
    if (dot.width <= 0 || dot.height <= 0) {
        return;
    }

    imfill(src, dot, colorArray[(unsigned char)colour]);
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

    face_detect_ctx ctx;
    memset(&ctx, 0, sizeof(ctx)); /* 统一出口时即使未初始化也能安全释放 */

    rga_image_t src;
    memset(&src, 0, sizeof(src));
    src.fd = -1;

    unsigned char *px  = NULL; /* stb 解码缓冲 */
    unsigned char *out = NULL; /* 结果图拷出缓冲 */
    std::vector<det> result;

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

    /* 3. 模型初始化：张量内存在 init 中一次性分配并绑定 */
    ret = face_detect_init(&ctx, "face_detect.model");
    if (ret != 0) {
        printf("face_detect_init failed, ret=%d\n", ret);
        goto out;
    }

    /* 4. 推理 */
    gettimeofday(&start, NULL);
    ret = face_detect_run(&ctx, &src, result);
    gettimeofday(&end, NULL);
    time_use = (end.tv_sec - start.tv_sec) * 1000000 + (end.tv_usec - start.tv_usec);
    printf("time_use is %f, ret=%d\n", time_use / 1000, ret);
    if (ret < 0) {
        printf("face_detect_run failed\n");
        goto out;
    }

    printf("face num:%d\n", (int)result.size());

    /* 5. 画人脸框与 5 个关键点（im2d 硬件绘制） */
    for (int i = 0; i < (int)result.size(); i++) {
        int x = (int)(result[i].box.x);
        int y = (int)(result[i].box.y);
        int w = (int)(result[i].box.width);
        int h = (int)(result[i].box.height);

        printf("face %d @ (%d %d %d %d) %f\n", i, x, y, x + w, y + h, result[i].score);

        plot_one_box(src.rga_buf, x, y, w, h, i % 10);

        for (int j = 0; j < (int)result[i].landmarks.size(); ++j) {
            plot_landmark(src.rga_buf, (int)result[i].landmarks[j].x, (int)result[i].landmarks[j].y, i % 10);
        }
    }

    /* 6. 拷出到紧凑缓冲并保存结果图（内部含 cache 同步与 stride 处理） */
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
    face_detect_release(&ctx);
    return ret;
}
