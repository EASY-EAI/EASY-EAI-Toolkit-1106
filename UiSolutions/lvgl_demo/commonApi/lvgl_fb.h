#ifndef LVGL_FB_H
#define LVGL_FB_H

/* Register a single 32-bit Linux framebuffer as an LVGL 8.2 display. */
int lvgl_fb_init(const char *device);
void lvgl_fb_exit(void);

#endif /* LVGL_FB_H */
