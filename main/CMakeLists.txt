file(GLOB_RECURSE srcs "main.cpp" "src/*.cpp")

idf_component_register(
    SRCS ${srcs}
    PRIV_REQUIRES
        bt
        nvs_flash
        driver
        esp_driver_gpio
        esp_driver_i2c
        esp_system
    INCLUDE_DIRS "./include"
)

target_compile_options(${COMPONENT_LIB} PRIVATE -std=gnu++2b)

