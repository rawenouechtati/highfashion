#pragma once
#include "Models.h"
#include <QMap>
#include <QStringList>
#include <QVariant>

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
QString unitToDb(const QString &unit);
QString unitFromDb(const QString &unit);

QString idLabel(qlonglong number);
bool idNumber(const QString &label, qlonglong *out);
QVariant dbId(qlonglong number);

QString fmtNum(double n);
QString fmtMoney(double n);
QString fmtDate(const QDate &d);
QString normalize(const QString &s);
bool parseNum(const QString &text, double *out);

struct RawMaterial {
    QString id, nom, categorie, fournisseur, quantite, unite, seuil, prix;
};
Errors validateMaterial(const RawMaterial &raw, bool isNew, bool idAlreadyUsed, Material *out);
QString validateCategory(const QString &name, const QStringList &existing, const QString &ignore);
Errors validateSupplier(const Supplier &s, const QStringList &existingNames, const QString &ignoreName);

bool isName(const QString &s);
bool isPhone(const QString &s);
bool isEmail(const QString &s);
QString namePattern();

Estimate estimate(const Material &m, double days, bool manual, double manualQty, const QString &per,
                  double historySum, int windowDays);

}
