#include "wled.h"
#include <Wire.h>

class PCA9685Usermod : public Usermod {
  private:
    const uint8_t addr = 0x40;
    bool initDone = false;
    unsigned long lastUpdate = 0;

    void writeReg(uint8_t reg, uint8_t val) {
      Wire.beginTransmission(addr);
      Wire.write(reg);
      Wire.write(val);
      Wire.endTransmission();
    }

    void setChannelPWM(uint8_t ch, uint16_t val) {
      if (val > 4095) val = 4095;
      Wire.beginTransmission(addr);
      Wire.write(0x06 + 4 * ch);
      Wire.write(0);
      Wire.write(0);
      Wire.write(val & 0xFF);
      Wire.write((val >> 8) & 0xFF);
      Wire.endTransmission();
    }

    uint16_t toPWM(uint8_t colorVal, uint8_t bri) {
      if (bri == 0 || colorVal == 0) return 0;
      uint32_t scaled = ((uint32_t)colorVal * bri) / 255;
      return map(scaled, 0, 255, 0, 4095);
    }

  public:
    void setup() {
      if (i2c_sda < 0 || i2c_scl < 0) return;

      Wire.begin(i2c_sda, i2c_scl);
      Wire.beginTransmission(addr);
      if (Wire.endTransmission() != 0) return;

      // Zet PCA9685 in slaapstand om 1000 Hz PWM-frequentie in te stellen
      writeReg(0x00, 0x10);
      writeReg(0xFE, 0x05); // ~1000 Hz prescale (25MHz / (4096 * 1000) - 1)
      writeReg(0x00, 0x20); // Wakker maken met Auto-Increment aan
      delay(5);
      initDone = true;
    }

    void loop() {
      if (!initDone) return;
      if (millis() - lastUpdate < 20) return;
      lastUpdate = millis();

      uint8_t bri = strip.getBrightness();
      uint16_t totalLeds = strip.getLengthTotal();

      for (uint8_t led = 0; led < 4; led++) {
        uint8_t baseCh = led * 3;
        uint16_t pwmR = 0, pwmG = 0, pwmB = 0;

        if (bri > 0 && led < totalLeds) {
          uint32_t color = strip.getPixelColor(led);
          uint8_t r = (color >> 16) & 0xFF;
          uint8_t g = (color >> 8) & 0xFF;
          uint8_t b = color & 0xFF;

          pwmR = toPWM(r, bri);
          pwmG = toPWM(g, bri);
          pwmB = toPWM(b, bri);
        }

        setChannelPWM(baseCh + 0, pwmR);
        setChannelPWM(baseCh + 1, pwmG);
        setChannelPWM(baseCh + 2, pwmB);
      }
    }

    uint16_t getId() {
      return USERMOD_ID_EXAMPLE;
    }
};

static PCA9685Usermod instance;
REGISTER_USERMOD(instance);
