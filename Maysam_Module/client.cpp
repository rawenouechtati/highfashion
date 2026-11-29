#include "client.h"
#include <QSqlError>
#include <QVariant>

Client::Client(int id, const QString &nom, const QString &prenom, const QString &email,
               const QString &tel, const QString &cin, const QDate &naissance)
    : id(id), nom(nom), prenom(prenom), email(email), tel(tel), cin(cin), naissance(naissance)
{
}

bool Client::ajouter()
{
    QSqlQuery q;
    q.prepare("INSERT INTO client (nom, prenom, email, telephone, cin, date_naissance) "
              "VALUES (:nom, :prenom, :email, :tel, :cin, :naiss)");
    q.bindValue(":nom", nom);
    q.bindValue(":prenom", prenom);
    q.bindValue(":email", email);
    q.bindValue(":tel", tel);
    q.bindValue(":cin", cin);
    q.bindValue(":naiss", naissance.isValid() ? QVariant(naissance) : QVariant());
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
              "telephone=:tel, cin=:cin, date_naissance=:naiss WHERE id=:id");
    q.bindValue(":nom", nom);
    q.bindValue(":prenom", prenom);
    q.bindValue(":email", email);
    q.bindValue(":tel", tel);
    q.bindValue(":cin", cin);
    q.bindValue(":naiss", naissance.isValid() ? QVariant(naissance) : QVariant());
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
    return q.exec("SELECT id, nom, email, telephone, cin, points, niveau, date_naissance, prenom "
                  "FROM client ORDER BY id");
}
