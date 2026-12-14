// Robot car main controller — STM32F103C6 on a "Blue Pill" board (ARM Cortex-M3, 32 KB flash, 10 KB RAM).
// Modes so far:
//   Idle   — motors stopped. The laptop can still pulse the motors over the ST-LINK (tools/motor.sh, g_cmd).
//   Manual — the phone drives: throttle/steer from the T-SIMCam link (link.c) mixed into left/right speeds.
// Mode changes come from the phone (mode_req in the link frame); the keypad comes later.
#include "stm32f1xx_hal.h"
#include "motor.h"
#include "link.h"
#include "sonar.h"

static void clockInit(void);

enum { MODE_IDLE = 1, MODE_MANUAL = 2 }; // numbers match docs/protocol.md

// ---- Manual mode tuning ----
#define LINK_TIMEOUT_MS 200   // no valid frame for this long -> stop (camera/app disconnected)
#define SLEW_PER_MS     5     // speed change limit: 0 -> full (1000) takes 200 ms, softens current spikes
#define DEADBAND        5     // joystick |value| below this (of 100) counts as 0

// Laptop command over SWD (tools/motor.sh). Only honoured in Idle.
typedef struct {
  volatile uint32_t seq;   // laptop bumps this to start a new command
  volatile int32_t left;   // -1000..1000
  volatile int32_t right;  // -1000..1000
  volatile uint32_t ms;    // run time, capped at 3000
} MotorCmd;
MotorCmd g_cmd __attribute__((used));

// What the car is doing, readable over the ST-LINK (tools/link.sh).
typedef struct {
  volatile uint32_t mode;
  volatile int32_t left, right;   // speeds actually sent to the motors, -1000..1000
  volatile uint32_t stopReason;   // 0 driving/idle, 1 link lost, 2 app not alive, 3 E-STOP
} DriveState;
DriveState g_drive __attribute__((used));

#define LED_ON()  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET)
#define LED_OFF() HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET)

// HAL's 1 ms time base (HAL_Delay, HAL_GetTick) runs from SysTick.
void SysTick_Handler(void) { HAL_IncTick(); }

// Something went badly wrong: fast blink forever.
void Error_Handler(void) {
  __disable_irq();
  for (;;) { GPIOC->ODR ^= GPIO_PIN_13; for (volatile uint32_t i = 0; i < 200000; i++); }
}

static int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

// Move cur toward target by at most step.
static int32_t slew(int32_t cur, int32_t target, int32_t step) {
  if (target > cur + step) return cur + step;
  if (target < cur - step) return cur - step;
  return target;
}

// Stop now: short brake, then coast. Called every loop while stopped; brakes only once per stop.
static void stopMotors(uint32_t reason) {
  static uint32_t brakeUntil;
  uint32_t now = HAL_GetTick();
  if (g_drive.left || g_drive.right) {          // was moving: brake 200 ms
    motorBrake();
    brakeUntil = now + 200;
    g_drive.left = g_drive.right = 0;
  } else if ((int32_t)(now - brakeUntil) >= 0) {
    motorSet(0, 0);                             // then coast
  }
  g_drive.stopReason = reason;
}

// Manual mode: phone throttle/steer (-100..100) -> left/right speeds (-1000..1000).
static void manualStep(uint32_t dtMs) {
  const LinkFrame *f = linkLast();
  if (!linkFresh(LINK_TIMEOUT_MS))   { stopMotors(1); return; }
  if (!(f->flags & LINK_APP_ALIVE))  { stopMotors(2); return; }
  if (f->flags & LINK_ESTOP)         { stopMotors(3); return; }

  int32_t t = f->throttle, s = f->steer;
  if (t > -DEADBAND && t < DEADBAND) t = 0;
  if (s > -DEADBAND && s < DEADBAND) s = 0;
  // Steer right (+) speeds up the left wheel and slows the right one.
  int32_t l = clamp((t + s) * 10, -1000, 1000);
  int32_t r = clamp((t - s) * 10, -1000, 1000);

  int32_t step = SLEW_PER_MS * (int32_t)dtMs;
  g_drive.left = slew(g_drive.left, l, step);
  g_drive.right = slew(g_drive.right, r, step);
  g_drive.stopReason = 0;
  motorSet((int16_t)g_drive.left, (int16_t)g_drive.right);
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
  sonarInit();

  g_drive.mode = MODE_IDLE;
  uint32_t seenCmd = g_cmd.seq, seenFrames = 0;
  uint32_t lastTx = 0, lastStep = HAL_GetTick();
  for (;;) {
    uint32_t now = HAL_GetTick();
    sonarStep();

    // Mode requests from the phone (only acted on once per new frame).
    if (g_link.frames != seenFrames) {
      seenFrames = g_link.frames;
      uint8_t req = linkLast()->modeReq;
      if ((req == MODE_IDLE || req == MODE_MANUAL) && req != g_drive.mode) {
        g_drive.mode = req;
        stopMotors(0);                 // every mode change starts from standstill
      }
    }

    if (now != lastStep) {             // 1 ms control step
      uint32_t dt = now - lastStep;
      lastStep = now;
      if (g_drive.mode == MODE_MANUAL) {
        manualStep(dt);
      } else {
        stopMotors(0);
        if (g_cmd.seq != seenCmd) {    // laptop pulse over SWD (Idle only, blocking, max 3 s)
          seenCmd = g_cmd.seq;
          uint32_t ms = g_cmd.ms > 3000 ? 3000 : g_cmd.ms;
          motorSet((int16_t)g_cmd.left, (int16_t)g_cmd.right);
          uint32_t t0 = HAL_GetTick();
          while (HAL_GetTick() - t0 < ms && g_cmd.seq == seenCmd) {}
          if (g_cmd.seq == seenCmd) { motorBrake(); HAL_Delay(200); motorSet(0, 0); }
        }
      }
    }

    // LED: solid while driving, slow blink in Idle, fast blink when Manual is stopped by a safety rule.
    if (g_drive.mode == MODE_MANUAL && g_drive.stopReason == 0) LED_ON();
    else if (g_drive.mode == MODE_MANUAL) { if ((now / 100) % 2) LED_ON(); else LED_OFF(); }
    else { if ((now / 1000) % 2) LED_ON(); else LED_OFF(); }

    if (now - lastTx >= 100) {         // telemetry, 10 Hz (sensors not wired yet: placeholders)
      lastTx = now;
      LinkTelemetry t = {.mode = (uint8_t)g_drive.mode, .flags = 0, .distCm = sonarDistCm(), .batt01V = 0,
                         .servoDeg = 255, .lineBits = 0};
      linkSendTelemetry(&t);
    }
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
