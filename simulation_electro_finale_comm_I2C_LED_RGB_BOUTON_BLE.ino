#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <SoftwareSerial.h>

// Initialiser l'écran LCD I2C
LiquidCrystal_I2C lcd(0x27, 16, 2);

// Définition des broches
const int pinSimulateurNiveau = A0; 
const int pinBuzzer = 9; 
const int pinBouton = 2;

// Broches LED RGB
const int pinRouge = 6;
const int pinVert = 7;
const int pinBleu = 8;

// Broches Bluetooth
const int pinBluetoothRX = 10;  // Arduino RX -> Module TX
const int pinBluetoothTX = 11;  // Arduino TX -> Module RX
const int pinBluetoothStat = 12; // Broche Stat du JDY-23

const int seuilAlerteBas = 20;

// Variables pour la gestion du bouton et du buzzer
bool buzzerActif = true;
bool boutonAppuye = false;
unsigned long dernierAppui = 0;
const unsigned long delaiAntirebond = 50;
const unsigned long dureeDesactivation = 86400000UL;
unsigned long tempsDesactivation = 0;
bool buzzerDesactiveManuellement = false;

// Variables pour le Bluetooth
SoftwareSerial bluetooth(pinBluetoothRX, pinBluetoothTX);
bool connexionActive = false;
unsigned long derniereCommunicationBLE = 0;
const unsigned long timeoutConnexionBLE = 3000; // 3 secondes sans communication = déconnecté

void setup() {
  Serial.begin(9600);
  bluetooth.begin(9600);
  
  // Initialiser l'écran LCD I2C
  lcd.init();
  lcd.backlight();
  delay(100);
  
  // Configuration des broches
  pinMode(pinSimulateurNiveau, INPUT); 
  pinMode(pinBuzzer, OUTPUT);
  pinMode(pinRouge, OUTPUT);
  pinMode(pinVert, OUTPUT);
  pinMode(pinBleu, OUTPUT);
  pinMode(pinBouton, INPUT_PULLUP);
  pinMode(pinBluetoothStat, INPUT_PULLUP); // La broche Stat est active LOW
  
  // Éteindre toutes les couleurs au début
  setCouleurRGB(0, 0, 0);
  
  // Messages initiaux
  lcd.setCursor(0, 0);
  lcd.print("Detecteur Niveau");
  lcd.setCursor(0, 1);
  lcd.print("BLE: Initial...");
  
  delay(2000);
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Attente connexion");
  lcd.setCursor(0, 1);
  lcd.print("BLE...           ");
}

