// Robot car main controller — STM32F103C6 on a "Blue Pill" board (ARM Cortex-M3, 32 KB flash, 10 KB RAM).
// Modes so far:
//   Idle   — motors stopped. The laptop can still pulse the motors over the ST-LINK (tools/motor.sh, g_cmd).
//   Manual — the phone drives: throttle/steer from the T-SIMCam link (link.c) mixed into left/right speeds.
//   Obstacle — drives itself: forward until the front ultrasonic sees something, then back off and spin (obstacle.c).
//   Follow — drives after the coloured band the T-SIMCam tracks; stops short of anything in front (follow.c).
//   Line   — follows a black line with the 5-channel line sensor; stops for anything in front (linefollow.c).
// Manual mode switches on the page: sonar on/off, line assist on/off (link flags, docs/protocol.md).
// Mode changes come from the phone (mode_req in the link frame). No keypad (dropped 2026-12-16).
#include "stm32f1xx_hal.h"
#include "motor.h"
#include "link.h"
#include "sonar.h"
#include "line.h"
#include "obstacle.h"
#include "follow.h"
#include "linefollow.h"

static void clockInit(void);
static void jumpToBootloader(void);
static void bootloaderCheck(void);

enum { MODE_IDLE = 1, MODE_MANUAL = 2, MODE_LINE = 3, MODE_OBSTACLE = 4, MODE_FOLLOW = 5 }; // numbers match docs/protocol.md
#define MODE_REQ_BOOTLOADER 0xB0   // not a mode: "jump to the ROM serial loader" (WiFi flashing, docs/protocol.md)
#define BOOT_REQ_FRAMES     3      // need this many frames in a row asking for it, and only in Idle

// ---- Manual mode tuning ----
#define LINK_TIMEOUT_MS 200   // no valid frame for this long -> stop (camera/app disconnected)
#define SLEW_PER_MS     5     // speed change limit: 0 -> full (1000) takes 200 ms, softens current spikes
#define DEADBAND        5     // joystick |value| below this (of 100) counts as 0
#define OBSTACLE_STOP_CM 20   // closer than this: no forward driving (reverse and spinning still allowed)
#define OBSTACLE_SLOW_CM 50   // between STOP and SLOW: forward speed scaled down linearly
#define FOLLOW_SLEW_PER_MS 10 // Follow mode ramps faster (0 -> full in 100 ms): its turning pulses are only 70 ms long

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
  volatile uint32_t stopReason;   // 0 driving/idle, 1 link lost, 2 app not alive, 3 E-STOP, 4 obstacle (forward blocked),
                                  // 5 Obstacle mode gave up (no gap found), 6 ultrasonic not answering,
                                  // 7 Follow mode: band lost, waiting for it
                                  // 8 Line mode: line lost, waiting to be put back on it
                                  // 9 Line mode: all sensors black for long (lifted, or sensor too high)
                                  // 10 Line mode: line sensor not connected (its pins float: lineCheck)
  volatile uint32_t obstacle;     // 1 while the obstacle rule is limiting forward speed
  volatile uint32_t lineAssist;   // 1 while Manual mode's line assist is steering
} DriveState;
DriveState g_drive __attribute__((used));

#define LED_ON()  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET)
#define LED_OFF() HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET)

// HAL's 1 ms time base (HAL_Delay, HAL_GetTick) runs from SysTick.
void SysTick_Handler(void) { HAL_IncTick(); motorTick(); }

// A crash (bad memory access, bad instruction, ...): the motor pins would stay as they were, so the car would keep
// driving. Turn them off and restart. (MemManage, BusFault and UsageFault end up here too: they are not enabled.)
void HardFault_Handler(void) {
  GPIOB->BRR = GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
  NVIC_SystemReset();
}

