#pragma once
#include <SPI.h>
#include "core.h"

static SPIClass hspi(HSPI);
static char busOwner = 0;

static bool busTake(char who) {
  if (busOwner && busOwner != who) return false;
  if (busOwner == who) return true;
  if (who == 'S') {
    hspi.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  }
  busOwner = who;
  return true;
}
static void busGive(char who) { if (busOwner == who) busOwner = 0; }

static void busInit() {
  hspi.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  pinMode(CC1101_CSN, OUTPUT); digitalWrite(CC1101_CSN, HIGH);
  pinMode(SD_CS, OUTPUT);      digitalWrite(SD_CS, HIGH);
}