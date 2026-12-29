#ifndef POSTETRAVAIL_H
#define POSTETRAVAIL_H

#include <QString>
#include <QStringList>

class PosteTravail
{
public:
    static QStringList tous();

    static bool estValide(const QString &poste);

    static QString libelle(const QString &poste);

    static QString libelleCourt(const QString &poste);

    static QString type(const QString &poste);
};

#endif
