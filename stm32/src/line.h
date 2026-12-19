// 5-channel line sensor array (RoboticsBD RBD-1207, TCRT5000-type), digital outputs.
//   S1 (leftmost) .. S5 (rightmost) = PA15, PB3, PB4, PB5, PB8   (all 5 V tolerant; module runs on 5 V)
// PA15/PB3/PB4 are JTAG pins after reset: lineInit() turns JTAG off and keeps SWD, so the ST-LINK still works.
#pragma once
#include <stdint.h>

typedef struct {
  volatile uint32_t raw;      // pin levels, bit0 = S1 .. bit4 = S5 (1 = pin high)
  volatile uint32_t bits;     // after polarity (and LINE_MIRROR): 1 = sees the (black) line, bit0 = car's left
  volatile uint32_t changes;  // how many times bits changed (shows the sensor is alive)
  volatile uint32_t undriven; // lineCheck: pins nothing drives (bit0 = S1 pin .. bit4 = S5 pin). 0 = sensor connected
  volatile uint32_t checks;   // lineCheck runs
} LineState;
extern LineState g_line;

void lineInit(void);
uint8_t lineRead(void);       // updates g_line, returns bits
void lineCheck(void);         // connection check (pull-down vs pull-up), updates g_line.undriven. Every 0.5 s
