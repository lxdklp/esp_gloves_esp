#include "nvs_helper.hpp"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"
#include <cstring>
#include <string>

static const char *TAG_NVS = "NVS_Helper";
static const char *NVS_NAMESPACE = "esp_gloves";
static const char *NVS_ACTION_KEY = "action";

// 初始化 NVS
bool nvs_init() {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG_NVS, "NVS 需要擦除，正在重新初始化");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG_NVS, "NVS 初始化失败: %s", esp_err_to_name(err));
        return false;
    }
    ESP_LOGI(TAG_NVS, "NVS 初始化成功");
    return true;
}

// 从 NVS 读取 action 字符串
std::string nvs_read_action() {
    nvs_handle_t nvs_handle;
    esp_err_t err;
    // 打开 NVS
    err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGW(TAG_NVS, "无法打开 NVS (只读): %s", esp_err_to_name(err));
        return "";
    }
    // 获取字符串长度
    size_t required_size = 0;
    err = nvs_get_str(nvs_handle, NVS_ACTION_KEY, nullptr, &required_size);
    if (err != ESP_OK || required_size == 0) {
        ESP_LOGW(TAG_NVS, "未找到 action 数据或数据为空");
        nvs_close(nvs_handle);
        return "";
    }
    // 分配缓冲区并读取字符串
    char* buffer = new char[required_size];
    err = nvs_get_str(nvs_handle, NVS_ACTION_KEY, buffer, &required_size);
    std::string result;
    if (err == ESP_OK) {
        result = std::string(buffer);
        ESP_LOGI(TAG_NVS, "读取 action 成功: %s", result.c_str());
    } else {
        ESP_LOGE(TAG_NVS, "读取 action 失败: %s", esp_err_to_name(err));
    }
    delete[] buffer;
    nvs_close(nvs_handle);
    return result;
}

// 将 action 字符串写入 NVS
bool nvs_write_action(const std::string& action) {
    nvs_handle_t nvs_handle;
    esp_err_t err;
    // 打开 NVS（读写模式）
    err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG_NVS, "无法打开 NVS (读写): %s", esp_err_to_name(err));
        return false;
    }
    // 写入字符串
    err = nvs_set_str(nvs_handle, NVS_ACTION_KEY, action.c_str());
    if (err != ESP_OK) {
        ESP_LOGE(TAG_NVS, "写入 action 失败: %s", esp_err_to_name(err));
        nvs_close(nvs_handle);
        return false;
    }
    // 提交更改
    err = nvs_commit(nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG_NVS, "提交 NVS 更改失败: %s", esp_err_to_name(err));
        nvs_close(nvs_handle);
        return false;
    }
    ESP_LOGI(TAG_NVS, "写入 action 成功: %s", action.c_str());
    nvs_close(nvs_handle);
    return true;
}
