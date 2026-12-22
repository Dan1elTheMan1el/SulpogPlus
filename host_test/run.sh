#!/usr/bin/env bash
# Build and run the host (PC) unit tests. No ESP-IDF needed — pure logic only.
set -e
cd "$(dirname "$0")"
CC=${CC:-gcc}
CFLAGS="-std=gnu11 -Wall -Wextra -Werror -I. -I.. -g -fsanitize=address,undefined"

run() {
    name="$1"
    shift
    echo "== $name"
    $CC $CFLAGS -o "/tmp/$name" "$@"
    "/tmp/$name"
}

# pgp_crypto.c compiles for the PC target (ESP_PLATFORM undefined) against pc/aes.c.
run test_crypto test_crypto.c ../main/pgp_crypto.c pc/aes.c
run test_led_decode test_led_decode.c ../main/led_decode.c
run test_display_model test_display_model.c ../main/display_model.c
run test_battery_curve test_battery_curve.c ../main/battery_curve.c

echo "all host tests passed"
