// =====================================================================================
// CARTE UNIQUE - lecteur de badges RFID (RC522) + porte (servo SG90) sur UNE SEULE Arduino Uno
// Atelier Vintage Couture - integration des demi-scenarios de Rawen (lecteur) et de Maysam (porte)
//
// Scenario : badge passe devant le RC522 -> la carte envoie BADGE:<numero> a l'application Qt
//            -> Qt cherche le badge dans Oracle (EMPLOYE.ID_BADGE), inverse la presence
//            -> Qt repond OK;ENTREE | OK;SORTIE | INCONNU, et commande la porte : OUVRIR | REFUSER
//            -> le servo ouvre la porte 3 secondes (badge reconnu) ou tremble 3 fois (badge refuse).
//
// Bibliotheques : MFRC522 (GithubCommunity) ; Servo est fournie avec l'IDE.
//
// CABLAGE (debrancher l'USB pendant le cablage)
//   RC522 (alimentation 3,3 V, JAMAIS 5 V) :
//        SDA (SS) -> D10    SCK -> D13    MOSI -> D11    MISO -> D12
//        RST      -> D9     3.3V -> 3.3V  GND  -> GND    (IRQ : non branche)
//   Servo SG90 : fil MARRON -> GND   fil ROUGE -> 5V   fil ORANGE (signal) -> D6
//   Option, pas necessaire (retour visuel, avec resistance 220 ohms en serie sur chaque LED) :
//        LED verte -> D4    LED rouge -> D3    buzzer -> D2   (l'autre patte de chacun sur GND)
//   Facultatif : condensateur 220 uF entre 5V et GND, tout pres du servo.
//
// PROTOCOLE (USB, 9600 bauds, une ligne terminee par '\n')
//   carte -> PC : READY                au demarrage, suivi de CARTE:UNIQUE (la carte porte lecteur ET porte)
//                 RC522:OK version 0x92 ou RC522:ABSENT   etat du module lecteur, une fois au demarrage
//                 BADGE:04A31B2C       a chaque badge lu (hexadecimal, MAJUSCULES)
//                 OK                   apres OUVRIR, REFUSER ou FERMER (c'est ainsi que l'application
//                                      reconnait la porte : elle envoie FERMER, la carte repond OK)
//   PC -> carte : OUVRIR | REFUSER | FERMER   commandes de la porte
//                 OK;ENTREE | OK;SORTIE       un bip court
//                 INCONNU                     LED rouge et 3 bips
// =====================================================================================
#include <SPI.h>
#include <MFRC522.h>
#include <Servo.h>

const uint8_t PIN_SS = 10;
const uint8_t PIN_RST = 9;
const uint8_t PIN_SERVO = 6;
const uint8_t PIN_LED_VERTE = 4;
const uint8_t PIN_LED_ROUGE = 3;
const uint8_t PIN_BUZZER = 2;

const int ANGLE_FERME = 0;
const int ANGLE_OUVERT = 90;
const int SECOUSSE = 25;
const unsigned long DUREE_OUVERTE_MS = 3000;
const unsigned long DELAI_MEME_BADGE_MS = 2000;
const unsigned long SILENCE_DEMARRAGE_MS = 3000;

MFRC522 lecteur(PIN_SS, PIN_RST);
Servo porte;
String ligne;
String dernierBadge;
unsigned long dernierPassage = 0;
bool porteOuverte = false;
unsigned long fermetureA = 0;
unsigned long dernierControle = 0;

void deplacerPorte(int angle) {
  porte.attach(PIN_SERVO);
  porte.write(angle);
  delay(700);
  porte.detach();
}

void signaler(uint8_t led, int bips, int dureeMs) {
  for (int i = 0; i < bips; i++) {
    digitalWrite(led, HIGH);
    tone(PIN_BUZZER, 2000, dureeMs);
    delay(dureeMs + 40);
    digitalWrite(led, LOW);
    delay(60);
  }
}

