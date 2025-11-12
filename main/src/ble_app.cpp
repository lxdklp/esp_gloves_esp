#include "ble_app.hpp"
#include "common.hpp"
#include "gap.hpp"
#include "gatt_svc.hpp"
#include "nvs_flash.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

extern "C" void ble_store_config_init(void);

BleApplication& BleApplication::instance() {
    static BleApplication inst;
    return inst;
}

// 初始化并启动 BLE 应用
int BleApplication::run() {
    ESP_LOGI(TAG, "正在启动蓝牙");
    // 初始化 NVS Flash
    int rc = init_nvs();
    if (rc != 0) {
        return rc;
    }
    // 初始化 NimBLE 协议栈
    rc = init_nimble();
    if (rc != 0) {
        return rc;
    }
    // 初始化 GAP 服务
    rc = init_gap();
    if (rc != 0) {
        return rc;
    }
    // 初始化 GATT 服务
    rc = init_gatt();
    if (rc != 0) {
        return rc;
    }
    // 配置 NimBLE 主机
    configure_nimble_host();
    // 启动 NimBLE 主机任务
    start_nimble_host_task();
    ESP_LOGI(TAG, "蓝牙启动成功");
    return 0;
}

// 设置任务配置
void BleApplication::set_task_config(const TaskConfig& config) {
    task_config_ = config;
    ESP_LOGI(
        TAG,
        "任务配置已更新: stack_size=%lu priority=%u",
        config.stack_size,
        config.priority
    );
}

// 初始化 NVS Flash
int BleApplication::init_nvs() {
    ESP_LOGI(TAG, "正在初始化 NVS Flash");
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS Flash 初始化失败，正在擦除并重新初始化");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "NVS Flash 初始化失败，错误代码: %d", ret);
        return -1;
    }
    ESP_LOGI(TAG, "NVS Flash 初始化成功");
    return 0;
}

// 初始化 NimBLE 协议栈
int BleApplication::init_nimble() {
    ESP_LOGI(TAG, "正在初始化 NimBLE 协议栈");
    esp_err_t ret = nimble_port_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "NimBLE 协议栈初始化失败，错误代码: %d", ret);
        return -1;
    }
    ESP_LOGI(TAG, "NimBLE 协议栈初始化成功");
    return 0;
}

// 初始化 GAP 服务
int BleApplication::init_gap() {
    ESP_LOGI(TAG, "正在初始化 GAP 服务");
    int rc = BleGapManager::instance().gap_init();
    if (rc != 0) {
        ESP_LOGE(TAG, "GAP 服务初始化失败，错误代码: %d", rc);
        return rc;
    }
    ESP_LOGI(TAG, "GAP 服务初始化成功");
    return 0;
}

// 初始化 GATT 服务
int BleApplication::init_gatt() {
    ESP_LOGI(TAG, "正在初始化 GATT 服务");
    int rc = BleGattManager::instance().init();
    if (rc != 0) {
        ESP_LOGE(TAG, "GATT 服务初始化失败，错误代码: %d", rc);
        return rc;
    }
    ESP_LOGI(TAG, "GATT 服务初始化成功");
    return 0;
}

// 配置 NimBLE 主机
void BleApplication::configure_nimble_host() {
    ESP_LOGI(TAG, "正在配置 NimBLE 主机");
    // 设置主机回调
    ble_hs_cfg.reset_cb = on_stack_reset;
    ble_hs_cfg.sync_cb = on_stack_sync;
    ble_hs_cfg.gatts_register_cb = gatt_svr_register_cb;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    // 保存主机配置
    ble_store_config_init();
    ESP_LOGI(TAG, "NimBLE 主机配置成功");
}

// 启动 NimBLE 主机任务
void BleApplication::start_nimble_host_task() {
    ESP_LOGI(TAG, "正在启动 NimBLE 主机任务");
    xTaskCreate(
        nimble_host_task,
        "NimBLE Host",
        task_config_.stack_size,
        nullptr,
        task_config_.priority,
        nullptr
    );
}

// 协议栈重置回调
void BleApplication::on_stack_reset(int reason) {
    ESP_LOGI(TAG, "协议栈重置，原因: %d", reason);
}

// 协议栈同步回调
void BleApplication::on_stack_sync() {
    ESP_LOGI(TAG, "NimBLE 协议栈已同步, 正在开始广播...");
    BleGapManager::instance().adv_init();
}

// NimBLE 主机任务函数
void BleApplication::nimble_host_task(void* param) {
    (void)param;
    ESP_LOGI(TAG, "NimBLE 主机任务已启动");
    nimble_port_run();
    ESP_LOGI(TAG, "NimBLE 主机任务即将退出");
    nimble_port_freertos_deinit();
}
