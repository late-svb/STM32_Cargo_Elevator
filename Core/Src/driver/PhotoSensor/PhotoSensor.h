#ifndef SRC_DRIVER_PHOTOSENSOR_PHOTOSENSOR_H_
#define SRC_DRIVER_PHOTOSENSOR_PHOTOSENSOR_H_

#include "stm32f4xx_hal.h"

#define PHOTO_FILTER_COUNT	3

typedef enum {
	PHOTO_NOT_DETECTED = 0,
	PHOTO_DETECTED
} photo_state_t;

typedef struct {
	GPIO_TypeDef* GPIOx;
	uint16_t GPIO_Pin;
	GPIO_PinState activeLevel;
	uint8_t count;
	volatile photo_state_t state;
} photoSensor_t;

void PhotoSensor_init(photoSensor_t *ps, GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin, GPIO_PinState activeLevel);
photo_state_t PhotoSensor_readRaw(photoSensor_t *ps);
void PhotoSensor_update(photoSensor_t *ps);
photo_state_t PhotoSensor_getState(photoSensor_t *ps);

#endif
