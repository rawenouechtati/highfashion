#ifndef RADARSTATISTIQUES_H
#define RADARSTATISTIQUES_H

#include <QMap>
#include <QString>
#include <QStringList>

class QChart;

QChart *creerDiagrammeAraignee(const QString &titre, const QStringList &axes,
                               const QMap<QString, int> &valeurs);

#endif
