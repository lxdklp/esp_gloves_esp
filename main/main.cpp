#include "ble_app.hpp"
#include "common.hpp"
#include "gatt_svc.hpp"
#include "gap.hpp"
#include "nvs_helper.hpp"
#include "sensor_data.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "host/ble_gap.h"

// BLE数据发送任务（从缓存读取并发送）
void ble_notify_task(void* pvParameters) {
    ESP_LOGI(TAG, "BLE通知任务已启动");
    
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(100));  // 10Hz发送频率
        
        // 查找所有已连接的设备
        ble_gap_conn_desc desc;
        for (uint16_t handle = 0; handle < 10; handle++) {
            if (ble_gap_conn_find(handle, &desc) == 0) {
                // 从缓存读取数据并发送
                BleGattManager::instance().send_sensor_data_notify(handle);
            }
        }
    }
}

extern "C" void app_main(void) {
    ESP_LOGI(TAG, "ESP Gloves 正在启动");
    
    // 初始化 NVS
    if (!nvs_init()) {
        ESP_LOGE(TAG, "NVS 初始化失败");
        return;
    }
    ESP_LOGI(TAG, "NVS 初始化成功");
    
    // 初始化传感器系统（MPU6050 + 数据采集任务）
    esp_err_t sensor_ret = init_sensor_system();
    if (sensor_ret != ESP_OK) {
        ESP_LOGW(TAG, "传感器系统初始化失败，将使用模拟数据");
    } else {
        ESP_LOGI(TAG, "传感器系统初始化成功");
    }
    
    // 获取 BLE 应用实例
    auto& app = BleApplication::instance();
    // 运行 BLE 应用
    int rc = app.run();
    if (rc != 0) {
        ESP_LOGE(TAG, "蓝牙启动失败: %d", rc);
        return;
    }
    ESP_LOGI(TAG, "蓝牙初始化成功");
    
    // 启动BLE通知任务（从传感器缓存读取数据并发送）
    xTaskCreate(
        ble_notify_task,
        "ble_notify",
        4096,
        nullptr,
        5,
        nullptr
    );
    ESP_LOGI(TAG, "BLE通知任务已启动");
}
