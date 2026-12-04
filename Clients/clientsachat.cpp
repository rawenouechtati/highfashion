#include "clientsachat.h"

#include <QAbstractItemView>
#include <QDate>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QVariant>
#include <QtGlobal>

namespace Cli {

// ------------------------------------------------------------------ regle de fidelite

namespace Fidelite {

static int rang(const QString &niveau)
{
    const QString n = niveau.trimmed().toLower();
    if (n == "or")     return 3;
    if (n == "argent") return 2;
    return 1;
}

int pointsPour(double prix)
{
    if (prix <= 0.0)
        return 0;
    return qMax(1, int(prix / DT_PAR_POINT));
}

QString niveauPour(int points)
{
    if (points >= SEUIL_OR)
        return "Or";
    if (points >= SEUIL_ARGENT)
        return "Argent";
    return "Bronze";
}

QString niveauFinal(const QString &actuel, int points)
{
    const QString calcule = niveauPour(points);
    if (actuel.trimmed().isEmpty() || rang(calcule) > rang(actuel))
        return calcule;
    return actuel;                       // un client ne perd jamais son niveau
}

}  // namespace Fidelite

namespace {

// cree la table des achats si elle n'existe pas encore (l'erreur « existe deja » est sans importance)
void preparerBase()
{
    static bool fait = false;
    if (fait)
        return;
    fait = true;
    QSqlQuery q;
    q.exec("CREATE TABLE achat_client ("
           "id NUMBER PRIMARY KEY, "
           "id_client NUMBER NOT NULL, "
           "id_article NUMBER NOT NULL, "
           "date_achat DATE DEFAULT SYSDATE, "
           "prix NUMBER(12,3), "
           "points NUMBER(10))");
}

QString dt(double v)
{
    return QString::number(v, 'f', 2) + " DT";
}

QTableWidget *creerTable(const QStringList &entetes)
{
    QTableWidget *t = new QTableWidget(0, entetes.size());
    t->setHorizontalHeaderLabels(entetes);
    t->verticalHeader()->setVisible(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setAlternatingRowColors(true);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->setStyleSheet(
        "QTableWidget { background:#FFFFFF; alternate-background-color:#F8F4EA; color:#1F3A4D;"
        "  gridline-color:#E6DFCC; border:1px solid #D9CFB8; }"
        "QHeaderView::section { background:#1F3A4D; color:#FFFFFF; font-weight:bold;"
        "  padding:6px; border:0; }");
    return t;
}

QTableWidgetItem *cellule(const QString &texte, bool droite = false)
{
    QTableWidgetItem *it = new QTableWidgetItem(texte);
    if (droite)
        it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    return it;
}

}  // namespace

// ------------------------------------------------------------------ fenetre d'achat

AchatDialog::AchatDialog(int idClient, const QString &nomClient, int pointsActuels,
                         const QString &niveauActuel, QWidget *parent)
    : QDialog(parent), m_idClient(idClient), m_nom(nomClient),
      m_points(pointsActuels), m_niveau(niveauActuel)
{
    preparerBase();
    setWindowTitle("Achat d'un article");
    setMinimumSize(760, 560);
    setStyleSheet("QDialog { background:#F5F1E8; } QLabel { color:#1F3A4D; background:transparent; }");

    QVBoxLayout *racine = new QVBoxLayout(this);
    racine->setContentsMargins(16, 16, 16, 16);
    racine->setSpacing(10);

    QLabel *titre = new QLabel(QString("Achat d'un article — <b>%1</b>").arg(m_nom.toHtmlEscaped()));
    titre->setStyleSheet("font-size:14pt;");
    QLabel *etat = new QLabel(QString("Points actuels : <b>%1</b> · niveau : <b>%2</b> · "
                                      "règle : 1 point pour %3 DT (Argent dès %4 points, Or dès %5 points)")
                                  .arg(m_points).arg(m_niveau.toHtmlEscaped())
                                  .arg(int(Fidelite::DT_PAR_POINT))
                                  .arg(Fidelite::SEUIL_ARGENT).arg(Fidelite::SEUIL_OR));
    etat->setWordWrap(true);
    racine->addWidget(titre);
    racine->addWidget(etat);

    racine->addWidget(new QLabel("<b>Articles disponibles</b> (module Articles) — choisissez l'article acheté :"));
    m_articles = creerTable({"Article", "Maison", "Prix (DT)", "Points gagnés"});
    racine->addWidget(m_articles, 3);

    m_resume = new QLabel("Sélectionnez un article.");
    m_resume->setStyleSheet("color:#8B1E2D; font-weight:bold;");
    racine->addWidget(m_resume);

    racine->addWidget(new QLabel("<b>Historique des achats</b> de ce client :"));
    m_histo = creerTable({"Date", "Article", "Prix (DT)", "Points"});
    racine->addWidget(m_histo, 2);

    m_btnConfirmer = new QPushButton("Confirmer l'achat");
    m_btnConfirmer->setEnabled(false);
    m_btnConfirmer->setMinimumHeight(38);
    m_btnConfirmer->setStyleSheet(
        "QPushButton { background:#8B1E2D; color:#FFFFFF; border:0; border-radius:6px;"
        "  padding:8px 20px; font-weight:bold; }"
        "QPushButton:hover { background:#A02437; }"
        "QPushButton:disabled { background:#D9CFB8; color:#FFFFFF; }");
    QPushButton *fermer = new QPushButton("Fermer");
    fermer->setMinimumHeight(38);
    fermer->setStyleSheet(
        "QPushButton { background:#FFFFFF; color:#1F3A4D; border:1px solid #C9BFA8; border-radius:6px;"
        "  padding:8px 20px; }"
        "QPushButton:hover { background:#F5F1E8; }");
    QHBoxLayout *boutons = new QHBoxLayout;
    boutons->addStretch();
    boutons->addWidget(fermer);
    boutons->addWidget(m_btnConfirmer);
    racine->addLayout(boutons);

    connect(m_articles, &QTableWidget::itemSelectionChanged, this, [this]() { selectionChangee(); });
    connect(m_btnConfirmer, &QPushButton::clicked, this, [this]() { confirmer(); });
    connect(fermer, &QPushButton::clicked, this, &QDialog::accept);

    chargerArticles();
    chargerHistorique();
}

void AchatDialog::chargerArticles()
{
    m_articles->setRowCount(0);
    QSqlQuery q;
    if (!q.exec("SELECT id, nom, maison, prix FROM article WHERE UPPER(statut) = 'DISPONIBLE' ORDER BY nom")) {
        m_resume->setText("Articles illisibles : " + q.lastError().text().left(160));
        return;
    }
    while (q.next()) {
        const double prix = q.value(3).toDouble();
        const int r = m_articles->rowCount();
        m_articles->insertRow(r);
        QTableWidgetItem *nom = cellule(q.value(1).toString());
        nom->setData(Qt::UserRole, q.value(0).toInt());          // identifiant de l'article
        m_articles->setItem(r, 0, nom);
        m_articles->setItem(r, 1, cellule(q.value(2).toString()));
        QTableWidgetItem *p = cellule(dt(prix), true);
        p->setData(Qt::UserRole, prix);
        m_articles->setItem(r, 2, p);
        m_articles->setItem(r, 3, cellule("+" + QString::number(Fidelite::pointsPour(prix)), true));
    }
    if (m_articles->rowCount() == 0)
        m_resume->setText("Aucun article disponible dans le catalogue.");
}

void AchatDialog::chargerHistorique()
{
    m_histo->setRowCount(0);
    QSqlQuery q;
    q.prepare("SELECT ac.date_achat, NVL(a.nom, '(article supprimé)'), ac.prix, ac.points "
              "FROM achat_client ac LEFT JOIN article a ON a.id = ac.id_article "
              "WHERE ac.id_client = :c ORDER BY ac.date_achat DESC, ac.id DESC");
    q.bindValue(":c", m_idClient);
    if (!q.exec())
        return;
    while (q.next()) {
        const int r = m_histo->rowCount();
        m_histo->insertRow(r);
        m_histo->setItem(r, 0, cellule(q.value(0).toDate().toString("dd/MM/yyyy")));
        m_histo->setItem(r, 1, cellule(q.value(1).toString()));
        m_histo->setItem(r, 2, cellule(dt(q.value(2).toDouble()), true));
        m_histo->setItem(r, 3, cellule("+" + QString::number(q.value(3).toInt()), true));
    }
}

void AchatDialog::selectionChangee()
{
    const int r = m_articles->currentRow();
    if (r < 0) {
        m_btnConfirmer->setEnabled(false);
        return;
    }
    const double prix = m_articles->item(r, 2)->data(Qt::UserRole).toDouble();
    const int gain = Fidelite::pointsPour(prix);
    const int total = m_points + gain;
    m_resume->setText(QString("Points gagnés : +%1  →  total %2 points  ·  niveau : %3")
                          .arg(gain).arg(total).arg(Fidelite::niveauFinal(m_niveau, total)));
    m_btnConfirmer->setEnabled(true);
}

void AchatDialog::confirmer()
{
    const int r = m_articles->currentRow();
    if (r < 0)
        return;
    const int idArticle = m_articles->item(r, 0)->data(Qt::UserRole).toInt();
    const QString nomArticle = m_articles->item(r, 0)->text();
    const double prix = m_articles->item(r, 2)->data(Qt::UserRole).toDouble();
    const int gain = Fidelite::pointsPour(prix);
    const int total = m_points + gain;
    const QString niveau = Fidelite::niveauFinal(m_niveau, total);

    const QString question = QString("Client : %1\nArticle : %2 (%3)\nPoints gagnés : +%4  →  total %5\n"
                                     "Niveau : %6\n\nL'article sera marqué « Vendu ». Confirmer l'achat ?")
                                 .arg(m_nom, nomArticle, dt(prix)).arg(gain).arg(total).arg(niveau);
    if (QMessageBox::question(this, "Confirmer l'achat", question) != QMessageBox::Yes)
        return;

    QSqlDatabase db = QSqlDatabase::database();
    const bool transaction = db.transaction();
    bool ok = true;
    QString erreur;

    // 1) l'article doit etre toujours disponible
    {
        QSqlQuery q;
        q.prepare("UPDATE article SET statut = 'Vendu' WHERE id = :id AND UPPER(statut) = 'DISPONIBLE'");
        q.bindValue(":id", idArticle);
        ok = q.exec() && q.numRowsAffected() != 0;       // -1 : nombre de lignes inconnu du pilote
        if (!ok)
            erreur = q.lastError().isValid() ? q.lastError().text() : "Cet article n'est plus disponible.";
    }
    // 2) enregistrement de l'achat
    if (ok) {
        int idAchat = 1;
        QSqlQuery qn;
        if (qn.exec("SELECT NVL(MAX(id), 0) + 1 FROM achat_client") && qn.next())
            idAchat = qn.value(0).toInt();
        QSqlQuery q;
        q.prepare("INSERT INTO achat_client (id, id_client, id_article, date_achat, prix, points) "
                  "VALUES (:id, :c, :a, SYSDATE, :prix, :pts)");
        q.bindValue(":id", idAchat);
        q.bindValue(":c", m_idClient);
        q.bindValue(":a", idArticle);
        q.bindValue(":prix", prix);
        q.bindValue(":pts", gain);
        ok = q.exec();
        if (!ok)
            erreur = q.lastError().text();
    }
    // 3) points et niveau du client
    if (ok) {
        QSqlQuery q;
        q.prepare("UPDATE client SET points = NVL(points, 0) + :p, niveau = :n WHERE id = :id");
        q.bindValue(":p", gain);
        q.bindValue(":n", niveau);
        q.bindValue(":id", m_idClient);
        ok = q.exec();
        if (!ok)
            erreur = q.lastError().text();
    }

    if (!ok) {
        if (transaction)
            db.rollback();                               // rien n'est modifie
        QMessageBox::critical(this, "Achat impossible", erreur);
        chargerArticles();
        return;
    }
    if (transaction)
        db.commit();

    m_fait = true;
    m_points = total;
    m_niveau = niveau;
    QMessageBox::information(this, "Achat enregistré",
                             QString("%1 a gagné %2 points (total %3).\nNiveau : %4")
                                 .arg(m_nom).arg(gain).arg(total).arg(niveau));
    accept();
}

}  // namespace Cli
