// ONI kernel: contract for blocks.
// Rules:
//  1. Block is autonomous: own state, own init/selftest.
//  2. Radio (WiFi/BT) and shared SPI bus - only via core.
//  3. UI strings - via T(en,ru) for localization.
#pragma once
#include <Arduino.h>

#define FWVER_SHORT "v0.13.0"

struct BlockDesc {
  const char* name;
  bool (*ready)();
  void (*selftest)();
  char* verdict;
};

void logf(const char* fmt, ...);
const char* T(const char* en, const char* ru);
