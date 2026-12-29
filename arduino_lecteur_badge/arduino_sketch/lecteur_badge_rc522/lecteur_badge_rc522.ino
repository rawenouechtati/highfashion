// =====================================================================================
// Lecteur de badges RFID (RC522) - demi-scenario de Rawen (ENTREE : badge -> Qt)
// EXEMPLE DE REFERENCE qui respecte le contrat avec l'application (voir ../../LISEZ-MOI.txt).
// Si ton sketch fait deja la meme chose, garde le tien et compare simplement les points
// de la liste « Ce que le sketch doit respecter » du LISEZ-MOI.
//
// Bibliotheque : MFRC522 (Gestionnaire de bibliotheques > « MFRC522 » de GithubCommunity)
//
// Cablage RC522 -> Arduino Uno (attention : 3,3 V, PAS 5 V, sinon le module est detruit)
//     SDA (SS) -> D10      SCK -> D13      MOSI -> D11      MISO -> D12
//     RST      -> D9       GND -> GND      3.3V -> 3.3V     (IRQ : non branche)
// Retour visuel (facultatif) : LED verte D4, LED rouge D3 (avec resistance 220 ohms), buzzer D2.
//
// Protocole (USB, 9600 bauds, une ligne terminee par '\n') :
//   carte -> PC : READY               au demarrage
//                 BADGE:04A31B2C      a chaque badge lu (hexadecimal, MAJUSCULES, 2 chiffres par octet)
//   PC -> carte : OK;ENTREE | OK;SORTIE | INCONNU     (toute autre ligne, ex. FERMER : ignoree)
// =====================================================================================
#include <SPI.h>
#include <MFRC522.h>

const uint8_t PIN_SS = 10;
const uint8_t PIN_RST = 9;
const uint8_t PIN_LED_VERTE = 4;
const uint8_t PIN_LED_ROUGE = 3;
const uint8_t PIN_BUZZER = 2;

MFRC522 lecteur(PIN_SS, PIN_RST);
String reponse;
String dernierBadge;
unsigned long dernierPassage = 0;
const unsigned long DELAI_MEME_BADGE_MS = 2000;

void signaler(uint8_t led, int bips, int dureeMs) {
  for (int i = 0; i < bips; i++) {
    digitalWrite(led, HIGH);
    tone(PIN_BUZZER, 2000, dureeMs);
    delay(dureeMs + 40);
    digitalWrite(led, LOW);
    delay(60);
  }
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

void traiterReponse(const String &ligne) {
  if (ligne == "OK;ENTREE" || ligne == "OK;SORTIE") signaler(PIN_LED_VERTE, 1, 150);
  else if (ligne == "INCONNU")                      signaler(PIN_LED_ROUGE, 3, 150);
}

void setup() {
  pinMode(PIN_LED_VERTE, OUTPUT);
  pinMode(PIN_LED_ROUGE, OUTPUT);
  Serial.begin(9600);
  SPI.begin();
  lecteur.PCD_Init();
  Serial.println("READY");
}

void loop() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n') { reponse.trim(); if (reponse.length() > 0) traiterReponse(reponse); reponse = ""; }
    else if (c != '\r' && reponse.length() < 30) reponse += c;
  }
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
