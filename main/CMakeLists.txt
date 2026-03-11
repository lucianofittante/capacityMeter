idf_component_register(
    SRCS
        "main.c"
        "tca9548a.c"
        "ina226.c"
        "ntc.c"
    INCLUDE_DIRS "."
    REQUIRES driver nvs_flash esp_wifi mqtt esp_adc
)
