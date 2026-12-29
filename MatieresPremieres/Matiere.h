#ifndef MATIERE_H
#define MATIERE_H

#include "Models.h"
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QString>
#include <QVariantList>

class Database;

class Matiere
{
    QString id, nom, categorie, fournisseur, unite;
    double quantite = 0, seuil = 0, prix = 0;
    Database *db_ = nullptr;
    mutable QString erreur_;

public:
    explicit Matiere(Database *db = nullptr) : db_(db) {}
    Matiere(const QString &id, const QString &nom, const QString &categorie, const QString &fournisseur,
            double quantite, const QString &unite, double seuil, double prix, Database *db = nullptr);
    Matiere(const Material &m, Database *db);

    QString getId() const { return id; }
    QString getNom() const { return nom; }
    QString getCategorie() const { return categorie; }
    QString getFournisseur() const { return fournisseur; }
    QString getUnite() const { return unite; }
    double getQuantite() const { return quantite; }
    double getSeuil() const { return seuil; }
    double getPrix() const { return prix; }

    void setId(const QString &v) { id = v; }
    void setNom(const QString &v) { nom = v; }
    void setCategorie(const QString &v) { categorie = v; }
    void setFournisseur(const QString &v) { fournisseur = v; }
    void setUnite(const QString &v) { unite = v; }
    void setQuantite(double v) { quantite = v; }
    void setSeuil(double v) { seuil = v; }
    void setPrix(double v) { prix = v; }

    bool ajouter();
    QSqlQueryModel *afficher(QObject *parent = nullptr);
    bool modifier();
    bool supprimer(const QString &id);

    bool existe(const QString &id) const;
    QString prochainId() const;
    int nbServices(const QString &id) const;
    QString erreur() const { return erreur_; }

private:
    bool controler();
    bool doublon(qlonglong ignorerId) const;
    bool executer(const QString &sql, const QVariantList &valeurs) const;
};

#endif
