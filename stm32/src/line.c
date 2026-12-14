#include "line.h"
#include "stm32f1xx_hal.h"

// Most TCRT5000 boards pull the output LOW over a white (reflective) surface and HIGH over black.
// If the test shows the opposite, set this to 0.
#define LINE_BLACK_IS_HIGH 1

LineState g_line __attribute__((used));

void lineInit(void) {
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_AFIO_CLK_ENABLE();
  __HAL_AFIO_REMAP_SWJ_NOJTAG();     // free PA15, PB3, PB4; SWD (PA13/PA14) stays on

  GPIO_InitTypeDef g = {0};
  g.Mode = GPIO_MODE_INPUT;
  g.Pull = GPIO_NOPULL;              // the module drives its outputs (to 5 V): no pull to 3.3 V
  g.Pin = GPIO_PIN_15;
  HAL_GPIO_Init(GPIOA, &g);
  g.Pin = GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_8;
  HAL_GPIO_Init(GPIOB, &g);
}

uint8_t lineRead(void) {
  uint32_t a = GPIOA->IDR, b = GPIOB->IDR;
  uint32_t raw = ((a >> 15) & 1) | ((b >> 3) & 1) << 1 | ((b >> 4) & 1) << 2 | ((b >> 5) & 1) << 3 | ((b >> 8) & 1) << 4;
  uint32_t bits = LINE_BLACK_IS_HIGH ? raw : (~raw & 0x1F);
  if (bits != g_line.bits) g_line.changes++;
  g_line.raw = raw;
  g_line.bits = bits;
  return (uint8_t)bits;
}
