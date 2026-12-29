#ifndef MATIERE_H
#define MATIERE_H

#include "matmodels.h"
#include <QSqlQueryModel>
#include <QString>
#include <QStringList>
#include <QVector>

namespace Mat {

class Matiere
{
    int id = 0;
    QString nom, categorie, fournisseur, unite;
    double quantite = 0, seuil = 0, prix = 0;
    mutable QString erreur_;

public:
    Matiere() = default;
    Matiere(int id, const QString &nom, const QString &categorie, const QString &fournisseur,
            double quantite, const QString &unite, double seuil, double prix);
    explicit Matiere(const Material &m);

    int getId() const { return id; }
    QString getNom() const { return nom; }
    QString getCategorie() const { return categorie; }
    QString getFournisseur() const { return fournisseur; }
    QString getUnite() const { return unite; }
    double getQuantite() const { return quantite; }
    double getSeuil() const { return seuil; }
    double getPrix() const { return prix; }

    void setId(int v) { id = v; }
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
    bool supprimer(int id);

    static QVector<Material> tous(QString *erreur = nullptr);
    static bool changerQuantite(int id, double quantite, QString *erreur = nullptr);
    static bool tableAccessible(QString *erreur = nullptr);
    bool existe(const QString &nom, int ignorerId = 0) const;
    QString erreur() const { return erreur_; }

private:
    bool controler();
};

}

#endif
