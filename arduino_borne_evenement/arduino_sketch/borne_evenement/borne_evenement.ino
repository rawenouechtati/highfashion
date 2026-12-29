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

// ---- Reglages -------------------------------------------------------------------------
#define UTILISER_LCD   1        // 1 = ecran LCD 16x2 I2C branche, 0 = sans ecran
#define BUZZER_PASSIF  1        // 1 = buzzer passif (piezo, tone), 0 = buzzer actif (sonne des qu'il est alimente)
#define ADRESSE_LCD    0x27     // 0x27 ou 0x3F selon le module I2C

const uint8_t       BROCHE_PIR        = 2;
const uint8_t       BROCHE_BUZZER     = 8;
const unsigned long STABILISATION_MS  = 2000;   // le capteur est ignore juste apres le demarrage
const unsigned long INTERVALLE_MIN_MS = 2500;   // deux passages doivent etre separes d'au moins ce delai
                                                // (un capteur PIR reste a l'etat haut quelques secondes)
// ----------------------------------------------------------------------------------------

#if UTILISER_LCD
#include <Wire.h>
#include <LiquidCrystal_I2C.h>                  // bibliotheque "LiquidCrystal I2C" (Frank de Brabander)
LiquidCrystal_I2C lcd(ADRESSE_LCD, 16, 2);
#endif

// ---- Etat ------------------------------------------------------------------------------
char          ligneRecue[64];
uint8_t       tailleLigne   = 0;
bool          ligneTropLongue = false;
char          nomEvenement[17] = "En attente PC";
int           entres        = 0;
int           capacite      = 0;
bool          pcPret        = false;              // vrai apres le premier message du PC

bool          pirPrecedent  = false;
unsigned long dernierPassage = 0;
bool          passageDejaVu = false;

// ---- Signal sonore (sans delay() : la lecture du port serie et du capteur continue pendant le son)
struct Note { unsigned int frequence; unsigned int dureeMs; };   // frequence 0 = silence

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
  if ((long)(millis() - noteFin) < 0) return;      // note en cours
  sequenceIndex++;
  if (sequenceIndex >= sequenceTaille) {
    sonOff();
    sequence = NULL;
  } else {
    demarrerNote();
  }
}

// ---- Affichage -------------------------------------------------------------------------
void afficher()
{
#if UTILISER_LCD
  char l1[17], l2[17], tmp[17];       // 16 colonnes + fin de chaine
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

// ---- Messages du PC --------------------------------------------------------------------
void traiterLigne(const char *l)
{
  if (strncmp(l, "EVENT:", 6) == 0) {
    strncpy(nomEvenement, l + 6, sizeof(nomEvenement) - 1);   // l'ecran ne garde que 16 caracteres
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
  // toute autre ligne est ignoree (on ne repond jamais "OK" : ce mot est reserve a la porte du pointage)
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
      ligneTropLongue = true;                       // ligne trop longue : elle est ignoree jusqu'au '\n'
    }
  }
}

// ---- Capteur de mouvement --------------------------------------------------------------
void surveillerCapteur()
{
  const bool pir = (digitalRead(BROCHE_PIR) == HIGH);
  const unsigned long maintenant = millis();
  // un passage = front montant du capteur, une fois la stabilisation passee, et pas plus d'un par INTERVALLE_MIN_MS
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
  Serial.println("READY");                          // le PC repond avec EVENT: et COUNT:
}

void loop()
{
  lireSerie();
  surveillerCapteur();
  mettreAJourSon();
}
