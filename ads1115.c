#include "ads1115.h"

// I2C读写地址定义
#define ADS1115_ADDRESS_W (ADS1115_ADDRESS << 1)       // 写地址
#define ADS1115_ADDRESS_R ((ADS1115_ADDRESS << 1) | 1) // 读地址

// 最大通道数
#define ADS1115_MAX_CHANNEL 4

// 配置结构体实例
static ADS1115_InitTypeDef ADS1115_InitType;

// 全局变量
int16_t ADS1115_RawData[4] = {0};
i2c_port_t active_i2c_port = I2C_MASTER_PORT_0;

// 日志标签
static const char *TAG = "ADS1115";

/**
 * @brief 初始化I2C主控制器
 */
esp_err_t ads1115_i2c_master_init(void)
{
    ESP_LOGI(TAG, "Initializing I2C port %d on SDA:%d, SCL:%d", 
             active_i2c_port, ADS1115_SDA_PIN, ADS1115_SCL_PIN);
    
    // 配置I2C
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = ADS1115_SDA_PIN,
        .scl_io_num = ADS1115_SCL_PIN,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_MASTER_FREQ_HZ,
    };
    
    // 应用配置
    esp_err_t ret = i2c_param_config(active_i2c_port, &conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "i2c_param_config failed: %s", esp_err_to_name(ret));
        return ret;
    }
    
    // 修复参数问题
    ret = i2c_driver_install(active_i2c_port, 
                             I2C_MODE_MASTER,
                             0,  // slv_rx_buf_len (主模式设为0)
                             0,  // slv_tx_buf_len (主模式设为0)
                             0); // intr_alloc_flags (默认0)
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "i2c_driver_install failed: %s", esp_err_to_name(ret));
    }
    
    return ret;
}

/**
 * @brief 切换I2C控制器
 */
void ADS1115_SwitchI2CController(i2c_port_t new_port)
{
    if(new_port != active_i2c_port && new_port <= I2C_NUM_1) {
        // 更新活跃端口
        active_i2c_port = new_port;
        ESP_LOGI(TAG, "Switched to I2C port %d", active_i2c_port);
        
        // 重新安装新端口的驱动
        esp_err_t ret = i2c_driver_install(active_i2c_port,
                                         I2C_MODE_MASTER,
                                         0,
                                         0,
                                         0);
        
        if(ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to reinstall I2C driver: %s", esp_err_to_name(ret));
        }
    }
}

/**
 * @brief ADS1115初始化
 */
void ADS1115_Init()
{
    // 设置默认配置
    ADS1115_UserConfig1();
}

/**
 * @brief 配置ADS1115寄存器
 */
esp_err_t ADS1115_Config(ADS1115_InitTypeDef *ADS1115_InitStruct)
{
    uint16_t Config = ADS1115_InitStruct->OS | ADS1115_InitStruct->MUX |
                     ADS1115_InitStruct->PGA | ADS1115_InitStruct->MODE |
                     ADS1115_InitStruct->DataRate | ADS1115_InitStruct->COMP_MODE |
                     ADS1115_InitStruct->COMP_POL | ADS1115_InitStruct->COMP_LAT |
                     ADS1115_InitStruct->COMP_QUE;

    // 使用标准I2C写入配置
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, ADS1115_ADDRESS_W, true);
    i2c_master_write_byte(cmd, ADS1115_CONFIG_REG, true);
    i2c_master_write_byte(cmd, (Config >> 8) & 0xFF, true);
    i2c_master_write_byte(cmd, Config & 0xFF, true);
    i2c_master_stop(cmd);
    
    esp_err_t ret = i2c_master_cmd_begin(active_i2c_port, cmd, 
                                        pdMS_TO_TICKS(I2C_MASTER_TIMEOUT_MS));
    i2c_cmd_link_delete(cmd);
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Configuration failed: %s", esp_err_to_name(ret));
    }
    
    return ret;
}

/**
 * @brief 单次转换模式配置
 */
void ADS1115_UserConfig1()
{
    ADS1115_InitType.COMP_LAT = ADS1115_COMP_LAT_0;
    ADS1115_InitType.COMP_MODE = ADS1115_COMP_MODE_0;
    ADS1115_InitType.COMP_POL = ADS1115_COMP_POL_0;
    ADS1115_InitType.DataRate = ADS1115_DataRate_475;
    ADS1115_InitType.MODE = ADS1115_MODE_SingleConver;
    ADS1115_InitType.MUX = ADS1115_MUX_Channel_0;
    ADS1115_InitType.OS = ADS1115_OS_SingleConverStart;
    ADS1115_InitType.PGA = ADS1115_PGA_6_144V,
    ADS1115_InitType.COMP_QUE = ADS1115_COMP_QUE_3;  // 禁用比较器

    ADS1115_Config(&ADS1115_InitType);
}

/**
 * @brief 连续转换模式配置
 */
