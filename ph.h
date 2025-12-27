#ifndef PH_SENSOR_H
#define PH_SENSOR_H

#include <stdbool.h>

// 有效电压范围
#define PH_MIN_VOLTAGE 0.1f
#define PH_MAX_VOLTAGE 3.0f

void ph_sensor_init(void);
void ph_sensor_update(float voltage, float temperature);
float ph_sensor_get_value(void);
void ph_sensor_set_calibration(float neutral_voltage, float slope, float temp_coeff);
bool ph_sensor_is_valid(void);

#endif // PH_SENSOR_H