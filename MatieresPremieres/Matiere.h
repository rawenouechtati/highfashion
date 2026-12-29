// Matiere.h — classe MODÈLE de l'entité « Matière première » (entité du module, atelier CRUD).
//
// Comme pour Fournisseur : toutes les requêtes SQL de la matière première sont dans cette classe
// C++ (requêtes préparées + bindValue). La page (MaterialsPage) ne fait qu'appeler ajouter(),
// afficher(), modifier() et supprimer().
// Table Oracle : MATIERE_PREMIERE (ID = clé primaire numérique ; CATEGORIE, FOURNISSEUR et les coordonnées du
// fournisseur sont de simples colonnes : le modèle relationnel valide n'a pas d'autre table pour ce module).
// L'identifiant affiché « MP-001 » est calculé à partir de ID (Stock::idLabel).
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
    Database *db_ = nullptr;          // connexion unique réutilisée (non possédée)
    mutable QString erreur_;

public:
    // Constructeurs
    explicit Matiere(Database *db = nullptr) : db_(db) {}
    Matiere(const QString &id, const QString &nom, const QString &categorie, const QString &fournisseur,
            double quantite, const QString &unite, double seuil, double prix, Database *db = nullptr);
    Matiere(const Material &m, Database *db);      // à partir de la structure utilisée par l'interface

    // Getters
    QString getId() const { return id; }
    QString getNom() const { return nom; }
    QString getCategorie() const { return categorie; }
    QString getFournisseur() const { return fournisseur; }
    QString getUnite() const { return unite; }
    double getQuantite() const { return quantite; }
    double getSeuil() const { return seuil; }
    double getPrix() const { return prix; }

    // Setters
    void setId(const QString &v) { id = v; }
    void setNom(const QString &v) { nom = v; }
    void setCategorie(const QString &v) { categorie = v; }
    void setFournisseur(const QString &v) { fournisseur = v; }
    void setUnite(const QString &v) { unite = v; }
    void setQuantite(double v) { quantite = v; }
    void setSeuil(double v) { seuil = v; }
    void setPrix(double v) { prix = v; }

    // Fonctionnalités de base relatives à l'entité Matière première (CRUD)
    bool ajouter();                                        // Create
    QSqlQueryModel *afficher(QObject *parent = nullptr);   // Read : modèle pour un QTableView
    bool modifier();                                       // Update : la matière d'identifiant getId()
    bool supprimer(const QString &id);                     // Delete : refusé si un service utilise la matière

    // Outils
    bool existe(const QString &id) const;
    QString prochainId() const;                            // MP-001, MP-002... (affiché ; la base attribue l'ID réel)
    int nbServices(const QString &id) const;               // services qui utilisent la matière (table UTILISER)
    QString erreur() const { return erreur_; }

private:
    bool controler();                                      // contrôle minimal avant écriture
    bool doublon(qlonglong ignorerId) const;               // même nom chez le même fournisseur ? (UQ_MP_NOM_FOURNISSEUR)
    bool executer(const QString &sql, const QVariantList &valeurs) const;
};

#endif // MATIERE_H
