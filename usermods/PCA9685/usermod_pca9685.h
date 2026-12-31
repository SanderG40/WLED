#pragma once

#include "wled.h"
#include <Wire.h>

class PCA9685Usermod : public Usermod {
  private:
    bool initDone = false;
    bool firstRun = true;
    unsigned long lastUpdate = 0;
    uint16_t lastPwm[12] = {0};

    bool writeReg(uint8_t reg, uint8_t val) {
      Wire.beginTransmission(0x40);
      Wire.write(reg);
      Wire.write(val);
      return (Wire.endTransmission() == 0);
    }

    uint16_t toPWM(uint8_t colorVal, uint8_t bri) {
      if (bri == 0 || colorVal == 0) return 0;
      uint32_t scaled = ((uint32_t)colorVal * bri) / 255;
      if (scaled >= 255) return 4096;
      return (scaled * 4095) / 255;
    }

    void writeChannelBytes(uint16_t val) {
      if (val == 0) {
        Wire.write(0x00);
        Wire.write(0x00);
        Wire.write(0x00);
        Wire.write(0x10);
      } else if (val >= 4096) {
        Wire.write(0x00);
        Wire.write(0x10);
        Wire.write(0x00);
        Wire.write(0x00);
      } else {
        Wire.write(0x00);
        Wire.write(0x00);
        Wire.write(val & 0xFF);
        Wire.write((val >> 8) & 0x0F);
      }
    }

  public:
    void setup() override {
      #ifdef ARDUINO_ARCH_ESP8266
      WiFi.setSleepMode(WIFI_NONE_SLEEP);
      #endif
      if (i2c_sda < 0 || i2c_scl < 0) return;

      Wire.begin(i2c_sda, i2c_scl);
      Wire.setClock(100000);

      if (!writeReg(0x00, 0x10)) return;
      if (!writeReg(0xFE, 0x05)) return;
      if (!writeReg(0x00, 0x20)) return;
      delayMicroseconds(600);
      writeReg(0x01, 0x04);
      initDone = true;
      firstRun = true;
    }

    void loop() override {
      if (!initDone) return;
      if (millis() - lastUpdate < 60) return;
      lastUpdate = millis();

      uint8_t bri = strip.getBrightness();
      uint16_t totalLeds = strip.getLengthTotal();
      bool changed = firstRun;

      for (uint8_t led = 0; led < 4; led++) {
        uint8_t baseCh = led * 3; // Aaneengesloten kanalen: 0-2, 3-5, 6-8, 9-11
        uint16_t r = 0, g = 0, b = 0;

        if (bri > 0 && led < totalLeds) {
          uint32_t color = strip.getPixelColor(led);
          r = toPWM((color >> 16) & 0xFF, bri);
          g = toPWM((color >> 8) & 0xFF, bri);
          b = toPWM(color & 0xFF, bri);
        }

        // Pinvolgorde op jouw RGB-leds: Rood (0), Blauw (1), Groen (2)
        if (r != lastPwm[baseCh + 0] || b != lastPwm[baseCh + 1] || g != lastPwm[baseCh + 2]) {
          lastPwm[baseCh + 0] = r;
          lastPwm[baseCh + 1] = b;
          lastPwm[baseCh + 2] = g;
          changed = true;
        }
      }

      if (!changed) return;
      firstRun = false;

      Wire.beginTransmission(0x40);
      Wire.write(0x06);
      for (uint8_t ch = 0; ch < 6; ch++) {
        writeChannelBytes(lastPwm[ch]);
      }
      if (Wire.endTransmission() != 0) { initDone = false; return; }

      yield();

      Wire.beginTransmission(0x40);
      Wire.write(0x06 + 24);
      for (uint8_t ch = 6; ch < 12; ch++) {
        writeChannelBytes(lastPwm[ch]);
      }
      if (Wire.endTransmission() != 0) { initDone = false; }
    }

    uint16_t getId() override {
      return 99;
    }
};
