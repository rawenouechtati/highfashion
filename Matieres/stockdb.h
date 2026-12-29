#pragma once
#include "matmodels.h"
#include "stockrules.h"
#include <QHash>
#include <QObject>
#include <QStringList>
#include <QVector>

namespace Mat {

class StockDb : public QObject
{
    Q_OBJECT
public:
    explicit StockDb(QObject *parent = nullptr);

    bool charger();
    QString lastError() const { return lastError_; }
    void setHistoryFile(const QString &path);

    QVector<Material> materials() const { return materials_; }
    bool getMaterial(const QString &nom, Material *out) const;
    bool materialExists(const QString &nom) const { return getMaterial(nom, nullptr); }
    QStringList categories() const;
    QStringList supplierNames() const;
    void recharger();
    void notifyChanged() { recharger(); }
    void materialRenamed(const QString &oldName, const QString &newName);

    QVector<Movement> movements() const;
    Stock::Errors recordMovement(const QString &materialId, const QString &type, const QString &quantityText,
                                 const QDate &date, const QString &description, Movement *out = nullptr);
    double consumedSum(const QString &materialId, int windowDays) const;

    QVector<Alert> alerts() const;
    int alertCount() const { return alerts_.size(); }
    void refreshAlerts() { recharger(); }

    Stats stats() const;

signals:
    void changed();
    void alertsCreated(const QVector<Alert> &alerts);

private:
    QVector<Alert> syncAlerts();
    void loadHistory();
    void saveHistory() const;

    QVector<Material> materials_;
    QVector<Movement> history_;
    QHash<QString, Alert> alerts_;
    QString historyFile_;
    QString lastError_;
    int nextMovementId_ = 1;
};

}
