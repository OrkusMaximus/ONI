// Блок BUS: арбитр общей шины HSPI (CC1101 CSN=21 + SD CS=26).
// Правило ядра: перед ЛЮБОЙ операцией на HSPI блок берёт шину, после — отдаёт.
// 'C' = CC1101, 'S' = SD. Одновременно активен ровно один CS.
#pragma once
#include <SPI.h>
#include "core.h"

static SPIClass hspi(HSPI);
static char busOwner = 0; // 0 = свободно

static bool busTake(char who) {
  if (busOwner && busOwner != who) return false;
  busOwner = who;
  return true;
}
static void busGive(char who) { if (busOwner == who) busOwner = 0; }

// Инициализация шины: SCK14 MISO27 MOSI13 (CS каждый блок держит сам)
static void busInit() {
  hspi.begin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, -1);
  pinMode(CC1101_CSN, OUTPUT); digitalWrite(CC1101_CSN, HIGH);
  pinMode(SD_CS, OUTPUT);      digitalWrite(SD_CS, HIGH);
}
