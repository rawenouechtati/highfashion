#include "clientatelier.h"
#include <QSqlError>
#include <QVariant>
#include <QRandomGenerator>
#include <QList>
#include <QDebug>

namespace Cli {


Client::Client(int id, const QString &nom, const QString &prenom, const QString &email,
               const QString &tel, const QString &cin, const QDate &naissance,
               const QString &codeAcces)
    : id(id), nom(nom), prenom(prenom), email(email), tel(tel), cin(cin), naissance(naissance),
    codeAcces(codeAcces)
{
}

bool Client::ajouter()
{
    if (codeAcces.isEmpty() || codeExiste(codeAcces))
        codeAcces = genererCode();

    QSqlQuery q;
    q.prepare("INSERT INTO client (nom, prenom, email, telephone, cin, date_naissance, code_acces) "
              "VALUES (:nom, :prenom, :email, :tel, :cin, :naiss, :code)");
    q.bindValue(":nom", nom);
    q.bindValue(":prenom", prenom);
    q.bindValue(":email", email);
    q.bindValue(":tel", tel);
    q.bindValue(":cin", cin);
    q.bindValue(":naiss", naissance.isValid() ? QVariant(naissance) : QVariant());
    q.bindValue(":code", codeAcces);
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
    preparerBase();
    return q.exec("SELECT id, nom, email, telephone, cin, points, niveau, date_naissance, prenom, "
                  "code_acces FROM client ORDER BY id");
}

bool Client::codeExiste(const QString &code)
{
    QSqlQuery q;
    q.prepare("SELECT COUNT(*) FROM client WHERE code_acces = :c");
    q.bindValue(":c", code);
    return q.exec() && q.next() && q.value(0).toInt() > 0;
}

QString Client::genererCode()
{
    QString code;
    do {
        code = QString::number(QRandomGenerator::system()->bounded(100000, 1000000));
    } while (codeExiste(code));
    return code;
}

// Utilisé par le module Événements pour l'invitation : le code imprimé est celui que le clavier d'accès vérifie.
QString Client::codePourClient(int idClient)
{
    QSqlQuery q;
    q.prepare("SELECT code_acces FROM client WHERE id = :id");
    q.bindValue(":id", idClient);
    if (!q.exec() || !q.next())
        return QString();
    const QString existant = q.value(0).toString().trimmed();
    if (!existant.isEmpty())
        return existant;

    const QString code = genererCode();
    QSqlQuery up;
    up.prepare("UPDATE client SET code_acces = :c WHERE id = :id AND code_acces IS NULL");
    up.bindValue(":c", code);
    up.bindValue(":id", idClient);
    if (!up.exec())
        return QString();
    return code;
}

void Client::preparerBase()
{
    static bool fait = false;
    if (fait)
        return;
    fait = true;

    // Les colonnes code_acces et date_naissance font partie de la table CLIENT du script SQL de l'équipe :
    // le programme ne modifie jamais la structure des tables (aucun ALTER TABLE).

    // donne un code aléatoire aux clients qui n'en ont pas encore
    QList<int> ids;
    QSqlQuery sel;
    if (sel.exec("SELECT id FROM client WHERE code_acces IS NULL")) {
        while (sel.next())
            ids.append(sel.value(0).toInt());
    }
    for (int id : ids) {
        QSqlQuery up;
        up.prepare("UPDATE client SET code_acces = :c WHERE id = :id");
        up.bindValue(":c", genererCode());
        up.bindValue(":id", id);
        up.exec();
    }
}

}  // namespace Cli
