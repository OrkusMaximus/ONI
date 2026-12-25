// NRF24 block: colony radio on HSPI (shared with SD, own CSN).
// Pins per board map (Пины.txt / Sporangium): CE=21, CSN=27, HSPI SCK=14 MOSI=13 MISO=17.
// Colony transport (Sporangium): TX "00001", RX "00002", channel 80, 1 Mbps.
// NOTE: nRF24 is a GFSK packet radio. It detects nRF24-protocol traffic on open
// pipes; it does NOT decode WiFi and has no raw RSSI/energy register, so it is a
// colony/device sniffer, not a WiFi router finder (use WIFI/SCAN for routers).
#pragma once
#include <RF24.h>
#include <SPI.h>
#include "core.h"
#include "b_bus.h"
#include "b_gfx.h"

#ifndef NRF24_CE
#define NRF24_CE  21
#endif
#ifndef NRF24_CSN
#define NRF24_CSN 27
#endif

#define NRF_COLONY_CH 80
#define NRF_ADDR_A "00001"
#define NRF_ADDR_B "00002"

static RF24 nrf(NRF24_CE, NRF24_CSN);
static bool nrfOk = false;
static char nrfVerdict[8] = "--";

static bool nrfReady() { return nrfOk; }

// Raw register read. Caller must hold bus 'S'.
static uint8_t nrfReadReg(uint8_t reg) {
  hspi.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));
  digitalWrite(NRF24_CSN, LOW);
  uint8_t v = hspi.transfer(reg & 0x7F);   // R_REGISTER
  v = hspi.transfer(0xFF);
  digitalWrite(NRF24_CSN, HIGH);
  hspi.endTransaction();
  return v;
}

static void nrfInit() {
  if (!busTake('S')) {
    nrfOk = false;
    snprintf(nrfVerdict, sizeof nrfVerdict, "BUS");
    logf("[nrf] init: bus busy (%c)", busOwner);
    return;
  }
  nrfOk = nrf.begin(&hspi, NRF24_CE, NRF24_CSN);
  int pv = -1;
  if (nrfOk) {
    nrf.setPALevel(RF24_PA_MAX);
    nrf.setDataRate(RF24_1MBPS);
    nrf.setAutoAck(false);
    nrf.setCRCLength(RF24_CRC_DISABLED);
    nrf.setChannel(NRF_COLONY_CH);
    nrf.stopListening();
    pv = nrf.isPVariant() ? 1 : 0;
  }
  busGive('S');
  snprintf(nrfVerdict, sizeof nrfVerdict, nrfOk ? "OK" : "FAIL");
  logf("[nrf] init ready=%d p=%d verdict=%s", nrfOk, pv, nrfVerdict);
}

// Headless variant for serial command "nrf": diagnostics only, no UI.
static void nrfSelftestBoot() {
  if (!busTake('S')) { logf("[nrf] boot: bus busy (%c)", busOwner); return; }
  // Direct SPI probe of REGISTER 0x00 (CONFIG), bypassing the RF24 driver.
  // 0xFF = MISO stuck high / no power; 0x00 = MISO stuck low; 0x0C/0x0E/0x3F = chip alive.
  hspi.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));
  digitalWrite(NRF24_CSN, LOW);
  hspi.transfer(0x00);            // R_REGISTER 0x00
  uint8_t raw = hspi.transfer(0xFF);
  digitalWrite(NRF24_CSN, HIGH);
  hspi.endTransaction();
  logf("[nrf] probe CONFIG=0x%02X (0xFF=no power/MISO high, 0x00=MISO low)", raw);

  bool ok = nrf.begin(&hspi, NRF24_CE, NRF24_CSN);
  uint8_t cfg = 0xFF, st = 0xFF;
  int pv = -1;
  bool rw = false;
  if (ok) {
    cfg = nrfReadReg(0x00);
    st  = nrfReadReg(0x07);
    pv  = nrf.isPVariant() ? 1 : -1;
    uint8_t s = nrf.getChannel();
    nrf.setChannel(42);
    rw = (nrf.getChannel() == 42);
    nrf.setChannel(s);
    nrf.setPALevel(RF24_PA_MAX);
    nrf.setDataRate(RF24_1MBPS);
    nrf.setChannel(NRF_COLONY_CH);
    nrf.stopListening();
  }
  busGive('S');
  nrfOk = ok;
  snprintf(nrfVerdict, sizeof nrfVerdict, ok ? "OK" : "FAIL");
  logf("[nrf] boot ready=%d p=%d CONFIG=0x%02X STATUS=0x%02X rw=%d %s",
       ok, pv, cfg, st, rw, ok ? "(0xFF=MISO stuck/no power, 0x00=stuck low)" : "");
}

