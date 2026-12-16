// Блок NRF24 (nRF24L01+PA/LNA, Si24R1-клон): CE=NRF24_CE(21), CSN=NRF24_CSN(22).
// Диагностика нижнего уровня: CONFIG=0x0C/STATUS=0x0E норм; 0xFF = MISO не
// драйвится (нет питания/обрыв CS/CE), 0x00 = MISO залип.
// Электрика: 1.9–3.6 В, кондёр 10–100 мкФ, SPI режим 0 <=10 МГц, PLL lock 130 мкс.
#pragma once
#include <RF24.h>
#include <SPI.h>
#include "core.h"
#include "b_gfx.h"

static RF24 nrf(NRF24_CE, NRF24_CSN);
static bool nrfOk = false;
static char nrfVerdict[8] = "--";

static bool nrfReady() { return nrfOk; }

static uint8_t nrfReadReg(uint8_t reg) {
  nrf.ce(false);
  SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
  digitalWrite(NRF24_CSN, LOW);
  SPI.transfer(reg & 0x7F);           // R_REGISTER
  uint8_t v = SPI.transfer(0xFF);
  digitalWrite(NRF24_CSN, HIGH);
  SPI.endTransaction();
  return v;
}

static void nrfInit() {
  nrf.begin();
  nrfOk = nrf.isChipConnected();
  snprintf(nrfVerdict, sizeof nrfVerdict, nrfOk ? "OK" : "FAIL");
  logf("[nrf] init ready=%d CONFIG=0x%02X STATUS=0x%02X",
       nrfOk, nrfReadReg(0x00), nrfReadReg(0x07));
}

static void nrfSelftest() {
  gfxHeader("TEST NRF24");
  // PROBE: MISO в покое (CSN высокий). 1 = подтянута (норма), 0 = залип в 0.
  digitalWrite(NRF24_CSN, HIGH);
  delayMicroseconds(10);
  int misoIdle = digitalRead(TFT_MISO);
  nrf.ce(false);
  digitalWrite(NRF24_CSN, LOW);
  delayMicroseconds(10);
  int misoCsLow = digitalRead(TFT_MISO);
  digitalWrite(NRF24_CSN, HIGH);
  gfxRow(misoIdle == 1, "0 MISO idle=%d CSNlo=%d", misoIdle, misoCsLow);
  gfxRow(nrf.isChipConnected(), "1 chip detect %s", nrf.isChipConnected() ? "PASS" : "FAIL");
  uint8_t cfg = nrfReadReg(0x00), st = nrfReadReg(0x07);
  bool ok = (cfg == 0x0C || cfg == 0x0E || cfg == 0x3F);
  gfxRow(ok, "2 CONFIG=0x%02X STATUS=0x%02X", cfg, st);
  if (cfg == 0xFF) gfxNote("  0xFF: no power/wire (CS22/CE21/VCC)");
  if (cfg == 0x00) gfxNote("  0x00: MISO stuck low");

  uint8_t save = nrf.getChannel();
  nrf.setChannel(42);
  bool rw = (nrf.getChannel() == 42);
  nrf.setChannel(save);
  gfxRow(rw, "3 spi reg R/W %s", rw ? "PASS" : "FAIL");

  nrf.stopListening();
  nrf.setAutoAck(false);
  nrf.setRetries(0, 0);
  nrf.setCRCLength(RF24_CRC_DISABLED);
  nrf.setPayloadSize(32);
  nrf.setPALevel(RF24_PA_MAX, true);  // LNA-бит для Si24R1 PA/LNA плат
  nrf.setDataRate(RF24_2MBPS);
  nrf.openWritingPipe(0xF0F0F0F0E1LL);
  uint8_t pat[32]; memset(pat, 0xA5, 32);
  bool tx = nrf.write(pat, 32);
  gfxRow(tx, "4 tx path (noack write) %s", tx ? "PASS" : "FAIL");

  // radio loopback: TX_ADDR == RX pipe, 1 Мбит, dyn payload
  nrf.powerUp();
  nrf.stopListening();
  nrf.setDataRate(RF24_1MBPS);
  nrf.setAddressWidth(5);
  nrf.setAutoAck(true);
  nrf.setRetries(3, 3);
  nrf.enableDynamicPayloads();
  nrf.openWritingPipe(0xF0F0F0F0E1LL);
  nrf.openReadingPipe(1, 0xF0F0F0F0E1LL);
  nrf.setChannel(2);
  uint8_t outp[32];
  for (int i = 0; i < 32; i++) outp[i] = i + 1;
  uint32_t t0 = millis();
  bool lb = false;
  if (nrf.write(outp, 32)) {
    nrf.startListening();
    uint32_t dl = millis() + 500;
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
  gfxRow(lb, "5 loopback %lums %s", millis() - t0, lb ? "PASS" : "FAIL");

  nrf.disableDynamicPayloads();
  nrf.setAutoAck(false);
  nrf.setDataRate(RF24_2MBPS);
  nrf.powerDown();
  bool pass = nrf.isChipConnected() && rw && tx;
  snprintf(nrfVerdict, sizeof nrfVerdict, pass ? "OK" : "FAIL");
}
