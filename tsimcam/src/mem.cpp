#include "mem.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdarg.h>

#define INT_CAPS (MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)

struct Mark { const char *label; uint32_t ms, freeInt, freePs; };
static Mark s_marks[16];
static int  s_nMarks = 0;

void memMark(const char *label) {
  if (s_nMarks >= 16) return;
  s_marks[s_nMarks++] = {label, millis(), (uint32_t)heap_caps_get_free_size(INT_CAPS),
                         (uint32_t)heap_caps_get_free_size(MALLOC_CAP_SPIRAM)};
}

// Tasks we create. This framework's FreeRTOS is built without uxTaskGetSystemState, so
// tasks register themselves here; system tasks (WiFi, lwIP, camera driver) show up in the marks.
struct TaskRec { const char *name; TaskHandle_t h; uint32_t stack; };
static TaskRec s_tasks[16];
static int s_nTasks = 0;

void memTask(const char *name, void *handle, uint32_t stackBytes) {
  if (!handle) return;
  for (int i = 0; i < s_nTasks; i++) if (s_tasks[i].h == handle) return;
  if (s_nTasks < 16) s_tasks[s_nTasks++] = {name, (TaskHandle_t)handle, stackBytes};
}

static size_t s_p, s_n; static char *s_out;
static void add(const char *fmt, ...) {
  if (s_p >= s_n) return;
  va_list ap; va_start(ap, fmt);
  int w = vsnprintf(s_out + s_p, s_n - s_p, fmt, ap);
  va_end(ap);
  if (w > 0) s_p += w;
}

size_t memReportJson(char *out, size_t n) {
  s_out = out; s_n = n; s_p = 0;
  add("{\"internal\":{\"total\":%u,\"free\":%u,\"minFree\":%u,\"largest\":%u},",
      (unsigned)heap_caps_get_total_size(INT_CAPS), (unsigned)heap_caps_get_free_size(INT_CAPS),
      (unsigned)heap_caps_get_minimum_free_size(INT_CAPS), (unsigned)heap_caps_get_largest_free_block(INT_CAPS));
  add("\"psram\":{\"total\":%u,\"free\":%u},", (unsigned)heap_caps_get_total_size(MALLOC_CAP_SPIRAM),
      (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
  add("\"marks\":[");
  for (int i = 0; i < s_nMarks; i++)
    add("%s{\"at\":\"%s\",\"ms\":%u,\"int\":%u,\"ps\":%u}", i ? "," : "", s_marks[i].label,
        (unsigned)s_marks[i].ms, (unsigned)s_marks[i].freeInt, (unsigned)s_marks[i].freePs);
  add("],\"tasks\":[");
  for (int i = 0; i < s_nTasks; i++)
    add("%s{\"name\":\"%s\",\"stack\":%u,\"stackFree\":%u}", i ? "," : "", s_tasks[i].name,
        (unsigned)s_tasks[i].stack, (unsigned)uxTaskGetStackHighWaterMark(s_tasks[i].h));
  add("]}");
  return s_p;
}
