#include <SPI.h>
#include <LoRa.h>
#include <SoftwareSerial.h>

// === Pins LoRa ===
#define SS_PIN 10
#define RST_PIN 9
#define DIO0_PIN 2
#define BAND 433E6

// === Capteur DYP-L06 (UART) ===
SoftwareSerial dypSerial(3, 4);  // RX, TX

// === Paramètres du réservoir ===
const int TANK_HEIGHT = 100;      // Hauteur totale en cm
// À ajuster après mesure réelle
//const float EMPTY_DISTANCE = 39.0;   // Hauteur totale (réservoir vide)
const float FULL_DISTANCE  = 2.0;    // Distance quand le réservoir est plein (à déterminer expérimentalement)
const float EMPTY_DISTANCE = 18.5;

// === Variables globales ===
float distance_cm = 0;
int level_percent = 0;
unsigned long lastMeasureTime = 0;
const unsigned long MEASURE_INTERVAL = 2000; // 2 secondes entre chaque cycle

// Structure pour LoRa
struct SensorData {
  float distance;
  int level;
  unsigned long timestamp;
};

void setup() {
  Serial.begin(115200);
  while (!Serial);

  // Init capteur
  dypSerial.begin(115200);

  // Init LoRa
  LoRa.setPins(SS_PIN, RST_PIN, DIO0_PIN);
  if (!LoRa.begin(BAND)) {
    Serial.println("Erreur LoRa !");
    while (1);
  }

  Serial.println("Émetteur LoRa + DYP-L06 prêt !");
}

void loop() {
    if (millis() - lastMeasureTime >= MEASURE_INTERVAL) {
        lastMeasureTime = millis();

        if (readDYP06()) {
            level_percent = calculateLevel(distance_cm);
            sendLoRaData();
        } else {
            Serial.println("Erreur lecture capteur");
        }
    }
}

/**
 * Lit trame DYP-L06
 */
bool readDYP06() {
    // Vider le buffer série avant de déclencher une mesure
    while (dypSerial.available()) dypSerial.read();

    // Déclenchement : n'importe quelle donnée série fonctionne
    dypSerial.write(0x55);
    Serial.println("Trigger envoyé");

    // Attendre la fin de mesure (minimum 750 ms d'après la doc)
    delay(750);  // 750 ms est suffisant (T2 = 730 ms)

    // Lire les 10 octets de la trame
    unsigned long timeout = millis() + 500;
    while (dypSerial.available() < 10) {
        if (millis() > timeout) {
            Serial.println("Erreur : timeout lecture");
            return false;
        }
        delay(5);
    }

    byte buffer[10];
    for (int i = 0; i < 10; i++) {
        buffer[i] = dypSerial.read();
    }

    // Vérification de l'octet de start (doit être 0xFF)
    if (buffer[0] != 0xFF) {
        Serial.print("Start byte incorrect : 0x");
        Serial.println(buffer[0], HEX);
        return false;
    }

    // Calcul du checksum : somme des 9 premiers octets, masquée sur 8 bits
    uint16_t sum = 0;
    for (int i = 0; i < 9; i++) {
        sum += buffer[i];
    }
    uint8_t calculatedChecksum = sum & 0xFF;

    if (calculatedChecksum != buffer[9]) {
        Serial.print("Checksum erroné : calculé=");
        Serial.print(calculatedChecksum, HEX);
        Serial.print(" reçu=");
        Serial.println(buffer[9], HEX);
        return false;
    }

    // Extraction de la distance (mm) puis conversion en cm
    int distance_mm = (buffer[1] << 8) | buffer[2];
    distance_cm = distance_mm / 10.0;

    // Affichage des autres données (optionnel, mais utile pour debug)
    int16_t temp_raw = (buffer[3] << 8) | buffer[4];
    float temp_c = temp_raw / 10.0;
    int rssi = (buffer[5] << 8) | buffer[6];
    int angle_raw = (buffer[7] << 8) | buffer[8];
    float angle = angle_raw / 10.0;

    Serial.print("Distance: ");
    Serial.print(distance_cm, 1);
    Serial.print(" cm, Temp: ");
    Serial.print(temp_c, 1);
    Serial.print("°C, RSSI: ");
    Serial.print(rssi);
    Serial.print(" mV, Angle: ");
    Serial.print(angle, 1);
    Serial.println("°");

    return true;
}

/**
 * Calcul niveau réservoir
 */
int calculateLevel(float distance) {
    // Contrainte entre les distances extrêmes
    distance = constrain(distance, FULL_DISTANCE, EMPTY_DISTANCE);
    // Niveau = (hauteur totale - distance) / (hauteur totale - distance mini) * 100
    float level = ((EMPTY_DISTANCE - distance) / (EMPTY_DISTANCE - FULL_DISTANCE)) * 100.0;
    return round(level);
}

/**
 * Envoie données via LoRa
 */
void sendLoRaData() {
  SensorData data;
  data.distance = distance_cm;
  data.level = level_percent;
  data.timestamp = millis();

  LoRa.beginPacket();
  LoRa.write((byte*)&data, sizeof(data));
  LoRa.endPacket();

  Serial.print("Envoyé : ");
  Serial.print(data.distance, 1);
  Serial.print(" cm, ");
  Serial.print(data.level);
  Serial.println(" %");
}