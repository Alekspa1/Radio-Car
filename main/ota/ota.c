#include <string.h>

#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_app_desc.h"
#include <string.h>
#include "esp_system.h"
#include "esp_log.h"
#include "ota.h"




#define OTA_URL "http://192.168.1.74:8000/my_car.bin"

static const char *TAG = "ota";


static void ota_task(void *pvParameter){

    esp_http_client_config_t config = {
        .url = OTA_URL,
        .keep_alive_enable = true,
    };

    esp_https_ota_config_t ota_config = {
        .http_config = &config,
    };

    esp_https_ota_handle_t https_ota_handle = NULL;

    ESP_LOGI(TAG, "Attempting to download update from %s", config.url);

    esp_err_t err = esp_https_ota_begin(&ota_config, &https_ota_handle);
if (err != ESP_OK) {
    ESP_LOGE(TAG, "OTA begin failed");
    vTaskDelete(NULL);
    return;
}

esp_app_desc_t new_app_info;
err = esp_https_ota_get_img_desc(https_ota_handle, &new_app_info);
if (err != ESP_OK) {
    ESP_LOGE(TAG, "Failed to read image description");
    esp_https_ota_abort(https_ota_handle);
    vTaskDelete(NULL);
    return;
}

const esp_app_desc_t *running_app_info = esp_app_get_description();
if (strcmp(new_app_info.version, running_app_info->version) == 0) {
    ESP_LOGI(TAG, "Versions are the same (%s). Skipping update.", running_app_info->version);
    esp_https_ota_abort(https_ota_handle);
    vTaskDelete(NULL);
    return;
}

while (1) {
    err = esp_https_ota_perform(https_ota_handle);
    if (err != ESP_ERR_HTTPS_OTA_IN_PROGRESS) {
        break;
    }
}

esp_err_t ota_finish_err = esp_https_ota_finish(https_ota_handle);
if (err == ESP_OK && ota_finish_err == ESP_OK) {
    ESP_LOGI(TAG, "OTA Succeed, Rebooting...");
    esp_restart();
} else {
    ESP_LOGE(TAG, "Firmware upgrade failed");
}



    
    vTaskDelete(NULL);
}
void start_ota_update(void){
    xTaskCreate(&ota_task, "ota_task", 8192, NULL, 5, NULL);
}