#include "client.h"
#include <QSqlError>
#include <QVariant>
#include <QRegularExpression>

Client::Client(int id, const QString &nom, const QString &prenom, const QString &email,
               const QString &tel, const QString &niveau, const QString &statut)
    : id(id), nom(nom.trimmed()), prenom(prenom.trimmed()), email(email.trimmed()),
    tel(tel.trimmed()), niveau(niveau.trimmed()), statut(statut.trimmed())
{
}

QStringList Client::niveauxAutorises() { return {"Bronze", "Argent", "Or"}; }
QStringList Client::statutsAutorises() { return {"Actif", "Inactif"}; }

bool Client::valider(QString *message) const
{
    auto echec = [&](const QString &m) { if (message) *message = m; return false; };

    static const QRegularExpression reNom(R"(^[\p{L}][\p{L} '\-]{1,49}$)");
    static const QRegularExpression reEmail(R"(^[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}$)");
    static const QRegularExpression reTel(R"(^\d{8}$)");

    if (!reNom.match(nom).hasMatch())
        return echec("Le nom doit contenir 2 à 50 lettres.");
    if (!reNom.match(prenom).hasMatch())
        return echec("Le prénom doit contenir 2 à 50 lettres.");
    if (!reEmail.match(email).hasMatch())
        return echec("L'adresse e-mail n'est pas valide.");
    if (!reTel.match(tel).hasMatch())
        return echec("Le téléphone doit contenir exactement 8 chiffres.");
    if (!niveauxAutorises().contains(niveau, Qt::CaseInsensitive))
        return echec("Le niveau de fidélité doit être Bronze, Argent ou Or.");
    if (!statutsAutorises().contains(statut, Qt::CaseInsensitive))
        return echec("Le statut doit être Actif ou Inactif.");
    return true;
}

bool Client::ajouter()
{
    QSqlQuery q;
    q.prepare("INSERT INTO client (nom, prenom, email, telephone, niveau, statut) "
              "VALUES (:nom, :prenom, :email, :tel, :niveau, :statut)");
    q.bindValue(":nom", nom);
    q.bindValue(":prenom", prenom);
    q.bindValue(":email", email);
    q.bindValue(":tel", tel);
    q.bindValue(":niveau", niveau);
    q.bindValue(":statut", statut);
    if (!q.exec()) {
        erreur = q.lastError().text();
        return false;
    }
    return true;
}

bool Client::modifier()
{
    QSqlQuery q;
    q.prepare("UPDATE client SET nom=:nom, prenom=:prenom, email=:email, "
              "telephone=:tel, niveau=:niveau, statut=:statut WHERE id=:id");
    q.bindValue(":nom", nom);
    q.bindValue(":prenom", prenom);
    q.bindValue(":email", email);
    q.bindValue(":tel", tel);
    q.bindValue(":niveau", niveau);
    q.bindValue(":statut", statut);
    q.bindValue(":id", id);
    if (!q.exec()) {
        erreur = q.lastError().text();
        return false;
    }
    return true;
}

bool Client::supprimer()
{
    QSqlQuery q;
    q.prepare("DELETE FROM client WHERE id=:id");
    q.bindValue(":id", id);
    if (!q.exec()) {
        erreur = q.lastError().text();
        return false;
    }
    return true;
}

bool Client::afficher(QSqlQuery &q)
{
    return q.exec("SELECT id, nom, prenom, email, telephone, niveau, statut "
                  "FROM client ORDER BY id");
}