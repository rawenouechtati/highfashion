// Fournisseur.h — classe MODÈLE de l'entité « Fournisseur » (atelier CRUD, architecture Modèle-Vue).
//
// Règle de l'atelier : AUCUNE requête SQL derrière un bouton. Toutes les requêtes du fournisseur
// sont ici, dans cette classe C++ ; l'interface (Pages.cpp / SuppliersPage) ne fait qu'appeler
// afficher() et modifier().
//
// Le modèle relationnel validé n'a PAS de table FOURNISSEUR : le fournisseur est un attribut de la matière
// première. Son nom (FOURNISSEUR) et ses coordonnées (FOURNISSEUR_CONTACT, FOURNISSEUR_TELEPHONE,
// FOURNISSEUR_EMAIL) sont des colonnes de MATIERE_PREMIERE. Un fournisseur existe donc dès qu'une matière
// lui est rattachée (il se crée en saisissant son nom dans la fiche de la matière) ; ici on affiche la liste
// des fournisseurs et on modifie leurs coordonnées / leur nom pour toutes leurs matières à la fois.
// La connexion unique à la base (patron Singleton) est celle de la classe Database : on la réutilise.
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
    QString ancienNom;                // nom actuellement enregistré (vide = fournisseur non encore enregistré)
    Database *db_ = nullptr;          // connexion unique réutilisée (non possédée)
    mutable QString erreur_;          // dernier message d'erreur compréhensible

public:
    // Constructeurs
    explicit Fournisseur(Database *db = nullptr) : db_(db) {}
    Fournisseur(const QString &nom, const QString &contact, const QString &telephone,
                const QString &email, Database *db = nullptr);

    // Getters
    QString getNom() const { return nom; }
    QString getContact() const { return contact; }
    QString getTelephone() const { return telephone; }
    QString getEmail() const { return email; }

    // Setters
    void setNom(const QString &n) { nom = n; }
    void setContact(const QString &c) { contact = c; }
    void setTelephone(const QString &t) { telephone = t; }
    void setEmail(const QString &e) { email = e; }
    void setAncienNom(const QString &n) { ancienNom = n; }   // nom sous lequel il est enregistré (clé de la modification)

    // Contrôle de saisie (dans le code C++) : retourne les erreurs par champ, vide = valide.
    // Le nom actuel (ancienNom) est ignoré pour le test de doublon.
    Stock::Errors verifier() const;

    // Fonctionnalités relatives à l'entité Fournisseur
    QSqlQueryModel *afficher(QObject *parent = nullptr);   // Read  : modèle pour un QTableView
    bool modifier();                                 // Update : nom + coordonnées sur toutes les matières du fournisseur

    // Outils
    int nbMatieres(const QString &nom) const;        // nombre de matières premières liées
    QStringList noms() const;                        // tous les noms existants
    QString erreur() const { return erreur_; }       // message de la dernière opération échouée

private:
    bool executer(const QString &sql, const QVariantList &valeurs) const;   // requête préparée + bindValue
    QSqlQuery requete() const;
};

#endif // FOURNISSEUR_H
