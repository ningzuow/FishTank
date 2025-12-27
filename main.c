#include <stdio.h>
#include <string.h>
#include <time.h>
#include "cJSON.h"// 新增JSON解析库
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_system.h"
#include "esp_chip_info.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "driver/gpio.h"
#include "driver/ledc.h"  // 新增PWM控制库
#include "ads1115.h"
#include "ds18b20.h"
#include "tds_sensor.h"
#include "ph.h"
#include "mqtt_client.h"
#include "esp_tls.h"
#include "esp_crt_bundle.h"
#include "esp_sntp.h"

// 硬件定义
#define LED_RED_GPIO    18
#define LED_GREEN_GPIO  19
#define LED_BLUE_GPIO   20

// PWM配置
#define LEDC_TIMER              LEDC_TIMER_0
#define LEDC_MODE               LEDC_LOW_SPEED_MODE
#define LEDC_CHANNEL_RED        LEDC_CHANNEL_0
#define LEDC_CHANNEL_GREEN      LEDC_CHANNEL_1
#define LEDC_CHANNEL_BLUE       LEDC_CHANNEL_2
#define LEDC_RESOLUTION         LEDC_TIMER_8_BIT  // 8位分辨率
#define LEDC_FREQ_HZ            5000              // PWM频率

// 华为云IoTDA连接参数
#define HW_IOT_HOST "937cd31926.st1.iotda-device.cn-north-4.myhuaweicloud.com"
#define HW_IOT_PORT 8883
#define CLIENT_ID "692ef114f69b1239b0845fbc_0001_0_0_2025120403"
#define USERNAME "692ef114f69b1239b0845fbc_0001"
#define PASSWORD "61fc2b76b6b9b270a056325cb63ad44abd8f168619e18f12da05cfbf6edf5868"

// WiFi配置
#define WIFI_SSID "yzzx"
#define WIFI_PASS "66666666"

// 主题定义
#define TOPIC_PROP_REPORT   "$oc/devices/692ef114f69b1239b0845fbc_0001/sys/properties/report"
#define TOPIC_COMMAND  "$oc/devices/692ef114f69b1239b0845fbc_0001/sys/commands/+"
#define TOPIC_RESPONSE "$oc/devices/692ef114f69b1239b0845fbc_0001/sys/commands/response"



// 传感器配置
#define DS18B20_GPIO GPIO_NUM_3
#define DS18B20_PARASITE_POWER 0
#define TDS_SENSOR_CHANNEL 0  // ADS1115 A0通道
#define PH_SENSOR_CHANNEL  1  // ADS1115 A1通道

// MQTT客户端句柄
static esp_mqtt_client_handle_t mqtt_client;

// 日志标签
static const char *TAG = "SENSORS";

// 全局变量
static bool mqtt_connected = false;
volatile float current_temperature = 25.0f;
float current_tds = 0.0f;
float current_ph = 7.0f;

// LED状态变量
static uint8_t led_r = 0;
static uint8_t led_g = 0;
static uint8_t led_b = 0;
static uint8_t led_brightness = 100;  // 默认亮度100%
static bool led_enabled = true;       // LED开关状态

// 校准模式设置
#define ENABLE_PH_CALIBRATION   0
#define ENABLE_TDS_CALIBRATION  0

// 初始化PWM控制器
void init_ledc() {
    // 配置定时器
    ledc_timer_config_t ledc_timer = {
        .duty_resolution = LEDC_RESOLUTION,
        .freq_hz = LEDC_FREQ_HZ,
        .speed_mode = LEDC_MODE,
        .timer_num = LEDC_TIMER
    };
    ledc_timer_config(&ledc_timer);

    // 配置红色通道
    ledc_channel_config_t ledc_channel_red = {
        .channel    = LEDC_CHANNEL_RED,
        .duty       = 0,
        .gpio_num   = LED_RED_GPIO,
        .speed_mode = LEDC_MODE,
        .timer_sel  = LEDC_TIMER
    };
    ledc_channel_config(&ledc_channel_red);

    // 配置绿色通道
    ledc_channel_config_t ledc_channel_green = {
        .channel    = LEDC_CHANNEL_GREEN,
        .duty       = 0,
        .gpio_num   = LED_GREEN_GPIO,
        .speed_mode = LEDC_MODE,
        .timer_sel  = LEDC_TIMER
    };
    ledc_channel_config(&ledc_channel_green);

    // 配置蓝色通道
    ledc_channel_config_t ledc_channel_blue = {
        .channel    = LEDC_CHANNEL_BLUE,
        .duty       = 0,
        .gpio_num   = LED_BLUE_GPIO,
        .speed_mode = LEDC_MODE,
        .timer_sel  = LEDC_TIMER
    };
    ledc_channel_config(&ledc_channel_blue);
}

