idf_component_register(SRCS "main.c" "diod/diod.c" "motors/motors.c" "connect_wifi/connect_wifi.c" "ota/ota.c" "connect_bluetooth/connect_bluetooth.c" "sensors/obstacle_sensor.c"
                    INCLUDE_DIRS "." "connect_wifi" "diod" "motors" "ota" "connect_bluetooth" "sensors"
                        REQUIRES 
        esp_driver_gpio
        esp_driver_ledc
        esp_wifi
        nvs_flash
        esp_http_client
        esp_https_ota
        app_update
        bt)

