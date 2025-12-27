#include "ph.h"
#include "esp_log.h"

static const char *PH_TAG = "PH_SENSOR";

// 校准参数
static float ph_neutral_voltage = 1.50f; // pH7时电压
static float ph_slope = -0.057f;         // 负斜率 (电压随pH增加而降低)
static float temp_coeff = 0.003f;

// 当前值
static float current_ph = 7.0f;
static bool ph_valid = false;

void ph_sensor_init(void) {
    current_ph = 7.0f;
    ph_valid = false;
}

void ph_sensor_set_calibration(float neutral_voltage, float slope, float coeff) {
    ph_neutral_voltage = neutral_voltage;
    ph_slope = slope;
    temp_coeff = coeff;
    ESP_LOGI(PH_TAG, "New calibration: neutral=%.3fV, slope=%.4f, temp_coeff=%.5f", 
             neutral_voltage, slope, coeff);
}

void ph_sensor_update(float voltage, float temperature) {
    // 验证电压范围
    if (voltage < PH_MIN_VOLTAGE || voltage > PH_MAX_VOLTAGE) {
        ESP_LOGE(PH_TAG, "Invalid voltage: %.3fV (valid range: %.1f-%.1fV)", 
                voltage, PH_MIN_VOLTAGE, PH_MAX_VOLTAGE);
        ph_valid = false;
        return;
    }
    
    // 温度补偿后的斜率
    float compensated_slope = ph_slope * (1.0f + temp_coeff * (temperature - 25.0f));
    
    // 正确计算公式：pH = 7.0 + (neutral_voltage - voltage) / slope
    // 注意：slope应为负值
    float calculated_ph = 7.0f + (ph_neutral_voltage - voltage) / compensated_slope;
    
    ESP_LOGI(PH_TAG, "Input: V=%.3fV, T=%.1f°C → pH=%.2f", 
            voltage, temperature, calculated_ph);
    
    // 限制在合理范围内
    if (calculated_ph < 0.0f) {
        current_ph = 0.0f;
        ph_valid = false;
        ESP_LOGW(PH_TAG, "pH < 0, check calibration!");
    } else if (calculated_ph > 14.0f) {
        current_ph = 14.0f;
        ph_valid = false;
        ESP_LOGW(PH_TAG, "pH > 14, check calibration!");
    } else {
        current_ph = calculated_ph;
        ph_valid = true;
    }
}

float ph_sensor_get_value(void) {
    return current_ph;
}

bool ph_sensor_is_valid(void) {
    return ph_valid;
}