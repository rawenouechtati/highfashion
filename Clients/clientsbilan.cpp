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

// ---------------- petit générateur .xlsx (sans bibliothèque externe) ----------------

// styles : indices dans <cellXfs> (voir xlsxStyles)
enum { S_TEXTE, S_TITRE, S_ENTETE, S_CADRE, S_DT, S_DATE, S_RESULTAT,
       S_TOTAL, S_TOTAL_DT, S_PCT, S_NOTE, S_QTE };

QString xml(const QString &s) { return s.toHtmlEscaped(); }

QString cTexte(const QString &ref, const QString &v, int style)
{
    return "<c r=\"" + ref + "\" t=\"inlineStr\" s=\"" + QString::number(style) +
           "\"><is><t xml:space=\"preserve\">" + xml(v) + "</t></is></c>";
}

// nombre, avec formule facultative (la valeur calculée est aussi enregistrée)
QString cNombre(const QString &ref, double v, int style, const QString &formule = QString())
{
    return "<c r=\"" + ref + "\" s=\"" + QString::number(style) + "\">" +
           (formule.isEmpty() ? QString() : "<f>" + xml(formule) + "</f>") +
           "<v>" + QString::number(v, 'g', 15) + "</v></c>";
}

QString xlsxLigne(int n, const QString &cellules, int hauteur = 0)
{
    QString h = hauteur ? QString(" ht=\"%1\" customHeight=\"1\"").arg(hauteur) : QString();
    return "<row r=\"" + QString::number(n) + "\"" + h + ">" + cellules + "</row>";
}

QString xlsxFeuille(const QString &lignes, const QList<double> &largeurs, int figer = 0,
                    const QString &filtre = QString())
{
    QString x = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
                "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
                "<sheetPr><pageSetUpPr fitToPage=\"1\"/></sheetPr>"
                "<sheetViews><sheetView workbookViewId=\"0\" showGridLines=\"0\">";
    if (figer)
        x += QString("<pane ySplit=\"%1\" topLeftCell=\"A%2\" activePane=\"bottomLeft\" state=\"frozen\"/>")
                 .arg(figer).arg(figer + 1);
    x += "</sheetView></sheetViews><cols>";
    for (int i = 0; i < largeurs.size(); ++i)
        x += QString("<col min=\"%1\" max=\"%1\" width=\"%2\" customWidth=\"1\"/>").arg(i + 1).arg(largeurs[i]);
    x += "</cols><sheetData>" + lignes + "</sheetData>";
    if (!filtre.isEmpty())
        x += "<autoFilter ref=\"" + filtre + "\"/>";
    x += "<pageMargins left=\"0.4\" right=\"0.4\" top=\"0.5\" bottom=\"0.5\" header=\"0.3\" footer=\"0.3\"/>"
         "<pageSetup paperSize=\"9\" orientation=\"landscape\" fitToHeight=\"0\"/></worksheet>";
    return x;
}

