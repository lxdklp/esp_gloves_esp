#ifndef BLE_APP_HPP
#define BLE_APP_HPP

/**
 * BLE 应用程序管理类
 * 封装 NimBLE 协议栈的初始化、配置和任务管理
 */

#include <cstdint>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/**
 * BLE 应用程序类
 * - NVS Flash 初始化
 * - NimBLE 协议栈初始化
 * - GAP/GATT 服务配置
 * - 主机任务启动
 */
class BleApplication {
public:
    /// 获取单例实例
    [[nodiscard]] static BleApplication& instance();

    /// 初始化并启动 BLE 应用
    [[nodiscard]] int run();

    /// 配置任务参数
    struct TaskConfig {
        std::uint32_t stack_size = 4 * 1024;
        UBaseType_t priority = 5;
    };

    /// 设置任务配置
    void set_task_config(const TaskConfig& config);

    // 禁止拷贝和移动
    BleApplication(const BleApplication&) = delete;
    BleApplication& operator=(const BleApplication&) = delete;
    BleApplication(BleApplication&&) = delete;
    BleApplication& operator=(BleApplication&&) = delete;

private:
    BleApplication() = default;
    ~BleApplication() = default;

    /// 初始化 NVS Flash
    [[nodiscard]] int init_nvs();

    /// 初始化 NimBLE 协议栈
    [[nodiscard]] int init_nimble();

    /// 初始化 GAP 服务
    [[nodiscard]] int init_gap();

    /// 初始化 GATT 服务
    [[nodiscard]] int init_gatt();

    /// 配置 NimBLE 主机
    void configure_nimble_host();

    /// 启动 NimBLE 主机任务
    void start_nimble_host_task();

    /// 协议栈重置回调（静态，供 NimBLE 调用）
    static void on_stack_reset(int reason);

    /// 协议栈同步回调（静态，供 NimBLE 调用）
    static void on_stack_sync();

    /// NimBLE 主机任务函数（静态，供 FreeRTOS 调用）
    static void nimble_host_task(void* param);

    // 成员变量
    TaskConfig task_config_;
};

#endif  // BLE_APP_HPP
