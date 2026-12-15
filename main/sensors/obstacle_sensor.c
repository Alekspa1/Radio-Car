#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "motors.h" // Подключаем моторы для вызова stop_motors()

#define SENSOR_PIN GPIO_NUM_4

volatile bool is_obstacle = false;
static TaskHandle_t sensor_task_handle = NULL; // Дескриптор задачи, чтобы будить её

// 1. Прерывание: только отправляет уведомление задаче
static void IRAM_ATTR gpio_isr_handler(void* arg) {
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    
    // Будим задачу напрямую
    vTaskNotifyGiveFromISR(sensor_task_handle, &xHigherPriorityTaskWoken);
    
    // Если разбуженная задача важнее текущей, сразу переключаем контекст на неё
    portYIELD_FROM_ISR(xHigherPriorityTaskWoken);
}

// 2. Фоновая задача с высоким приоритетом
static void sensor_task(void* arg) {
    while (1) {
        // Задача спит (0% нагрузки на ЦП), пока не придет уведомление
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        // Проснулись! Проверяем реальное состояние пина
        // (допустим, датчик выдает 0 при обнаружении препятствия)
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
        .pull_up_en = GPIO_PULLUP_ENABLE, // Подтяжка к питанию, если датчик замыкает на землю
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE
    };
    gpio_config(&io_conf);

    // Создаем задачу с высоким приоритетом (например, 15) и сохраняем её handle
    xTaskCreate(sensor_task, "sensor_task", 2048, NULL, 15, &sensor_task_handle);

    gpio_install_isr_service(0);
    gpio_isr_handler_add(SENSOR_PIN, gpio_isr_handler, NULL);
}
