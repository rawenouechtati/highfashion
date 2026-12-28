// Stock.h — règles métier pures (aucun accès à la base ni à l'interface)
#pragma once
#include "Models.h"
#include <QMap>
#include <QStringList>
#include <QVariant>

namespace Stock {

using Errors = QMap<QString, QString>;   // champ -> message d'erreur

inline const QString Disponible = QStringLiteral("Disponible");
inline const QString StockFaible = QStringLiteral("Stock faible");
inline const QString Rupture = QStringLiteral("Rupture");

// --- statut : quantité > seuil -> Disponible ; 0 < quantité <= seuil -> Stock faible ; 0 -> Rupture
QString statusOf(double quantite, double seuil);
int statusRank(const Material &m);          // 0 rupture, 1 faible, 2 disponible
QString statusColor(const QString &status); // couleur du texte
QString statusTint(const QString &status);  // couleur de fond
double valueOf(const Material &m);          // quantité x prix unitaire

// --- unités
QStringList defaultUnits();
bool isIntUnit(const QString &unit);        // pièce, bobine... : quantités entières
// La table MATIERE_PREMIERE enregistre l'unité sans accent (contrainte CK_MP_UNITE : metre, piece, boite...).
QString unitToDb(const QString &unit);      // « mètre » -> « metre »
QString unitFromDb(const QString &unit);    // « metre » -> « mètre »

// --- identifiant : la clé primaire de la table est numérique (ID) ; l'écran affiche « MP-001 ».
QString idLabel(qlonglong number);          // 7 -> « MP-007 »
bool idNumber(const QString &label, qlonglong *out);   // « MP-007 » (ou « 7 ») -> 7 ; false si invalide
// Valeur à lier (bindValue) pour une colonne ID : un int, comme dans les autres modules. Un qlonglong (SQL_BIGINT)
// est refusé par certains pilotes ODBC Oracle (« Optional feature not implemented »).
QVariant dbId(qlonglong number);

// --- formatage (espaces comme séparateurs de milliers, virgule décimale)
QString fmtNum(double n);
QString fmtMoney(double n);                 // 3 décimales (dinar)
QString fmtDate(const QDate &d);
QString normalize(const QString &s);        // minuscules sans accents (recherche)
bool parseNum(const QString &text, double *out);   // accepte la virgule

// --- validation
struct RawMaterial {
    QString id, nom, categorie, fournisseur, quantite, unite, seuil, prix;
};
// La catégorie et le fournisseur sont de simples attributs de la matière (pas de table) : ils sont saisis
// librement dans la fiche (lettres seulement), on ne les compare donc pas à une liste fermée.
Errors validateMaterial(const RawMaterial &raw, bool isNew, bool idAlreadyUsed, Material *out);
QString validateCategory(const QString &name, const QStringList &existing, const QString &ignore);
Errors validateSupplier(const Supplier &s, const QStringList &existingNames, const QString &ignoreName);

// --- estimation de consommation
// Règles de saisie (partagées par les classes et par les formulaires)
bool isName(const QString &s);        // lettres seulement (accents permis), espaces, tiret et apostrophe
bool isPhone(const QString &s);       // chiffres seulement, 8 à 15 chiffres
bool isEmail(const QString &s);       // nom@domaine.ext avec ext : com, tn, fr, net, org, edu, info, gov...
QString namePattern();                // expression pour QRegularExpressionValidator (caractères permis)

Estimate estimate(const Material &m, double days, bool manual, double manualQty, const QString &per,
                  double historySum, int windowDays);

}  // namespace Stock
