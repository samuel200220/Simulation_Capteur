#include <SPI.h>
#include <LoRa.h>
#include <SoftwareSerial.h>

// === Configuration LoRa ===
#define SS_PIN    10
#define RST_PIN   9
#define DIO0_PIN  2
#define BAND      433E6

// === Capteur DYP-L06 (UART) ===
SoftwareSerial dypSerial(3, 4);  // RX, TX

// === Paramètres du réservoir ===
const int TANK_HEIGHT = 100;      // Hauteur totale (cm)
const float EMPTY_DISTANCE = TANK_HEIGHT;
const float FULL_DISTANCE = 3.0;  // Distance capteur quand plein

// === Variables globales ===
float distance_cm = 0;
int level_percent = 0;

// Structure de données pour LoRa
struct SensorData {
  float distance;
  int level;
  unsigned long timestamp;
};

void setup() {
  Serial.begin(9600);
  dypSerial.begin(9600);

  // Initialisation LoRa
  LoRa.setPins(SS_PIN, RST_PIN, DIO0_PIN);
  if (!LoRa.begin(BAND)) {
    Serial.println("Erreur LoRa !");
    while (1);
  }
  Serial.println("Émetteur LoRa prêt (433 MHz)");
}

void loop() {
  readDYP06();                     // Lire le capteur
  level_percent = calculateLevel(distance_cm);  // Calculer %
  sendLoRaData();                  // Envoyer par LoRa
  delay(2000);                      // Pause 2s
  dypSerial.write(0x55);
Serial.println("Trigger sent");
delay(500);

}

void readDYP06() {

  // Demander une mesure
  dypSerial.write(0x55);

  delay(100); // temps de réponse capteur

  if (dypSerial.available() >= 4) {

    if (dypSerial.read() == 0xFF) {

      byte highByte = dypSerial.read();
      byte lowByte  = dypSerial.read();
      byte checksum = dypSerial.read();

      if (((0xFF + highByte + lowByte) & 0xFF) == checksum) {

        int distance_mm = (highByte << 8) | lowByte;
        distance_cm = distance_mm / 10.0;

        Serial.print("Distance: ");
        Serial.println(distance_cm);
      }
    }
  }
}




int calculateLevel(float distance) {
  if (distance > EMPTY_DISTANCE) distance = EMPTY_DISTANCE;
  if (distance < FULL_DISTANCE)  distance = FULL_DISTANCE;

  // Conversion en % : plus distance petite = plus plein
  int level = map(distance * 10, EMPTY_DISTANCE * 10, FULL_DISTANCE * 10, 0, 100);
  return constrain(level, 0, 100);
}

void sendLoRaData() {
  SensorData data;
  data.distance = distance_cm;
  data.level = level_percent;
  data.timestamp = millis();

  LoRa.beginPacket();
  LoRa.write((byte*)&data, sizeof(data));
  LoRa.endPacket();

  Serial.print("Envoyé : ");
  Serial.print(distance_cm);
  Serial.print(" cm, ");
  Serial.print(level_percent);
  Serial.println(" %");
}