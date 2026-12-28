#include "themeglobal.h"
#include "clientsbilan.h"

#include <QAbstractItemView>
#include <QDesktopServices>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPair>
#include <QPushButton>
#include <QHash>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTabWidget>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <QVariant>
#include <QtGlobal>

namespace Cli {

namespace {

const char *MARINE = "#1F3A4D";

QString dt(double v)                       // 1234.5 -> « 1234.50 DT »
{
    return QString::number(v, 'f', 2) + " DT";
}

QString csvNombre(double v)                // virgule décimale : Excel en français lit un nombre
{
    return QString::number(v, 'f', 2).replace('.', ',');
}

QString csvChamp(const QString &s)
{
    QString t = s;
    t.replace('"', "\"\"");
    if (t.contains(';') || t.contains('"') || t.contains('\n'))
        return "\"" + t + "\"";
    return t;
}

QTableWidgetItem *cellule(const QString &texte, bool droite = false, bool gras = false,
                          const QString &couleur = QString())
{
    QTableWidgetItem *it = new QTableWidgetItem(texte);
    it->setFlags(it->flags() & ~Qt::ItemIsEditable);
    if (droite)
        it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    if (gras) {
        QFont f = it->font();
        f.setBold(true);
        it->setFont(f);
    }
    if (!couleur.isEmpty())
        it->setForeground(QColor(couleur));
    return it;
}

QString couleurResultat(double v)
{
    return v < 0 ? "#C0392B" : "#2E7D32";
}

QTableWidget *creerTable(const QStringList &entetes)
{
    QTableWidget *t = new QTableWidget(0, entetes.size());
    t->setHorizontalHeaderLabels(entetes);
    t->verticalHeader()->setVisible(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setAlternatingRowColors(true);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->setStyleSheet(
        "QTableWidget { background:#FFFDF9; alternate-background-color:#FBF8F1; color:#1F2933;"
        "  gridline-color:#ECE4D0; border:0; selection-background-color:#F4DFE2; selection-color:#1F3A4D; }"
        "QHeaderView::section { background:#1F3A4D; color:#FFFFFF; font-weight:bold;"
        "  padding:6px; border:0; }");
    return t;
}

}  // namespace

// ------------------------------------------------------------------ diagramme

BilanChart::BilanChart(QWidget *parent) : QWidget(parent)
{
    setMinimumHeight(200);
}

void BilanChart::setDonnees(const QStringList &noms, const QVector<double> &valeurs)
{
    m_noms = noms;
    m_valeurs = valeurs;
    update();
}

void BilanChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), ThemeGlobal::fond("#FFFDF9"));
    const int n = m_valeurs.size();
    if (n == 0)
        return;

    double minV = 0, maxV = 0;
    for (double v : m_valeurs) {
        minV = qMin(minV, v);
        maxV = qMax(maxV, v);
    }
    if (maxV - minV < 1.0)
        maxV = minV + 1.0;
    const double plage = maxV - minV;

    const int margeG = 56, margeD = 12, margeH = 22, margeB = 26;
    const QRect zone(margeG, margeH, width() - margeG - margeD, height() - margeH - margeB);
    auto yDe = [&](double v) { return zone.bottom() - int((v - minV) / plage * zone.height()); };

    // lignes de repère
    for (int i = 0; i <= 4; ++i) {
        const double v = minV + plage * i / 4.0;
        const int y = yDe(v);
        p.setPen(ThemeGlobal::trait("#ECE4D0"));
        p.drawLine(zone.left(), y, zone.right(), y);
        p.setPen(ThemeGlobal::texte(MARINE));
        p.drawText(0, y - 8, margeG - 6, 16, Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(v, 'f', 0));
    }
    const int y0 = yDe(0);
    p.setPen(QPen(ThemeGlobal::texte(MARINE), 1));
    p.drawLine(zone.left(), y0, zone.right(), y0);

    const QStringList couleurs = {"#1F3A4D", "#C9A66B", "#8B1E2D", "#4F7857"};
    const int largeurCase = zone.width() / n;
    const int largeurBarre = largeurCase * 5 / 10;
    for (int i = 0; i < n; ++i) {
        const double v = m_valeurs[i];
        const int yv = yDe(v);
        const int x = zone.left() + i * largeurCase + (largeurCase - largeurBarre) / 2;
        const QRect barre(x, qMin(yv, y0), largeurBarre, qAbs(yv - y0));
        QColor c = ThemeGlobal::adapter(QColor(couleurs.value(i % couleurs.size())));
        if (i == n - 1 && v < 0)
            c = ThemeGlobal::texte("#C0392B");
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawRoundedRect(barre, 3, 3);

        p.setPen(ThemeGlobal::texte(MARINE));
        const QRect etiquette(x - 20, v >= 0 ? barre.top() - 16 : barre.bottom() + 2,
                              largeurBarre + 40, 14);
        p.drawText(etiquette, Qt::AlignCenter, QString::number(v, 'f', 0));
        p.drawText(zone.left() + i * largeurCase, height() - margeB + 6, largeurCase, 16,
                   Qt::AlignCenter, m_noms.value(i));
    }
}

