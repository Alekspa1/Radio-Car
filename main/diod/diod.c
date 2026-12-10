#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/ledc.h"
#include "hal/ledc_types.h"


void diod(void){

gpio_num_t diod_pin = GPIO_NUM_13;

    gpio_reset_pin(diod_pin); // сброс стандартных настроек

    ledc_timer_config_t ledc_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_1,
        .duty_resolution = LEDC_TIMER_8_BIT,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK
    }; // это я настроил то как шим будет работать, на оба привода

        ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));
                ledc_channel_config_t ledc_channel = {
            .speed_mode = LEDC_LOW_SPEED_MODE, // режим работы шим, он должен быть таким же как настройки шима(то что я делал выше)
            .channel = LEDC_CHANNEL_2, // приязываю канал для диода
            .timer_sel = LEDC_TIMER_1, // таймер, хз дл чего, точно также как настройки шима(то что я делал выше)
            .intr_type = LEDC_INTR_DISABLE,
            .gpio_num = diod_pin, // соединяю шим сигнал с пином на esp32
            .duty = 0,
            .hpoint = 0
        }; // в цикле я привязываю пины esp32 к режиму "отдать ток" для l298

        ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));

        ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2, 150);
        ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2);

      //  while (1) {

       
    //    for(int i = 0; i < 255; i++){
    //     ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2, i);
    //     ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2);
    //     vTaskDelay(pdMS_TO_TICKS(10));
    //    }
    //     for(int i = 255; i > 0; i--){
    //     ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2, i);
    //     ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_2);
    //     vTaskDelay(pdMS_TO_TICKS(10));
    //    }


    //    }
}