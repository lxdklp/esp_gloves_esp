#include "mpu6050.hpp"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include <cmath>
#include <cstring>

static const char *TAG = "MPU6050";

// I2C超时时间
#define I2C_TIMEOUT_MS 1000

// MPU6050构造函数
MPU6050::MPU6050(i2c_master_bus_handle_t bus_handle, uint8_t dev_addr, uint32_t scl_speed_hz)
    : bus_handle_(bus_handle)
    , dev_handle_(nullptr)
    , dev_addr_(dev_addr)
    , scl_speed_hz_(scl_speed_hz)
    , initialized_(false)
    , calibrated_(false)
    , gyro_bias_{0.0f, 0.0f, 0.0f}
    , orientation_{0.0f, 0.0f, 0.0f}
    , last_update_us_(0) {
}

// 析构函数
MPU6050::~MPU6050() {
    if (dev_handle_) {
        i2c_master_bus_rm_device(dev_handle_);
    }
}

// 初始化MPU6050
esp_err_t MPU6050::init() {
    esp_err_t ret;

    // 创建I2C设备
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = dev_addr_,
        .scl_speed_hz = scl_speed_hz_,
        .scl_wait_us = 0,
        .flags = {
            .disable_ack_check = false,
        },
    };

    ret = i2c_master_bus_add_device(bus_handle_, &dev_cfg, &dev_handle_);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to add I2C device: %s", esp_err_to_name(ret));
        return ret;
    }

    // 检查WHO_AM_I寄存器
    uint8_t who_am_i = get_device_id();
    if (who_am_i != 0x68) {
        ESP_LOGE(TAG, "Invalid WHO_AM_I value: 0x%02X, expected 0x68", who_am_i);
        return ESP_ERR_NOT_FOUND;
    }
    ESP_LOGI(TAG, "MPU6050 found at address 0x%02X", dev_addr_);

    // 复位设备
    ret = write_byte(MPU6050_REG_PWR_MGMT_1, 0x80);
    if (ret != ESP_OK) return ret;
    vTaskDelay(pdMS_TO_TICKS(100));

    // 唤醒设备并设置时钟源
    ret = write_byte(MPU6050_REG_PWR_MGMT_1, 0x01); // 使用PLL with X axis gyroscope reference
    if (ret != ESP_OK) return ret;
    vTaskDelay(pdMS_TO_TICKS(10));

    // 禁用睡眠模式
    ret = write_byte(MPU6050_REG_PWR_MGMT_2, 0x00);
    if (ret != ESP_OK) return ret;

    // 配置采样率 (1kHz / (1 + SMPLRT_DIV))
    ret = write_byte(MPU6050_REG_SMPLRT_DIV, 0x04); // 200Hz
    if (ret != ESP_OK) return ret;

    // 配置DLPF (Digital Low Pass Filter)
    ret = write_byte(MPU6050_REG_CONFIG, 0x03); // 44Hz bandwidth
    if (ret != ESP_OK) return ret;

    // 配置陀螺仪量程 (±2000°/s)
    ret = write_byte(MPU6050_REG_GYRO_CONFIG, 0x18);
    if (ret != ESP_OK) return ret;

    // 配置加速度计量程 (±2g)
    ret = write_byte(MPU6050_REG_ACCEL_CONFIG, 0x00);
    if (ret != ESP_OK) return ret;

    initialized_ = true;
    calibrated_ = false;
    reset_orientation();

    ESP_LOGI(TAG, "MPU6050 initialized successfully");
    return ESP_OK;
}

