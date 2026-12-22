#ifndef BOARD_PINS_H
#define BOARD_PINS_H

// LILYGO TTGO T-Display (ESP32, ST7789 135x240) pin map.

// Two user buttons, both active-low with on-board pull-ups.
// RIGHT is the wake button: GPIO0 is RTC-capable, so it can wake from deep sleep.
// LEFT is GPIO35, which is input-only (no internal pull; the board provides one).
#define PIN_BTN_RIGHT 0
#define PIN_BTN_LEFT  35

// ST7789 over SPI.
#define PIN_TFT_MOSI 19
#define PIN_TFT_SCLK 18
#define PIN_TFT_CS   5
#define PIN_TFT_DC   16
#define PIN_TFT_RST  23
#define PIN_TFT_BL   4  // backlight, active-high

// Battery sense: GPIO34 (ADC1_CH6) behind a 100k/100k divider, so Vbat = reading * 2.
#define PIN_BAT_ADC  34

// Landscape 240x135. The ST7789 controller is 240x320; the visible panel sits at an
// offset, applied with esp_lcd_panel_set_gap. These offsets may need a small tweak on a
// given board revision.
#define TFT_W       240
#define TFT_H       135
#define TFT_GAP_X   40
#define TFT_GAP_Y   53

#endif /* BOARD_PINS_H */
