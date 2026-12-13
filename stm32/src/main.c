// Robot car main controller — STM32F103C6 on a "Blue Pill" board (ARM Cortex-M3, 32 KB flash, 10 KB RAM).
// Step 1: clock to 72 MHz from the 8 MHz crystal and blink the onboard LED (PC13).
#include "stm32f1xx_hal.h"

static void clockInit(void);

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

  __HAL_RCC_GPIOC_CLK_ENABLE();
  GPIO_InitTypeDef g = {0};
  g.Pin = GPIO_PIN_13;                 // onboard LED, lights when the pin is LOW
  g.Mode = GPIO_MODE_OUTPUT_PP;
  g.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &g);

  for (;;) {
    HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
    HAL_Delay(500);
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
