#ifndef DS18B20_H
#define DS18B20_H

#include "stm32f7xx_hal.h"

/* Retorna temperatura em graus Celsius * 100 (ex: 2350 = 23.50°C) */
/* Retorna -32768 em caso de erro de comunicação                    */
int16_t DS18B20_ReadTemp(UART_HandleTypeDef *huart);

#endif
