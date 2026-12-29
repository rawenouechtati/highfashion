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


class ModuleClients : public QMainWindow
{
    Q_OBJECT

public:
    explicit ModuleClients(QWidget *parent = nullptr, bool integre = false);
    ~ModuleClients();
    void rafraichir() { chargerClients(); }

private slots:

    void on_pushButton_13_clicked();
    void on_pushButtonOuvrir_clicked();
    void on_pushButtonEnregistrer_clicked();
    void on_pushButtonAnnuler_clicked();
    void on_pushButton_4_clicked();
    void rechercherClients(const QString &texte);
    void trierClients();
    void onAjouterClicked();
    void onModifierClicked();
    void onAchatClicked();
    void ouvrirChatbot();
    void afficherNotificationAnniversaire(const ClientInfo &c);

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
    QLineEdit *editCode = nullptr;

    QStackedWidget *pagesCentre = nullptr;
    QVBoxLayout    *layStats = nullptr;
    QPushButton    *ongletClients = nullptr;
    QPushButton    *ongletStats = nullptr;
    QPushButton    *ongletIA = nullptr;
    QPushButton    *ongletBilan = nullptr;
    BilanPage      *pageBilan = nullptr;
    QWidget        *pageIA = nullptr;
    QVBoxLayout    *layIA = nullptr;
    ChatDialog     *chatPage = nullptr;
    int             iaLigne = -2;
    bool            iaAJour = false;
    void afficherPageIA();
    void afficherOnglet(int i);

    QLabel      *lblRecoTitre = nullptr;
    QWidget     *recoCorps = nullptr;
    QVBoxLayout *layReco = nullptr;
    QString      recoCle;
    void majRecommandations();
    void rafraichirStatistiques();

    QList<QPushButton*> boutonsMenu;
    QString styleMenuActif;
    QString styleMenuNormal;
    void activerMenu(QPushButton *actif);
    void majDiagramme();

};

}

#endif
