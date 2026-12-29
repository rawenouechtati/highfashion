#ifndef PLANPOSTES_H
#define PLANPOSTES_H

#include <QList>
#include <QMap>
#include <QString>
#include <QWidget>
#include "employe.h"

class QFrame;
class QGridLayout;
class QHBoxLayout;
class QLabel;
class QProgressBar;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class Atelier3D;

class PlanPostes : public QWidget
{
    Q_OBJECT

public:
    explicit PlanPostes(bool actions, QWidget *parent = nullptr);

    void setDonnees(const QStringList &postes, const QMap<QString, Employe> &occupants,
                    const QString &monPoste);

    void setServices(const QMap<int, QString> &services);

    void setDefilementInterne(bool actif);

    void setCompact(bool actif);

signals:
    void changerPosteDemande(const QString &poste);

protected:
    bool eventFilter(QObject *objet, QEvent *evenement) override;

private:
    enum class Filtre { Tous, Occupes, Libres };

    QFrame *creerTuile(const QString &icone, QLabel **valeur, QLabel **legende);
    QFrame *creerCarte(const QString &poste);
    void reconstruireCartes();
    int colonnesPour(int visibles) const;

    bool m_actions;
    QStringList m_postes;
    QMap<QString, Employe> m_occupants;
    QString m_monPoste;
    Filtre m_filtre = Filtre::Tous;
    int m_colonnes = 0;
    int m_visibles = 0;
    bool m_defilementInterne = true;
    bool m_compact = false;
    QString m_signature;

    QWidget *m_blocTitre = nullptr;
    QHBoxLayout *m_entete = nullptr;
    QHBoxLayout *m_ligneFiltres = nullptr;
    QFrame *m_cadreTaux = nullptr;
    QFrame *m_cadreFiltres = nullptr;
    QFrame *m_cadreVue = nullptr;
    QFrame *m_bandeau = nullptr;
    QPushButton *m_bouton3D = nullptr;
    QPushButton *m_boutonListe = nullptr;
    QStackedWidget *m_vues = nullptr;
    Atelier3D *m_atelier3d = nullptr;
    QList<QFrame *> m_tuiles;
    QLabel *m_valeurTotal = nullptr;
    QLabel *m_valeurOccupes = nullptr;
    QLabel *m_valeurLibres = nullptr;
    QLabel *m_legendeTotal = nullptr;
    QLabel *m_legendeOccupes = nullptr;
    QLabel *m_legendeLibres = nullptr;
    QProgressBar *m_barre = nullptr;
    QLabel *m_pourcentage = nullptr;
    QScrollArea *m_zoneCartes = nullptr;
    QWidget *m_contenuCartes = nullptr;
    QGridLayout *m_grille = nullptr;
};

#endif
