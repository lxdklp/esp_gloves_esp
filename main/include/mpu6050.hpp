#pragma once

#include <cstdint>
#include <array>
#include <memory>
#include <vector>
#include "driver/i2c_master.h"
#include "esp_err.h"

// MPU6050寄存器地址
#define MPU6050_REG_PWR_MGMT_1      0x6B
#define MPU6050_REG_PWR_MGMT_2      0x6C
#define MPU6050_REG_SMPLRT_DIV      0x19
#define MPU6050_REG_CONFIG          0x1A
#define MPU6050_REG_GYRO_CONFIG     0x1B
#define MPU6050_REG_ACCEL_CONFIG    0x1C
#define MPU6050_REG_INT_PIN_CFG     0x37
#define MPU6050_REG_WHO_AM_I        0x75

// MPU6050数据寄存器
#define MPU6050_REG_ACCEL_XOUT_H    0x3B
#define MPU6050_REG_TEMP_OUT_H      0x41
#define MPU6050_REG_GYRO_XOUT_H     0x43

/**
 * MPU6050传感器类
 * 使用原始数据和本地解算算法提供姿态信息
 */
class MPU6050 {
public:
    /**
     * 传感器数据结构
     */
    struct SensorData {
        float quaternion[4];    // 四元数 [w, x, y, z]
        float euler[3];         // 欧拉角 [yaw, pitch, roll] (度)
        float gyro[3];          // 陀螺仪数据 [x, y, z] (度/秒)
        float accel[3];         // 加速度计数据 [x, y, z] (g)
        float temperature;      // 温度 (摄氏度)
    };

    /**
     * 构造函数
     * @param bus_handle I2C总线句柄
    * @param dev_addr 设备I2C地址 (默认0x68)
    * @param scl_speed_hz I2C SCL频率 (默认400kHz)
     */
    MPU6050(i2c_master_bus_handle_t bus_handle, uint8_t dev_addr = 0x68, uint32_t scl_speed_hz = 400000);
    
    /**
     * 析构函数
     */
    ~MPU6050();

    /**
     * 初始化MPU6050
     * @return ESP_OK on success
     */
    esp_err_t init();

    /**
     * 校准传感器
     * @param sample_count 参与平均的样本数量
     * @param delay_ms 每个样本之间的延迟(ms)
     * @return ESP_OK on success
     */
    esp_err_t calibrate(uint16_t sample_count = 200, uint16_t delay_ms = 5);

    /**
     * 读取原始传感器数据
     * @param data 输出的传感器数据
     * @return ESP_OK on success
     */
    esp_err_t read_raw_data(SensorData& data);

    /**
     * 读取并解算当前运动姿态
     * @param data 输出的传感器数据（包含姿态、加速度、陀螺仪等）
     * @return ESP_OK on success
     */
    esp_err_t read_motion_data(SensorData& data);

    /**
     * 获取设备ID
     * @return 设备ID (应该是0x68)
     */
    uint8_t get_device_id();

private:
    i2c_master_bus_handle_t bus_handle_;
    i2c_master_dev_handle_t dev_handle_;
    uint8_t dev_addr_;
    uint32_t scl_speed_hz_;
    bool initialized_;
    bool calibrated_;
    float gyro_bias_[3];
    float orientation_[3]; // [roll, pitch, yaw] in radians
    int64_t last_update_us_;

    // I2C读写操作
    esp_err_t write_byte(uint8_t reg, uint8_t data);
    esp_err_t write_bytes(uint8_t reg, const uint8_t* data, size_t len);
    esp_err_t read_byte(uint8_t reg, uint8_t& data);
    esp_err_t read_bytes(uint8_t reg, uint8_t* data, size_t len);

    // 姿态计算辅助函数
    void update_orientation(const float* gyro_dps, const float* accel_g, float dt);
    void compute_quaternion_from_euler(float roll, float pitch, float yaw, float* quaternion);
    void normalize_angle(float& angle_rad);
    void reset_orientation();
};

/**
 * MPU6050管理器类
 * 管理多个MPU6050传感器
 */
class MPU6050Manager {
public:
    /**
     * 构造函数
     */
    MPU6050Manager();
    
    /**
     * 析构函数
     */
    ~MPU6050Manager();

    /**
     * 初始化I2C总线
     * @param scl_io SCL引脚
     * @param sda_io SDA引脚
    * @param freq_hz I2C频率（Hz），建议使用400kHz快速模式
     * @return ESP_OK on success
     */
    esp_err_t init_i2c_bus(gpio_num_t scl_io, gpio_num_t sda_io, uint32_t freq_hz = 400000);

    /**
     * 添加MPU6050传感器
     * @param dev_addr 设备I2C地址
     * @return 传感器索引，失败返回-1
     */
    int add_sensor(uint8_t dev_addr = 0x68);

    /**
     * 初始化所有传感器
     * @return ESP_OK on success
     */
    esp_err_t init_all_sensors();

    /**
     * 从指定传感器读取数据
     * @param sensor_idx 传感器索引
     * @param data 输出的传感器数据
     * @return ESP_OK on success
     */
    esp_err_t read_sensor_data(size_t sensor_idx, MPU6050::SensorData& data);

    /**
     * 获取传感器数量
     * @return 传感器数量
     */
    size_t get_sensor_count() const { return sensors_.size(); }

private:
    i2c_master_bus_handle_t bus_handle_;
    uint32_t bus_freq_hz_;
    std::vector<std::unique_ptr<MPU6050>> sensors_;
};
