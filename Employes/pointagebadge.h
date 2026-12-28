#ifndef POINTAGEBADGE_H
#define POINTAGEBADGE_H

#include <QWidget>
#include <QSet>
#include <QString>
#include "employe.h"

class QLineEdit;
class QPushButton;
class QLabel;
class QComboBox;
class QTimer;
class QPlainTextEdit;
class Arduino;

// Pointage par badge : scenario Arduino "porte a badge" (Employes + Services).
//
//   lecteur RFID (entree)  ->  ligne "BADGE:04A31B2C" envoyee par la carte du lecteur
//   base de donnees        ->  Employe::pointerBadge() inverse la presence (Absent <-> Present)
//   porte (sortie)         ->  la carte de la porte recoit OUVRIR (badge reconnu) ou REFUSER
//
// Deux cartes Arduino distinctes : le lecteur (reponse "OK;ENTREE", "OK;SORTIE" ou "INCONNU") et
// la porte (servo). Elles se connectent toutes seules, sans rien afficher : toutes les 2,5 s, une
// carte branchee et libre est testee en lui envoyant FERMER ; celle qui repond OK est la porte
// (sketch porte_badge_maysam), toute autre carte est le lecteur. Un debranchement est suivi d'une
// reconnexion automatique. Ctrl+Maj+A affiche (depannage) les ports et les boutons manuels.
// Le numero de badge peut aussi etre saisi a la main dans le champ "badge simule" pour tester
// sans lecteur. Aucune requete SQL ici : tout passe par la classe Employe.
class PointageBadge : public QWidget
{
    Q_OBJECT
public:
    explicit PointageBadge(QWidget *parent = nullptr);
    ~PointageBadge() override;

    // Ecrit une ligne de retour sous le champ ; erreur = true l'affiche en rouge.
    void afficherMessage(const QString &texte, bool erreur);

    // Rend le port s'il est utilise par le lecteur ou la porte (il va servir a la borne du module Evenements).
    void libererPort(const QString &port);

public slots:
    // Un badge vient d'etre lu (numero hexadecimal, ex. 04A31B2C ; les ':' et espaces sont ignores).
    Employe::ResultatPointage traiterBadge(const QString &numero);

signals:
    // Emis apres chaque passage de badge (la Vue recharge alors le tableau et affiche le bandeau).
    void pointageEffectue(const Employe &employe, Employe::ResultatPointage resultat,
                          const QString &message);
    // "Attribuer a l'employe selectionne" : la Vue sait quel employe est selectionne.
    void attributionDemandee(const QString &badge);
    // La carte prise pour le lecteur a envoye "PASSAGE" : c'est la borne de comptage (module Evenements).
    void borneDetectee(const QString &port);

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void onPasserBadge();
    void onAttribuer();
    void onBasculerPorte();
    void onBasculerLecteur();
    void onLigneLecteur(const QString &ligne);
    void update_label();                            // lecteur : donnees recues (readyRead), comme dans l'atelier
    void update_label_porte();                      // porte : reponses de la carte (readyRead)
    void scruterCartes();                           // connexion automatique des deux cartes
    void onTesterPorte();                           // depannage : ouvre la porte sans passer par la base

private:
    bool commanderPorte(const QString &commande);   // envoie OUVRIR / REFUSER ; false si carte absente
    void sonderPorte(const QString &port);          // ouvre le port et demande FERMER : OK = la porte
    static void journaliserConnexion(int ret, Arduino *carte);   // messages de l'atelier (0 / 1 / -1)
    void poserQuestion();
    // estPorte : la carte a repondu OK. Sinon, silencieuse = aucun message reconnaissable : la carte est gardee
    // comme porte « non confirmee » (les commandes lui sont envoyees quand meme) ; non silencieuse = c'est un lecteur.
    void conclureSonde(bool estPorte, bool silencieuse = false);
    // La carte gardee comme porte envoie des badges (ou PASSAGE) : c'etait en fait le lecteur (ou la borne).
    void echangerEnLecteur(const QByteArray &premiereLigne);
    void traiterLigneLecteur(const QByteArray &data);
    // Les deux cartes echangent leur role (celle prise pour le lecteur est la porte, et inversement).
    void permuterCartes(bool porteConfirmee);
    void journaliser(const QString &sens, const QString &port, const QByteArray &texte);
    void ecrirePorte(const QByteArray &ligne);       // ecrit sur la carte de la porte (+ journal)
    void afficherEtatPorte(const QString &texte, bool ok);
    void afficherEtatLecteur(const QString &texte, bool ok);
    void majEtat();                                 // ligne d'etat toujours visible : porte / lecteur
    void traiterBadgeLecteur(const QString &brut);  // badge envoye par la carte du lecteur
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
    QPushButton *m_btnTesterPorte = nullptr;
    QLabel      *m_lblEtat = nullptr;               // « Porte : connectee (COM3) · Lecteur : non connecte »
    Arduino     *m_lecteur = nullptr;               // carte du lecteur RFID
    Arduino     *m_arduino = nullptr;               // carte de la porte (servo)

    // Connexion automatique : une seule carte est testee a la fois.
    enum class Sonde { Aucune, Attente, Question };
    Sonde        m_sonde = Sonde::Aucune;
    QString      m_portSonde;
    int          m_essaisSonde = 0;                 // FERMER envoyes a la carte testee (3 essais avant de conclure)
    QString      m_portLecteurAttendu;              // carte reconnue comme lecteur dont l'ouverture est a reessayer
    QString      m_dernierBadge;                    // dernier numero recu du lecteur (ligne d'etat)
    QSet<QString> m_portsRefuses;                   // cartes deja testees : on ne les reteste pas
    QTimer      *m_minuterieCartes = nullptr;       // relance la recherche toutes les 2,5 s
    QTimer      *m_delaiSonde = nullptr;            // delai de reponse de la carte testee
    bool         m_porteNonConfirmee = false;       // carte gardee comme porte alors qu'elle n'a jamais repondu OK
    QByteArray   m_dernierRecuPorte;                // derniere ligne recue de cette carte (aide au diagnostic)
    QPlainTextEdit *m_journal = nullptr;            // echanges avec les cartes (zone de depannage)
    bool         m_automatique = true;              // faux apres un clic sur un bouton manuel
};

#endif // POINTAGEBADGE_H
