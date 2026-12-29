#!/bin/sh
# Runs the host unit tests. Needs a C++ compiler and the ESP-IDF cJSON sources.
set -e
cd "$(dirname "$0")"

c++ -std=gnu++17 -Wall -I../../include test_loginguard.cpp -o /tmp/test_loginguard
/tmp/test_loginguard

c++ -std=gnu++17 -Wall -I../../include test_hmframe.cpp ../../src/hmframe.cpp ../../src/streamparser.cpp -o /tmp/test_hmframe
/tmp/test_hmframe

IDF="${IDF_PATH:-$HOME/.platformio/packages/framework-espidf}"
CJSON="$IDF/components/json/cJSON"
c++ -std=gnu++17 -Wall -I../../include -I"$CJSON" test_updatehelpers.cpp "$CJSON/cJSON.c" -o /tmp/test_updatehelpers
/tmp/test_updatehelpers release_upstream.json
c++ -std=gnu++17 -Wall -I../../include -I"$CJSON" test_settingshelpers.cpp "$CJSON/cJSON.c" -o /tmp/test_settingshelpers
/tmp/test_settingshelpers

# The sanitizers report reads and writes outside of a buffer, which plain tests would miss
SAN="-g -fsanitize=address,undefined -fno-sanitize-recover=all"
c++ -std=gnu++17 -Wall $SAN -I../../include test_rawuart.cpp ../../src/hmframe.cpp -o /tmp/test_rawuart
/tmp/test_rawuart
c++ -std=gnu++17 -Wall $SAN -I../../include test_uploadhelpers.cpp -o /tmp/test_uploadhelpers
/tmp/test_uploadhelpers
c++ -std=gnu++17 -Wall $SAN -I../../include test_radioframes.cpp ../../src/hmframe.cpp ../../src/streamparser.cpp -o /tmp/test_radioframes
/tmp/test_radioframes
