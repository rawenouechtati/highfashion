#ifndef CLIENT_H
#define CLIENT_H

#include <QString>
#include <QStringList>
#include <QSqlQuery>

class Client
{
public:
    Client() {}
    explicit Client(int id) : id(id) {}
    Client(int id, const QString &nom, const QString &prenom, const QString &email,
           const QString &tel, const QString &niveau = "Bronze", const QString &statut = "Actif");

    bool valider(QString *message = nullptr) const;

    bool ajouter();
    bool modifier();
    bool supprimer();
    static bool afficher(QSqlQuery &q);

    static QStringList niveauxAutorises();
    static QStringList statutsAutorises();

    QString derniereErreur() const { return erreur; }

private:
    int id = 0;
    QString nom, prenom, email, tel, niveau = "Bronze", statut = "Actif";
    QString erreur;
};

#endif
