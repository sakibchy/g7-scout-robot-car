#pragma once
#include <Arduino.h>

// Memory diagnostics for /mem: internal-RAM snapshots at boot milestones (the difference
// between two marks is what that step took) and a FreeRTOS task list with stack use.
void   memMark(const char *label);           // record free internal RAM + PSRAM now
void   memTask(const char *name, void *handle, uint32_t stackBytes);   // register a task we created
size_t memReportJson(char *out, size_t n);   // JSON for /mem
