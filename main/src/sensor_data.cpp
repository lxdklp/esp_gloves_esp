#include "sensor_data.hpp"
#include "esp_random.h"
#include "esp_log.h"

static const char *TAG_SENSOR = "SensorData";

// 生成随机传感器数据（9个100-1000之间的随机数）
std::array<uint16_t, 9> get_sensor_data() {
    std::array<uint16_t, 9> data;
    for (int i = 0; i < 9; i++) {
        // 生成100-1000之间的随机数
        uint32_t random_val = esp_random();
        data[i] = 100 + (random_val % 901); // 100 + (0-900) = 100-1000
    }
    ESP_LOGD(
        TAG_SENSOR,
        "生成传感器数据: [%d, %d, %d, %d, %d, %d, %d, %d, %d]",
        data[0], data[1], data[2], data[3], data[4], data[5], data[6], data[7], data[8]
    );
    return data;
}
