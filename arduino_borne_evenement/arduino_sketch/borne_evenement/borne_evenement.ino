/*
  Borne de comptage des entrees - module Evenements (SmartStitch)
  Carte : Arduino UNO (ou compatible CH340), 9600 bauds

  Principe : le capteur de mouvement voit passer une personne -> la carte envoie "PASSAGE" au PC.
  C'est le PC qui compte (le maximum est la CAPACITE de l'evenement) et qui repond :

      Arduino -> PC : READY            la carte vient de demarrer
                      PASSAGE          une personne est passee devant le capteur
      PC -> Arduino : EVENT:Nom        evenement selectionne (sans accents)
                      COUNT:12/40      clients entres / capacite (0/0 = aucun evenement)
                      RES:OK           client compte                       -> bip court
                      RES:MAX          client compte, capacite atteinte    -> signal sonore long
                      RES:FULL         refuse : evenement deja complet     -> deux bips graves
                      RES:NOEVENT      aucun evenement selectionne         -> un bip grave

  Une ligne par message, terminee par '\n'. Toute autre ligne recue est ignoree (par exemple
  la commande FERMER que le PC envoie pour reconnaitre la porte du pointage).

  Branchements (voir LISEZ-MOI.txt) :
      capteur de mouvement PIR (HC-SR501) : OUT -> D2, VCC -> 5V, GND -> GND
      buzzer                              : + -> D8, - -> GND
      ecran LCD 16x2 I2C                  : SDA -> A4, SCL -> A5, VCC -> 5V, GND -> GND
*/

#include <stdio.h>
#include <string.h>

#define UTILISER_LCD   1
#define BUZZER_PASSIF  1
#define ADRESSE_LCD    0x27

const uint8_t       BROCHE_PIR        = 2;
const uint8_t       BROCHE_BUZZER     = 8;
const unsigned long STABILISATION_MS  = 2000;
const unsigned long INTERVALLE_MIN_MS = 2500;

#if UTILISER_LCD
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
LiquidCrystal_I2C lcd(ADRESSE_LCD, 16, 2);
#endif

char          ligneRecue[64];
uint8_t       tailleLigne   = 0;
bool          ligneTropLongue = false;
char          nomEvenement[17] = "En attente PC";
int           entres        = 0;
int           capacite      = 0;
bool          pcPret        = false;

bool          pirPrecedent  = false;
unsigned long dernierPassage = 0;
bool          passageDejaVu = false;

struct Note { unsigned int frequence; unsigned int dureeMs; };

const Note SEQ_OK[]      = { {1800, 80} };
const Note SEQ_MAX[]     = { {2200, 450}, {0, 150}, {2200, 450}, {0, 150}, {2200, 800} };
const Note SEQ_FULL[]    = { {700, 160}, {0, 110}, {700, 160} };
const Note SEQ_NOEVENT[] = { {500, 320} };

const Note   *sequence      = NULL;
uint8_t       sequenceTaille = 0;
uint8_t       sequenceIndex  = 0;
unsigned long noteFin        = 0;

void sonOn(unsigned int frequence)
{
#if BUZZER_PASSIF
  tone(BROCHE_BUZZER, frequence);
#else
  digitalWrite(BROCHE_BUZZER, HIGH);
#endif
}

void sonOff()
{
#if BUZZER_PASSIF
  noTone(BROCHE_BUZZER);
#endif
  digitalWrite(BROCHE_BUZZER, LOW);
}

void demarrerNote()
{
  const Note n = sequence[sequenceIndex];
  if (n.frequence > 0) sonOn(n.frequence); else sonOff();
  noteFin = millis() + n.dureeMs;
}

void jouer(const Note *seq, uint8_t taille)
{
  sequence       = seq;
  sequenceTaille = taille;
  sequenceIndex  = 0;
  demarrerNote();
}

#define JOUER(s) jouer(s, (uint8_t)(sizeof(s) / sizeof(s[0])))

void mettreAJourSon()
{
  if (sequence == NULL) return;
  if ((long)(millis() - noteFin) < 0) return;
  sequenceIndex++;
  if (sequenceIndex >= sequenceTaille) {
    sonOff();
    sequence = NULL;
  } else {
    demarrerNote();
  }
}

void afficher()
{
#if UTILISER_LCD
  char l1[17], l2[17], tmp[17];
  snprintf(l1, sizeof(l1), "%-16s", nomEvenement);
  if (!pcPret)               snprintf(tmp, sizeof(tmp), "Connecter le PC");
  else if (capacite <= 0)    snprintf(tmp, sizeof(tmp), "Choisir sur PC");
  else if (entres >= capacite) snprintf(tmp, sizeof(tmp), "COMPLET %d/%d", entres, capacite);
  else                       snprintf(tmp, sizeof(tmp), "Entres %d/%d", entres, capacite);
  snprintf(l2, sizeof(l2), "%-16s", tmp);
  lcd.setCursor(0, 0); lcd.print(l1);
  lcd.setCursor(0, 1); lcd.print(l2);
#endif
}

void traiterLigne(const char *l)
{
  if (strncmp(l, "EVENT:", 6) == 0) {
    strncpy(nomEvenement, l + 6, sizeof(nomEvenement) - 1);
    nomEvenement[sizeof(nomEvenement) - 1] = '\0';
    pcPret = true;
    afficher();
  } else if (strncmp(l, "COUNT:", 6) == 0) {
    int a = 0, b = 0;
    if (sscanf(l + 6, "%d/%d", &a, &b) == 2) {
      entres = a;
      capacite = b;
    }
    pcPret = true;
    afficher();
  } else if (strcmp(l, "RES:OK") == 0) {
    JOUER(SEQ_OK);
  } else if (strcmp(l, "RES:MAX") == 0) {
    JOUER(SEQ_MAX);
  } else if (strcmp(l, "RES:FULL") == 0) {
    JOUER(SEQ_FULL);
  } else if (strcmp(l, "RES:NOEVENT") == 0) {
    JOUER(SEQ_NOEVENT);
  }
}

void lireSerie()
{
  while (Serial.available() > 0) {
    const char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      if (!ligneTropLongue && tailleLigne > 0) {
        ligneRecue[tailleLigne] = '\0';
        traiterLigne(ligneRecue);
      }
      tailleLigne = 0;
      ligneTropLongue = false;
    } else if (tailleLigne < sizeof(ligneRecue) - 1) {
      ligneRecue[tailleLigne++] = c;
    } else {
      ligneTropLongue = true;
    }
  }
}

void surveillerCapteur()
{
  const bool pir = (digitalRead(BROCHE_PIR) == HIGH);
  const unsigned long maintenant = millis();
  if (pir && !pirPrecedent && maintenant > STABILISATION_MS
      && (!passageDejaVu || maintenant - dernierPassage >= INTERVALLE_MIN_MS)) {
    Serial.println("PASSAGE");
    dernierPassage = maintenant;
    passageDejaVu  = true;
  }
  pirPrecedent = pir;
}

void setup()
{
  pinMode(BROCHE_PIR, INPUT);
  pinMode(BROCHE_BUZZER, OUTPUT);
  digitalWrite(BROCHE_BUZZER, LOW);
  Serial.begin(9600);
#if UTILISER_LCD
  lcd.init();
  lcd.backlight();
#endif
  afficher();
  Serial.println("READY");
}

void loop()
{
  lireSerie();
  surveillerCapteur();
  mettreAJourSon();
}
