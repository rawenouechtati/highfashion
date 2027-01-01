#ifndef ERREURBASE_H
#define ERREURBASE_H

#include <QString>

class QSqlError;

QString erreurLisible(const QSqlError &erreur, QString *champ = nullptr);

#endif