// Watchdog (IWDG, runs from its own 40 kHz clock): if the main loop stops for 0.5 s, the chip resets and the motors
// stop. It only starts here, in the running program: after a reset it is off, so the WiFi-flash jump into the ROM
// loader (bootloaderCheck, first thing after reset) is not affected.
static void watchdogStart(void) {
  DBGMCU->CR |= DBGMCU_CR_DBG_IWDG_STOP;   // paused while the ST-LINK holds the CPU halted (debugging, hwprobe)
  IWDG->KR = 0x5555;            // allow writing PR and RLR
  IWDG->PR = 3;                 // /32 -> 1250 Hz
  IWDG->RLR = 625;              // 0.5 s
  IWDG->KR = 0xCCCC;            // start
}
#define WATCHDOG_KICK() (IWDG->KR = 0xAAAA)

// Something went badly wrong: fast blink forever.
void Error_Handler(void) {
  __disable_irq();
  GPIOB->BRR = GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;   // motors off (L298N inputs low)
  for (;;) { GPIOC->ODR ^= GPIO_PIN_13; for (volatile uint32_t i = 0; i < 200000; i++); }
}

static int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }

// Move cur toward target by at most step when speeding up. Slowing down (toward 0) is immediate,
// so stops (obstacle, E-STOP) are never delayed by the ramp.
static int32_t slew(int32_t cur, int32_t target, int32_t step) {
  int32_t ac = cur < 0 ? -cur : cur, at = target < 0 ? -target : target;
  if ((cur >= 0) == (target >= 0) && at <= ac) return target;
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
  g_drive.lineAssist = 0;
  if (!linkFresh(LINK_TIMEOUT_MS))   { stopMotors(1); return; }
  if (!(f->flags & LINK_APP_ALIVE))  { stopMotors(2); return; }
  if (f->flags & LINK_ESTOP)         { stopMotors(3); return; }

  int32_t t = f->throttle, s = f->steer;
  if (t > -DEADBAND && t < DEADBAND) t = 0;
  if (s > -DEADBAND && s < DEADBAND) s = 0;

  // Obstacle rule (front ultrasonic): slow down from 50 cm, no forward motion under 20 cm.
  // Reverse and turning on the spot stay allowed so the driver can get away. 255 = nothing in range.
  // Sonar switched off on the page: the sensor is not even triggered (main loop), so this rule never applies.
  uint32_t d = (f->flags & LINK_SONAR_OFF) ? 255 : sonarDistCm();
  g_drive.obstacle = 0;
  // The page can switch this rule off for bench testing (flag only set while that page is connected).
  if (t > 0 && d < OBSTACLE_SLOW_CM && !(f->flags & LINK_NO_OBST)) {
    g_drive.obstacle = 1;
    t = d <= OBSTACLE_STOP_CM ? 0 : t * (int32_t)(d - OBSTACLE_STOP_CM) / (OBSTACLE_SLOW_CM - OBSTACLE_STOP_CM);
  }
  // Steer right (+) speeds up the left wheel and slows the right one.
  int32_t l = clamp((t + s) * 10, -1000, 1000);
  int32_t r = clamp((t - s) * 10, -1000, 1000);
  // Line assist: going forward without steering, with the line under the sensor: the line steers, the driver
  // keeps the speed. Steering on the phone always wins; reversing ignores the line (the sensor is at the front).
  int32_t pos;
  if ((f->flags & LINK_LINE_ASSIST) && t > 0 && s == 0 && !g_line.undriven && lineposition((uint8_t)g_lf.bits, &pos) == 0) {
    lineMix(pos, t * 10, &l, &r);
    g_drive.lineAssist = 1;
  }

  int32_t step = SLEW_PER_MS * (int32_t)dtMs;
  g_drive.left = slew(g_drive.left, l, step);
  g_drive.right = slew(g_drive.right, r, step);
  g_drive.stopReason = (g_drive.obstacle && t == 0) ? 4 : 0;
  motorSet((int16_t)g_drive.left, (int16_t)g_drive.right);
}

