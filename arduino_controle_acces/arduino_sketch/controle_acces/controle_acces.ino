/*
  CONTROLE D'ACCES PAR CODE  -  Atelier Vintage Couture (SmartStitch)        version 5 (sans ecran LCD)

  SCENARIO
      1. Le client tape son code d'acces sur le clavier membrane 4x4 (16 touches).
      2. Chaque touche appuyee est envoyee a l'application Qt et s'ecrit dans le champ « Tester ».
      3. La touche # valide : l'application cherche le code dans Oracle (CLIENT.CODE_ACCES).
         Si le code existe, le client gagne 10 points (CLIENT.POINTS) et le tableau est mis a jour.

  PROTOCOLE SERIE (9600 bauds, une ligne = un message termine par \n)
      Arduino -> PC : READY      au demarrage
                      KEY:5      a chaque touche appuyee (0-9, *, #, A, B, C, D)

  CLAVIER : 0-9 = chiffres   * = tout effacer   D = effacer le dernier chiffre   # = valider
            (les touches sont interpretees par l'application, l'Arduino ne fait que les transmettre)

  TEST SANS L'APPLICATION : Moniteur serie de l'IDE (9600 bauds) : chaque touche affiche  KEY:x

  BIBLIOTHEQUE (Outils > Gerer les bibliotheques) :
      "Keypad" (Mark Stanley, Alexander Brevig)
*/

#include <Keypad.h>

// ================================================================ clavier 4x4
const byte LIGNES = 4;
const byte COLONNES = 4;
char touches[LIGNES][COLONNES] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};
byte brochesLignes[LIGNES]     = {9, 8, 7, 6};      // fils 1 a 4 du clavier (lignes R1 a R4)
byte brochesColonnes[COLONNES] = {5, 4, 3, 2};      // fils 5 a 8 du clavier (colonnes C1 a C4)
Keypad clavier = Keypad(makeKeymap(touches), brochesLignes, brochesColonnes, LIGNES, COLONNES);

// ================================================================ programme
void setup() {
  Serial.begin(9600);                               // meme vitesse que la classe Arduino de l'application Qt
  Serial.println("READY");
}

void loop() {
  char touche = clavier.getKey();
  if (touche) {
    Serial.print("KEY:");                           // l'application ecrit la touche dans « Tester »
    Serial.println(touche);
  }
}
