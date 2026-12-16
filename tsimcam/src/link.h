#pragma once
#include <Arduino.h>

void    linkInit();
uint8_t crc8(const uint8_t *d, size_t n);
bool    linkBridging();            // true while the laptop is flashing the STM32 through us
