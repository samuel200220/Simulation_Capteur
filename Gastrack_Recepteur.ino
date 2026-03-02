#include <SPI.h>
#include <LoRa.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// === Configuration LoRa ===
#define SS_PIN    10
#define RST_PIN   9
#define DIO0_PIN  2
#define BAND      433E6

// === LCD I2C ===
LiquidCrystal_I2C lcd(0x27, 16, 2);

// === Broches périphériques ===
const int BUZZER_PIN        = 5;
const int BUTTON_STOP_PIN   = 3;
const int BUTTON_SCREEN_PIN = 4;
const int LED_RED           = 6;
const int LED_GREEN         = 7;
const int LED_BLUE          = 8;

// === Seuils ===
const int LOW_LEVEL    = 20;   // % déclenchant alarme
const int MEDIUM_LEVEL = 50;

// === Structure de données (identique émetteur) ===
struct SensorData {
  float distance;      // toujours reçue mais non affichée
  int level;
  unsigned long timestamp;
} currentData;

// === Variables globales ===
bool screenOn        = true;
bool alarmSilenced   = false;
unsigned long lastDataTime = 0;
const unsigned long TIMEOUT = 10000;      // 10 secondes sans signal

// Pour gestion non‑bloquante du buzzer
unsigned long buzzerStart = 0;
bool buzzerActive = false;

void setup() {
  Serial.begin(9600);

  // LCD
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Systeme Niveau");
  lcd.setCursor(0, 1);
  lcd.print("Initialisation...");

  // Broches
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(BUTTON_STOP_PIN, INPUT_PULLUP);
  pinMode(BUTTON_SCREEN_PIN, INPUT_PULLUP);
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_BLUE, OUTPUT);

  // Initialisation LoRa
  LoRa.setPins(SS_PIN, RST_PIN, DIO0_PIN);
  if (!LoRa.begin(BAND)) {
    Serial.println("Erreur LoRa !");
    lcd.clear();
    lcd.print("Erreur LoRa!");
    while (1);
  }
  Serial.println("Récepteur LoRa prêt (433 MHz)");

  delay(2000);
  lcd.clear();
}

void loop() {
  checkLoRa();          // Réception données
  handleButtons();      // Gestion boutons
  updateDisplay();      // Mise à jour LCD
  handleAlarms();       // LED + buzzer
  checkTimeout();       // Perte de signal
  manageBuzzer();       // Gestion non‑bloquante du buzzer

  delay(50);            // Petite pause pour stabilité
}

void checkLoRa() {
  int packetSize = LoRa.parsePacket();
  if (packetSize == sizeof(SensorData)) {
    LoRa.readBytes((byte*)&currentData, sizeof(SensorData));
    lastDataTime = millis();

    Serial.print("Reçu : ");
    Serial.print(currentData.distance, 1);
    Serial.print(" cm, ");
    Serial.print(currentData.level);
    Serial.println(" %");
  }
}

void handleButtons() {
  // Bouton arrêt alarme
  if (digitalRead(BUTTON_STOP_PIN) == LOW) {
    delay(50);
    if (digitalRead(BUTTON_STOP_PIN) == LOW) {
      alarmSilenced = true;
      buzzerActive = false;
      noTone(BUZZER_PIN);
      Serial.println("Alarme silencée");
      while (digitalRead(BUTTON_STOP_PIN) == LOW);
    }
  }

  // Bouton écran
  if (digitalRead(BUTTON_SCREEN_PIN) == LOW) {
    delay(50);
    if (digitalRead(BUTTON_SCREEN_PIN) == LOW) {
      screenOn = !screenOn;
      if (screenOn) lcd.backlight();
      else lcd.noBacklight();
      Serial.print("Écran : ");
      Serial.println(screenOn ? "ON" : "OFF");
      while (digitalRead(BUTTON_SCREEN_PIN) == LOW);
    }
  }
}

void updateDisplay() {
  if (!screenOn) return;

  lcd.clear();

  // Affiche uniquement le niveau de gaz sur la première ligne
  lcd.setCursor(0, 0);
  lcd.print("Gaz: ");
  lcd.print(currentData.level);
  lcd.print("%");

  // Deuxième ligne : indicateur d'alarme silencée si nécessaire
  if (currentData.level < LOW_LEVEL) {
    lcd.setCursor(0, 1);
    lcd.print(alarmSilenced ? "Alarme silenciee" : "ALARME !");
  } else {
    // Optionnel : laisser la ligne vide ou afficher un message normal
    lcd.setCursor(0, 1);
    lcd.print("                "); // efface la ligne
  }
}

void handleAlarms() {
  // Réarmement automatique si niveau remonte
  if (currentData.level >= LOW_LEVEL) alarmSilenced = false;

  // Gestion des couleurs LED
  if (currentData.level < LOW_LEVEL) {
    setLEDColor(255, 0, 0);     // Rouge
    if (!alarmSilenced && !buzzerActive) {
      // Déclencher le buzzer (non‑bloquant)
      buzzerActive = true;
      buzzerStart = millis();
      tone(BUZZER_PIN, 1000);    // 1 kHz
    }
  }
  else if (currentData.level < MEDIUM_LEVEL) {
    setLEDColor(255, 165, 0);   // Orange
    buzzerActive = false;
    noTone(BUZZER_PIN);
  }
  else {
    setLEDColor(0, 255, 0);     // Vert
    buzzerActive = false;
    noTone(BUZZER_PIN);
  }
}

void manageBuzzer() {
  // Éteint le buzzer après 500 ms si actif
  if (buzzerActive && (millis() - buzzerStart > 500)) {
    buzzerActive = false;
    noTone(BUZZER_PIN);
  }
}

void setLEDColor(int red, int green, int blue) {
  // Si LED en **commune anode** (cathodes reliées à GND via résistances)
  // On écrit 255 - valeur pour allumer.
  // Si **commune cathode**, utiliser directement red, green, blue.
  // Ici on suppose commune anode (le code original utilisait 255 - valeur)
  analogWrite(LED_RED,   255 - red);
  analogWrite(LED_GREEN, 255 - green);
  analogWrite(LED_BLUE,  255 - blue);
}

void checkTimeout() {
  if (millis() - lastDataTime > TIMEOUT) {
    lcd.clear();
    lcd.print("Pas de signal!");
    lcd.setCursor(0, 1);
    lcd.print("Verifier emetteur");
    setLEDColor(0, 0, 255);     // Bleu
    buzzerActive = false;
    noTone(BUZZER_PIN);
  }
}