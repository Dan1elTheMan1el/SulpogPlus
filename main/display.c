#include "display.h"

#include "app_state.h"
#include "battery.h"
#include "board_pins.h"
#include "events.h"
#include "font8x8.h"
#include "gatt_goplus.h"
#include "keystore.h"
#include "log_tags.h"
#include "ota.h"
#include "power.h"
#include "settings.h"
#include "stats.h"

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include <stdio.h>
#include <string.h>

// ---- RGB565, byte-swapped to the panel's wire order ----
static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    uint16_t c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
    return (uint16_t)((c >> 8) | (c << 8));
}
#define COL_BG rgb(0, 0, 0)
#define COL_FG rgb(230, 230, 230)
#define COL_DIM rgb(120, 120, 120)
#define COL_OK rgb(60, 200, 90)
#define COL_WARN rgb(230, 170, 40)
#define COL_ACCENT rgb(80, 150, 240)
#define COL_FLASH rgb(230, 200, 40)

static esp_lcd_panel_handle_t panel;
static uint16_t* fb;  // TFT_W * TFT_H, panel-order
static SemaphoreHandle_t mux;
static int64_t session_start_ms;
static bool ota_armed_banner;

static int64_t now_ms(void) {
    return esp_timer_get_time() / 1000;
}

// ---- framebuffer primitives ----
static void fb_fill(uint16_t c) {
    for (int i = 0; i < TFT_W * TFT_H; i++) {
        fb[i] = c;
    }
}

static void fb_rect(int x, int y, int w, int h, uint16_t c) {
    for (int yy = y; yy < y + h; yy++) {
        if (yy < 0 || yy >= TFT_H) {
            continue;
        }
        for (int xx = x; xx < x + w; xx++) {
            if (xx < 0 || xx >= TFT_W) {
                continue;
            }
            fb[yy * TFT_W + xx] = c;
        }
    }
}

// Draw one glyph at scale s. Returns advance in pixels.
static int fb_char(int x, int y, char ch, int s, uint16_t c) {
    unsigned char uc = (unsigned char)ch;
    if (uc >= 128) {
        uc = '?';
    }
    const unsigned char* g = font8x8_basic[uc];
    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            if (g[row] & (1 << col)) {
                fb_rect(x + col * s, y + row * s, s, s, c);
            }
        }
    }
    return 8 * s + s;  // 1px (scaled) gap between glyphs
}

static void fb_text(int x, int y, const char* str, int s, uint16_t c) {
    int cx = x;
    for (const char* p = str; *p; p++) {
        cx += fb_char(cx, y, *p, s, c);
    }
}

static int text_w(const char* str, int s) {
    return (int)strlen(str) * (8 * s + s);
}

static void fb_text_right(int right_x, int y, const char* str, int s, uint16_t c) {
    fb_text(right_x - text_w(str, s), y, str, s, c);
}

static void flush(void) {
    if (panel) {
        esp_lcd_panel_draw_bitmap(panel, 0, 0, TFT_W, TFT_H, fb);
    }
}

// ---- page rendering (caller holds mux) ----
static const char* catch_mode_name(uint8_t m) {
    switch (m) {
    case CATCH_OFF:
        return "OFF";
    case CATCH_ALL:
        return "ALL";
    case CATCH_NEW_ONLY:
        return "NEW ONLY";
    case CATCH_ALL_BUT_NEW:
        return "ALL BUT NEW";
    default:
        return "?";
    }
}

static void draw_header(const char* title) {
    fb_fill(COL_BG);
    fb_text(6, 4, title, 2, COL_ACCENT);
    fb_rect(6, 24, TFT_W - 12, 2, COL_DIM);
}

static void draw_status(void) {
    draw_header("SULPOG+");

    bool linked = gatt_goplus_is_linked();
    const char* state;
    uint16_t sc;
    if (app_mode() == APP_UNPROVISIONED) {
        state = "SETUP";
        sc = COL_WARN;
    } else if (linked) {
        state = "LINKED";
        sc = COL_OK;
    } else {
        state = "WAITING";
        sc = COL_DIM;
    }
    fb_text(6, 32, state, 2, sc);

    char buf[24];
    snprintf(buf, sizeof(buf), "%d%%", battery_percent());
    fb_text_right(TFT_W - 6, 32, buf, 2, COL_FG);

    stat_counts_t s = stats_session();
    snprintf(buf, sizeof(buf), "CAUGHT %lu", (unsigned long)s.caught);
    fb_text(6, 58, buf, 2, COL_FG);
    snprintf(buf, sizeof(buf), "SPINS  %lu", (unsigned long)s.spins);
    fb_text(6, 80, buf, 2, COL_FG);
    snprintf(buf, sizeof(buf), "FLED   %lu", (unsigned long)s.fled);
    fb_text(6, 102, buf, 2, COL_FG);

    // session timer, right-aligned on the bottom
    int secs = 0;
    if (linked && session_start_ms) {
        secs = (int)((now_ms() - session_start_ms) / 1000);
    }
    snprintf(buf, sizeof(buf), "%d:%02d", secs / 60, secs % 60);
    fb_text_right(TFT_W - 6, 110, buf, 2, COL_DIM);
}

static void draw_totals(void) {
    draw_header("LIFETIME");
    stat_counts_t t = stats_lifetime();
    char buf[24];
    snprintf(buf, sizeof(buf), "CAUGHT %lu", (unsigned long)t.caught);
    fb_text(6, 40, buf, 2, COL_FG);
    snprintf(buf, sizeof(buf), "SPINS  %lu", (unsigned long)t.spins);
    fb_text(6, 68, buf, 2, COL_FG);
    snprintf(buf, sizeof(buf), "FLED   %lu", (unsigned long)t.fled);
    fb_text(6, 96, buf, 2, COL_FG);
}

