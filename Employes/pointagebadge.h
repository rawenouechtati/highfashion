#ifndef POINTAGEBADGE_H
#define POINTAGEBADGE_H

#include <QWidget>
#include "employe.h"

class QLineEdit;
class QPushButton;
class QLabel;
class QComboBox;
class Arduino;

// Pointage par badge : scenario Arduino "porte a badge" (Employes + Services).
//
//   lecteur RFID (entree)  ->  ligne "BADGE:04A31B2C" envoyee par la carte du lecteur
//   base de donnees        ->  Employe::pointerBadge() inverse la presence (Absent <-> Present)
//   porte (sortie)         ->  la carte de la porte recoit OUVRIR (badge reconnu) ou REFUSER
//
// Deux cartes Arduino distinctes, chacune avec son port : le lecteur (reponse "OK;ENTREE",
// "OK;SORTIE" ou "INCONNU") et la porte (servo). Le numero de badge peut aussi etre saisi a la
// main dans le champ "badge simule" pour tester sans lecteur. Aucune requete SQL ici : tout
// passe par la classe Employe.
class PointageBadge : public QWidget
{
    Q_OBJECT
public:
    explicit PointageBadge(QWidget *parent = nullptr);

    // Ecrit une ligne de retour sous le champ ; erreur = true l'affiche en rouge.
    void afficherMessage(const QString &texte, bool erreur);

public slots:
    // Un badge vient d'etre lu (numero hexadecimal, ex. 04A31B2C ; les ':' et espaces sont ignores).
    Employe::ResultatPointage traiterBadge(const QString &numero);

signals:
    // Emis apres chaque passage de badge (la Vue recharge alors le tableau et affiche le bandeau).
    void pointageEffectue(const Employe &employe, Employe::ResultatPointage resultat,
                          const QString &message);
    // "Attribuer a l'employe selectionne" : la Vue sait quel employe est selectionne.
    void attributionDemandee(const QString &badge);

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void onPasserBadge();
    void onAttribuer();
    void onBasculerPorte();
    void onBasculerLecteur();
    void onLigneLecteur(const QString &ligne);

private:
    bool commanderPorte(const QString &commande);   // envoie OUVRIR / REFUSER ; false si carte absente
    void afficherEtatPorte(const QString &texte, bool ok);
    void afficherEtatLecteur(const QString &texte, bool ok);
    void remplirPorts(QComboBox *combo);
    static QString connecterCarte(Arduino *carte, const Arduino *autre, const QComboBox *combo,
                                  const QString &nom, bool *ok);
    static QString portChoisi(const QComboBox *combo);

    QLineEdit   *m_champBadge = nullptr;
    QPushButton *m_btnPasser = nullptr;
    QPushButton *m_btnAttribuer = nullptr;
    QLabel      *m_lblMessage = nullptr;
    QWidget     *m_zoneCartes = nullptr;            // zone repliable : lecteur + porte
    QPushButton *m_btnCartes = nullptr;
    QLabel      *m_lblLecteur = nullptr;
    QComboBox   *m_comboLecteur = nullptr;
    QPushButton *m_btnLecteur = nullptr;
    QLabel      *m_lblPorte = nullptr;
    QComboBox   *m_comboPort = nullptr;
    QPushButton *m_btnPorte = nullptr;
    Arduino     *m_lecteur = nullptr;               // carte du lecteur RFID
    Arduino     *m_arduino = nullptr;               // carte de la porte (servo)
};

#endif // POINTAGEBADGE_H
