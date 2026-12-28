#ifndef MODULECLIENTS_H
#define MODULECLIENTS_H

#include <QMainWindow>
#include <QTimer>
#include <QWidget>
#include <QVector>
#include <QList>
#include <QString>
#include <QDate>
#include <QPushButton>



class QDateEdit;
class QLabel;
class QLineEdit;
class QStackedWidget;
class QVBoxLayout;

QT_BEGIN_NAMESPACE
namespace Ui { class ModuleClients; }
QT_END_NAMESPACE

namespace Cli {

struct ClientInfo;
class ChatDialog;
class BilanPage;

class DiagrammeWidget : public QWidget
{
public:
    explicit DiagrammeWidget(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumHeight(120);
    }
    void setDonnees(const QVector<int> &c, int sel) { comptes = c; trancheSel = sel; update(); }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QVector<int> comptes = QVector<int>(5, 0);
    int trancheSel = -1;
};



// Module Clients : meme principe que Art::ModuleArticles et Mat::ModuleMatieres.
// integre = true : le module est une simple page de la fenetre principale (menu lateral masque).
class ModuleClients : public QMainWindow
{
    Q_OBJECT

public:
    explicit ModuleClients(QWidget *parent = nullptr, bool integre = false);
    ~ModuleClients();
    void rafraichir() { chargerClients(); }     // relit la table CLIENT (appele a chaque affichage)

private slots:

    void on_pushButton_13_clicked();
    void on_pushButtonOuvrir_clicked();        // bouton "ouvrir" (contrat)
    void on_pushButtonEnregistrer_clicked();
    void on_pushButtonAnnuler_clicked();
    void on_pushButton_4_clicked();            // bouton "supprimer"
    void rechercherClients(const QString &texte);
    void trierClients();
    void onAjouterClicked();
    void onModifierClicked();
    void onAchatClicked();                     // achat d'un article : points + niveau
    void ouvrirChatbot();                      // assistant virtuel (fenêtre de discussion)
    void afficherNotificationAnniversaire(const ClientInfo &c);   // petite notification : anniversaire + réduction

private:
    Ui::ModuleClients *ui;
    void viderChamps();
    bool emailValide(const QString &email) const;
    bool modeAjout = false;
    bool modeModif = false;
    int ligneModif = -1;
    QTimer *timerHorloge;
    void chargerClients();

    DiagrammeWidget *diagramme;

    QDateEdit *editNaissance = nullptr;
    QLineEdit *editPrenom = nullptr;
    QLineEdit *editCode = nullptr;      // code d'accès (aléatoire, lecture seule)

    // onglets « Clients | Statistiques »
    QStackedWidget *pagesCentre = nullptr;
    QVBoxLayout    *layStats = nullptr;
    QPushButton    *ongletClients = nullptr;
    QPushButton    *ongletStats = nullptr;
    QPushButton    *ongletIA = nullptr;          // onglet « Assistant IA »
    QPushButton    *ongletBilan = nullptr;       // onglet « Bilan » (Service + Matieres premieres)
    BilanPage      *pageBilan = nullptr;
    QWidget        *pageIA = nullptr;
    QVBoxLayout    *layIA = nullptr;
    ChatDialog     *chatPage = nullptr;
    int             iaLigne = -2;
    bool            iaAJour = false;
    void afficherPageIA();
    void afficherOnglet(int i);

    // bloc « Recommandations » : suit le client sélectionné dans le tableau (nom + modèles adaptés à son profil)
    QLabel      *lblRecoTitre = nullptr;
    QWidget     *recoCorps = nullptr;
    QVBoxLayout *layReco = nullptr;
    QString      recoCle;                       // client affiché (évite de reconstruire le bloc pour rien)
    void majRecommandations();
    void rafraichirStatistiques();

    QList<QPushButton*> boutonsMenu;
    QString styleMenuActif;
    QString styleMenuNormal;
    void activerMenu(QPushButton *actif);
    void majDiagramme();

};

}  // namespace Cli

#endif // MODULECLIENTS_H