void loop() {
  int rawValue = analogRead(pinSimulateurNiveau);
  int niveauPourcentage = map(rawValue, 0, 1023, 0, 100);

  // Lire l'état de la broche Stat du JDY-23
  int etatStat = digitalRead(pinBluetoothStat);
  
  // Détection de connexion par la broche Stat (pulse LOW au moment de la connexion)
  static bool statPulseDetecte = false;
  static unsigned long dernierPulseStat = 0;
  
  if (etatStat == LOW && !statPulseDetecte) {
    // Détection d'un pulse LOW sur la broche Stat (connexion)
    statPulseDetecte = true;
    connexionActive = true;
    derniereCommunicationBLE = millis();
    envoyerDonneesBluetooth(niveauPourcentage);
    lcd.setCursor(0, 1);
    lcd.print("BLE: Connecte    ");
    Serial.println("BLE: Connexion detectee (pulse Stat)");
  }
  
  // Réinitialiser la détection de pulse après un court instant
  if (statPulseDetecte && etatStat == HIGH) {
    statPulseDetecte = false;
  }

  // Lire les données du Bluetooth
  if (bluetooth.available()) {
    String message = bluetooth.readString();
    message.trim();
    
    // Si on reçoit un message, c'est qu'on est connecté
    connexionActive = true;
    derniereCommunicationBLE = millis();
    
    if (!statPulseDetecte) { // Mettre à jour l'affichage si pas déjà fait
      lcd.setCursor(0, 1);
      lcd.print("BLE: Connecte    ");
    }
    
    Serial.print("BLE Recu: ");
    Serial.println(message);
    
    // Traiter les commandes
    if (message == "STATUS" || message == "GET" || message == "DATA" || message == "") {
      // Envoyer les données
      envoyerDonneesBluetooth(niveauPourcentage);
    }
    else if (message == "BUZZER_OFF" && niveauPourcentage <= seuilAlerteBas) {
      buzzerDesactiveManuellement = true;
      buzzerActif = false;
      tempsDesactivation = millis();
      noTone(pinBuzzer);
      Serial.println("Buzzer désactivé via Bluetooth");
      envoyerDonneesBluetooth(niveauPourcentage);
    }
    else if (message == "BUZZER_ON") {
      buzzerDesactiveManuellement = false;
      buzzerActif = true;
      Serial.println("Buzzer activé via Bluetooth");
      envoyerDonneesBluetooth(niveauPourcentage);
    }
    else {
      // Pour tout autre message, répondre avec les données
      envoyerDonneesBluetooth(niveauPourcentage);
    }
  }
  
  // Vérifier le timeout de connexion
  if (connexionActive && (millis() - derniereCommunicationBLE > timeoutConnexionBLE)) {
    connexionActive = false;
    lcd.setCursor(0, 1);
    lcd.print("BLE: Deconnecte  ");
    Serial.println("BLE: Timeout - Déconnecte");
  }

  // Gestion du bouton avec antirebond
  int etatBouton = digitalRead(pinBouton);
  
  if (etatBouton == LOW && !boutonAppuye && (millis() - dernierAppui) > delaiAntirebond) {
    boutonAppuye = true;
    dernierAppui = millis();
    
    if (niveauPourcentage <= seuilAlerteBas) {
      buzzerDesactiveManuellement = true;
      buzzerActif = false;
      tempsDesactivation = millis();
      noTone(pinBuzzer);
      Serial.println("Buzzer désactivé manuellement");
      
      // Envoyer l'état via Bluetooth si connecté
      if (connexionActive) {
        envoyerDonneesBluetooth(niveauPourcentage);
      }
    }
  }
  
  if (etatBouton == HIGH && boutonAppuye) {
    boutonAppuye = false;
  }
  
  // Vérifier si 24 heures se sont écoulées
  if (buzzerDesactiveManuellement && (millis() - tempsDesactivation) >= dureeDesactivation) {
    buzzerDesactiveManuellement = false;
    buzzerActif = true;
    Serial.println("Buzzer réactivé après 24h");
    
    if (connexionActive) {
      envoyerDonneesBluetooth(niveauPourcentage);
    }
  }

  // Affichage sur LCD (ligne 0)
  lcd.setCursor(0, 0);
  lcd.print("Niveau: ");
  lcd.print(niveauPourcentage);
  lcd.print("%   ");

  // Gestion des alarmes avec LED RGB (ne pas écraser l'affichage BLE si connecté)
  if (niveauPourcentage <= seuilAlerteBas) {
    setCouleurRGB(255, 0, 0);
    
    if (buzzerActif && !buzzerDesactiveManuellement) {
      tone(pinBuzzer, 1000);
    } else {
      noTone(pinBuzzer);
    }
    
    // Afficher l'état de l'alarme seulement si pas connecté au Bluetooth
    if (!connexionActive) {
      lcd.setCursor(0, 1);
      if (buzzerDesactiveManuellement) {
        lcd.print("ALERTE SILENCIEUSE");
      } else {
        lcd.print("!! NIVEAU BAS !!");
      }
    }
  } 
  else if (niveauPourcentage <= 50) {
    setCouleurRGB(100, 255, 0);
    noTone(pinBuzzer);
    buzzerActif = true;
    
    if (!connexionActive) {
      lcd.setCursor(0, 1);
      lcd.print("Niveau: Moyen   ");
    }
  }
  else {
    setCouleurRGB(0, 255, 0);
    noTone(pinBuzzer);
    buzzerActif = true;
    
    if (!connexionActive) {
      lcd.setCursor(0, 1);
      lcd.print("Statut: Normal  ");
    }
  }

  // Debug sur moniteur série
  static unsigned long dernierAffichage = 0;
  if (millis() - dernierAffichage > 1000) {
    Serial.print("Niveau: ");
    Serial.print(niveauPourcentage);
    Serial.print("% - BLE Stat: ");
    Serial.print(etatStat);
    Serial.print(" - Connecte: ");
    Serial.println(connexionActive ? "OUI" : "NON");
    dernierAffichage = millis();
  }

  delay(100);
}

// Fonction pour envoyer les données via Bluetooth
void envoyerDonneesBluetooth(int niveau) {
  String data = "NIVEAU:" + String(niveau) + "%";
  
  if (niveau <= seuilAlerteBas) {
    if (buzzerDesactiveManuellement) {
      data += ",ALARME:SILENCIEUSE";
    } else {
      data += ",ALARME:ACTIVE";
    }
  } else {
    data += ",ALARME:INACTIVE";
  }
  
  data += ",BUZZER:" + String(buzzerDesactiveManuellement ? "OFF" : "ON");
  data += ",TIME:" + String(millis()/1000);
  
  bluetooth.println(data);
  Serial.println("BLE Envoyé: " + data);
  
  // Mettre à jour le timestamp de dernière communication
  derniereCommunicationBLE = millis();
}

// Fonction pour contrôler la LED RGB
void setCouleurRGB(int rouge, int vert, int bleu) {
  analogWrite(pinRouge, rouge);
  analogWrite(pinVert, vert);
  analogWrite(pinBleu, bleu);
}