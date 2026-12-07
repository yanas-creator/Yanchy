#include <Wire.h>
#include <Arduino.h>

#define PCF8563_ADDR 0x51
#define RTC_INT_PIN 27

// Variable persistent across deep sleeps
RTC_DATA_ATTR int countdown = 10;

// === PCF8563 timer configuration ===
void setupPCF8563Timer10s() {
  // Disable the timer before configuring
  Wire.beginTransmission(PCF8563_ADDR);
  Wire.write(0x0E);
  Wire.write(0x00);
  Wire.endTransmission();

  // Set the timer value to 10 (10 ticks at 1 Hz = 10 s)
  Wire.beginTransmission(PCF8563_ADDR);
  Wire.write(0x0F);
  Wire.write(10);
  Wire.endTransmission();

  // TE=1, TIE=1, TD1:TD0=10 (1Hz)
  Wire.beginTransmission(PCF8563_ADDR);
  Wire.write(0x0E);
  Wire.write(0b10000010);
  Wire.endTransmission();

  // Clear the TF flag (bit 2 of Control_Status2)
  Wire.beginTransmission(PCF8563_ADDR);
  Wire.write(0x01);
  Wire.endTransmission(false);
  Wire.requestFrom(PCF8563_ADDR, 1);
  uint8_t status2 = Wire.read() & ~0x04;
  Wire.beginTransmission(PCF8563_ADDR);
  Wire.write(0x01);
  Wire.write(status2);
  Wire.endTransmission();
}

void setup() {
  Serial.begin(115200);
  delay(200);

  Wire.begin();
  pinMode(RTC_INT_PIN, INPUT);

  Serial.println();
  Serial.println("=== PCF8563 TIMER COUNTDOWN TEST ===");

  // Check the wake-up cause
  esp_sleep_wakeup_cause_t reason = esp_sleep_get_wakeup_cause();
  if (reason == ESP_SLEEP_WAKEUP_EXT0) {
    Serial.println("⏰ Wakeup cause: RTC timer interrupt");
    countdown--;
  } else {
    Serial.println("🌙 First boot");
    countdown = 10;
  }

  Serial.printf("⏳ Countdown: %d\n", countdown);

  // If the countdown is done, reset it to 10 to start over
  if (countdown <= 0) {
    countdown = 10;
    Serial.println("🔁 Countdown reset to 10");
  }

  // Reconfigure the timer for 10 seconds
  setupPCF8563Timer10s();

  // Enable wake-up via PCF8563 INT (LOW active)
  esp_sleep_enable_ext0_wakeup((gpio_num_t)RTC_INT_PIN, 0);

  Serial.println("💤 Sleeping for 10 seconds...");
  Serial.flush();
  esp_deep_sleep_start();
}

void loop() {
  // never called
}
