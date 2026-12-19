/*
 * app_home.h
 *
 *  Created on: Nov 27, 2026
 *      Author: HP
 */

#ifndef INC_APP_HOME_H_
#define INC_APP_HOME_H_

#include "main.h"
#include <stdint.h>
#include <stdbool.h>

typedef enum{
	SYS_MODE_NORMAL = 0,
	SYS_MODE_SECURITY = 1
}SystemMode_t;

void AppHome_Init(I2C_HandleTypeDef *hi2c, UART_HandleTypeDef *huart);
void AppHome_Process(void);
void AppHome_OnButtonExtI(uint16_t gpio_pin);

#endif /* INC_APP_HOME_H_ */
