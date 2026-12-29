// Database.h — couche d'accès aux données du module Matières premières.
//
// Le module n'utilise QU'UNE SEULE table du modèle relationnel validé : MATIERE_PREMIERE
// (+ UTILISER et SERVICE en lecture seule, pour estimer la consommation).
// Il ne crée ni ne modifie aucune table : la base est construite par le script SQL de l'équipe.
//   - catégorie et fournisseur sont de simples colonnes de MATIERE_PREMIERE (pas de table) ;
//   - les coordonnées du fournisseur (contact, téléphone, e-mail) sont 3 colonnes ajoutées à la même table ;
//   - pas d'historique de mouvements ni d'alertes enregistrées : une entrée / sortie modifie directement
//     QUANTITE, et les alertes sont calculées à la volée (quantité comparée au seuil d'alerte).
#pragma once
#include "Models.h"
#include "Stock.h"
#include <QMap>
#include <QObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStringList>
#include <QVariantList>

class Database : public QObject
{
    Q_OBJECT
public:
    explicit Database(QObject *parent = nullptr);
    ~Database() override;

    // Ouvre la base.
    //   "shared" / "odbc" -> emprunte la connexion Oracle ouverte par SmartStitch (source ODBC de l'équipe) ;
    //   ":memory:" ou fichier .sqlite -> SQLite (tests / base temporaire de secours uniquement).
    bool open(const QString &target, QString *error = nullptr);
    static QString defaultTarget();       // cible Oracle par défaut
    QString lastError() const { return lastError_; }   // dernier message d'erreur SQL (vide si succès)

    // Connexion unique (patron Singleton) réutilisée par les classes entités (Matiere, Fournisseur)
    QSqlDatabase connection() const { return db_; }
    bool isOracle() const { return oracle_; }
    void reportError(const QSqlQuery &q) const { noteError(q, q.lastQuery()); }
    void notifyChanged() { finishChange(); }          // à appeler après une modification des données

    // --- matières premières
    QVector<Material> materials() const;
    bool getMaterial(const QString &id, Material *out) const;
    bool materialExists(const QString &id) const;
    // Ajout / modification / suppression / identifiant suivant : voir la classe Matiere (Matiere.h)

    // --- catégories (simple attribut de la matière : elles existent tant qu'une matière les utilise)
    QStringList categories() const;             // catégories utilisées par au moins une matière
    QStringList categorySuggestions() const;    // + liste de départ (Tissu, Fil...) proposée dans la fiche
    int categoryUsage(const QString &name) const;
    bool renameCategory(const QString &oldName, const QString &newName);   // met à jour toutes les matières

    // --- fournisseurs (simple attribut de la matière, avec 3 colonnes de coordonnées)
    QVector<Supplier> suppliers() const;
    QStringList supplierNames() const;
    Supplier supplierInfo(const QString &name) const;   // coordonnées déjà enregistrées (vides si inconnu)
    int supplierUsage(const QString &name) const;
    // Modification : voir la classe Fournisseur (Fournisseur.h)

    // --- entrée / sortie de stock : valide, puis met à jour QUANTITE (et STATUT) de la matière.
    // Retourne les erreurs par champ (vide = succès).
    Stock::Errors recordMovement(const QString &materialId, const QString &type, const QString &quantityText,
                                 Movement *out = nullptr);
    // Quantité de la matière utilisée par les services démarrés sur les « windowDays » derniers jours
    // (tables UTILISER + SERVICE). Sert à l'estimation de consommation et à la prévision de rupture.
    double consumedSum(const QString &materialId, int windowDays) const;

    // --- alertes (calculées : une par matière en stock faible ou en rupture)
    QVector<Alert> alerts() const;
    int alertCount() const;
    void refreshAlerts();

    // --- statistiques
    Stats stats() const;

    // --- jeu de démonstration
    bool isDemo() const;       // des matières de démonstration sont-elles présentes ?
    void loadDemo();           // AJOUTE les matières de démonstration (sans rien supprimer)
    int clearAll();            // supprime les matières non utilisées par un service ; retourne le nombre conservé

signals:
    void changed();                                  // toute modification des données
    void alertsCreated(const QVector<Alert> &alerts);  // nouvelles alertes uniquement

private:
    bool exec(const QString &sql, const QVariantList &args = {}) const;   // requête préparée + paramètres liés
    bool run(QSqlQuery &q, const QString &sql = QString()) const;        // exécute (et journalise l'erreur éventuelle)
    void noteError(const QSqlQuery &q, const QString &sql) const;
    bool checkSchema();
    QVector<Alert> liveAlerts() const;
    QVector<Alert> syncAlerts();
    void finishChange();   // recalcule les alertes puis émet changed()

    QSqlDatabase db_;
    QString conn_;
    bool oracle_ = false;               // true : Oracle via ODBC ; false : SQLite
    bool ownsConnection_ = false;       // false quand on emprunte la connexion Oracle partagée
    mutable QString lastError_;
    mutable int consumptionTables_ = -1;   // -1 inconnu, 0 UTILISER/SERVICE absentes, 1 présentes
    QMap<QString, QPair<QString, QDate>> alertState_;   // matière -> (signature, date de l'alerte)
};
