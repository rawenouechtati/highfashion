#ifndef POINTAGE_H
#define POINTAGE_H

#include <QString>
#include <QDateTime>

struct ResultatPointage {
    QString uid;
    bool connu = false;       // badge associé à un employé
    bool refuse = false;      // employé inactif ou en congé
    QString nom;              // "Prénom Nom"
    QString service;          // type de service de l'employé (peut être vide)
    QString type;             // "ENTREE" ou "SORTIE"
    QString motifRefus;
    QDateTime heure;
    QString erreur;           // non vide si problème de base
};

// Module Pointage : toutes les requêtes SQL du pointage par badge vivent ici.
class Pointage
{
public:
    // Identifie l'employé, décide entrée/sortie, enregistre dans Oracle
    static ResultatPointage enregistrer(const QString &uid);
};

#endif // POINTAGE_H