void ADS1115_UserConfig2()
{
    ADS1115_InitType.COMP_LAT = ADS1115_COMP_LAT_0;
    ADS1115_InitType.COMP_MODE = ADS1115_COMP_MODE_0;
    ADS1115_InitType.COMP_POL = ADS1115_COMP_POL_0;
    ADS1115_InitType.DataRate = ADS1115_DataRate_128; // 使用128SPS
    ADS1115_InitType.MODE = ADS1115_MODE_ContinuConver;
    ADS1115_InitType.MUX = ADS1115_MUX_Channel_0;
    ADS1115_InitType.OS = 0x0000;
    ADS1115_InitType.PGA = ADS1115_PGA_6_144V;
    ADS1115_InitType.COMP_QUE = ADS1115_COMP_QUE_3;

    ADS1115_Config(&ADS1115_InitType);
}

/**
 * @brief 读取ADS1115原始数据
 */
esp_err_t ADS1115_ReadRawData(int16_t *rawData)
{
    uint8_t data[2];
    esp_err_t ret;
    
    // 设置指向转换寄存器
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, ADS1115_ADDRESS_W, true);
    i2c_master_write_byte(cmd, ADS1115_CONVERSION_REG, true);
    i2c_master_stop(cmd);
    ret = i2c_master_cmd_begin(active_i2c_port, cmd, pdMS_TO_TICKS(I2C_MASTER_TIMEOUT_MS));
    i2c_cmd_link_delete(cmd);
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Set conversion reg failed: %s", esp_err_to_name(ret));
        return ret;
    }
    
    // 读取转换结果
    cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, ADS1115_ADDRESS_R, true);
    i2c_master_read_byte(cmd, &data[0], I2C_MASTER_ACK);
    i2c_master_read_byte(cmd, &data[1], I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    ret = i2c_master_cmd_begin(active_i2c_port, cmd, pdMS_TO_TICKS(I2C_MASTER_TIMEOUT_MS));
    i2c_cmd_link_delete(cmd);
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Read conversion data failed: %s", esp_err_to_name(ret));
        return ret;
    }
    
    *rawData = (data[0] << 8) | data[1];
    ESP_LOGD(TAG, "Raw data: %d (0x%04X)", *rawData, *rawData);
    return ESP_OK;
}

/**
 * @brief 读取配置寄存器
 */
uint16_t ADS1115_ReadConfigRegister(void)
{
    uint8_t data[2];
    esp_err_t ret;
    
    // 设置指向配置寄存器
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, ADS1115_ADDRESS_W, true);
    i2c_master_write_byte(cmd, ADS1115_CONFIG_REG, true);
    i2c_master_stop(cmd);
    ret = i2c_master_cmd_begin(active_i2c_port, cmd, pdMS_TO_TICKS(I2C_MASTER_TIMEOUT_MS));
    i2c_cmd_link_delete(cmd);
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Set config reg failed: %s", esp_err_to_name(ret));
        return 0xFFFF;
    }
    
    // 读取配置寄存器值
    cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, ADS1115_ADDRESS_R, true);
    i2c_master_read_byte(cmd, &data[0], I2C_MASTER_ACK);
    i2c_master_read_byte(cmd, &data[1], I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    ret = i2c_master_cmd_begin(active_i2c_port, cmd, pdMS_TO_TICKS(I2C_MASTER_TIMEOUT_MS));
    i2c_cmd_link_delete(cmd);
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Read config data failed: %s", esp_err_to_name(ret));
        return 0xFFFF;
    }
    
    uint16_t config = (data[0] << 8) | data[1];
    ESP_LOGI(TAG, "Config register: 0x%04X", config);
    return config;
}

/**
 * @brief I2C设备扫描
 */
void ADS1115_I2C_Scan(void)
{
    ESP_LOGI(TAG, "Scanning I2C bus on port %d...", active_i2c_port);
    
    for (uint8_t addr = 0x08; addr < 0x78; addr++) {
        i2c_cmd_handle_t cmd = i2c_cmd_link_create();
        i2c_master_start(cmd);
        i2c_master_write_byte(cmd, (addr << 1) | I2C_MASTER_WRITE, true);
        i2c_master_stop(cmd);
        
        esp_err_t ret = i2c_master_cmd_begin(active_i2c_port, cmd, pdMS_TO_TICKS(50));
        i2c_cmd_link_delete(cmd);
        
        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "Found device at address: 0x%02X", addr);
        } else if (ret != ESP_ERR_TIMEOUT) {
            ESP_LOGD(TAG, "Scan error at 0x%02X: %s", addr, esp_err_to_name(ret));
        }
    }
}

/**
 * @brief 切换ADS1115通道
 */
