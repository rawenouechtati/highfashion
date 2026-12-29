#ifndef SMTPCLIENT_H
#define SMTPCLIENT_H

#include <QString>

class QWidget;

struct SmtpConfig {
    QString hote = "smtp.gmail.com";
    int port = 587;
    QString utilisateur;
    QString motDePasse;
    QString expediteur;

    bool complete() const { return !hote.isEmpty() && port > 0 && !utilisateur.isEmpty() && !motDePasse.isEmpty(); }
};

class SmtpClient
{
public:
    static SmtpConfig charger();
    static void enregistrer(const SmtpConfig &c);
    static bool configurer(QWidget *parent);
    static bool envoyer(const SmtpConfig &c, const QString &destinataire,
                        const QString &sujet, const QString &corps, QString &erreur);
};

#endif
