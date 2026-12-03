#ifndef SRC_AP_ELEVATOR_ELEVATOR_H_
#define SRC_AP_ELEVATOR_ELEVATOR_H_

#include "../../driver/StepMotor/StepMotor.h"
#include "../../driver/PhotoSensor/PhotoSensor.h"

#define ELEVATOR_FLOOR_COUNT	3
#define ELEVATOR_FLOOR_UNKNOWN	0

typedef enum {
	ELEV_HOMING,
	ELEV_IDLE,
	ELEV_MOVING_UP,
	ELEV_MOVING_DOWN
} elevator_state_t;

typedef struct {
	volatile elevator_state_t state;
	volatile uint8_t curFloor;
	volatile uint8_t targetFloor;
} elevator_t;

void Elevator_init(void);
void Elevator_ISR(void);
void Elevator_requestFloor(uint8_t floor);
elevator_t *Elevator_getData(void);

#endif
