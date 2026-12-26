#include "lvgl_port.h"

#include "esp_attr.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "spilcd.h"

#if LV_COLOR_DEPTH != 16
#error "HoloBox requires LVGL RGB565 (LV_COLOR_DEPTH=16)"
#endif

/* 板级驱动最大支持 320 像素一行。20 行局部缓冲占 12.5 KiB 内部 DMA 内存。 */
#define LVGL_MAX_LINE_PIXELS 320
#define LVGL_BUFFER_ROWS 20

/* esp_timer 以微秒计时，LVGL 时基以毫秒计时。 */
#define LVGL_TICK_MS 2
#define MICROSECONDS_PER_MILLISECOND 1000

/* DMA 传输完成前由 SPI 驱动读取，LVGL 在收到回调后才可复用。 */
static DMA_ATTR lv_color_t pixels[LVGL_MAX_LINE_PIXELS * LVGL_BUFFER_ROWS];

/* LVGL 保存这两个对象的地址，注册后须在整个运行期间有效。 */
static lv_disp_draw_buf_t draw_buffer;
static lv_disp_drv_t display_driver;

/**
 * @brief 把一块 RGB565 像素交给 SPI DMA。
 * @param driver LVGL 显示驱动，标识当前正在刷新的绘图缓冲。
 * @param area 待刷新的矩形，LVGL 的右、下坐标包含在区域内。
 * @param color_map LVGL 渲染的像素，传输期间不可复用。
 * @return 无。提交失败时结束这次刷新，让 LVGL 后续可继续绘制。
 */
static void flush_display(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *color_map)
{
#if !LV_COLOR_16_SWAP
    /* SPI 逐字节传输，ST7789 在当前配置下要求 RGB565 的高字节先发。 */
    const size_t pixel_count = (size_t)lv_area_get_width(area) * lv_area_get_height(area);
    for (size_t index = 0; index < pixel_count; ++index)
    {
        color_map[index].full = __builtin_bswap16(color_map[index].full);
    }
#endif

    /* ESP-IDF 的右、下坐标排除在区域外，因此在提交时各加一。 */
    esp_err_t result = esp_lcd_panel_draw_bitmap(panel_handle, area->x1, area->y1,
                                                area->x2 + 1, area->y2 + 1, color_map);
    if (result != ESP_OK)
    {
        ESP_LOGE("holobox_lvgl", "SPI refresh failed: %s", esp_err_to_name(result));
        lv_disp_flush_ready(driver);
    }
}

/**
 * @brief 在 SPI 传输完成中断中把绘图缓冲交还给 LVGL。
 * @param context 注册时传入的 LVGL 显示驱动地址。
 * @return 无。只调用 LVGL 允许在中断中使用的刷新完成接口。
 */
static void finish_flush(void *context)
{
    lv_disp_flush_ready(context);
}

/**
 * @brief 单缓冲刷新尚未结束时让出 CPU，等待 DMA 完成中断。
 * @param driver LVGL 正在等待的显示驱动，本函数无需访问。
 * @return 无。由 LVGL 在显示任务中调用。
 */
static void wait_for_flush(lv_disp_drv_t *driver)
{
    (void)driver;
    vTaskDelay(1);
}

/**
 * @brief 为 LVGL 的定时器和动画提供固定间隔的时基。
 * @param context esp_timer 的回调参数，此处未使用。
 * @return 无。
 */
static void advance_lvgl_tick(void *context)
{
    (void)context;
    lv_tick_inc(LVGL_TICK_MS);
}

/**
 * @brief 将横屏 ST7789 注册为 LVGL 显示设备，并启动毫秒时基。
 * @return 无。初始化失败时由 ESP-IDF 报错终止启动。
 *
 * 调用时面板须已初始化且没有待发送事务。此后由 LVGL 独占屏幕绘制。
 */
void holobox_lvgl_init(void)
{
    lv_init();

    /* 按当前横屏宽度切分区域，1.3 英寸配置也能复用同一份缓冲。 */
    lv_disp_draw_buf_init(&draw_buffer, pixels, NULL, spilcddev.width * LVGL_BUFFER_ROWS);
    lv_disp_drv_init(&display_driver);
    display_driver.hor_res = spilcddev.width;
    display_driver.ver_res = spilcddev.height;
    display_driver.draw_buf = &draw_buffer;
    display_driver.flush_cb = flush_display;
    display_driver.wait_cb = wait_for_flush;

    lv_disp_t *display = lv_disp_drv_register(&display_driver);
    ESP_ERROR_CHECK(display ? ESP_OK : ESP_ERR_NO_MEM);
    spilcd_set_transfer_done_callback(finish_flush, &display_driver);

    const esp_timer_create_args_t tick_config = {
        .callback = advance_lvgl_tick,
        .name = "lvgl_tick",
    };
    esp_timer_handle_t tick_timer;
    ESP_ERROR_CHECK(esp_timer_create(&tick_config, &tick_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(tick_timer, LVGL_TICK_MS * MICROSECONDS_PER_MILLISECOND));
}
