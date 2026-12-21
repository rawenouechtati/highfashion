// chartecartes.h — éléments communs de la charte graphique (référence : module Employés).
//
// Une carte de section = fond crème arrondi, titre en Playfair Display suivi d'un filet fin, puis le
// contenu. C'est la même présentation que Employés (mainwindow.cpp : creerCarteSection) ; ces fonctions
// permettent aux autres modules de reprendre le même titre + filet sans dupliquer le code.
#pragma once

#include <QBoxLayout>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QList>
#include <QVBoxLayout>
#include <QWidget>

namespace Charte {

// Style du titre d'une carte (Playfair Display gras 14 pt, bleu marine).
inline const char *styleTitreCarte()
{
    return "font-family:'Playfair Display'; font-weight:bold; font-size:14pt; color:#1F3A4D;"
           " background:transparent; border:none;";
}

// Filet fin qui suit le titre (même couleur que dans Employés).
inline QFrame *creerFilet()
{
    auto *filet = new QFrame;
    filet->setFixedHeight(1);
    filet->setStyleSheet("background-color:#E2D5BF; border:none;");
    return filet;
}

// Ligne d'en-tête de carte : titre + filet. Avec appliquerStyle = false, le titre garde le style que lui
// donne déjà la feuille de style de sa page (utile pour les pages qui ont un thème clair / sombre).
inline QHBoxLayout *enteteCarte(QLabel *titre, bool appliquerStyle = true, const QString &nomFilet = QString())
{
    auto *ligne = new QHBoxLayout;
    ligne->setContentsMargins(0, 0, 0, 0);
    ligne->setSpacing(14);
    if (appliquerStyle)
        titre->setStyleSheet(styleTitreCarte());
    else if (titre->property("cssClass").isNull())
        titre->setProperty("cssClass", "panelTitle");   // la page donne alors le style du titre (Playfair 14 pt)
    ligne->addWidget(titre);
    QFrame *filet = creerFilet();
    if (!nomFilet.isEmpty()) {
        filet->setObjectName(nomFilet);      // le style du filet vient alors de la feuille de style de la page
        filet->setStyleSheet(QString());
    }
    ligne->addWidget(filet, 1, Qt::AlignVCenter);
    return ligne;
}

// Cherche (récursivement) la mise en page qui contient directement le widget.
inline QLayout *layoutContenant(QLayout *racine, QWidget *w)
{
    if (!racine)
        return nullptr;
    for (int i = 0; i < racine->count(); ++i) {
        QLayoutItem *item = racine->itemAt(i);
        if (item->widget() == w)
            return racine;
        if (QLayout *sous = item->layout())
            if (QLayout *trouve = layoutContenant(sous, w))
                return trouve;
    }
    return nullptr;
}

// Pour un titre déjà placé dans une mise en page (QVBoxLayout, QHBoxLayout ou QGridLayout) : le remplace
// par « titre + filet » au même endroit. Renvoie false si le titre n'est pas directement dans un layout.
inline bool ajouterFilet(QLabel *titre, bool appliquerStyle = true, const QString &nomFilet = QString())
{
    QWidget *parent = titre ? titre->parentWidget() : nullptr;
    QLayout *layout = parent ? layoutContenant(parent->layout(), titre) : nullptr;
    if (!layout)
        return false;
    if (auto *boite = qobject_cast<QBoxLayout *>(layout)) {
        const int index = boite->indexOf(titre);
        if (index < 0)
            return false;
        boite->removeWidget(titre);
        boite->insertLayout(index, enteteCarte(titre, appliquerStyle, nomFilet));
        return true;
    }
    if (auto *grille = qobject_cast<QGridLayout *>(layout)) {
        const int index = grille->indexOf(titre);
        if (index < 0)
            return false;
        int ligne = 0, colonne = 0, nbLignes = 1, nbColonnes = 1;
        grille->getItemPosition(index, &ligne, &colonne, &nbLignes, &nbColonnes);
        grille->removeWidget(titre);
        grille->addLayout(enteteCarte(titre, appliquerStyle, nomFilet), ligne, colonne, nbLignes, nbColonnes);
        return true;
    }
    return false;
}

// Regroupe les widgets d'une mise en page verticale (typiquement titre + sous-titre d'une page) dans une
// carte crème : le titre reste lisible quelle que soit l'image de fond. Le style de la carte (objectName)
// est donné par la feuille de style de la page.
inline QFrame *regrouperEnCarte(QBoxLayout *layout, const QString &nomObjet)
{
    QList<QWidget *> widgets;
    while (layout->count() > 0) {
        QLayoutItem *item = layout->takeAt(0);
        if (QWidget *w = item->widget())
            widgets << w;
        delete item;
    }
    auto *carte = new QFrame;
    carte->setObjectName(nomObjet);
    auto *contenu = new QVBoxLayout(carte);
    contenu->setContentsMargins(18, 8, 18, 8);
    contenu->setSpacing(0);
    for (QWidget *w : widgets)
        contenu->addWidget(w);
    layout->addWidget(carte, 0, Qt::AlignLeft);
    return carte;
}

// Place un widget (un tableau, par exemple) dans une carte avec un titre + filet, à sa place exacte dans la
// mise en page existante (même position, même étirement). La carte porte la propriété cssClass = "card".
inline QFrame *envelopperDansCarte(QWidget *w, const QString &titre, bool appliquerStyle = true,
                                   const QString &nomFilet = QString())
{
    QWidget *parent = w->parentWidget();
    QLayout *layout = parent ? layoutContenant(parent->layout(), w) : nullptr;
    auto *boite = qobject_cast<QBoxLayout *>(layout);
    if (!boite)
        return nullptr;
    const int index = boite->indexOf(w);
    if (index < 0)
        return nullptr;
    const int etirement = boite->stretch(index);
    boite->removeWidget(w);

    auto *carte = new QFrame;
    carte->setProperty("cssClass", "card");
    auto *contenu = new QVBoxLayout(carte);
    contenu->setContentsMargins(20, 16, 20, 14);
    contenu->setSpacing(10);
    contenu->addLayout(enteteCarte(new QLabel(titre), appliquerStyle, nomFilet));
    contenu->addWidget(w, 1);
    boite->insertWidget(index, carte, etirement);
    return carte;
}

} // namespace Charte
