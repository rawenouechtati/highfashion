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
    return QSqlQuery(db_->connection());
}

bool Fournisseur::executer(const QString &sql, const QVariantList &valeurs) const
{
    QSqlQuery query = requete();
    query.prepare(sql);
    for (const QVariant &v : valeurs)
        query.addBindValue(v);
    if (!query.exec()) {
        db_->reportError(query);
        erreur_ = query.lastError().text();
        return false;
    }
    return true;
}

Stock::Errors Fournisseur::verifier() const
{
    Supplier s{nom.trimmed(), contact.trimmed(), telephone.trimmed(), email.trimmed()};
    return Stock::validateSupplier(s, noms(), ancienNom);
}

QStringList Fournisseur::noms() const
{
    QStringList liste;
    if (!db_) return liste;
    QSqlQuery query = requete();
    if (query.exec("SELECT DISTINCT FOURNISSEUR FROM MATIERE_PREMIERE WHERE FOURNISSEUR IS NOT NULL ORDER BY FOURNISSEUR"))
        while (query.next()) liste << query.value(0).toString();
    return liste;
}

int Fournisseur::nbMatieres(const QString &n) const
{
    if (!db_) return 0;
    QSqlQuery query = requete();
    query.prepare("SELECT COUNT(*) FROM MATIERE_PREMIERE WHERE FOURNISSEUR = ?");
    query.addBindValue(n);
    return (query.exec() && query.next()) ? query.value(0).toInt() : 0;
}

QSqlQueryModel *Fournisseur::afficher(QObject *parent)
{
    auto *model = new QSqlQueryModel(parent);
    if (!db_) return model;
    model->setQuery("SELECT FOURNISSEUR, MAX(FOURNISSEUR_CONTACT), MAX(FOURNISSEUR_TELEPHONE), MAX(FOURNISSEUR_EMAIL), COUNT(*) "
                    "FROM MATIERE_PREMIERE WHERE FOURNISSEUR IS NOT NULL GROUP BY FOURNISSEUR ORDER BY FOURNISSEUR",
                    db_->connection());
    if (model->lastError().isValid()) erreur_ = model->lastError().text();
    model->setHeaderData(0, Qt::Horizontal, QObject::tr("Nom"));
    model->setHeaderData(1, Qt::Horizontal, QObject::tr("Contact"));
    model->setHeaderData(2, Qt::Horizontal, QObject::tr("Téléphone"));
    model->setHeaderData(3, Qt::Horizontal, QObject::tr("E-mail"));
    model->setHeaderData(4, Qt::Horizontal, QObject::tr("Matières"));
    return model;
}

bool Fournisseur::modifier()
{
    erreur_.clear();
    if (!db_) { erreur_ = "Aucune connexion à la base de données."; return false; }
    if (ancienNom.isEmpty()) { erreur_ = "Aucun fournisseur sélectionné."; return false; }
    if (!verifier().isEmpty()) { erreur_ = "Saisie invalide."; return false; }

    if (nom.trimmed() != ancienNom) {
        QSqlQuery query = requete();
        query.prepare("SELECT COUNT(*) FROM MATIERE_PREMIERE a JOIN MATIERE_PREMIERE b ON b.NOM = a.NOM "
                      "WHERE a.FOURNISSEUR = ? AND b.FOURNISSEUR = ?");
        query.addBindValue(ancienNom);
        query.addBindValue(nom.trimmed());
        if (query.exec() && query.next() && query.value(0).toInt() > 0) {
            erreur_ = "Renommage impossible : une même matière existe déjà chez le fournisseur « " + nom.trimmed() + " ».";
            return false;
        }
    }
    const bool ok = executer("UPDATE MATIERE_PREMIERE SET FOURNISSEUR = ?, FOURNISSEUR_CONTACT = ?, "
                             "FOURNISSEUR_TELEPHONE = ?, FOURNISSEUR_EMAIL = ? WHERE FOURNISSEUR = ?",
                             {nom.trimmed(), contact.trimmed(), telephone.trimmed(), email.trimmed(), ancienNom});
    if (ok) db_->notifyChanged();
    return ok;
}
