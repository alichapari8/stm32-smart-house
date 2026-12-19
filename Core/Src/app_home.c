#include "app_home.h"
#include <stdio.h>
#include <string.h>

/* آدرس 7 بیتی پیش‌فرض LM75 (معمولاً 0x48 تا 0x4F) */
#define LM75_ADDR_7BIT        0x48U
#define LM75_I2C_ADDR         (LM75_ADDR_7BIT << 1)
#define LM75_REG_TEMP         0x00U

/* بازه‌های زمانی (میلی‌ثانیه) */
#define BTN_DEBOUNCE_MS       45U
#define TEMP_SAMPLE_MS        500U
#define TEMP_AVG_COUNT        6U      /* 6 * 500ms = 3000ms (3 ثانیه) */
#define UART_SEND_MS          400U

static I2C_HandleTypeDef *s_hi2c = NULL;
static UART_HandleTypeDef *s_huart = NULL;

static volatile uint8_t  s_btn_flag = 0;
static volatile uint32_t s_btn_last_irq_tick = 0;

static SystemMode_t s_mode = SYS_MODE_NORMAL;

/* بافر میانگین 3 ثانیه‌ای دما */
static float    s_temp_samples[TEMP_AVG_COUNT] = {0.0f};
static uint8_t  s_temp_idx = 0;
static uint8_t  s_temp_count = 0;
static float    s_temp_avg = 0.0f;
static uint32_t s_last_temp_tick = 0;

/* وضعیت سنسورها و ارسال UART */
static bool     s_is_dark = false;
static bool     s_motion_detected = false;
static uint32_t s_last_uart_tick = 0;

static bool LM75_ReadTemperatureC(float *out_temp_c)
{
    uint8_t reg = LM75_REG_TEMP;
    uint8_t raw[2] = {0};

    if (s_hi2c == NULL || out_temp_c == NULL) {
        return false;
    }

    if (HAL_I2C_Master_Transmit(s_hi2c, LM75_I2C_ADDR, &reg, 1U, 50U) != HAL_OK) {
        return false;
    }

    if (HAL_I2C_Master_Receive(s_hi2c, LM75_I2C_ADDR, raw, 2U, 50U) != HAL_OK) {
        return false;
    }

    int16_t raw16 = (int16_t)(((uint16_t)raw[0] << 8) | raw[1]);
    raw16 >>= 5;

    if (raw16 & 0x0400) {
        raw16 |= ~0x07FF;
    }

    *out_temp_c = (float)raw16 * 0.125f;
    return true;
}

static void Update_Temperature_Average(uint32_t now)
{
    if ((now - s_last_temp_tick) < TEMP_SAMPLE_MS) {
        return;
    }
    s_last_temp_tick = now;

    float sample = 0.0f;
    if (LM75_ReadTemperatureC(&sample)) {
        s_temp_samples[s_temp_idx] = sample;
        s_temp_idx = (uint8_t)((s_temp_idx + 1U) % TEMP_AVG_COUNT);

        if (s_temp_count < TEMP_AVG_COUNT) {
            s_temp_count++;
        }

        float sum = 0.0f;
        for (uint8_t i = 0; i < s_temp_count; i++) {
            sum += s_temp_samples[i];
        }
        s_temp_avg = sum / (float)s_temp_count;
    }
}

static void Handle_Mode_Button(uint32_t now)
{
    if (!s_btn_flag) {
        return;
    }

    if ((now - s_btn_last_irq_tick) >= BTN_DEBOUNCE_MS) {
        s_btn_flag = 0;

        if (HAL_GPIO_ReadPin(BTN_MODE_GPIO_Port, BTN_MODE_Pin) == GPIO_PIN_RESET) {
            if (s_mode == SYS_MODE_NORMAL) {
                s_mode = SYS_MODE_SECURITY;
            } else {
                s_mode = SYS_MODE_NORMAL;
                s_motion_detected = false;
                HAL_GPIO_WritePin(LED_ALARM_GPIO_Port, LED_ALARM_Pin, GPIO_PIN_RESET);
            }
        }
    }
}

static void Update_Sensors_And_Outputs(void)
{
    /* اگر تاریکی در ماژول LDR شما معادل LOW است، شرط را به GPIO_PIN_RESET تغییر دهید */
    s_is_dark = (HAL_GPIO_ReadPin(LDR_DIG_GPIO_Port, LDR_DIG_Pin) == GPIO_PIN_SET);
    HAL_GPIO_WritePin(LED_LIGHT_GPIO_Port, LED_LIGHT_Pin,
                      s_is_dark ? GPIO_PIN_SET : GPIO_PIN_RESET);

    if (s_mode == SYS_MODE_SECURITY) {
        s_motion_detected = (HAL_GPIO_ReadPin(PIR_SENSOR_GPIO_Port, PIR_SENSOR_Pin) == GPIO_PIN_SET);
        HAL_GPIO_WritePin(LED_ALARM_GPIO_Port, LED_ALARM_Pin,
                          s_motion_detected ? GPIO_PIN_SET : GPIO_PIN_RESET);
    } else {
        s_motion_detected = false;
        HAL_GPIO_WritePin(LED_ALARM_GPIO_Port, LED_ALARM_Pin, GPIO_PIN_RESET);
    }
}

static void Send_Status_To_Nano(uint32_t now)
{
    if ((now - s_last_uart_tick) < UART_SEND_MS) {
        return;
    }
    s_last_uart_tick = now;

    if (s_huart == NULL) {
        return;
    }

    char tx_buf[96];
    const char *mode_str = (s_mode == SYS_MODE_SECURITY) ? "SEC" : "NRM";
    const char *ldr_str  = s_is_dark ? "DARK" : "LIGHT";
    uint8_t mot_val      = s_motion_detected ? 1U : 0U;

    int len = snprintf(tx_buf, sizeof(tx_buf),
                       "MODE:%s,TEMP:%.1f,LDR:%s,MOT:%u\r\n",
                       mode_str, s_temp_avg, ldr_str, mot_val);

    if (len > 0 && len < (int)sizeof(tx_buf)) {
        HAL_UART_Transmit(s_huart, (uint8_t *)tx_buf, (uint16_t)len, 50U);
    }
}

void AppHome_Init(I2C_HandleTypeDef *hi2c, UART_HandleTypeDef *huart)
{
    s_hi2c = hi2c;
    s_huart = huart;
    s_mode = SYS_MODE_NORMAL;

    s_last_temp_tick = HAL_GetTick();
    s_last_uart_tick = HAL_GetTick();

    float init_temp = 0.0f;
    if (LM75_ReadTemperatureC(&init_temp)) {
        s_temp_samples[0] = init_temp;
        s_temp_idx = 1U;
        s_temp_count = 1U;
        s_temp_avg = init_temp;
    }
}

void AppHome_OnButtonExtI(uint16_t gpio_pin)
{
    if (gpio_pin == BTN_MODE_Pin) {
        uint32_t now = HAL_GetTick();
        if ((now - s_btn_last_irq_tick) >= 20U) {
            s_btn_last_irq_tick = now;
            s_btn_flag = 1;
        }
    }
}

void AppHome_Process(void)
{
    uint32_t now = HAL_GetTick();

    Handle_Mode_Button(now);
    Update_Sensors_And_Outputs();
    Update_Temperature_Average(now);
    Send_Status_To_Nano(now);
}

