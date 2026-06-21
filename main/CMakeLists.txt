idf_component_register(
    SRCS "main.c" "display.c"
    INCLUDE_DIRS "."
    REQUIRES driver esp_lcd esp_lcd_st7701 esp_hw_support
)
