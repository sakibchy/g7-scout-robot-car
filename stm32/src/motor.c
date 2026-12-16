#include "motor.h"
#include "stm32f1xx_hal.h"

#define PWM_TOP 1000 // duty steps; 1 MHz timer tick / 1000 = 1 kHz PWM

// Wheel direction fix in software (tested 2026-12-16 on the 2S battery: both wheels ran backwards
// for a positive speed with the motors as wired). -1 flips that wheel; 1 keeps it.
#define LEFT_DIR  (-1)
#define RIGHT_DIR (-1)

// Speed control while ENA/ENB are still bridged to 5 V (PA0/PA1 not wired yet): pulse the direction pins
// instead. Every 1 ms tick (SysTick -> motorTick) a motor is either driven (INa/INb set) or braked
// (both low, enable high = motor shorted = slow decay), giving a 100 Hz PWM with 10% steps.
// Set to 0 once PA0/PA1 drive ENA/ENB, so the hardware 1 kHz PWM on TIM2 takes over.
#define SOFT_PWM        1
#define SOFT_PERIOD_MS  10

static TIM_HandleTypeDef tim2;

typedef struct { uint16_t on, off; volatile uint8_t ticks; } SoftMotor; // pin to drive, pin kept low, ms on per period
static volatile SoftMotor soft[2];
static volatile uint8_t softBrake, softPhase;

// One motor: direction pins + PWM channel. Positive = forward (INa high, INb low).
// If a wheel turns the wrong way, flip its LEFT_DIR / RIGHT_DIR above (or swap its wires at the L298N).
static void setOne(uint16_t inA, uint16_t inB, uint32_t channel, int16_t speed, volatile SoftMotor *sm) {
  if (speed > PWM_TOP) speed = PWM_TOP;
  if (speed < -PWM_TOP) speed = -PWM_TOP;
  if (SOFT_PWM) {
    int32_t a = speed < 0 ? -speed : speed;
    sm->ticks = 0;                                  // ISR sees "off" while the pins change
    sm->on  = speed < 0 ? inB : inA;
    sm->off = speed < 0 ? inA : inB;
    uint8_t t = (uint8_t)((a * SOFT_PERIOD_MS + PWM_TOP / 2) / PWM_TOP);
    if (t == 0) speed = 0;                          // rounds to nothing: stop (never leave old pins driven)
    sm->ticks = t;
    if (t > 0 && t < SOFT_PERIOD_MS) return;        // partial: the ISR drives the pins from the next tick
    // full or stopped: set the pins right here; the ISR leaves them alone
  }
  if (speed > 0) {
    HAL_GPIO_WritePin(GPIOB, inB, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, inA, GPIO_PIN_SET);
  } else if (speed < 0) {
    HAL_GPIO_WritePin(GPIOB, inA, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, inB, GPIO_PIN_SET);
    speed = -speed;
  } else {
    HAL_GPIO_WritePin(GPIOB, inA | inB, GPIO_PIN_RESET); // coast
  }
  __HAL_TIM_SET_COMPARE(&tim2, channel, (uint32_t)speed);
}

void motorSet(int16_t left, int16_t right) {
  softBrake = 0;
  setOne(GPIO_PIN_12, GPIO_PIN_13, TIM_CHANNEL_1, (int16_t)(LEFT_DIR * left), &soft[0]);
  setOne(GPIO_PIN_14, GPIO_PIN_15, TIM_CHANNEL_2, (int16_t)(RIGHT_DIR * right), &soft[1]);
}

void motorBrake(void) {
  // L298N brake: both IN pins equal with enable high -> motor terminals shorted together.
  softBrake = 1;
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15, GPIO_PIN_SET);
  __HAL_TIM_SET_COMPARE(&tim2, TIM_CHANNEL_1, PWM_TOP);
  __HAL_TIM_SET_COMPARE(&tim2, TIM_CHANNEL_2, PWM_TOP);
}

void motorInit(void) {
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_TIM2_CLK_ENABLE();

  // Direction pins: outputs, start low (coast).
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15, GPIO_PIN_RESET);
  GPIO_InitTypeDef g = {0};
  g.Pin = GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
  g.Mode = GPIO_MODE_OUTPUT_PP;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &g);

  // PA0/PA1: TIM2 CH1/CH2 outputs (alternate function push-pull).
  g.Pin = GPIO_PIN_0 | GPIO_PIN_1;
  g.Mode = GPIO_MODE_AF_PP;
  HAL_GPIO_Init(GPIOA, &g);

  // TIM2 runs at 72 MHz (APB1 = 36 MHz, timer clock doubled). /72 -> 1 MHz tick, /1000 -> 1 kHz PWM.
  tim2.Instance = TIM2;
  tim2.Init.Prescaler = 72 - 1;
  tim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  tim2.Init.Period = PWM_TOP - 1;
  tim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  tim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;
  if (HAL_TIM_PWM_Init(&tim2) != HAL_OK) return;

  TIM_OC_InitTypeDef oc = {0};
  oc.OCMode = TIM_OCMODE_PWM1;
  oc.Pulse = 0; // 0 % duty: stopped
  oc.OCPolarity = TIM_OCPOLARITY_HIGH;
  oc.OCFastMode = TIM_OCFAST_DISABLE;
  HAL_TIM_PWM_ConfigChannel(&tim2, &oc, TIM_CHANNEL_1);
  HAL_TIM_PWM_ConfigChannel(&tim2, &oc, TIM_CHANNEL_2);
  HAL_TIM_PWM_Start(&tim2, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&tim2, TIM_CHANNEL_2);
}

// Called from SysTick every 1 ms. Only partial speeds need pulsing; 0 and full are set by motorSet directly.
void motorTick(void) {
  if (!SOFT_PWM || softBrake) return;
  uint8_t ph = softPhase = (uint8_t)((softPhase + 1) % SOFT_PERIOD_MS);
  for (int i = 0; i < 2; i++) {
    uint8_t t = soft[i].ticks;
    if (t == 0 || t >= SOFT_PERIOD_MS) continue;
    GPIOB->BRR = soft[i].off;
    if (ph < t) GPIOB->BSRR = soft[i].on; else GPIOB->BRR = soft[i].on;
  }
}
