#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// Initialiser l'écran LCD I2C
LiquidCrystal_I2C lcd(0x27, 16, 2); // Adresse 0x27 ou 0x3F

// Définition des broches
const int pinSimulateurNiveau = A0; 
const int pinBuzzer = 9; 

// Broches LED RGB (version anode commune)
const int pinRouge = 6;    // Broche rouge
const int pinVert = 7;     // Broche verte
const int pinBleu = 8;     // Broche bleue

const int seuilAlerteBas = 20; // Seuil d'alerte à 20%

void setup() {
  Serial.begin(9600);
  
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
  
  // Éteindre toutes les couleurs au début
  setCouleurRGB(0, 0, 0);
  
  // Messages initiaux
  lcd.setCursor(0, 0);
  lcd.print("Detecteur Niveau");
  lcd.setCursor(0, 1);
  lcd.print("Initialisation...");
  
  delay(2000);
  lcd.clear();
}

void loop() {
  int rawValue = analogRead(pinSimulateurNiveau);
  int niveauPourcentage = map(rawValue, 0, 1023, 0, 100);

  // Affichage sur LCD
  lcd.setCursor(0, 0);
  lcd.print("Niveau: ");
  lcd.print(niveauPourcentage);
  lcd.print("%   "); 

  // Gestion des alarmes avec LED RGB
  if (niveauPourcentage <= seuilAlerteBas) {
    // Alerte critique (niveau bas) - ROUGE
    setCouleurRGB(255, 0, 0); // Rouge pur
    tone(pinBuzzer, 1000);
    
    lcd.setCursor(0, 1);
    lcd.print("!! NIVEAU BAS !!");
  } 
  else if (niveauPourcentage <= 50) {
    // Niveau moyen - ORANGE (mélange rouge + vert)
    setCouleurRGB(100, 255, 0); // Orange
    noTone(pinBuzzer);
    
    lcd.setCursor(0, 1);
    lcd.print("Niveau: Moyen   ");
  }
  else {
    // Statut normal - VERT
    setCouleurRGB(0, 255, 0); // Vert pur
    noTone(pinBuzzer);
    
    lcd.setCursor(0, 1);
    lcd.print("Statut: Normal  ");
  }

  // Debug sur moniteur série
  Serial.print("Niveau: ");
  Serial.print(niveauPourcentage);
  Serial.print("% - LED: ");
  if (niveauPourcentage <= seuilAlerteBas) Serial.println("ROUGE");
  else if (niveauPourcentage <= 50) Serial.println("ORANGE");
  else Serial.println("VERT");

  delay(1000);
}

// Fonction pour contrôler la LED RGB
void setCouleurRGB(int rouge, int vert, int bleu) {
  // Pour LED anode commune (commune au +5V)
  // On utilise analogWrite pour varier l'intensité (PWM requis)
//  analogWrite(pinRouge, 255 - rouge); // Inversé pour anode commune
//  analogWrite(pinVert, 255 - vert);   // Inversé pour anode commune
//  analogWrite(pinBleu, 255 - bleu);   // Inversé pour anode commune
  
  // Si vous avez une LED cathode commune (commune au GND):
   analogWrite(pinRouge, rouge);
   analogWrite(pinVert, vert);
   analogWrite(pinBleu, bleu);
}
