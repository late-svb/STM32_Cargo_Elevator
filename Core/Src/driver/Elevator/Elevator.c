#include "Elevator.h"
#include "../../ap/service/sound/sound.h"
#define ELEVATOR_DIR_DOWN			STEP_MOTOR_DIR_CCW
#define ELEVATOR_DIR_UP				STEP_MOTOR_DIR_CW
#define ELEVATOR_STEP_INTERVAL_MS	2
#define PHOTO_ACTIVE_LEVEL			GPIO_PIN_SET

static stepMotor_pin_t elevMotorPin = {
		.port = {GPIOC, GPIOC, GPIOC, GPIOD},
		.pin = {GPIO_PIN_10, GPIO_PIN_11, GPIO_PIN_12, GPIO_PIN_2}
};

static stepMotor_t elevMotor = {
		.pin = &elevMotorPin,
		.stepCounter = 0
};

static photoSensor_t floorSensor[ELEVATOR_FLOOR_COUNT];

static elevator_t elevator;

static uint8_t stepTick;

void Elevator_init(void)
{
	PhotoSensor_init(&floorSensor[0], GPIOB, GPIO_PIN_1, PHOTO_ACTIVE_LEVEL);
	PhotoSensor_init(&floorSensor[1], GPIOB, GPIO_PIN_2, PHOTO_ACTIVE_LEVEL);
	PhotoSensor_init(&floorSensor[2], GPIOB, GPIO_PIN_12, PHOTO_ACTIVE_LEVEL);

	elevator.curFloor = ELEVATOR_FLOOR_UNKNOWN;
	elevator.targetFloor = ELEVATOR_FLOOR_UNKNOWN;
	elevator.state = ELEV_HOMING;
	stepTick = 0;
}
// 이 함수때문에 첫 시작이 아닌 이동 중간중간에 층수가 0층으로 표시됨
static uint8_t Elevator_getDetectedFloor(void)
{
	for (uint8_t i = 0; i < ELEVATOR_FLOOR_COUNT; i++) {
		if (PhotoSensor_getState(&floorSensor[i]) == PHOTO_DETECTED) {
			return i + 1;
		}
	}
	return ELEVATOR_FLOOR_UNKNOWN;
}

static void Elevator_stop(uint8_t floor)
{
	elevator.curFloor = floor;
	elevator.state = ELEV_IDLE;
	StepMotor_release(&elevMotor);
}

static void Elevator_step(stepMotor_dir_t dir)
{
	stepTick++;
	if (stepTick < ELEVATOR_STEP_INTERVAL_MS) {
		return;
	}
	stepTick = 0;
	StepMotor_stepPhase(&elevMotor, dir);
}

void Elevator_ISR(void)
{
	for (uint8_t i = 0; i < ELEVATOR_FLOOR_COUNT; i++) {
		PhotoSensor_update(&floorSensor[i]);
	}

	uint8_t detected = Elevator_getDetectedFloor();

	switch (elevator.state)
	{
	case ELEV_HOMING:
		if (detected != ELEVATOR_FLOOR_UNKNOWN) {
			Elevator_stop(detected);
		}
		else {
			Elevator_step(ELEVATOR_DIR_DOWN);
		}
		break;

	case ELEV_IDLE:
//		if (detected == ELEVATOR_FLOOR_UNKNOWN) {
//			elevator.curFloor = ELEVATOR_FLOOR_UNKNOWN;
//			elevator.state = ELEV_HOMING;
//		}
		break;

	case ELEV_MOVING_UP:
		if (detected != ELEVATOR_FLOOR_UNKNOWN) {
			elevator.curFloor = detected;
		}
		if (detected == elevator.targetFloor) {
			Elevator_stop(detected);
			sound_error();
		}
		else {
			Elevator_step(ELEVATOR_DIR_UP);
		}
		break;

	case ELEV_MOVING_DOWN:
		if (detected != ELEVATOR_FLOOR_UNKNOWN) {
			elevator.curFloor = detected;
		}
		if (detected == elevator.targetFloor) {
			Elevator_stop(detected);
			sound_error();
		}
		else {
			Elevator_step(ELEVATOR_DIR_DOWN);
		}
		break;

	default:
		break;
	}
}

void Elevator_requestFloor(uint8_t floor)
{
	if (elevator.state != ELEV_IDLE) {
		return;
	}
	if ((floor < 1) || (floor > ELEVATOR_FLOOR_COUNT) || floor == elevator.curFloor) {
		return;
	}

	elevator.targetFloor = floor;
	stepTick = 0;

	if (floor > elevator.curFloor) {
		elevator.state = ELEV_MOVING_UP;
	}
	else if (floor < elevator.curFloor){
		elevator.state = ELEV_MOVING_DOWN;
	}
}

elevator_t *Elevator_getData(void)
{
	return &elevator;
}
