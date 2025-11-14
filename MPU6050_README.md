# MPU6050 DMP驱动库使用说明

## 概述

这是一个为ESP32-C3设计的MPU6050驱动库，支持使用DMP (Digital Motion Processor)进行姿态解算。库设计具有良好的扩展性，支持添加多个MPU6050传感器。

## 功能特点

- ✅ 支持MPU6050 DMP姿态融合算法
- ✅ 输出四元数、欧拉角、陀螺仪和加速度计数据
- ✅ 支持多个MPU6050传感器（可扩展）
- ✅ 基于ESP-IDF的I2C Master驱动
- ✅ 完整的错误处理

## 硬件连接

当前配置：
- **SCL**: GPIO11
- **SDA**: GPIO7
- **I2C地址**: 0x68
- **I2C频率**: 400kHz

```
ESP32-C3        MPU6050
---------       --------
GPIO11    <-->  SCL
GPIO7     <-->  SDA
3.3V      <-->  VCC
GND       <-->  GND
```

## 使用方法

### 1. 基本使用

在 `main.cpp` 中初始化传感器：

```cpp
#include "sensor_data.hpp"

extern "C" void app_main() {
    // 初始化MPU6050传感器
    esp_err_t ret = init_mpu6050_sensors();
    if (ret != ESP_OK) {
        ESP_LOGE("MAIN", "Failed to initialize MPU6050");
        return;
    }

    while (1) {
        // 获取传感器数据
        auto data = get_sensor_data();
        
        // data格式: [qw, qx, qy, qz, gyro_x, gyro_y, gyro_z, accel_x, accel_y]
        // 使用数据...
        
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
```

### 2. 高级使用 - 直接使用MPU6050类

```cpp
#include "mpu6050.hpp"

MPU6050Manager manager;

// 初始化I2C总线
manager.init_i2c_bus(GPIO_NUM_11, GPIO_NUM_7);

// 添加传感器
int sensor0 = manager.add_sensor(0x68);  // 第一个传感器
int sensor1 = manager.add_sensor(0x69);  // 第二个传感器 (需要修改AD0引脚)

// 初始化所有传感器
manager.init_all_sensors();

// 读取传感器数据
MPU6050::SensorData data;
manager.read_sensor_data(0, data);

// 访问数据
printf("Quaternion: [%.2f, %.2f, %.2f, %.2f]\n", 
       data.quaternion[0], data.quaternion[1], 
       data.quaternion[2], data.quaternion[3]);
       
printf("Euler: Yaw=%.1f°, Pitch=%.1f°, Roll=%.1f°\n",
       data.euler[0], data.euler[1], data.euler[2]);
       
printf("Gyro: [%.1f, %.1f, %.1f] °/s\n",
       data.gyro[0], data.gyro[1], data.gyro[2]);
       
printf("Accel: [%.2f, %.2f, %.2f] g\n",
       data.accel[0], data.accel[1], data.accel[2]);
       
printf("Temperature: %.1f°C\n", data.temperature);
```

## 数据结构

### SensorData结构体

```cpp
struct SensorData {
    float quaternion[4];    // 四元数 [w, x, y, z]
    float euler[3];         // 欧拉角 [yaw, pitch, roll] (度)
    float gyro[3];          // 陀螺仪 [x, y, z] (度/秒)
    float accel[3];         // 加速度计 [x, y, z] (g)
    float temperature;      // 温度 (摄氏度)
};
```

### get_sensor_data() 返回格式

返回 `std::array<uint16_t, 9>`，数据映射如下：

| 索引 | 数据 | 范围 | 说明 |
|------|------|------|------|
| 0 | Quaternion W | 0-1000 | 四元数W分量 (归一化到0-1000) |
| 1 | Quaternion X | 0-1000 | 四元数X分量 |
| 2 | Quaternion Y | 0-1000 | 四元数Y分量 |
| 3 | Quaternion Z | 0-1000 | 四元数Z分量 |
| 4 | Gyro X | 0-1000 | 陀螺仪X轴 (±2000°/s映射) |
| 5 | Gyro Y | 0-1000 | 陀螺仪Y轴 |
| 6 | Gyro Z | 0-1000 | 陀螺仪Z轴 |
| 7 | Accel X | 0-1000 | 加速度X轴 (±2g映射) |
| 8 | Accel Y | 0-1000 | 加速度Y轴 |

