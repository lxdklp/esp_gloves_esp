#ifndef SENSOR_DATA_HPP
#define SENSOR_DATA_HPP

/**
 * 传感器数据服务
 */

#include <cstdint>
#include "esp_err.h"
#include "mpu6050.hpp"

/**
 * 初始化并启动传感器数据采集系统
 * 会初始化MPU6050并启动后台采集任务
 * @return ESP_OK on success
 */
esp_err_t init_sensor_system();

/**
 * 获取最新的传感器数据（从缓存读取）
 * 数据格式直接复用 `MPU6050::SensorData` 结构体，包含四元数、欧拉角、陀螺仪、加速度及温度
 * @return 最新的传感器数据快照
 */
MPU6050::SensorData get_sensor_data();

/**
 * 获取传感器数据更新时间戳（毫秒）
 * @return 最后一次更新的时间戳
 */
uint32_t get_sensor_data_timestamp();

#endif // SENSOR_DATA_HPP
