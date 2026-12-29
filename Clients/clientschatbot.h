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
struct ClientInfo
{
    bool    connu = false;
    int     id = 0;
    QString nom;
    QString prenom, famille;
    QString email, tel, cin, code, niveau;
    int     points = 0;
    QDate   naissance;

    int age(const QDate &jour = QDate::currentDate()) const;
};

namespace AssistantIA
{
int     reductionAnniversaire(const QString &niveau);
QString codeAnniversaire(const ClientInfo &c);
bool    estAnniversaire(const ClientInfo &c, const QDate &jour = QDate::currentDate());
QString texteAnniversaire(const ClientInfo &c);

struct Recommandation
{
    int     modele = 0;
    QString nom, maison;
    int     prix = 0;
    int     taux = 0;
    QString raison;
};
int     budgetEstime(const ClientInfo &c);
QString profil(const ClientInfo &c);
QList<Recommandation> recommander(const ClientInfo &c);

QString repondreLocal(const QString &question, ClientInfo &courant, const QList<ClientInfo> &tous);
QString connaissances();
}

class ChatDialog : public QDialog
{
public:
    ChatDialog(const QList<ClientInfo> &clients, int indexSelection, QWidget *parent = nullptr);
    void integrer();

protected:
    void reject() override;

private:
    bool m_integre = false;
    struct Message { QString role; QString texte; };

    void    ajouterMessage(bool bot, const QString &texte);
    void    memoriser(const QString &role, const QString &texte);
    void    envoyer(const QString &brut);
    void    repondreOllama(const QString &texte);
    QJsonArray historique() const;
    void    afficherReponse(const QString &reponse);
    QString salutation() const;
    QString promptSysteme() const;

    QList<ClientInfo> m_clients;
    ClientInfo        m_courant;
    QList<Message>    m_hist;
    QList<QPair<bool, QString>> m_affiches;
    bool              m_occupe = false;

    QTextBrowser *m_chat = nullptr;
    QLineEdit    *m_saisie = nullptr;
    QPushButton  *m_envoyer = nullptr;
    QComboBox    *m_mode = nullptr;
    QLineEdit    *m_modele = nullptr;
    QLabel       *m_etat = nullptr;
    QNetworkAccessManager m_net;
};

}

#endif
