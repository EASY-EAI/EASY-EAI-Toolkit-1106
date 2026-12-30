#include "lvgl_fb.h"
#include "lvgl.h"

#include <fcntl.h>
#include <linux/fb.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>

#if LV_COLOR_DEPTH != 32
#error "This demo requires the supplied LVGL library built with LV_COLOR_DEPTH=32"
#endif

static int fb_fd = -1;
static uint8_t *fb_memory;
static struct fb_fix_screeninfo fb_fix;
static struct fb_var_screeninfo fb_var;
static lv_color_t *draw_memory;
static lv_disp_draw_buf_t draw_buffer;
static lv_disp_drv_t display_driver;
static lv_disp_t *display;

static void framebuffer_flush(lv_disp_drv_t *driver,
                              const lv_area_t *area, lv_color_t *pixels)
{
    /* area 是本次需要重绘的矩形，先裁剪到屏幕可见范围。 */
    const int32_t x1 = area->x1 < 0 ? 0 : area->x1;
    const int32_t y1 = area->y1 < 0 ? 0 : area->y1;
    const int32_t x2 = area->x2 >= (int32_t)fb_var.xres
                       ? (int32_t)fb_var.xres - 1 : area->x2;
    const int32_t y2 = area->y2 >= (int32_t)fb_var.yres
                       ? (int32_t)fb_var.yres - 1 : area->y2;

    if (x1 <= x2 && y1 <= y2) {
        const size_t source_width = (size_t)(area->x2 - area->x1 + 1);
        const lv_color_t *source = pixels
            + (size_t)(y1 - area->y1) * source_width + (x1 - area->x1);

        for (int32_t y = y1; y <= y2; ++y) {
            /* 按驱动提供的行跨度和显示偏移定位显存，不能假定每行紧密排列。 */
            const size_t offset = (size_t)(y + fb_var.yoffset) * fb_fix.line_length
                                + (size_t)(x1 + fb_var.xoffset) * sizeof(lv_color_t);
            memcpy(fb_memory + offset, source,
                   (size_t)(x2 - x1 + 1) * sizeof(lv_color_t));
            source += source_width;
        }
    }
    /* 像素复制完成，通知 LVGL 可以再次使用这块绘图缓冲区。 */
    lv_disp_flush_ready(driver);
}

int lvgl_fb_init(const char *device)
{
    fb_fd = open(device, O_RDWR);
    if (fb_fd < 0) {
        perror(device);
        return -1;
    }

    /* 开启 framebuffer 显示，使 DRM 输出切换到 fbdev 缓冲区。 */
    if (ioctl(fb_fd, FBIOBLANK, FB_BLANK_UNBLANK) < 0) {
        perror("Unblank framebuffer");
        goto fail;
    }

    /* 查询实际分辨率、像素格式、显存大小和每行字节数。 */
    if (ioctl(fb_fd, FBIOGET_FSCREENINFO, &fb_fix) < 0 ||
        ioctl(fb_fd, FBIOGET_VSCREENINFO, &fb_var) < 0) {
        perror("Read framebuffer information");
        goto fail;
    }

    /* 库采用 32 位颜色，显存格式必须与直接复制的 LVGL 像素格式一致。 */
    if (fb_var.bits_per_pixel != 32 || fb_var.red.offset != 16 ||
        fb_var.green.offset != 8 || fb_var.blue.offset != 0 ||
        fb_var.red.length != 8 || fb_var.green.length != 8 ||
        fb_var.blue.length != 8 || fb_var.red.msb_right ||
        fb_var.green.msb_right || fb_var.blue.msb_right ||
        fb_var.nonstd || fb_fix.type != FB_TYPE_PACKED_PIXELS ||
        fb_fix.visual != FB_VISUAL_TRUECOLOR) {
        fprintf(stderr, "%s: expected a 32-bit XRGB8888/ARGB8888 framebuffer\n",
                device);
        goto fail;
    }

    const uint64_t row_bytes = ((uint64_t)fb_var.xoffset + fb_var.xres) * 4;
    const uint64_t end_offset =
        ((uint64_t)fb_var.yoffset + fb_var.yres - 1) * fb_fix.line_length + row_bytes;
    if (!fb_var.xres || !fb_var.yres || fb_var.xres > 32767 ||
        fb_var.yres > 32767 || row_bytes > fb_fix.line_length ||
        end_offset > fb_fix.smem_len) {
        fprintf(stderr, "%s: invalid framebuffer dimensions or memory size\n", device);
        goto fail;
    }

    /* 把 framebuffer 显存映射到应用地址空间，后续可直接复制像素。 */
    fb_memory = mmap(NULL, fb_fix.smem_len, PROT_READ | PROT_WRITE,
                     MAP_SHARED, fb_fd, 0);
    if (fb_memory == MAP_FAILED) {
        fb_memory = NULL;
        perror("Map framebuffer");
        goto fail;
    }

    /* 另分配最多 60 行绘图缓冲区；LVGL 分块绘制后，再复制到显存。 */
    const uint32_t rows = fb_var.yres < 60 ? fb_var.yres : 60;
    draw_memory = calloc((size_t)fb_var.xres * rows, sizeof(*draw_memory));
    if (!draw_memory) {
        perror("Allocate LVGL draw buffer");
        goto fail;
    }
    lv_disp_draw_buf_init(&draw_buffer, draw_memory, NULL, fb_var.xres * rows);
    /* 告诉 LVGL 屏幕尺寸、绘图缓冲区，以及实际输出像素的回调函数。 */
    lv_disp_drv_init(&display_driver);
    display_driver.hor_res = (lv_coord_t)fb_var.xres;
    display_driver.ver_res = (lv_coord_t)fb_var.yres;
    display_driver.draw_buf = &draw_buffer;
    display_driver.flush_cb = framebuffer_flush;
    display = lv_disp_drv_register(&display_driver);
    if (!display) {
        fprintf(stderr, "Cannot register LVGL display\n");
        goto fail;
    }

    return 0;

fail:
    lvgl_fb_exit();
    return -1;
}

void lvgl_fb_exit(void)
{
    if (display) {
        lv_disp_remove(display);
        display = NULL;
    }
    free(draw_memory);
    draw_memory = NULL;
    if (fb_memory) {
        munmap(fb_memory, fb_fix.smem_len);
        fb_memory = NULL;
    }
    if (fb_fd >= 0) {
        close(fb_fd);
        fb_fd = -1;
    }
}
