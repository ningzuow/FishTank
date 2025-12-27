#include "ds18b20.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "DS18B20";
static ds18b20_config_t config;

// 延时函数(微秒)
static void delay_us(uint32_t us) {
    uint32_t start = esp_timer_get_time();
    while (esp_timer_get_time() - start < us) {}
}

// 复位OneWire总线
static bool onewire_reset() {
    gpio_set_direction(config.data_pin, GPIO_MODE_OUTPUT);
    gpio_set_level(config.data_pin, 0);
    delay_us(480);
    
    gpio_set_direction(config.data_pin, GPIO_MODE_INPUT);
    delay_us(70);
    
    bool presence = !gpio_get_level(config.data_pin);
    delay_us(410);
    
    return presence;
}

// 写一位
static void onewire_write_bit(uint8_t bit) {
    gpio_set_direction(config.data_pin, GPIO_MODE_OUTPUT);
    gpio_set_level(config.data_pin, 0);
    delay_us(bit ? 1 : 60);
    gpio_set_level(config.data_pin, 1);
    delay_us(bit ? 60 : 1);
}

// 读一位
static uint8_t onewire_read_bit() {
    gpio_set_direction(config.data_pin, GPIO_MODE_OUTPUT);
    gpio_set_level(config.data_pin, 0);
    delay_us(1);
    
    gpio_set_direction(config.data_pin, GPIO_MODE_INPUT);
    delay_us(14);
    
    uint8_t bit = gpio_get_level(config.data_pin);
    delay_us(45);
    return bit;
}

// 写一个字节
static void onewire_write_byte(uint8_t byte) {
    for (int i = 0; i < 8; i++) {
        onewire_write_bit(byte & 0x01);
        byte >>= 1;
    }
}

// 读一个字节
static uint8_t onewire_read_byte() {
    uint8_t byte = 0;
    for (int i = 0; i < 8; i++) {
        byte |= (onewire_read_bit() << i);
    }
    return byte;
}

// CRC8校验
static uint8_t onewire_crc8(const uint8_t *addr, uint8_t len) {
    uint8_t crc = 0;
    while (len--) {
        uint8_t inbyte = *addr++;
        for (int i = 8; i; i--) {
            uint8_t mix = (crc ^ inbyte) & 0x01;
            crc >>= 1;
            if (mix) crc ^= 0x8C;
            inbyte >>= 1;
        }
    }
    return crc;
}

// 初始化
void ds18b20_init(const ds18b20_config_t *config_ptr) {
    config = *config_ptr;
    gpio_reset_pin(config.data_pin);
}

// 读取温度
float ds18b20_read_temp() {
    // 复位总线
    if (!onewire_reset()) {
        ESP_LOGE(TAG, "No device found");
        return DS18B20_ERR_NO_DEVICE;
    }
    
    // 跳过ROM寻址
    onewire_write_byte(0xCC);
    
    // 启动温度转换
    onewire_write_byte(0x44);
    
    // 等待转换完成 (最大750ms)
    if (config.parasite_power) {
        gpio_set_direction(config.data_pin, GPIO_MODE_OUTPUT);
        gpio_set_level(config.data_pin, 1);
        vTaskDelay(750 / portTICK_PERIOD_MS);
    } else {
        uint32_t start = esp_timer_get_time();
        while (!onewire_read_bit() && (esp_timer_get_time() - start < 750000)) {
            vTaskDelay(10 / portTICK_PERIOD_MS);
        }
    }
    
    // 再次复位总线
    if (!onewire_reset()) {
        return DS18B20_ERR_NO_DEVICE;
    }
    
    // 跳过ROM寻址
    onewire_write_byte(0xCC);
    
    // 读取暂存器
    onewire_write_byte(0xBE);
    
    // 读取9字节数据
    static uint8_t data[9];
    for (int i = 0; i < 9; i++) {
        data[i] = onewire_read_byte();
    }
    
    // CRC校验
    if (onewire_crc8(data, 8) != data[8]) {
        ESP_LOGE(TAG, "CRC mismatch");
        return DS18B20_ERR_INVALID_CRC;
    }
    
    // 转换温度值
    int16_t raw = (data[1] << 8) | data[0];
    float temperature = raw / 16.0f;
    return temperature;
}