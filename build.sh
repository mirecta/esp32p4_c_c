#!/bin/bash
# Use the ESP-IDF 5.5.4 that angry-game-p4 already downloaded
export IDF_PATH=/home/miro/git/angry-game-p4/firmware/.embuild/espressif/esp-idf/v5.5.4

source "$IDF_PATH/export.sh"

# Pass any args through (e.g. build, flash, monitor, set-target esp32p4)
idf.py "$@"
