#include "Matiere.h"
#include "Database.h"
#include "Stock.h"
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
    query.prepare(sql);
    for (const QVariant &v : valeurs) query.addBindValue(v);
    if (!query.exec()) {
        db_->reportError(query);
        erreur_ = query.lastError().text();
        return false;
    }
    return true;
}

bool Matiere::controler()
{
    erreur_.clear();
    if (!db_) { erreur_ = "Aucune connexion à la base de données."; return false; }
    if (nom.trimmed().isEmpty() || categorie.trimmed().isEmpty() || fournisseur.trimmed().isEmpty() || unite.isEmpty()) {
        erreur_ = "Nom, catégorie, fournisseur et unité sont obligatoires.";
        return false;
    }
    if (!Stock::defaultUnits().contains(unite)) { erreur_ = "Unité inconnue."; return false; }
    if (quantite < 0 || seuil < 0 || prix < 0) { erreur_ = "Quantité, seuil et prix ne peuvent pas être négatifs."; return false; }
    return true;
}

bool Matiere::existe(const QString &i) const
{
    qlonglong n = 0;
    if (!db_ || !Stock::idNumber(i, &n)) return false;
    QSqlQuery query(db_->connection());
    query.prepare("SELECT COUNT(*) FROM MATIERE_PREMIERE WHERE ID = ?");
    query.addBindValue(Stock::dbId(n));
    return query.exec() && query.next() && query.value(0).toInt() > 0;
}

QString Matiere::prochainId() const
{
    qlonglong max = 0;
    if (db_) {
        QSqlQuery query(db_->connection());
        if (query.exec("SELECT MAX(ID) FROM MATIERE_PREMIERE") && query.next()) max = query.value(0).toLongLong();
    }
    return Stock::idLabel(max + 1);
}

bool Matiere::doublon(qlonglong ignorerId) const
{
    QSqlQuery query(db_->connection());
    query.prepare("SELECT COUNT(*) FROM MATIERE_PREMIERE WHERE NOM = ? AND FOURNISSEUR = ? AND ID <> ?");
    query.addBindValue(nom.trimmed());
    query.addBindValue(fournisseur.trimmed());
    query.addBindValue(Stock::dbId(ignorerId));
    return query.exec() && query.next() && query.value(0).toInt() > 0;
}

int Matiere::nbServices(const QString &i) const
{
    qlonglong n = 0;
    if (!db_ || !Stock::idNumber(i, &n)) return 0;
    QSqlQuery query(db_->connection());
    query.prepare("SELECT COUNT(DISTINCT ID_SERVICE) FROM UTILISER WHERE ID_MATIERE = ?");
    query.addBindValue(Stock::dbId(n));
    return (query.exec() && query.next()) ? query.value(0).toInt() : 0;
}

bool Matiere::ajouter()
{
    if (!controler()) return false;
    if (doublon(0)) { erreur_ = "Cette matière existe déjà chez ce fournisseur."; return false; }
    const Supplier s = db_->supplierInfo(fournisseur.trimmed());
    const bool ok = executer("INSERT INTO MATIERE_PREMIERE (NOM, CATEGORIE, FOURNISSEUR, QUANTITE, UNITE, SEUIL_ALERTE, "
                             "PRIX_UNITAIRE, STATUT, FOURNISSEUR_CONTACT, FOURNISSEUR_TELEPHONE, FOURNISSEUR_EMAIL) "
                             "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
                             {nom.trimmed(), categorie.trimmed(), fournisseur.trimmed(), quantite, Stock::unitToDb(unite),
                              seuil, prix, Stock::statusOf(quantite, seuil),
                              s.contact, s.telephone, s.email});
    if (!ok) return false;
    QSqlQuery query(db_->connection());
    query.prepare("SELECT ID FROM MATIERE_PREMIERE WHERE NOM = ? AND FOURNISSEUR = ?");
    query.addBindValue(nom.trimmed());
    query.addBindValue(fournisseur.trimmed());
    if (query.exec() && query.next()) id = Stock::idLabel(query.value(0).toLongLong());
    db_->notifyChanged();
    return true;
}

QSqlQueryModel *Matiere::afficher(QObject *parent)
{
    auto *model = new QSqlQueryModel(parent);
    if (!db_) return model;
    model->setQuery("SELECT ID, NOM, CATEGORIE, FOURNISSEUR, QUANTITE, UNITE, SEUIL_ALERTE, PRIX_UNITAIRE "
                    "FROM MATIERE_PREMIERE ORDER BY ID",
                    db_->connection());
    if (model->lastError().isValid()) erreur_ = model->lastError().text();
    const char *titres[] = {"ID", "Nom", "Catégorie", "Fournisseur", "Quantité", "Unité", "Seuil d'alerte", "Prix unitaire (DT)"};
    for (int i = 0; i < 8; ++i) model->setHeaderData(i, Qt::Horizontal, QObject::tr(titres[i]));
    return model;
}

bool Matiere::modifier()
{
    if (!controler()) return false;
    qlonglong n = 0;
    if (!Stock::idNumber(id, &n) || !existe(id)) { erreur_ = "Cette matière n'existe plus."; return false; }
    if (doublon(n)) { erreur_ = "Cette matière existe déjà chez ce fournisseur."; return false; }

    Material actuelle;
    const bool change = db_->getMaterial(id, &actuelle) && actuelle.fournisseur != fournisseur.trimmed();
    QVariantList valeurs = {nom.trimmed(), categorie.trimmed(), fournisseur.trimmed(), quantite, Stock::unitToDb(unite),
                            seuil, prix, Stock::statusOf(quantite, seuil)};
    QString sql = "UPDATE MATIERE_PREMIERE SET NOM = ?, CATEGORIE = ?, FOURNISSEUR = ?, QUANTITE = ?, UNITE = ?, "
                  "SEUIL_ALERTE = ?, PRIX_UNITAIRE = ?, STATUT = ?";
    if (change) {
        const Supplier s = db_->supplierInfo(fournisseur.trimmed());
        sql += ", FOURNISSEUR_CONTACT = ?, FOURNISSEUR_TELEPHONE = ?, FOURNISSEUR_EMAIL = ?";
        valeurs << s.contact << s.telephone << s.email;
    }
    sql += " WHERE ID = ?";
    valeurs << Stock::dbId(n);
    const bool ok = executer(sql, valeurs);
    if (ok) db_->notifyChanged();
    return ok;
}

bool Matiere::supprimer(const QString &i)
{
    erreur_.clear();
    if (!db_) { erreur_ = "Aucune connexion à la base de données."; return false; }
    qlonglong n = 0;
    if (i.isEmpty() || !Stock::idNumber(i, &n)) { erreur_ = "Aucune matière sélectionnée."; return false; }
    const int services = nbServices(i);
    if (services > 0) {
        erreur_ = QString("Cette matière est utilisée par %1 service(s) : suppression impossible.").arg(services);
        return false;
    }
    const bool ok = executer("DELETE FROM MATIERE_PREMIERE WHERE ID = ?", {Stock::dbId(n)});
    if (ok) db_->notifyChanged();
    return ok;
}
