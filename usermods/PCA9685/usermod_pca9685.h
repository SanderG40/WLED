#pragma once

#include "wled.h"
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

class PCA9685Usermod : public Usermod {
  private:
    Adafruit_PWMServoDriver pwm = Adafruit_PWMServoDriver(0x40);
    bool initDone = false;
    unsigned long lastUpdate = 0;

    // Hulpfunctie om 0-255 inclusief hoofdhelderheid om te rekenen naar 12-bit (0-4095)
    uint16_t toPWM(uint8_t colorVal, uint8_t bri) {
      if (bri == 0 || colorVal == 0) return 0;
      uint32_t scaled = ((uint32_t)colorVal * bri) / 255;
      return map(scaled, 0, 255, 0, 4095);
    }

  public:
    void setup() {
      if (i2c_sda < 0 || i2c_scl < 0) return;

      Wire.begin(i2c_sda, i2c_scl);
      if (pwm.begin()) {
        pwm.setPWMFreq(1000); // 1000 Hz voor vloeiend dimmen
        initDone = true;
      }
    }

    void loop() {
      if (!initDone) return;
      if (millis() - lastUpdate < 20) return; // 50 Hz updatefrequentie
      lastUpdate = millis();

      uint8_t bri = strip.getBrightness();
      uint16_t totalLeds = strip.getLengthTotal();

      // Loop door de eerste 4 virtuele LEDs (gebruikt kanalen 0 t/m 11)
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

        pwm.setPWM(baseCh + 0, 0, pwmR); // Rood
        pwm.setPWM(baseCh + 1, 0, pwmG); // Groen
        pwm.setPWM(baseCh + 2, 0, pwmB); // Blauw
      }
    }

    uint16_t getId() {
      return USERMOD_ID_EXAMPLE;
    }
};
