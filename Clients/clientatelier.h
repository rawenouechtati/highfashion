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
    static QString genererCode();
    static bool codeExiste(const QString &code);
    static void preparerBase();
    static QString codePourClient(int idClient);

    QString derniereErreur() const { return erreur; }

private:
    int id = 0;
    QString nom, prenom, email, tel, cin;
    QDate naissance;
    QString codeAcces;
    QString erreur;
};

}

#endif