// 传感器校准（主要用于陀螺仪零偏）
esp_err_t MPU6050::calibrate(uint16_t sample_count, uint16_t delay_ms) {
    if (!initialized_) {
        ESP_LOGE(TAG, "Sensor not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    float gyro_sum[3] = {0.0f, 0.0f, 0.0f};
    float accel_sum[3] = {0.0f, 0.0f, 0.0f};

    SensorData sample;
    for (uint16_t i = 0; i < sample_count; ++i) {
        esp_err_t ret = read_raw_data(sample);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Calibrate read failed (%s)", esp_err_to_name(ret));
            return ret;
        }

        gyro_sum[0] += sample.gyro[0];
        gyro_sum[1] += sample.gyro[1];
        gyro_sum[2] += sample.gyro[2];

        accel_sum[0] += sample.accel[0];
        accel_sum[1] += sample.accel[1];
        accel_sum[2] += sample.accel[2];

        vTaskDelay(pdMS_TO_TICKS(delay_ms));
    }

    gyro_bias_[0] = gyro_sum[0] / sample_count;
    gyro_bias_[1] = gyro_sum[1] / sample_count;
    gyro_bias_[2] = gyro_sum[2] / sample_count;

    float avg_ax = accel_sum[0] / sample_count;
    float avg_ay = accel_sum[1] / sample_count;
    float avg_az = accel_sum[2] / sample_count;

    // 初始化姿态（假设设备静止）
    float roll = atan2f(avg_ay, avg_az);
    float pitch = -atan2f(avg_ax, sqrtf(avg_ay * avg_ay + avg_az * avg_az));

    orientation_[0] = roll;
    orientation_[1] = pitch;
    orientation_[2] = 0.0f;

    normalize_angle(orientation_[0]);
    normalize_angle(orientation_[1]);
    normalize_angle(orientation_[2]);

    calibrated_ = true;
    last_update_us_ = esp_timer_get_time();

    ESP_LOGI(TAG, "Calibration complete: gyro_bias=[%.4f, %.4f, %.4f]", gyro_bias_[0], gyro_bias_[1], gyro_bias_[2]);
    return ESP_OK;
}

// 读取原始传感器数据
esp_err_t MPU6050::read_raw_data(SensorData& data) {
    uint8_t buffer[14];
    esp_err_t ret = read_bytes(MPU6050_REG_ACCEL_XOUT_H, buffer, 14);
    if (ret != ESP_OK) return ret;

    // 解析加速度计数据 (±2g)
    int16_t ax = (int16_t)((buffer[0] << 8) | buffer[1]);
    int16_t ay = (int16_t)((buffer[2] << 8) | buffer[3]);
    int16_t az = (int16_t)((buffer[4] << 8) | buffer[5]);
    data.accel[0] = ax / 16384.0f;
    data.accel[1] = ay / 16384.0f;
    data.accel[2] = az / 16384.0f;

    // 解析温度数据
    int16_t temp = (int16_t)((buffer[6] << 8) | buffer[7]);
    data.temperature = temp / 340.0f + 36.53f;

    // 解析陀螺仪数据 (±2000°/s)
    int16_t gx = (int16_t)((buffer[8] << 8) | buffer[9]);
    int16_t gy = (int16_t)((buffer[10] << 8) | buffer[11]);
    int16_t gz = (int16_t)((buffer[12] << 8) | buffer[13]);
    data.gyro[0] = gx / 16.4f;
    data.gyro[1] = gy / 16.4f;
    data.gyro[2] = gz / 16.4f;

    // 原始数据没有四元数和欧拉角
    memset(data.quaternion, 0, sizeof(data.quaternion));
    memset(data.euler, 0, sizeof(data.euler));

    return ESP_OK;
}

// 获取设备ID
uint8_t MPU6050::get_device_id() {
    uint8_t id = 0;
    read_byte(MPU6050_REG_WHO_AM_I, id);
    return id;
}

// I2C写单字节
esp_err_t MPU6050::write_byte(uint8_t reg, uint8_t data) {
    uint8_t write_buf[2] = {reg, data};
    return i2c_master_transmit(dev_handle_, write_buf, 2, I2C_TIMEOUT_MS);
}

// I2C写多字节
esp_err_t MPU6050::write_bytes(uint8_t reg, const uint8_t* data, size_t len) {
    uint8_t* write_buf = new uint8_t[len + 1];
    write_buf[0] = reg;
    memcpy(write_buf + 1, data, len);
    esp_err_t ret = i2c_master_transmit(dev_handle_, write_buf, len + 1, I2C_TIMEOUT_MS);
    delete[] write_buf;
    return ret;
}

// I2C读单字节
esp_err_t MPU6050::read_byte(uint8_t reg, uint8_t& data) {
    return i2c_master_transmit_receive(dev_handle_, &reg, 1, &data, 1, I2C_TIMEOUT_MS);
}

// I2C读多字节
esp_err_t MPU6050::read_bytes(uint8_t reg, uint8_t* data, size_t len) {
    return i2c_master_transmit_receive(dev_handle_, &reg, 1, data, len, I2C_TIMEOUT_MS);
}
// 读取并解算运动数据
esp_err_t MPU6050::read_motion_data(SensorData& data) {
    SensorData raw;
    esp_err_t ret = read_raw_data(raw);
    if (ret != ESP_OK) {
        return ret;
    }

    int64_t now_us = esp_timer_get_time();
    float dt = 0.0f;
    if (last_update_us_ != 0) {
        dt = (now_us - last_update_us_) / 1e6f;
    }
    last_update_us_ = now_us;

    float gyro_dps[3] = {
        raw.gyro[0] - gyro_bias_[0],
        raw.gyro[1] - gyro_bias_[1],
        raw.gyro[2] - gyro_bias_[2]
    };

    update_orientation(gyro_dps, raw.accel, dt);

    // 计算四元数
    compute_quaternion_from_euler(orientation_[0], orientation_[1], orientation_[2], data.quaternion);

    // 欧拉角（度）: yaw, pitch, roll
    data.euler[0] = orientation_[2] * 180.0f / static_cast<float>(M_PI);
    data.euler[1] = orientation_[1] * 180.0f / static_cast<float>(M_PI);
    data.euler[2] = orientation_[0] * 180.0f / static_cast<float>(M_PI);

    // 更新其余数据
    data.gyro[0] = gyro_dps[0];
    data.gyro[1] = gyro_dps[1];
    data.gyro[2] = gyro_dps[2];

    data.accel[0] = raw.accel[0];
    data.accel[1] = raw.accel[1];
    data.accel[2] = raw.accel[2];

    data.temperature = raw.temperature;

    return ESP_OK;
}

void MPU6050::update_orientation(const float* gyro_dps, const float* accel_g, float dt) {
    constexpr float DEG_TO_RAD = static_cast<float>(M_PI) / 180.0f;

    if (dt > 0.0f) {
        orientation_[0] += gyro_dps[0] * DEG_TO_RAD * dt;
        orientation_[1] += gyro_dps[1] * DEG_TO_RAD * dt;
        orientation_[2] += gyro_dps[2] * DEG_TO_RAD * dt;
    }

    float roll_acc = atan2f(accel_g[1], accel_g[2]);
    float pitch_acc = -atan2f(accel_g[0], sqrtf(accel_g[1] * accel_g[1] + accel_g[2] * accel_g[2] + 1e-6f));

    if (!calibrated_ || dt <= 0.0f) {
        orientation_[0] = roll_acc;
        orientation_[1] = pitch_acc;
        // yaw保持不变，因为无法通过加速度计获得
    } else {
        constexpr float alpha = 0.98f;
        orientation_[0] = alpha * orientation_[0] + (1.0f - alpha) * roll_acc;
        orientation_[1] = alpha * orientation_[1] + (1.0f - alpha) * pitch_acc;
    }

    normalize_angle(orientation_[0]);
    normalize_angle(orientation_[1]);
    normalize_angle(orientation_[2]);
}

void MPU6050::compute_quaternion_from_euler(float roll, float pitch, float yaw, float* quaternion) {
    float cy = cosf(yaw * 0.5f);
    float sy = sinf(yaw * 0.5f);
    float cp = cosf(pitch * 0.5f);
    float sp = sinf(pitch * 0.5f);
    float cr = cosf(roll * 0.5f);
    float sr = sinf(roll * 0.5f);

    quaternion[0] = cr * cp * cy + sr * sp * sy;
    quaternion[1] = sr * cp * cy - cr * sp * sy;
    quaternion[2] = cr * sp * cy + sr * cp * sy;
    quaternion[3] = cr * cp * sy - sr * sp * cy;

    float norm = sqrtf(quaternion[0] * quaternion[0] +
                      quaternion[1] * quaternion[1] +
                      quaternion[2] * quaternion[2] +
                      quaternion[3] * quaternion[3]);
    if (norm > 0.0f) {
        quaternion[0] /= norm;
        quaternion[1] /= norm;
        quaternion[2] /= norm;
        quaternion[3] /= norm;
    }
}

void MPU6050::normalize_angle(float& angle_rad) {
    while (angle_rad > static_cast<float>(M_PI)) {
        angle_rad -= 2.0f * static_cast<float>(M_PI);
    }
    while (angle_rad < -static_cast<float>(M_PI)) {
        angle_rad += 2.0f * static_cast<float>(M_PI);
    }
}

void MPU6050::reset_orientation() {
    orientation_[0] = 0.0f;
    orientation_[1] = 0.0f;
    orientation_[2] = 0.0f;
    last_update_us_ = 0;
}

// ============== MPU6050Manager实现 ==============

MPU6050Manager::MPU6050Manager()
    : bus_handle_(nullptr)
    , bus_freq_hz_(400000) {
}

MPU6050Manager::~MPU6050Manager() {
    sensors_.clear();
    if (bus_handle_) {
        i2c_del_master_bus(bus_handle_);
    }
}

// 初始化I2C总线
esp_err_t MPU6050Manager::init_i2c_bus(gpio_num_t scl_io, gpio_num_t sda_io, uint32_t freq_hz) {
    i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = sda_io,
        .scl_io_num = scl_io,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .intr_priority = 0,
        .trans_queue_depth = 0,
        .flags = {
            .enable_internal_pullup = true,
            .allow_pd = false,
        },
    };

    esp_err_t ret = i2c_new_master_bus(&bus_config, &bus_handle_);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create I2C bus: %s", esp_err_to_name(ret));
        return ret;
    }

    bus_freq_hz_ = freq_hz;

    ESP_LOGI(TAG, "I2C bus initialized (SCL: GPIO%d, SDA: GPIO%d, Freq: %luHz)", 
             scl_io, sda_io, static_cast<unsigned long>(freq_hz));
    return ESP_OK;
}

