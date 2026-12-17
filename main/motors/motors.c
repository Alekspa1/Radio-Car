#include "motors.h"
#include "sensors/obstacle_sensor.h"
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


static const char *TAG = "MOTORS";
static const int64_t TIME_OUT_US = 500000;



typedef enum {
    MOTOR_CMD_SET_SPEED,
    MOTOR_CMD_EMERGENCY_STOP
} motor_cmd_type_t; // enum класс констант


typedef struct {
    motor_cmd_type_t type;
    int left_speed;
    int right_speed;
} motor_msg_t; // структура для очереди(какое сообщение, обычная или резкая остановка и скоростя для бортов)


typedef struct {
    gpio_num_t in1;
    gpio_num_t in2;
    gpio_num_t en_pin;
    ledc_channel_t pwm_channel;
    int current_speed;
    int target_speed;
} motor_side_t; // структура борта(l298) колесо поедет вперед/назад, с какой скоростью, канал для шима и скорость, текущая и желаемая

static QueueHandle_t motor_queue = NULL; // это очередь




static void set_side_speed(const motor_side_t *side, int speed) {
    if (speed > 127) speed = 127;
    if (speed < -127) speed = -127;

    if (speed > 0) {
        gpio_set_level(side->in1, 1);
        gpio_set_level(side->in2, 0);
    } else if (speed < 0) {
        gpio_set_level(side->in1, 0);
        gpio_set_level(side->in2, 1);
        speed = -speed;
    } else {
        gpio_set_level(side->in1, 0);
        gpio_set_level(side->in2, 0);
    }

    ledc_set_duty(LEDC_LOW_SPEED_MODE, side->pwm_channel, speed);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, side->pwm_channel);
}

static void apply_stop(motor_side_t *sides, bool *connected) {
    for (int i = 0; i < 2; i++) {
        sides[i].target_speed = 0;
        sides[i].current_speed = 0;
        set_side_speed(&sides[i], 0);
    }
    *connected = false;
} // аварийное торможение

void start_motors(int left_motor_speed, int right_motor_speed) {
    if (motor_queue == NULL) return; // если очередь не создана то на выход

    int left_speed;
    int righth_speed;
    if(is_obstacle && left_motor_speed > 0 && right_motor_speed > 0){
    left_speed = 0;
    righth_speed = 0;    
    } else {
    left_speed = left_motor_speed;
    righth_speed = right_motor_speed;   
    }

    motor_msg_t msg = {
        .type = MOTOR_CMD_SET_SPEED,
        .left_speed = left_speed,
        .right_speed = righth_speed
    }; // это я заполняю сообщение, обычный набор скорости, и скорость левого и правого борта
    xQueueSend(motor_queue, &msg, 0); // отправляю сообщение в очередб
}

void stop_motors(void) {
    if (motor_queue == NULL) return;

    motor_msg_t msg = { .type = MOTOR_CMD_EMERGENCY_STOP }; // сообщение аварийное остановки
    xQueueReset(motor_queue); //очистка очереди
    if (xQueueSendToFront(motor_queue, &msg, 0) != pdTRUE) { // отпрвляю сообщение в очередь "первым в списке"
        ESP_LOGE(TAG, "Failed to send emergency stop!");
    }
} // функция для подготовки сообщения аварийной остановки

