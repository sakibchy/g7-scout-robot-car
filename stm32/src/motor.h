// L298N dual motor driver.
//   Left  motor (OUT1/OUT2): speed ENA = PA0 (TIM2_CH1), direction IN1 = PB12, IN2 = PB13
//   Right motor (OUT3/OUT4): speed ENB = PA1 (TIM2_CH2), direction IN3 = PB14, IN4 = PB15
// ENA/ENB jumpers must be OFF so the PWM controls speed.
#pragma once
#include <stdint.h>

void motorInit(void);                      // all pins set up, motors stopped
void motorSet(int16_t left, int16_t right); // -1000..1000 (sign = direction, 0 = coast)
void motorBrake(void);                     // both motors short-braked
void motorSetTrim(int8_t pct);             // straight trim -25..25 %: + slows the right wheel, - the left
void motorTick(void);                      // 1 ms tick (SysTick): software PWM while ENA/ENB are bridged