static void nrfSelftest() {
  gfxHeader("TEST NRF24");
  if (!busTake('S')) {
    gfxRow(false, "0 bus busy (%c)", busOwner);
    snprintf(nrfVerdict, sizeof nrfVerdict, "BUS");
    logf("[nrf] selftest: bus busy");
    return;
  }
  if (!nrfOk) nrfOk = nrf.begin(&hspi, NRF24_CE, NRF24_CSN);
  gfxRow(nrfOk, "1 radio begin %s", nrfOk ? "ok" : "FAIL");
  if (!nrfOk) {
    gfxNote("  no chip: check CS27/CE21/VCC");
    snprintf(nrfVerdict, sizeof nrfVerdict, "FAIL");
    busGive('S');
    logf("[nrf] selftest FAIL (no chip)");
    return;
  }
  gfxRow(true, "2 p-variant=%d", nrf.isPVariant() ? 1 : 0);

  uint8_t cfg = nrfReadReg(0x00), st = nrfReadReg(0x07);
  gfxRow(cfg == 0x0C || cfg == 0x0E || cfg == 0x3F,
         "3 CONFIG=0x%02X STATUS=0x%02X", cfg, st);
  if (cfg == 0xFF) gfxNote("  0xFF: MISO stuck / no power");
  if (cfg == 0x00) gfxNote("  0x00: MISO stuck low");

  uint8_t save = nrf.getChannel();
  nrf.setChannel(42);
  bool rw = (nrf.getChannel() == 42);
  nrf.setChannel(save);
  gfxRow(rw, "4 spi reg R/W %s", rw ? "PASS" : "FAIL");

  nrf.stopListening();
  nrf.setAutoAck(false);
  nrf.setRetries(0, 0);
  nrf.setCRCLength(RF24_CRC_DISABLED);
  nrf.setPayloadSize(16);
  nrf.openWritingPipe((const uint8_t*)NRF_ADDR_B);
  uint8_t pat[16];
  memset(pat, 0xA5, sizeof pat);
  bool tx = nrf.write(pat, sizeof pat);
  gfxRow(tx, "5 tx path %s", tx ? "PASS" : "FAIL");

  // Best-effort loopback. Solo boards usually miss their own frame; a nearby
  // colony peer makes it pass. Informational only - not part of the verdict.
  nrf.powerUp();
  nrf.stopListening();
  nrf.setDataRate(RF24_1MBPS);
  nrf.enableDynamicPayloads();
  nrf.setAddressWidth(5);
  nrf.openWritingPipe((const uint8_t*)NRF_ADDR_A);
  nrf.openReadingPipe(1, (const uint8_t*)NRF_ADDR_A);
  nrf.setChannel(2);
  uint8_t outp[32];
  for (int i = 0; i < 32; i++) outp[i] = (uint8_t)(i + 1);
  uint32_t t0 = millis();
  bool lb = false;
  if (nrf.write(outp, 32)) {
    nrf.startListening();
    uint32_t dl = millis() + 400;
    while (millis() < dl) {
      if (nrf.available()) {
        uint8_t inb[32];
        nrf.read(inb, 32);
        nrf.stopListening();
        lb = memcmp(inb, outp, 32) == 0;
        break;
      }
    }
  }
  gfxNote(lb ? "  loopback PASS" : "  loopback: needs peer");

  nrf.disableDynamicPayloads();
  nrf.setChannel(NRF_COLONY_CH);
  nrf.stopListening();
  busGive('S');
  bool pass = nrfOk && rw && tx;
  snprintf(nrfVerdict, sizeof nrfVerdict, pass ? "OK" : "FAIL");
  logf("[nrf] selftest %s cfg=0x%02X st=0x%02X rw=%d tx=%d lb=%d",
       pass ? "OK" : "FAIL", cfg, st, rw, tx, lb);
}

// Configure radio for passive colony sniffing. Caller holds bus 'S'.
// CRC left at default (16-bit): reliable dynamic payload size + noise filter.
static void nrfRxColony() {
  nrf.stopListening();
  nrf.setAutoAck(false);
  nrf.setRetries(0, 0);
  nrf.enableDynamicPayloads();
  nrf.setAddressWidth(5);
  nrf.openReadingPipe(1, (const uint8_t*)NRF_ADDR_A);
  nrf.openReadingPipe(2, (const uint8_t*)NRF_ADDR_B);
}