// ------------------------------------------------------------------ page

BilanPage::BilanPage(QWidget *parent) : QWidget(parent)
{
    QVBoxLayout *racine = new QVBoxLayout(this);
    racine->setContentsMargins(0, 0, 0, 0);
    racine->setSpacing(12);

    // ---- cartes d'indicateurs (même style que l'onglet Statistiques) ----
    auto carte = [](const QString &titre, QLabel **valeur, const QString &bandeau, const QString &texte) {
        QFrame *f = new QFrame;
        f->setObjectName("kpiBilan");
        f->setStyleSheet("#kpiBilan { background:#FFFDF9; border:1px solid #EADFD0; border-radius:12px; }");
        QVBoxLayout *l = new QVBoxLayout(f);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(0);
        QLabel *lt = new QLabel(titre);
        lt->setStyleSheet(QString("background:%1; color:%2; font-weight:bold; font-size:10pt; padding:6px 14px;"
                                  " border-top-left-radius:11px; border-top-right-radius:11px;")
                              .arg(bandeau, texte));
        *valeur = new QLabel("0.00 DT");
        (*valeur)->setStyleSheet("background:transparent; color:#1F3A4D; font-size:18pt; padding:6px 14px;");
        l->addWidget(lt);
        l->addWidget(*valeur);
        return f;
    };
    QHBoxLayout *kpis = new QHBoxLayout;
    kpis->setSpacing(14);
    kpis->addWidget(carte("Revenus (services facturés)", &m_valRevenus, "#4F7857", "#FFFFFF"), 1);
    kpis->addWidget(carte("Dépenses (achats + salaires)", &m_valDepenses, "#8B1E2D", "#FFFFFF"), 1);
    kpis->addWidget(carte("Résultat net", &m_valResultat, "#1F3A4D", "#FFFFFF"), 1);
    kpis->addWidget(carte("Marge nette", &m_valMarge, "#C9A66B", "#1F3A4D"), 1);
    racine->addLayout(kpis);

    m_info = new QLabel;
    m_info->setWordWrap(true);
    m_info->setStyleSheet("background:rgba(255,253,249,215); color:#1F2933; font-weight:normal; font-size:10pt;"
                          " border-radius:8px; padding:6px 10px;");
    racine->addWidget(m_info);

    // ---- onglets : par service / matières utilisées / synthèse ----
    QTabWidget *onglets = new QTabWidget;
    onglets->setStyleSheet(
        "QTabWidget::pane { border:1px solid #DCCFB0; background:#FFFDF9; }"
        "QTabBar::tab { background:#F5F1E8; color:#1F3A4D; padding:6px 16px; border:1px solid #DCCFB0; }"
        "QTabBar::tab:selected { background:#1F3A4D; color:#FFFFFF; }");

    m_tabService = creerTable({"Référence", "Date", "Client", "Type", "Employé",
                               "Revenu (tarif)", "Facture d'achat", "Salaire", "Dépense", "Résultat"});
    onglets->addTab(m_tabService, "Par service");

    m_tabMatieres = creerTable({"Matière première", "Quantité utilisée", "Prix unitaire", "Montant (facture d'achat)"});
    onglets->addTab(m_tabMatieres, "Matières utilisées");

    QWidget *synthese = new QWidget;
    QHBoxLayout *ls = new QHBoxLayout(synthese);
    m_tabSynthese = creerTable({"Libellé", "Montant"});
    m_tabSynthese->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tabSynthese->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_chart = new BilanChart;
    ls->addWidget(m_tabSynthese, 3);
    ls->addWidget(m_chart, 2);
    onglets->addTab(synthese, "Synthèse");
    racine->addWidget(onglets, 1);

    // ---- boutons ----
    const QString styleBtn =                              // Actualiser : marine
        "QPushButton { background:#1F3A4D; color:#FFFFFF; border:none; border-radius:7px;"
        "  padding:7px 18px; font-weight:bold; }"
        "QPushButton:hover { background:#2B4F68; }";
    const QString styleBtnExport =                        // Exporter : bordeaux
        "QPushButton { background:#8B1E2D; color:#FFFFFF; border:none; border-radius:7px;"
        "  padding:7px 18px; font-weight:bold; }"
        "QPushButton:hover { background:#711824; }";
    QPushButton *btnActualiser = new QPushButton("Actualiser");
    QPushButton *btnExport = new QPushButton("Exporter Excel (.csv)");
    btnActualiser->setStyleSheet(styleBtn);
    btnExport->setStyleSheet(styleBtnExport);
    btnActualiser->setCursor(Qt::PointingHandCursor);
    btnExport->setCursor(Qt::PointingHandCursor);
    QHBoxLayout *boutons = new QHBoxLayout;
    boutons->addStretch();
    boutons->addWidget(btnActualiser);
    boutons->addWidget(btnExport);
    racine->addLayout(boutons);

    connect(btnActualiser, &QPushButton::clicked, this, [this]() { rafraichir(); });
    connect(btnExport, &QPushButton::clicked, this, &BilanPage::exporter);

    rafraichir();
}

