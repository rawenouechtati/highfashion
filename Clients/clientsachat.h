// clientsachat.h — achat d'un article par un client (module Clients <-> module Articles).
//
// Un achat :
//   - marque l'article « Vendu » (table ARTICLE),
//   - enregistre l'achat (table ACHAT_CLIENT, creee automatiquement au premier usage),
//   - ajoute des points au client (CLIENT.POINTS) et met a jour son niveau (CLIENT.NIVEAU).
#ifndef CLIENTSACHAT_H
#define CLIENTSACHAT_H

#include <QDialog>
#include <QString>

class QTableWidget;
class QLabel;
class QPushButton;

namespace Cli {

// ---- regle de fidelite : a modifier ici si besoin ----
namespace Fidelite {
constexpr double DT_PAR_POINT = 10.0;   // 1 point pour 10 DT d'achat
constexpr int SEUIL_ARGENT = 200;       // a partir de 200 points : Argent
constexpr int SEUIL_OR = 500;           // a partir de 500 points : Or

int pointsPour(double prix);                                   // points gagnes pour un prix
QString niveauPour(int points);                                // Bronze / Argent / Or
QString niveauFinal(const QString &actuel, int points);        // jamais de baisse de niveau
}

class AchatDialog : public QDialog
{
public:
    AchatDialog(int idClient, const QString &nomClient, int pointsActuels,
                const QString &niveauActuel, QWidget *parent = nullptr);
    bool achatFait() const { return m_fait; }

private:
    void chargerArticles();
    void chargerHistorique();
    void selectionChangee();
    void confirmer();

    int m_idClient;
    QString m_nom;
    int m_points;
    QString m_niveau;
    bool m_fait = false;

    QTableWidget *m_articles = nullptr;
    QTableWidget *m_histo = nullptr;
    QLabel *m_resume = nullptr;
    QPushButton *m_btnConfirmer = nullptr;
};

}  // namespace Cli

#endif
