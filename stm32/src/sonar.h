// HC-SR04 ultrasonic sensor (front).
//   TRIG = PA11 (GPIO out, 10 us pulse)   ECHO = PA8 (TIM1_CH1, 5 V tolerant)   VCC = 5 V, GND common
// TIM1 runs in "PWM input" mode: the echo's rising edge resets the counter (1 us ticks) and the falling edge
// is captured in CCR2, so CCR2 = echo pulse width in microseconds, measured in hardware.
#pragma once
#include <stdint.h>

typedef struct {
  volatile uint32_t echoUs;     // last echo width, us
  volatile uint32_t distCm;     // last distance, cm (255 = nothing in range / no echo)
  volatile uint32_t readings;   // successful measurements
  volatile uint32_t timeouts;   // no echo within the timeout
  volatile uint32_t lastMs;     // HAL tick of the last successful reading
  volatile uint32_t aliveMs;    // HAL tick the sensor last answered at all (an echo started, even with nothing in range)
  volatile uint32_t glitches;   // echo pulses under 2 cm, ignored as electrical noise (motors)
} SonarState;
extern SonarState g_sonar;

void sonarInit(void);
void sonarStep(void);           // call every loop: triggers every 60 ms, collects the result
uint8_t sonarDistCm(void);      // 255 = none / stale
int     sonarAlive(void);       // 1 if the sensor answered within the last 300 ms (0 = unplugged or dead)
