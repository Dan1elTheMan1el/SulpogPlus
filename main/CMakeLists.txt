idf_component_register(
    SRCS
        "app_main.c"
        "nvs_store.c"
        "keystore.c"
        "settings.c"
        "ble_core.c"
        "gatt_config.c"
        "gatt_goplus.c"
        "pgp_crypto.c"
        "led_decode.c"
        "catch_engine.c"
        "stats.c"
        "events.c"
        "display_model.c"
        "display.c"
        "input.c"
        "power.c"
        "battery.c"
        "battery_curve.c"
        "ota.c"
    INCLUDE_DIRS "."
    REQUIRES bt nvs_flash esp_timer mbedtls esp_hw_support esp_lcd esp_adc driver app_update esp_app_format
)