// Obstacle mode: same safety stops as Manual (link, phone page open, E-STOP), plus: no driving blind.
static void obstacleModeStep(uint32_t dtMs) {
  const LinkFrame *f = linkLast();
  if (!linkFresh(LINK_TIMEOUT_MS))   { stopMotors(1); return; }
  if (!(f->flags & LINK_APP_ALIVE))  { stopMotors(2); return; }
  if (f->flags & LINK_ESTOP)         { stopMotors(3); return; }
  if (!sonarAlive())                 { stopMotors(6); return; }

  uint32_t now = HAL_GetTick();
  int32_t l, r;
  obstacleStep(now, sonarDistCm(), &l, &r);
  if (g_obst.state == OBS_STUCK)     { stopMotors(5); return; }
  g_drive.obstacle = g_obst.state != OBS_CRUISE;
  if (l == 0 && r == 0)              { stopMotors(0); return; }

  int32_t step = SLEW_PER_MS * (int32_t)dtMs;
  g_drive.left = slew(g_drive.left, l, step);
  g_drive.right = slew(g_drive.right, r, step);
  g_drive.stopReason = 0;
  motorSet((int16_t)g_drive.left, (int16_t)g_drive.right);
}

// Follow mode: same safety stops as Obstacle mode, then follow.c decides. The band comes from the T-SIMCam
// (target flag, x and size in every frame, 20 per second).
static void followModeStep(uint32_t dtMs) {
  const LinkFrame *f = linkLast();
  if (!linkFresh(LINK_TIMEOUT_MS))   { stopMotors(1); return; }
  if (!(f->flags & LINK_APP_ALIVE))  { stopMotors(2); return; }
  if (f->flags & LINK_ESTOP)         { stopMotors(3); return; }
  if (!sonarAlive())                 { stopMotors(6); return; }

  int32_t l, r;
  int blocked;
  followStep(HAL_GetTick(), (f->flags & LINK_TARGET_VALID) != 0, f->targetX, f->targetSize, sonarDistCm(),
             &l, &r, &blocked);
  g_drive.obstacle = blocked;
  if (l == 0 && r == 0) { stopMotors(g_follow.state == FOL_WAIT ? 7 : 0); return; }

  int32_t step = FOLLOW_SLEW_PER_MS * (int32_t)dtMs;
  g_drive.left = slew(g_drive.left, l, step);
  g_drive.right = slew(g_drive.right, r, step);
  g_drive.stopReason = 0;
  motorSet((int16_t)g_drive.left, (int16_t)g_drive.right);
}

// Line mode: same safety stops as Manual, then linefollow.c decides. The ultrasonic is used if it answers and the
// page has not switched it off: anything under 20 cm on the line holds the car until it goes away.
static void lineModeStep(uint32_t dtMs) {
  const LinkFrame *f = linkLast();
  if (!linkFresh(LINK_TIMEOUT_MS))   { stopMotors(1); return; }
  if (!(f->flags & LINK_APP_ALIVE))  { stopMotors(2); return; }
  if (f->flags & LINK_ESTOP)         { stopMotors(3); return; }
  if (g_line.undriven)               { stopMotors(10); return; }   // floating pins read at random: don't drive on them

  uint8_t d = ((f->flags & LINK_SONAR_OFF) || !sonarAlive()) ? 255 : sonarDistCm();
  int32_t l, r;
  int blocked;
  lineFollowStep(HAL_GetTick(), (uint8_t)g_lf.bits, d, &l, &r, &blocked);
  g_drive.obstacle = blocked;
  if (l == 0 && r == 0) {
    stopMotors(blocked ? 4 : g_lf.state == LF_WAIT ? 8 : g_lf.state == LF_BLACK ? 9 : 0);
    return;
  }
  int32_t step = FOLLOW_SLEW_PER_MS * (int32_t)dtMs;   // quick, like Follow: corrections must not lag
  g_drive.left = slew(g_drive.left, l, step);
  g_drive.right = slew(g_drive.right, r, step);
  g_drive.stopReason = 0;
  motorSet((int16_t)g_drive.left, (int16_t)g_drive.right);
}

