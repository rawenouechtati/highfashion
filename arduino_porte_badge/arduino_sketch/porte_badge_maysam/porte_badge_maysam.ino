// =====================================================================================
// Porte a badge - demi-scenario de Maysam (SORTIE : Qt -> Arduino)
// Materiel : Arduino Uno + servo SG90 (fil marron sur GND, rouge sur 5V, orange sur D9).
// Aucune LED a brancher : on utilise la LED integree a la carte (broche 13, marquee « L »).
//
// Protocole (liaison serie USB, 9600 bauds, une commande = une ligne terminee par '\n'),
// compatible avec la classe Arduino du projet Qt :
//   OUVRIR   badge reconnu : LED « L » allumee, la porte s'ouvre 3 secondes puis se ferme
//   REFUSER  badge refuse  : la porte reste fermee et tremble 3 fois, la LED « L » clignote
//   FERMER   ferme la porte et eteint la LED
// La carte envoie "READY" au demarrage et "OK" apres chaque commande executee.
// Test sans Qt : Moniteur serie, 9600 bauds, « Nouvelle ligne », taper OUVRIR puis Entree.
// =====================================================================================
#include <Servo.h>

const uint8_t PIN_SERVO = 9;
const uint8_t PIN_LED = LED_BUILTIN;          // LED integree a la carte (broche 13)

const int ANGLE_FERME = 0;
const int ANGLE_OUVERT = 90;                  // ouverture de la porte, entre 0 et 180
const int SECOUSSE = 25;                      // amplitude du tremblement quand l'acces est refuse
const unsigned long DUREE_OUVERTE_MS = 3000;  // duree pendant laquelle la porte reste ouverte

Servo porte;
String ligne;

void deplacerPorte(int angle) {
  porte.attach(PIN_SERVO);          // on detache apres le mouvement : le servo ne tremble pas au repos
  porte.write(angle);
  delay(700);
  porte.detach();
}

void ouvrir() {
  digitalWrite(PIN_LED, HIGH);
  deplacerPorte(ANGLE_OUVERT);
  delay(DUREE_OUVERTE_MS);
  deplacerPorte(ANGLE_FERME);
  digitalWrite(PIN_LED, LOW);
}

void refuser() {
  porte.attach(PIN_SERVO);
  for (int i = 0; i < 3; i++) {
    digitalWrite(PIN_LED, HIGH);
    porte.write(ANGLE_FERME + SECOUSSE);
    delay(250);
    digitalWrite(PIN_LED, LOW);
    porte.write(ANGLE_FERME);
    delay(250);
  }
  porte.detach();
}

void fermer() {
  deplacerPorte(ANGLE_FERME);
  digitalWrite(PIN_LED, LOW);
}

void executer(const String &commande) {
  if (commande == "OUVRIR")       ouvrir();
  else if (commande == "REFUSER") refuser();
  else if (commande == "FERMER")  fermer();
  else { Serial.println("ERREUR"); return; }
  Serial.println("OK");
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  Serial.begin(9600);
  deplacerPorte(ANGLE_FERME);
  Serial.println("READY");
}

void loop() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n') {
      ligne.trim();
      ligne.toUpperCase();
      if (ligne.length() > 0) executer(ligne);
      ligne = "";
    } else if (c != '\r' && ligne.length() < 20) {
      ligne += c;
    }
  }
}
