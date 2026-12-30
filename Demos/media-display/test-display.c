#include <stdio.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/dma-buf.h>

#include "rga_wrapper.h"
#include "display.h"

#define IMAGE_PATH "720X1280.bgr"
#define IMG_WIDTH  720
#define IMG_HEIGHT 1280
#define IMG_BPP    3
#define IMAGE_SIZE ((size_t)IMG_WIDTH * IMG_HEIGHT * IMG_BPP)

static volatile sig_atomic_t running = 1;

static void stop_display(int sig)
{
    running = 0;
}

// 将BGR图片读入DMA缓冲区
static int load_test_image(int fd, void *buf)
{
    FILE *fp = fopen(IMAGE_PATH, "rb");
    if (!fp) {
        perror(IMAGE_PATH);
        return -1;
    }

    struct dma_buf_sync sync = { .flags = DMA_BUF_SYNC_START | DMA_BUF_SYNC_WRITE };
    if (ioctl(fd, DMA_BUF_IOCTL_SYNC, &sync) != 0) {
        perror("同步源图像失败");
        fclose(fp);
        return -1;
    }

    size_t size = fread(buf, 1, IMAGE_SIZE, fp);
    fclose(fp);
    sync.flags = DMA_BUF_SYNC_END | DMA_BUF_SYNC_WRITE;
    if (ioctl(fd, DMA_BUF_IOCTL_SYNC, &sync) != 0) {
        perror("同步源图像失败");
        return -1;
    }
    if (size != IMAGE_SIZE) {
        fprintf(stderr, "图片数据不完整\n");
        return -1;
    }
    return 0;
}

// 使用RGA缩放到屏幕大小，并转换为BGRX8888
static int prepare_display_buffer(int src_fd, int dst_fd, int width, int height)
{
    Image src = {0}, dst = {0};
    src.fmt = RK_FORMAT_BGR_888;
    src.width = IMG_WIDTH;
    src.height = IMG_HEIGHT;
    src.hor_stride = IMG_WIDTH;
    src.ver_stride = IMG_HEIGHT;
    src.fd = src_fd;

    dst.fmt = RK_FORMAT_BGRX_8888;
    dst.width = width;
    dst.height = height;
    dst.hor_stride = width;
    dst.ver_stride = height;
    dst.fd = dst_fd;

    return srcImg_ConvertTo_dstImg(&dst, &src);
}

int main(int argc, char *argv[])
{
    int ret = -1;
    int width, height;
    int src_fd = -1, dst_fd = -1;
    void *src_buf = NULL, *dst_buf = NULL;

    signal(SIGINT, stop_display);
    signal(SIGTERM, stop_display);

    // 初始化主图层
    int err = display_primary_init();
    if (err != 0) {
        fprintf(stderr, "主图层初始化失败：%s\n", strerror(-err));
        return -1;
    }
    display_primary_get_size(&width, &height);
    size_t dst_size = (size_t)width * height * 4;

    // 申请连续内存
    if (0 != alloc_dmabuf(IMAGE_SIZE, &src_fd, &src_buf) ||
        0 != alloc_dmabuf(dst_size, &dst_fd, &dst_buf)) {
        perror("申请DMA缓冲区失败");
        goto cleanup;
    }

    if (0 != load_test_image(src_fd, src_buf)) {
        goto cleanup;
    }
    if (0 != prepare_display_buffer(src_fd, dst_fd, width, height)) {
        fprintf(stderr, "RGA缩放失败\n");
        goto cleanup;
    }

    // 缩放完成后释放原图
    munmap(src_buf, IMAGE_SIZE);
    close(src_fd);
    src_fd = -1;

    // 在主图层全屏显示
    err = display_primary_commit(dst_fd, width, height, DISPLAY_FMT_XRGB8888, width * 4);
    if (err != 0) {
        fprintf(stderr, "主图层显示失败：%s\n", strerror(-err));
        goto cleanup;
    }
    printf("Primary全屏显示：%dx%d，按Ctrl+C退出\n", width, height);
    while (running) {
        sleep(1);
    }
    ret = 0;

cleanup:
    display_primary_uninit();
    if (src_fd >= 0) {
        munmap(src_buf, IMAGE_SIZE);
        close(src_fd);
    }
    if (dst_fd >= 0) {
        munmap(dst_buf, dst_size);
        close(dst_fd);
    }
    return ret;
}
