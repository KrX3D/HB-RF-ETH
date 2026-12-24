#!/bin/sh
# Runs the host unit tests. Needs a C++ compiler and the ESP-IDF cJSON sources.
set -e
cd "$(dirname "$0")"
IDF="${IDF_PATH:-$HOME/.platformio/packages/framework-espidf}"
CJSON="$IDF/components/json/cJSON"
for name in updatehelpers settingshelpers; do
  c++ -std=gnu++17 -Wall -I../../include -I"$CJSON" "test_$name.cpp" "$CJSON/cJSON.c" -o "/tmp/test_$name"
done
/tmp/test_updatehelpers release_upstream.json
/tmp/test_settingshelpers
