// BLE block: passive BLE analyzer (NimBLE 2.6.0 sniffer).
// IMPORTANT: do not call NimBLEDevice::deinit(true) from WiFi scan path
// BT unload breaks coexistence. Use deinit(false) here.
// API NimBLE 2.6.0: setScanCallbacks(NimBLEScanCallbacks*, duplicates),
// address via operator uint64_t, clearResults().
// Classify by manufacturer company ID: 0x004C Apple (FindMy/AirTag),
// 0x0075 Samsung, 0x06D9 Flipper, 0x00E0 Google. Full list in serial.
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

// Block busy status (own flag, not wf): encoder button = stop.
static bool bleBusy = false;
static bool bleStopRequested() { int ev = enc.poll(); enc.ticks(); return ev == 2; }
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

// NimBLE 2.6.0: receiver via NimBLEScanCallbacks subclass.
class BleScanCb : public NimBLEScanCallbacks {
 public:
  void onResult(const NimBLEAdvertisedDevice* dev) override { bleTrack(dev); }
};
static BleScanCb s_bleCb;

static bool bleStart() {
  NimBLEDevice::init("oni");
  s_scan = NimBLEDevice::getScan();
  s_scan->setActiveScan(false); // passive: no response, quieter on air
  s_scan->setScanCallbacks(&s_bleCb, true); // duplicates: count every frame
  if (!s_scan->start(0, false)) { // 0 = infinite
    s_scan->clearResults();
    return false;
  }
  return true;
}
static void bleStop() {
  if (s_scan) { s_scan->stop(); s_scan->clearResults(); s_scan = nullptr; }
  NimBLEDevice::deinit(false); // NOT true - see v2.0.5 lesson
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

// BLE ANALYZER: zones - header+hint 0..16, big adv/s 24..56,
// dev= 58..68, 2 devices 68..88. Redraw rows,
// big - only on value change. Full list in serial.
static void bleAnalyzer() {
  gfxHeader("BLE ANALYZER");
  if (!bleStart()) { gfxNote("scan FAIL"); bleOk = false; snprintf(bleVerdict, 8, "FAIL"); return; }
  tft.setTextFont(1); tft.setTextColor(MAEL_INDIGO); tft.setCursor(0, 72);
  tft.print("passive scan  long=stop");
  bleBeginBusy();
  uint32_t lastDraw = 0, lastAdv = 0, shown = 0xFFFFFFFF;
  while (bleBusy && !bleStopRequested()) {
    if (millis() - lastDraw >= 500) {
      uint32_t rate = (s_bleAdv - lastAdv) * 2;
      lastAdv = s_bleAdv;
      if (rate != shown) { gfxBig(20, 2, MAEL_INDIGO2, "%lu adv/s", rate); shown = rate; }
      gfxRowAt(52, MAEL_INDIGO, "devices=%d", s_bleN);
      if (s_bleN > 0) {
        int i = s_bleN - 1;
        char nm[10];
        snprintf(nm, 10, "%s", s_ble[i].name[0] ? s_ble[i].name : bleVendor(s_ble[i].cid));
        gfxRowAt(62, MAEL_TEXT, "last: %-9s%4d", nm, s_ble[i].rssi);
      } else {
        gfxRowAt(62, MAEL_BG, " ");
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

static void bleFindMySniff() {
  gfxHeader("BLE FINDMY: Apple");
  if (!bleStart()) { gfxNote("scan FAIL"); bleOk = false; snprintf(bleVerdict, 8, "FAIL"); return; }
  tft.setTextFont(1); tft.setTextColor(MAEL_INDIGO); tft.setCursor(0, 72);
  tft.print("company 0x004C  long=stop");
  bleBeginBusy();
  uint32_t apple = 0, lastApple = 0, lastDraw = 0, shown = 0xFFFFFFFF;
  while (bleBusy && !bleStopRequested()) {
    for (int i = 0; i < s_bleN; i++)
      if (s_ble[i].cid == 0x004C && !s_ble[i].counted) { s_ble[i].counted = 1; apple++; }
    if (millis() - lastDraw >= 500) {
      if (apple != shown) { gfxBig(20, 2, MAEL_INDIGO2, "%lu apple", apple); shown = apple; }
      gfxRowAt(52, MAEL_INDIGO, "dev=%d  new/0.5s=%lu", s_bleN, apple - lastApple);
      lastApple = apple;
      lastDraw = millis();
    }
    delay(20);
  }
  bleStop();
  bleEndBusy();
  logf("[findmy] apple=%lu adv=%lu", apple, s_bleAdv);
}
