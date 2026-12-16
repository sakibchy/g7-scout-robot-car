#include "sonar.h"
#include "stm32f1xx_hal.h"

#define PERIOD_MS   60   // HC-SR04 datasheet: at least 60 ms between triggers (echoes die out)
#define TIMEOUT_MS  30   // 30 ms echo = ~5 m, beyond the sensor's 4 m range
#define STALE_MS    200  // older than this -> report "none"
#define MIN_ECHO_US 116  // 2 cm, the sensor's minimum range

SonarState g_sonar __attribute__((used));

static uint32_t trigMs;
static int waiting;

static void delayUs(uint32_t us) { // DWT cycle counter, 72 cycles per us
  uint32_t start = DWT->CYCCNT, n = us * (SystemCoreClock / 1000000);
  while (DWT->CYCCNT - start < n) {}
}

void sonarInit(void) {
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_TIM1_CLK_ENABLE();
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

  GPIO_InitTypeDef g = {0};
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_11, GPIO_PIN_RESET);
  g.Pin = GPIO_PIN_11;               // TRIG
  g.Mode = GPIO_MODE_OUTPUT_PP;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &g);
  g.Pin = GPIO_PIN_8;                // ECHO, 5 V from the sensor: PA8 is 5 V tolerant, no pull
  g.Mode = GPIO_MODE_INPUT;
  g.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &g);

  // TIM1 on APB2 = 72 MHz. /72 -> 1 MHz (1 us per tick), free-running to 65535 us.
  TIM1->CR1 = 0;
  TIM1->PSC = 72 - 1;
  TIM1->ARR = 0xFFFF;
  // IC1 = TI1 (rising edge), IC2 = TI1 too (falling edge); a small input filter against noise.
  TIM1->CCMR1 = (1 << TIM_CCMR1_CC1S_Pos) | (2 << TIM_CCMR1_CC2S_Pos) |
                (3 << TIM_CCMR1_IC1F_Pos) | (3 << TIM_CCMR1_IC2F_Pos);
  TIM1->CCER = TIM_CCER_CC1E | TIM_CCER_CC2E | TIM_CCER_CC2P; // CC1 rising, CC2 falling
  // Slave reset mode, trigger = TI1FP1: every rising edge on ECHO restarts the count at 0.
  TIM1->SMCR = (5 << TIM_SMCR_TS_Pos) | (4 << TIM_SMCR_SMS_Pos);
  TIM1->EGR = TIM_EGR_UG;
  TIM1->SR = 0;
  TIM1->CR1 = TIM_CR1_CEN;
  g_sonar.distCm = 255;
}

void sonarStep(void) {
  uint32_t now = HAL_GetTick();
  if (waiting) {
    if (TIM1->SR & TIM_SR_CC2IF) {          // falling edge captured: pulse finished
      uint32_t us = TIM1->CCR2;             // reading CCR2 clears CC2IF
      // Under 2 cm (116 us) is below what the HC-SR04 can measure: a spike on the echo wire, seen while the
      // motors run (read as "0 cm", which blocked forward driving). Ignore it and keep waiting for the real
      // echo; its rising edge restarts the timer, so the real pulse is still measured correctly.
      if (us < MIN_ECHO_US) { g_sonar.glitches++; return; }
      waiting = 0;
      g_sonar.echoUs = us;
      uint32_t cm = us / 58;                // sound: 343 m/s there and back -> 58 us per cm
      g_sonar.distCm = cm > 254 ? 255 : cm; // >2.5 m: report "none" (fits the 1-byte telemetry)
      g_sonar.readings++;
      g_sonar.lastMs = now;
      g_sonar.aliveMs = now;
    } else if (now - trigMs > TIMEOUT_MS) {
      waiting = 0;
      g_sonar.timeouts++;
      // The echo started (rising edge captured) but is still high: the sensor works and sees nothing in
      // range. No rising edge at all means the sensor did not answer (unplugged, no 5 V, broken).
      if (TIM1->SR & TIM_SR_CC1IF) { g_sonar.aliveMs = now; g_sonar.distCm = 255; g_sonar.lastMs = now; }
    }
    return;
  }
  if (now - trigMs < PERIOD_MS) return;
  trigMs = now;
  TIM1->SR = 0;                             // forget old captures
  (void)TIM1->CCR2;
  GPIOA->BSRR = GPIO_PIN_11;                // 10 us trigger pulse
  delayUs(10);
  GPIOA->BRR = GPIO_PIN_11;
  waiting = 1;
}

uint8_t sonarDistCm(void) {
  if (!g_sonar.readings || HAL_GetTick() - g_sonar.lastMs > STALE_MS) return 255;
  return (uint8_t)g_sonar.distCm;
}

int sonarAlive(void) { return g_sonar.aliveMs && HAL_GetTick() - g_sonar.aliveMs < 300; }
