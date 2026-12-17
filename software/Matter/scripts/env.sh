# source this file in WSL:  source scripts/env.sh
export IDF_PATH="${IDF_PATH:-$HOME/esp/esp-idf}"
export ESP_MATTER_PATH="${ESP_MATTER_PATH:-$HOME/esp/esp-matter}"
# esp-matter's export.sh sources the IDF export, activates the Python env and sets up the Matter environment
source "$IDF_PATH/export.sh" > /dev/null
source "$ESP_MATTER_PATH/export.sh" > /dev/null
export IDF_CCACHE_ENABLE=1
