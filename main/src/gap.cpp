#include <cstdio>
#include <cstring>
#include <sstream>
#include "gap.hpp"
#include "common.hpp"
#include "gatt_svc.hpp"
// NimBLE
#include "host/ble_hs.h"
#include "host/ble_hs_adv.h"
#include "host/ble_hs_id.h"
#include "host/ble_hs_pvcy.h"
#include "host/ble_uuid.h"
#include "esp_log.h"

BleGapManager& BleGapManager::instance() {
    static BleGapManager inst;
    return inst;
}

// 初始化蓝牙地址并启动广播
std::string BleGapManager::format_addr(const std::uint8_t* addr) const {
    std::ostringstream oss;
    oss << std::uppercase << std::hex;
    for (int i = 0; i < 6; ++i) {
        if (i != 0) oss << ":";
        if (addr[i] < 0x10) oss << "0";
        oss << static_cast<int>(addr[i]);
    }
    return oss.str();
}

// 打印连接描述信息
void BleGapManager::print_conn_desc(const ble_gap_conn_desc& desc) const {
    ESP_LOGI(TAG, "连接句柄: %d", desc.conn_handle);
    ESP_LOGI(
        TAG,
        "设备 ID 地址: type: %d, value: %s",
        desc.our_id_addr.type,
        format_addr(desc.our_id_addr.val).c_str()
    );
    ESP_LOGI(
        TAG,
        "对端 ID 地址: type: %d, value: %s",
        desc.peer_id_addr.type,
        format_addr(desc.peer_id_addr.val).c_str()
    );
    ESP_LOGI(
        TAG,
        "连接间隔: %d, 连接延迟: %d, 监督超时: %d, 加密: %d, 认证: %d, 绑定: %d",
        desc.conn_itvl,
        desc.conn_latency,
        desc.supervision_timeout,
        desc.sec_state.encrypted,
        desc.sec_state.authenticated,
        desc.sec_state.bonded
    );
}

// 启动广播
void BleGapManager::start_advertising() {
    int rc = 0;
    const char* name = ble_svc_gap_device_name();
    ble_hs_adv_fields adv_fields = {};
    ble_hs_adv_fields rsp_fields = {};
    ble_gap_adv_params adv_params = {};
    adv_fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    adv_fields.name = const_cast<std::uint8_t*>(
        reinterpret_cast<const std::uint8_t*>(name));
    adv_fields.name_len = static_cast<std::uint8_t>(std::strlen(name));
    adv_fields.name_is_complete = 1;
    rc = ble_gap_adv_set_fields(&adv_fields);
    if (rc != 0) {
        ESP_LOGE(TAG, "设置广播数据失败, 错误代码: %d", rc);
        return;
    }
    // 配置扫描响应数据
    if (manufacturer_data_len_ > 0) {
        rsp_fields.mfg_data = manufacturer_data_.data();
        rsp_fields.mfg_data_len = manufacturer_data_len_;
    }
    rc = ble_gap_adv_rsp_set_fields(&rsp_fields);
    if (rc != 0) {
        ESP_LOGE(TAG, "设置扫描响应数据失败, 错误代码: %d", rc);
        return;
    }
    // 设定为可连接的通用可发现模式
    adv_params.conn_mode = BLE_GAP_CONN_MODE_UND;
    adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN;
    adv_params.itvl_min = BLE_GAP_ADV_ITVL_MS(500);
    adv_params.itvl_max = BLE_GAP_ADV_ITVL_MS(510);
    rc = ble_gap_adv_start(
        own_addr_type_,
        nullptr, BLE_HS_FOREVER,
        &adv_params,
        gap_event_handler, this
    );
    if (rc != 0) {
        ESP_LOGE(TAG, "启动广播失败, 错误代码: %d", rc);
        return;
    }
    ESP_LOGI(TAG, "广播已启动");
}

