#include "link.h"
#include "motor.h"
#include "stm32f1xx_hal.h"

#define RX_LEN 13
#define TX_LEN 10

LinkStats g_link __attribute__((used));

static uint8_t crc8(const uint8_t *p, int n) { // poly 0x07, init 0
  uint8_t c = 0;
  while (n--) {
    c ^= *p++;
    for (int i = 0; i < 8; i++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x07) : (uint8_t)(c << 1);
  }
  return c;
}

// Byte-by-byte parser, runs in the RX interrupt. Resyncs on AA 55; bad CRC frames are dropped.
static uint8_t buf[RX_LEN];
static int pos;

static void onByte(uint8_t b) {
  g_link.bytes++;
  if (pos == 0) { if (b == 0xAA) buf[pos++] = b; return; }
  if (pos == 1) { if (b == 0x55) buf[pos++] = b; else pos = (b == 0xAA); return; }
  buf[pos++] = b;
  if (pos < RX_LEN) return;
  pos = 0;
  if (crc8(&buf[2], RX_LEN - 3) != buf[RX_LEN - 1]) { g_link.crcErrors++; return; }
  LinkFrame *f = &g_link.last;
  f->seq = buf[2]; f->flags = buf[3]; f->modeReq = buf[4];
  f->targetX = (int8_t)buf[5]; f->targetSize = buf[6];
  f->throttle = (int8_t)buf[7]; f->steer = (int8_t)buf[8];
  f->detClass = buf[9]; f->detX = (int8_t)buf[10]; f->detSize = buf[11];
  if (f->detClass == LINK_DET_SETTING) {        // settings frame: det_x = which setting, det_size = value
    if (f->detX == LINK_SET_TRIM) motorSetTrim((int8_t)f->detSize);
    f->detClass = 0; f->detX = 0; f->detSize = 0; // not a detection
  }
  g_link.lastFrameMs = HAL_GetTick();
  g_link.frames++;
}

void USART1_IRQHandler(void) {
  uint32_t sr = USART1->SR;
  if (sr & (USART_SR_RXNE | USART_SR_ORE | USART_SR_FE | USART_SR_NE)) {
    uint8_t b = (uint8_t)USART1->DR;            // reading SR then DR also clears the error flags
    if (sr & USART_SR_ORE) g_link.overruns++;
    if (sr & USART_SR_FE) g_link.framingErrors++;
    if (sr & USART_SR_NE) g_link.noiseErrors++;
    g_link.raw[g_link.rawPos++ & 31] = b;
    if (sr & (USART_SR_FE | USART_SR_NE)) pos = 0; // garbled byte: drop the frame in progress
    else onByte(b);
  }
}

void linkInit(void) {
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_USART1_CLK_ENABLE();
  GPIO_InitTypeDef g = {0};
  g.Pin = GPIO_PIN_9;                 // TX
  g.Mode = GPIO_MODE_AF_PP;
  g.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &g);
  g.Pin = GPIO_PIN_10;                // RX, floating input: IO45 is a strapping pin, don't pull it
  g.Mode = GPIO_MODE_INPUT;
  g.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &g);

  // USART1 is on APB2 (72 MHz): BRR = 72e6 / 115200 = 625 -> exactly 115200.
  USART1->BRR = HAL_RCC_GetPCLK2Freq() / 115200;
  USART1->CR2 = 0;                    // 1 stop bit (also undoes the ROM loader's settings after a WiFi flash)
  USART1->CR3 = 0;
  USART1->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE; // 8N1, no parity
  HAL_NVIC_SetPriority(USART1_IRQn, 1, 0);
  HAL_NVIC_EnableIRQ(USART1_IRQn);
}

int linkFresh(uint32_t maxAgeMs) {
  return g_link.frames && (HAL_GetTick() - g_link.lastFrameMs) <= maxAgeMs;
}

const LinkFrame *linkLast(void) { return &g_link.last; }

void linkSendTelemetry(const LinkTelemetry *t) {
  static uint8_t seq;
  uint8_t p[TX_LEN] = {0xAA, 0x56, seq++, t->mode, t->flags, t->distCm, t->batt01V, t->servoDeg, t->lineBits, 0};
  p[TX_LEN - 1] = crc8(&p[2], TX_LEN - 3);
  for (int i = 0; i < TX_LEN; i++) {          // 10 bytes at 115200 = ~0.9 ms, fine to block
    while (!(USART1->SR & USART_SR_TXE)) {}
    USART1->DR = p[i];
  }
}
