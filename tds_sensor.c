#include "tds_sensor.h"
#include "ads1115.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "TDS_SENSOR";

// 校准参数
static float tds_calibration_factor = 1.0f;
static float dry_point_voltage = 0.0f;


// TDS传感器数据结构
typedef struct {
    float voltage_buffer[TDS_SAMPLE_COUNT]; // 电压采样缓冲区
    uint8_t buffer_index;                   // 当前缓冲区索引
    float tds_value;                        // 当前TDS值（ppm）
} tds_sensor_t;

static tds_sensor_t tds_sensor;

// 初始化TDS传感器
void tds_sensor_init(void) {
    memset(&tds_sensor, 0, sizeof(tds_sensor_t));
    ESP_LOGI(TAG, "TDS sensor initialized");
}

void tds_sensor_set_calibration_factor(float factor)
{
    tds_calibration_factor = factor;
    ESP_LOGI(TAG, "New calibration factor: %.2f", factor);
}

void tds_sensor_calibrate_dry_point(float voltage)
{
    dry_point_voltage = voltage;
    ESP_LOGI(TAG, "Dry point calibration set to %.3fV", voltage);
}

// 更新TDS传感器读数（使用实际温度）
void tds_sensor_update(float voltage, float actual_temperature) {
    // 更新电压缓冲区
    tds_sensor.voltage_buffer[tds_sensor.buffer_index] = voltage;
    tds_sensor.buffer_index = (tds_sensor.buffer_index + 1) % TDS_SAMPLE_COUNT;
    
    // 计算平均电压（替代中位数算法）
    float avg_voltage = 0.0f;
    for (int i = 0; i < TDS_SAMPLE_COUNT; i++) {
        avg_voltage += tds_sensor.voltage_buffer[i];
    }
    avg_voltage /= TDS_SAMPLE_COUNT;
    
    // 使用实际温度进行补偿
    float compensation_coef = 1.0f + TDS_TEMP_COMPENSATION * (actual_temperature - 25.0f);
    float comp_voltage = avg_voltage / compensation_coef;
    
    // 计算TDS值（使用DFRobot的三次多项式公式）
    tds_sensor.tds_value = (133.42f * comp_voltage * comp_voltage * comp_voltage
                          - 255.86f * comp_voltage * comp_voltage
                          + 857.39f * comp_voltage) * 0.5f;
    
    ESP_LOGD(TAG, "Voltage: %.3fV, Temp: %.1f°C, Compensated: %.3fV, TDS: %.0fppm", 
             avg_voltage, actual_temperature, comp_voltage, tds_sensor.tds_value);
}

// 获取当前TDS值（ppm）
float tds_sensor_get_value(void) {
    return tds_sensor.tds_value;
}