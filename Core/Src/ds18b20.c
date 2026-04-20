#include "ds18b20.h"

/* Baud rates para os dois modos do protocolo 1-Wire */
#define BAUD_RESET  9600U
#define BAUD_DATA   115200U

/* Bytes que representam bits 1-Wire em UART 115200 */
#define BIT_0       0x00U   /* bit 0: linha baixa todo o slot  */
#define BIT_1       0xFFU   /* bit 1: linha solta (pull-up)    */
#define BYTE_RESET  0xF0U   /* byte de reset em 9600 baud      */

/* Comandos DS18B20 */
#define CMD_SKIP_ROM        0xCC
#define CMD_CONVERT_T       0x44
#define CMD_READ_SCRATCHPAD 0xBE

/* Muda o baud rate da UART em tempo de execução */
static void set_baud(UART_HandleTypeDef *huart, uint32_t baud)
{
    huart->Init.BaudRate = baud;
    HAL_HalfDuplex_Init(huart);
}

/* Envia pulso de reset e verifica presence pulse do sensor */
static uint8_t ow_reset(UART_HandleTypeDef *huart)
{
    uint8_t tx = BYTE_RESET;
    uint8_t rx = 0xFF;
    set_baud(huart, BAUD_RESET);
    HAL_UART_Transmit(huart, &tx, 1, 10);
    HAL_UART_Receive (huart, &rx, 1, 10);
    set_baud(huart, BAUD_DATA);
    /* Presence: sensor puxa linha baixo, rx < 0xF0 */
    return (rx < 0xF0) ? 1 : 0;
}

/* Escreve um bit no barramento 1-Wire */
static void ow_write_bit(UART_HandleTypeDef *huart, uint8_t bit)
{
    uint8_t tx = bit ? BIT_1 : BIT_0;
    uint8_t rx;
    HAL_UART_Transmit(huart, &tx, 1, 5);
    HAL_UART_Receive (huart, &rx, 1, 5);
}

/* Lê um bit do barramento 1-Wire */
static uint8_t ow_read_bit(UART_HandleTypeDef *huart)
{
    uint8_t tx = BIT_1;   /* libera o barramento */
    uint8_t rx = 0;
    HAL_UART_Transmit(huart, &tx, 1, 5);
    HAL_UART_Receive (huart, &rx, 1, 5);
    return (rx == 0xFF) ? 1 : 0;
}

/* Escreve um byte completo (LSB primeiro) */
static void ow_write_byte(UART_HandleTypeDef *huart, uint8_t byte)
{
    for (int i = 0; i < 8; i++)
        ow_write_bit(huart, (byte >> i) & 0x01);
}

/* Lê um byte completo (LSB primeiro) */
static uint8_t ow_read_byte(UART_HandleTypeDef *huart)
{
    uint8_t byte = 0;
    for (int i = 0; i < 8; i++)
        byte |= (ow_read_bit(huart) << i);
    return byte;
}

/* Função pública: dispara conversão e lê temperatura */
int16_t DS18B20_ReadTemp(UART_HandleTypeDef *huart)
{
    /* 1. Reset + verificar presença */
    if (!ow_reset(huart)) return -32768;

    /* 2. Iniciar conversão de temperatura */
    ow_write_byte(huart, CMD_SKIP_ROM);
    ow_write_byte(huart, CMD_CONVERT_T);

    /* 3. Aguardar conversão (750ms para resolução 12 bits) */
    HAL_Delay(750);

    /* 4. Reset novamente para leitura */
    if (!ow_reset(huart)) return -32768;

    /* 5. Ler scratchpad (9 bytes, usamos só os 2 primeiros) */
    ow_write_byte(huart, CMD_SKIP_ROM);
    ow_write_byte(huart, CMD_READ_SCRATCHPAD);

    uint8_t byte0 = ow_read_byte(huart);   /* LSB da temperatura */
    uint8_t byte1 = ow_read_byte(huart);   /* MSB da temperatura */

    /* 6. Converter para graus * 100 */
    int16_t raw = (int16_t)((byte1 << 8) | byte0);
    return (int16_t)(raw * 100 / 16);
}