// Live sniff on colony pipes. Encoder turns change channel, long-press exits.
static void nrfSniff() {
  gfxHeader("NRF24 SNIFF");
  if (!nrfReady()) { gfxRowAt(24, MAEL_RED, "NRF24 FAIL"); gfxHint("click=back"); return; }
  if (!busTake('S')) { gfxRowAt(24, MAEL_RED, "bus busy"); gfxHint("click=back"); return; }

  nrfRxColony();
  int ch = NRF_COLONY_CH;
  nrf.setChannel(ch);
  nrf.startListening();

  uint32_t count = 0;
  gfxRowAt(20, MAEL_INDIGO,  "ch=%d colony", ch);
  gfxRowAt(30, MAEL_TEXT,    "pkt=0");
  gfxRowAt(40, MAEL_INDIGO,  "                ");
  gfxHint("turn=ch  long=exit");

  wfBeginBusy();
  uint8_t buf[33];
  while (wfBusy && !wfStopRequested()) {
    int d = enc.ticks();
    if (d) {
      ch = ((ch + d) % 126 + 126) % 126;
      nrf.setChannel(ch);
      gfxRowAt(20, MAEL_INDIGO, "ch=%-3d colony", ch);
    }
    if (nrf.available()) {
      int len = nrf.getDynamicPayloadSize();
      if (len >= 1) {
        nrf.read(buf, len);
        count++;
        char hx[33];
        int o = 0;
        for (int i = 0; i < len && o < 31; i++) o += snprintf(hx + o, sizeof hx - o, "%02X", buf[i]);
        hx[o] = 0;
        gfxRowAt(30, MAEL_INDIGO2, "pkt=%-6lu", (unsigned long)count);
        gfxRowAt(40, MAEL_TEXT,    "%.31s", hx);
        logf("[nrf] sniff ch=%d len=%d %s", ch, len, hx);
      }
    }
    delay(2);
  }
  nrf.stopListening();
  nrf.disableDynamicPayloads();
  nrf.setChannel(NRF_COLONY_CH);
  wfEndBusy();
  busGive('S');

  gfxClearScreen();
  gfxHeader("NRF24 SNIFF");
  gfxRowAt(24, count ? MAEL_INDIGO2 : MAEL_INDIGO, "packets: %lu", (unsigned long)count);
  gfxHint("click=back");
  logf("[nrf] sniff done packets=%lu", (unsigned long)count);
}

// Headless sniff for serial "nrfsniff": count colony packets for ~5 s, log them.
static void nrfSniffBoot(uint32_t ms) {
  if (!busTake('S')) { logf("[nrf] boot sniff: bus busy"); return; }
  if (!nrfOk) nrfOk = nrf.begin(&hspi, NRF24_CE, NRF24_CSN);
  if (!nrfOk) { logf("[nrf] boot sniff: no chip"); busGive('S'); return; }
  nrfRxColony();
  nrf.setChannel(NRF_COLONY_CH);
  nrf.startListening();
  uint32_t count = 0;
  uint8_t buf[33];
  uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    if (nrf.available()) {
      int len = nrf.getDynamicPayloadSize();
      if (len >= 1) {
        nrf.read(buf, len);
        count++;
        char hx[33];
        int o = 0;
        for (int i = 0; i < len && o < 31; i++) o += snprintf(hx + o, sizeof hx - o, "%02X", buf[i]);
        hx[o] = 0;
        logf("[nrf] boot sniff pkt=%lu len=%d %s", (unsigned long)count, len, hx);
      }
    }
    delay(2);
  }
  nrf.stopListening();
  nrf.disableDynamicPayloads();
  nrf.setChannel(NRF_COLONY_CH);
  busGive('S');
  logf("[nrf] boot sniff done packets=%lu in %lums", (unsigned long)count, (unsigned long)ms);
}

// Channel sweep 0..125: count colony-pipe packets per channel (activity map).
static void nrfScan() {
  gfxHeader("NRF24 SCAN");
  if (!nrfReady()) { gfxRowAt(24, MAEL_RED, "NRF24 FAIL"); gfxHint("click=back"); return; }
  if (!busTake('S')) { gfxRowAt(24, MAEL_RED, "bus busy"); gfxHint("click=back"); return; }

  nrfRxColony();
  uint16_t activeCh[126];
  uint8_t activeN = 0;
  uint32_t total = 0;
  uint8_t buf[33];

  gfxHint("long=stop");
  wfBeginBusy();
  for (int ch = 0; ch <= 125 && wfBusy && !wfStopRequested(); ch++) {
    nrf.setChannel(ch);
    nrf.startListening();
    uint32_t c = 0;
    uint32_t t0 = millis();
    while (millis() - t0 < 12) {
      if (nrf.available()) {
        int len = nrf.getDynamicPayloadSize();
        if (len >= 1) { nrf.read(buf, len); c++; }
      }
    }
    nrf.stopListening();
    while (nrf.available()) { uint8_t b[33]; nrf.read(b, 32); }  // drain
    if (c) {
      total += c;
      if (activeN < 126) activeCh[activeN++] = (uint16_t)ch;
    }
    if ((ch & 7) == 0) gfxRowAt(24, MAEL_INDIGO, "ch=%3d pkt=%lu", ch, (unsigned long)total);
  }
  wfEndBusy();
  nrf.setChannel(NRF_COLONY_CH);
  busGive('S');

  gfxClearScreen();
  gfxHeader("NRF24 SCAN");
  if (activeN == 0) {
    gfxRowAt(24, MAEL_INDIGO, "no nRF24 activity");
    gfxRowAt(34, MAEL_INDIGO, "colony pipes only");
  } else {
    gfxRowAt(24, MAEL_INDIGO2, "active ch: %u  pkt=%lu", activeN, (unsigned long)total);
    char line[24];
    int o = 0;
    for (int i = 0; i < activeN && o < 20; i++)
      o += snprintf(line + o, sizeof line - o, "%d ", activeCh[i]);
    gfxRowAt(34, MAEL_TEXT, "%-20s", line);
  }
  gfxHint("click=back");
  logf("[nrf] scan active=%u total=%lu", activeN, (unsigned long)total);
}