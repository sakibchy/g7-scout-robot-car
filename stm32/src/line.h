// 5-channel line sensor array (RoboticsBD RBD-1207, TCRT5000-type), digital outputs.
//   S1 (leftmost) .. S5 (rightmost) = PA15, PB3, PB4, PB5, PB8   (all 5 V tolerant; module runs on 5 V)
// PA15/PB3/PB4 are JTAG pins after reset: lineInit() turns JTAG off and keeps SWD, so the ST-LINK still works.
#pragma once
#include <stdint.h>

typedef struct {
  volatile uint32_t raw;      // pin levels, bit0 = S1 .. bit4 = S5 (1 = pin high)
  volatile uint32_t bits;     // after polarity: 1 = that sensor sees the (black) line
  volatile uint32_t changes;  // how many times bits changed (shows the sensor is alive)
} LineState;
extern LineState g_line;

void lineInit(void);
uint8_t lineRead(void);       // updates g_line, returns bits
