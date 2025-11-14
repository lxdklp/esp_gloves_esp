#include <array>
#include "gatt_svc.hpp"
#include "common.hpp"
#include "sensor_data.hpp"
#include "nvs_helper.hpp"
#include "host/ble_uuid.h"
#include <string>

namespace {

constexpr std::size_t SENSOR_PACKET_FLOATS = 14;

std::array<float, SENSOR_PACKET_FLOATS> build_sensor_packet(
    const MPU6050::SensorData& data) {
    std::array<float, SENSOR_PACKET_FLOATS> packet{};
    std::size_t idx = 0;

    for (float value : data.quaternion) {
        packet[idx++] = value;
    }
    for (float value : data.euler) {
        packet[idx++] = value;
    }
    for (float value : data.gyro) {
        packet[idx++] = value;
    }
    for (float value : data.accel) {
        packet[idx++] = value;
    }

    packet[idx] = data.temperature;
    return packet;
}

}  // namespace

BleGattManager& BleGattManager::instance() {
    static BleGattManager inst;
    return inst;
}
BleGattManager::BleGattManager() {
    esp_gloves_uuid_ = BLE_UUID128_INIT(
        0x14, 0x45, 0x11, 0x10, 0x98, 0x91, 0x41, 0x51,
        0x14, 0x01, 0x81, 0x19, 0x19, 0x14, 0x45, 0x11
    );
    sensor_uuid_ = BLE_UUID128_INIT(
        0x2a, 0x8c, 0x7d, 0x93, 0x64, 0xdd, 0x4e, 0x99,
        0x1d, 0x40, 0xa3, 0x50, 0x07, 0xa2, 0x6f, 0x73
    );
    action_uuid_ = BLE_UUID128_INIT(
        0x3b, 0x9c, 0x8e, 0xa4, 0x75, 0xee, 0x5f, 0xaa,
        0x2e, 0x50, 0xb4, 0x61, 0x18, 0xb3, 0x7f, 0x84
    );
    init_service_table();
}

// 初始化服务表
void BleGattManager::init_service_table() {
    // 服务和特征定义
    esp_gloves_characteristics_ = {
        // 传感器数据特征定义,读取/通知
        {
            .uuid = &sensor_uuid_.u,
            .access_cb = sensor_data_chr_access,
            .arg = this,
            .descriptors = nullptr,
            .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_NOTIFY,
            .min_key_size = 0,
            .val_handle = &sensor_data_val_handle_,
            .cpfd = nullptr,
        },
        // 快捷操作特征定义,读取/写入
        {
            .uuid = &action_uuid_.u,
            .access_cb = action_chr_access,
            .arg = this,
            .descriptors = nullptr,
            .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE,
            .min_key_size = 0,
            .val_handle = &action_val_handle_,
            .cpfd = nullptr,
        },
        // 结束标志
        {
            .uuid = nullptr,
            .access_cb = nullptr,
            .arg = nullptr,
            .descriptors = nullptr,
            .flags = 0,
            .min_key_size = 0,
            .val_handle = nullptr,
            .cpfd = nullptr,
        },
    };
    // 初始化服务表
    service_table_ = {
        {
            .type = BLE_GATT_SVC_TYPE_PRIMARY,
            .uuid = &esp_gloves_uuid_.u,
            .includes = nullptr,
            .characteristics = esp_gloves_characteristics_.data(),
        },
        {
            .type = 0,
            .uuid = nullptr,
            .includes = nullptr,
            .characteristics = nullptr,
        },
    };
    ESP_LOGD(TAG, "GATT 服务表已初始化");
}

// 占位符特征访问回调
int BleGattManager::placeholder_chr_access(
    std::uint16_t conn_handle,
    std::uint16_t attr_handle,
    ble_gatt_access_ctxt* ctxt,
    void* /*arg*/) {
    ESP_LOGW(
        TAG,
        "占位符特征访问, 连接句柄: %d 属性句柄: %d 操作: %d",
        conn_handle, attr_handle, ctxt->op
    );
    return BLE_ATT_ERR_UNLIKELY;
}

