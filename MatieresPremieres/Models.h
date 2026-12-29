// Models.h — structures de données simples (pas de logique ici)
#pragma once
#include <QDate>
#include <QMap>
#include <QString>
#include <QVector>

// Une ligne de la table MATIERE_PREMIERE. L'identifiant affiché (« MP-001 ») est calculé à partir de la
// clé primaire numérique ID de la table (voir Stock::idLabel).
struct Material {
    QString id, nom, categorie, fournisseur, unite;
    double quantite = 0, seuil = 0, prix = 0;
};

// Un fournisseur n'a PAS de table : le modèle relationnel valide n'en contient pas. Son nom et ses
// coordonnées sont des colonnes de MATIERE_PREMIERE (FOURNISSEUR, FOURNISSEUR_CONTACT, _TELEPHONE, _EMAIL).
struct Supplier {
    QString nom, contact, telephone, email;
};

// Résultat d'une entrée / sortie de stock. Il n'y a pas d'historique en base : le mouvement modifie
// directement MATIERE_PREMIERE.QUANTITE.
struct Movement {
    QString materialId, nom, unite, type;   // type : "Entrée" ou "Sortie"
    double quantite = 0;
};

// Alerte de stock : calculée à la demande (quantité <= seuil), jamais enregistrée en base.
struct Alert {
    QString materialId, nom, statut, unite, signature;
    double quantite = 0, seuil = 0;
    QDate date;
};

struct CategoryStat {
    QString categorie;
    int refs = 0;
    double value = 0;
    QMap<QString, double> units;   // quantité par unité dans cette catégorie
};

struct Stats {
    int refs = 0, low = 0, out = 0;
    double totalValue = 0;
    QMap<QString, double> byUnit;
    QVector<CategoryStat> byCategory;
    QVector<Material> replenish;   // matières en alerte (faible ou rupture)
};

struct Estimate {
    bool ok = false, noHistory = false, manual = false, sufficient = false;
    QString error;
    Material material;
    int windowDays = 0;
    double sum = 0, daily = 0, days = 0, need = 0, stock = 0, diff = 0, autonomy = 0;
};
