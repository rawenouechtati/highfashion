#ifndef ATELIER3D_H
#define ATELIER3D_H

#include <QColor>
#include <QElapsedTimer>
#include <QMap>
#include <QMatrix4x4>
#include <QPointF>
#include <QPolygonF>
#include <QStringList>
#include <QVector>
#include <QVector3D>
#include <QWidget>
#include "employe.h"

class QFrame;
class QLabel;
class QPushButton;
class QTimer;
class QToolButton;

class Atelier3D : public QWidget
{
    Q_OBJECT

public:
    explicit Atelier3D(bool actions, QWidget *parent = nullptr);

    void setDonnees(const QStringList &postes, const QMap<QString, Employe> &occupants,
                    const QString &monPoste);

    void setServices(const QMap<int, QString> &services);

    void setFiltre(int filtre);

    QString posteSelectionne() const;
    void selectionnerPoste(const QString &poste);

    void reinitialiserVue();

    QFrame *extraireBandeau();

    QSize sizeHint() const override { return QSize(720, 340); }
    QSize minimumSizeHint() const override { return QSize(360, 230); }

signals:
    void changerPosteDemande(const QString &poste);
    void posteChoisi(const QString &poste);

protected:
    void paintEvent(QPaintEvent *evenement) override;
    void resizeEvent(QResizeEvent *evenement) override;
    void mousePressEvent(QMouseEvent *evenement) override;
    void mouseMoveEvent(QMouseEvent *evenement) override;
    void mouseReleaseEvent(QMouseEvent *evenement) override;
    void mouseDoubleClickEvent(QMouseEvent *evenement) override;
    void wheelEvent(QWheelEvent *evenement) override;
    void leaveEvent(QEvent *evenement) override;
    void showEvent(QShowEvent *evenement) override;
    void hideEvent(QHideEvent *evenement) override;

public:
    struct Face {
        QVector<QVector3D> points;
        QVector3D normale;
        QVector3D centre;
    };
    struct Solide {
        QVector<Face> faces;
        QColor couleur;
        QVector3D centre;
    };

private:
    struct Element;
    struct Zone {
        int poste;
        QPolygonF polygone;
    };
    struct Etat {
        qreal presence = 0;
        qreal visibilite = 1;
        qreal survol = 0;
    };

    void construireScene();
    void construireDecorPoste(int index, const QString &type, const QVector3D &centre);
    QVector<Solide> personnage(int index, const QVector3D &centre, qreal montee, qreal balancement,
                               const QColor &tenue) const;
    QVector3D positionPoste(int index) const;

    struct Camera {
        QMatrix4x4 vue;
        QMatrix4x4 mvp;
        QVector3D oeil;
        QVector3D droite;
        QRectF zone;
        QPointF decalage;
        bool valide = false;
    };
    QRectF zoneScene() const;
    void preparerCamera(Camera &cam, qreal yaw, qreal pitch, qreal distance, const QRectF &zone, bool avecDecalage) const;
    bool projeter(const Camera &cam, const QVector3D &point, QPointF *ecran) const;
    qreal distanceAjustee(qreal yaw, qreal pitch, const QRectF &zone) const;
    QRectF encombrement(const Camera &cam) const;

    void dessinerFond(QPainter &p, const QRectF &zone) const;
    void dessinerSol(QPainter &p);
    void dessinerSolide(QPainter &p, const Solide &solide, int poste, qreal alpha, qreal eclat);
    void dessinerEtiquettes(QPainter &p);
    void dessinerLegende(QPainter &p, const QRectF &zone) const;
    QColor couleurAccent(int poste) const;

    int posteSous(const QPointF &position) const;
    void majBandeau();
    void surTic();

    bool m_actions;
    QStringList m_postes;
    QMap<QString, Employe> m_occupants;
    QMap<int, QString> m_services;
    QString m_monPoste;
    QString m_signature;
    int m_filtre = 0;

    QVector<QVector<Solide> > m_decor;
    QVector<Etat> m_etats;
    QVector<QVector3D> m_centres;
    qreal m_demiLargeur = 9.9;
    qreal m_demiProfondeur = 6.4;

    qreal m_yaw = 0, m_yawCible = 0;
    qreal m_pitch = 0, m_pitchCible = 0;
    qreal m_distance = 40;
    qreal m_zoom = 1.0, m_zoomCible = 1.0;
    qreal m_balayage = 0;
    qreal m_balayageForce = 0;
    qreal m_temps = 0;
    QElapsedTimer m_depuisAction;
    QTimer *m_minuteur = nullptr;
    QElapsedTimer m_horloge;

    bool m_appui = false;
    bool m_glisse = false;
    QPoint m_dernierePosition;
    QPoint m_positionAppui;
    int m_survolePoste = -1;
    int m_selection = -1;

    QVector<Zone> m_zones;
    QVector<QRectF> m_rectEtiquettes;
    QVector<Solide> m_dyn;
    Camera m_camera;

    QFrame *m_bandeau = nullptr;
    bool m_bandeauExterne = false;
    QLabel *m_pastille = nullptr;
    QLabel *m_titre = nullptr;
    QLabel *m_detail = nullptr;
    QLabel *m_badge = nullptr;
    QPushButton *m_action = nullptr;
    QToolButton *m_boutonVue = nullptr;
};

#endif