// 传感器数据访问回调
int BleGattManager::sensor_data_chr_access(
    std::uint16_t conn_handle,
    std::uint16_t attr_handle,
    ble_gatt_access_ctxt* ctxt,
    void* /*arg*/) {
    ESP_LOGI(
        TAG,
        "传感器数据特征访问, 连接句柄: %d 属性句柄: %d 操作: %d",
        conn_handle, attr_handle, ctxt->op
    );
    switch (ctxt->op) {
        case BLE_GATT_ACCESS_OP_READ_CHR: {
            MPU6050::SensorData sensor_data = get_sensor_data();
            auto packet = build_sensor_packet(sensor_data);
            ESP_LOGI(
                TAG,
                "返回传感器数据: Q[%.2f,%.2f,%.2f,%.2f] Euler[%.1f,%.1f,%.1f] Gyro[%.1f,%.1f,%.1f] Accel[%.2f,%.2f,%.2f] Temp:%.1f°C",
                sensor_data.quaternion[0], sensor_data.quaternion[1], sensor_data.quaternion[2], sensor_data.quaternion[3],
                sensor_data.euler[0], sensor_data.euler[1], sensor_data.euler[2],
                sensor_data.gyro[0], sensor_data.gyro[1], sensor_data.gyro[2],
                sensor_data.accel[0], sensor_data.accel[1], sensor_data.accel[2],
                sensor_data.temperature
            );
            int rc = os_mbuf_append(
                ctxt->om,
                packet.data(),
                packet.size() * sizeof(float)
            );
            if (rc != 0) {
                ESP_LOGE(TAG, "传感器数据写入 mbuf 失败, 错误代码: %d", rc);
                return BLE_ATT_ERR_INSUFFICIENT_RES;
            }
            return 0;
        }
        default:
            ESP_LOGW(TAG, "不支持的传感器数据特征操作: %d", ctxt->op);
            return BLE_ATT_ERR_UNLIKELY;
    }
}

// action 特征访问回调
int BleGattManager::action_chr_access(
    std::uint16_t conn_handle,
    std::uint16_t attr_handle,
    ble_gatt_access_ctxt* ctxt,
    void* /*arg*/) {
    ESP_LOGI(
        TAG,
        "快捷操作特征访问, 连接句柄: %d 属性句柄: %d 操作: %d",
        conn_handle, attr_handle, ctxt->op
    );
    switch (ctxt->op) {
        case BLE_GATT_ACCESS_OP_READ_CHR: {
            // 从 NVS 读取快捷操作数据
            std::string action = nvs_read_action();
            ESP_LOGI(TAG, "读取快捷操作: %s", action.c_str());
            // 将数据写入 mbuf
            int rc = os_mbuf_append(
                ctxt->om,
                action.c_str(),
                action.length()
            );
            if (rc != 0) {
                ESP_LOGE(TAG, "快捷操作数据写入 mbuf 失败, 错误代码: %d", rc);
                return BLE_ATT_ERR_INSUFFICIENT_RES;
            }
            return 0;
        }
        case BLE_GATT_ACCESS_OP_WRITE_CHR: {
            // 获取写入的数据长度
            uint16_t data_len = OS_MBUF_PKTLEN(ctxt->om);
            // 分配缓冲区
            char* buffer = new char[data_len + 1];
            // 从 mbuf 读取数据
            int rc = ble_hs_mbuf_to_flat(ctxt->om, buffer, data_len, nullptr);
            if (rc != 0) {
                ESP_LOGE(TAG, "从 mbuf 读取数据失败, 错误代码: %d", rc);
                delete[] buffer;
                return BLE_ATT_ERR_UNLIKELY;
            }
            // 添加字符串结束符
            buffer[data_len] = '\0';
            // 转换为 std::string
            std::string action(buffer, data_len);
            delete[] buffer;
            ESP_LOGI(TAG, "写入 action: %s", action.c_str());
            // 保存到 NVS
            if (!nvs_write_action(action)) {
                ESP_LOGE(TAG, "保存 action 到 NVS 失败");
                return BLE_ATT_ERR_UNLIKELY;
            }
            return 0;
        }
        default:
            ESP_LOGW(TAG, "不支持的 action 特征操作: %d", ctxt->op);
            return BLE_ATT_ERR_UNLIKELY;
    }
}

// 初始化 GATT 服务
int BleGattManager::init() {
    ble_svc_gatt_init();
    int rc = ble_gatts_count_cfg(service_table_.data());
    if (rc != 0) {
        ESP_LOGE(TAG, "无法计算 GATT 服务, 错误代码: %d", rc);
        return rc;
    }
    rc = ble_gatts_add_svcs(service_table_.data());
    if (rc != 0) {
        ESP_LOGE(TAG, "无法添加 GATT 服务, 错误代码: %d", rc);
        return rc;
    }

    ESP_LOGI(TAG, "GATT 服务初始化成功");
    return 0;
}

