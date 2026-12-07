// Matiere.cpp — requêtes SQL de l'entité Matière première (préparées, valeurs liées par bindValue).
#include "Matiere.h"
#include "Database.h"
#include <QRegularExpression>
#include <QSqlError>

Matiere::Matiere(const QString &id, const QString &nom, const QString &categorie, const QString &fournisseur,
                 double quantite, const QString &unite, double seuil, double prix, Database *db)
    : id(id), nom(nom), categorie(categorie), fournisseur(fournisseur), unite(unite),
      quantite(quantite), seuil(seuil), prix(prix), db_(db)
{
}

Matiere::Matiere(const Material &m, Database *db)
    : Matiere(m.id, m.nom, m.categorie, m.fournisseur, m.quantite, m.unite, m.seuil, m.prix, db)
{
}

bool Matiere::executer(const QString &sql, const QVariantList &valeurs) const
{
    QSqlQuery query(db_->connection());
    query.prepare(sql);                                  // 1. préparer
    for (const QVariant &v : valeurs) query.addBindValue(v);   // 2. lier les valeurs
    if (!query.exec()) {                                 // 3. exécuter
        db_->reportError(query);
        erreur_ = query.lastError().text();
        return false;
    }
    return true;
}

// Contrôle de dernier recours dans la classe (la saisie détaillée est contrôlée avant, par Stock::validateMaterial).
bool Matiere::controler()
{
    erreur_.clear();
    if (!db_) { erreur_ = "Aucune connexion à la base de données."; return false; }
    if (id.trimmed().isEmpty() || nom.trimmed().isEmpty() || categorie.isEmpty() || fournisseur.isEmpty() || unite.isEmpty()) {
        erreur_ = "Identifiant, nom, catégorie, fournisseur et unité sont obligatoires.";
        return false;
    }
    if (quantite < 0 || seuil < 0 || prix < 0) { erreur_ = "Quantité, seuil et prix ne peuvent pas être négatifs."; return false; }
    return true;
}

bool Matiere::existe(const QString &i) const
{
    if (!db_) return false;
    QSqlQuery query(db_->connection());
    query.prepare("SELECT COUNT(*) FROM MP_MATERIALS WHERE id = ?");
    query.addBindValue(i);
    return query.exec() && query.next() && query.value(0).toInt() > 0;
}

QString Matiere::prochainId() const
{
    static const QRegularExpression re("^MP-(\\d+)$", QRegularExpression::CaseInsensitiveOption);
    int max = 0;
    QSqlQuery query(db_->connection());
    if (query.exec("SELECT id FROM MP_MATERIALS"))
        while (query.next()) {
            const auto match = re.match(query.value(0).toString());
            if (match.hasMatch()) max = qMax(max, match.captured(1).toInt());
        }
    int n = max + 1;
    QString nouveau;
    do { nouveau = QString("MP-%1").arg(n++, 3, 10, QChar('0')); } while (existe(nouveau));
    return nouveau;
}

// --- Create : Ajouter
bool Matiere::ajouter()
{
    if (!controler()) return false;
    if (existe(id)) { erreur_ = "Cet identifiant existe déjà."; return false; }
    const bool ok = executer("INSERT INTO MP_MATERIALS (id, nom, categorie, fournisseur_id, quantite, unite, seuil, prix) "
                             "VALUES (?, ?, ?, (SELECT id FROM MP_SUPPLIERS WHERE nom = ?), ?, ?, ?, ?)",   // clé étrangère : id du fournisseur
                             {id, nom, categorie, fournisseur, quantite, unite, seuil, prix});
    if (ok) db_->notifyChanged();          // les pages rafraîchissent leur affichage
    return ok;
}

// --- Read : Afficher
QSqlQueryModel *Matiere::afficher(QObject *parent)
{
    auto *model = new QSqlQueryModel(parent);
    if (!db_) return model;
    model->setQuery("SELECT m.id, m.nom, m.categorie, s.nom, m.quantite, m.unite, m.seuil, m.prix "
                    "FROM MP_MATERIALS m JOIN MP_SUPPLIERS s ON s.id = m.fournisseur_id ORDER BY m.id",
                    db_->connection());
    if (model->lastError().isValid()) erreur_ = model->lastError().text();
    const char *titres[] = {"ID", "Nom", "Catégorie", "Fournisseur", "Quantité", "Unité", "Seuil d'alerte", "Prix unitaire (DT)"};
    for (int i = 0; i < 8; ++i) model->setHeaderData(i, Qt::Horizontal, QObject::tr(titres[i]));
    return model;
}

// --- Update : Modifier (la clé primaire id identifie la matière ; elle n'est pas modifiable)
bool Matiere::modifier()
{
    if (!controler()) return false;
    if (!existe(id)) { erreur_ = "Cette matière n'existe plus."; return false; }
    const bool ok = executer("UPDATE MP_MATERIALS SET nom = ?, categorie = ?, "
                             "fournisseur_id = (SELECT id FROM MP_SUPPLIERS WHERE nom = ?), quantite = ?, "
                             "unite = ?, seuil = ?, prix = ? WHERE id = ?",
                             {nom, categorie, fournisseur, quantite, unite, seuil, prix, id});
    if (ok) db_->notifyChanged();
    return ok;
}

// --- Delete : Supprimer
bool Matiere::supprimer(const QString &i)
{
    erreur_.clear();
    if (!db_) { erreur_ = "Aucune connexion à la base de données."; return false; }
    if (i.isEmpty()) { erreur_ = "Aucune matière sélectionnée."; return false; }
    // L'alerte liée disparaît aussi (ON DELETE CASCADE sur Oracle ; DELETE explicite pour SQLite).
    const bool ok = executer("DELETE FROM MP_ALERTS WHERE material_id = ?", {i}) &&
                    executer("DELETE FROM MP_MATERIALS WHERE id = ?", {i});
    if (ok) db_->notifyChanged();
    return ok;
}
