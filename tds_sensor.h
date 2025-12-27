#ifndef __TDS_SENSOR_H__
#define __TDS_SENSOR_H__

#include <stdint.h>

// TDS传感器配置
#define TDS_SENSOR_CHANNEL 0  // 使用ADS1115的A0通道
#define TDS_VREF 3.3f         // ADS1115参考电压（根据实际电路调整）
#define TDS_SAMPLE_COUNT 30   // 采样点数
#define TDS_TEMP_COMPENSATION 0.02f // 温度补偿系数

// 初始化TDS传感器
void tds_sensor_init(void);

// 更新TDS传感器读数
void tds_sensor_update(float voltage, float temperature);

// 获取当前TDS值（ppm）
float tds_sensor_get_value(void);

void tds_sensor_set_calibration_factor(float factor);
void tds_sensor_calibrate_dry_point(float voltage);

#endif // __TDS_SENSOR_H__