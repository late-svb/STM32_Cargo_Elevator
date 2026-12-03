/*
 * sound.c
 *
 *  Created on: 2026. 10. 30.
 *      Author: rhoblack
 */

#include "sound.h"
#include "../../../driver/buzzer/buzzer.h"

#define C4	262
#define D4	294
#define E4	330
#define F4	349
#define G4	392
#define A4	440
#define B4	494
#define C5	(C4*2)
#define D5	(D4*2)
#define E5	(E4*2)
#define F5	(F4*2)
#define G5	(G4*2)
#define A5	(A4*2)
#define B5	(B4*2)
#define C6	(C5*2)
#define D6	(D5*2)
#define E6	(E5*2)
#define F6	(F5*2)
#define G6	(G5*2)
#define A6	(A5*2)
#define B6	(B5*2)
#define C7	(C6*2)
#define D7	(D6*2)
#define E7	(E6*2)
#define F7	(F6*2)
#define G7	(G6*2)
#define A7	(A6*2)
#define B7	(B6*2)

extern TIM_HandleTypeDef htim1;

void sound_init(void)
{
	buzzer_init(&htim1, TIM_CHANNEL_4);
}

typedef struct { uint16_t hz, ms; } sound_note_t;
static const sound_note_t powerNotes[] =
{{C6,100},{E6,100},{G6,100},{C7,200},{0,0}};
static const sound_note_t buttonNotes[] =
{{G6,40},{C7,60},{0,0}};
static const sound_note_t errorNotes[] =
{{A7,150},{0,60},{A7,150},{0,0}};
static const sound_note_t alarmNotes[] =
{{C7,100},{0,100},{C7,100},{0,100},{C7,100},{0,100},{0,0}};
static const sound_note_t musicNotes[] =
{{330,236},{0,14}, {349,236},{0,14}, {330,236}, {0,14},{294,236},{0,14},
	    {262,236}, {0,14}, {294,236},{0,14},{0,0}};
static const sound_note_t *sequence;
static uint32_t noteTick;
static uint16_t noteIndex;  // noteCount는 제거

// 현재 음표 출력: 0Hz이면 쉼표
static void sound_play_note(void)
{
    if (sequence[noteIndex].hz == 0)
        buzzer_off();
    else
        buzzer_on(sequence[noteIndex].hz);
}

// 악보 주소만 받음
static void sound_start(const sound_note_t *notes)
{
    noteIndex = 0;

    if (notes == NULL || notes[0].ms == 0)
    {
        sequence = NULL;
        buzzer_off();
        return;
    }

    sequence = notes;
    noteTick = HAL_GetTick();
    sound_play_note();
}

void sound_task(void)
{
    if (sequence == NULL)
        return;

    uint32_t now = HAL_GetTick();

    while (sequence != NULL &&
           (uint32_t)(now - noteTick) >= sequence[noteIndex].ms)
    {
        noteTick += sequence[noteIndex].ms;
        noteIndex++;

        // 다음 항목이 종료 표시이면 정지
        if (sequence[noteIndex].ms == 0)
        {
            sequence = NULL;
            buzzer_off();
            return;
        }

        sound_play_note();
    }
}

void sound_power(void)  { sound_start(powerNotes); }
void sound_button(void) { sound_start(buttonNotes); }
void sound_error(void)  { sound_start(errorNotes); }
void sound_alarm(void)  { sound_start(musicNotes); }
