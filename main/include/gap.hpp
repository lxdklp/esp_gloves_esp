#ifndef GAP_SVC_HPP
#define GAP_SVC_HPP

/**
 * BLE GAP 管理类
 * 使用单例模式封装蓝牙广播和连接管理功能
 */

/* 引入 */
#include <array>
#include <cstdint>
#include <string>

/* NimBLE GAP 接口 */
#include "host/ble_gap.h"
#include "services/gap/ble_svc_gap.h"

/* 常量定义 */
inline constexpr std::uint16_t kBleGapAppearanceGenericTag = 0x0200;
inline constexpr std::uint8_t kBleGapUriPrefixHttps = 0x17;
inline constexpr std::uint8_t kBleGapLeRolePeripheral = 0x00;

/**
 * BLE GAP 管理器类
 * - 设备地址管理
 * - 广播配置和启动
 * - 连接事件处理
 * - GAP 服务初始化
 */
class BleGapManager {
public:
    /// 获取单例实例
    [[nodiscard]] static BleGapManager& instance();

    /// 初始化蓝牙地址并启动广播
    void adv_init();

    /// 初始化 GAP 服务并设置设备名称
    [[nodiscard]] int gap_init();

    /// 设置广播 URI
    void set_uri(const std::array<std::uint8_t, 16>& uri);

    /// 获取当前设备地址
    [[nodiscard]] std::string get_device_address() const;

    // 禁止拷贝和移动
    BleGapManager(const BleGapManager&) = delete;
    BleGapManager& operator=(const BleGapManager&) = delete;
    BleGapManager(BleGapManager&&) = delete;
    BleGapManager& operator=(BleGapManager&&) = delete;

private:
    BleGapManager() = default;
    ~BleGapManager() = default;

    /// 格式化蓝牙地址为字符串
    [[nodiscard]] std::string format_addr(const std::uint8_t* addr) const;

    /// 打印连接描述信息
    void print_conn_desc(const ble_gap_conn_desc& desc) const;

    /// 启动广播
    void start_advertising();

    /// GAP 事件处理回调 (静态方法，作为 C 回调)
    static int gap_event_handler(struct ble_gap_event* event, void* arg);

    // 成员变量
    std::uint8_t own_addr_type_ = 0;
    std::array<std::uint8_t, 6> addr_val_{0, 0, 0, 0, 0, 0};
    std::array<std::uint8_t, 16> esp_uri_{
        static_cast<std::uint8_t>(kBleGapUriPrefixHttps),
        static_cast<std::uint8_t>('/'),
        static_cast<std::uint8_t>('/'),
        static_cast<std::uint8_t>('l'),
        static_cast<std::uint8_t>('x'),
        static_cast<std::uint8_t>('d'),
        static_cast<std::uint8_t>('k'),
        static_cast<std::uint8_t>('l'),
        static_cast<std::uint8_t>('p'),
        static_cast<std::uint8_t>('.'),
        static_cast<std::uint8_t>('t'),
        static_cast<std::uint8_t>('o'),
        static_cast<std::uint8_t>('p'),
        static_cast<std::uint8_t>(0),
        static_cast<std::uint8_t>(0),
        static_cast<std::uint8_t>(0),
    };
};

#endif  // GAP_SVC_HPP
