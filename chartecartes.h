#pragma once

#include <QBoxLayout>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QList>
#include <QVBoxLayout>
#include <QWidget>

namespace Charte {
inline const char *styleTitreCarte()
{
    return "font-family:'Playfair Display'; font-weight:bold; font-size:14pt; color:#1F3A4D;"
           " background:transparent; border:none;";
}

inline QFrame *creerFilet()
{
    auto *filet = new QFrame;
    filet->setFixedHeight(1);
    filet->setStyleSheet("background-color:#E2D5BF; border:none;");
    return filet;
}

inline QHBoxLayout *enteteCarte(QLabel *titre, bool appliquerStyle = true, const QString &nomFilet = QString())
{
    auto *ligne = new QHBoxLayout;
    ligne->setContentsMargins(0, 0, 0, 0);
    ligne->setSpacing(14);
    if (appliquerStyle)
        titre->setStyleSheet(styleTitreCarte());
    else if (titre->property("cssClass").isNull())
        titre->setProperty("cssClass", "panelTitle");
    ligne->addWidget(titre);
    QFrame *filet = creerFilet();
    if (!nomFilet.isEmpty()) {
        filet->setObjectName(nomFilet);
        filet->setStyleSheet(QString());
    }
    ligne->addWidget(filet, 1, Qt::AlignVCenter);
    return ligne;
}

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

}
