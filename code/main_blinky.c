#include <FreeRTOS.h>
#include <task.h>
#include <semphr.h>
#include <queue.h>
#include <stdio.h>
#include <stdlib.h>
#include "riscv-virt.h"
#include "ns16550.h"

/* Task priorities */
#define TEMP_TASK_PRIORITY (4)
#define HUM_TASK_PRIORITY (3)
#define AQ_TASK_PRIORITY (2)
#define LIGHT_TASK_PRIORITY (1)
#define MONITOR_TASK_PRIORITY (5)

/* Task stack size multiplier */
#define STACK_MULTIPLIER 6

/* Sensor task periods (ms) */
#define TEMP_TASK_PERIOD_MS pdMS_TO_TICKS(1500)
#define HUM_TASK_PERIOD_MS pdMS_TO_TICKS(2000)
#define AQ_TASK_PERIOD_MS pdMS_TO_TICKS(2500)
#define LIGHT_TASK_PERIOD_MS pdMS_TO_TICKS(1000)

// pdMS_TO_TICKS :  is a FreeRTOS macro used to convert a delay time from milliseconds (ms) to system ticks

/* Light threshold */
#define LIGHT_THRESHOLD 500

/* Mutex for printing */
// static SemaphoreHandle_t xPrintMutex;

/* Sensor data structures */
typedef enum
{
    SENSOR_TEMP,
    SENSOR_HUM,
    SENSOR_AQ,
    SENSOR_LIGHT
} SensorType;

typedef struct
{
    SensorType type;
    int value;
} SensorData;

#define QUEUE_LENGTH 10
#define QUEUE_ITEM_SIZE sizeof(SensorData)

/* Queue handle */
static QueueHandle_t xSensorQueue;

/* Global sensor values for monitoring */
static int gTemperature = 0;
static int gHumidity = 0;
static int gAirQuality = 0;
static int gLight = 0;

/* Safe print function using mutex */
// static void safePrint(const char *msg)
// {
//     xSemaphoreTake(xPrintMutex, portMAX_DELAY);
//     vSendString(msg);
//     xSemaphoreGive(xPrintMutex);
// }
// the mutex is used only for printing data to avoid race condition to allow the monitor task to access the queue data

// the functions get from the documentation : Task Utilities :  https://www.freertos.org/Documentation/02-Kernel/04-API-references/03-Task-utilities/00-Task-utilities

// xTaskGetTickCount(): The count of ticks since vTaskStartScheduler was called.

/* Sensor tasks */

/*
generate number between 0 - 99
Runs every 1500 ms
*/
static void vTempTask(void *pvParameters)
{
    TickType_t xNextWakeTime = xTaskGetTickCount();
    for (;;)
    {
        SensorData data = {.type = SENSOR_TEMP, .value = rand() % 100};
        gTemperature = data.value;
        xQueueSend(xSensorQueue, &data, portMAX_DELAY);
        vTaskDelayUntil(&xNextWakeTime, TEMP_TASK_PERIOD_MS);
    }
}

/*
generate number between 0 - 99
Runs every 2000 ms
*/
static void vHumTask(void *pvParameters)
{
    TickType_t xNextWakeTime = xTaskGetTickCount();
    for (;;)
    {
        SensorData data = {.type = SENSOR_HUM, .value = rand() % 100};
        gHumidity = data.value;
        xQueueSend(xSensorQueue, &data, portMAX_DELAY);
        vTaskDelayUntil(&xNextWakeTime, HUM_TASK_PERIOD_MS);
    }
}

/*
generate number between 0 - 499
Runs every 2500 ms
*/
static void vAQTask(void *pvParameters)
{
    TickType_t xNextWakeTime = xTaskGetTickCount();
    for (;;)
    {
        SensorData data = {.type = SENSOR_AQ, .value = rand() % 500};
        gAirQuality = data.value;
        xQueueSend(xSensorQueue, &data, portMAX_DELAY);
        vTaskDelayUntil(&xNextWakeTime, AQ_TASK_PERIOD_MS);
    }
}

/*
generate number between 0 - 1023
Runs every 1000 ms
*/

// perform in monitor task
// Light ON → gLight > 500
// Light OFF → gLight ≤ 500

static void vLightTask(void *pvParameters)
{
    TickType_t xNextWakeTime = xTaskGetTickCount();
    for (;;)
    {
        SensorData data = {.type = SENSOR_LIGHT, .value = rand() % 1024};
        gLight = data.value;
        xQueueSend(xSensorQueue, &data, portMAX_DELAY);
        vTaskDelayUntil(&xNextWakeTime, LIGHT_TASK_PERIOD_MS);
    }
}

/* Monitor Task */
static void vMonitorTask(void *pvParameters)
{
    SensorData data;
    int counter = 0;
    char buf[256]; // buf: is a temporary memory buffer used to store formatted text before printing.

    for (;;)
    {
        if (xQueueReceive(xSensorQueue, &data, portMAX_DELAY) == pdPASS)
        {
            const char *sensorName;
            switch (data.type)
            {
            case SENSOR_TEMP:
                sensorName = "Temperature";
                break;
            case SENSOR_HUM:
                sensorName = "Humidity";
                break;
            case SENSOR_AQ:
                sensorName = "Air Quality";
                break;
            case SENSOR_LIGHT:
                sensorName = "Light";
                break;
            }

            sprintf(buf,
                    "====================================\r\n"
                    "Monitor %d | Sensor: %s\r\n"
                    "Value: %d\r\n"
                    "Current Environment:\r\n"
                    "  Temperature: %d\r\n"
                    "  Humidity:    %d\r\n"
                    "  Air Quality: %d\r\n"
                    "  Light:       %d -> %s\r\n"
                    "====================================\r\n",
                    counter++,
                    sensorName,
                    data.value,
                    gTemperature,
                    gHumidity,
                    gAirQuality,
                    gLight,
                    (gLight > LIGHT_THRESHOLD) ? "ON" : "OFF");

            vSendString(buf);
        }
    }
}

/* Main function */
int main_blinky(void)
{
    vSendString("Smart Environment Monitoring Started!\r\n");

    // srand(xTaskGetTickCount());  if we want to give the task a variable timing

    /* Create mutex */
    // xPrintMutex = xSemaphoreCreateMutex();

    /* Create queue */
    xSensorQueue = xQueueCreate(QUEUE_LENGTH, QUEUE_ITEM_SIZE);

    // configMINIMAL_STACK_SIZE = 128
    /* Create tasks */
    xTaskCreate(vTempTask, "TempTask", configMINIMAL_STACK_SIZE * STACK_MULTIPLIER, NULL, TEMP_TASK_PRIORITY, NULL);
    xTaskCreate(vHumTask, "HumTask", configMINIMAL_STACK_SIZE * STACK_MULTIPLIER, NULL, HUM_TASK_PRIORITY, NULL);
    xTaskCreate(vAQTask, "AQTask", configMINIMAL_STACK_SIZE * STACK_MULTIPLIER, NULL, AQ_TASK_PRIORITY, NULL);
    xTaskCreate(vLightTask, "LightTask", configMINIMAL_STACK_SIZE * STACK_MULTIPLIER, NULL, LIGHT_TASK_PRIORITY, NULL);
    xTaskCreate(vMonitorTask, "Monitor", configMINIMAL_STACK_SIZE * (STACK_MULTIPLIER + 2), NULL, MONITOR_TASK_PRIORITY, NULL);

    /* Start scheduler */
    vTaskStartScheduler();

    return 0;
}