static void draw_menu(void) {
    draw_header("MENU");
    settings_t st = settings_get();
    char buf[32];
    snprintf(buf, sizeof(buf), "CATCH: %s", catch_mode_name(st.catch_mode));
    fb_text(6, 34, buf, 2, COL_FG);
    fb_text(6, 56, "L-TAP: CHANGE CATCH", 1, COL_DIM);
    fb_text(6, 72, "L-HOLD: UPDATE (OTA)", 1, COL_DIM);
    fb_text(6, 88, "R-HOLD: UNPAIR", 1, COL_DIM);
    if (ota_armed_banner) {
        fb_text(6, 110, "OTA ARMED - USE APP", 1, COL_WARN);
    }
}

static void repaint_locked(void) {
    if (!display_model_awake()) {
        return;
    }
    if (display_model_flash_pending()) {
        fb_fill(COL_FLASH);
        fb_text(10, 54, "NEW POKEMON!", 2, COL_BG);
        flush();
        display_model_clear_flash();
        return;
    }
    switch (display_model_page()) {
    case PAGE_STATUS:
        draw_status();
        break;
    case PAGE_TOTALS:
        draw_totals();
        break;
    case PAGE_MENU:
        draw_menu();
        break;
    default:
        break;
    }
    flush();
}

static void backlight(bool on) {
    gpio_set_level(PIN_TFT_BL, on ? 1 : 0);
}

static void apply_awake_state_locked(void) {
    bool awake = display_model_awake();
    backlight(awake);
    if (awake) {
        repaint_locked();
    }
}

// ---- public: button actions ----
void ui_on_action(ui_action_t action) {
    power_note_activity();
    xSemaphoreTake(mux, portMAX_DELAY);
    ui_effect_t eff = display_model_action(action, now_ms());
    switch (eff) {
    case EFFECT_TOGGLE_CATCH: {
        settings_t st = settings_get();
        st.catch_mode = (uint8_t)((st.catch_mode + 1) % (CATCH_MODE_MAX + 1));
        settings_set(&st);
        break;
    }
    case EFFECT_ARM_OTA:
        ota_request_arm();
        ota_armed_banner = true;
        break;
    case EFFECT_UNPAIR:
        xSemaphoreGive(mux);
        ESP_LOGW(TAG_DISP, "unpair requested");
        keystore_clear();
        app_reboot("unpair");
        return;
    default:
        break;
    }
    apply_awake_state_locked();
    xSemaphoreGive(mux);
}

bool display_awake(void) {
    return display_model_awake();
}

void display_power_off(void) {
    if (mux) {
        xSemaphoreTake(mux, portMAX_DELAY);
    }
    backlight(false);
    if (mux) {
        xSemaphoreGive(mux);
    }
}

// ---- event sink override (declared weak in events.c) ----
void display_on_event(pgp_event_t ev, bool skipped_new) {
    if (!mux) {
        return;
    }
    if (ev == EV_GAME_LINKED) {
        session_start_ms = now_ms();
    }
    xSemaphoreTake(mux, portMAX_DELAY);
    if (skipped_new) {
        display_model_flash(now_ms());
        apply_awake_state_locked();
    } else if (display_model_awake()) {
        repaint_locked();  // refresh counters if the screen happens to be on
    }
    xSemaphoreGive(mux);
}

// ---- periodic tick: time out the screen and tick the session timer ----
static void tick_task(void* arg) {
    (void)arg;
    int last_sec = -1;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(200));
        xSemaphoreTake(mux, portMAX_DELAY);
        if (display_model_tick(now_ms())) {
            // just went dark
            backlight(false);
            ota_armed_banner = false;
        } else if (display_model_awake() && display_model_page() == PAGE_STATUS) {
            int sec = (int)((now_ms() - session_start_ms) / 1000);
            if (sec != last_sec) {
                last_sec = sec;
                repaint_locked();
            }
        }
        xSemaphoreGive(mux);
    }
}

// ---- panel bring-up ----
static void panel_init(void) {
    gpio_config_t bl = {
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = 1ULL << PIN_TFT_BL,
    };
    gpio_config(&bl);
    backlight(false);

    spi_bus_config_t buscfg = {
        .sclk_io_num = PIN_TFT_SCLK,
        .mosi_io_num = PIN_TFT_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = TFT_W * TFT_H * 2 + 16,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO));

    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_io_spi_config_t io_cfg = {
        .dc_gpio_num = PIN_TFT_DC,
        .cs_gpio_num = PIN_TFT_CS,
        .pclk_hz = 26 * 1000 * 1000,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_cfg, &io));

    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = PIN_TFT_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR,
        .bits_per_pixel = 16,
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(io, &panel_cfg, &panel));

    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    esp_lcd_panel_invert_color(panel, true);  // ST7789 panels usually need this
    esp_lcd_panel_swap_xy(panel, true);
    esp_lcd_panel_mirror(panel, true, false);
    esp_lcd_panel_set_gap(panel, TFT_GAP_X, TFT_GAP_Y);
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));
}

void display_init(void) {
    mux = xSemaphoreCreateMutex();
    fb = heap_caps_malloc(TFT_W * TFT_H * sizeof(uint16_t), MALLOC_CAP_DMA);
    if (!fb) {
        ESP_LOGE(TAG_DISP, "framebuffer alloc failed");
        return;
    }
    fb_fill(COL_BG);

    settings_t st = settings_get();
    display_model_init(st.screen_timeout_s);

    panel_init();
    backlight(false);  // start dark; a button press wakes it

    xTaskCreate(tick_task, "disp_tick", 3072, NULL, 4, NULL);
    ESP_LOGI(TAG_DISP, "display ready (%dx%d)", TFT_W, TFT_H);
}
