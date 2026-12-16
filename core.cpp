// ONI ядро: реализация логгера и L10N-фундамента.
// RU-строки принимаются, но возвращаются EN: движок включим под экран 240x320
// (на 0.96" GLCD кириллица нечитаема — проверено дважды, не повторять).
#include "blocks/core.h"
#include <stdio.h>
#include <stdarg.h>

void logf(const char* fmt, ...) {
  char b[128];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(b, sizeof b, fmt, ap);
  va_end(ap);
  Serial.printf("[%6lu] %s\n", millis(), b);
}

const char* T(const char* en, const char* ru) {
  (void)ru;
  return en;
}