void BilanPage::rafraichir()
{
    m_lignes.clear();
    m_matieres.clear();
    QStringList avertissements;

    auto erreurOracle = [](const QSqlQuery &q) {
        return q.lastError().text().simplified().left(220);
    };

    QSqlDatabase db = QSqlDatabase::database();
    const bool connecte = db.isValid() && db.isOpen();
    if (!connecte)
        avertissements << "Base Oracle non connectée : ouvrez la session puis cliquez sur Actualiser.";

    bool serviceLu = false;
    if (connecte) {
        // 1) SERVICE : tarif facture, cout du service, acompte (une seule table, aucune jointure)
        {
            QSqlQuery q;
            if (q.exec("SELECT id, type_service, date_debut, tarif, cout_service, acompte_verse "
                       "FROM service ORDER BY date_debut, id")) {
                serviceLu = true;
                while (q.next()) {
                    LigneService l;
                    l.id = q.value(0).toInt();
                    l.type = q.value(1).toString();
                    l.date = q.value(2).toDate();
                    l.tarif = q.value(3).toDouble();
                    l.cout = q.value(4).toDouble();
                    l.acompte = q.value(5).toDouble();
                    m_lignes.append(l);
                }
            } else {
                QString msg = "Table SERVICE illisible : " + erreurOracle(q);
                if (msg.contains("ORA-00942"))       // table ou vue inexistante pour cet utilisateur
                    msg += " (le script SQL de la base a-t-il été exécuté avec l'utilisateur de connexion ?)";
                avertissements << msg;
            }
        }
    }

    if (serviceLu) {                                 // le reste n'a de sens que si SERVICE est lisible
        // 2) SERVICE.REFERENCE : colonne ajoutee par le script SQL ; si elle manque, la reference est recalculee
        QHash<int, QString> references;
        {
            QSqlQuery q;
            if (q.exec("SELECT id, reference FROM service")) {
                while (q.next())
                    references.insert(q.value(0).toInt(), q.value(1).toString().trimmed());
            }
        }

        // 3) client(s) du service : PASSER (id_service, id_client) + CLIENT, jointure interne simple
        QHash<int, QStringList> clients;
        {
            QSqlQuery q;
            if (q.exec("SELECT p.id_service, c.prenom, c.nom FROM passer p "
                       "JOIN client c ON c.id = p.id_client ORDER BY p.id_service, c.id")) {
                while (q.next()) {
                    const QString nom = (q.value(1).toString() + " " + q.value(2).toString()).simplified();
                    if (!nom.isEmpty())
                        clients[q.value(0).toInt()].append(nom);
                }
            } else {
                avertissements << "Clients des services (PASSER) illisibles : " + erreurOracle(q);
            }
        }

        // 4) employe(s) affecte(s) au service : EMPLOYE.ID_SERVICE
        QHash<int, QStringList> employes;
        {
            QSqlQuery q;
            if (q.exec("SELECT id_service, prenom, nom FROM employe WHERE id_service IS NOT NULL "
                       "ORDER BY id_service, id")) {
                while (q.next()) {
                    const QString nom = (q.value(1).toString() + " " + q.value(2).toString()).simplified();
                    if (!nom.isEmpty())
                        employes[q.value(0).toInt()].append(nom);
                }
            } else {
                avertissements << "Employés illisibles : " + erreurOracle(q);
            }
        }

        // 5) facture d'achat par service = matieres utilisees x prix unitaire (UTILISER + MATIERE_PREMIERE)
        QHash<int, double> achats;
        {
            QSqlQuery q;
            if (q.exec("SELECT u.id_service, SUM(u.quantite_utilisee * m.prix_unitaire) "
                       "FROM utiliser u JOIN matiere_premiere m ON m.id = u.id_matiere "
                       "GROUP BY u.id_service")) {
                while (q.next())
                    achats.insert(q.value(0).toInt(), q.value(1).toDouble());
            } else {
                avertissements << "Matières utilisées indisponibles (UTILISER / MATIERE_PREMIERE) : " + erreurOracle(q);
            }
        }

        // 6) detail des matieres premieres utilisees par les services
        {
            QSqlQuery q;
            if (q.exec("SELECT m.nom, SUM(u.quantite_utilisee), m.prix_unitaire, "
                       "SUM(u.quantite_utilisee * m.prix_unitaire) "
                       "FROM utiliser u JOIN matiere_premiere m ON m.id = u.id_matiere "
                       "GROUP BY m.nom, m.prix_unitaire ORDER BY 4 DESC")) {
                while (q.next()) {
                    LigneMatiere m;
                    m.nom = q.value(0).toString();
                    m.quantite = q.value(1).toDouble();
                    m.prix = q.value(2).toDouble();
                    m.montant = q.value(3).toDouble();
                    m_matieres.append(m);
                }
            }
        }

        // 7) assemblage : une ligne de bilan par service
        for (LigneService &l : m_lignes) {
            l.reference = references.value(l.id);
            if (l.reference.isEmpty())
                l.reference = QString("SRV-%1-%2").arg(l.date.isValid() ? l.date.year() : QDate::currentDate().year())
                                  .arg(l.id, 4, 10, QChar('0'));
            l.client = clients.value(l.id).join(", ");
            const QStringList emp = employes.value(l.id);
            l.employe = emp.size() <= 2 ? emp.join(", ")
                                        : emp.mid(0, 2).join(", ") + QString(" +%1").arg(emp.size() - 2);
            l.achats = achats.value(l.id, 0.0);
            l.salaire = qMax(0.0, l.cout - l.achats);          // le coût du service contient achats + salaire
            l.depense = l.achats + l.salaire;
            l.resultat = l.tarif - l.depense;
        }
    }

    // 3) totaux
    m_revenus = m_encaisse = m_achats = m_salaires = 0;
    for (const LigneService &l : m_lignes) {
        m_revenus += l.tarif;
        m_encaisse += l.acompte;
        m_achats += l.achats;
        m_salaires += l.salaire;
    }
    const double depenses = m_achats + m_salaires;
    const double resultat = m_revenus - depenses;
    const double marge = m_revenus > 0 ? resultat / m_revenus : 0;

    // 4) affichage
    m_valRevenus->setText(dt(m_revenus));
    m_valDepenses->setText(dt(depenses));
    m_valResultat->setText(dt(resultat));
    m_valResultat->setStyleSheet(QString("background:transparent; color:%1; font-size:18pt; padding:6px 14px;")
                                     .arg(couleurResultat(resultat)));
    m_valMarge->setText(QString::number(marge * 100, 'f', 1) + " %");

    QString info = "<b>Revenus</b> = tarif des services facturés aux clients (module Service). "
                   "<b>Dépenses</b> = coût du service : <b>facture d'achat</b> = matières utilisées × prix unitaire "
                   "(module Matières premières) + <b>salaire</b> = reste du coût du service.";
    if (!avertissements.isEmpty())
        info += "<br><span style='color:#C0392B;'>" + avertissements.join(" — ").toHtmlEscaped() + "</span>";
    else if (serviceLu && m_lignes.isEmpty())
        info += "<br><b>Aucun service enregistré</b> pour le moment : le bilan se remplit dès qu'un service est créé "
                "dans le module Services.";
    m_info->setText(info);

    m_tabService->setRowCount(0);
    for (const LigneService &l : m_lignes) {
        const int r = m_tabService->rowCount();
        m_tabService->insertRow(r);
        m_tabService->setItem(r, 0, cellule(l.reference));
        m_tabService->setItem(r, 1, cellule(l.date.isValid() ? l.date.toString("dd/MM/yyyy") : QString()));
        m_tabService->setItem(r, 2, cellule(l.client));
        m_tabService->setItem(r, 3, cellule(l.type));
        m_tabService->setItem(r, 4, cellule(l.employe));
        m_tabService->setItem(r, 5, cellule(dt(l.tarif), true));
        m_tabService->setItem(r, 6, cellule(dt(l.achats), true));
        m_tabService->setItem(r, 7, cellule(dt(l.salaire), true));
        m_tabService->setItem(r, 8, cellule(dt(l.depense), true));
        m_tabService->setItem(r, 9, cellule(dt(l.resultat), true, true, couleurResultat(l.resultat)));
    }
    if (!m_lignes.isEmpty()) {                          // ligne de total
        const int r = m_tabService->rowCount();
        m_tabService->insertRow(r);
        m_tabService->setItem(r, 0, cellule("TOTAL", false, true));
        for (int c = 1; c <= 4; ++c)
            m_tabService->setItem(r, c, cellule(QString()));
        m_tabService->setItem(r, 5, cellule(dt(m_revenus), true, true));
        m_tabService->setItem(r, 6, cellule(dt(m_achats), true, true));
        m_tabService->setItem(r, 7, cellule(dt(m_salaires), true, true));
        m_tabService->setItem(r, 8, cellule(dt(depenses), true, true));
        m_tabService->setItem(r, 9, cellule(dt(resultat), true, true, couleurResultat(resultat)));
    }

    m_tabMatieres->setRowCount(0);
    for (const LigneMatiere &m : m_matieres) {
        const int r = m_tabMatieres->rowCount();
        m_tabMatieres->insertRow(r);
        m_tabMatieres->setItem(r, 0, cellule(m.nom));
        m_tabMatieres->setItem(r, 1, cellule(QString::number(m.quantite, 'f', 2), true));
        m_tabMatieres->setItem(r, 2, cellule(dt(m.prix), true));
        m_tabMatieres->setItem(r, 3, cellule(dt(m.montant), true));
    }

    const QVector<QPair<QString, QString>> lignesSynthese = {
        {"REVENUS — services facturés", dt(m_revenus)},
        {"   dont encaissé (acomptes)", dt(m_encaisse)},
        {"   reste à encaisser", dt(m_revenus - m_encaisse)},
        {"DÉPENSES — facture d'achat (matières)", dt(m_achats)},
        {"DÉPENSES — salaires", dt(m_salaires)},
        {"TOTAL DÉPENSES", dt(depenses)},
        {"RÉSULTAT NET", dt(resultat)},
        {"Marge nette", QString::number(marge * 100, 'f', 1) + " %"},
        {"Trésorerie (encaissé − dépenses)", dt(m_encaisse - depenses)},
    };
    m_tabSynthese->setRowCount(0);
    for (const auto &ls : lignesSynthese) {
        const int r = m_tabSynthese->rowCount();
        m_tabSynthese->insertRow(r);
        const bool gras = !ls.first.startsWith(' ');
        m_tabSynthese->setItem(r, 0, cellule(ls.first, false, gras));
        m_tabSynthese->setItem(r, 1, cellule(ls.second, true, gras));
    }
    m_chart->setDonnees({"Revenus", "Achats", "Salaires", "Résultat"},
                        {m_revenus, m_achats, m_salaires, resultat});
}

