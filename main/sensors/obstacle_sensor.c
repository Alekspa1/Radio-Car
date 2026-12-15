#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "motors.h" // Подключаем моторы для вызова stop_motors()

#define SENSOR_PIN GPIO_NUM_4

volatile bool is_obstacle = false;
static TaskHandle_t sensor_task_handle = NULL; // это переменная для задачи


static void IRAM_ATTR gpio_isr_handler(void* arg) {
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    vTaskNotifyGiveFromISR(sensor_task_handle, &xHigherPriorityTaskWoken);
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
} // отправляю уведомление задаче

static void sensor_task(void* arg) {
    while (1) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        int level = gpio_get_level(SENSOR_PIN);
        if (level == 0) {
            is_obstacle = true;
            stop_motors();
        } else {
            is_obstacle = false;
        }
    }
}

void obstacle_sensor_init(void) {
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << SENSOR_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, 
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE
    };
    gpio_config(&io_conf);

    xTaskCreate(sensor_task, "sensor_task", 2048, NULL, 15, &sensor_task_handle);

    gpio_install_isr_service(0);
    gpio_isr_handler_add(SENSOR_PIN, gpio_isr_handler, NULL);
}
