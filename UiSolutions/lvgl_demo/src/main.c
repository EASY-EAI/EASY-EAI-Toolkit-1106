#include "lvgl.h"
#include "lvgl_fb.h"

#include <stdint.h>
#include <time.h>

#if !LV_TICK_CUSTOM
/* 获取单调递增的毫秒数，不受系统日期调整影响 */
static uint64_t monotonic_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000U + (uint64_t)ts.tv_nsec / 1000000U;
}
#endif

/* 初始化 LVGL，打开 /dev/fb0 并注册显示驱动 */
static int init_display(void)
{
    lv_init();
    return lvgl_fb_init("/dev/fb0");
}

/* 持续处理计时和画面更新，一般不需要修改 */
static void run_loop(void)
{
#if !LV_TICK_CUSTOM
    uint64_t last_ms = monotonic_ms();
#endif
    /* 每轮休眠约 5 ms，避免空转；这不是屏幕的刷新周期 */
    const struct timespec delay = {.tv_sec = 0, .tv_nsec = 5000000};
    for (;;) {
#if !LV_TICK_CUSTOM
        /* 当前库使用应用计时：把实际经过的毫秒数交给 LVGL */
        const uint64_t now_ms = monotonic_ms();
        lv_tick_inc((uint32_t)(now_ms - last_ms));
        last_ms = now_ms;
#endif
        /* 处理到期任务和需要重绘的区域，刷新时会调用显示驱动 */
        lv_timer_handler();
        nanosleep(&delay, NULL);
    }
}

/* UI设计 */
static void create_ui(void)
{
    lv_obj_t *screen = lv_scr_act();
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x1C3048), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "EASY EAI");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(0xA2C338), 0);
    lv_obj_set_style_text_letter_space(title, 2, 0);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -48);

    lv_obj_t *button = lv_btn_create(screen);
    lv_obj_set_size(button, 240, 64);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x31516F), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(button, 12, 0);
    lv_obj_set_style_border_width(button, 0, 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    lv_obj_align_to(button, title, LV_ALIGN_OUT_BOTTOM_MID, 0, 32);

    lv_obj_t *button_label = lv_label_create(button);
    lv_label_set_text(button_label, "LVGL ready");
    lv_obj_set_style_text_font(button_label, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(button_label, lv_color_white(), 0);
    lv_obj_center(button_label);
}

int main(void)
{
    if (init_display() < 0)
        return 1;

    create_ui();
    run_loop();

    return 0;
}
