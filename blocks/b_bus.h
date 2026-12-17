// Блок BUS: арбитр общей шины HSPI (CC1101 CSN=21 + SD CS=26).
// Канон распиновки (F: NUserSetup.h.txt): SCK14/MOSI13 общие, MISO РАЗДЕЛЁН
// по модулям: CC1101 -> GPIO12, SD -> GPIO27. У SPI-хоста ровно один MISO,
// поэтому арбитр ПЕРЕНАНАСТРАИВАЕТ хост под владельца (end/begin с нужным
// MISO). Правило ядра: перед ЛЮБОЙ операцией на HSPI блок берёт шину, после
// — отдаёт. 'C' = CC1101, 'S' = SD. Одновременно активен ровно один CS.
#pragma once
#include <SPI.h>
#include "core.h"

static SPIClass hspi(HSPI);
static char busOwner = 0; // 0 = свободно

static bool busTake(char who) {
  if (busOwner && busOwner != who) return false;
  if (busOwner == who) return true;
  hspi.end();                                        // хост перепинивается под владельца
  int miso = (who == 'C') ? CC1101_MISO : SD_MISO;   // 'C' -> 12, 'S' -> 27
  hspi.begin(CC1101_SCK, miso, CC1101_MOSI, -1);
  busOwner = who;
  return true;
}
static void busGive(char who) { if (busOwner == who) busOwner = 0; }

// Инициализация шины: SCK14 MISO12(CC) MOSI13 (CS каждый блок держит сам)
static void busInit() {
  hspi.begin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, -1);
  pinMode(CC1101_CSN, OUTPUT); digitalWrite(CC1101_CSN, HIGH);
  pinMode(SD_CS, OUTPUT);      digitalWrite(SD_CS, HIGH);
}
