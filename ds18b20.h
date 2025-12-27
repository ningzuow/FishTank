#ifndef __DS18B20_H__
#define __DS18B20_H__

#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"

// 错误代码
#define DS18B20_ERR_INVALID_CRC    -1000
#define DS18B20_ERR_INVALID_FAMILY -1001
#define DS18B20_ERR_NO_DEVICE      -1002

// 配置结构体
typedef struct {
    gpio_num_t data_pin;
    uint8_t parasite_power;
} ds18b20_config_t;

// 初始化DS18B20
void ds18b20_init(const ds18b20_config_t *config);

// 读取温度
float ds18b20_read_temp();

#endif // __DS18B20_H__