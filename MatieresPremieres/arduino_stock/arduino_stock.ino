#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <stdio.h>
#include <string.h>

// Arduino Uno + LCD 16x2 I2C : SDA -> A4, SCL -> A5, VCC -> 5V, GND -> GND.
// Serial protocol from Qt (9600 bauds):
//   S:total,disponible,faible,rupture\n
//   M:nom|statut\n  (up to 20 materials, sent after each S line)

LiquidCrystal_I2C *lcd = nullptr;

const uint8_t MAX_M = 20;
char nom[MAX_M][17], etat[MAX_M][17];
uint8_t nbM = 0, ecran = 0;
int total = 0, dispo = 0, faible = 0, rupt = 0;
bool recu = false;

char buf[96];
uint8_t len = 0;
unsigned long dernier = 0;

const char SANS_ACCENT[] PROGMEM =
    "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";

void afficher(const char *l1, const char *l2) {
  lcd->clear();
  lcd->setCursor(0, 0);
  lcd->print(l1);
  lcd->setCursor(0, 1);
  lcd->print(l2);
}

void nettoyer(char *s) {
  char *d = s;
  while (*s) {
    uint8_t c = (uint8_t)*s++;
    if (c >= 0x80) {
      const uint8_t suite = (uint8_t)*s;
      if (c == 0xC3 && (suite & 0xC0) == 0x80) {
        c = pgm_read_byte(&SANS_ACCENT[suite - 0x80]);
        ++s;
      } else if (c >= 0xC0 && (suite & 0xC0) == 0x80) {
        while (((uint8_t)*s & 0xC0) == 0x80) ++s;
        c = '?';
      } else if (c >= 0xC0) {
        c = pgm_read_byte(&SANS_ACCENT[c - 0xC0]);
      } else {
        c = '?';
      }
    }
    *d++ = (char)c;
  }
  *d = '\0';
}

void traiter(char *ligne) {
  nettoyer(ligne);
  if (ligne[0] == 'S' && ligne[1] == ':') {
    int t, d, f, r;
    if (sscanf(ligne + 2, "%d,%d,%d,%d", &t, &d, &f, &r) != 4) return;
    total = t;
    dispo = d;
    faible = f;
    rupt = r;
    nbM = 0;
    ecran = 0;
    recu = true;
    dernier = millis() - 3000UL;
  } else if (ligne[0] == 'M' && ligne[1] == ':' && nbM < MAX_M) {
    char *sep = strchr(ligne + 2, '|');
    if (!sep) return;
    *sep = '\0';
    strncpy(nom[nbM], ligne + 2, 16);
    nom[nbM][16] = '\0';
    strncpy(etat[nbM], sep + 1, 16);
    etat[nbM][16] = '\0';
    ++nbM;
  }
}

uint8_t adresseEcran() {
  for (uint8_t adresse = 0x20; adresse <= 0x3F; ++adresse) {
    Wire.beginTransmission(adresse);
    if (Wire.endTransmission() == 0) return adresse;
  }
  return 0;
}

void setup() {
  Serial.begin(9600);
  Wire.begin();
  pinMode(LED_BUILTIN, OUTPUT);

  uint8_t adresse;
  while ((adresse = adresseEcran()) == 0) {
    Serial.println(F("LCD introuvable : verifier SDA=A4, SCL=A5, VCC, GND"));
    for (uint8_t i = 0; i < 6; ++i) {
      digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
      delay(150);
    }
  }

  digitalWrite(LED_BUILTIN, LOW);
  Serial.print(F("LCD trouve a 0x"));
  Serial.println(adresse, HEX);
  lcd = new LiquidCrystal_I2C(adresse, 16, 2);
  lcd->init();
  lcd->backlight();
  afficher("Stock matieres", "Attente donnees");
  Serial.println(F("READY"));
}

void loop() {
  while (Serial.available()) {
    const char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      buf[len] = '\0';
      traiter(buf);
      len = 0;
    } else if (len < sizeof(buf) - 1) {
      buf[len++] = c;
    }
  }

  if (!recu || millis() - dernier < 3000UL) return;
  dernier = millis();
  if (ecran >= nbM + 2) ecran = 0;

  char l1[17], l2[17];
  if (ecran == 0) {
    snprintf(l1, sizeof(l1), "Stock: %d mat.", total);
    snprintf(l2, sizeof(l2), "Disponible: %d", dispo);
    afficher(l1, l2);
  } else if (ecran == 1) {
    snprintf(l1, sizeof(l1), "Stock faible: %d", faible);
    snprintf(l2, sizeof(l2), "Rupture: %d", rupt);
    afficher(l1, l2);
  } else {
    afficher(nom[ecran - 2], etat[ecran - 2]);
  }
  ++ecran;
}
