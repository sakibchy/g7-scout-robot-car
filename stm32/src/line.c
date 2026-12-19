#include "line.h"
#include "stm32f1xx_hal.h"

// Most TCRT5000 boards pull the output LOW over a white (reflective) surface and HIGH over black.
// If the test shows the opposite, set this to 0.
#define LINE_BLACK_IS_HIGH 1

// Which way round the sensor bar is fitted. S1 must be the car's LEFT side (driving forward, seen from behind).
// Check: tape under the left edge of the bar -> tools/line.sh must show ## in the first cell. If it shows up in the
// last cell instead, the bar is fitted the other way round: set this to 1. Fitted wrong, Line mode steers away from
// the line and only wiggles on the spot (laptop sim: 0.1 m covered in 60 s).
#define LINE_MIRROR 0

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

static uint32_t pins(void) {
  uint32_t a = GPIOA->IDR, b = GPIOB->IDR;
  return ((a >> 15) & 1) | ((b >> 3) & 1) << 1 | ((b >> 4) & 1) << 2 | ((b >> 5) & 1) << 3 | ((b >> 8) & 1) << 4;
}

uint8_t lineRead(void) {
  uint32_t raw = pins();
  uint32_t bits = LINE_BLACK_IS_HIGH ? raw : (~raw & 0x1F);
  if (LINE_MIRROR)                   // bits are always bit0 = car's left; raw stays the pin levels
    bits = (bits >> 4 & 1) | (bits >> 2 & 2) | (bits & 4) | (bits << 2 & 8) | (bits << 4 & 16);
  if (bits != g_line.bits) g_line.changes++;
  g_line.raw = raw;
  g_line.bits = bits;
  return (uint8_t)bits;
}

// Is the sensor really driving its pins? "All black" looks the same whether the bar is too high or not connected
// (no 5 V, loose GND or OUT wire). The sensor drives its outputs hard (bench test 2026-12-15: same reading with the
// STM32's pull-up, pull-down or neither), so: read with the weak pull-down on, then with the pull-up on. A pin that
// follows the pull is floating, i.e. nothing is driving it. Takes about 20 us.
// Pin modes (F1 CRL/CRH nibbles): 0x4 floating input, 0x8 input with pull (ODR bit 1 = up, 0 = down).
#define LB_PINS (GPIO_PIN_3 | GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_8)
static void inputMode(uint32_t nib) {
  GPIOA->CRH = (GPIOA->CRH & ~(0xFu << 28)) | nib << 28;                          // PA15
  GPIOB->CRL = (GPIOB->CRL & ~(0xFFFu << 12)) | nib << 12 | nib << 16 | nib << 20; // PB3, PB4, PB5
  GPIOB->CRH = (GPIOB->CRH & ~0xFu) | nib;                                        // PB8 (PB12-15 untouched)
}
static void settle(void) { for (volatile int i = 0; i < 100; i++) {} }   // ~8 us: the pull charges the pin
void lineCheck(void) {
  static uint32_t prev;
  GPIOA->BRR = GPIO_PIN_15; GPIOB->BRR = LB_PINS;      // pull-down
  inputMode(0x8); settle();
  uint32_t lo = pins();
  GPIOA->BSRR = GPIO_PIN_15; GPIOB->BSRR = LB_PINS;    // pull-up
  settle();
  uint32_t hi = pins();
  inputMode(0x4);                                      // back to floating inputs
  GPIOA->BRR = GPIO_PIN_15; GPIOB->BRR = LB_PINS;
  uint32_t m = (lo ^ hi) & 0x1F;                       // followed the pull: not driven
  g_line.undriven = m & prev;                          // twice in a row (a reading can also change as the car moves)
  prev = m;
  g_line.checks++;
}