void ouvrir() {
  digitalWrite(PIN_LED_VERTE, HIGH);
  if (!porteOuverte) deplacerPorte(ANGLE_OUVERT);
  porteOuverte = true;
  fermetureA = millis() + DUREE_OUVERTE_MS;
}

void fermer() {
  deplacerPorte(ANGLE_FERME);
  digitalWrite(PIN_LED_VERTE, LOW);
  porteOuverte = false;
}

void refuser() {
  if (!porteOuverte) porte.attach(PIN_SERVO);
  for (int i = 0; i < 3; i++) {
    digitalWrite(PIN_LED_ROUGE, HIGH);
    if (!porteOuverte) porte.write(ANGLE_FERME + SECOUSSE);
    delay(250);
    digitalWrite(PIN_LED_ROUGE, LOW);
    if (!porteOuverte) porte.write(ANGLE_FERME);
    delay(250);
  }
  if (!porteOuverte) porte.detach();
}

void executer(const String &commande) {
  if (commande == "OUVRIR")       ouvrir();
  else if (commande == "REFUSER") refuser();
  else if (commande == "FERMER")  fermer();
  else if (commande == "OK;ENTREE" || commande == "OK;SORTIE") { tone(PIN_BUZZER, 2000, 150); return; }
  else if (commande == "INCONNU") { signaler(PIN_LED_ROUGE, 3, 150); return; }
  else { Serial.println("ERREUR"); return; }
  Serial.println("OK");
}

String numeroBadge() {
  String n = "";
  for (byte i = 0; i < lecteur.uid.size; i++) {
    if (lecteur.uid.uidByte[i] < 0x10) n += "0";
    n += String(lecteur.uid.uidByte[i], HEX);
  }
  n.toUpperCase();
  return n;
}

void lireSerie() {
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

void lireBadge() {
  if (millis() < SILENCE_DEMARRAGE_MS) return;
  if (!lecteur.PICC_IsNewCardPresent() || !lecteur.PICC_ReadCardSerial()) return;
  const String badge = numeroBadge();
  lecteur.PICC_HaltA();
  lecteur.PCD_StopCrypto1();
  if (badge == dernierBadge && millis() - dernierPassage < DELAI_MEME_BADGE_MS) return;
  dernierBadge = badge;
  dernierPassage = millis();
  Serial.print("BADGE:");
  Serial.println(badge);
}

void surveillerLecteur() {
  if (millis() - dernierControle < 1000) return;
  dernierControle = millis();
  const byte version = lecteur.PCD_ReadRegister(MFRC522::VersionReg);
  if (version == 0x00 || version == 0xFF) return;
  if ((lecteur.PCD_ReadRegister(MFRC522::TxControlReg) & 0x03) != 0x03) {
    lecteur.PCD_Init();
    lecteur.PCD_SetAntennaGain(lecteur.RxGain_max);
  }
}

void setup() {
  pinMode(PIN_LED_VERTE, OUTPUT);
  pinMode(PIN_LED_ROUGE, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  Serial.begin(9600);
  SPI.begin();
  lecteur.PCD_Init();
  lecteur.PCD_SetAntennaGain(lecteur.RxGain_max);
  deplacerPorte(ANGLE_FERME);
  Serial.println("READY");
  Serial.println("CARTE:UNIQUE");
  const byte version = lecteur.PCD_ReadRegister(MFRC522::VersionReg);
  if (version == 0x00 || version == 0xFF) {
    Serial.println("RC522:ABSENT (verifier les 7 fils, 3V3, SDA=D10, RST=D9, MOSI=D11, MISO=D12, SCK=D13)");
  } else {
    Serial.print("RC522:OK version 0x");
    Serial.println(version, HEX);
  }
}

void loop() {
  lireSerie();
  if (porteOuverte && (long)(millis() - fermetureA) >= 0) fermer();
  surveillerLecteur();
  lireBadge();
}
