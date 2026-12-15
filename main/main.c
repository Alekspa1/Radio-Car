


#include "diod/diod.h"
#include "motors/motors.h"
#include "sensors/obstacle_sensor.h"
#include "connect_wifi/connect_wifi.h"
#include "connect_bluetooth/connect_bluetooth.h"
#include "ota/ota.h"
#include "nvs_flash.h"



static void flash(void){
 esp_err_t ret = nvs_flash_init();
  if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
      ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_ERROR_CHECK(nvs_flash_erase());
    ret = nvs_flash_init();
  }
  ESP_ERROR_CHECK(ret);

}




void app_main(void){

flash();

    if(connect_wifi()){
    start_ota_update();
    } else {
        disconect_wifi(); 
    }

    motors_init();
    obstacle_sensor_init();
    bluetooth();
 
    test_motors_routine();
   
  
   
}





