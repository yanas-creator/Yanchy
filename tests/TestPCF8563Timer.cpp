#include <Wire.h>
#include <Arduino.h>

#define PCF8563_ADDR 0x51
#define RTC_INT_PIN 27

// Variable persistante entre les deep sleep
RTC_DATA_ATTR int countdown = 10;

// === Configuration du timer du PCF8563 ===
void setupPCF8563Timer10s() {
  // Désactiver le timer avant configuration
  Wire.beginTransmission(PCF8563_ADDR);
  Wire.write(0x0E);
  Wire.write(0x00);
  Wire.endTransmission();

  // Régler la valeur du timer sur 10 (10 ticks à 1 Hz = 10 s)
  Wire.beginTransmission(PCF8563_ADDR);
  Wire.write(0x0F);
  Wire.write(10);
  Wire.endTransmission();

  // TE=1, TIE=1, TD1:TD0=10 (1Hz)
  Wire.beginTransmission(PCF8563_ADDR);
  Wire.write(0x0E);
  Wire.write(0b10000010);
  Wire.endTransmission();

  // Effacer le flag TF (bit 2 de Control_Status2)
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

  // Vérifier la cause du réveil
  esp_sleep_wakeup_cause_t reason = esp_sleep_get_wakeup_cause();
  if (reason == ESP_SLEEP_WAKEUP_EXT0) {
    Serial.println("⏰ Wakeup cause: RTC timer interrupt");
    countdown--;
  } else {
    Serial.println("🌙 First boot");
    countdown = 10;
  }

  Serial.printf("⏳ Countdown: %d\n", countdown);

  // Si compte à rebours terminé, on remet à 10 pour recommencer
  if (countdown <= 0) {
    countdown = 10;
    Serial.println("🔁 Countdown reset to 10");
  }

  // Reconfigurer le timer pour 10 secondes
  setupPCF8563Timer10s();

  // Activer le réveil via INT du PCF8563 (LOW active)
  esp_sleep_enable_ext0_wakeup((gpio_num_t)RTC_INT_PIN, 0);

  Serial.println("💤 Sleeping for 10 seconds...");
  Serial.flush();
  esp_deep_sleep_start();
}

void loop() {
  // jamais appelé
}
