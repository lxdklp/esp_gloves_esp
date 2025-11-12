# ESP Gloves 蓝牙 API 说明

开发: C++ (ESP-IDF)

### [配套APP](https://github.com/lxdklp/esp_gloves_app)

## 服务概述
本项目通过 BLE提供以下功能：
1. 实时推送传感器(MPU6050)数据，数据格式为 9 个 uint16_t 小端序数组，每 100ms 更新一次
2. 可读写的 action 字符串，数据持久化存储在 NVS ,标志快捷动作

## 标准服务
- **0x1800 Generic Access (GAP)**：设备名称、可见性等
- **0x1801 Generic Attribute (GATT)**：服务变更通知
- **0x2902 Client Characteristic Configuration Descriptor (CCCD)**：启用/禁用通知和指示

## 自定义服务
**服务 UUID**：`11451419-1981-0114-5141-919810114514`

### 特征 1：MPU6050 数据（Sensor Data）
- **特征 UUID**：`736fa207-50a3-401d-994e-dd64937d8c2a`
- **属性**：可读（Read）、可通知（Notify）
- **数据格式**：9 个 uint16_t 小端序数组（共 18 字节）
- **内容**：每 100ms 推送一次，内容为 9 个 100~1000 的随机数
- **用途**：实时传感器数据流

### 特征 2：快捷动作（Action）
- **特征 UUID**：`847fb318-61b4-502e-aa5f-ee75a48e9c3b`
- **属性**：可读（Read）、可写（Write）
- **数据格式**：UTF-8 字符串
- **存储**：数据保存在 NVS（非易失性存储），断电不丢失
- **用途**：保存和读取快捷动作或配置信息