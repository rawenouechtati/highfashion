#include <QTimer>
#include <QApplication>
#include "Employes/pointagebadge.h"
#include "clientsacces.h"
#include "clientsachat.h"          // Fidelite::niveauFinal (regle Bronze / Argent / Or)
#include "../arduino.h"

#include <QColor>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlError>
#include <QSqlQuery>
#include <QTime>
#include <QVBoxLayout>
#include <QVariant>

namespace Cli {

// ------------------------------------------------------------------ verification du code

QString AccesDialog::verifier(const QString &code)
{
    QSqlQuery q;
    q.prepare("SELECT prenom FROM client WHERE code_acces = :c");
    q.bindValue(":c", code.trimmed());
    if (!q.exec() || !q.next())
        return "KO:INCONNU";                              // aucun client ne porte ce code
    const QString prenom = q.value(0).toString().trimmed();
    return "OK:" + (prenom.isEmpty() ? QString("Client") : prenom);
}

// ------------------------------------------------------------------ fenetre

AccesDialog::AccesDialog(QWidget *parent, std::function<void()> apresAjout)
    : QDialog(parent), m_apresAjout(std::move(apresAjout))
{
    m_arduino = new Arduino(this);

    setWindowTitle("Contrôle d'accès par code (Arduino)");
    setMinimumSize(600, 520);
    setStyleSheet("QDialog { background:#F5F1E8; }"
                  "QLabel { color:#1F3A4D; background:transparent; font-weight:normal; font-size:10pt; }");

    QVBoxLayout *racine = new QVBoxLayout(this);
    racine->setContentsMargins(16, 16, 16, 16);
    racine->setSpacing(10);

    QLabel *titre = new QLabel(QString("Les touches du clavier de l'Arduino s'écrivent dans le champ « Tester ». "
                                       "Touche # = valider, * = tout effacer, D = effacer le dernier chiffre. "
                                       "Un code correct ajoute %1 points au client.").arg(POINTS_ACCES));
    titre->setWordWrap(true);
    racine->addWidget(titre);

    const QString styleBtn =                              // bouton d'action principal : bordeaux
        "QPushButton { background:#8B1E2D; color:#FFFFFF; border:none; border-radius:7px;"
        "  padding:7px 16px; font-weight:bold; }"
        "QPushButton:hover { background:#711824; }";

    // carte Arduino
    QHBoxLayout *ligneCarte = new QHBoxLayout;
    m_btnConnexion = new QPushButton("Connecter l'Arduino");
    m_btnConnexion->setStyleSheet(
        "QPushButton { background:#1F3A4D; color:#FFFFFF; border:none; border-radius:7px; padding:7px 16px;"
        "  font-weight:bold; }"
        "QPushButton:hover { background:#2B4F68; }");
    m_etat = new QLabel("Carte non connectée");
    ligneCarte->addWidget(m_btnConnexion);
    ligneCarte->addWidget(m_etat, 1);
    racine->addLayout(ligneCarte);

    // dernier résultat (grand)
    m_resultat = new QLabel("En attente d'un code…");
    m_resultat->setAlignment(Qt::AlignCenter);
    m_resultat->setMinimumHeight(90);
    m_resultat->setWordWrap(true);
    m_resultat->setStyleSheet("background:#FFFDF9; border:2px solid #CDBF9F; border-radius:14px;"
                              "color:#1F3A4D; font-size:16pt; font-weight:bold; padding:8px;");
    racine->addWidget(m_resultat);

    racine->addWidget(new QLabel("<b>Journal des codes reçus</b>"));
    m_journal = new QListWidget;
    m_journal->setStyleSheet("QListWidget { background:#FFFDF9; border:1px solid #DCCFB0; border-radius:6px;"
                             " color:#1F2933; }");
    racine->addWidget(m_journal, 1);

    // champ « Tester » : rempli par le clavier de l'Arduino ou à la main
    QHBoxLayout *ligneTest = new QHBoxLayout;
    m_codeTest = new QLineEdit;
    m_codeTest->setPlaceholderText("Code tapé sur le clavier Arduino ou à la main (ex. 419596)");
    m_codeTest->setMaxLength(8);                          // CLIENT.CODE_ACCES = VARCHAR2(8)
    m_codeTest->setMinimumHeight(32);
    QPushButton *btnTester = new QPushButton("Tester");
    btnTester->setStyleSheet(styleBtn);
    ligneTest->addWidget(m_codeTest, 1);
    ligneTest->addWidget(btnTester);
    racine->addLayout(ligneTest);

    // connexions
    connect(btnTester, &QPushButton::clicked, this, [this]() {
        const QString code = m_codeTest->text().trimmed();
        if (!code.isEmpty())
            traiterCode(code, false);
    });
    connect(m_codeTest, &QLineEdit::returnPressed, btnTester, &QPushButton::click);

    connect(m_btnConnexion, &QPushButton::clicked, this, [this]() {
        if (m_arduino->estConnecte()) {
            m_arduino->deconnecter();
            return;
        }
        // essai direct sur COM9
for (QWidget *w : QApplication::allWidgets())
    if (auto *pb = qobject_cast<PointageBadge *>(w))
        pb->libererPort("COM9");
if (!m_arduino->connecter("COM9"))
    QMessageBox::warning(this, "Arduino", "COM9 : " + m_arduino->getserial()->errorString());
    });
    connect(m_arduino, &Arduino::etatChange, this, [this](bool connecte) {
        m_btnConnexion->setText(connecte ? "Déconnecter l'Arduino" : "Connecter l'Arduino");
        m_etat->setText(connecte ? "Carte connectée sur " + m_arduino->portUtilise()
                                 : QString("Carte non connectée"));
    });
    connect(m_arduino, &Arduino::etatChange, this, [this](bool c) { if (c) { m_arduino->getserial()->setDataTerminalReady(false); QTimer::singleShot(200, this, [this]() { m_arduino->getserial()->setDataTerminalReady(true); }); } });
    connect(m_arduino, &Arduino::ligneRecue, this, [this](const QString &ligne) { ligneRecue(ligne); });
}

// ------------------------------------------------------------------ messages de l'Arduino

void AccesDialog::ligneRecue(const QString &ligne)
{
    journaliser("Recu : " + ligne, "#1F3A4D");
    if (ligne == "READY") {
        journaliser("Carte Arduino prête", "#2E7D32");
        return;
    }
    if (ligne.startsWith("KEY:") && ligne.size() >= 5) {   // une touche du clavier
        toucheRecue(ligne.at(4));
        return;
    }
    if (ligne.startsWith("CODE:"))                         // ancien protocole : code complet
        traiterCode(ligne.mid(5).trimmed(), true);
}

// une touche du clavier 4x4 : elle s'ecrit dans le champ « Tester »
void AccesDialog::toucheRecue(QChar touche)
{
    if (touche.isDigit()) {
        if (m_codeTest->text().size() < m_codeTest->maxLength())
            m_codeTest->setText(m_codeTest->text() + touche);
    } else if (touche == '*') {                            // tout effacer
        m_codeTest->clear();
    } else if (touche == 'D') {                            // effacer le dernier chiffre
        m_codeTest->backspace();
    } else if (touche == '#') {                            // valider
        const QString code = m_codeTest->text().trimmed();
        if (code.isEmpty())
            return;
        traiterCode(code, true);
        m_codeTest->clear();
    }
    // A, B, C : sans effet
}

// ------------------------------------------------------------------ code + points

void AccesDialog::traiterCode(const QString &code, bool depuisArduino)
{
    // 1) le code existe-t-il dans la base ?
    QSqlQuery q;
    q.prepare("SELECT id, prenom, NVL(points, 0), niveau FROM client WHERE code_acces = :c");
    q.bindValue(":c", code);
    const bool existe = q.exec() && q.next();

    QString message;
    QString couleur;

    if (!existe) {
        message = "CODE INEXISTANT";
        couleur = "#C0392B";
    } else {
        const int id = q.value(0).toInt();
        QString prenom = q.value(1).toString().trimmed();
        if (prenom.isEmpty())
            prenom = "Client";
        const int total = q.value(2).toInt() + POINTS_ACCES;
        const QString niveau = Fidelite::niveauFinal(q.value(3).toString(), total);

        // 2) +10 points dans la base (le niveau suit : Bronze / Argent / Or)
        QSqlQuery up;
        up.prepare("UPDATE client SET points = NVL(points, 0) + :p, niveau = :n WHERE id = :id");
        up.bindValue(":p", POINTS_ACCES);
        up.bindValue(":n", niveau);
        up.bindValue(":id", id);
        if (up.exec()) {
            message = QString("CODE EXISTE — Bienvenue %1\n+%2 points (total %3 · %4)")
                          .arg(prenom).arg(POINTS_ACCES).arg(total).arg(niveau);
            couleur = "#2E7D32";
            if (m_apresAjout)
                m_apresAjout();                           // le tableau des clients est relu
        } else {
            message = "CODE EXISTE — mais les points n'ont pas pu être ajoutés";
            couleur = "#C0392B";
            QMessageBox::warning(this, "Points", up.lastError().text());
        }
    }

    m_resultat->setStyleSheet(QString("background:#FFFDF9; border:3px solid %1; border-radius:14px;"
                                      "color:%1; font-size:16pt; font-weight:bold; padding:8px;").arg(couleur));
    m_resultat->setText(message);
    journaliser(QString("Code %1  →  %2%3").arg(code, QString(message).replace('\n', ' '),
                                                  depuisArduino ? QString() : QString("  (test)")),
                couleur);
}

void AccesDialog::journaliser(const QString &texte, const QString &couleur)
{
    QListWidgetItem *it = new QListWidgetItem(QTime::currentTime().toString("HH:mm:ss") + "   " + texte);
    it->setForeground(QColor(couleur));
    m_journal->insertItem(0, it);
}

}  // namespace Cli