QString xlsxStyles()
{
    auto police = [](const QString &extra, const QString &taille, const QString &couleur) {
        return "<font>" + extra + "<sz val=\"" + taille + "\"/><color rgb=\"" + couleur +
               "\"/><name val=\"Arial\"/></font>";
    };
    auto fond = [](const QString &c) {
        return "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"" + c + "\"/></patternFill></fill>";
    };
    auto xf = [](int fmt, int font, int fill, int border) {
        return QString("<xf numFmtId=\"%1\" fontId=\"%2\" fillId=\"%3\" borderId=\"%4\" xfId=\"0\" "
                       "applyNumberFormat=\"1\" applyAlignment=\"1\"><alignment vertical=\"center\"/></xf>")
            .arg(fmt).arg(font).arg(fill).arg(border);
    };
    QString x = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
                "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
                "<numFmts count=\"5\">"
                "<numFmt numFmtId=\"164\" formatCode=\"#,##0.00 &quot;DT&quot;\"/>"
                "<numFmt numFmtId=\"165\" formatCode=\"dd/mm/yyyy\"/>"
                "<numFmt numFmtId=\"166\" formatCode=\"#,##0.00 &quot;DT&quot;;[Red]-#,##0.00 &quot;DT&quot;\"/>"
                "<numFmt numFmtId=\"167\" formatCode=\"0.0%\"/>"
                "<numFmt numFmtId=\"168\" formatCode=\"#,##0.00\"/>"
                "</numFmts><fonts count=\"6\">";
    x += police("", "10", "FF1F2933");                 // 0 normal
    x += police("<b/>", "16", "FF8B1E2D");             // 1 titre
    x += police("<b/>", "10", "FFFFFFFF");             // 2 entête
    x += police("<b/>", "10", "FF1F3A4D");             // 3 total
    x += police("<i/>", "9", "FF6B7280");              // 4 note
    x += police("<b/>", "10", "FF2E7D32");             // 5 résultat (vert)
    x += "</fonts><fills count=\"4\"><fill><patternFill patternType=\"none\"/></fill>"
         "<fill><patternFill patternType=\"gray125\"/></fill>";
    x += fond("FF1F3A4D") + fond("FFF5F1E8");          // 2 marine, 3 crème
    x += "</fills><borders count=\"2\"><border/><border>";
    for (const char *cote : {"left", "right", "top", "bottom"})
        x += QString("<%1 style=\"thin\"><color rgb=\"FFDCCFB0\"/></%1>").arg(cote);
    x += "</border></borders><cellStyleXfs count=\"1\"><xf/></cellStyleXfs><cellXfs count=\"12\">";
    x += xf(0, 0, 0, 0) + xf(0, 1, 0, 0) + xf(0, 2, 2, 1) + xf(0, 0, 0, 1) + xf(164, 0, 0, 1) +
         xf(165, 0, 0, 1) + xf(166, 5, 0, 1) + xf(0, 3, 3, 1) + xf(164, 3, 3, 1) + xf(167, 0, 0, 1) +
         xf(0, 4, 0, 0) + xf(168, 0, 0, 1);
    x += "</cellXfs><cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles></styleSheet>";
    return x;
}

// un .xlsx est une archive ZIP : écriture sans compression
QByteArray zip(const QList<QPair<QByteArray, QByteArray>> &fichiers)
{
    auto crc32 = [](const QByteArray &d) {
        quint32 c = 0xFFFFFFFFu;
        for (char o : d) {
            c ^= static_cast<quint8>(o);
            for (int i = 0; i < 8; ++i)
                c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
        }
        return ~c;
    };
    auto u16 = [](QByteArray &b, quint32 v) { b.append(char(v & 0xFF)); b.append(char((v >> 8) & 0xFF)); };
    auto u32 = [&u16](QByteArray &b, quint32 v) { u16(b, v & 0xFFFF); u16(b, v >> 16); };

    QByteArray sortie, index;
    for (const auto &f : fichiers) {
        const quint32 debut = sortie.size(), crc = crc32(f.second), taille = f.second.size();
        auto commun = [&](QByteArray &b) {
            u16(b, 20); u16(b, 0); u16(b, 0); u16(b, 0); u16(b, 0x21);
            u32(b, crc); u32(b, taille); u32(b, taille); u16(b, f.first.size()); u16(b, 0);
        };
        u32(sortie, 0x04034b50); commun(sortie); sortie += f.first + f.second;
        u32(index, 0x02014b50); u16(index, 20); commun(index);
        u16(index, 0); u16(index, 0); u16(index, 0); u32(index, 0); u32(index, debut);
        index += f.first;
    }
    const quint32 debutIndex = sortie.size();
    sortie += index;
    u32(sortie, 0x06054b50); u16(sortie, 0); u16(sortie, 0);
    u16(sortie, fichiers.size()); u16(sortie, fichiers.size());
    u32(sortie, index.size()); u32(sortie, debutIndex); u16(sortie, 0);
    return sortie;
}