## 添加更多传感器

支持添加多个MPU6050传感器（需要不同的I2C地址）：

### 硬件配置

MPU6050的I2C地址由AD0引脚决定：
- AD0接GND: 地址为0x68
- AD0接VCC: 地址为0x69

### 代码示例

```cpp
#include "mpu6050.hpp"

// 创建管理器
MPU6050Manager manager;

// 初始化I2C总线
manager.init_i2c_bus(GPIO_NUM_11, GPIO_NUM_7);

// 添加多个传感器
int sensor0 = manager.add_sensor(0x68);  // AD0=GND
int sensor1 = manager.add_sensor(0x69);  // AD0=VCC
// 可以继续添加更多传感器（使用I2C多路复用器）

// 初始化所有传感器
manager.init_all_sensors();

// 读取不同传感器的数据
MPU6050::SensorData data0, data1;
manager.read_sensor_data(0, data0);
manager.read_sensor_data(1, data1);
```

## DMP固件说明

⚠️ **重要提示**：当前代码包含的是简化的DMP固件示例。要获得完整的姿态解算功能，需要：

1. 从InvenSense/TDK官网下载Motion Driver SDK
2. 或使用开源库（如I2Cdevlib）提供的完整DMP固件
3. 将完整固件数据（约3KB）替换到 `mpu6050_dmp.cpp` 中

完整固件包含：
- 姿态融合算法
- 四元数计算
- 陀螺仪和加速度计数据处理

如果不使用DMP，可以使用 `read_raw_data()` 方法读取原始传感器数据。

## API参考

### MPU6050Manager类

#### 方法

- `init_i2c_bus(scl_io, sda_io, freq_hz)` - 初始化I2C总线
- `add_sensor(dev_addr)` - 添加传感器，返回传感器索引
- `init_all_sensors()` - 初始化所有已添加的传感器
- `read_sensor_data(sensor_idx, data)` - 读取指定传感器的数据
- `get_sensor_count()` - 获取传感器数量

### MPU6050类

#### 方法

- `init()` - 初始化MPU6050硬件
- `init_dmp()` - 初始化DMP
- `enable_dmp(enable)` - 使能/禁用DMP
- `read_dmp_data(data)` - 读取DMP处理后的数据
- `read_raw_data(data)` - 读取原始传感器数据
- `is_dmp_ready()` - 检查DMP数据是否就绪
- `get_fifo_count()` - 获取FIFO中的数据量
- `reset_fifo()` - 重置FIFO
- `get_device_id()` - 获取设备ID (应返回0x68)

## 配置参数

可在 `mpu6050.cpp` 中修改以下参数：

```cpp
// 采样率配置
#define DMP_SAMPLE_RATE 100  // Hz

// 陀螺仪量程: ±2000°/s
// 加速度计量程: ±2g
// DLPF带宽: 44Hz
```

## 故障排除

### 1. WHO_AM_I检查失败

```
E (xxx) MPU6050: Invalid WHO_AM_I value: 0xFF, expected 0x68
```

**解决方案**：
- 检查I2C接线
- 确认MPU6050供电正常
- 检查I2C地址是否正确
- 尝试降低I2C频率

### 2. FIFO溢出

```
W (xxx) MPU6050: FIFO overflow, reset
```

**解决方案**：
- 提高读取频率
- 检查任务调度是否正常

### 3. DMP数据未就绪

```
E (xxx) MPU6050: DMP not enabled
```

**解决方案**：
- 确保调用了 `init_mpu6050_sensors()`
- 检查DMP初始化是否成功

## 性能参数

- **DMP输出频率**: 40Hz (可配置)
- **I2C速度**: 400kHz
- **陀螺仪量程**: ±2000°/s
- **加速度计量程**: ±2g
- **温度测量范围**: -40°C ~ +85°C

## 许可证

本驱动库基于ESP-IDF框架开发，遵循相关开源协议。

## 参考资料

- [MPU6050数据手册](https://invensense.tdk.com/wp-content/uploads/2015/02/MPU-6000-Datasheet1.pdf)
- [ESP-IDF I2C驱动文档](https://docs.espressif.com/projects/esp-idf/en/latest/esp32c3/api-reference/peripherals/i2c.html)
- [InvenSense Motion Driver](https://github.com/jrowberg/i2cdevlib)
