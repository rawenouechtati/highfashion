#ifndef REPARTITIONPOSTES_H
#define REPARTITIONPOSTES_H

#include <QList>
#include <QPair>
#include <QRectF>
#include <QString>
#include <QVector>
#include <QWidget>

class RepartitionPostes : public QWidget
{
    Q_OBJECT

public:
    explicit RepartitionPostes(QWidget *parent = nullptr);

    void setDonnees(const QList<QPair<QString, int>> &parts);

    QSize sizeHint() const override { return QSize(520, 128); }
    QSize minimumSizeHint() const override { return QSize(330, 116); }

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    struct Geometrie {
        QRectF anneau;
        qreal epaisseur = 14;
        QVector<QRectF> lignes;
    };
    Geometrie calculerGeometrie() const;
    int indexSous(const QPointF &position) const;
    int total() const;

    QList<QPair<QString, int>> m_parts;
    int m_survol = -1;
};

#endif