// 设置LED颜色和亮度
void set_led_color(uint8_t r, uint8_t g, uint8_t b) {
    if (!led_enabled) {
        r = g = b = 0;  // 如果LED禁用，强制关闭
    }
    
    // 应用亮度调整
    uint32_t red_duty = (uint32_t)(r * led_brightness / 100.0);
    uint32_t green_duty = (uint32_t)(g * led_brightness / 100.0);
    uint32_t blue_duty = (uint32_t)(b * led_brightness / 100.0);
    
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL_RED, red_duty);
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL_GREEN, green_duty);
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL_BLUE, blue_duty);
    
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL_RED);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL_GREEN);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL_BLUE);
}

// MQTT事件处理
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, 
                              int32_t event_id, void *event_data) {
    esp_mqtt_event_handle_t event = event_data;
    
    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED: {
            ESP_LOGI(TAG, "MQTT connected");
            mqtt_connected = true;
            esp_mqtt_client_subscribe(mqtt_client, TOPIC_COMMAND, 1);
            ESP_LOGI(TAG, "Subscribed to command topic");
            break;
        }
            
        case MQTT_EVENT_DISCONNECTED: {
            ESP_LOGW(TAG, "MQTT disconnected");
            mqtt_connected = false;
            break;
        }
            
        case MQTT_EVENT_DATA: {
            ESP_LOGI(TAG, "MQTT_EVENT_DATA");
            char topic[event->topic_len + 1];
            char data[event->data_len + 1];
            memcpy(topic, event->topic, event->topic_len);
            topic[event->topic_len] = '\0';
            memcpy(data, event->data, event->data_len);
            data[event->data_len] = '\0';

            // 解析请求ID（从主题中提取）
            char *request_id = strrchr(topic, '/');
            if (request_id) request_id++;  // 跳过斜杠
            
            // 解析JSON命令
            cJSON *root = cJSON_Parse(data);
            if (!root) {
                ESP_LOGE(TAG, "JSON parse error");
                break;
            }
            
            // 提取命令参数
            cJSON *command = cJSON_GetObjectItem(root, "command_name");
            cJSON *paras = cJSON_GetObjectItem(root, "paras");
            
            if (command && paras) {
                const char *cmd_name = command->valuestring;
                ESP_LOGI(TAG, "Received command: %s", cmd_name);
                
                // 处理开关命令
                if (strcmp(cmd_name, "Switch") == 0) {
                    cJSON *state = cJSON_GetObjectItem(paras, "state");
                    if (state) {
                        led_enabled = (state->valueint != 0);
                        ESP_LOGI(TAG, "LED state: %s", led_enabled ? "ON" : "OFF");
                        set_led_color(led_r, led_g, led_b);  // 应用新状态
                    }
                }
                // 处理亮度命令
                else if (strcmp(cmd_name, "SetBright") == 0) {
                    cJSON *bright = cJSON_GetObjectItem(paras, "brightness");
                    if (bright) {
                        led_brightness = bright->valueint;
                        ESP_LOGI(TAG, "Brightness set to: %d%%", led_brightness);
                        set_led_color(led_r, led_g, led_b);  // 应用新亮度
                    }
                }
                // 处理颜色命令
                else if (strcmp(cmd_name, "SetColor") == 0) {
                    cJSON *rgb = cJSON_GetObjectItem(paras, "rgb");
                    if (rgb) {
                        if (sscanf(rgb->valuestring, "%hhu,%hhu,%hhu", 
                                  &led_r, &led_g, &led_b) == 3) {
                            ESP_LOGI(TAG, "Color set to: R:%d, G:%d, B:%d", 
                                    led_r, led_g, led_b);
                            set_led_color(led_r, led_g, led_b);  // 应用新颜色
                        }
                    }
                }
            }
            
            // 构建响应
            cJSON *response = cJSON_CreateObject();
            cJSON_AddNumberToObject(response, "result_code", 200);
            cJSON_AddStringToObject(response, "response_name", command ? command->valuestring : "unknown");
            
            char *response_str = cJSON_PrintUnformatted(response);
            char response_topic[150];
            snprintf(response_topic, sizeof(response_topic), 
                    "$oc/devices/esp32_s3_DevKitC/sys/commands/response/%s", 
                    request_id ? request_id : "default");
            
            // 发送响应
            esp_mqtt_client_publish(mqtt_client, response_topic, 
                                   response_str, 0, 1, 0);
            
            cJSON_free(response_str);
            cJSON_Delete(response);
            cJSON_Delete(root);
            break;
        }  // MQTT_EVENT_DATA作用域结束
            
        case MQTT_EVENT_ERROR: {
            ESP_LOGE(TAG, "MQTT Error: 0x%x", event->error_handle->esp_tls_last_esp_err);
            
            // 增强错误诊断[3](@ref)
            if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
                ESP_LOGE(TAG, "TLS错误: 0x%x", event->error_handle->esp_tls_stack_err);
                ESP_LOGE(TAG, "Socket错误: %s", 
                        strerror(event->error_handle->esp_transport_sock_errno));
            }
            
            break;
        }
        
        case MQTT_EVENT_SUBSCRIBED: {
            ESP_LOGI(TAG, "订阅确认 (ID: %ld)", (long)event->msg_id);  
            break;
        }
            
        case MQTT_EVENT_UNSUBSCRIBED: {
            ESP_LOGI(TAG, "取消订阅确认");
            break;
        }
            
        case MQTT_EVENT_PUBLISHED: {
            ESP_LOGI(TAG, "消息已发布 (ID: %ld)", (long)event->msg_id); 
            break;
        }
            
        case MQTT_EVENT_BEFORE_CONNECT: {
            ESP_LOGI(TAG, "正在初始化连接");
            break;
        }
            
        default: {
            ESP_LOGW(TAG, "未处理事件: %ld", (long)event_id);  
            break;
        }
    }
}

