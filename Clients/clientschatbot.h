// clientschatbot.h — assistant de l'atelier (onglet « Assistant IA » du module Clients).
//
// L'assistant est destiné aux EMPLOYÉS et au GÉRANT, pas aux clients : il aide à retrouver un client,
// à consulter ses points / son niveau / son anniversaire, à préparer des recommandations, à lire les
// statistiques de la clientèle et à retrouver comment faire une opération dans l'application.
// Les mêmes règles de recommandation servent au bloc « Recommandations » du module (AssistantIA::recommander).
#ifndef CLIENTSCHATBOT_H
#define CLIENTSCHATBOT_H

#include <QDialog>
#include <QDate>
#include <QList>
#include <QString>
#include <QNetworkAccessManager>
#include <QJsonArray>

class QTextBrowser;
class QLineEdit;
class QPushButton;
class QComboBox;
class QLabel;

namespace Cli {

// Informations d'un client (lues dans le tableau de l'application)
struct ClientInfo
{
    bool    connu = false;
    int     id = 0;
    QString nom;                              // « Prénom Nom » (affichage)
    QString prenom, famille;
    QString email, tel, cin, code, niveau;    // code = code d'accès (clavier Arduino)
    int     points = 0;
    QDate   naissance;

    int age(const QDate &jour = QDate::currentDate()) const;     // -1 si la date de naissance est inconnue
};

namespace AssistantIA
{
// ---- anniversaires ----
int     reductionAnniversaire(const QString &niveau);          // en %
QString codeAnniversaire(const ClientInfo &c);
bool    estAnniversaire(const ClientInfo &c, const QDate &jour = QDate::currentDate());
QString texteAnniversaire(const ClientInfo &c);                // note pour l'employé : réduction à proposer

// ---- recommandations (même calcul pour le bloc Recommandations et pour l'assistant) ----
struct Recommandation
{
    int     modele = 0;       // 0 New Look, 1 Robe du soir, 2 Robe corolle, 3 Ensemble (= Demo3DDialog)
    QString nom, maison;
    int     prix = 0;         // DT
    int     taux = 0;         // correspondance avec le profil du client, en %
    QString raison;           // « dans le budget · adaptée à son âge »
};
int     budgetEstime(const ClientInfo &c);                     // DT, d'après le niveau et les points
QString profil(const ClientInfo &c);                           // « Argent · 240 points · 34 ans · budget estimé 3 400 DT »
QList<Recommandation> recommander(const ClientInfo &c);        // les 4 modèles, du plus au moins adapté

// ---- assistant intégré (hors ligne) ----
// courant : client sélectionné ; mis à jour quand la question désigne un autre client (nom, e-mail, CIN...)
QString repondreLocal(const QString &question, ClientInfo &courant, const QList<ClientInfo> &tous);
QString connaissances();                                       // informations de l'atelier (pour l'IA locale)
}

// Fenêtre de discussion avec l'assistant de l'atelier
class ChatDialog : public QDialog
{
public:
    ChatDialog(const QList<ClientInfo> &clients, int indexSelection, QWidget *parent = nullptr);
    void integrer();                       // mode « page » : intégré dans la fenêtre principale

protected:
    void reject() override;                // Échap ne ferme pas la page intégrée

private:
    bool m_integre = false;
    struct Message { QString role; QString texte; };

    void    ajouterMessage(bool bot, const QString &texte);
    void    memoriser(const QString &role, const QString &texte);
    void    envoyer(const QString &brut);
    void    repondreOllama(const QString &texte);      // IA locale gratuite (Ollama), sans clé
    QJsonArray historique() const;                     // derniers messages au format JSON
    void    afficherReponse(const QString &reponse);
    QString salutation() const;
    QString promptSysteme() const;

    QList<ClientInfo> m_clients;
    ClientInfo        m_courant;
    QList<Message>    m_hist;
    QList<QPair<bool, QString>> m_affiches;   // messages affiches (bot ?, texte) : reaffiches au changement jour / nuit
    bool              m_occupe = false;

    QTextBrowser *m_chat = nullptr;
    QLineEdit    *m_saisie = nullptr;
    QPushButton  *m_envoyer = nullptr;
    QComboBox    *m_mode = nullptr;
    QLineEdit    *m_modele = nullptr;
    QLabel       *m_etat = nullptr;
    QNetworkAccessManager m_net;
};

}  // namespace Cli

#endif // CLIENTSCHATBOT_H