// 注册特征访问回调
void BleGattManager::register_characteristic_callback(
    std::uint16_t attr_handle,
    CharacteristicAccessCallback cb) {
    ESP_LOGI(TAG, "注册特征回调, 属性句柄: %d", attr_handle);
}

// 注册订阅事件回调
void BleGattManager::register_subscribe_callback(SubscribeCallback cb) {
    subscribe_callbacks_.push_back(cb);
    ESP_LOGI(
        TAG,
        "注册订阅回调数量: %zu",
        subscribe_callbacks_.size()
    );
}

// GATT 服务注册回调(NimBLE)
void BleGattManager::register_cb(ble_gatt_register_ctxt* ctxt, void* /*arg*/) {
    char buf[BLE_UUID_STR_LEN];
    switch (ctxt->op) {
        case BLE_GATT_REGISTER_OP_SVC:
            ESP_LOGD(
                TAG,
                "注册服务 %s, 句柄: %d",
                ble_uuid_to_str(ctxt->svc.svc_def->uuid, buf),
                ctxt->svc.handle
            );
            break;
        case BLE_GATT_REGISTER_OP_CHR:
            ESP_LOGD(
                TAG,
                "注册特征 %s, 定义句柄: %d, 值句柄: %d",
                ble_uuid_to_str(ctxt->chr.chr_def->uuid, buf),
                ctxt->chr.def_handle, ctxt->chr.val_handle
            );
            break;
        case BLE_GATT_REGISTER_OP_DSC:
            ESP_LOGD(
                TAG,
                "注册描述符 %s, 句柄: %d",
                ble_uuid_to_str(ctxt->dsc.dsc_def->uuid, buf),
                ctxt->dsc.handle
            );
            break;
        default:
            ESP_LOGW(TAG, "未知 GATT 注册操作: %d", ctxt->op);
            break;
    }
}

// GATT 订阅事件回调(NimBLE)
void BleGattManager::subscribe_cb(ble_gap_event* event) {
    auto& manager = instance();
    if (event->subscribe.conn_handle != BLE_HS_CONN_HANDLE_NONE) {
        ESP_LOGI(
            TAG,
            "订阅事件; 连接句柄: %d 属性句柄: %d 当前通知: %d 当前指示: %d",
            event->subscribe.conn_handle,
            event->subscribe.attr_handle,
            event->subscribe.cur_notify,
            event->subscribe.cur_indicate
        );
    } else {
        ESP_LOGI(
            TAG,
            "订阅事件; 属性句柄: %d",
            event->subscribe.attr_handle
        );
    }
    for (const auto& cb : manager.subscribe_callbacks_) {
        if (cb) {
            cb(event);
        }
    }
}

// 发送传感器数据通知
void BleGattManager::send_sensor_data_notify(uint16_t conn_handle) {
    // 获取传感器数据
    MPU6050::SensorData sensor_data = get_sensor_data();
    auto packet = build_sensor_packet(sensor_data);
    // 创建 mbuf 并填充数据
    struct os_mbuf* om = ble_hs_mbuf_from_flat(
        packet.data(),
        packet.size() * sizeof(float)
    );
    if (om == nullptr) {
        ESP_LOGE(TAG, "创建 mbuf 失败");
        return;
    }
    // 发送通知
    int rc = ble_gattc_notify_custom(conn_handle, sensor_data_val_handle_, om);
    if (rc != 0) {
        ESP_LOGE(TAG, "发送通知失败, 错误代码: %d", rc);
    } else {
        ESP_LOGD(TAG,
            "发送传感器数据通知成功: Q[%.2f,%.2f,%.2f,%.2f] Euler[%.1f,%.1f,%.1f] Gyro[%.1f,%.1f,%.1f] Accel[%.2f,%.2f,%.2f] Temp:%.1f°C",
            sensor_data.quaternion[0], sensor_data.quaternion[1], sensor_data.quaternion[2], sensor_data.quaternion[3],
            sensor_data.euler[0], sensor_data.euler[1], sensor_data.euler[2],
            sensor_data.gyro[0], sensor_data.gyro[1], sensor_data.gyro[2],
            sensor_data.accel[0], sensor_data.accel[1], sensor_data.accel[2],
            sensor_data.temperature
        );
    }
}
