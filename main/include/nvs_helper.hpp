#ifndef NVS_HELPER_HPP
#define NVS_HELPER_HPP

/**
 * NVS 存储辅助类
 * 用于在 NVS 中存储和读取字符串数据
 */

#include <string>

/**
 * 从 NVS 读取 action 字符串
 * @return 存储的 action 字符串，如果不存在则返回空字符串
 */
std::string nvs_read_action();

/**
 * 将 action 字符串写入 NVS
 * @param action 要存储的 action 字符串
 * @return true 表示成功，false 表示失败
 */
bool nvs_write_action(const std::string& action);

/**
 * 初始化 NVS
 * @return true 表示成功，false 表示失败
 */
bool nvs_init();

#endif // NVS_HELPER_HPP
