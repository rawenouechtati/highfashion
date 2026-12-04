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
    QString nom, email, tel, cin, niveau;
    int     points = 0;
    QDate   naissance;
};

namespace AssistantIA
{
int     reductionAnniversaire(const QString &niveau);          // en %
QString codeAnniversaire(const ClientInfo &c);
bool    estAnniversaire(const ClientInfo &c, const QDate &jour = QDate::currentDate());
QString texteAnniversaire(const ClientInfo &c);                // message + code de réduction
QString repondreLocal(const QString &question, const ClientInfo &c);   // assistant intégré
QString connaissances();                                       // base de connaissances de l'atelier
}

// Fenêtre de discussion avec l'assistant virtuel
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
    bool    identifier(const QString &texte, bool &cinInconnu);

    QList<ClientInfo> m_clients;
    ClientInfo        m_courant;
    QList<Message>    m_hist;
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
