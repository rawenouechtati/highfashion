#ifndef CLIENTSBILAN_H
#define CLIENTSBILAN_H

#include <QWidget>
#include <QDate>
#include <QString>
#include <QStringList>
#include <QVector>

class QTableWidget;
class QLabel;

namespace Cli {
class BilanChart : public QWidget
{
public:
    explicit BilanChart(QWidget *parent = nullptr);
    void setDonnees(const QStringList &noms, const QVector<double> &valeurs);
    QSize sizeHint() const override { return QSize(420, 260); }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QStringList m_noms;
    QVector<double> m_valeurs;
};

class BilanPage : public QWidget
{
    Q_OBJECT

public:
    explicit BilanPage(QWidget *parent = nullptr);
    void rafraichir();

private slots:
    void exporter();

private:
    struct LigneService {
        int id = 0;
        QString reference, client, type, employe;
        QDate date;
        double tarif = 0, acompte = 0, cout = 0;
        double achats = 0;
        double salaire = 0;
        double depense = 0;
        double resultat = 0;
    };
    struct LigneMatiere {
        QString nom;
        double quantite = 0, prix = 0, montant = 0;
    };

    QVector<LigneService> m_lignes;
    QVector<LigneMatiere> m_matieres;
    double m_revenus = 0, m_encaisse = 0, m_achats = 0, m_salaires = 0;

    QLabel *m_valRevenus = nullptr, *m_valDepenses = nullptr, *m_valResultat = nullptr, *m_valMarge = nullptr;
    QLabel *m_info = nullptr;
    QTableWidget *m_tabService = nullptr, *m_tabMatieres = nullptr, *m_tabSynthese = nullptr;
    BilanChart *m_chart = nullptr;
};

}

#endif