int main(void) {
  bootloaderCheck();   // WiFi flashing: jump to the ROM loader if asked to before the last reset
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
  lineInit();

  g_drive.mode = MODE_IDLE;
  watchdogStart();
  uint32_t seenCmd = g_cmd.seq, seenFrames = 0;
  uint32_t lastTx = 0, lastStep = HAL_GetTick();
  for (;;) {
    WATCHDOG_KICK();
    uint32_t now = HAL_GetTick();
    // Sonar switched off on the page (Manual and Line only; Avoid and Follow always need it): don't trigger it.
    int sonarOff = (g_drive.mode == MODE_MANUAL || g_drive.mode == MODE_LINE) && linkFresh(LINK_TIMEOUT_MS) &&
                   (linkLast()->flags & (LINK_SONAR_OFF | LINK_APP_ALIVE)) == (LINK_SONAR_OFF | LINK_APP_ALIVE);
    if (!sonarOff) sonarStep();
    static uint32_t lastCheck;
    if (now - lastCheck >= 500) { lastCheck = now; lineCheck(); }   // sensor connected? (telemetry line bit 5)
    lineRead();

    // Mode requests from the phone (only acted on once per new frame).
    if (g_link.frames != seenFrames) {
      seenFrames = g_link.frames;
      uint8_t req = linkLast()->modeReq;
      static uint8_t bootReqs;
      bootReqs = (req == MODE_REQ_BOOTLOADER && g_drive.mode == MODE_IDLE) ? bootReqs + 1 : 0;
      if (bootReqs >= BOOT_REQ_FRAMES) jumpToBootloader();   // does not return
      if ((req == MODE_IDLE || req == MODE_MANUAL || req == MODE_LINE || req == MODE_OBSTACLE || req == MODE_FOLLOW) &&
          req != g_drive.mode) {
        g_drive.mode = req;
        g_drive.obstacle = 0;
        stopMotors(0);                 // every mode change starts from standstill
        if (req == MODE_OBSTACLE) obstacleReset(now);
        if (req == MODE_FOLLOW) followReset(now);
        if (req == MODE_LINE) lineFollowReset(now);
      }
    }

    if (now != lastStep) {             // 1 ms control step
      uint32_t dt = now - lastStep;
      lastStep = now;
      lineDebounce((uint8_t)g_line.bits);   // -> g_lf.bits, used by Line mode and line assist
      if (g_drive.mode == MODE_MANUAL) {
        manualStep(dt);
      } else if (g_drive.mode == MODE_OBSTACLE) {
        obstacleModeStep(dt);
      } else if (g_drive.mode == MODE_FOLLOW) {
        followModeStep(dt);
      } else if (g_drive.mode == MODE_LINE) {
        lineModeStep(dt);
      } else {
        stopMotors(0);
        if (g_cmd.seq != seenCmd) {    // laptop pulse over SWD (Idle only, blocking, max 3 s)
          seenCmd = g_cmd.seq;
          uint32_t ms = g_cmd.ms > 3000 ? 3000 : g_cmd.ms;
          motorSet((int16_t)g_cmd.left, (int16_t)g_cmd.right);
          uint32_t t0 = HAL_GetTick();
          while (HAL_GetTick() - t0 < ms && g_cmd.seq == seenCmd) WATCHDOG_KICK();
          if (g_cmd.seq == seenCmd) { motorBrake(); HAL_Delay(200); motorSet(0, 0); }
        }
      }
    }

    // LED: solid while driving, slow blink in Idle, fast blink when a driving mode is stopped by a safety rule.
    int driving = g_drive.mode == MODE_MANUAL || g_drive.mode == MODE_OBSTACLE || g_drive.mode == MODE_FOLLOW ||
                  g_drive.mode == MODE_LINE;
    if (driving && g_drive.stopReason == 0) LED_ON();
    else if (driving) { if ((now / 100) % 2) LED_ON(); else LED_OFF(); }
    else { if ((now / 1000) % 2) LED_ON(); else LED_OFF(); }

    if (now - lastTx >= 100) {         // telemetry, 10 Hz (sensors not wired yet: placeholders)
      lastTx = now;
      uint8_t fl = g_drive.obstacle ? 0x01 : 0;                       // bit0 obstacle holding back forward
      if (g_drive.mode == MODE_FOLLOW && g_follow.state == FOL_SEARCH) fl |= 0x08;   // bit3 Follow: searching
      if (g_drive.mode == MODE_FOLLOW && g_follow.state == FOL_WAIT)   fl |= 0x10;   // bit4 Follow: waiting for band
      if (g_drive.mode == MODE_LINE && (g_lf.state == LF_SEARCH || g_lf.state == LF_WAIT)) fl |= 0x02; // bit1 line lost
      if (g_drive.mode == MODE_LINE && g_lf.state == LF_WAIT)  fl |= 0x20;   // bit5 Line: stopped, put it back on the line
      if (g_drive.mode == MODE_LINE && g_lf.state == LF_BLACK) fl |= 0x40;   // bit6 Line: all black (lifted / too high)
      if (g_drive.mode == MODE_MANUAL && g_drive.lineAssist)   fl |= 0x80;   // bit7 Manual: line assist steering now
      if (g_drive.mode == MODE_OBSTACLE) {                                    // Avoid: why it last turned, and turning now
        fl |= (uint8_t)((g_obst.reason & 3) << 5);                            //   bits 5-6: 1 close, 2 wedged, 3 no echo
        if (g_obst.state == OBS_BACK || g_obst.state == OBS_TURN) fl |= 0x80; //   bit 7: backing off or turning
      }
      LinkTelemetry t = {.mode = (uint8_t)g_drive.mode, .flags = fl,
                         .distCm = sonarDistCm(), .batt01V = 0,
                         .servoDeg = 255,
                         .lineBits = (uint8_t)(g_line.bits | (g_line.undriven ? 0x20 : 0))};   // bit5: not connected
      linkSendTelemetry(&t);
    }
  }
}

