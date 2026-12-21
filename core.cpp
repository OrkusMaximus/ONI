// ONI kernel: logger and L10N foundation implementation.
// RU strings accepted but return EN: engine for 240x320 screen
// (0.96" GLCD Cyrillic unreadable - verified twice, do not repeat).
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
