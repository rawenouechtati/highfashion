#ifndef CLIENTSACHAT_H
#define CLIENTSACHAT_H

#include <QDialog>
#include <QString>

class QTableWidget;
class QLabel;
class QPushButton;

namespace Cli {
namespace Fidelite {
constexpr double DT_PAR_POINT = 10.0;
constexpr int SEUIL_ARGENT = 200;
constexpr int SEUIL_OR = 500;

int pointsPour(double prix);
QString niveauPour(int points);
QString niveauFinal(const QString &actuel, int points);
}

class AchatDialog : public QDialog
{
public:
    AchatDialog(int idClient, const QString &nomClient, int pointsActuels,
                const QString &niveauActuel, QWidget *parent = nullptr);
    bool achatFait() const { return m_fait; }

private:
    void chargerArticles();
    void selectionChangee();
    void confirmer();

    int m_idClient;
    QString m_nom;
    int m_points;
    QString m_niveau;
    bool m_fait = false;

    QTableWidget *m_articles = nullptr;
    QLabel *m_resume = nullptr;
    QPushButton *m_btnConfirmer = nullptr;
};

}

#endif
