#ifndef SENSOR_DATA_HPP
#define SENSOR_DATA_HPP

/**
 * 传感器数据服务
 */

#include <array>
#include <cstdint>

/**
 * 目前生成随机传感器数据（6个100-1000之间的随机数）
 * @return 包含9个随机数的数组
 */
std::array<uint16_t, 9> get_sensor_data();

#endif // SENSOR_DATA_HPP
