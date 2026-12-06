#ifndef THEMECLAIR_H
#define THEMECLAIR_H

class QApplication;

// Style de l'application : Fusion avec une palette CLAIRE imposee.
// Sans cela, Qt 6.5+ reprend le mode sombre de Windows : le texte devient blanc alors que les
// feuilles de style forcent des fonds blancs/creme (texte invisible tant qu'une ligne n'est pas
// selectionnee). A appeler une fois, avant d'appliquer la feuille de style de l'application.
namespace ThemeClair {
void appliquer(QApplication &application);
}

#endif // THEMECLAIR_H