void BilanPage::exporter()
{
    const QString nom = "bilan_financier_" + QDate::currentDate().toString("yyyy-MM-dd") + ".csv";
    const QString chemin = QFileDialog::getSaveFileName(this, "Exporter le bilan (Excel)", nom,
                                                        "Fichier Excel (*.csv)");
    if (chemin.isEmpty())
        return;

    const double depenses = m_achats + m_salaires;
    const double resultat = m_revenus - depenses;
    const double marge = m_revenus > 0 ? resultat / m_revenus : 0;

    QString t;
    t += "Bilan financier - Atelier Vintage Couture\n";
    t += "Date d'export;" + QDate::currentDate().toString("dd/MM/yyyy") + "\n\n";

    t += "REVENUS ET DEPENSES PAR SERVICE\n";
    t += "Reference;Date;Client;Type;Employe;Revenu (tarif) DT;Facture d'achat DT;Salaire DT;Depense DT;Resultat DT\n";
    for (const LigneService &l : m_lignes) {
        t += csvChamp(l.reference) + ";" + (l.date.isValid() ? l.date.toString("dd/MM/yyyy") : QString()) + ";" +
             csvChamp(l.client) + ";" + csvChamp(l.type) + ";" + csvChamp(l.employe) + ";" +
             csvNombre(l.tarif) + ";" + csvNombre(l.achats) + ";" + csvNombre(l.salaire) + ";" +
             csvNombre(l.depense) + ";" + csvNombre(l.resultat) + "\n";
    }
    t += "TOTAL;;;;;" + csvNombre(m_revenus) + ";" + csvNombre(m_achats) + ";" + csvNombre(m_salaires) + ";" +
         csvNombre(depenses) + ";" + csvNombre(resultat) + "\n\n";

    t += "MATIERES PREMIERES UTILISEES (facture d'achat)\n";
    t += "Matiere;Quantite utilisee;Prix unitaire DT;Montant DT\n";
    for (const LigneMatiere &m : m_matieres)
        t += csvChamp(m.nom) + ";" + csvNombre(m.quantite) + ";" + csvNombre(m.prix) + ";" + csvNombre(m.montant) + "\n";
    t += "\n";

    t += "BILAN\n";
    t += "Total revenus;" + csvNombre(m_revenus) + "\n";
    t += "Encaisse;" + csvNombre(m_encaisse) + "\n";
    t += "Facture d'achat (matieres);" + csvNombre(m_achats) + "\n";
    t += "Salaires;" + csvNombre(m_salaires) + "\n";
    t += "Total depenses;" + csvNombre(depenses) + "\n";
    t += "Resultat net;" + csvNombre(resultat) + "\n";
    t += "Marge nette (%);" + csvNombre(marge * 100) + "\n";
    t += "Tresorerie (encaisse - depenses);" + csvNombre(m_encaisse - depenses) + "\n";

    QFile f(chemin);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Exporter le bilan", "Impossible d'écrire le fichier :\n" + chemin);
        return;
    }
    f.write("\xEF\xBB\xBF");                    // BOM UTF-8 : Excel affiche correctement les accents
    f.write(t.toUtf8());
    f.close();
    QDesktopServices::openUrl(QUrl::fromLocalFile(chemin));
}

}  // namespace Cli
