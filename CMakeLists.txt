idf_component_register(SRCS "main.c"
                            "ads1115.c"
                            "ds18b20.c"
                            "tds_sensor.c"
                            "ph.c"
                    INCLUDE_DIRS "."
                    REQUIRES driver mbedtls esp_http_client esp_https_ota mqtt esp_wifi esp_netif nvs_flash json)
