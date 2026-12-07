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
           const QString &tel, const QString &niveau, const QString &statut);

    bool ajouter();
    bool modifier();
    bool supprimer();
    static bool afficher(QSqlQuery &q);   // id, nom, prenom, email, telephone, niveau, statut

    // controle de saisie : retourne false et remplit *message si une valeur est invalide
    bool valider(QString *message = nullptr) const;

    // listes de valeurs autorisees (combos de la fiche client)
    static QStringList niveauxAutorises();   // Bronze, Argent, Or
    static QStringList statutsAutorises();   // Actif, Inactif

    QString derniereErreur() const { return erreur; }

private:
    int id = 0;
    QString nom, prenom, email, tel, niveau, statut;
    QString erreur;
};

#endif // CLIENT_H