static void smooth_speed_task(void *pvParameters) {
    motor_side_t sides[2] = {
        {GPIO_NUM_25, GPIO_NUM_33, GPIO_NUM_32, LEDC_CHANNEL_0, 0, 0},
        {GPIO_NUM_27, GPIO_NUM_26, GPIO_NUM_14, LEDC_CHANNEL_1, 0, 0}
    };

    motor_msg_t msg;
    int64_t last_cmd_time = esp_timer_get_time();
    bool is_connected = false;
    TickType_t last_wake = xTaskGetTickCount();

    while (1) {
        // 1. Вычитываем все накопившиеся в очереди сообщения
        while (xQueueReceive(motor_queue, &msg, 0) == pdTRUE) {
            if (msg.type == MOTOR_CMD_EMERGENCY_STOP) {
                // Мгновенно выметаем из очереди все старые пакеты скорости
                xQueueReset(motor_queue);
                apply_stop(sides, &is_connected);
                
                break; // Выходим из чтения очереди, так как стоп уже отработал
            } 
            else if (msg.type == MOTOR_CMD_SET_SPEED) {
                sides[0].target_speed = msg.left_speed;
                sides[1].target_speed = msg.right_speed;
                last_cmd_time = esp_timer_get_time();
                is_connected = true;
            }
        }

        // 2. Встроенный Fail-Safe: если активное управление длится, а пакетов нет > 500 мс
        if (is_connected && (esp_timer_get_time() - last_cmd_time >= TIME_OUT_US)) {
            ESP_LOGW(TAG, "Fail-safe triggered: command timeout");
          apply_stop(sides, &is_connected);
        }

        // 3. Плавный разгон / торможение (рампа) строго раз в 10 мс
        for (int i = 0; i < 2; i++) {
            int *current_speed = &sides[i].current_speed;
            int target_speed = sides[i].target_speed;
            if (*current_speed < target_speed) {
                *current_speed += 5;
                if (*current_speed > target_speed) {
                    *current_speed = target_speed;
                }
            } else if (*current_speed > target_speed) {
                *current_speed -= 5;
                if (*current_speed < target_speed) {
                    *current_speed = target_speed;
                }
            }
            set_side_speed(&sides[i], *current_speed);
        }

        // Жесткий период цикла 10 мс (100 Гц)
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(10));
    }
}

void test_motors_routine(void) {
    // 1. Плавно разгоняемся вперед 2 секунды (шлем команду каждые 100 мс, чтобы не сработал Fail-Safe)
    for (int i = 0; i < 50; i++) {
        start_motors(100, 100);
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    // 2. Резкий экстренный стоп и пауза 1 секунда
    stop_motors();
    vTaskDelay(pdMS_TO_TICKS(1000));

    // 3. Разворот на месте (левый борт вперед, правый назад) 1.5 секунды
    for (int i = 0; i < 50; i++) {
        start_motors(127, -127);
        vTaskDelay(pdMS_TO_TICKS(100));
    }

        for (int i = 0; i < 50; i++) {
        start_motors(-127, 127);
        vTaskDelay(pdMS_TO_TICKS(100));
    }

        for (int i = 0; i < 20; i++) {
        start_motors(-100, -100);
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    // 4. Проверка Fail-Safe: просто перестаем слать команды — через 500 мс моторы сами встанут
}

// void test_motors_routine(void) {
//     while (1) {
//             start_motors(100, 100);
//         vTaskDelay(pdMS_TO_TICKS(100));
//     }

// }

void motors_init(void) {
    // Настраиваем таймер ШИМ 20 кГц (7 бит: значения 0..127)
    ledc_timer_config_t ledc_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_7_BIT,
        .freq_hz = 16000,
        .clk_cfg = LEDC_AUTO_CLK
    };
    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));

    // Инициализируем пины направления и каналы ШИМ
    const gpio_num_t in1_pins[2] = {GPIO_NUM_25, GPIO_NUM_27};
    const gpio_num_t in2_pins[2] = {GPIO_NUM_33, GPIO_NUM_26};
    const gpio_num_t en_pins[2]  = {GPIO_NUM_32, GPIO_NUM_14};
    const ledc_channel_t channels[2] = {LEDC_CHANNEL_0, LEDC_CHANNEL_1};

    for (int i = 0; i < 2; i++) {
        gpio_reset_pin(in1_pins[i]);
        gpio_set_direction(in1_pins[i], GPIO_MODE_OUTPUT);
        gpio_reset_pin(in2_pins[i]);
        gpio_set_direction(in2_pins[i], GPIO_MODE_OUTPUT);

        ledc_channel_config_t ledc_channel = {
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .channel = channels[i],
            .timer_sel = LEDC_TIMER_0,
            .intr_type = LEDC_INTR_DISABLE,
            .gpio_num = en_pins[i],
            .duty = 0,
            .hpoint = 0
        };
        ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));
    }

    // Создаем очередь на 10 команд ДО запуска задачи
    motor_queue = xQueueCreate(10, sizeof(motor_msg_t));
    if (motor_queue == NULL) {
        return;
    }

    xTaskCreate(smooth_speed_task, "motor_ramp", 4096, NULL, 5, NULL);
}
