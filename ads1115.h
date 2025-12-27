#ifndef __ADS1115_H__
#define __ADS1115_H__

#include "driver/i2c.h"
#include <stdint.h>
#include "esp_log.h"
#include "esp_system.h"
#include "esp_chip_info.h"

// I2C配置
#define I2C_MASTER_PORT_0     I2C_NUM_0
#define I2C_MASTER_PORT_1     I2C_NUM_1
#define I2C_MASTER_FREQ_HZ    100000
#define I2C_MASTER_TIMEOUT_MS 100

// 推荐GPIO配置
#ifndef ADS1115_SDA_PIN
#define ADS1115_SDA_PIN       8
#endif

#ifndef ADS1115_SCL_PIN
#define ADS1115_SCL_PIN       9
#endif

// I2C地址配置
#define ADS1115_ADDR_GND      0x48
#define ADS1115_ADDR_VDD      0x49
#define ADS1115_ADDR_SDA      0x4A
#define ADS1115_ADDR_SCL      0x4B

#ifndef ADS1115_ADDRESS
#define ADS1115_ADDRESS       ADS1115_ADDR_GND
#endif

// 寄存器指针
#define ADS1115_CONVERSION_REG 0x00
#define ADS1115_CONFIG_REG     0x01
#define ADS1115_LO_THRESH_REG  0x02
#define ADS1115_HI_THRESH_REG  0x03

// 配置寄存器选项
#define ADS1115_OS_SingleConverStart     0x8000
#define ADS1115_OS_OperationalStatus     0x0000
#define ADS1115_MUX_Channel_0            0x4000
#define ADS1115_MUX_Channel_1            0x5000
#define ADS1115_MUX_Channel_2            0x6000
#define ADS1115_MUX_Channel_3            0x7000
#define ADS1115_PGA_6_144V              0x0000
#define ADS1115_PGA_4_096V              0x0200
#define ADS1115_PGA_2_048V              0x0400
#define ADS1115_PGA_1_024V              0x0600
#define ADS1115_PGA_0_512V              0x0800
#define ADS1115_PGA_0_256V              0x0A00
#define ADS1115_DataRate_128            0x0080 // 128SPS
#define ADS1115_MODE_ContinuConver       0x0000
#define ADS1115_MODE_SingleConver        0x0100
#define ADS1115_DataRate_8               0x0000
#define ADS1115_DataRate_16              0x0020
#define ADS1115_DataRate_32              0x0040
#define ADS1115_DataRate_64              0x0060
#define ADS1115_DataRate_128             0x0080
#define ADS1115_DataRate_250             0x00A0
#define ADS1115_DataRate_475             0x00C0
#define ADS1115_DataRate_860             0x00E0
#define ADS1115_COMP_MODE_0              0x0000
#define ADS1115_COMP_MODE_1              0x0010
#define ADS1115_COMP_POL_0               0x0000
#define ADS1115_COMP_POL_1               0x0008
#define ADS1115_COMP_LAT_0               0x0000
#define ADS1115_COMP_LAT_1               0x0004
#define ADS1115_COMP_QUE_0               0x0000
#define ADS1115_COMP_QUE_1               0x0001
#define ADS1115_COMP_QUE_2               0x0002
#define ADS1115_COMP_QUE_3               0x0003

// 配置结构体
typedef struct {
    uint16_t OS;
    uint16_t MUX;
    uint16_t PGA;
    uint16_t MODE;
    uint16_t DataRate;
    uint16_t COMP_MODE;
    uint16_t COMP_POL;
    uint16_t COMP_LAT;
    uint16_t COMP_QUE;
} ADS1115_InitTypeDef;

extern int16_t ADS1115_RawData[4];
extern i2c_port_t active_i2c_port;

// 修改函数声明为一致的类型
esp_err_t ADS1115_RefreshAllChannel(void);
esp_err_t ADS1115_ScanChannel(uint8_t channel);
esp_err_t ADS1115_ReadRawData(int16_t *rawData);

// 新增函数声明
esp_err_t ads1115_i2c_master_init(void);
void ADS1115_Init(void);
void ADS1115_UserConfig1(void);
void ADS1115_UserConfig2(void);
float ADS1115_RawDataToVoltage(int16_t rawData);
uint16_t ADS1115_ReadConfigRegister(void);
void ADS1115_I2C_Scan(void);
void ADS1115_SwitchI2CController(i2c_port_t new_port);

#endif // __ADS1115_H__