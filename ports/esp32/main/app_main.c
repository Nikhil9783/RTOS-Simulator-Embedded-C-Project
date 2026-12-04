#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#define MESSAGE_QUEUE_LENGTH 10
#define MESSAGE_SIZE 64
#define TASK_STACK_BYTES 4096

static const char *TAG = "rtos_port";
static QueueHandle_t messageQueue;
static SemaphoreHandle_t logMutex;
static TaskHandle_t timerReportTaskHandle;
static esp_timer_handle_t tickTimer;
static adc_oneshot_unit_handle_t sensorAdc;
static adc_cali_handle_t sensorCalibration;
static bool sensorCalibrationAvailable;
static portMUX_TYPE tickMux = portMUX_INITIALIZER_UNLOCKED;
static portMUX_TYPE buttonMux = portMUX_INITIALIZER_UNLOCKED;
static uint32_t systemTicks;
static TickType_t lastButtonTick;
static bool hasButtonTick;

typedef struct
{
    char text[MESSAGE_SIZE];
} DemoMessage;

static void logMessage(esp_log_level_t level, const char *tag, const char *message)
{
    if (logMutex == NULL || xSemaphoreTake(logMutex, portMAX_DELAY) != pdTRUE)
        return;

    switch (level)
    {
    case ESP_LOG_ERROR:
        ESP_LOGE(tag, "%s", message);
        break;
    case ESP_LOG_WARN:
        ESP_LOGW(tag, "%s", message);
        break;
    default:
        ESP_LOGI(tag, "%s", message);
        break;
    }

    xSemaphoreGive(logMutex);
}

static void networkTask(void *argument)
{
    (void)argument;
    uint32_t sequence = 0;

    for (;;)
    {
        DemoMessage message;
        snprintf(message.text, sizeof(message.text), "Network event #%lu",
                 (unsigned long)++sequence);

        if (xQueueSend(messageQueue, &message, pdMS_TO_TICKS(100)) == pdPASS)
            logMessage(ESP_LOG_INFO, "network", message.text);
        else
            logMessage(ESP_LOG_WARN, "network", "message queue is full");

        vTaskDelay(pdMS_TO_TICKS(3000));
    }
}

static void loggerTask(void *argument)
{
    (void)argument;
    DemoMessage message;

    for (;;)
    {
        if (xQueueReceive(messageQueue, &message, portMAX_DELAY) == pdPASS)
            logMessage(ESP_LOG_INFO, "logger", message.text);
    }
}

static void ledTask(void *argument)
{
    (void)argument;
    int level = 0;

    for (;;)
    {
        level = !level;
        ESP_ERROR_CHECK(gpio_set_level(CONFIG_RTOS_PORT_LED_GPIO, level));
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

static void sensorTask(void *argument)
{
    (void)argument;

    for (;;)
    {
        int rawValue = 0;
        DemoMessage message;
        esp_err_t result = adc_oneshot_read(sensorAdc,
                                             (adc_channel_t)CONFIG_RTOS_PORT_SENSOR_ADC_CHANNEL,
                                             &rawValue);
        if (result == ESP_OK)
        {
            int voltageMillivolts;
            if (sensorCalibrationAvailable &&
                adc_cali_raw_to_voltage(sensorCalibration, rawValue, &voltageMillivolts) == ESP_OK)
                snprintf(message.text, sizeof(message.text),
                         "ADC1 channel %d raw=%d voltage=%d mV",
                         CONFIG_RTOS_PORT_SENSOR_ADC_CHANNEL, rawValue, voltageMillivolts);
            else
                snprintf(message.text, sizeof(message.text), "ADC1 channel %d raw=%d (uncalibrated)",
                         CONFIG_RTOS_PORT_SENSOR_ADC_CHANNEL, rawValue);
        }
        else
            snprintf(message.text, sizeof(message.text), "ADC read failed: %s",
                     esp_err_to_name(result));

        if (xQueueSend(messageQueue, &message, pdMS_TO_TICKS(100)) != pdPASS)
            logMessage(ESP_LOG_WARN, "sensor", "message queue is full");

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

static void buttonIsr(void *argument)
{
    (void)argument;
    static const TickType_t debounceTicks = pdMS_TO_TICKS(200);
    TickType_t now = xTaskGetTickCountFromISR();
    bool acceptEvent;
    portENTER_CRITICAL_ISR(&buttonMux);
    acceptEvent = !hasButtonTick || (TickType_t)(now - lastButtonTick) >= debounceTicks;
    if (acceptEvent)
    {
        hasButtonTick = true;
        lastButtonTick = now;
    }
    portEXIT_CRITICAL_ISR(&buttonMux);

    if (!acceptEvent)
        return;

    const DemoMessage event = {.text = "Button pressed"};
    BaseType_t higherPriorityTaskWoken = pdFALSE;
    if (xQueueSendFromISR(messageQueue, &event, &higherPriorityTaskWoken) != pdPASS)
        return;
    if (higherPriorityTaskWoken == pdTRUE)
        portYIELD_FROM_ISR();
}

static void configureSensor(void)
{
    const adc_oneshot_unit_init_cfg_t unitConfig = {
        .unit_id = ADC_UNIT_1,
        .ulp_mode = ADC_ULP_MODE_DISABLE,
    };
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unitConfig, &sensorAdc));

    const adc_oneshot_chan_cfg_t channelConfig = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(
        sensorAdc, (adc_channel_t)CONFIG_RTOS_PORT_SENSOR_ADC_CHANNEL, &channelConfig));

#if ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    const adc_cali_line_fitting_config_t calibrationConfig = {
        .unit_id = ADC_UNIT_1,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .default_vref = 0,
    };
    if (adc_cali_create_scheme_line_fitting(&calibrationConfig, &sensorCalibration) == ESP_OK)
        sensorCalibrationAvailable = true;
    else
        ESP_LOGW(TAG, "ADC calibration unavailable; reporting raw readings");
#else
    ESP_LOGW(TAG, "ADC calibration scheme unsupported; reporting raw readings");
#endif
}

