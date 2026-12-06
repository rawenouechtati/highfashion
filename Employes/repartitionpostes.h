#ifndef REPARTITIONPOSTES_H
#define REPARTITIONPOSTES_H

#include <QList>
#include <QPair>
#include <QRectF>
#include <QString>
#include <QVector>
#include <QWidget>

// "Repartition par poste" : un anneau (donut) dont chaque arc est un poste, avec le nombre total
// d'employes au centre, et a droite une legende en lignes (pastille, nom, barre de part, nombre,
// pourcentage). Le survol d'un arc ou d'une ligne met le poste en valeur et affiche une
// infobulle. Le widget ne lit jamais la base : on lui donne les donnees avec setDonnees().
class RepartitionPostes : public QWidget
{
    Q_OBJECT

public:
    explicit RepartitionPostes(QWidget *parent = nullptr);

    // parts : (libelle, nombre d'employes), dans l'ordre d'affichage.
    void setDonnees(const QList<QPair<QString, int>> &parts);

    QSize sizeHint() const override { return QSize(520, 128); }
    QSize minimumSizeHint() const override { return QSize(330, 116); }

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    struct Geometrie {
        QRectF anneau;                // carre dans lequel l'anneau est dessine
        qreal epaisseur = 14;
        QVector<QRectF> lignes;       // une ligne de legende par poste
    };
    Geometrie calculerGeometrie() const;
    int indexSous(const QPointF &position) const;   // -1 = aucun
    int total() const;

    QList<QPair<QString, int>> m_parts;
    int m_survol = -1;
};

#endif // REPARTITIONPOSTES_H
