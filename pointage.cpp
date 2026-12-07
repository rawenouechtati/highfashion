#include "pointage.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

// Pointage sans nouvelle table : tout passe par 2 colonnes ajoutées à EMPLOYE
//   EMPLOYE.UID_BADGE : identifiant du badge RFID de l'employé
//   EMPLOYE.PRESENCE  : 'Present' (a pointé son entrée) ou 'Absent' (a pointé sa sortie)
ResultatPointage Pointage::enregistrer(const QString &uid)
{
    ResultatPointage r;
    r.uid = uid;
    r.heure = QDateTime::currentDateTime();

    // 1) Qui est cet employé ? (+ statut, service, présence actuelle)
    QSqlQuery q;
    q.prepare("SELECT e.id, TRIM(e.prenom || ' ' || e.nom), e.statut, s.type_service, e.presence "
              "FROM employe e "
              "LEFT JOIN service s ON s.id = e.id_service "
              "WHERE e.uid_badge = :uid");
    q.bindValue(":uid", uid);
    if (!q.exec()) { r.erreur = q.lastError().text(); return r; }
    if (!q.next()) return r;                          // badge inconnu

    const int idEmp = q.value(0).toInt();
    r.connu   = true;
    r.nom     = q.value(1).toString();
    const QString statut   = q.value(2).toString();
    r.service = q.value(3).toString();
    const QString presence = q.value(4).toString();

    // 2) Seuls les employés actifs peuvent pointer
    if (statut.compare("Actif", Qt::CaseInsensitive) != 0) {
        r.refuse = true;
        r.motifRefus = (statut.compare("Conge", Qt::CaseInsensitive) == 0)
                           ? QString::fromUtf8("en congé") : QString("inactif");
        return r;
    }

    // 3) Déjà présent -> c'est une sortie ; sinon c'est une entrée
    const bool etaitPresent = (presence.compare("Present", Qt::CaseInsensitive) == 0);
    r.type = etaitPresent ? "SORTIE" : "ENTREE";

    // 4) Mise à jour de la colonne PRESENCE dans la base
    QSqlQuery maj;
    maj.prepare("UPDATE employe SET presence = :p WHERE id = :id");
    maj.bindValue(":p", etaitPresent ? "Absent" : "Present");
    maj.bindValue(":id", idEmp);
    if (!maj.exec()) {
        r.erreur = maj.lastError().text();
        qDebug() << "Erreur pointage :" << r.erreur;
    }
    return r;
}