// GAP 事件处理回调
int BleGapManager::gap_event_handler(struct ble_gap_event* event, void* arg) {
    auto* manager = static_cast<BleGapManager*>(arg);
    int rc = 0;
    ble_gap_conn_desc desc{};
    // 处理不同类型的 GAP 事件
    switch (event->type) {
        case BLE_GAP_EVENT_CONNECT: {
            ESP_LOGI(
                TAG, "连接 %s; 状态: %d",
                event->connect.status == 0 ? "已建立" : "失败",
                event->connect.status
            );
            // 连接成功，打印连接描述并更新连接参数
            if (event->connect.status == 0) {
                rc = ble_gap_conn_find(event->connect.conn_handle, &desc);
                if (rc != 0) {
                    ESP_LOGE(
                        TAG,
                        "通过句柄查找连接失败，错误代码: %d",
                        rc
                    );
                    return rc;
                }
                manager->print_conn_desc(desc);
                ble_gap_upd_params params = {
                    .itvl_min = desc.conn_itvl,
                    .itvl_max = desc.conn_itvl,
                    .latency = 3,
                    .supervision_timeout = desc.supervision_timeout,
                    .min_ce_len = 0,
                    .max_ce_len = 0,
                };
                rc = ble_gap_update_params(event->connect.conn_handle, &params);
                // 更新连接参数
                if (rc != 0) {
                    ESP_LOGE(
                        TAG,
                        "更新连接参数失败，错误代码: %d",
                        rc
                    );
                    return rc;
                }
            } else {
                manager->start_advertising();
            }
            return rc;
        }
        // 断开连接事件，重新启动广播
        case BLE_GAP_EVENT_DISCONNECT:
            ESP_LOGI(
                TAG, "与对端断开连接; 原因: %d",
                event->disconnect.reason
            );
            manager->start_advertising();
            return rc;
        // 连接参数更新事件，打印新的连接描述
        case BLE_GAP_EVENT_CONN_UPDATE:
            ESP_LOGI(
                TAG,
                "连接已更新; 状态: %d",
                event->conn_update.status
            );
            rc = ble_gap_conn_find(event->conn_update.conn_handle, &desc);
            if (rc != 0) {
                ESP_LOGE(
                    TAG,
                    "通过句柄查找连接失败，错误代码: %d",
                    rc
                );
                return rc;
            }
            manager->print_conn_desc(desc);
            return rc;
        // 广播完成事件，重新启动广播
        case BLE_GAP_EVENT_ADV_COMPLETE:
            ESP_LOGI(
                TAG,
                "广播完成; 原因: %d",
                event->adv_complete.reason
            );
            manager->start_advertising();
            return rc;
        // 通知发送完成事件
        case BLE_GAP_EVENT_NOTIFY_TX:
            if ((event->notify_tx.status != 0) &&
                (event->notify_tx.status != BLE_HS_EDONE)) {
                ESP_LOGI(
                    TAG,
                    "通知事件; 连接句柄: %d 属性句柄: %d ",
                    event->notify_tx.conn_handle,
                    event->notify_tx.attr_handle
                );
                ESP_LOGI(
                    TAG,
                    "状态: %d 是否为指示: %d",
                    event->notify_tx.status,
                    event->notify_tx.indication
                );
            }
            return rc;
        // 订阅事件
        case BLE_GAP_EVENT_SUBSCRIBE:
            ESP_LOGI(
                TAG,
                "订阅事件; 连接句柄: %d 属性句柄: %d "
                "原因: %d 上一个通知: %d 当前通知: %d 上一个指示: %d 当前指示: %d",
                event->subscribe.conn_handle,
                event->subscribe.attr_handle,
                event->subscribe.reason,
                event->subscribe.prev_notify,
                event->subscribe.cur_notify,
                event->subscribe.prev_indicate,
                event->subscribe.cur_indicate
            );
            gatt_svr_subscribe_cb(event);
            return rc;
        // MTU 更新事件
        case BLE_GAP_EVENT_MTU:
            ESP_LOGI(
                TAG,
                "mtu update event; 连接句柄: %d 通道ID: %d mtu: %d",
                event->mtu.conn_handle,
                event->mtu.channel_id,
                event->mtu.value
            );
            return rc;
        default:
            return rc;
    }
}

// 初始化蓝牙地址并启动广播
void BleGapManager::adv_init() {
    int rc = 0;
    rc = ble_hs_util_ensure_addr(0);
    if (rc != 0) {
        ESP_LOGE(TAG, "设备没有可用的蓝牙地址!");
        return;
    }
    rc = ble_hs_id_infer_auto(0, &own_addr_type_);
    if (rc != 0) {
        ESP_LOGE(TAG, "无法推断地址类型, 错误代码: %d", rc);
        return;
    }
    rc = ble_hs_id_copy_addr(own_addr_type_, addr_val_.data(), nullptr);
    if (rc != 0) {
        ESP_LOGE(TAG, "复制设备地址失败, 错误代码: %d", rc);
        return;
    }
    update_device_identity();
    ESP_LOGI(TAG, "设备地址: %s", get_device_address().c_str());
    start_advertising();
}

// 初始化 GAP 服务并设置设备名称
int BleGapManager::gap_init() {
    ble_svc_gap_init();
    const int rc = ble_svc_gap_device_name_set(device_name_.c_str());
    if (rc != 0) {
        ESP_LOGE(
            TAG,
            "无法设置设备名称为 %s, 错误代码: %d",
            device_name_.c_str(), rc
        );
        return rc;
    }
    return rc;
}

// 获取当前设备地址
std::string BleGapManager::get_device_address() const {
    return format_addr(addr_val_.data());
}

// 更新设备名称和制造商数据
void BleGapManager::update_device_identity() {
    const std::string suffix = " " + mac_suffix();
    device_name_.assign(DEVICE_NAME);
    device_name_.append(suffix);
    const int rc = ble_svc_gap_device_name_set(device_name_.c_str());
    if (rc != 0) {
        ESP_LOGE(
            TAG,
            "无法更新设备名称为 %s, 错误代码: %d",
            device_name_.c_str(), rc
        );
    } else {
        ESP_LOGI(TAG, "设备名称更新为: %s", device_name_.c_str());
    }
    const char* mfg_str = "ESP Gloves";
    manufacturer_data_.fill(0);
    manufacturer_data_[0] = 0xFF;
    manufacturer_data_[1] = 0xFF;
    std::size_t len = strlen(mfg_str);
    if (len > manufacturer_data_.size() - 2) len = manufacturer_data_.size() - 2;
    memcpy(manufacturer_data_.data() + 2, mfg_str, len);
    manufacturer_data_len_ = static_cast<std::uint8_t>(len + 2);
}

std::string BleGapManager::mac_suffix() const {
    std::ostringstream oss;
    oss << std::uppercase << std::hex;
    oss.width(2); oss.fill('0'); oss << static_cast<int>(addr_val_[2]);
    oss.width(2); oss.fill('0'); oss << static_cast<int>(addr_val_[1]);
    oss.width(2); oss.fill('0'); oss << static_cast<int>(addr_val_[0]);
    return oss.str();
}