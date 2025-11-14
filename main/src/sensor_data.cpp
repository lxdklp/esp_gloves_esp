#include "sensor_data.hpp"
#include "mpu6050.hpp"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

static const char *TAG_SENSOR = "SensorData";

// 全局MPU6050管理器
static MPU6050Manager* g_mpu_manager = nullptr;

// 传感器数据缓存
static MPU6050::SensorData g_cached_sensor_data = {};
static uint32_t g_last_update_time = 0;
static SemaphoreHandle_t g_data_mutex = nullptr;
static bool g_sensor_task_running = false;

// 传感器数据采集任务
static void sensor_acquisition_task(void* pvParameters) {
    ESP_LOGI(TAG_SENSOR, "传感器数据采集任务已启动");

    while (g_sensor_task_running) {
        if (g_mpu_manager != nullptr && g_mpu_manager->get_sensor_count() > 0) {
            MPU6050::SensorData mpu_data;
            esp_err_t ret = g_mpu_manager->read_sensor_data(0, mpu_data);

            if (ret == ESP_OK) {
                ESP_LOGI(
                    TAG_SENSOR,
                    "MPU6050数据 - Q[%.2f,%.2f,%.2f,%.2f] Euler[%.1f,%.1f,%.1f] Gyro[%.1f,%.1f,%.1f] Accel[%.2f,%.2f,%.2f] Temp:%.1f°C",
                    mpu_data.quaternion[0], mpu_data.quaternion[1], mpu_data.quaternion[2], mpu_data.quaternion[3],
                    mpu_data.euler[0], mpu_data.euler[1], mpu_data.euler[2],
                    mpu_data.gyro[0], mpu_data.gyro[1], mpu_data.gyro[2],
                    mpu_data.accel[0], mpu_data.accel[1], mpu_data.accel[2],
                    mpu_data.temperature
                );

                if (xSemaphoreTake(g_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                    g_cached_sensor_data = mpu_data;
                    g_last_update_time = xTaskGetTickCount() * portTICK_PERIOD_MS;
                    xSemaphoreGive(g_data_mutex);
                }
            } else {
                ESP_LOGW(TAG_SENSOR, "读取MPU6050数据失败(ret=%d)，保留上一次有效数据", ret);
            }
        } else {
            ESP_LOGE(TAG_SENSOR, "MPU6050未初始化，无法采集数据");
        }

        vTaskDelay(pdMS_TO_TICKS(20));
    }

    ESP_LOGI(TAG_SENSOR, "传感器数据采集任务已停止");
    vTaskDelete(nullptr);
}

// 初始化MPU6050传感器
static esp_err_t init_mpu6050_sensors() {
    if (g_mpu_manager != nullptr) {
        ESP_LOGW(TAG_SENSOR, "MPU6050 sensors already initialized");
        return ESP_OK;
    }

    // 创建MPU6050管理器
    g_mpu_manager = new MPU6050Manager();

    // 初始化I2C总线 (SCL=GPIO2, SDA=GPIO3)
    // MPU6050 支持标准(100kHz)与快速模式(400kHz)，参考数据手册7.1节
    esp_err_t ret = g_mpu_manager->init_i2c_bus(GPIO_NUM_2, GPIO_NUM_3, 400000);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG_SENSOR, "Failed to initialize I2C bus");
        delete g_mpu_manager;
        g_mpu_manager = nullptr;
        return ret;
    }

    // 添加第一个MPU6050传感器 (地址0x68)
    // AD0=0 时 7bit 地址为 0x68，符合数据手册表6
    int sensor_idx = g_mpu_manager->add_sensor(0x68);
    if (sensor_idx < 0) {
        ESP_LOGE(TAG_SENSOR, "Failed to add MPU6050 sensor");
        delete g_mpu_manager;
        g_mpu_manager = nullptr;
        return ESP_FAIL;
    }

    // 初始化所有传感器
    ret = g_mpu_manager->init_all_sensors();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG_SENSOR, "Failed to initialize sensors");
        delete g_mpu_manager;
        g_mpu_manager = nullptr;
        return ret;
    }

    ESP_LOGI(TAG_SENSOR, "MPU6050传感器初始化成功");
    return ESP_OK;
}

// 初始化传感器系统
esp_err_t init_sensor_system() {
    ESP_LOGI(TAG_SENSOR, "正在初始化传感器系统...");
    
    // 延迟500ms，等待传感器上电稳定
    vTaskDelay(pdMS_TO_TICKS(500));

    // 创建互斥锁
    g_data_mutex = xSemaphoreCreateMutex();
    if (g_data_mutex == nullptr) {
        ESP_LOGE(TAG_SENSOR, "创建互斥锁失败");
        return ESP_FAIL;
    }
    
    // 初始化缓存数据为零值
    g_cached_sensor_data = {};
    
    // 初始化MPU6050
    esp_err_t ret = init_mpu6050_sensors();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG_SENSOR, "MPU6050初始化失败，系统将无法提供实时数据");
        // 不返回错误，允许系统继续运行（直到MPU6050恢复）
    }
    
    // 启动传感器数据采集任务
    g_sensor_task_running = true;
    BaseType_t task_ret = xTaskCreate(
        sensor_acquisition_task,
        "sensor_acq",
        4096,
        nullptr,
        10,  // 高优先级，确保数据及时更新
        nullptr
    );
    
    if (task_ret != pdPASS) {
        ESP_LOGE(TAG_SENSOR, "创建传感器采集任务失败");
        vSemaphoreDelete(g_data_mutex);
        g_data_mutex = nullptr;
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG_SENSOR, "传感器系统初始化成功");
    return ESP_OK;
}

// 获取最新的传感器数据（从缓存读取）
MPU6050::SensorData get_sensor_data() {
    MPU6050::SensorData data{};

    if (g_data_mutex != nullptr) {
        if (xSemaphoreTake(g_data_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
            data = g_cached_sensor_data;
            xSemaphoreGive(g_data_mutex);
        } else {
            ESP_LOGW(TAG_SENSOR, "获取互斥锁超时，返回默认值");
        }
    } else {
        ESP_LOGW(TAG_SENSOR, "传感器系统未初始化");
    }

    return data;
}

// 获取传感器数据更新时间戳
uint32_t get_sensor_data_timestamp() {
    uint32_t timestamp = 0;
    
    if (g_data_mutex != nullptr) {
        if (xSemaphoreTake(g_data_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
            timestamp = g_last_update_time;
            xSemaphoreGive(g_data_mutex);
        }
    }
    
    return timestamp;
}
