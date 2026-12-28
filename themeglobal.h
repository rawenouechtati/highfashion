// themeglobal.h — thème jour / nuit commun à toute l'application, et cartes légèrement transparentes.
//
// Principe : chaque module garde ses feuilles de style « claires » d'origine (écrites avec les couleurs de
// la charte). ThemeGlobal surveille les widgets qui reçoivent une feuille de style (filtre d'événements
// sur l'application) et leur applique, selon le mode :
//   - jour  : les fonds crème des grandes cartes (#FFFDF9, #FBF8F1) deviennent légèrement transparents,
//             la photo d'atelier se devine derrière ;
//   - nuit  : chaque couleur claire de la charte est remplacée par son équivalent sombre (fonds, textes,
//             bordures, sélection), les cartes restant légèrement transparentes.
// La feuille d'origine est mémorisée sur le widget : basculer jour <-> nuit repart toujours de l'original.
// Les modules n'ont rien à faire de particulier : ils continuent d'appeler setStyleSheet() comme avant.
#pragma once

#include <QHash>
#include <QColor>
#include <QObject>
#include <QPalette>
#include <QString>

class QApplication;
class QEvent;
class QWidget;
class ThemeSwitch;

class ThemeGlobal : public QObject
{
    Q_OBJECT

public:
    static ThemeGlobal &instance();
    static bool sombre() { return instance().m_sombre; }

    // À appeler une fois dans main(), APRÈS le chargement de la feuille de style de l'application et AVANT
    // la création des fenêtres : lit le choix mémorisé (QSettings « theme/sombre ») et applique le mode.
    static void installer(QApplication &application);

    // Change de mode (et mémorise le choix).
    void definirSombre(bool sombre);

    // Force temporairement le mode jour sans toucher au choix mémorisé : l'écran de connexion garde sa
    // présentation (carte crème sur photo) ; le choix de l'utilisateur est rétabli une fois connecté.
    void forcerClair(bool force);

    // Relie un interrupteur jour / nuit à ce thème : il reflète le mode courant et le change au clic.
    void lier(ThemeSwitch *interrupteur);

    // Feuille de style d'origine (celle écrite par le module) d'un widget, avant toute transformation.
    static QString feuilleOriginale(const QWidget *w);

    // Transparence des grandes cartes (0 = invisible, 255 = opaque), identique de jour et de nuit.
    static constexpr int kAlphaCarte = 226;

    // Pour les widgets qui se dessinent eux-mêmes (paintEvent) : la couleur du mode courant.
    static QColor choisir(const QColor &jour, const QColor &nuit) { return sombre() ? nuit : jour; }

    // Idem à partir d'une couleur claire de la charte : texte, fond de carte/surface ou trait (bordure, repère).
    // En mode jour on renvoie la couleur telle quelle ; en mode nuit, son équivalent sombre.
    static QColor texte(const QString &hexClair);
    static QColor fond(const QString &hexClair);
    static QColor trait(const QString &hexClair);
    static QColor adapter(const QColor &couleurClaire);    // couleur de série d'un graphique (marine -> bleu clair, etc.)

    // Palettes Qt (flèches des listes, info-bulles, widgets sans feuille de style).
    static QPalette paletteClaire();
    static QPalette paletteSombre();

signals:
    void changed(bool sombre);

protected:
    bool eventFilter(QObject *objet, QEvent *evenement) override;

private:
    ThemeGlobal() = default;

    QString transformer(const QString &qss, const QWidget *w) const;
    void inspecter(QWidget *w);              // enregistre / transforme la feuille de style du widget si elle a changé
    void appliquer();                        // palette + feuille de l'application + tous les widgets
    void actualiser();                       // mode effectif = choix mémorisé, sauf si le mode jour est forcé

    bool m_sombre = false;                   // mode effectivement appliqué
    bool m_preference = false;               // choix de l'utilisateur
    bool m_forceClair = false;
    bool m_installe = false;
    bool m_enCours = false;                  // évite de traiter les setStyleSheet faits par nous-mêmes
    QString m_appOriginale;
    QHash<QString, QString> m_memoire;       // feuille transformée -> feuille d'origine
};
