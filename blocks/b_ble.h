// Блок BLE: пассивный анализатор окружающего BLE-эфира (NimBLE 2.6.0 sniffer).
// Урок v2.0.5: NimBLEDevice::deinit(true) из Wi-Fi скан-пути НЕ вызывать
// никогда — выгрузка BT-контроллера рвёт coexistence. Здесь deinit(false).
// API NimBLE 2.6.0: setScanCallbacks(NimBLEScanCallbacks*, duplicates),
// адрес через operator uint64_t, очистка clearResults().
// Классификация по manufacturer company ID: 0x004C Apple (FindMy/AirTag),
// 0x0075 Samsung, 0x06D9 Flipper, 0x00E0 Google. Полный список — serial.
#pragma once
#include <NimBLEDevice.h>
#include "core.h"
#include "b_gfx.h"

static bool bleOk = false;
static char bleVerdict[8] = "--";
static NimBLEScan* s_scan = nullptr;

struct BleDev { uint64_t addr; int8_t rssi; uint16_t cid; char name[17]; int counted; };
static BleDev s_ble[12];
static int s_bleN = 0;
static volatile uint32_t s_bleAdv = 0;

static bool bleReady() { return bleOk; }

// Busy-статус блока (свой, не чужой wf-флаг): кнопка энкодера = стоп.
static bool bleBusy = false;
static bool bleStopRequested() { int ev = enc.poll(); enc.ticks(); return ev != 0; }
static void bleBeginBusy() { bleBusy = true; enc.poll(); }
static void bleEndBusy()   { bleBusy = false; }

static void bleTrack(const NimBLEAdvertisedDevice* d) {
  s_bleAdv++;
  uint64_t a = (uint64_t)d->getAddress();
  int i = 0;
  for (; i < s_bleN; i++) if (s_ble[i].addr == a) break;
  if (i == s_bleN) {
    if (s_bleN >= 12) return;
    s_ble[i].addr = a; s_ble[i].name[0] = 0; s_ble[i].cid = 0xFFFF; s_ble[i].counted = 0;
    s_bleN++;
  }
  s_ble[i].rssi = d->getRSSI();
  if (d->haveManufacturerData()) {
    std::string md = d->getManufacturerData(0);
    if (md.size() >= 2) s_ble[i].cid = (uint8_t)md[0] | ((uint16_t)(uint8_t)md[1] << 8);
  }
  if (d->haveName() && s_ble[i].name[0] == 0)
    snprintf(s_ble[i].name, 17, "%s", d->getName().c_str());
}

// NimBLE 2.6.0: приёмник через наследника NimBLEScanCallbacks.
class BleScanCb : public NimBLEScanCallbacks {
 public:
  void onResult(const NimBLEAdvertisedDevice* dev) override { bleTrack(dev); }
};
static BleScanCb s_bleCb;

static bool bleStart() {
  NimBLEDevice::init("oni");
  s_scan = NimBLEDevice::getScan();
  s_scan->setActiveScan(false); // пассивно: не отвечаем, тише по эфиру
  s_scan->setScanCallbacks(&s_bleCb, true); // duplicates: считаем каждый кадр
  if (!s_scan->start(0, false)) { // 0 = бесконечно
    s_scan->clearResults();
    return false;
  }
  return true;
}
static void bleStop() {
  if (s_scan) { s_scan->stop(); s_scan->clearResults(); s_scan = nullptr; }
  NimBLEDevice::deinit(false); // НЕ true — урок v2.0.5
}

static void bleInit() {
  bleOk = true;
  snprintf(bleVerdict, sizeof bleVerdict, "OK");
  logf("[ble] init ok");
}

static const char* bleVendor(uint16_t cid) {
  switch (cid) {
    case 0x004C: return "Apple";
    case 0x0075: return "Samsung";
    case 0x06D9: return "Flipper";
    case 0x00E0: return "Google";
    default: return "";
  }
}

// BLE ANALYZER: счётчик adv/с + 5 устройств (имя/вендор, RSSI), key=стоп.
static void bleAnalyzer() {
  gfxHeader("BLE ANALYZER");
  if (!bleStart()) { gfxNote("scan FAIL"); bleOk = false; snprintf(bleVerdict, 8, "FAIL"); return; }
  gfxNote("passive scan key=stop");
  bleBeginBusy();
  uint32_t lastDraw = 0, lastAdv = 0;
  char vb[48];
  while (bleBusy && !bleStopRequested()) {
    if (millis() - lastDraw >= 500) {
      uint32_t rate = (s_bleAdv - lastAdv) * 2; // за 500 мс → пакетов/с
      lastAdv = s_bleAdv;
      snprintf(vb, sizeof vb, "dev=%d adv/s=%lu", s_bleN, rate);
      gfxHeader("BLE ANALYZER");
      gfxNote(vb);
      for (int i = 0; i < s_bleN && i < 5; i++) {
        tft.setTextFont(1);
        tft.setTextColor(TFT_WHITE);
        tft.setCursor(0, gfxY);
        char nm[10];
        snprintf(nm, 10, "%s", s_ble[i].name[0] ? s_ble[i].name : bleVendor(s_ble[i].cid));
        tft.printf("%-9s%4d", nm, s_ble[i].rssi);
        gfxY += 10;
      }
      lastDraw = millis();
    }
    delay(20);
  }
  bleStop();
  bleEndBusy();
  logf("[ble] adv=%lu devs=%d", s_bleAdv, s_bleN);
  for (int i = 0; i < s_bleN; i++)
    logf("  %012llX cid=%04X rssi=%d '%s'", s_ble[i].addr, s_ble[i].cid, s_ble[i].rssi, s_ble[i].name);
}

// BLE SNIFF FINDMY:Unique-счёт Apple-разметки (0x004C) — наблюдение FindMy/AirTag.
static void bleFindMySniff() {
  gfxHeader("BLE FINDMY SNIFF");
  if (!bleStart()) { gfxNote("scan FAIL"); bleOk = false; snprintf(bleVerdict, 8, "FAIL"); return; }
  gfxNote("Apple 0x004C key=stop");
  bleBeginBusy();
  uint32_t apple = 0, lastApple = 0, lastDraw = 0;
  while (bleBusy && !bleStopRequested()) {
    for (int i = 0; i < s_bleN; i++)
      if (s_ble[i].cid == 0x004C && !s_ble[i].counted) { s_ble[i].counted = 1; apple++; }
    if (millis() - lastDraw >= 500) {
      tft.setTextFont(1); tft.setTextColor(TFT_YELLOW);
      tft.setCursor(0, 64);
      tft.printf("dev=%d apple=%lu d=%lu", s_bleN, apple, apple - lastApple);
      lastApple = apple;
      lastDraw = millis();
    }
    delay(20);
  }
  bleStop();
  bleEndBusy();
  logf("[findmy] apple=%lu adv=%lu", apple, s_bleAdv);
}