static void configureButton(void)
{
    const gpio_config_t buttonConfig = {
        .pin_bit_mask = 1ULL << CONFIG_RTOS_PORT_BUTTON_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    ESP_ERROR_CHECK(gpio_config(&buttonConfig));
    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    ESP_ERROR_CHECK(gpio_isr_handler_add(CONFIG_RTOS_PORT_BUTTON_GPIO, buttonIsr, NULL));
}

static void tickTimerCallback(void *argument)
{
    (void)argument;

    portENTER_CRITICAL(&tickMux);
    uint32_t ticks = ++systemTicks;
    portEXIT_CRITICAL(&tickMux);

    if (ticks % 5 == 0 && timerReportTaskHandle != NULL)
        xTaskNotifyGive(timerReportTaskHandle);
}

static void timerReportTask(void *argument)
{
    (void)argument;
    char message[48];

    for (;;)
    {
        (void)ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        portENTER_CRITICAL(&tickMux);
        uint32_t ticks = systemTicks;
        portEXIT_CRITICAL(&tickMux);

        snprintf(message, sizeof(message), "software timer reached tick %lu",
                 (unsigned long)ticks);
        logMessage(ESP_LOG_INFO, "timer", message);
    }
}

void app_main(void)
{
    const gpio_config_t ledConfig = {
        .pin_bit_mask = 1ULL << CONFIG_RTOS_PORT_LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&ledConfig));
    ESP_ERROR_CHECK(gpio_set_level(CONFIG_RTOS_PORT_LED_GPIO, 0));
    configureSensor();

    messageQueue = xQueueCreate(MESSAGE_QUEUE_LENGTH, sizeof(DemoMessage));
    logMutex = xSemaphoreCreateMutex();
    if (messageQueue == NULL || logMutex == NULL)
        abort();

    configureButton();

    if (xTaskCreate(networkTask, "network", TASK_STACK_BYTES, NULL, 4, NULL) != pdPASS ||
        xTaskCreate(loggerTask, "logger", TASK_STACK_BYTES, NULL, 4, NULL) != pdPASS ||
        xTaskCreate(ledTask, "led", TASK_STACK_BYTES, NULL, 3, NULL) != pdPASS ||
        xTaskCreate(sensorTask, "sensor", TASK_STACK_BYTES, NULL, 3, NULL) != pdPASS ||
        xTaskCreate(timerReportTask, "timer_report", TASK_STACK_BYTES, NULL, 3,
                    &timerReportTaskHandle) != pdPASS)
        abort();

    const esp_timer_create_args_t timerArguments = {
        .callback = tickTimerCallback,
        .arg = NULL,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "system_tick",
    };
    ESP_ERROR_CHECK(esp_timer_create(&timerArguments, &tickTimer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(tickTimer, 1000000));

    logMessage(ESP_LOG_INFO, TAG, "ESP32 FreeRTOS demo started");
}
