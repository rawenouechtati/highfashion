// clientsbilan.h — onglet « Bilan » du module Clients (Cli::BilanPage).
//
// Le bilan relie les deux modules :
//   - module Service            : table SERVICE (tarif facture au client, cout du service, acompte) ;
//   - module Matieres premieres : tables UTILISER et MATIERE_PREMIERE (matieres consommees x prix unitaire).
// REVENUS  = tarif des services facturés aux clients.
// DEPENSES = coût du service, qui contient :
//              . la facture d'achat  = matières utilisées x prix unitaire,
//              . le salaire (main-d'oeuvre) = reste du coût du service.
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

// Diagramme en barres (revenus, achats, salaires, résultat) : valeurs négatives acceptées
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
    // Relit SERVICE, PASSER/CLIENT, EMPLOYE, UTILISER et MATIERE_PREMIERE dans Oracle.
    // Requetes volontairement simples (une table ou une jointure interne, pas de sous-requete dans un JOIN) :
    // Oracle 11g refuse un LEFT JOIN dont la condition contient une sous-requete (ORA-01799). Les liens
    // service -> client / employe / achats sont recomposes ici, et chaque etape signale sa propre erreur.
    void rafraichir();

private slots:
    void exporter();                   // fichier .csv ouvrable dans Excel

private:
    struct LigneService {
        int id = 0;
        QString reference, client, type, employe;
        QDate date;
        double tarif = 0, acompte = 0, cout = 0;
        double achats = 0;             // facture d'achat : matières utilisées x prix unitaire
        double salaire = 0;            // salaire : reste du coût du service
        double depense = 0;            // achats + salaire
        double resultat = 0;           // tarif - dépense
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

}  // namespace Cli

#endif
