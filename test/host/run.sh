#!/bin/sh
# Runs the host unit tests. Needs a C++ compiler and the ESP-IDF cJSON sources.
set -e
cd "$(dirname "$0")"
IDF="${IDF_PATH:-$HOME/.platformio/packages/framework-espidf}"
CJSON="$IDF/components/json/cJSON"
c++ -std=gnu++17 -Wall -I../../include -I"$CJSON" test_updatehelpers.cpp "$CJSON/cJSON.c" -o /tmp/test_updatehelpers
/tmp/test_updatehelpers release_upstream.json

# The listener includes ESP-IDF headers. The test defines what it needs, so they can be empty.
STUBS="$(mktemp -d)"
trap 'rm -rf "$STUBS"' EXIT
mkdir -p "$STUBS/lwip/priv" "$STUBS/freertos" "$STUBS/driver"
for h in lwip/opt lwip/inet lwip/ip4_addr lwip/udp lwip/priv/tcpip_priv freertos/FreeRTOS freertos/task freertos/queue \
    driver/uart driver/gpio driver/ledc esp_log; do
    : > "$STUBS/$h.h"
done
c++ -std=gnu++17 -Wall -Wno-sign-compare -g -fsanitize=address -I"$STUBS" -I../../include test_udplistener.cpp ../../src/hmframe.cpp -o /tmp/test_udplistener
/tmp/test_udplistener