QByteArray classeur(const QStringList &noms, const QStringList &feuilles)
{
    const QString decl = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>";
    const QString rel = "http://schemas.openxmlformats.org/officeDocument/2006/relationships";
    const QString type = "application/vnd.openxmlformats-officedocument.spreadsheetml.";
    QString ct = decl + "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                        "<Override PartName=\"/xl/workbook.xml\" ContentType=\"" + type + "sheet.main+xml\"/>"
                          "<Override PartName=\"/xl/styles.xml\" ContentType=\"" + type + "styles+xml\"/>";
    QString wb = decl + "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
                        "xmlns:r=\"" + rel + "\"><sheets>";
    const QString debutRels = decl + "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">";
    QString liens = debutRels;
    for (int i = 0; i < noms.size(); ++i) {
        const QString n = QString::number(i + 1);
        ct += "<Override PartName=\"/xl/worksheets/sheet" + n + ".xml\" ContentType=\"" + type + "worksheet+xml\"/>";
        wb += "<sheet name=\"" + xml(noms[i]) + "\" sheetId=\"" + n + "\" r:id=\"rId" + n + "\"/>";
        liens += "<Relationship Id=\"rId" + n + "\" Type=\"" + rel + "/worksheet\" Target=\"worksheets/sheet" + n + ".xml\"/>";
    }
    ct += "</Types>";
    wb += "</sheets></workbook>";
    liens += "<Relationship Id=\"rIdS\" Type=\"" + rel + "/styles\" Target=\"styles.xml\"/></Relationships>";
    const QString racine = debutRels + "<Relationship Id=\"rId1\" Type=\"" + rel +
                           "/officeDocument\" Target=\"xl/workbook.xml\"/></Relationships>";

    QList<QPair<QByteArray, QByteArray>> f = {
                                               {"[Content_Types].xml", ct.toUtf8()},
                                               {"_rels/.rels", racine.toUtf8()},
                                               {"xl/workbook.xml", wb.toUtf8()},
                                               {"xl/_rels/workbook.xml.rels", liens.toUtf8()},
                                               {"xl/styles.xml", xlsxStyles().toUtf8()},
                                               };
    for (int i = 0; i < feuilles.size(); ++i)
        f.append({"xl/worksheets/sheet" + QByteArray::number(i + 1) + ".xml", feuilles[i].toUtf8()});
    return zip(f);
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
    QPushButton *btnExport = new QPushButton("Exporter Excel (.xlsx)");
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
    const QString nom = "bilan_financier_" + QDate::currentDate().toString("yyyy-MM-dd") + ".xlsx";
    QString chemin = QFileDialog::getSaveFileName(this, "Exporter le bilan (Excel)", nom,
                                                  "Classeur Excel (*.xlsx)");
    if (chemin.isEmpty())
        return;
    if (!chemin.endsWith(".xlsx", Qt::CaseInsensitive))
        chemin += ".xlsx";

    const double depenses = m_achats + m_salaires;
    const double resultat = m_revenus - depenses;
    const double marge = m_revenus > 0 ? resultat / m_revenus : 0;
    const QString titre = "Atelier Vintage Couture";
    const QString date = "Exporté le " + QDate::currentDate().toString("dd/MM/yyyy");

    auto entetes = [](int ligne, const QStringList &noms) {
        QString c;
        for (int i = 0; i < noms.size(); ++i)
            c += cTexte(QChar('A' + i) + QString::number(ligne), noms[i], S_ENTETE);
        return xlsxLigne(ligne, c, 22);
    };

    // ---- feuille « Services » : entêtes en ligne 4, données à partir de la ligne 5 ----
    QString sv = xlsxLigne(1, cTexte("A1", titre + " — Revenus et dépenses par service", S_TITRE), 26) +
                 xlsxLigne(2, cTexte("A2", date, S_NOTE)) +
                 entetes(4, {"Référence", "Date", "Client", "Type", "Employé", "Revenu (tarif)",
                             "Facture d'achat", "Salaire", "Dépense", "Résultat"});
    int r = 5;
    for (const LigneService &l : m_lignes) {
        const QString n = QString::number(r);
        QString c = cTexte("A" + n, l.reference, S_CADRE);
        c += l.date.isValid() ? cNombre("B" + n, QDate(1899, 12, 30).daysTo(l.date), S_DATE)
                              : cTexte("B" + n, QString(), S_CADRE);
        c += cTexte("C" + n, l.client, S_CADRE) + cTexte("D" + n, l.type, S_CADRE) +
             cTexte("E" + n, l.employe, S_CADRE) +
             cNombre("F" + n, l.tarif, S_DT) + cNombre("G" + n, l.achats, S_DT) +
             cNombre("H" + n, l.salaire, S_DT) +
             cNombre("I" + n, l.depense, S_DT, "G" + n + "+H" + n) +
             cNombre("J" + n, l.resultat, S_RESULTAT, "F" + n + "-I" + n);
        sv += xlsxLigne(r++, c);
    }
    const int dernier = r - 1;
    const int totalServices = r;
    auto somme = [](const QString &col, int fin) {
        return fin >= 5 ? "SUM(" + col + "5:" + col + QString::number(fin) + ")" : QString();
    };
    {
        const QString n = QString::number(r);
        QString c = cTexte("A" + n, "TOTAL", S_TOTAL);
        for (const char *col : {"B", "C", "D", "E"})
            c += cTexte(col + n, QString(), S_TOTAL);
        c += cNombre("F" + n, m_revenus, S_TOTAL_DT, somme("F", dernier)) +
             cNombre("G" + n, m_achats, S_TOTAL_DT, somme("G", dernier)) +
             cNombre("H" + n, m_salaires, S_TOTAL_DT, somme("H", dernier)) +
             cNombre("I" + n, depenses, S_TOTAL_DT, somme("I", dernier)) +
             cNombre("J" + n, resultat, S_TOTAL_DT, somme("J", dernier));
        sv += xlsxLigne(r, c, 20);
    }

    // ---- feuille « Matières » ----
    QString mt = xlsxLigne(1, cTexte("A1", titre + " — Matières premières utilisées", S_TITRE), 26) +
                 xlsxLigne(2, cTexte("A2", date, S_NOTE)) +
                 entetes(4, {"Matière première", "Quantité utilisée", "Prix unitaire", "Montant"});
    r = 5;
    for (const LigneMatiere &m : m_matieres) {
        const QString n = QString::number(r);
        mt += xlsxLigne(r++, cTexte("A" + n, m.nom, S_CADRE) + cNombre("B" + n, m.quantite, S_QTE) +
                                 cNombre("C" + n, m.prix, S_DT) + cNombre("D" + n, m.montant, S_DT));
    }
    {
        const QString n = QString::number(r);
        mt += xlsxLigne(r, cTexte("A" + n, "TOTAL", S_TOTAL) + cTexte("B" + n, QString(), S_TOTAL) +
                               cTexte("C" + n, QString(), S_TOTAL) +
                               cNombre("D" + n, m_achats, S_TOTAL_DT, somme("D", r - 1)), 20);
    }

    // ---- feuille « Synthèse » : liée aux totaux de « Services » ----
    const QString t = QString::number(totalServices);
    QString sy = xlsxLigne(1, cTexte("A1", titre + " — Bilan financier", S_TITRE), 26) +
                 xlsxLigne(2, cTexte("A2", date, S_NOTE)) +
                 entetes(4, {"Libellé", "Montant"});
    auto ligne = [&sy](int n, const QString &libelle, double v, int style, const QString &formule, int styleTexte) {
        const QString s = QString::number(n);
        sy += xlsxLigne(n, cTexte("A" + s, libelle, styleTexte) + cNombre("B" + s, v, style, formule), 20);
    };
    ligne(5, "Revenus (services facturés)", m_revenus, S_DT, "Services!F" + t, S_CADRE);
    ligne(6, "   dont encaissé (acomptes)", m_encaisse, S_DT, QString(), S_CADRE);
    ligne(7, "   reste à encaisser", m_revenus - m_encaisse, S_DT, "B5-B6", S_CADRE);
    ligne(8, "Facture d'achat (matières)", m_achats, S_DT, "Services!G" + t, S_CADRE);
    ligne(9, "Salaires", m_salaires, S_DT, "Services!H" + t, S_CADRE);
    ligne(10, "TOTAL DÉPENSES", depenses, S_TOTAL_DT, "B8+B9", S_TOTAL);
    ligne(11, "RÉSULTAT NET", resultat, S_RESULTAT, "B5-B10", S_TOTAL);
    ligne(12, "Marge nette", marge, S_PCT, "IF(B5>0,B11/B5,0)", S_CADRE);
    ligne(13, "Trésorerie (encaissé − dépenses)", m_encaisse - depenses, S_RESULTAT, "B6-B10", S_CADRE);

    const QByteArray donnees = classeur(
        {"Synthèse", "Services", "Matières"},
        {xlsxFeuille(sy, {42, 20}),
         xlsxFeuille(sv, {18, 13, 22, 20, 22, 17, 17, 14, 14, 16}, 4,
                     dernier >= 5 ? "A4:J" + QString::number(dernier) : QString()),
         xlsxFeuille(mt, {32, 20, 18, 18}, 4)});

    QFile f(chemin);
    if (!f.open(QIODevice::WriteOnly) || f.write(donnees) != donnees.size()) {
        QMessageBox::warning(this, "Exporter le bilan",
                             "Impossible d'écrire le fichier (est-il déjà ouvert dans Excel ?) :\n" + chemin);
        return;
    }
    f.close();
    QDesktopServices::openUrl(QUrl::fromLocalFile(chemin));
}

}  // namespace Cli
