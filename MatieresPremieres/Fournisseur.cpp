// Fournisseur.cpp — requêtes SQL de l'entité Fournisseur (toutes préparées, valeurs liées par bindValue).
#include "Fournisseur.h"
#include "Database.h"
#include <QSqlError>

Fournisseur::Fournisseur(const QString &nom, const QString &contact, const QString &telephone,
                         const QString &email, Database *db)
    : nom(nom), contact(contact), telephone(telephone), email(email), db_(db)
{
}

QSqlQuery Fournisseur::requete() const
{
    return QSqlQuery(db_->connection());   // toujours la connexion unique de l'application
}

// --- Exécute une requête préparée. Les valeurs ne sont JAMAIS concaténées dans le SQL
//     (protection contre l'injection SQL) : on met des « ? » puis on lie les valeurs.
bool Fournisseur::executer(const QString &sql, const QVariantList &valeurs) const
{
    QSqlQuery query = requete();
    query.prepare(sql);                              // 1. préparer
    for (const QVariant &v : valeurs)
        query.addBindValue(v);                       // 2. lier les valeurs
    if (!query.exec()) {                             // 3. exécuter
        db_->reportError(query);
        erreur_ = query.lastError().text();
        return false;
    }
    return true;
}

// --- Contrôle de saisie ---------------------------------------------------------------------
Stock::Errors Fournisseur::verifier() const
{
    Supplier s{nom.trimmed(), contact.trimmed(), telephone.trimmed(), email.trimmed()};
    QString ancienNom;                       // nom actuel en base (ignoré pour le test de doublon)
    if (id > 0 && db_) {
        QSqlQuery query = requete();
        query.prepare("SELECT nom FROM MP_SUPPLIERS WHERE id = ?");
        query.addBindValue(id);
        if (query.exec() && query.next()) ancienNom = query.value(0).toString();
    }
    return Stock::validateSupplier(s, noms(), ancienNom);   // nom obligatoire/unique, téléphone, e-mail
}

QStringList Fournisseur::noms() const
{
    QStringList liste;
    if (!db_) return liste;
    QSqlQuery query = requete();
    if (query.exec("SELECT nom FROM MP_SUPPLIERS ORDER BY id"))
        while (query.next()) liste << query.value(0).toString();
    return liste;
}

int Fournisseur::idDuNom(const QString &n) const
{
    if (!db_) return 0;
    QSqlQuery query = requete();
    query.prepare("SELECT id FROM MP_SUPPLIERS WHERE nom = ?");
    query.addBindValue(n);
    return (query.exec() && query.next()) ? query.value(0).toInt() : 0;
}

int Fournisseur::nbMatieres(int i) const
{
    if (!db_) return 0;
    QSqlQuery query = requete();
    query.prepare("SELECT COUNT(*) FROM MP_MATERIALS WHERE fournisseur_id = ?");
    query.addBindValue(i);
    return (query.exec() && query.next()) ? query.value(0).toInt() : 0;
}

// --- Create : Ajouter -----------------------------------------------------------------------
// L'id est généré par la base (séquence + déclencheur sous Oracle) ; on le relit pour l'objet.
bool Fournisseur::ajouter()
{
    erreur_.clear();
    if (!db_) { erreur_ = "Aucune connexion à la base de données."; return false; }
    if (!verifier().isEmpty()) { erreur_ = "Saisie invalide."; return false; }

    const bool ok = executer(db_->isOracle()
                                 ? "INSERT INTO MP_SUPPLIERS (id, nom, contact, telephone, email) VALUES (MP_SUPPLIERS_SEQ.NEXTVAL, ?, ?, ?, ?)"
                                 : "INSERT INTO MP_SUPPLIERS (nom, contact, telephone, email) VALUES (?, ?, ?, ?)",
                             {nom.trimmed(), contact.trimmed(), telephone.trimmed(), email.trimmed()});
    if (ok) {
        id = idDuNom(nom.trimmed());
        db_->notifyChanged();                    // prévient les pages : la liste est rafraîchie
    }
    return ok;
}

// --- Read : Afficher ------------------------------------------------------------------------
// Retourne un modèle (QSqlQueryModel) à brancher sur un QTableView : ui->tableView->setModel(F.afficher()).
// Colonne 0 = id (clé primaire, masquée par la page) ; dernière colonne = nombre de matières liées.
QSqlQueryModel *Fournisseur::afficher(QObject *parent)
{
    auto *model = new QSqlQueryModel(parent);
    if (!db_) return model;
    model->setQuery("SELECT s.id, s.nom, s.contact, s.telephone, s.email, "
                    "(SELECT COUNT(*) FROM MP_MATERIALS m WHERE m.fournisseur_id = s.id) "
                    "FROM MP_SUPPLIERS s ORDER BY s.id",
                    db_->connection());
    if (model->lastError().isValid()) erreur_ = model->lastError().text();
    model->setHeaderData(0, Qt::Horizontal, QObject::tr("ID"));
    model->setHeaderData(1, Qt::Horizontal, QObject::tr("Nom"));
    model->setHeaderData(2, Qt::Horizontal, QObject::tr("Contact"));
    model->setHeaderData(3, Qt::Horizontal, QObject::tr("Téléphone"));
    model->setHeaderData(4, Qt::Horizontal, QObject::tr("E-mail"));
    model->setHeaderData(5, Qt::Horizontal, QObject::tr("Matières"));
    return model;
}

// --- Update : Modifier ----------------------------------------------------------------------
// Le fournisseur est identifié par son id. Les matières pointent vers l'id (clé étrangère) : renommer
// le fournisseur ne demande donc aucune autre modification.
bool Fournisseur::modifier()
{
    erreur_.clear();
    if (!db_) { erreur_ = "Aucune connexion à la base de données."; return false; }
    if (id <= 0) { erreur_ = "Aucun fournisseur sélectionné."; return false; }
    if (!verifier().isEmpty()) { erreur_ = "Saisie invalide."; return false; }

    const bool ok = executer("UPDATE MP_SUPPLIERS SET nom = ?, contact = ?, telephone = ?, email = ? WHERE id = ?",
                             {nom.trimmed(), contact.trimmed(), telephone.trimmed(), email.trimmed(), id});
    if (ok) db_->notifyChanged();
    return ok;
}

// --- Delete : Supprimer ---------------------------------------------------------------------
bool Fournisseur::supprimer(int i)
{
    erreur_.clear();
    if (!db_) { erreur_ = "Aucune connexion à la base de données."; return false; }
    if (i <= 0) { erreur_ = "Aucun fournisseur sélectionné."; return false; }

    const int utilise = nbMatieres(i);
    if (utilise > 0) {
        erreur_ = QString("Suppression impossible : %1 matière(s) utilisent ce fournisseur.").arg(utilise);
        return false;
    }
    const bool ok = executer("DELETE FROM MP_SUPPLIERS WHERE id = ?", {i});
    if (ok) db_->notifyChanged();
    return ok;
}
