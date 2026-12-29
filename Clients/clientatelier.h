#ifndef CLIENTATELIER_H
#define CLIENTATELIER_H

#include <QString>
#include <QDate>
#include <QSqlQuery>

namespace Cli {

class Client
{
public:
    Client() {}
    explicit Client(int id) : id(id) {}
    Client(int id, const QString &nom, const QString &prenom, const QString &email,
           const QString &tel, const QString &cin,
           const QDate &naissance = QDate(),
           const QString &codeAcces = QString());

    bool ajouter();
    bool modifier();
    bool supprimer();
    static bool afficher(QSqlQuery &q);
    static QString genererCode();                    // code d'accès aléatoire (6 chiffres, unique)
    static bool codeExiste(const QString &code);
    static void preparerBase();                      // donne un code d acces aux clients qui n en ont pas
    static QString codePourClient(int idClient);     // code d'accès du client ; généré et enregistré s'il n'en a pas encore

    QString derniereErreur() const { return erreur; }

private:
    int id = 0;
    QString nom, prenom, email, tel, cin;
    QDate naissance;
    QString codeAcces;
    QString erreur;
};

}  // namespace Cli

#endif // CLIENTATELIER_H
