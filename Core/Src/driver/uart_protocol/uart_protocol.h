/*
 * uart_protocol.h
 *
 *  Created on: 2026. 11. 4.
 *      Author: rhoblack
 */

#ifndef SRC_DRIVER_UART_PROTOCOL_UART_PROTOCOL_H_
#define SRC_DRIVER_UART_PROTOCOL_UART_PROTOCOL_H_

#include "stm32f4xx_hal.h"

// 요청 Request CMD (PC -> STM32)
#define CMD_GOTO_FLOOR		0x10
#define CMD_GET_FLOOR		0x11

// 응답 Response CMD (PC <- STM32)
#define RSP_FlOOR			0x20
#define RSP_OK				0x00
#define RSP_ERR				0x01

#define PKT_START		0xAA
#define PKT_MAX_LEN 	16

// 함수 포인터 자료형
typedef void (*uart_packet_callback_t)(uint8_t cmd, uint8_t *payload, uint8_t payload_len);


void UART_protocol_init(UART_HandleTypeDef *huart, uart_packet_callback_t packet_cb);
void UART_protocol_send(uint8_t cmd, uint8_t *payload, uint8_t payload_len);
//void UART_protocol_send(uint8_t, uint8_t *, uint8_t);



#endif /* SRC_DRIVER_UART_PROTOCOL_UART_PROTOCOL_H_ */
