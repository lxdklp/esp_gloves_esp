#ifndef GATT_SVR_HPP
#define GATT_SVR_HPP

/**
 * BLE GATT 服务管理类
 */

#include <cstdint>
#include <vector>
#include <functional>

/* NimBLE GATT 接口 */
#include "host/ble_gatt.h"
#include "services/gatt/ble_svc_gatt.h"

/* NimBLE GAP 接口 */
#include "host/ble_gap.h"

/**
 * GATT 服务管理器类
 *
 * - GATT 服务和特征的注册
 * - 特征访问回调处理
 * - 客户端订阅管理
 * - 服务初始化
 */
class BleGattManager {

public:
    // 特征访问回调函数类型
    using CharacteristicAccessCallback =
        std::function<int(
            std::uint16_t conn_handle,
            std::uint16_t attr_handle,
            ble_gatt_access_ctxt* ctxt
        )>;
    // 订阅事件回调函数类型
    using SubscribeCallback = std::function<void(const ble_gap_event* event)>;
    // 获取单例实例
    [[nodiscard]] static BleGattManager& instance();
    // 初始化 GATT 服务
    [[nodiscard]] int init();

    // 注册特征访问回调（用于动态添加服务时）
    void register_characteristic_callback(
        std::uint16_t attr_handle,
        CharacteristicAccessCallback cb
    );
    // 注册订阅事件回调
    void register_subscribe_callback(SubscribeCallback cb);
    // GATT 服务注册回调(NimBLE)
    static void register_cb(ble_gatt_register_ctxt* ctxt, void* arg);
    // GATT 订阅事件回调(NimBLE)
    static void subscribe_cb(ble_gap_event* event);
    // 发送传感器数据通知
    void send_sensor_data_notify(uint16_t conn_handle);
    // 禁止拷贝和移动
    BleGattManager(const BleGattManager&) = delete;
    BleGattManager& operator=(const BleGattManager&) = delete;
    BleGattManager(BleGattManager&&) = delete;
    BleGattManager& operator=(BleGattManager&&) = delete;

private:
    BleGattManager();
    ~BleGattManager() = default;
    // 占位符特征访问回调
    static int placeholder_chr_access(
        std::uint16_t conn_handle,
        std::uint16_t attr_handle,
        ble_gatt_access_ctxt* ctxt,
        void* arg
    );

    // 初始化服务表
    void init_service_table();
    // 设备信息特征访问回调
    static int sensor_data_chr_access(
        std::uint16_t conn_handle,
        std::uint16_t attr_handle,
        ble_gatt_access_ctxt* ctxt,
        void* arg
    );
    // 快捷操作特征访问回调
    static int action_chr_access(
        std::uint16_t conn_handle,
        std::uint16_t attr_handle,
        ble_gatt_access_ctxt* ctxt,
        void* arg
    );

    // 服务和特征
    std::vector<ble_gatt_chr_def> esp_gloves_characteristics_;
    std::vector<ble_gatt_svc_def> service_table_;
    std::vector<SubscribeCallback> subscribe_callbacks_;
    // 设备信息服务 UUID
    ble_uuid128_t esp_gloves_uuid_;
    // 设备信息特征 UUID
    ble_uuid128_t sensor_uuid_;
    // 快捷操作特征 UUID
    ble_uuid128_t action_uuid_;
    // 传感器特征值句柄
    std::uint16_t sensor_data_val_handle_ = 0;
    // 快捷操作特征值句柄
    std::uint16_t action_val_handle_ = 0;
};

inline void gatt_svr_register_cb(ble_gatt_register_ctxt* ctxt, void* arg) {
    BleGattManager::register_cb(ctxt, arg);
}

inline void gatt_svr_subscribe_cb(ble_gap_event* event) {
    BleGattManager::subscribe_cb(event);
}

inline int gatt_svc_init() {
    return BleGattManager::instance().init();
}

#endif  // GATT_SVR_HPP