// WiFi flashing: hand the chip to the STM32F1's built-in ROM loader (AN2606/AN3155), which listens on USART1
// (PA9/PA10 = our T-SIMCam link) at 8E1. The T-SIMCam then passes the laptop's bytes through, and the loader's Go
// command starts the new firmware afterwards.
// Jumping straight from the running program does not work: the ROM then mis-times the 0x7F baud probe (measured
// 2026-12-17: it locked to ~2,800 baud, BRR 0x218C at 24 MHz) because clocks and peripherals are not in reset state.
// So: leave a note in a backup register (survives a reset), reset the whole chip, and jump first thing after reset.
#define BOOT_MAGIC 0xB007
static void jumpToBootloader(void) {
  motorSet(0, 0);                                   // all IN pins low: motors stopped
  // Wait for the line to go quiet (the T-SIMCam stops sending), so the ROM loader's first byte is the 0x7F probe.
  uint32_t t0 = HAL_GetTick(), quiet = t0, seen = g_link.bytes;
  while (HAL_GetTick() - quiet < 100 && HAL_GetTick() - t0 < 1000) {
    WATCHDOG_KICK();
    if (g_link.bytes != seen) { seen = g_link.bytes; quiet = HAL_GetTick(); }
  }
  RCC->APB1ENR |= RCC_APB1ENR_PWREN | RCC_APB1ENR_BKPEN;
  PWR->CR |= PWR_CR_DBP;                            // allow writes to the backup registers
  BKP->DR1 = BOOT_MAGIC;
  NVIC_SystemReset();
}

// Called first thing in main(), before any clock or peripheral setup: if the note is there, go to the ROM loader
// with the chip still in its reset state.
static void bootloaderCheck(void) {
  RCC->APB1ENR |= RCC_APB1ENR_PWREN | RCC_APB1ENR_BKPEN;
  if (BKP->DR1 != BOOT_MAGIC) { RCC->APB1ENR = 0; return; }
  PWR->CR |= PWR_CR_DBP;
  BKP->DR1 = 0;                                     // one shot: a later reset runs our program again
  PWR->CR &= ~PWR_CR_DBP;
  RCC->APB1ENR = 0;                                 // back to the reset value
  const uint32_t *rom = (const uint32_t *)0x1FFFF000; // F103 system memory: [0] stack pointer, [1] reset handler
  SCB->VTOR = 0x1FFFF000;
  __DSB(); __ISB();
  __set_MSP(rom[0]);
  ((void (*)(void))rom[1])();
  for (;;) {}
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
