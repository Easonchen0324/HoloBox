/**
 ******************************************************************************
 * @file        main.c
 * @author      正点原子团队(ALIENTEK)
 * @version     V1.0
 * @date        2025-01-01
 * @brief       HoloBox 启动与 LVGL 显示验证
 * @license     Copyright (c) 2020-2032, 广州市星翼电子科技有限公司
 ******************************************************************************
 * @attention
 * 
 * 实验平台:正点原子 ESP32-S3 开发板
 * 在线视频:www.yuanzige.com
 * 技术论坛:www.openedv.com
 * 公司网址:www.alientek.com
 * 购买地址:openedv.taobao.com
 ******************************************************************************
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"
#include "nvs_flash.h"
#include "led.h"
#include "myiic.h"
#include "my_spi.h"
#include "spilcd.h"
#include "xl9555.h"
#include "lvgl.h"
#include "lvgl_port.h"

/* 每 5 毫秒给 LVGL 处理一次定时器和重绘的机会。 */
#define UI_SERVICE_INTERVAL_MS 5

/* 延续板载 LED 每半秒翻转的行为，同时触发一次小区域重绘。 */
#define DISPLAY_TEST_INTERVAL_MS 500

/**
 * @brief 更新进度条，验证局部刷新，并保持板载 LED 心跳。
 * @param timer LVGL 定时器，其 user_data 指向验证页上的进度条。
 * @return 无。回调与界面绘制运行在同一任务。
 */
static void update_display_test(lv_timer_t *timer)
{
    lv_obj_t *bar = timer->user_data;
    const int32_t current_value = lv_bar_get_value(bar);

    lv_bar_set_value(bar, current_value >= 100 ? 0 : current_value + 10, LV_ANIM_OFF);
    LED0_TOGGLE();
}

/**
 * @brief 创建显示验证页，用文字、三原色色块和进度条检查屏幕绘制。
 * @return 无。创建后保持界面与验证定时器在运行期间有效。
 */
static void create_display_test_screen(void)
{
    lv_obj_t *screen = lv_scr_act();
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x071C29), 0);

    lv_obj_t *title = lv_label_create(screen);
    lv_label_set_text(title, "HoloBox");
    lv_obj_set_style_text_color(title, lv_color_hex(0xE1F8FF), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 42);

    lv_obj_t *subtitle = lv_label_create(screen);
    lv_label_set_text(subtitle, "LVGL display test");
    lv_obj_set_style_text_color(subtitle, lv_color_hex(0x96B6C4), 0);
    lv_obj_align(subtitle, LV_ALIGN_TOP_MID, 0, 68);

    /* 纯红、绿、蓝便于现场检查 RGB565 字节序和色彩通道。 */
    const uint32_t test_colors[] = {0xFF0000, 0x00FF00, 0x0000FF};
    for (int32_t index = 0; index < 3; ++index)
    {
        lv_obj_t *swatch = lv_obj_create(screen);
        lv_obj_remove_style_all(swatch);
        lv_obj_set_size(swatch, 32, 20);
        lv_obj_set_style_bg_color(swatch, lv_color_hex(test_colors[index]), 0);
        lv_obj_set_style_bg_opa(swatch, LV_OPA_COVER, 0);
        lv_obj_align(swatch, LV_ALIGN_CENTER, (index - 1) * 44, 0);
    }

    lv_obj_t *bar = lv_bar_create(screen);
    lv_obj_set_size(bar, 140, 8);
    lv_obj_align(bar, LV_ALIGN_CENTER, 0, 42);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0x28C8B0), LV_PART_INDICATOR);
    lv_bar_set_value(bar, 0, LV_ANIM_OFF);
    lv_timer_t *test_timer = lv_timer_create(update_display_test, DISPLAY_TEST_INTERVAL_MS, bar);
    ESP_ERROR_CHECK(test_timer ? ESP_OK : ESP_ERR_NO_MEM);
}

/**
 * @brief 初始化硬件并在同一任务中创建界面、调度 LVGL。
 * @return 无。正常启动后持续处理显示事件。
 */
void app_main(void)
{
    esp_err_t result = nvs_flash_init();
    if (result == ESP_ERR_NVS_NO_FREE_PAGES || result == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_ERROR_CHECK(nvs_flash_erase());
        result = nvs_flash_init();
    }
    ESP_ERROR_CHECK(result);

    led_init();
    my_spi_init();
    myiic_init();
    xl9555_init();
    ESP_ERROR_CHECK(spilcd_init());

    holobox_lvgl_init();
    create_display_test_screen();

    while (1)
    {
        lv_timer_handler();
        vTaskDelay(pdMS_TO_TICKS(UI_SERVICE_INTERVAL_MS));
    }
}
