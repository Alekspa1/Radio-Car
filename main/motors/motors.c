#include "motors.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/projdefs.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "hal/gpio_types.h"
#include "hal/ledc_types.h"
#include "portmacro.h"
#include <stdint.h>
#include <stdio.h>


static const char *TAG = "CAR_TEST";
static esp_timer_handle_t failsafe_timer;
static volatile int64_t time_callback;
static portMUX_TYPE motor_mux = portMUX_INITIALIZER_UNLOCKED;

typedef struct {
  gpio_num_t in1;             // Первый контакт мотора (1 = плюс, 0 = минус)
  gpio_num_t in2;             // Второй контакт мотора (1 = плюс, 0 = минус)
  gpio_num_t en_pin;          // Пин ШИМ (регулирует мощность/скорость)
  ledc_channel_t pwm_channel; // Канал ШИМ для этого борта
  int current_speed;
  int target_speed;
} motor_side_t;

motor_side_t sides[2] = {
    {GPIO_NUM_25, GPIO_NUM_33, GPIO_NUM_32, LEDC_CHANNEL_0, 0, 0},
    {GPIO_NUM_27, GPIO_NUM_26, GPIO_NUM_14, LEDC_CHANNEL_1, 0, 0},

}; // это я создал массив и заполнил его, пинами к которыми я подключил
   // esp32(номерами пинов)

void start_timer(void) {
    if (esp_timer_is_active(failsafe_timer)) {
        ESP_ERROR_CHECK(esp_timer_restart(failsafe_timer, 500000));
    } else {
        ESP_ERROR_CHECK(esp_timer_start_once(failsafe_timer, 500000));
    }
}

static void set_side_speed(int side, int speed) {
  if (speed > 127)
    speed = 127;
  if (speed < -127)
    speed = -127;
  if (speed > 0) { // это значит едем вперед
    gpio_set_level(sides[side].in1,
                   1); // подаем ток для езды вперед(на один борт)
    gpio_set_level(sides[side].in2, 0); // убираем ток

  } else if (speed < 0) {               // едем назад
    gpio_set_level(sides[side].in1, 0); // убираем ток
    gpio_set_level(sides[side].in2,
                   1); // подаем ток для езды назад(на один борт)
    speed = -speed;
  } else { // стоим
    gpio_set_level(sides[side].in1, 0);
    gpio_set_level(sides[side].in2, 0);
  }

  ledc_set_duty(LEDC_LOW_SPEED_MODE, sides[side].pwm_channel, speed);
  ledc_update_duty(LEDC_LOW_SPEED_MODE, sides[side].pwm_channel);
}

void start_motors(int left_motor_speed, int right_motor_speed) {
  portENTER_CRITICAL(&motor_mux);  
  time_callback = esp_timer_get_time();
  sides[0].target_speed = left_motor_speed;
  sides[1].target_speed = right_motor_speed;
  portEXIT_CRITICAL(&motor_mux);
  start_timer();
};

void stop_motors(void) {
  portENTER_CRITICAL(&motor_mux);  
  sides[0].target_speed = 0;
  sides[0].current_speed = 0;
  sides[1].target_speed = 0;
  sides[1].current_speed = 0;
 set_side_speed(0, 0);
  set_side_speed(1, 0);
  portEXIT_CRITICAL(&motor_mux);

  
}

void stop_motors_callback(void *arg) {
  if (esp_timer_get_time() - time_callback >= 500000) {
    stop_motors();
  } else {
    start_timer();
  }
}

void smooth_speed(void *pvParameters) {
  while (1) {

    for (int i = 0; i < 2; i++) {
      portENTER_CRITICAL(&motor_mux);  
      int *current_speed = &sides[i].current_speed;
      int *target_speed = &sides[i].target_speed;
      if (*current_speed < *target_speed) {
        *current_speed += 5;
        if (*current_speed > *target_speed)
          *current_speed = *target_speed;
    
      } else if (*current_speed > *target_speed) {
        *current_speed -= 5;
        if (*current_speed < *target_speed)
          *current_speed = *target_speed;
         
     
      }

      set_side_speed(i, *current_speed);
      portEXIT_CRITICAL(&motor_mux);
  
      
    }

    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

void motors_init(void) {

  const esp_timer_create_args_t timer_args = {.callback = &stop_motors_callback,
                                              .name = "failsafe_timer"};
  ESP_ERROR_CHECK(esp_timer_create(&timer_args, &failsafe_timer));

  ledc_timer_config_t ledc_timer = {
      .speed_mode = LEDC_LOW_SPEED_MODE,
      .timer_num = LEDC_TIMER_0,
      .duty_resolution = LEDC_TIMER_7_BIT,
      .freq_hz = 20000,
      .clk_cfg = LEDC_AUTO_CLK}; // это я настроил то как шим будет работать, на
                                 // оба привода

  ESP_ERROR_CHECK(ledc_timer_config(
      &ledc_timer)); // это я отправляю в esp настройки щима который сделал
                     // выше, & чтобы не дублировать а передаю просто ссылку от
                     // исходного объекта

  for (int i = 0; i < 2; i++) {

    gpio_reset_pin(sides[i].in1); // сброс стандартных настроек
    gpio_set_direction(sides[i].in1,
                       GPIO_MODE_OUTPUT); // перевожу пин в режим "отдать ток"
    gpio_reset_pin(sides[i].in2);         // тоже самое только для "назад"
    gpio_set_direction(sides[i].in2, GPIO_MODE_OUTPUT); // тоже самое

    ledc_channel_config_t ledc_channel = {
        .speed_mode =
            LEDC_LOW_SPEED_MODE, // режим работы шим, он должен быть таким же
                                 // как настройки шима(то что я делал выше)
        .channel =
            sides[i].pwm_channel, // приязываю канал для левого/правого борта
        .timer_sel = LEDC_TIMER_0, // таймер, хз дл чего, точно также как
                                   // настройки шима(то что я делал выше)
        .intr_type = LEDC_INTR_DISABLE,
        .gpio_num = sides[i].en_pin, // соединяю шим сигнал с пином на esp32
        .duty = 0,
        .hpoint = 0}; // в цикле я привязываю пины esp32 к режиму "отдать ток"
                      // для l298

    ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));
  }

  xTaskCreate(smooth_speed, "motor_ramp", 2048, NULL, 5, NULL);
}


