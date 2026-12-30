#include <stdio.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/dma-buf.h>

#include "rga_wrapper.h"
#include "display_pro.h"

#define IMAGE_PATH "720X1280.bgr"
#define IMG_WIDTH  720
#define IMG_HEIGHT 1280
#define IMG_BPP    3
#define IMAGE_SIZE ((size_t)IMG_WIDTH * IMG_HEIGHT * IMG_BPP)

#define NUM_WINDOWS 3
#define WIN_WIDTH   252
#define WIN_HEIGHT  448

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

int main(int argc, char *argv[])
{
    int ret = -1;
    int src_fd = -1;
    void *src_buf = NULL;
    display_t display = {0};
    display_dmabuf_frame_t frame = {0};

    // 三个窗口错位叠加，左上角的窗口在最前面
    window_t windows[NUM_WINDOWS] = {
        {2,  80,  40, WIN_WIDTH, WIN_HEIGHT},
        {1, 272,  76, WIN_WIDTH, WIN_HEIGHT},
        {0, 464, 112, WIN_WIDTH, WIN_HEIGHT},
    };

    signal(SIGINT, stop_display);
    signal(SIGTERM, stop_display);

    // 初始化屏幕和主图层
    if (0 != screen_init()) {
        fprintf(stderr, "屏幕初始化失败\n");
        return -1;
    }
    if (0 != screen_info(&display.width, &display.height, NULL) ||
        0 != uiLayer_init_pro(&display)) {
        fprintf(stderr, "主图层初始化失败\n");
        goto cleanup;
    }

    // 三个窗口共用一张测试图
    if (0 != alloc_dmabuf(IMAGE_SIZE, &src_fd, &src_buf)) {
        perror("申请DMA缓冲区失败");
        goto cleanup;
    }
    if (0 != load_test_image(src_fd, src_buf)) {
        goto cleanup;
    }

    frame.dmabuf_fd = src_fd;
    frame.width = IMG_WIDTH;
    frame.height = IMG_HEIGHT;
    frame.pitch_bytes = IMG_WIDTH * IMG_BPP;
    frame.rga_format = RK_FORMAT_BGR_888;

    // 添加窗口并登记图像
    for (int i = 0; i < NUM_WINDOWS; i++) {
        int win_chn = add_window_to(UILAYER, &windows[i]);
        if (win_chn < 0 || 0 != uiLayer_commit_pro(win_chn, &frame)) {
            fprintf(stderr, "窗口%d初始化失败\n", i);
            goto cleanup;
        }
    }

    // 使用RGA合成后一次显示
    int err = uiLayer_refresh_pro();
    if (err != 0) {
        fprintf(stderr, "窗口显示失败：%s\n", strerror(-err));
        goto cleanup;
    }
    printf("Primary显示：%dx%d，%d个窗口，按Ctrl+C退出\n",
           display.width, display.height, NUM_WINDOWS);
    while (running) {
        sleep(1);
    }
    ret = 0;

cleanup:
    screen_exit();
    if (src_fd >= 0) {
        munmap(src_buf, IMAGE_SIZE);
        close(src_fd);
    }
    return ret;
}
