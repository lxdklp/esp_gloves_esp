#include "ble_app.hpp"
#include "common.hpp"
#include "gatt_svc.hpp"
#include "gap.hpp"
#include "nvs_helper.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "host/ble_gap.h"

// 传感器数据发送任务
void sensor_data_task(void* pvParameters) {
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(100));
        ble_gap_conn_desc desc;
        int rc = ble_gap_conn_find_by_addr(nullptr, &desc);
        if (rc != 0) {
            uint16_t conn_handles[4];
            int num_conns;
            rc = ble_gap_conn_find_by_addr(nullptr, &desc);
            for (uint16_t handle = 0; handle < 10; handle++) {
                if (ble_gap_conn_find(handle, &desc) == 0) {
                    BleGattManager::instance().send_sensor_data_notify(handle);
                }
            }
        } else {
            BleGattManager::instance().send_sensor_data_notify(desc.conn_handle);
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
    
    // 获取 BLE 应用实例
    auto& app = BleApplication::instance();
    // 运行 BLE 应用
    int rc = app.run();
    if (rc != 0) {
        ESP_LOGE(TAG, "蓝牙启动失败: %d", rc);
        return;
    }
    ESP_LOGI(TAG, "蓝牙初始化成功");
    // 传感器数据发送任务
    xTaskCreate(
        sensor_data_task,
        "sensor_task",
        4096,
        nullptr,
        5,
        nullptr
    );
    ESP_LOGI(TAG, "传感器数据任务已启动");
}
