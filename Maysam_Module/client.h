#ifndef CLIENT_H
#define CLIENT_H

#include <QString>
#include <QDate>
#include <QSqlQuery>

class Client
{
public:
    Client() {}
    explicit Client(int id) : id(id) {}
    Client(int id, const QString &nom, const QString &prenom, const QString &email,
           const QString &tel, const QString &cin,
           const QDate &naissance = QDate());

    bool ajouter();
    bool modifier();
    bool supprimer();
    static bool afficher(QSqlQuery &q);

    QString derniereErreur() const { return erreur; }

private:
    int id = 0;
    QString nom, prenom, email, tel, cin;
    QDate naissance;
    QString erreur;
};

#endif // CLIENT_H