// 添加传感器
int MPU6050Manager::add_sensor(uint8_t dev_addr) {
    if (!bus_handle_) {
        ESP_LOGE(TAG, "I2C bus not initialized");
        return -1;
    }

    auto sensor = std::make_unique<MPU6050>(bus_handle_, dev_addr, bus_freq_hz_);
    sensors_.push_back(std::move(sensor));
    
    ESP_LOGI(TAG, "Added sensor #%d at address 0x%02X", sensors_.size() - 1, dev_addr);
    return sensors_.size() - 1;
}

// 初始化所有传感器
esp_err_t MPU6050Manager::init_all_sensors() {
    for (size_t i = 0; i < sensors_.size(); i++) {
        ESP_LOGI(TAG, "Initializing sensor #%d...", i);
        
        esp_err_t ret = sensors_[i]->init();
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to initialize sensor #%d", i);
            return ret;
        }

        vTaskDelay(pdMS_TO_TICKS(10));

        ret = sensors_[i]->calibrate();
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to calibrate sensor #%d", i);
            return ret;
        }
    }
    
    ESP_LOGI(TAG, "All %d sensors initialized successfully", sensors_.size());
    return ESP_OK;
}

// 读取传感器数据
esp_err_t MPU6050Manager::read_sensor_data(size_t sensor_idx, MPU6050::SensorData& data) {
    if (sensor_idx >= sensors_.size()) {
        ESP_LOGE(TAG, "Invalid sensor index: %d", sensor_idx);
        return ESP_ERR_INVALID_ARG;
    }
    
    return sensors_[sensor_idx]->read_motion_data(data);
}