// 初始化WiFi
static void wifi_init_sta(void) {
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    
    esp_netif_create_default_wifi_sta();
    
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    
    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS,
            .threshold.authmode = WIFI_AUTH_WPA2_PSK,
        },
    };
    
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_connect());
    
    ESP_LOGI(TAG, "WiFi connecting to %s...", WIFI_SSID);

    // 等待WiFi连接
    int max_retry = 20;
    while (max_retry--) {
        wifi_ap_record_t ap_info;
        if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
            ESP_LOGI(TAG, "WiFi connected to SSID:%s, RSSI:%d", 
                    (char *)ap_info.ssid, ap_info.rssi);
            return;
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    ESP_LOGE(TAG, "Failed to connect to WiFi");
}

static void time_sync_notification_cb(struct timeval *tv) {
    ESP_LOGI(TAG, "Time synced with NTP server");
    // 时区设置移至回调函数内（同步成功后生效）
    setenv("TZ", "CST-8", 1); // 东八区（北京时间）
    tzset();
}

static void initialize_sntp(void) {
    ESP_LOGI(TAG, "Initializing SNTP");
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    
    // 设置多个NTP服务器提升可靠性[6](@ref)
    sntp_setservername(0, "ntp1.aliyun.com");    // 阿里云NTP
    sntp_setservername(1, "pool.ntp.org");       // 公共NTP池
    sntp_setservername(2, "cn.pool.ntp.org");     // 中国NTP池
    
    sntp_init();  // 先初始化SNTP服务
    
    // 后注册回调函数（修正顺序错误）[6](@ref)
    sntp_set_time_sync_notification_cb(time_sync_notification_cb);
}

// 初始化MQTT
static void mqtt_app_start(void) {
    char uri[100];
    snprintf(uri, sizeof(uri), "mqtts://%s:%d", HW_IOT_HOST, HW_IOT_PORT);
    
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address.uri = uri,
            .verification = {
                .crt_bundle_attach = esp_crt_bundle_attach,
            }
        },
        .credentials = {
            .username = USERNAME,
            .client_id = CLIENT_ID,
            .authentication.password = PASSWORD
        },
        .network = {
            .disable_auto_reconnect = false,
            .reconnect_timeout_ms = 5000,
        },
        .buffer = {
            .size = 4096,
            .out_size = 4096
        }
    };
    
    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    ESP_ERROR_CHECK(esp_mqtt_client_register_event(mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL));
    ESP_ERROR_CHECK(esp_mqtt_client_start(mqtt_client));
}

