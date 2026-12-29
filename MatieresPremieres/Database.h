#pragma once
#include "Models.h"
#include "Stock.h"
#include <QMap>
#include <QObject>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStringList>
#include <QVariantList>

class Database : public QObject
{
    Q_OBJECT
public:
    explicit Database(QObject *parent = nullptr);
    ~Database() override;

    bool open(const QString &target, QString *error = nullptr);
    static QString defaultTarget();
    QString lastError() const { return lastError_; }

    QSqlDatabase connection() const { return db_; }
    bool isOracle() const { return oracle_; }
    void reportError(const QSqlQuery &q) const { noteError(q, q.lastQuery()); }
    void notifyChanged() { finishChange(); }

    QVector<Material> materials() const;
    bool getMaterial(const QString &id, Material *out) const;
    bool materialExists(const QString &id) const;

    QStringList categories() const;
    QStringList categorySuggestions() const;
    int categoryUsage(const QString &name) const;
    bool renameCategory(const QString &oldName, const QString &newName);

    QVector<Supplier> suppliers() const;
    QStringList supplierNames() const;
    Supplier supplierInfo(const QString &name) const;
    int supplierUsage(const QString &name) const;

    Stock::Errors recordMovement(const QString &materialId, const QString &type, const QString &quantityText,
                                 Movement *out = nullptr);
    double consumedSum(const QString &materialId, int windowDays) const;

    QVector<Alert> alerts() const;
    int alertCount() const;
    void refreshAlerts();

    Stats stats() const;

    bool isDemo() const;
    void loadDemo();
    int clearAll();

signals:
    void changed();
    void alertsCreated(const QVector<Alert> &alerts);

private:
    bool exec(const QString &sql, const QVariantList &args = {}) const;
    bool run(QSqlQuery &q, const QString &sql = QString()) const;
    void noteError(const QSqlQuery &q, const QString &sql) const;
    bool checkSchema();
    QVector<Alert> liveAlerts() const;
    QVector<Alert> syncAlerts();
    void finishChange();

    QSqlDatabase db_;
    QString conn_;
    bool oracle_ = false;
    bool ownsConnection_ = false;
    mutable QString lastError_;
    mutable int consumptionTables_ = -1;
    QMap<QString, QPair<QString, QDate>> alertState_;
};
