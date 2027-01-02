#pragma once

#include "wled.h"
#include <Wire.h>

// PCA9685 usermod: LED 0..3 van WLED -> 4 RGB-uitgangen (kanaal 3, 7, 11, 15 blijven uit)
class PCA9685Usermod : public Usermod {
  private:
    static constexpr uint8_t  ADDR       = 0x40;
    static constexpr uint8_t  PRESCALE   = 0x05;  // ~1000 Hz PWM
    static constexpr uint16_t MAX_PWM    = 3200;  // max 4095; 3200 = ~78%
    static constexpr uint16_t UPDATE_MS  = 30;
    static constexpr uint16_t CHECK_MS   = 1000;  // controle of de chip nog goed staat

    bool initDone = false;
    bool forceWrite = true;
    unsigned long lastUpdate = 0;
    unsigned long lastCheck = 0;
    uint16_t lastPwm[16] = {0};
    uint16_t errors = 0;  // aantal storingen sinds opstarten

    bool writeReg(uint8_t reg, uint8_t val) {
      Wire.beginTransmission(ADDR);
      Wire.write(reg);
      Wire.write(val);
      return Wire.endTransmission() == 0;
    }

    bool readReg(uint8_t reg, uint8_t &val) {
      Wire.beginTransmission(ADDR);
      Wire.write(reg);
      if (Wire.endTransmission() != 0) return false;
      if (Wire.requestFrom(ADDR, (uint8_t)1) != 1) return false;
      val = Wire.read();
      return true;
    }

    // Na een spanningsdip reset de PCA9685 naar slaapstand, maar hij blijft wel
    // op I2C antwoorden. Daarom de registers teruglezen.
    bool chipOk() {
      uint8_t mode = 0, pre = 0;
      if (!readReg(0x00, mode) || !readReg(0xFE, pre)) return false;
      return (mode & 0x30) == 0x20 && pre == PRESCALE;  // wakker + auto-increment
    }

    uint16_t toPWM(uint8_t colorVal, uint8_t bri) {
      return ((uint32_t)colorVal * bri * MAX_PWM) / 65025UL;
    }

    void writeChannelBytes(uint8_t ch, uint16_t val) {
      // Gespreide starttijd: niet alle MOSFETs tegelijk aan (minder stroompiek)
      uint16_t on  = ch * 256;
      uint16_t off = (on + val) & 0x0FFF;
      if (val == 0) { on = 0; off = 0x1000; }  // "full off"-bit
      Wire.write(on & 0xFF);
      Wire.write(on >> 8);
      Wire.write(off & 0xFF);
      Wire.write(off >> 8);
    }

    bool initPCA() {
      #ifdef ARDUINO_ARCH_ESP8266
      Wire.status();  // maakt een vastgelopen SDA-lijn weer vrij
      #endif
      if (!writeReg(0x00, 0x10)) return false;      // slaapstand
      if (!writeReg(0xFE, PRESCALE)) return false;
      if (!writeReg(0x00, 0x20)) return false;      // wakker + auto-increment
      delayMicroseconds(600);
      if (!writeReg(0x01, 0x04)) return false;      // totem-pole uitgangen
      forceWrite = true;
      initDone = true;
      return true;
    }

    void fail() {
      initDone = false;
      if (errors < 0xFFFF) errors++;
    }

  public:
    void setup() override {
      #ifdef ARDUINO_ARCH_ESP8266
      noWifiSleep = true;  // WLED past dit toe bij het verbinden
      #endif
      if (i2c_sda < 0 || i2c_scl < 0) return;

      Wire.begin(i2c_sda, i2c_scl);
      Wire.setClock(100000);
      if (!initPCA()) errors++;
    }

    void loop() override {
      if (i2c_sda < 0 || i2c_scl < 0) return;
      unsigned long now = millis();
      if (now - lastUpdate < UPDATE_MS) return;
      lastUpdate = now;

      if (!initDone) {
        if (now - lastCheck < CHECK_MS) return;  // niet blijven hameren op een dode bus
        lastCheck = now;
        if (!initPCA()) return;
      } else if (now - lastCheck >= CHECK_MS) {
        lastCheck = now;
        if (!chipOk()) { fail(); return; }
        forceWrite = true;  // elke seconde alles opnieuw sturen
      }

      uint8_t bri = strip.getBrightness();
      uint16_t totalLeds = strip.getLengthTotal();
      bool changed = forceWrite;

      for (uint8_t led = 0; led < 4; led++) {
        uint32_t color = (led < totalLeds) ? strip.getPixelColor(led) : 0;
        uint16_t pwm[3] = { toPWM(R(color), bri), toPWM(G(color), bri), toPWM(B(color), bri) };
        for (uint8_t c = 0; c < 3; c++) {
          if (pwm[c] != lastPwm[led * 4 + c]) {
            lastPwm[led * 4 + c] = pwm[c];
            changed = true;
          }
        }
      }

      if (!changed) return;

      Wire.beginTransmission(ADDR);
      Wire.write(0x06);
      for (uint8_t ch = 0; ch < 16; ch++) writeChannelBytes(ch, lastPwm[ch]);
      if (Wire.endTransmission() != 0) { fail(); return; }
      forceWrite = false;
    }

    void addToJsonInfo(JsonObject& root) override {
      JsonObject user = root["u"];
      if (user.isNull()) user = root.createNestedObject("u");
      JsonArray info = user.createNestedArray("PCA9685");
      char buf[32];
      snprintf(buf, sizeof(buf), "%s, storingen: %u", initDone ? "OK" : "Niet gevonden", errors);
      info.add(buf);
    }

    uint16_t getId() override {
      return 99;
    }
};