// 上报数据到华为云
static void report_to_huaweicloud() {
    char payload[512];
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);
    char iso_time[20];
    strftime(iso_time, sizeof(iso_time), "%Y%m%dT%H%M%SZ", &timeinfo);

    snprintf(payload, sizeof(payload),
        "{\"services\":["
        "{\"service_id\":\"TDS\",\"properties\":{\"TDS_Value\":%.0f},\"event_time\":\"%s\"},"
        "{\"service_id\":\"PH\",\"properties\":{\"pH_Value\":%.2f},\"event_time\":\"%s\"},"
        "{\"service_id\":\"Temperature\",\"properties\":{\"Temp_Value\":%.2f},\"event_time\":\"%s\"}"
        "]}",
        current_tds, iso_time,
        current_ph, iso_time,
        current_temperature, iso_time
    );

    esp_mqtt_client_publish(mqtt_client, TOPIC_PROP_REPORT, payload, 0, 1, 0);
    ESP_LOGI(TAG, "Reported to Huawei Cloud: %s", payload);
    vTaskDelay(pdMS_TO_TICKS(500));  // 短暂显示
}

// ADS1115恢复策略
void ads1115_recovery_strategy() {
    ESP_LOGW(TAG, "Initiating recovery strategy...");
    
    for (int retry = 0; retry < 3; retry++) {
        vTaskDelay(pdMS_TO_TICKS(100 * (retry + 1)));
        if(ads1115_i2c_master_init() == ESP_OK) {
            ADS1115_Init();
            ADS1115_UserConfig2();
            ESP_LOGI(TAG, "Recovery successful");
            return;
        }
    }
    
    ESP_LOGE(TAG, "Recovery failed - resetting");
    esp_restart();
}