esp_err_t ADS1115_ScanChannel(uint8_t channel)
{
    static uint16_t channel_mux[] = {
        ADS1115_MUX_Channel_0,
        ADS1115_MUX_Channel_1,
        ADS1115_MUX_Channel_2,
        ADS1115_MUX_Channel_3
    };
    
    if (channel >= ADS1115_MAX_CHANNEL) {
        return ESP_ERR_INVALID_ARG;
    }
    
    // 重要：保存当前配置
    ADS1115_InitTypeDef prev_config = ADS1115_InitType;
    
    // 仅更新MUX设置
    ADS1115_InitType.MUX = channel_mux[channel];
    
    esp_err_t ret = ADS1115_Config(&ADS1115_InitType);
    if (ret != ESP_OK) {
        // 恢复原配置
        ADS1115_InitType = prev_config;
        return ret;
    }
    
    // 单次转换模式需要启动转换
    if(ADS1115_InitType.MODE == ADS1115_MODE_SingleConver) {
        ADS1115_InitType.OS = ADS1115_OS_SingleConverStart;
        ret = ADS1115_Config(&ADS1115_InitType);
        if (ret != ESP_OK) {
            ADS1115_InitType = prev_config;
            return ret;
        }
    }
    
    // 增加稳定时间 (根据数据速率调整)
    uint32_t delay_ms = 1000 / (1 << (ADS1115_InitType.DataRate >> 5)) + 2;
    vTaskDelay(pdMS_TO_TICKS(delay_ms));
    
    return ESP_OK;
}


void ADS1115_ValidateConfig()
{
    uint16_t expected_config = ADS1115_InitType.OS | 
                              ADS1115_InitType.MUX |
                              ADS1115_InitType.PGA |
                              ADS1115_InitType.MODE |
                              ADS1115_InitType.DataRate |
                              ADS1115_InitType.COMP_MODE |
                              ADS1115_InitType.COMP_POL |
                              ADS1115_InitType.COMP_LAT |
                              ADS1115_InitType.COMP_QUE;
    
    uint16_t actual_config = ADS1115_ReadConfigRegister();
    
    if (expected_config != actual_config) {
        ESP_LOGE(TAG, "配置不匹配! 预期: 0x%04X, 实际: 0x%04X", 
                expected_config, actual_config);
    } else {
        ESP_LOGI(TAG, "配置验证成功: 0x%04X", actual_config);
    }
}

/**
 * @brief 原始数据转电压值
 */
float ADS1115_RawDataToVoltage(int16_t rawData)
{
    // 根据PGA设置计算LSB大小（单位：伏特）
    float LSB_size = 0.0f;
    
    switch (ADS1115_InitType.PGA)
    {
        case ADS1115_PGA_6_144V: LSB_size = 6.144f / 32768.0f; break;  // 187.5 µV/LSB
        case ADS1115_PGA_4_096V: LSB_size = 4.096f / 32768.0f; break;  // 125 µV/LSB
        case ADS1115_PGA_2_048V: LSB_size = 2.048f / 32768.0f; break;  // 62.5 µV/LSB
        case ADS1115_PGA_1_024V: LSB_size = 1.024f / 32768.0f; break;  // 31.25 µV/LSB
        case ADS1115_PGA_0_512V: LSB_size = 0.512f / 32768.0f; break;  // 15.625 µV/LSB
        case ADS1115_PGA_0_256V: LSB_size = 0.256f / 32768.0f; break;  // 7.8125 µV/LSB
        default: return 0.0f;
    }
    
    float voltage = rawData * LSB_size;
    ESP_LOGD(TAG, "Raw: %d -> Voltage: %.3fV", rawData, voltage);
    return voltage;
}

/**
 * @brief 刷新所有通道数据
 */
esp_err_t ADS1115_RefreshAllChannel(void)
{
    static uint8_t channel = 0;
    int16_t rawData;
    
    // 切换到当前通道
    esp_err_t ret = ADS1115_ScanChannel(channel);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "通道 %d 切换失败: %s", 
                channel, esp_err_to_name(ret));
        return ret;
    }
    
    // 读取数据
    ret = ADS1115_ReadRawData(&rawData);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "通道 %d 读取失败: %s", 
                channel, esp_err_to_name(ret));
        return ret;
    }
    
    // 保存数据
    ADS1115_RawData[channel] = rawData;
    
    // 记录原始值和计算值
    float voltage = ADS1115_RawDataToVoltage(rawData);
    ESP_LOGD(TAG, "通道 %d: 原始值=%d, 电压=%.3fV", 
            channel, rawData, voltage);
    
    // 循环切换通道
    channel = (channel + 1) % ADS1115_MAX_CHANNEL;
    return ESP_OK;
}

void ADS1115_HardwareDiagnostics()
{
    // 1. 读取VDD电压
    ADS1115_ScanChannel(1); // 假设A1连接VDD
    vTaskDelay(pdMS_TO_TICKS(20));
    int16_t vdd_raw;
    if (ADS1115_ReadRawData(&vdd_raw) == ESP_OK) {
        float vdd_voltage = ADS1115_RawDataToVoltage(vdd_raw);
        ESP_LOGI(TAG, "VDD测量: %.3fV (原始值: %d)", vdd_voltage, vdd_raw);
    }
    
    // 2. 读取GND电压
    ADS1115_ScanChannel(3); // 假设A3连接GND
    vTaskDelay(pdMS_TO_TICKS(20));
    int16_t gnd_raw;
    if (ADS1115_ReadRawData(&gnd_raw) == ESP_OK) {
        float gnd_voltage = ADS1115_RawDataToVoltage(gnd_raw);
        ESP_LOGI(TAG, "GND测量: %.3fV (原始值: %d)", gnd_voltage, gnd_raw);
    }
    
}