#pragma once
#include <Arduino.h>

void    linkInit();
uint8_t crc8(const uint8_t *d, size_t n);
