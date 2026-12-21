// ONI kernel: контракт блоков.
// Правила блока (обязательны):
//  1. Блок автономен: своё состояние, свой init/selftest, не лезет в чужие модули.
//  2. Радио (Wi-Fi/BT) и общая SPI-шина — только через явные точки ядра;
//     блок НЕ трогаёт радио/шину чужих подсистем (урок BLE-deinit v2.0.5).
//  3. Строки UI — только через T(en,ru): фундамент локализации (RU включим
//     под экран 240x320; на 0.96" GLCD кириллица нечитаема — проверено).
#pragma once
#include <Arduino.h>

#define FWVER_SHORT "v0.12.1"

struct BlockDesc {
  const char* name;
  bool (*ready)();
  void (*selftest)();
  char* verdict;      // короткий вердикт для меню ("OK"/"FAIL"/"--")
};

void logf(const char* fmt, ...);          // serial-логер ядра
const char* T(const char* en, const char* ru); // L10N-фундамент: ru игнорируется до 240x320
