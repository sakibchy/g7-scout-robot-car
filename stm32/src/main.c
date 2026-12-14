// Robot car main controller — STM32F103C6 on a "Blue Pill" board (ARM Cortex-M3, 32 KB flash, 10 KB RAM).
// Step 2b: manual motor control from the laptop over the ST-LINK.
// Step 3: UART link to the T-SIMCam (link.c): frames received in g_link, telemetry sent at 10 Hz.
// The laptop writes g_cmd in RAM through SWD (tools/motor.sh); the firmware runs that command for
// g_cmd.ms milliseconds (max 3 s) and then stops by itself. Motors are stopped at boot.
#include "stm32f1xx_hal.h"
#include "motor.h"
#include "link.h"

static void clockInit(void);

typedef struct {
  volatile uint32_t seq;   // laptop bumps this to start a new command
  volatile int32_t left;   // -1000..1000
  volatile int32_t right;  // -1000..1000
  volatile uint32_t ms;    // run time, capped at 3000
} MotorCmd;
MotorCmd g_cmd __attribute__((used));

#define LED_ON()  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET)
#define LED_OFF() HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET)

// HAL's 1 ms time base (HAL_Delay, HAL_GetTick) runs from SysTick.
void SysTick_Handler(void) { HAL_IncTick(); }

// Something went badly wrong: fast blink forever.
void Error_Handler(void) {
  __disable_irq();
  for (;;) { GPIOC->ODR ^= GPIO_PIN_13; for (volatile uint32_t i = 0; i < 200000; i++); }
}

int main(void) {
  HAL_Init();
  clockInit();
  motorInit(); // first, so the motors are stopped as early as possible

  __HAL_RCC_GPIOC_CLK_ENABLE();
  GPIO_InitTypeDef g = {0};
  g.Pin = GPIO_PIN_13;                 // onboard LED, lights when the pin is LOW
  g.Mode = GPIO_MODE_OUTPUT_PP;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &g);
  LED_OFF();

  linkInit();

  uint32_t seen = g_cmd.seq;
  uint32_t lastTx = 0;
  for (;;) {
    if (HAL_GetTick() - lastTx >= 100) { // telemetry, 10 Hz (sensors not wired yet: placeholders)
      lastTx = HAL_GetTick();
      LinkTelemetry t = {.mode = 1 /* Idle */, .flags = 0, .distCm = 255, .batt01V = 0, .servoDeg = 255, .lineBits = 0};
      linkSendTelemetry(&t);
    }
    if (g_cmd.seq == seen) { // idle: slow heartbeat blink
      if ((HAL_GetTick() / 1000) % 2) LED_ON(); else LED_OFF();
      continue;
    }
    seen = g_cmd.seq;
    uint32_t ms = g_cmd.ms > 3000 ? 3000 : g_cmd.ms;
    LED_ON();
    motorSet((int16_t)g_cmd.left, (int16_t)g_cmd.right);
    uint32_t t0 = HAL_GetTick();
    while (HAL_GetTick() - t0 < ms && g_cmd.seq == seen) {} // a new command cuts this one short
    if (g_cmd.seq == seen) { motorBrake(); HAL_Delay(200); motorSet(0, 0); }
  }
}
// 8 MHz crystal (HSE) x9 PLL = 72 MHz SYSCLK. APB1 is limited to 36 MHz, APB2 runs at 72 MHz.
// If the crystal doesn't start (some clones), fall back to the internal 8 MHz RC: HSI/2 x16 = 64 MHz.
static void clockInit(void) {
  RCC_OscInitTypeDef osc = {0};
  RCC_ClkInitTypeDef clk = {0};
  uint32_t latency = FLASH_LATENCY_2;

  osc.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  osc.HSEState = RCC_HSE_ON;
  osc.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  osc.PLL.PLLState = RCC_PLL_ON;
  osc.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  osc.PLL.PLLMUL = RCC_PLL_MUL9;
  if (HAL_RCC_OscConfig(&osc) != HAL_OK) {
    osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    osc.HSEState = RCC_HSE_OFF;
    osc.HSIState = RCC_HSI_ON;
    osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    osc.PLL.PLLSource = RCC_PLLSOURCE_HSI_DIV2;
    osc.PLL.PLLMUL = RCC_PLL_MUL16;
    if (HAL_RCC_OscConfig(&osc) != HAL_OK) Error_Handler();
  }

  clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  clk.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
  clk.APB1CLKDivider = RCC_HCLK_DIV2;
  clk.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&clk, latency) != HAL_OK) Error_Handler();
}
