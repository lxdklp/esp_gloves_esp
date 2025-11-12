#ifndef COMMON_HPP
#define COMMON_HPP

/* 引入 */
/* 标准库接口 */
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>

/* ESP-IDF 接口 */
#include "esp_log.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

/* FreeRTOS 接口 */
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

/* NimBLE 协议栈接口 */
#include "host/ble_hs.h"
#include "host/ble_uuid.h"
#include "host/util/util.h"
#include "nimble/ble.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"

/* 常量定义 */
inline constexpr char TAG[] = "NimBLE_GATT_Server";
inline constexpr char DEVICE_NAME[] = "ESP Gloves";

#endif  // COMMON_HPP
