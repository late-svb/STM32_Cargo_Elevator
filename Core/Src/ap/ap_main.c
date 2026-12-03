/*
 * ap_main.c
 *
 *  Created on: 2026. 10. 30.
 *      Author: rhoblack
 */

#include <stdbool.h>
#include <string.h>
#include "ap_main.h"
#include "stm32f4xx_hal.h"
#include <stdio.h>
#include "service/watch/watch.h"
#include "service/sound/sound.h"
#include "../driver/button/button.h"
#include "../driver/lcd/lcd.h"
#include "../driver/button/button.h"
#include "../driver/ds3231/ds3231.h"
#include "../driver/DHT11/DHT11.h"
#include "../driver/fnd/fnd.h"
#include "../driver/led/led.h"
#include "../driver/buzzer/buzzer.h"
#include "../driver/Elevator/Elevator.h"
#include "../driver/PhotoSensor/PhotoSensor.h"
#include "../driver/uart_protocol/uart_protocol.h"
#include "../common/queue/que_buffer.h"

#define BTN_EVENT_Q_SIZE 		6
extern I2C_HandleTypeDef hi2c1;
extern TIM_HandleTypeDef htim9;
extern UART_HandleTypeDef huart2;

typedef enum
{
	btn1stFloor = 0,
	btn2ndFloor,
	btn3rdFloor
}btn_event_t;

const char *dec2day[]= {"???","MON","TUE","WED","THR","FRI","SAT","SUN"};
que_buf_t que_btnEvent;
btn_event_t btnEventArray[BTN_EVENT_Q_SIZE];
button_t btn1, btn2, btn3;
dht11_data_t curTempHumid;
led_t led1, led2, led3;

btn_event_t event; //버튼 이벤트 핸들러
void packet_do_func(uint8_t cmd, uint8_t *payload, uint8_t payload_len)
{
	switch (cmd)
	{
	case CMD_GOTO_FLOOR: {// ex) cmd = 0x10, payload = 1, layload_len = 1
		uint8_t send_payload;
		if (payload_len >= 1) {

			if (payload[0] == 0) {
				event = btn1stFloor; que_put(&que_btnEvent, &event);
			}
			else if (payload[0] ==1){
				event = btn2ndFloor; que_put(&que_btnEvent, &event);

			}
			else
			{
				event = btn3rdFloor; que_put(&que_btnEvent, &event);
			}
			send_payload = RSP_OK; // 0x00
		}
		else {
			send_payload = RSP_ERR; // 0x01
		}
		//UART_protocol_send(CMD_LED_RSP, &send_payload, 1);
		UART_protocol_send(cmd+0x80, &send_payload, 1);
		break;
	}

	case CMD_GET_FLOOR: {
		uint8_t send_payload;
		if (payload_len >= 1) {
		send_payload = Elevator_getData()->curFloor;
		//UART_protocol_send(CMD_LED_RSP, &send_payload, 1);
		UART_protocol_send(cmd+0x80, &send_payload, 1);
		}
		break;
	default:
		break;
	}
	}
}
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) // 1ms interval
{
	if (htim->Instance == TIM2)
	{
		fnd_show_number();
	}
	if (htim->Instance == TIM9) {
		Elevator_ISR();
	}
}
/* Write exactly one LCD row, only when its contents change. */
static void display_line(uint8_t row, const char *text)
{
	static char previous[2][17];
	char line[17];
	snprintf(line, sizeof(line), "%-16.16s", text);
	if (strcmp(previous[row], line) != 0) {
		Lcd_writeStringXY(row, 0, line);
		memcpy(previous[row], line, sizeof(line));
	}
}


void buttonTaskHandler()
{
	if (button_getState(&btn1) == ACT_RELEASE) {
		event = btn1stFloor; que_put(&que_btnEvent, &event);
	}
	if (button_getState(&btn2) == ACT_RELEASE) {
		event = btn2ndFloor; que_put(&que_btnEvent, &event);
	}
	if (button_getState(&btn3) == ACT_RELEASE) {
		event = btn3rdFloor; que_put(&que_btnEvent, &event);
	}
	if (que_get(&que_btnEvent, &event)) {
		if (event == btn1stFloor) {
			Elevator_requestFloor(1);
			sound_power();
		}
		else if (event == btn2ndFloor){
			Elevator_requestFloor(2);
			sound_button();
		}
		else if (event == btn3rdFloor){
			Elevator_requestFloor(3);
			sound_alarm();
		}
	}
}

void lcd_displayTask()
{
	ds_time_t curTime = {0};
	ds_date_t curDate = {0};
	char buff[30];
	uint32_t now = HAL_GetTick();
	static uint32_t watchTick =0U;

	if (now - watchTick >= 1000U) {
		watchTick = now;
		watch_task();
		curTime = *watch_getTime();
		curDate = *watch_getDate();
		snprintf(buff, sizeof(buff), "%02d-%02d %02u:%02u:%02u",
				(unsigned)curDate.month,(unsigned)curDate.date,
				(unsigned)curTime.hour, (unsigned)curTime.min, (unsigned)curTime.sec);
		display_line(0, buff);
		if(dht11_read(&curTempHumid) == DHT11_OK)
		{
			snprintf(buff, sizeof(buff), "%02d.%d'C %02d.%d%% %s",
					curTempHumid.t_int,curTempHumid.t_dec,
					curTempHumid.h_int,curTempHumid.h_dec,
					dec2day[curDate.day]);
			display_line(1,buff);
		}
	}
}

void ap_init()
{
	//	HAL_NVIC_DisableIRQ(EXTI9_5_IRQn); // 인터럽트 5-9를 비활성화: sr04사용 시 카운트만 해야해서
	sound_init();
	Lcd_init(&hi2c1);
	button_init(&btn1, GPIOC, GPIO_PIN_0);
	button_init(&btn2, GPIOC, GPIO_PIN_1);
	button_init(&btn3, GPIOC, GPIO_PIN_3);
	led_init(&led1, GPIOB, GPIO_PIN_15);
	led_init(&led2, GPIOB, GPIO_PIN_14);
	led_init(&led3, GPIOB, GPIO_PIN_13);


	dht11_init(GPIOC, GPIO_PIN_8);
	que_buf_init(&que_btnEvent, btnEventArray, sizeof(btn_event_t), BTN_EVENT_Q_SIZE);
	__HAL_GPIO_EXTI_CLEAR_IT(GPIO_PIN_6);
	HAL_NVIC_ClearPendingIRQ(EXTI9_5_IRQn);
	HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

	Elevator_init();
	UART_protocol_init(&huart2, packet_do_func);
	sound_power();

}
int ap_main(void)
{
//	uint8_t prevFloor = 0;
	uint8_t curFloor;
	uint8_t targetFloor;
	ap_init();
	while (1) {
		sound_task();
		if(Elevator_getData()->curFloor != 0){
			curFloor = Elevator_getData()->curFloor;
		}
		fnd_set_number(curFloor);
		lcd_displayTask();
		buttonTaskHandler();

		targetFloor = Elevator_getData()->targetFloor;
		curFloor = Elevator_getData()->curFloor;

		if (targetFloor != curFloor) {
			led_off(&led1);
			led_off(&led2);
			led_off(&led3);
		}
		if (targetFloor == curFloor) {
			if(curFloor == 1) {
				led_on(&led1);
			}
			else if(curFloor == 2) {
				led_on(&led2);
			}
			else if(curFloor == 3) {
				led_on(&led3);
			}
		}

	}

	return 0;
}
