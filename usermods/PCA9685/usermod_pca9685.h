#pragma once

#include "wled.h"
#include <Wire.h>

class PCA9685Usermod : public Usermod {
  private:
    bool initDone = false;
    unsigned long lastUpdate = 0;
    uint16_t lastPwm[16];

    bool writeReg(uint8_t reg, uint8_t val) {
      Wire.beginTransmission(0x40);
      Wire.write(reg);
      Wire.write(val);
      return (Wire.endTransmission() == 0);
    }

    uint16_t toPWM(uint8_t colorVal, uint8_t bri) {
      if (bri == 0 || colorVal == 0) return 0;
      uint32_t scaled = ((uint32_t)colorVal * bri) / 255;
      return (scaled * 3200) / 255;
    }

    void writeChannelBytes(uint16_t val) {
      Wire.write(0x00);
      Wire.write(0x00);
      Wire.write(val & 0xFF);
      Wire.write((val >> 8) & 0x0F);
    }

    void initPCA() {
      if (!writeReg(0x00, 0x10)) return; // Slaapstand
      if (!writeReg(0xFE, 0x05)) return; // ~1000 Hz PWM
      if (!writeReg(0x00, 0x20)) return; // Wakker + Auto-Increment
      delayMicroseconds(600);
      if (!writeReg(0x01, 0x0C)) return; // Totem-pole + OUTCHG (alle kanalen tegelijk updaten bij STOP)
      memset(lastPwm, 0xFF, sizeof(lastPwm)); // Forceert altijd een volledige verversing na herstel
      initDone = true;
    }

  public:
    void setup() override {
      #ifdef ARDUINO_ARCH_ESP8266
      WiFi.setSleepMode(WIFI_NONE_SLEEP);
      #endif
      if (i2c_sda < 0 || i2c_scl < 0) return;

      Wire.begin(i2c_sda, i2c_scl);
      Wire.setClock(100000);
      initPCA();
    }

    void loop() override {
      if (i2c_sda < 0 || i2c_scl < 0) return;
      if (millis() - lastUpdate < 80) return;
      lastUpdate = millis();

      if (!initDone) {
        Wire.begin(i2c_sda, i2c_scl);
        Wire.setClock(100000);
        initPCA();
        if (!initDone) return;
      }

      uint8_t bri = strip.getBrightness();
      uint16_t totalLeds = strip.getLengthTotal();
      bool changed = false;

      for (uint8_t led = 0; led < 4; led++) {
        uint8_t baseCh = led * 4;
        uint16_t r = 0, g = 0, b = 0;

        if (bri > 0 && led < totalLeds) {
          uint32_t color = strip.getPixelColor(led);
          r = toPWM((color >> 16) & 0xFF, bri);
          g = toPWM((color >> 8) & 0xFF, bri);
          b = toPWM(color & 0xFF, bri);
        }

        // Volgorde: Rood (+0), Groen (+1), Blauw (+2), Leeg (+3)
        if (r != lastPwm[baseCh + 0] || g != lastPwm[baseCh + 1] || b != lastPwm[baseCh + 2] || lastPwm[baseCh + 3] != 0) {
          lastPwm[baseCh + 0] = r;
          lastPwm[baseCh + 1] = g;
          lastPwm[baseCh + 2] = b;
          lastPwm[baseCh + 3] = 0;
          changed = true;
        }
      }

      if (!changed) return;

      Wire.beginTransmission(0x40);
      Wire.write(0x06);
      for (uint8_t ch = 0; ch < 16; ch++) {
        writeChannelBytes(lastPwm[ch]);
      }
      if (Wire.endTransmission() != 0) {
        initDone = false;
      }
    }

    uint16_t getId() override {
      return 99;
    }
};