// ADS1115读取任务
void ads1115_reading_task(void *pvParameters) {
    ESP_LOGI(TAG, "ADS1115 Task started");
    
    if(ads1115_i2c_master_init() != ESP_OK) {
        ESP_LOGE(TAG, "I2C initialization failed");
        vTaskDelete(NULL);
        return;
    }
    
    ADS1115_I2C_Scan();
    ADS1115_Init();
    ADS1115_UserConfig2();
    
    if(ADS1115_ReadConfigRegister() == 0xFFFF) {
        ads1115_recovery_strategy();
    }
    
    while(1) {
        esp_err_t status = ADS1115_RefreshAllChannel();
        
        if(status != ESP_OK) {
            ESP_LOGE(TAG, "ADS1115 communication error: %s", esp_err_to_name(status));
            ads1115_recovery_strategy();
        }
        
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// 温度读取任务
void temperature_reading_task(void *pvParameters) {
    ds18b20_config_t ds_config = {
        .data_pin = DS18B20_GPIO,
        .parasite_power = DS18B20_PARASITE_POWER
    };
    ds18b20_init(&ds_config);
    
    while(1) {
        float temp = ds18b20_read_temp();
        
        if (temp < -100) {
            ESP_LOGE(TAG, "Temperature read error: %.1f", temp);
        } else {
            current_temperature = temp;
            ESP_LOGI("DS18B20", "Temperature: %.2f °C", temp);
        }
        
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

void app_main() {
    // 初始化PWM控制器
    init_ledc();
    set_led_color(0, 0, 255);  // 启动状态亮蓝灯
    
    // 打印系统信息
    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);
    ESP_LOGI(TAG, "ESP32-S3 Chip Rev %d", chip_info.revision);
    ESP_LOGI(TAG, "IDF Version: %s", esp_get_idf_version());
    
    // 初始化传感器
    tds_sensor_init();
    ph_sensor_init();

    // 初始化网络连接
    wifi_init_sta();
    vTaskDelay(pdMS_TO_TICKS(2000));
    initialize_sntp();  // 在WiFi连接后初始化SNTP
    
    // 等待时间同步（最多15秒）
    int retry = 0;
    const int retry_count = 15;
    while (sntp_get_sync_status() == SNTP_SYNC_STATUS_RESET && ++retry < retry_count) {
        ESP_LOGI(TAG, "Waiting for system time sync... (%d/%d)", retry, retry_count);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
    // 初始化MQTT
    mqtt_app_start();
    vTaskDelay(pdMS_TO_TICKS(3000));
    
    // 创建传感器任务
    xTaskCreate(ads1115_reading_task, "ADS1115_Reader", 4096, NULL, 5, NULL);
    xTaskCreate(temperature_reading_task, "Temp_Reader", 3072, NULL, 4, NULL);
    
    // 等待传感器初始化
    vTaskDelay(pdMS_TO_TICKS(5000));
    
    // 获取初始电压值
    float init_ph_voltage = ADS1115_RawDataToVoltage(ADS1115_RawData[PH_SENSOR_CHANNEL]);
    ESP_LOGI(TAG, "Initial pH voltage: %.3fV", init_ph_voltage);

    // pH传感器校准模式
    #if ENABLE_PH_CALIBRATION
    ESP_LOGI(TAG, "--- PH CALIBRATION MODE ---");
    
    // 步骤1：pH7校准
    ESP_LOGI(TAG, "1. Insert probe into pH7.0 buffer solution");
    vTaskDelay(pdMS_TO_TICKS(30000));
    
    float voltage7 = ADS1115_RawDataToVoltage(ADS1115_RawData[PH_SENSOR_CHANNEL]);
    ESP_LOGI(TAG, "pH7.0 Voltage: %.3fV", voltage7);
    
    // 步骤2：pH4校准
    ESP_LOGI(TAG, "2. Rinse probe and insert into pH4.0 buffer solution");
    vTaskDelay(pdMS_TO_TICKS(30000));
    
    float voltage4 = ADS1115_RawDataToVoltage(ADS1115_RawData[PH_SENSOR_CHANNEL]);
    ESP_LOGI(TAG, "pH4.0 Voltage: %.3fV", voltage4);
    
    // 计算斜率 (应为负值)
    float slope = (voltage7 - voltage4) / 3.0f;  // pH差值为3
    if (slope > 0) {
        ESP_LOGW(TAG, "Invalid slope sign! Forcing negative.");
        slope = -slope;
    }
    
    // 设置校准参数
    ph_sensor_set_calibration(voltage7, slope, 0.003f);
    
    ESP_LOGI(TAG, "Calibration Complete: Neutral=%.3fV, Slope=%.4f", voltage7, slope);
    #else
    // 智能默认校准 - 基于初始电压估计
    float estimated_slope = -0.057f; // 典型斜率
    
    if (init_ph_voltage > 1.8f) {
        estimated_slope = -0.045f; // 低灵敏度探头
    } else if (init_ph_voltage < 0.8f) {
        estimated_slope = -0.065f; // 高灵敏度探头
    }
    
    ph_sensor_set_calibration(init_ph_voltage, estimated_slope, 0.002f);
    ESP_LOGI(TAG, "Using estimated calibration");
    #endif
    
    // TDS校准
    #if ENABLE_TDS_CALIBRATION
    ESP_LOGI(TAG, "--- ENTERING TDS CALIBRATION MODE ---");
    vTaskDelay(pdMS_TO_TICKS(30000));
    
    float tds_voltage = ADS1115_RawDataToVoltage(ADS1115_RawData[TDS_SENSOR_CHANNEL]);
    tds_sensor_calibrate_dry_point(tds_voltage);
    tds_sensor_set_calibration_factor(0.5f);
    
    ESP_LOGI(TAG, "TDS Calibration: Dry Point=%.3fV, Factor=0.5", tds_voltage);
    #else
    tds_sensor_calibrate_dry_point(0.0f);
    tds_sensor_set_calibration_factor(0.5f);
    #endif


    uint32_t last_report_time = 0;
    // 主循环
    while(1) {
        // 读取传感器数据
        float voltage_tds = ADS1115_RawDataToVoltage(ADS1115_RawData[TDS_SENSOR_CHANNEL]);
        float voltage_ph = ADS1115_RawDataToVoltage(ADS1115_RawData[PH_SENSOR_CHANNEL]);
        
        // 更新传感器值
        tds_sensor_update(voltage_tds, current_temperature);
        ph_sensor_update(voltage_ph, current_temperature);
        ESP_LOGI("PH_DEBUG", "Raw ADC: %d | Voltage: %.3f V | pH: %.2f",
         ADS1115_RawData[PH_SENSOR_CHANNEL],
         voltage_ph,
         current_ph);
        
        ESP_LOGI("TDS_DEBUG", "Raw ADC: %d | Voltage: %.3f V | TDS: %.0f ppm",
         ADS1115_RawData[TDS_SENSOR_CHANNEL],
         voltage_tds,
         current_tds);


        
        // 获取当前值
        current_tds = tds_sensor_get_value();
        current_ph = ph_sensor_get_value();
        
        // 输出数据
        if (ph_sensor_is_valid()) {
            ESP_LOGI(TAG, "Temperature: %.2f°C | pH: %.2f | TDS: %.0f ppm", 
                     current_temperature, current_ph, current_tds);
        } else {
            ESP_LOGI(TAG, "Temperature: %.2f°C | pH: INVALID | TDS: %.0f ppm", 
                     current_temperature, current_tds);
        }

        // 每10秒上报一次
        if (esp_log_timestamp() - last_report_time > 10000) {
            if (mqtt_connected) {
                report_to_huaweicloud();
            } else {
                ESP_LOGW(TAG, "MQTT not connected, skipping report");
                vTaskDelay(pdMS_TO_TICKS(500));
            }
            last_report_time = esp_log_timestamp();
        }
        
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}