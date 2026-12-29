#pragma once
#include "matmodels.h"
#include <QMap>
#include <QStringList>

namespace Mat {


namespace Stock {

using Errors = QMap<QString, QString>;

inline const QString Disponible = QStringLiteral("Disponible");
inline const QString StockFaible = QStringLiteral("Stock faible");
inline const QString Rupture = QStringLiteral("Rupture");

QString statusOf(double quantite, double seuil);
int statusRank(const Material &m);
QString statusColor(const QString &status);
QString statusTint(const QString &status);
double valueOf(const Material &m);

QStringList defaultUnits();
bool isIntUnit(const QString &unit);

QString fmtNum(double n);
QString fmtMoney(double n);
QString fmtDate(const QDate &d);
QString normalize(const QString &s);
bool parseNum(const QString &text, double *out);

struct RawMaterial {
    QString nom, categorie, fournisseur, quantite, unite, seuil, prix;
};
Errors validateMaterial(const RawMaterial &raw, bool nameAlreadyUsed, Material *out);

bool isValidName(const QString &text);

Estimate estimate(const Material &m, double days, bool manual, double manualQty, const QString &per,
                  double historySum, int windowDays);

}

}
