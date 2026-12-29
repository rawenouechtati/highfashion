#ifndef FOURNISSEUR_H
#define FOURNISSEUR_H

#include "Stock.h"
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QString>
#include <QStringList>
#include <QVariantList>

class Database;

class Fournisseur
{
    QString nom, contact, telephone, email;
    QString ancienNom;
    Database *db_ = nullptr;
    mutable QString erreur_;

public:
    explicit Fournisseur(Database *db = nullptr) : db_(db) {}
    Fournisseur(const QString &nom, const QString &contact, const QString &telephone,
                const QString &email, Database *db = nullptr);

    QString getNom() const { return nom; }
    QString getContact() const { return contact; }
    QString getTelephone() const { return telephone; }
    QString getEmail() const { return email; }

    void setNom(const QString &n) { nom = n; }
    void setContact(const QString &c) { contact = c; }
    void setTelephone(const QString &t) { telephone = t; }
    void setEmail(const QString &e) { email = e; }
    void setAncienNom(const QString &n) { ancienNom = n; }

    Stock::Errors verifier() const;

    QSqlQueryModel *afficher(QObject *parent = nullptr);
    bool modifier();

    int nbMatieres(const QString &nom) const;
    QStringList noms() const;
    QString erreur() const { return erreur_; }

private:
    bool executer(const QString &sql, const QVariantList &valeurs) const;
    QSqlQuery requete() const;
};

#endif
