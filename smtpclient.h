#ifndef SMTPCLIENT_H
#define SMTPCLIENT_H

#include <QString>

class QWidget;

// Parametres du serveur SMTP (enregistres dans QSettings)
struct SmtpConfig {
    QString hote = "smtp.gmail.com";
    int port = 587;                 // 465 = SSL direct, 587 = STARTTLS
    QString utilisateur;
    QString motDePasse;             // Gmail : "mot de passe d'application"
    QString expediteur;             // adresse "From" (par defaut = utilisateur)

    bool complete() const { return !hote.isEmpty() && port > 0 && !utilisateur.isEmpty() && !motDePasse.isEmpty(); }
};

// Envoi direct d'un e-mail par SMTP (sans passer par Outlook / mailto:)
class SmtpClient
{
public:
    static SmtpConfig charger();
    static void enregistrer(const SmtpConfig &c);
    // Fenetre de saisie des parametres SMTP. Retourne true si l'utilisateur valide.
    static bool configurer(QWidget *parent);
    // Envoie un e-mail texte (UTF-8). Retourne false et remplit "erreur" en cas d'echec.
    static bool envoyer(const SmtpConfig &c, const QString &destinataire,
                        const QString &sujet, const QString &corps, QString &erreur);
};

#endif // SMTPCLIENT_H