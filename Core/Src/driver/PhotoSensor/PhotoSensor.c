#include "PhotoSensor.h"

void PhotoSensor_init(photoSensor_t *ps, GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin, GPIO_PinState activeLevel)
{
	ps->GPIOx = GPIOx;
	ps->GPIO_Pin = GPIO_Pin;
	ps->activeLevel = activeLevel;
	ps->count = 0;
	ps->state = PhotoSensor_readRaw(ps);
}

photo_state_t PhotoSensor_readRaw(photoSensor_t *ps)
{
	if (HAL_GPIO_ReadPin(ps->GPIOx, ps->GPIO_Pin) == ps->activeLevel) {
		return PHOTO_DETECTED;
	}
	return PHOTO_NOT_DETECTED;
}

void PhotoSensor_update(photoSensor_t *ps)
{
	photo_state_t raw = PhotoSensor_readRaw(ps);

	if (raw == ps->state) {
		ps->count = 0;
		return;
	}

	ps->count++;
	if (ps->count >= PHOTO_FILTER_COUNT) {
		ps->state = raw;
		ps->count = 0;
	}
}

photo_state_t PhotoSensor_getState(photoSensor_t *ps)
{
	return ps->state;
}
