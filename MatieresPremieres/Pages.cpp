// Pages.cpp — implémentation de toutes les pages, du graphique en barres et de l'export PDF.
#include "Pages.h"
#include "Stock.h"
#include <QButtonGroup>
#include <QCheckBox>
#include <QCollator>
#include <QDate>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFont>
#include <QFontMetrics>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QPrinter>
#include <QPrintPreviewWidget>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QSpinBox>
#include <QTimer>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

// ======================= PieChart (graphique circulaire en anneau) =======================
PieChart::PieChart(QWidget *parent) : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void PieChart::setItems(const QVector<BarItem> &items, const QString &centerTop, const QString &centerSub)
{
    items_ = items;
    centerTop_ = centerTop;
    centerSub_ = centerSub;
    updateGeometry();
    update();
}

QSize PieChart::sizeHint() const
{
    return QSize(300, std::max(168, 20 + int(items_.size()) * 26));
}

QSize PieChart::minimumSizeHint() const { return QSize(260, sizeHint().height()); }

void PieChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    double total = 0;
    int shown = 0;
    for (const BarItem &it : items_) {
        total += std::max(0.0, it.value);
        if (it.value > 0) ++shown;
    }
    if (items_.isEmpty() || total <= 0) {
        p.setPen(QColor("#5F707D"));
        p.drawText(rect().adjusted(10, 0, -10, 0), Qt::AlignCenter | Qt::TextWordWrap, empty_);
        return;
    }
    // --- anneau (fin, avec une piste claire derrière et de petits espaces entre les secteurs)
    const int d = std::min(height() - 16, 150);
    const int ring = std::max(12, d / 6);
    const QRectF box(12 + ring / 2.0, (height() - d) / 2.0 + ring / 2.0, d - ring, d - ring);
    QPen track(QColor("#ECE6D6"), ring);
    track.setCapStyle(Qt::FlatCap);
    p.setPen(track);
    p.drawEllipse(box);
    double start = 90.0 * 16;                       // départ en haut, sens horaire
    const double gap = shown > 1 ? 1.6 * 16 : 0;    // petit espace entre deux secteurs
    for (const BarItem &it : items_) {
        if (it.value <= 0) continue;
        const double full = -360.0 * 16 * (it.value / total);
        QPen pen(it.color.isValid() ? it.color : QColor("#1f3a4d"), ring);
        pen.setCapStyle(Qt::FlatCap);
        p.setPen(pen);
        p.drawArc(box, int(start - gap / 2), int(full + gap));
        start += full;
    }
    // --- texte au centre (réduit automatiquement pour tenir dans l'anneau)
    const QRectF inner = box.adjusted(ring / 2.0 + 2, ring / 2.0 + 2, -ring / 2.0 - 2, -ring / 2.0 - 2);
    QFont big = font();
    big.setBold(true);
    big.setPointSizeF(font().pointSizeF() * 1.5);
    while (big.pointSizeF() > 6 && QFontMetrics(big).horizontalAdvance(centerTop_) > inner.width() - 2)
        big.setPointSizeF(big.pointSizeF() - 0.5);
    p.setFont(big);
    p.setPen(QColor("#1f3a4d"));
    const double topShare = centerSub_.isEmpty() ? 1.0 : 0.58;
    p.drawText(QRectF(inner.left(), inner.top(), inner.width(), inner.height() * topShare),
               Qt::AlignHCenter | Qt::AlignBottom, centerTop_);
    if (!centerSub_.isEmpty()) {
        QFont small = font();
        small.setPointSizeF(font().pointSizeF() * 0.85);
        while (small.pointSizeF() > 5 && QFontMetrics(small).horizontalAdvance(centerSub_) > inner.width() - 2)
            small.setPointSizeF(small.pointSizeF() - 0.5);
        p.setFont(small);
        p.setPen(QColor("#5F707D"));
        p.drawText(QRectF(inner.left(), inner.top() + inner.height() * topShare, inner.width(), inner.height() * (1 - topShare)),
                   Qt::AlignHCenter | Qt::AlignTop, centerSub_);
    }
    // --- légende : pastille + nom à gauche, valeur alignée à droite
    const int lx = int(box.right() + ring / 2.0) + 24;
    const int rx = width() - 12;
    const int rowH = 26;
    int y = std::max(4, (height() - int(items_.size()) * rowH) / 2);
    QFont bold = font();
    bold.setBold(true);
    const QFontMetrics fmBold(bold), fm(font());
    for (const BarItem &it : items_) {
        p.setPen(Qt::NoPen);
        p.setBrush(it.color.isValid() ? it.color : QColor("#1f3a4d"));
        p.drawEllipse(QRectF(lx, y + rowH / 2.0 - 5, 10, 10));
        const int valW = fmBold.horizontalAdvance(it.valueText);
        const int labelW = std::max(20, rx - (lx + 18) - valW - 10);
        p.setFont(font());
        p.setPen(QColor("#2B2B2B"));
        p.drawText(QRect(lx + 18, y, labelW, rowH), Qt::AlignLeft | Qt::AlignVCenter,
                   fm.elidedText(it.label, Qt::ElideRight, labelW));
        p.setFont(bold);
        p.setPen(QColor("#1f3a4d"));
        p.drawText(QRect(rx - valW, y, valW, rowH), Qt::AlignRight | Qt::AlignVCenter, it.valueText);
        y += rowH;
    }
}

// ======================= DashboardPage =======================
static QString unitsText(const QMap<QString, double> &u)
{
    QStringList l;
    for (auto it = u.cbegin(); it != u.cend(); ++it) l << Stock::fmtNum(it.value()) + " " + it.key();
    return l.join(" · ");
}

static void clearLayout(QLayout *l)
{
    while (QLayoutItem *it = l->takeAt(0)) {
        delete it->widget();
        delete it;
    }
}

DashboardPage::DashboardPage(Database *db, QWidget *parent) : PageBase(db, parent)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(14, 10, 14, 10);
    outer->setSpacing(8);

    auto *head = new QHBoxLayout;
    head->addWidget(Ui2::title("Tableau de bord"));
    head->addStretch();
    auto *bInv = Ui2::button("Voir l'inventaire", "navy");
    btnNotif_ = Ui2::button("Notifications", "navy");
    head->addWidget(bInv);
    head->addWidget(btnNotif_);
    outer->addLayout(head);
    connect(bInv, &QPushButton::clicked, this, [this] { emit navigate(PgMaterials); });
    connect(btnNotif_, &QPushButton::clicked, this, [this] { emit navigate(PgNotifications); });

    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *inner = new QWidget;
    inner->setObjectName("scrollInner");
    auto *il = new QVBoxLayout(inner);
    il->setContentsMargins(0, 0, 6, 0);
    il->setSpacing(10);
    scroll->setWidget(inner);
    outer->addWidget(scroll, 1);

    demoNote_ = new QLabel("Données de démonstration affichées (fournisseurs et stocks fictifs). Vous pouvez les "
                           "remplacer par vos propres enregistrements ou les effacer en bas de cette page.");
    demoNote_->setObjectName("note");
    demoNote_->setWordWrap(true);
    il->addWidget(demoNote_);

    kpiHost_ = new QWidget;
    auto *kl = new QHBoxLayout(kpiHost_);
    kl->setContentsMargins(0, 0, 0, 0);
    kl->setSpacing(8);
    kpiHost_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    il->addWidget(kpiHost_);

    chartRefs_ = new PieChart;
    chartValue_ = new PieChart;
    replenish_ = new PieChart;

    auto *charts = new QHBoxLayout;
    charts->setSpacing(10);
    charts->addWidget(Ui2::panel("Répartition du stock par catégorie", chartRefs_), 1, Qt::AlignTop);
    charts->addWidget(Ui2::panel("Valeur du stock par catégorie", chartValue_), 1, Qt::AlignTop);
    charts->addWidget(Ui2::panel("Matières à réapprovisionner", replenish_), 1, Qt::AlignTop);
    il->addLayout(charts);

    // --- statistiques : répartition du stock par catégorie et valeur totale (déplacées ici)
    //     + service « Prévision de rupture »
    topCatChart_ = new PieChart;
    topValueChart_ = new PieChart;
    totalLabel_ = new QLabel;
    auto *statsBody = new QWidget;
    auto *sv = new QVBoxLayout(statsBody);
    sv->setContentsMargins(0, 0, 0, 0);
    sv->setSpacing(4);
    auto *cols = new QHBoxLayout;
    cols->setSpacing(18);
    auto column = [&](const QString &title, PieChart *chart) {
        auto *col = new QVBoxLayout;
        col->setSpacing(2);
        auto *lab = new QLabel(title);
        lab->setObjectName("fieldLabel");
        col->addWidget(lab);
        col->addWidget(chart);
        cols->addLayout(col, 1);
    };
    column("Catégorie la plus représentée", topCatChart_);
    column("Catégorie de plus grande valeur", topValueChart_);
    sv->addLayout(cols);
    totalLabel_->setAlignment(Qt::AlignRight);
    sv->addWidget(totalLabel_);

    forecast_ = new PieChart;

    auto *statsRow = new QHBoxLayout;
    statsRow->setSpacing(10);
    statsRow->addWidget(Ui2::panel("Statistiques : répartition du stock par catégorie et valeur totale", statsBody), 2);
    statsRow->addWidget(Ui2::panel("Prévision de rupture (sorties des 30 derniers jours)", forecast_), 1);
    il->addLayout(statsRow);

    // --- gestion des données
    auto *dataBody = new QWidget;
    auto *dl = new QVBoxLayout(dataBody);
    dl->setContentsMargins(0, 0, 0, 0);
    dl->addWidget(Ui2::hint("Les données sont enregistrées dans une base SQLite locale. Le jeu de démonstration "
                            "(fournisseurs et stocks fictifs) peut être effacé à tout moment."));
    auto *br = new QHBoxLayout;
    auto *bDemo = Ui2::button("Charger les données de démonstration", "navy");
    auto *bClear = Ui2::button("Effacer toutes les données", "red");
    br->addWidget(bDemo);
    br->addWidget(bClear);
    br->addStretch();
    dl->addLayout(br);
    il->addWidget(Ui2::panel("Données", dataBody));
    il->addStretch();

    connect(bDemo, &QPushButton::clicked, this, [this] {
        if (!Ui2::confirm(this, "Confirmation", "Remplacer toutes les données actuelles par le jeu de démonstration ?", "Remplacer")) return;
        db_->loadDemo();
        emit message("Données de démonstration chargées.", "ok");
    });
    connect(bClear, &QPushButton::clicked, this, [this] {
        if (!Ui2::confirm(this, "Confirmation",
                          "Effacer toutes les données (matières, fournisseurs, mouvements, alertes) ?\nCette action est définitive.",
                          "Tout effacer")) return;
        db_->clearAll();
        emit message("Toutes les données ont été effacées.", "ok");
    });

    connect(db_, &Database::changed, this, &DashboardPage::refresh);
    refresh();
}

QFrame *DashboardPage::kpi(const QString &head, const QString &big, const QString &sub, const QString &color) const
{
    auto *f = new QFrame;
    f->setObjectName("kpi");
    auto *l = new QVBoxLayout(f);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(0);
    auto *h = new QLabel(head);
    h->setObjectName("kpiHead");
    l->addWidget(h);
    if (!big.isEmpty()) {
        auto *v = new QLabel(big);
        v->setObjectName("kpiValue");
        if (!color.isEmpty()) v->setStyleSheet("color:" + color + ";");
        l->addWidget(v);
    }
    auto *s = new QLabel(sub);
    s->setObjectName("kpiSub");
    s->setTextFormat(Qt::RichText);
    s->setWordWrap(true);
    l->addWidget(s);
    l->addStretch();
    return f;
}

void DashboardPage::refresh()
{
    const Stats s = db_->stats();
    const int alerts = db_->alertCount();
    btnNotif_->setText(alerts ? QString("Notifications (%1)").arg(alerts) : QString("Notifications"));
    demoNote_->setVisible(db_->isDemo());

    // --- indicateurs
    auto *kl = qobject_cast<QHBoxLayout *>(kpiHost_->layout());
    clearLayout(kl);
    QString units;
    for (auto it = s.byUnit.cbegin(); it != s.byUnit.cend(); ++it)
        units += QString("<b>%1</b> %2<br>").arg(Stock::fmtNum(it.value()), it.key());
    if (units.isEmpty()) units = "<span style='color:#5F707D'>Aucun stock</span>";
    kl->addWidget(kpi("Matières premières", QString::number(s.refs),
                      QString("%1 catégorie(s) · %2 fournisseur(s)").arg(db_->categories().size()).arg(db_->supplierNames().size())), 1);
    kl->addWidget(kpi("Quantité en stock (par unité)", QString(), units), 1);
    kl->addWidget(kpi("Stock faible", QString::number(s.low), "à ou sous le seuil d'alerte", "#B39B6A"), 1);
    kl->addWidget(kpi("En rupture", QString::number(s.out), "quantité à zéro", "#8B1E2D"), 1);
    kl->addWidget(kpi("Valeur totale du stock", Stock::fmtMoney(s.totalValue), "DT (quantité × prix unitaire)"), 1);

    // --- graphiques circulaires (un secteur par catégorie)
    static const QColor palette[] = {QColor("#1F3A4D"), QColor("#8B1E2D"), QColor("#B39B6A"), QColor("#5F707D"),
                                     QColor("#4F7388"), QColor("#B8525F"), QColor("#D1BD94"), QColor("#9FB0BD")};
    QVector<BarItem> refs, values;
    int idx = 0;
    for (const CategoryStat &c : s.byCategory) {
        if (c.refs == 0) continue;
        const QColor col = palette[idx++ % 8];
        refs.push_back({c.categorie, QString("%1 (%2 %)").arg(c.refs).arg(qRound(100.0 * c.refs / qMax(1, s.refs))),
                        QString(), double(c.refs), col});
        values.push_back({c.categorie, Stock::fmtMoney(c.value) + " DT", QString(), c.value, col});
    }
    chartRefs_->setItems(refs, QString::number(s.refs), "références");
    chartValue_->setItems(values, Stock::fmtMoney(s.totalValue), "DT");

    // --- statistiques (catégorie la plus représentée / de plus grande valeur / valeur totale)
    const CategoryStat *top = nullptr, *topV = nullptr;
    for (const CategoryStat &c : s.byCategory) {
        if (c.refs == 0) continue;
        if (!top || c.refs > top->refs) top = &c;
        if (!topV || c.value > topV->value) topV = &c;
    }
    if (!top) {
        topCatChart_->setItems({});
        topValueChart_->setItems({});
    } else {
        // anneau = part de la catégorie dans le total (le reste en gris clair)
        const QColor rest("#E6DFCD");
        const double pr = 100.0 * top->refs / qMax(1, s.refs);
        topCatChart_->setItems({{top->categorie, QString("%1 réf. sur %2").arg(top->refs).arg(s.refs), "", double(top->refs), QColor("#1F3A4D")},
                                {"Autres", QString::number(s.refs - top->refs) + " réf.", "", double(s.refs - top->refs), rest}},
                               QString("%1 %").arg(qRound(pr)), "des références");
        const double pv = s.totalValue > 0 ? 100.0 * topV->value / s.totalValue : 0;
        topValueChart_->setItems({{topV->categorie, Stock::fmtMoney(topV->value) + " DT", "", topV->value, QColor("#8B1E2D")},
                                  {"Autres", Stock::fmtMoney(s.totalValue - topV->value) + " DT", "", std::max(0.0, s.totalValue - topV->value), rest}},
                                 QString("%1 %").arg(qRound(pv)), "de la valeur");
    }
    totalLabel_->setText("<b>Valeur totale du stock :</b> " + Stock::fmtMoney(s.totalValue) + " DT");

    // --- service : prévision de rupture (autonomie = stock / consommation moyenne des 30 derniers jours)
    int already = 0, d7 = 0, d15 = 0, more = 0;
    for (const Material &m : db_->materials()) {
        const Estimate e = Stock::estimate(m, 30, false, 0, QString(), db_->consumedSum(m.id, 30), 30);
        if (!e.ok) continue;
        if (m.quantite <= 0) ++already;
        else if (e.autonomy <= 7) ++d7;
        else if (e.autonomy <= 15) ++d15;
        else ++more;
    }
    const int followed = already + d7 + d15 + more;
    forecast_->setEmptyText("Pas assez d'historique : aucune sortie sur les 30 derniers jours.");
    if (followed == 0) {
        forecast_->setItems({});
    } else {
        forecast_->setItems({{"Déjà en rupture", QString::number(already), "", double(already), QColor("#8B1E2D")},
                             {"Autonomie ≤ 7 jours", QString::number(d7), "", double(d7), QColor("#B8525F")},
                             {"8 à 15 jours", QString::number(d15), "", double(d15), QColor("#B39B6A")},
                             {"Plus de 15 jours", QString::number(more), "", double(more), QColor("#1F3A4D")}},
                            QString::number(followed), "suivies");
    }

    // --- matières à réapprovisionner : répartition disponible / stock faible / rupture
    const int toOrder = s.low + s.out;
    replenish_->setEmptyText("Aucune matière.");
    if (s.refs == 0) {
        replenish_->setItems({});
    } else {
        replenish_->setItems({{"En rupture", QString::number(s.out), "", double(s.out), QColor("#8B1E2D")},
                              {"Stock faible", QString::number(s.low), "", double(s.low), QColor("#B39B6A")},
                              {"Disponible", QString::number(s.refs - s.low - s.out), "", double(s.refs - s.low - s.out), QColor("#1F3A4D")}},
                             QString::number(toOrder), "à commander");
    }
}

// ======================= MaterialsPage =======================
MaterialsPage::MaterialsPage(Database *db, QWidget *parent) : PageBase(db, parent)
{
    buildUi();
    connect(db_, &Database::changed, this, &MaterialsPage::refresh);
    refresh();
    loadForm(nullptr);
}

void MaterialsPage::buildUi()
{
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(14, 10, 14, 10);
    root->setSpacing(14);
    auto *left = new QVBoxLayout;
    left->setSpacing(8);
    root->addLayout(left, 1);

    // --- titre + boutons d'action
    left->addWidget(Ui2::title("Gestion des matières premières"));
    auto *head = new QHBoxLayout;
    auto *bAdd = Ui2::button("+ Ajouter", "red");
    auto *bEdit = Ui2::button("Modifier", "navy");
    auto *bDel = Ui2::button("Supprimer", "navy");
    auto *bPdf = Ui2::button("Exporter PDF", "navy");
    bPdf->setToolTip("Bon d'achat des matières en rupture ou sous le seuil d'alerte");
    auto *bEst = Ui2::button("Estimer la consommation", "navy");
    bEst->setToolTip("Besoin estimé sur une période, comparé au stock, et prévision de rupture");
    btnNotif_ = Ui2::button("Notifications", "navy");
    for (auto *b : {bAdd, bEdit, bDel, bPdf, bEst, btnNotif_}) head->addWidget(b);
    head->addStretch();
    left->addLayout(head);
    connect(bAdd, &QPushButton::clicked, this, &MaterialsPage::onAdd);
    connect(bEdit, &QPushButton::clicked, this, &MaterialsPage::onEdit);
    connect(bDel, &QPushButton::clicked, this, &MaterialsPage::onDelete);
    connect(bPdf, &QPushButton::clicked, this, &MaterialsPage::onExportPdf);
    connect(bEst, &QPushButton::clicked, this, &MaterialsPage::onEstimate);
    connect(btnNotif_, &QPushButton::clicked, this, [this] { emit navigate(PgNotifications); });

    // --- recherche et filtres
    search_ = new QLineEdit;
    search_->setPlaceholderText("Rechercher par nom ou catégorie…");
    search_->setClearButtonEnabled(true);
    fltCat_ = new QComboBox;
    fltSup_ = new QComboBox;
    fltStatus_ = new QComboBox;
    fltStatus_->addItem("Tous les statuts", "");
    for (const QString &s : {Stock::Disponible, Stock::StockFaible, Stock::Rupture}) fltStatus_->addItem(s, s);
    auto *row1 = new QHBoxLayout;
    row1->addWidget(search_, 2);
    row1->addWidget(fltCat_, 1);
    row1->addWidget(fltSup_, 1);
    row1->addWidget(fltStatus_, 1);
    left->addLayout(row1);

    sortCombo_ = new QComboBox;
    const QList<QPair<QString, QString>> sorts = {{"ID", "id"}, {"Nom", "nom"}, {"Quantité", "quantite"},
        {"Seuil d'alerte", "seuil"}, {"Prix unitaire", "prix"}};
    for (const auto &s : sorts) sortCombo_->addItem("Trier par : " + s.first, s.second);
    auto *bClear = Ui2::button("Effacer les filtres", "light");
    count_ = new QLabel;
    count_->setObjectName("muted");
    auto *row2 = new QHBoxLayout;
    row2->addWidget(sortCombo_);
    row2->addWidget(bClear);
    row2->addStretch();
    row2->addWidget(count_);
    left->addLayout(row2);

    connect(search_, &QLineEdit::textChanged, this, [this] { fillTable(); });
    for (QComboBox *c : {fltCat_, fltSup_, fltStatus_})
        connect(c, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { if (!loading_) fillTable(); });
    connect(sortCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        if (loading_) return;
        sortKey_ = sortCombo_->currentData().toString();
        sortAsc_ = true;
        fillTable();
    });
    connect(bClear, &QPushButton::clicked, this, &MaterialsPage::clearFilters);

    // --- bannière d'alerte
    banner_ = new QPushButton;
    banner_->setObjectName("banner");
    banner_->setCursor(Qt::PointingHandCursor);
    banner_->hide();
    connect(banner_, &QPushButton::clicked, this, [this] { emit navigate(PgNotifications); });
    auto *bannerRow = new QHBoxLayout;
    bannerRow->addWidget(banner_);
    bannerRow->addStretch();
    left->addLayout(bannerRow);

    // --- tableau d'inventaire
    table_ = new QTableWidget;
    Ui2::setupTable(table_, {"ID", "Nom", "Catégorie", "Fournisseur", "Quantité", "Unité", "Seuil", "Prix (DT)", "Statut"});
    table_->horizontalHeader()->setSectionsClickable(true);
    table_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);   // jamais de défilement gauche/droite
    table_->horizontalHeader()->setStretchLastSection(false);
    for (int c : {1, 2, 3}) table_->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Stretch);
    table_->horizontalHeader()->setMinimumSectionSize(40);
    connect(table_->horizontalHeader(), &QHeaderView::sectionClicked, this, [this](int col) {
        static const QStringList keys = {"id", "nom", "categorie", "fournisseur", "quantite", "unite", "seuil", "prix", "statut"};
        const QString k = keys.value(col);
        sortAsc_ = (sortKey_ == k) ? !sortAsc_ : true;
        sortKey_ = k;
        fillTable();
    });
    connect(table_, &QTableWidget::itemSelectionChanged, this, &MaterialsPage::onSelectionChanged);
    left->addWidget(table_, 1);

    // (les statistiques ont été déplacées dans le « Tableau de bord »)

    // --- fiche matière première (à droite)
    auto *form = new QFrame;
    form->setObjectName("panel");
    form->setFixedWidth(300);
    auto *fl = new QVBoxLayout(form);
    fl->setContentsMargins(14, 12, 14, 12);
    fl->setSpacing(6);
    auto *ft = new QLabel("Fiche matière première");
    ft->setObjectName("formTitle");
    formMode_ = new QLabel;
    formMode_->setObjectName("muted");
    fl->addWidget(ft);
    fl->addWidget(formMode_);

    leId_ = new QLineEdit(this);   // l'ID (clé primaire) est généré automatiquement : champ interne, non affiché
    leId_->hide();
    leId_->setMaxLength(20);
    leNom_ = new QLineEdit;
    leNom_->setMaxLength(80);
    leNom_->setValidator(new QRegularExpressionValidator(QRegularExpression(Stock::namePattern()), leNom_));   // lettres seulement
    cbCat_ = new QComboBox;
    cbSup_ = new QComboBox;
    leQty_ = new QLineEdit;
    leQty_->setPlaceholderText("0");
    cbUnit_ = new QComboBox;
    leSeuil_ = new QLineEdit;
    leSeuil_->setPlaceholderText("0");
    lePrix_ = new QLineEdit;
    lePrix_->setPlaceholderText("0,000");
    leStatut_ = new QLineEdit;
    leStatut_->setReadOnly(true);
    leValeur_ = new QLineEdit;
    leValeur_->setReadOnly(true);
    search_->setObjectName("fltQ");
    table_->setObjectName("matTable");
    leId_->setObjectName("fId"); leNom_->setObjectName("fNom"); leQty_->setObjectName("fQty");
    leSeuil_->setObjectName("fSeuil"); lePrix_->setObjectName("fPrix"); leStatut_->setObjectName("fStatut");
    leValeur_->setObjectName("fValeur"); cbCat_->setObjectName("fCat"); cbSup_->setObjectName("fSup"); cbUnit_->setObjectName("fUnit");

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(6);
    auto put = [&](const QString &key, const QString &label, QWidget *w, int r, int c, int span) {
        auto f = Ui2::field(label, w);
        grid->addWidget(f.container, r, c, 1, span, Qt::AlignTop);
        if (!key.isEmpty()) errors_.add(key, w, f.error);
    };
    put("", "Statut", leStatut_, 0, 0, 2);
    put("nom", "Nom", leNom_, 1, 0, 2);
    put("categorie", "Catégorie", cbCat_, 2, 0, 1);
    put("fournisseur", "Fournisseur", cbSup_, 2, 1, 1);
    put("quantite", "Quantité en stock", leQty_, 3, 0, 1);
    put("unite", "Unité", cbUnit_, 3, 1, 1);
    put("seuil", "Seuil d'alerte", leSeuil_, 4, 0, 1);
    put("prix", "Prix unitaire (DT)", lePrix_, 4, 1, 1);
    put("", "Valeur du stock (quantité × prix)", leValeur_, 5, 0, 2);
    fl->addLayout(grid);

    supHint_ = Ui2::hint("Aucun fournisseur : créez-en un dans la page « Fournisseurs ».");
    fl->addWidget(supHint_);
    auto *actions = new QHBoxLayout;
    auto *bSave = Ui2::button("Enregistrer", "red");
    auto *bCancel = Ui2::button("Annuler", "navy");
    actions->addWidget(bSave);
    actions->addWidget(bCancel);
    actions->addStretch();
    fl->addLayout(actions);
    fl->addStretch();

    // Colonne de droite : la fiche en haut, puis (en bas) les boutons qui ouvrent les autres sections
    auto *right = new QVBoxLayout;
    right->setSpacing(10);
    right->addWidget(form, 0, Qt::AlignTop);
    extra_ = new QFrame;
    extra_->setObjectName("panel");
    extra_->setFixedWidth(300);
    extra_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Ignored);
    extraL_ = new QVBoxLayout(extra_);
    extraL_->setContentsMargins(14, 10, 14, 10);
    extraL_->setSpacing(6);
    if (qEnvironmentVariableIsSet("GM_VARIANT")) variant_ = qEnvironmentVariable("GM_VARIANT");
    right->addWidget(extra_, 1);
    const struct { const char *text; int page; } nav[] = {
        {"Tableau de bord", PgDashboard},
        {"Mouvements de stock", PgMovements},
        {"Catégories et fournisseurs", PgReference},
    };
    for (const auto &n : nav) {
        auto *b = Ui2::button(n.text, "navy");
        b->setFixedWidth(300);
        b->setMinimumHeight(38);
        b->setCursor(Qt::PointingHandCursor);
        const int page = n.page;
        connect(b, &QPushButton::clicked, this, [this, page] { emit navigate(page); });
        right->addWidget(b, 0, Qt::AlignHCenter);
    }
    root->addLayout(right);

    connect(bSave, &QPushButton::clicked, this, &MaterialsPage::onSave);
    connect(bCancel, &QPushButton::clicked, this, &MaterialsPage::onCancel);
    for (QLineEdit *e : {leNom_, leQty_, leSeuil_, lePrix_, leId_})
        connect(e, &QLineEdit::returnPressed, this, &MaterialsPage::onSave);
    for (QLineEdit *e : {leQty_, leSeuil_, lePrix_}) connect(e, &QLineEdit::textChanged, this, &MaterialsPage::liveForm);
}

// ======================= données affichées =======================
static int cmpStr(const QString &a, const QString &b)
{
    static QCollator coll;
    static bool init = false;
    if (!init) { coll.setNumericMode(true); coll.setCaseSensitivity(Qt::CaseInsensitive); init = true; }
    return coll.compare(a, b);
}

QVector<Material> MaterialsPage::viewRows() const
{
    QVector<Material> rows;
    const QString q = Stock::normalize(search_->text());
    const QString cat = fltCat_->currentData().toString();
    const QString sup = fltSup_->currentData().toString();
    const QString st = fltStatus_->currentData().toString();
    for (const Material &m : db_->materials()) {
        if (!q.isEmpty() && !Stock::normalize(m.nom).contains(q) && !Stock::normalize(m.categorie).contains(q)) continue;
        if (!cat.isEmpty() && m.categorie != cat) continue;
        if (!sup.isEmpty() && m.fournisseur != sup) continue;
        if (!st.isEmpty() && Stock::statusOf(m.quantite, m.seuil) != st) continue;
        rows.push_back(m);
    }
    const QString key = sortKey_;
    std::stable_sort(rows.begin(), rows.end(), [&](const Material &a, const Material &b) {
        int c = 0;
        if (key == "quantite") c = (a.quantite > b.quantite) - (a.quantite < b.quantite);
        else if (key == "seuil") c = (a.seuil > b.seuil) - (a.seuil < b.seuil);
        else if (key == "prix") c = (a.prix > b.prix) - (a.prix < b.prix);
        else if (key == "statut") c = Stock::statusRank(a) - Stock::statusRank(b);
        else if (key == "nom") c = cmpStr(a.nom, b.nom);
        else if (key == "categorie") c = cmpStr(a.categorie, b.categorie);
        else if (key == "fournisseur") c = cmpStr(a.fournisseur, b.fournisseur);
        else if (key == "unite") c = cmpStr(a.unite, b.unite);
        else c = cmpStr(a.id, b.id);
        if (c == 0) c = cmpStr(a.id, b.id);
        return sortAsc_ ? c < 0 : c > 0;
    });
    return rows;
}

void MaterialsPage::fillCombos()
{
    auto rebuild = [](QComboBox *cb, const QString &placeholder, const QStringList &items) {
        const QString cur = cb->currentData().toString();
        cb->blockSignals(true);
        cb->clear();
        cb->addItem(placeholder, "");
        for (const QString &i : items) cb->addItem(i, i);
        const int idx = cb->findData(cur);
        cb->setCurrentIndex(idx < 0 ? 0 : idx);
        cb->blockSignals(false);
    };
    const QStringList cats = db_->categories(), sups = db_->supplierNames();
    QStringList units = Stock::defaultUnits();
    for (const Material &m : db_->materials())
        if (!units.contains(m.unite)) units << m.unite;
    rebuild(fltCat_, "Toutes les catégories", cats);
    rebuild(fltSup_, "Tous les fournisseurs", sups);
    rebuild(cbCat_, "— Choisir —", cats);
    rebuild(cbSup_, "— Choisir —", sups);
    rebuild(cbUnit_, "— Choisir —", units);
    supHint_->setVisible(sups.isEmpty());
}

void MaterialsPage::fillTable()
{
    const QVector<Material> rows = viewRows();
    const int total = db_->materials().size();
    // flèche de tri dans le texte de l'en-tête (évite la place réservée par l'indicateur Qt)
    static const QStringList keys = {"id", "nom", "categorie", "fournisseur", "quantite", "unite", "seuil", "prix", "statut"};
    static const QStringList labels = {"ID", "Nom", "Catégorie", "Fournisseur", "Quantité", "Unité", "Seuil", "Prix (DT)", "Statut"};
    const int sortCol = keys.indexOf(sortKey_);
    for (int c = 0; c < labels.size(); ++c)
        if (auto *h = table_->horizontalHeaderItem(c))
            h->setText(labels[c] + (c == sortCol ? (sortAsc_ ? " ▲" : " ▼") : QString()));
    const bool wasLoading = loading_;
    loading_ = true;
    table_->clearSelection();
    table_->clearSpans();
    table_->setRowCount(0);
    sortCombo_->blockSignals(true);
    sortCombo_->setCurrentIndex(sortCombo_->findData(sortKey_));
    sortCombo_->blockSignals(false);
    count_->setText(QString("%1 sur %2 matière(s)").arg(rows.size()).arg(total));

    if (rows.isEmpty()) {
        Ui2::showEmptyRow(table_, total == 0
            ? "Aucune matière première enregistrée.\nCliquez sur « Ajouter » pour créer la première fiche."
            : "Aucune matière ne correspond à ces critères.\nUtilisez « Effacer les filtres ».");
        loading_ = wasLoading;
        return;
    }
    table_->setRowCount(rows.size());
    for (int r = 0; r < rows.size(); ++r) {
        const Material &m = rows[r];
        auto *idItem = Ui2::cell(m.id);
        idItem->setData(Qt::UserRole, m.id);
        table_->setItem(r, 0, idItem);
        table_->setItem(r, 1, Ui2::cell(m.nom));
        table_->setItem(r, 2, Ui2::cell(m.categorie));
        table_->setItem(r, 3, Ui2::cell(m.fournisseur));
        table_->setItem(r, 4, Ui2::cell(Stock::fmtNum(m.quantite), true));
        table_->setItem(r, 5, Ui2::cell(m.unite));
        table_->setItem(r, 6, Ui2::cell(Stock::fmtNum(m.seuil), true));
        table_->setItem(r, 7, Ui2::cell(Stock::fmtMoney(m.prix), true));
        table_->setItem(r, 8, Ui2::statusCell(Stock::statusOf(m.quantite, m.seuil)));
    }
    loading_ = wasLoading;
    highlightSelected();
}

void MaterialsPage::highlightSelected()
{
    if (selectedId_.isEmpty()) return;
    const bool was = loading_;
    loading_ = true;
    for (int r = 0; r < table_->rowCount(); ++r) {
        QTableWidgetItem *it = table_->item(r, 0);
        if (it && it->data(Qt::UserRole).toString().compare(selectedId_, Qt::CaseInsensitive) == 0) {
            table_->selectRow(r);
            break;
        }
    }
    loading_ = was;
}

void MaterialsPage::updateBanner()
{
    const QVector<Alert> alerts = db_->alerts();
    const int n = alerts.size();
    btnNotif_->setText(n ? QString("Notifications (%1)").arg(n) : QString("Notifications"));
    if (!n) { banner_->hide(); return; }
    int out = 0;
    for (const Alert &a : alerts) out += a.statut == Stock::Rupture;
    banner_->setText(QString("⚠ %1 matière%2 au niveau ou sous le seuil d'alerte%3.")
                         .arg(n).arg(n > 1 ? "s sont" : " est", out ? QString(" (dont %1 en rupture)").arg(out) : QString()));
    banner_->show();
}

void MaterialsPage::refresh()
{
    loading_ = true;
    fillCombos();
    loading_ = false;
    fillTable();
    updateBanner();
    refreshExtra();
    // garde la fiche à jour si la matière sélectionnée a changé ailleurs (mouvement de stock, etc.)
    if (!isNew_) {
        Material m;
        if (db_->getMaterial(selectedId_, &m)) fillForm(m);
        else loadForm(nullptr);
    }
}

void MaterialsPage::selectMaterial(const QString &id)
{
    loading_ = true;
    search_->clear();
    fltCat_->setCurrentIndex(0);
    fltSup_->setCurrentIndex(0);
    fltStatus_->setCurrentIndex(0);
    loading_ = false;
    Material m;
    if (db_->getMaterial(id, &m)) loadForm(&m);
    else fillTable();
}

void MaterialsPage::clearFilters()
{
    loading_ = true;
    search_->clear();
    fltCat_->setCurrentIndex(0);
    fltSup_->setCurrentIndex(0);
    fltStatus_->setCurrentIndex(0);
    loading_ = false;
    fillTable();
}

QString MaterialsPage::filterDescription() const
{
    QStringList parts;
    if (!search_->text().trimmed().isEmpty()) parts << QString("recherche « %1 »").arg(search_->text().trimmed());
    if (!fltCat_->currentData().toString().isEmpty()) parts << "catégorie : " + fltCat_->currentText();
    if (!fltSup_->currentData().toString().isEmpty()) parts << "fournisseur : " + fltSup_->currentText();
    if (!fltStatus_->currentData().toString().isEmpty()) parts << "statut : " + fltStatus_->currentText();
    return parts.isEmpty() ? QString("Aucun filtre (toutes les matières)") : "Filtres actifs — " + parts.join(" ; ");
}

// ======================= fiche =======================
void MaterialsPage::fillForm(const Material &m)
{
    leId_->setText(m.id);
    leNom_->setText(m.nom);
    cbCat_->setCurrentIndex(std::max(0, cbCat_->findData(m.categorie)));
    cbSup_->setCurrentIndex(std::max(0, cbSup_->findData(m.fournisseur)));
    leQty_->setText(QString::number(m.quantite, 'g', 12));
    cbUnit_->setCurrentIndex(std::max(0, cbUnit_->findData(m.unite)));
    leSeuil_->setText(QString::number(m.seuil, 'g', 12));
    lePrix_->setText(QString::number(m.prix, 'g', 12));
    liveForm();
}

void MaterialsPage::loadForm(const Material *m)
{
    errors_.clear();
    if (m) {
        isNew_ = false;
        selectedId_ = m->id;
        fillForm(*m);
        leId_->setReadOnly(true);
        formMode_->setText("Modification : " + m->nom);
    } else {
        isNew_ = true;
        selectedId_.clear();
        leId_->setText(Matiere(db_).prochainId());
        leId_->setReadOnly(false);
        for (QLineEdit *e : {leNom_, leQty_, leSeuil_, lePrix_}) e->clear();
        cbCat_->setCurrentIndex(0);
        cbSup_->setCurrentIndex(0);
        cbUnit_->setCurrentIndex(0);
        formMode_->setText("Nouvelle matière première");
        loading_ = true;
        table_->clearSelection();
        loading_ = false;
    }
    Ui2::setInvalid(leId_, false);
    liveForm();
    if (m) highlightSelected();
}

void MaterialsPage::liveForm()
{
    double q = 0, s = 0, p = 0;
    const bool okQ = Stock::parseNum(leQty_->text(), &q) && q >= 0;
    const bool okS = Stock::parseNum(leSeuil_->text(), &s) && s >= 0;
    const bool okP = Stock::parseNum(lePrix_->text(), &p) && p >= 0;
    if (okQ && okS) {
        const QString st = Stock::statusOf(q, s);
        leStatut_->setText(st);
        leStatut_->setStyleSheet(QString("font-weight:bold;color:%1;").arg(Stock::statusColor(st)));
    } else {
        leStatut_->setText("—");
        leStatut_->setStyleSheet(QString());
    }
    leValeur_->setText(okQ && okP ? Stock::fmtMoney(q * p) + " DT" : "—");
}

void MaterialsPage::onSelectionChanged()
{
    if (loading_) return;
    const auto sel = table_->selectionModel()->selectedRows();
    if (sel.isEmpty()) return;
    QTableWidgetItem *it = table_->item(sel.first().row(), 0);
    if (!it) return;
    Material m;
    if (db_->getMaterial(it->data(Qt::UserRole).toString(), &m)) loadForm(&m);
}

void MaterialsPage::onAdd()
{
    loadForm(nullptr);
    leNom_->setFocus();
    emit message("Saisissez la nouvelle matière puis cliquez sur « Enregistrer ».", "info");
}

void MaterialsPage::onEdit()
{
    Material m;
    if (selectedId_.isEmpty() || !db_->getMaterial(selectedId_, &m)) {
        emit message("Sélectionnez d'abord une matière dans le tableau.", "err");
        return;
    }
    loadForm(&m);
    leNom_->setFocus();
    leNom_->selectAll();
}

void MaterialsPage::onDelete()
{
    Material m;
    if (selectedId_.isEmpty() || !db_->getMaterial(selectedId_, &m)) {
        emit message("Sélectionnez d'abord une matière dans le tableau.", "err");
        return;
    }
    if (!Ui2::confirm(this, "Confirmation",
                      QString("Supprimer la matière « %1 » (%2) ?\nCette action est définitive. "
                              "L'historique de ses mouvements est conservé.").arg(m.nom, m.id),
                      "Supprimer"))
        return;
    Matiere M(db_);
    if (!M.supprimer(m.id)) {
        emit message("Suppression non effectuée.\n" + M.erreur(), "err");
        return;
    }
    loadForm(nullptr);
    emit message(QString("Matière « %1 » supprimée.").arg(m.nom), "ok");
}

void MaterialsPage::onCancel()
{
    Material m;
    if (!isNew_ && db_->getMaterial(selectedId_, &m)) loadForm(&m);
    else loadForm(nullptr);
}

void MaterialsPage::onSave()
{
    Stock::RawMaterial raw{leId_->text(), leNom_->text(), cbCat_->currentData().toString(), cbSup_->currentData().toString(),
                           leQty_->text(), cbUnit_->currentData().toString(), leSeuil_->text(), lePrix_->text()};
    Material m;
    const bool used = isNew_ && db_->materialExists(raw.id.trimmed());
    const Stock::Errors errs = Stock::validateMaterial(raw, isNew_, used, db_->categories(), db_->supplierNames(), &m);
    if (!errs.isEmpty()) {
        errors_.show(errs);
        emit message("Veuillez corriger les champs signalés.", "err");
        return;
    }
    errors_.clear();
    if (!isNew_) m.id = selectedId_;
    Matiere M(m, db_);                                   // objet Matière puis ajouter() ou modifier()
    const bool ok = isNew_ ? M.ajouter() : M.modifier();
    if (!ok) {
        emit message("Échec de l'enregistrement dans la base de données." +
                         (M.erreur().isEmpty() ? QString() : "\n" + M.erreur()), "err");
        return;
    }
    emit message(QString(isNew_ ? "Matière « %1 » ajoutée." : "Matière « %1 » modifiée.").arg(m.nom), "ok");
    Material saved;
    if (db_->getMaterial(m.id, &saved)) loadForm(&saved);
}

// Quantité suggérée pour le bon d'achat : remonte le stock à 2 × le seuil, ou couvre 30 jours de
// consommation au-dessus du seuil si c'est plus. Arrondie vers le haut (entier pour pièce, bobine...).
static double suggestedQty(const Material &m, double consumed30)
{
    const double target = std::max(2.0 * m.seuil, m.seuil + consumed30);
    double q = target - m.quantite;
    if (q <= 0) q = 1;
    return Stock::isIntUnit(m.unite) ? std::ceil(q - 1e-9) : std::ceil(q * 100.0 - 1e-9) / 100.0;
}

// « Exporter PDF » : bon d'achat des matières en rupture ou au niveau / sous le seuil d'alerte.
void MaterialsPage::onExportPdf()
{
    QVector<Material> need;
    for (const Material &m : db_->materials())
        if (Stock::statusOf(m.quantite, m.seuil) != Stock::Disponible) need.push_back(m);
    if (need.isEmpty()) {
        emit message("Aucune matière en rupture ou sous le seuil : pas de bon d'achat à créer.", "info");
        return;
    }
    std::sort(need.begin(), need.end(), [](const Material &a, const Material &b) {
        int c = cmpStr(a.fournisseur, b.fournisseur);
        if (c == 0) c = Stock::statusRank(a) - Stock::statusRank(b);
        if (c == 0) c = cmpStr(a.id, b.id);
        return c < 0;
    });

    QDialog dlg(this);
    dlg.setWindowTitle("Bon d'achat — matières à commander");
    dlg.resize(1080, 440);
    auto *l = new QVBoxLayout(&dlg);
    l->addWidget(Ui2::hint("Matières en rupture ou au niveau / sous leur seuil d'alerte, regroupées par fournisseur. "
                           "La quantité suggérée remonte le stock à 2 × le seuil (ou couvre 30 jours de consommation si c'est plus). "
                           "Double-cliquez sur une quantité pour la modifier, décochez une ligne pour l'exclure."));

    auto *t = new QTableWidget;
    Ui2::setupTable(t, {"", "Matière", "Fournisseur", "Statut", "Stock", "Qté à commander", "Prix unit. (DT)", "Total (DT)"});
    t->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    t->horizontalHeader()->setStretchLastSection(false);
    t->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    t->setRowCount(need.size());
    for (int r = 0; r < need.size(); ++r) {
        const Material &m = need[r];
        auto *chk = new QTableWidgetItem;
        chk->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
        chk->setCheckState(Qt::Checked);
        chk->setData(Qt::UserRole, m.id);
        t->setItem(r, 0, chk);
        t->setItem(r, 1, Ui2::cell(m.id + " — " + m.nom));
        t->setItem(r, 2, Ui2::cell(m.fournisseur));
        t->setItem(r, 3, Ui2::statusCell(Stock::statusOf(m.quantite, m.seuil)));
        t->setItem(r, 4, Ui2::cell(Stock::fmtNum(m.quantite) + " " + m.unite, true));
        auto *q = Ui2::cell(Stock::fmtNum(suggestedQty(m, db_->consumedSum(m.id, 30))), true);
        q->setFlags(q->flags() | Qt::ItemIsEditable);
        t->setItem(r, 5, q);
        t->setItem(r, 6, Ui2::cell(Stock::fmtMoney(m.prix), true));
        t->setItem(r, 7, Ui2::cell(QString(), true));
    }
    l->addWidget(t, 1);

    auto *totalLbl = new QLabel;
    totalLbl->setTextFormat(Qt::RichText);
    totalLbl->setAlignment(Qt::AlignRight);
    l->addWidget(totalLbl);

    // recalcul des totaux ; retourne les lignes cochées (et signale la première quantité invalide)
    bool busy = false;
    auto collect = [&](QVector<PdfExporter::PurchaseLine> *out, int *badRow) {
        double grand = 0;
        int count = 0;
        if (badRow) *badRow = -1;
        busy = true;
        for (int r = 0; r < need.size(); ++r) {
            const Material &m = need[r];
            double qty = 0;
            const bool checked = t->item(r, 0)->checkState() == Qt::Checked;
            const bool valid = Stock::parseNum(t->item(r, 5)->text(), &qty) && qty > 0 &&
                               (!Stock::isIntUnit(m.unite) || qty == std::floor(qty));
            t->item(r, 7)->setText(checked && valid ? Stock::fmtMoney(qty * m.prix) : QString("—"));
            t->item(r, 5)->setForeground(QColor(valid || !checked ? "#2B2B2B" : "#8B1E2D"));
            if (!checked) continue;
            if (!valid) { if (badRow && *badRow < 0) *badRow = r; continue; }
            grand += qty * m.prix;
            ++count;
            if (out) out->push_back({m, qty});
        }
        busy = false;
        totalLbl->setText(QString("<b>%1 ligne(s) — Total estimé : %2 DT</b>").arg(count).arg(Stock::fmtMoney(grand)));
    };
    connect(t, &QTableWidget::itemChanged, &dlg, [&](QTableWidgetItem *) { if (!busy) collect(nullptr, nullptr); });
    collect(nullptr, nullptr);

    auto *bb = new QDialogButtonBox;
    auto *ok = bb->addButton("Générer le bon d'achat PDF", QDialogButtonBox::AcceptRole);
    ok->setProperty("variant", "red");
    auto *cancel = bb->addButton("Annuler", QDialogButtonBox::RejectRole);
    cancel->setProperty("variant", "navy");
    l->addWidget(bb);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    QVector<PdfExporter::PurchaseLine> lines;
    connect(bb, &QDialogButtonBox::accepted, &dlg, [&] {
        lines.clear();
        int bad = -1;
        collect(&lines, &bad);
        if (bad >= 0) {
            t->selectRow(bad);
            QMessageBox::warning(&dlg, "Quantité invalide",
                                 "Une quantité à commander est invalide (nombre supérieur à zéro ; entier pour pièce, bobine…).");
            return;
        }
        if (lines.isEmpty()) {
            QMessageBox::warning(&dlg, "Bon d'achat", "Cochez au moins une matière à commander.");
            return;
        }
        dlg.accept();
    });
    if (dlg.exec() != QDialog::Accepted) return;

    // --- aperçu avant l'export : on voit le document, puis on choisit d'exporter ou non
    const QString number = "BA-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmm");
    QPrinter previewPrinter(QPrinter::HighResolution);
    PdfExporter::configurePurchasePage(&previewPrinter);
    QDialog pv(this);
    pv.setWindowTitle("Aperçu du bon d'achat " + number);
    pv.resize(900, 820);
    auto *pl = new QVBoxLayout(&pv);
    auto *tools = new QHBoxLayout;
    auto *preview = new QPrintPreviewWidget(&previewPrinter);
    connect(preview, &QPrintPreviewWidget::paintRequested, &pv, [&](QPrinter *pr) {
        PdfExporter::paintPurchaseOrder(pr, lines, number);
    });
    auto *bFit = Ui2::button("Page entière", "light");
    auto *bMinus = Ui2::button("−", "light");
    auto *bPlus = Ui2::button("+", "light");
    connect(bFit, &QPushButton::clicked, preview, &QPrintPreviewWidget::fitInView);
    connect(bMinus, &QPushButton::clicked, preview, [preview] { preview->zoomOut(); });
    connect(bPlus, &QPushButton::clicked, preview, [preview] { preview->zoomIn(); });
    for (QPushButton *b : {bFit, bMinus, bPlus}) tools->addWidget(b);
    tools->addStretch();
    auto *bExport = Ui2::button("Exporter en PDF", "red");
    auto *bClose = Ui2::button("Fermer sans exporter", "navy");
    tools->addWidget(bExport);
    tools->addWidget(bClose);
    pl->addLayout(tools);
    pl->addWidget(preview, 1);
    connect(bClose, &QPushButton::clicked, &pv, &QDialog::reject);
    connect(bExport, &QPushButton::clicked, &pv, &QDialog::accept);
    QTimer::singleShot(0, preview, &QPrintPreviewWidget::fitInView);   // page entière : pas de défilement latéral
    if (pv.exec() != QDialog::Accepted) return;

    const QString dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString path = QFileDialog::getSaveFileName(this, "Enregistrer le bon d'achat",
        dir + "/bon-achat_" + QDate::currentDate().toString("yyyy-MM-dd") + ".pdf", "Fichiers PDF (*.pdf)");
    if (path.isEmpty()) return;
    if (PdfExporter::writePurchaseOrder(path, lines, number))
        emit message(QString("Bon d'achat %1 exporté (%2 ligne(s)) : %3").arg(number).arg(lines.size()).arg(path), "ok");
    else
        emit message("Impossible d'écrire le fichier PDF.", "err");
}

// Service « Estimation de consommation » : besoin estimé sur une période, comparé au stock actuel,
// + autonomie (prévision de rupture) de la matière choisie.
void MaterialsPage::onEstimate()
{
    const QVector<Material> mats = db_->materials();
    if (mats.isEmpty()) {
        emit message("Aucune matière à estimer.", "err");
        return;
    }
    constexpr int kWindow = 30;   // fenêtre d'historique : 30 derniers jours

    QDialog dlg(this);
    dlg.setWindowTitle("Estimation de consommation");
    dlg.setMinimumWidth(480);
    auto *l = new QVBoxLayout(&dlg);
    l->addWidget(Ui2::hint("Estime la quantité nécessaire sur une période et signale si le stock ne suffit pas. "
                           "Elle s'appuie sur les sorties des 30 derniers jours, ou sur une consommation saisie à la main."));

    auto *cbMat = new QComboBox;
    for (const Material &m : mats) cbMat->addItem(m.id + " — " + m.nom, m.id);
    cbMat->setCurrentIndex(std::max(0, cbMat->findData(selectedId_)));
    auto *spDays = new QSpinBox;
    spDays->setRange(1, 365);
    spDays->setValue(30);
    spDays->setSuffix(" jour(s)");
    auto *rbHist = new QRadioButton(QString("D'après l'historique (sorties des %1 derniers jours)").arg(kWindow));
    auto *rbMan = new QRadioButton("Consommation saisie manuellement");
    rbHist->setChecked(true);
    auto *leQ = new QLineEdit;
    leQ->setPlaceholderText("0");
    auto *cbPer = new QComboBox;
    cbPer->addItems({"jour", "semaine", "mois"});
    cbPer->setCurrentText("semaine");
    auto *manRow = new QHBoxLayout;
    manRow->addWidget(leQ, 1);
    manRow->addWidget(new QLabel("par"));
    manRow->addWidget(cbPer);

    l->addWidget(Ui2::field("Matière première", cbMat).container);
    l->addWidget(Ui2::field("Période à couvrir", spDays).container);
    l->addWidget(rbHist);
    l->addWidget(rbMan);
    l->addLayout(manRow);

    auto *result = new QLabel;
    result->setObjectName("estResult");
    result->setWordWrap(true);
    result->setTextFormat(Qt::RichText);
    l->addWidget(result);

    auto setError = [&](bool err) {   // style « erreur » de la feuille de style (QLabel#estResult[error="true"])
        result->setProperty("error", err);
        result->style()->unpolish(result);
        result->style()->polish(result);
    };
    auto recalc = [&] {
        const bool manual = rbMan->isChecked();
        leQ->setEnabled(manual);
        cbPer->setEnabled(manual);
        Material m;
        if (!db_->getMaterial(cbMat->currentData().toString(), &m)) { setError(true); result->setText("Choisissez une matière."); return; }
        double mq = -1;
        if (manual && !Stock::parseNum(leQ->text(), &mq)) mq = -1;
        const Estimate e = Stock::estimate(m, spDays->value(), manual, mq, cbPer->currentText(),
                                           db_->consumedSum(m.id, kWindow), kWindow);
        if (!e.ok) {
            setError(true);
            result->setText(e.error.toHtmlEscaped());
            return;
        }
        setError(false);
        const QString u = m.unite;
        QString html = QString("Consommation moyenne : <b>%1 %2 / jour</b><br>").arg(Stock::fmtNum(e.daily), u);
        html += QString("Besoin estimé sur %1 jour(s) : <b>%2 %3</b><br>").arg(spDays->value()).arg(Stock::fmtNum(e.need), u);
        html += QString("Stock actuel : <b>%1 %2</b><br>").arg(Stock::fmtNum(e.stock), u);
        if (e.sufficient)
            html += QString("<span style='color:#1F3A4D'><b>✔ Le stock suffit</b> : il restera %1 %2.</span><br>")
                        .arg(Stock::fmtNum(e.diff), u);
        else
            html += QString("<span style='color:#8B1E2D'><b>⚠ Stock insuffisant</b> : il manquera %1 %2 (à commander).</span><br>")
                        .arg(Stock::fmtNum(-e.diff), u);
        if (m.quantite <= 0) {
            html += "<span style='color:#8B1E2D'>Prévision de rupture : la matière est déjà en rupture.</span>";
        } else if (std::isfinite(e.autonomy) && e.daily > 0) {
            const int d = int(std::floor(e.autonomy));
            html += QString("Prévision de rupture : <b>environ %1 jour%2</b> (vers le %3).")
                        .arg(d).arg(d > 1 ? "s" : "", Stock::fmtDate(QDate::currentDate().addDays(d)));
        } else {
            html += "Prévision de rupture : aucune consommation, pas de rupture prévue.";
        }
        result->setText(html);
    };
    connect(cbMat, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { recalc(); });
    connect(cbPer, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { recalc(); });
    connect(spDays, QOverload<int>::of(&QSpinBox::valueChanged), &dlg, [&](int) { recalc(); });
    connect(rbMan, &QRadioButton::toggled, &dlg, [&](bool) { recalc(); });
    connect(leQ, &QLineEdit::textChanged, &dlg, [&](const QString &) { recalc(); });
    recalc();

    auto *bClose = Ui2::button("Fermer", "navy");
    auto *br = new QHBoxLayout;
    br->addStretch();
    br->addWidget(bClose);
    l->addLayout(br);
    connect(bClose, &QPushButton::clicked, &dlg, &QDialog::accept);
    dlg.exec();
}

// ======================= CategoriesPage =======================
CategoriesPage::CategoriesPage(Database *db, QWidget *parent) : PageBase(db, parent)
{
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(14, 10, 14, 10);
    root->setSpacing(14);

    auto *left = new QVBoxLayout;
    left->setSpacing(8);
    left->addWidget(Ui2::title("Catégories"));
    table_ = new QTableWidget;
    Ui2::setupTable(table_, {"Catégorie", "Matières", "Valeur du stock"});
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    left->addWidget(table_, 1);
    root->addLayout(left, 1);

    auto *form = new QFrame;
    form->setObjectName("panel");
    form->setFixedWidth(300);
    auto *fl = new QVBoxLayout(form);
    fl->setContentsMargins(14, 12, 14, 12);
    fl->setSpacing(6);
    auto *ft = new QLabel("Fiche catégorie");
    ft->setObjectName("formTitle");
    mode_ = new QLabel;
    mode_->setObjectName("muted");
    name_ = new QLineEdit;
    name_->setMaxLength(40);
    name_->setValidator(new QRegularExpressionValidator(QRegularExpression(Stock::namePattern()), name_));
    auto f = Ui2::field("Nom de la catégorie", name_);
    err_ = f.error;
    fl->addWidget(ft);
    fl->addWidget(mode_);
    fl->addWidget(f.container);
    auto *actions = new QHBoxLayout;
    auto *bAdd = Ui2::button("Ajouter", "red");
    auto *bRen = Ui2::button("Renommer", "navy");
    auto *bDel = Ui2::button("Supprimer", "navy");
    actions->addWidget(bAdd);
    actions->addWidget(bRen);
    actions->addWidget(bDel);
    actions->addStretch();
    fl->addLayout(actions);
    fl->addWidget(Ui2::hint("« Renommer » et « Supprimer » s'appliquent à la ligne sélectionnée. "
                            "Une catégorie utilisée par des matières ne peut pas être supprimée."));
    fl->addStretch();
    root->addWidget(form, 0, Qt::AlignTop);

    connect(bAdd, &QPushButton::clicked, this, &CategoriesPage::onAdd);
    connect(bRen, &QPushButton::clicked, this, &CategoriesPage::onRename);
    connect(bDel, &QPushButton::clicked, this, &CategoriesPage::onDelete);
    connect(name_, &QLineEdit::returnPressed, this, [this] { selected_.isEmpty() ? onAdd() : onRename(); });
    connect(table_, &QTableWidget::itemSelectionChanged, this, &CategoriesPage::onSelectionChanged);
    connect(db_, &Database::changed, this, &CategoriesPage::refresh);
    reset();
    refresh();
}

void CategoriesPage::setError(const QString &text)
{
    err_->setText(text);
    err_->setVisible(!text.isEmpty());
    Ui2::setInvalid(name_, !text.isEmpty());
}

void CategoriesPage::reset()
{
    selected_.clear();
    name_->clear();
    mode_->setText("Nouvelle catégorie");
    setError(QString());
    loading_ = true;
    table_->clearSelection();
    loading_ = false;
}

void CategoriesPage::refresh()
{
    loading_ = true;
    table_->clearSpans();
    table_->setRowCount(0);
    const Stats s = db_->stats();
    if (s.byCategory.isEmpty()) {
        Ui2::showEmptyRow(table_, "Aucune catégorie. Saisissez un nom à droite puis cliquez sur « Ajouter ».");
    } else {
        table_->setRowCount(s.byCategory.size());
        for (int r = 0; r < s.byCategory.size(); ++r) {
            const CategoryStat &c = s.byCategory[r];
            auto *it = Ui2::cell(c.categorie);
            it->setData(Qt::UserRole, c.categorie);
            table_->setItem(r, 0, it);
            table_->setItem(r, 1, Ui2::cell(QString::number(c.refs), true));
            table_->setItem(r, 2, Ui2::cell(Stock::fmtMoney(c.value) + " DT", true));
            if (c.categorie == selected_) table_->selectRow(r);
        }
    }
    loading_ = false;
}

void CategoriesPage::onSelectionChanged()
{
    if (loading_) return;
    const auto sel = table_->selectionModel()->selectedRows();
    if (sel.isEmpty()) return;
    QTableWidgetItem *it = table_->item(sel.first().row(), 0);
    if (!it || it->data(Qt::UserRole).toString().isEmpty()) return;
    selected_ = it->data(Qt::UserRole).toString();
    name_->setText(selected_);
    mode_->setText("Catégorie sélectionnée : " + selected_);
    setError(QString());
}

void CategoriesPage::onAdd()
{
    const QString name = name_->text().trimmed();
    const QString err = Stock::validateCategory(name, db_->categories(), QString());
    if (!err.isEmpty()) {
        setError(err);
        emit message(err, "err");
        return;
    }
    if (!db_->addCategory(name)) {
        emit message("Échec de l'ajout de la catégorie.", "err");
        return;
    }
    emit message(QString("Catégorie « %1 » ajoutée.").arg(name), "ok");
    reset();
}

void CategoriesPage::onRename()
{
    if (selected_.isEmpty()) {
        emit message("Sélectionnez d'abord une catégorie dans le tableau.", "err");
        return;
    }
    const QString name = name_->text().trimmed();
    const QString err = Stock::validateCategory(name, db_->categories(), selected_);
    if (!err.isEmpty()) {
        setError(err);
        emit message(err, "err");
        return;
    }
    if (!db_->renameCategory(selected_, name)) {
        emit message("Échec du renommage.", "err");
        return;
    }
    emit message(QString("Catégorie renommée en « %1 ».").arg(name), "ok");
    reset();
}

void CategoriesPage::onDelete()
{
    if (selected_.isEmpty()) {
        emit message("Sélectionnez d'abord une catégorie dans le tableau.", "err");
        return;
    }
    const int n = db_->categoryUsage(selected_);
    if (n > 0) {
        emit message(QString("Suppression impossible : %1 matière(s) utilisent cette catégorie.").arg(n), "err");
        return;
    }
    if (!Ui2::confirm(this, "Confirmation", QString("Supprimer la catégorie « %1 » ?").arg(selected_), "Supprimer")) return;
    db_->deleteCategory(selected_);
    emit message("Catégorie supprimée.", "ok");
    reset();
}

// ======================= SuppliersPage =======================
SuppliersPage::SuppliersPage(Database *db, QWidget *parent) : PageBase(db, parent)
{
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(14, 10, 14, 10);
    root->setSpacing(14);

    auto *left = new QVBoxLayout;
    left->setSpacing(8);
    left->addWidget(Ui2::title("Fournisseurs"));
    view_ = new QTableView;
    view_->verticalHeader()->hide();
    view_->verticalHeader()->setDefaultSectionSize(24);
    view_->setSelectionBehavior(QAbstractItemView::SelectRows);
    view_->setSelectionMode(QAbstractItemView::SingleSelection);
    view_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view_->setShowGrid(false);
    view_->horizontalHeader()->setHighlightSections(false);
    view_->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    left->addWidget(view_, 1);
    empty_ = new QLabel("Aucun fournisseur enregistré.\nRemplissez la fiche à droite puis cliquez sur « Enregistrer ».");
    empty_->setObjectName("muted");
    empty_->setAlignment(Qt::AlignCenter);
    left->addWidget(empty_);
    root->addLayout(left, 1);

    auto *form = new QFrame;
    form->setObjectName("panel");
    form->setFixedWidth(300);
    auto *fl = new QVBoxLayout(form);
    fl->setContentsMargins(14, 12, 14, 12);
    fl->setSpacing(6);
    auto *ft = new QLabel("Fiche fournisseur");
    ft->setObjectName("formTitle");
    mode_ = new QLabel;
    mode_->setObjectName("muted");
    fl->addWidget(ft);
    fl->addWidget(mode_);

    nom_ = new QLineEdit;
    nom_->setMaxLength(60);
    nom_->setValidator(new QRegularExpressionValidator(QRegularExpression(Stock::namePattern()), nom_));
    contact_ = new QLineEdit;
    contact_->setMaxLength(60);
    contact_->setValidator(new QRegularExpressionValidator(QRegularExpression(Stock::namePattern()), contact_));
    tel_ = new QLineEdit;
    tel_->setMaxLength(15);
    tel_->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]*"), tel_));       // chiffres seulement
    tel_->setPlaceholderText("ex. 20123456");
    email_ = new QLineEdit;
    email_->setMaxLength(80);
    email_->setValidator(new QRegularExpressionValidator(QRegularExpression("[^\\s]*"), email_));   // pas d'espace
    email_->setPlaceholderText("ex. nom@domaine.com");
    auto addField = [&](const QString &key, const QString &label, QWidget *w) {
        auto f = Ui2::field(label, w);
        fl->addWidget(f.container);
        if (!key.isEmpty()) errors_.add(key, w, f.error);
    };
    addField("nom", "Nom", nom_);
    addField("contact", "Contact", contact_);
    addField("telephone", "Téléphone", tel_);
    addField("email", "E-mail", email_);

    auto *actions = new QHBoxLayout;
    auto *bSave = Ui2::button("Enregistrer", "red");
    auto *bNew = Ui2::button("Nouveau", "navy");
    auto *bDel = Ui2::button("Supprimer", "navy");
    actions->addWidget(bSave);
    actions->addWidget(bNew);
    actions->addWidget(bDel);
    actions->addStretch();
    fl->addLayout(actions);
    fl->addStretch();
    root->addWidget(form, 0, Qt::AlignTop);

    connect(bSave, &QPushButton::clicked, this, &SuppliersPage::onSave);
    connect(bNew, &QPushButton::clicked, this, &SuppliersPage::onNew);
    connect(bDel, &QPushButton::clicked, this, &SuppliersPage::onDelete);
    for (QLineEdit *e : {nom_, contact_, tel_, email_}) connect(e, &QLineEdit::returnPressed, this, &SuppliersPage::onSave);
    connect(db_, &Database::changed, this, &SuppliersPage::refresh);   // liste rafraîchie après chaque ajout/modif/suppression
    onNew();
    refresh();
}

// Read : la page n'écrit aucune requête, elle affiche le modèle fourni par Fournisseur::afficher().
void SuppliersPage::refresh()
{
    loading_ = true;
    Fournisseur F(db_);
    QSqlQueryModel *nouveau = F.afficher(this);
    view_->setModel(nouveau);
    delete model_;
    model_ = nouveau;
    connect(view_->selectionModel(), &QItemSelectionModel::selectionChanged, this, &SuppliersPage::onSelectionChanged);

    QHeaderView *h = view_->horizontalHeader();
    h->setSectionResizeMode(QHeaderView::ResizeToContents);
    h->setSectionResizeMode(1, QHeaderView::Stretch);
    view_->setColumnHidden(0, true);                       // l'id (clé primaire) n'est pas montré à l'utilisateur
    empty_->setVisible(model_->rowCount() == 0);
    for (int r = 0; r < model_->rowCount(); ++r)
        if (selectedId_ > 0 && model_->data(model_->index(r, 0)).toInt() == selectedId_) view_->selectRow(r);
    loading_ = false;
}

void SuppliersPage::onNew()
{
    errors_.clear();
    selectedId_ = 0;
    for (QLineEdit *e : {nom_, contact_, tel_, email_}) e->clear();
    mode_->setText("Nouveau fournisseur");
    loading_ = true;
    view_->clearSelection();
    loading_ = false;
    nom_->setFocus();
}

void SuppliersPage::onSelectionChanged()
{
    if (loading_ || !model_) return;
    const auto sel = view_->selectionModel()->selectedRows();
    if (sel.isEmpty()) return;
    const int r = sel.first().row();
    errors_.clear();
    selectedId_ = model_->data(model_->index(r, 0)).toInt();       // clé primaire du fournisseur choisi
    const QString nom = model_->data(model_->index(r, 1)).toString();
    nom_->setText(nom);
    contact_->setText(model_->data(model_->index(r, 2)).toString());
    tel_->setText(model_->data(model_->index(r, 3)).toString());
    email_->setText(model_->data(model_->index(r, 4)).toString());
    mode_->setText("Modification de " + nom);
}

void SuppliersPage::onSave()
{
    // 1) récupérer la saisie  2) créer l'objet Fournisseur  3) contrôler  4) ajouter() ou modifier()
    Fournisseur F(nom_->text().trimmed(), contact_->text().trimmed(), tel_->text().trimmed(),
                  email_->text().trimmed(), db_);
    F.setId(selectedId_);                                  // 0 = nouveau fournisseur
    const Stock::Errors errs = F.verifier();
    if (!errs.isEmpty()) {
        errors_.show(errs);
        emit message("Veuillez corriger les champs signalés.", "err");
        return;
    }
    const bool nouveau = selectedId_ == 0;
    const bool ok = nouveau ? F.ajouter() : F.modifier();
    if (!ok) {
        emit message("Échec de l'enregistrement dans la base de données." +
                         (F.erreur().isEmpty() ? QString() : "\n" + F.erreur()), "err");
        return;
    }
    emit message(nouveau ? QString("Fournisseur « %1 » ajouté.").arg(F.getNom()) : QString("Fournisseur modifié."), "ok");
    onNew();
}

void SuppliersPage::onDelete()
{
    if (selectedId_ == 0) {
        emit message("Sélectionnez d'abord un fournisseur dans le tableau.", "err");
        return;
    }
    Fournisseur F(db_);
    const int n = F.nbMatieres(selectedId_);
    if (n > 0) {
        emit message(QString("Suppression impossible : %1 matière(s) utilisent ce fournisseur.").arg(n), "err");
        return;
    }
    if (!Ui2::confirm(this, "Confirmation", QString("Supprimer le fournisseur « %1 » ?").arg(nom_->text().trimmed()), "Supprimer")) return;
    if (!F.supprimer(selectedId_)) {
        emit message("Suppression non effectuée.\n" + F.erreur(), "err");
        return;
    }
    emit message("Fournisseur supprimé.", "ok");
    onNew();
}

// ======================= MovementsPage =======================
MovementsPage::MovementsPage(Database *db, QWidget *parent) : PageBase(db, parent)
{
    auto *root = new QHBoxLayout(this);
    root->setContentsMargins(14, 10, 14, 10);
    root->setSpacing(14);

    auto *left = new QVBoxLayout;
    left->setSpacing(8);
    left->addWidget(Ui2::title("Mouvements de stock"));

    fType_ = new QComboBox;
    fType_->addItem("Tous les types", "");
    fType_->addItem("Entrée", "Entrée");
    fType_->addItem("Sortie", "Sortie");
    fMat_ = new QComboBox;
    auto *bClear = Ui2::button("Effacer les filtres", "light");
    count_ = new QLabel;
    count_->setObjectName("muted");
    auto *filters = new QHBoxLayout;
    filters->addWidget(fType_);
    filters->addWidget(fMat_);
    filters->addWidget(bClear);
    filters->addStretch();
    filters->addWidget(count_);
    left->addLayout(filters);

    left->addWidget(Ui2::hint("Cliquez sur une ligne pour la modifier ou la supprimer ; le stock de la matière est recalculé."));
    table_ = new QTableWidget;
    Ui2::setupTable(table_, {"Date", "ID", "Matière", "Type", "Quantité", "Unité", "Description"});
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    left->addWidget(table_, 1);
    root->addLayout(left, 1);

    // --- formulaire
    auto *form = new QFrame;
    form->setObjectName("panel");
    form->setFixedWidth(350);
    auto *fl = new QVBoxLayout(form);
    fl->setContentsMargins(14, 12, 14, 12);
    fl->setSpacing(6);
    auto *ft = new QLabel("Nouveau mouvement");
    ft->setObjectName("formTitle");
    formTitle_ = ft;
    fl->addWidget(ft);

    mat_ = new QComboBox;
    type_ = new QComboBox;
    type_->addItem("Entrée", "Entrée");
    type_->addItem("Sortie", "Sortie");
    qty_ = new QLineEdit;
    qty_->setPlaceholderText("0");
    date_ = new QDateEdit(QDate::currentDate());
    date_->setCalendarPopup(true);
    date_->setDisplayFormat("dd/MM/yyyy");
    date_->setMaximumDate(QDate::currentDate());
    desc_ = new QPlainTextEdit;
    desc_->setFixedHeight(64);
    mat_->setObjectName("mMat"); type_->setObjectName("mType"); qty_->setObjectName("mQty"); table_->setObjectName("mvTable");

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(6);
    auto put = [&](const QString &key, const QString &label, QWidget *w, int r, int c, int span) {
        auto f = Ui2::field(label, w);
        grid->addWidget(f.container, r, c, 1, span, Qt::AlignTop);
        errors_.add(key, w, f.error);
    };
    put("materialId", "Matière première", mat_, 0, 0, 2);
    put("type", "Type", type_, 1, 0, 1);
    put("quantite", "Quantité", qty_, 1, 1, 1);
    put("date", "Date", date_, 2, 0, 2);
    put("description", "Description", desc_, 3, 0, 2);
    fl->addLayout(grid);

    info_ = new QLabel;
    info_->setObjectName("mvInfo");
    info_->setWordWrap(true);
    info_->setTextFormat(Qt::RichText);
    fl->addWidget(info_);

    auto *actions = new QHBoxLayout;
    auto *bSave = Ui2::button("Enregistrer", "red");
    auto *bReset = Ui2::button("Réinitialiser", "navy");
    bSave_ = bSave;
    bDel_ = Ui2::button("Supprimer", "navy");
    bDel_->setEnabled(false);                       // actif seulement quand un mouvement est sélectionné
    actions->addWidget(bSave);
    actions->addWidget(bDel_);
    actions->addWidget(bReset);
    actions->addStretch();
    fl->addLayout(actions);
    fl->addStretch();
    root->addWidget(form, 0, Qt::AlignTop);

    connect(bClear, &QPushButton::clicked, this, [this] {
        fType_->setCurrentIndex(0);
        fMat_->setCurrentIndex(0);
    });
    connect(fType_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { fillTable(); });
    connect(fMat_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { fillTable(); });
    connect(mat_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { updateInfo(); });
    connect(type_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { updateInfo(); });
    connect(qty_, &QLineEdit::textChanged, this, [this] { updateInfo(); });
    connect(qty_, &QLineEdit::returnPressed, this, &MovementsPage::onSave);
    connect(bSave, &QPushButton::clicked, this, &MovementsPage::onSave);
    connect(bDel_, &QPushButton::clicked, this, &MovementsPage::onDelete);
    connect(table_, &QTableWidget::itemSelectionChanged, this, &MovementsPage::onRowSelected);
    connect(bReset, &QPushButton::clicked, this, [this] {
        onReset();                     // vide le formulaire (matière, Entrée, quantité, date, description)
        fType_->setCurrentIndex(0);    // remet aussi les filtres : « Tous les types » / « Toutes les matières »
        fMat_->setCurrentIndex(0);
        mat_->setFocus();
    });
    connect(db_, &Database::changed, this, &MovementsPage::refresh);
    refresh();
    updateInfo();
}

void MovementsPage::refresh()
{
    auto rebuild = [](QComboBox *cb, const QString &placeholder, const QVector<QPair<QString, QString>> &items) {
        const QString cur = cb->currentData().toString();
        cb->blockSignals(true);
        cb->clear();
        cb->addItem(placeholder, "");
        for (const auto &i : items) cb->addItem(i.second, i.first);
        const int idx = cb->findData(cur);
        cb->setCurrentIndex(idx < 0 ? 0 : idx);
        cb->blockSignals(false);
    };
    QVector<QPair<QString, QString>> mats;
    for (const Material &m : db_->materials()) mats.push_back({m.id, m.id + " — " + m.nom});
    rebuild(mat_, "— Choisir —", mats);

    QMap<QString, QString> used;   // matières présentes dans l'historique (même si supprimées depuis)
    for (const Movement &mv : db_->movements()) used[mv.materialId] = mv.materialId + " — " + mv.nom;
    QVector<QPair<QString, QString>> filterItems;
    for (auto it = used.cbegin(); it != used.cend(); ++it) filterItems.push_back({it.key(), it.value()});
    rebuild(fMat_, "Toutes les matières", filterItems);
    fillTable();
    updateInfo();
}

void MovementsPage::fillTable()
{
    const QString type = fType_->currentData().toString(), mat = fMat_->currentData().toString();
    QVector<Movement> rows;
    for (const Movement &m : db_->movements())
        if ((type.isEmpty() || m.type == type) && (mat.isEmpty() || m.materialId == mat)) rows.push_back(m);
    count_->setText(QString("%1 mouvement(s)").arg(rows.size()));
    QSignalBlocker block(table_);                   // la sélection n'est pas un choix de l'utilisateur ici
    table_->clearSpans();
    table_->setRowCount(0);
    if (rows.isEmpty()) {
        Ui2::showEmptyRow(table_, db_->movements().isEmpty()
            ? "Aucun mouvement enregistré.\nUtilisez le formulaire à droite pour enregistrer une entrée ou une sortie."
            : "Aucun mouvement pour ces filtres.");
        return;
    }
    table_->setRowCount(rows.size());
    for (int r = 0; r < rows.size(); ++r) {
        const Movement &m = rows[r];
        const bool in = m.type == "Entrée";
        auto *dateItem = Ui2::cell(Stock::fmtDate(m.date));
        dateItem->setData(Qt::UserRole, m.id);       // identifiant du mouvement (clé primaire)
        table_->setItem(r, 0, dateItem);
        table_->setItem(r, 1, Ui2::cell(m.materialId));
        table_->setItem(r, 2, Ui2::cell(m.nom));
        auto *t = Ui2::cell(m.type);
        t->setForeground(QColor(in ? "#1F3A4D" : "#8B1E2D"));
        QFont f = t->font();
        f.setBold(true);
        t->setFont(f);
        table_->setItem(r, 3, t);
        table_->setItem(r, 4, Ui2::cell((in ? "+" : "−") + Stock::fmtNum(m.quantite), true));
        table_->setItem(r, 5, Ui2::cell(m.unite));
        table_->setItem(r, 6, Ui2::cell(m.description));
        if (editingId_ > 0 && m.id == editingId_) table_->selectRow(r);   // garde la ligne en cours de modification
    }
}

void MovementsPage::updateInfo()
{
    Material m;
    if (!db_->getMaterial(mat_->currentData().toString(), &m)) {
        info_->setText("Choisissez une matière pour voir son stock actuel.");
        Ui2::setInvalid(info_, false);
        return;
    }
    double stock = m.quantite;
    if (editingId_ > 0 && editOld_.materialId == m.id)     // modification : on part du stock sans l'ancien mouvement
        stock = editOld_.type == "Entrée" ? stock - editOld_.quantite : stock + editOld_.quantite;
    QString txt = QString(editingId_ > 0 ? "Stock sans ce mouvement : <b>%1 %2</b>" : "Stock actuel : <b>%1 %2</b>")
                      .arg(Stock::fmtNum(stock), m.unite);
    bool bad = false;
    double q = 0;
    if (Stock::parseNum(qty_->text(), &q) && q > 0) {
        const double after = type_->currentData().toString() == "Entrée" ? stock + q : stock - q;
        if (after < 0) {
            bad = true;
            txt += "<br>Retrait impossible : le stock deviendrait négatif.";
        } else {
            txt += QString(" → après mouvement : <b>%1 %2</b> (%3)")
                       .arg(Stock::fmtNum(after), m.unite, Stock::statusOf(after, m.seuil));
        }
    }
    info_->setText(txt);
    Ui2::setInvalid(info_, bad);
}

void MovementsPage::prefill(const QString &materialId, const QString &type)
{
    onReset();                                      // on quitte un éventuel mode modification
    mat_->setCurrentIndex(std::max(0, mat_->findData(materialId)));
    type_->setCurrentIndex(std::max(0, type_->findData(type)));
    qty_->setFocus();
    updateInfo();
}

void MovementsPage::onReset()
{
    errors_.clear();
    editingId_ = 0;                                 // retour au mode « nouveau mouvement »
    editOld_ = Movement();
    mat_->setEnabled(true);
    formTitle_->setText("Nouveau mouvement");
    bSave_->setText("Enregistrer");
    bDel_->setEnabled(false);
    {
        QSignalBlocker block(table_);
        table_->clearSelection();
    }
    mat_->setCurrentIndex(0);
    type_->setCurrentIndex(0);
    qty_->clear();
    desc_->clear();
    date_->setMaximumDate(QDate::currentDate());
    date_->setDate(QDate::currentDate());
    updateInfo();
}

void MovementsPage::onRowSelected()
{
    const auto rows = table_->selectionModel()->selectedRows();
    if (rows.isEmpty()) return;
    auto *it = table_->item(rows.first().row(), 0);
    const int id = it ? it->data(Qt::UserRole).toInt() : 0;
    Movement mv;
    if (id <= 0 || !db_->getMovement(id, &mv)) return;     // ligne vide / message
    errors_.clear();
    editingId_ = id;
    editOld_ = mv;
    formTitle_->setText("Modifier le mouvement");
    bSave_->setText("Modifier");
    bDel_->setEnabled(true);
    {
        QSignalBlocker b1(mat_), b2(type_), b3(qty_);
        mat_->setCurrentIndex(std::max(0, mat_->findData(mv.materialId)));
        type_->setCurrentIndex(std::max(0, type_->findData(mv.type)));
        qty_->setText(Stock::fmtNum(mv.quantite));
    }
    mat_->setEnabled(false);                        // la matière d'un mouvement ne change pas
    date_->setDate(mv.date);
    desc_->setPlainText(mv.description);
    updateInfo();
}

void MovementsPage::onDelete()
{
    if (editingId_ <= 0) {
        emit message("Sélectionnez d'abord un mouvement dans le tableau.", "err");
        return;
    }
    const Movement mv = editOld_;
    if (!Ui2::confirm(this, "Confirmation",
                      QString("Supprimer ce mouvement (%1 de %2 %3 — %4) ?\nLe stock de la matière sera recalculé.")
                          .arg(mv.type, Stock::fmtNum(mv.quantite), mv.unite, mv.nom), "Supprimer")) return;
    const Stock::Errors e = db_->deleteMovement(editingId_);
    if (!e.isEmpty()) {
        emit message(e.values().first(), "err");
        return;
    }
    emit message("Mouvement supprimé : le stock a été recalculé.", "ok");
    onReset();
}

void MovementsPage::onSave()
{
    Movement mv;
    const bool modif = editingId_ > 0;
    const Stock::Errors e = modif
        ? db_->updateMovement(editingId_, type_->currentData().toString(), qty_->text(), date_->date(), desc_->toPlainText())
        : db_->recordMovement(mat_->currentData().toString(), type_->currentData().toString(), qty_->text(),
                              date_->date(), desc_->toPlainText(), &mv);
    if (!e.isEmpty()) {
        errors_.show(e);
        const bool insufficient = e.value("quantite").contains("insuffisant");
        emit message(insufficient ? "Retrait refusé : le stock ne peut pas devenir négatif."
                                  : "Veuillez corriger les champs signalés.", "err");
        return;
    }
    if (modif) emit message("Mouvement modifié : le stock a été recalculé.", "ok");
    else emit message(QString("%1 enregistrée : %2 %3 — %4.").arg(mv.type, Stock::fmtNum(mv.quantite), mv.unite, mv.nom), "ok");
    onReset();
}

// ======================= NotificationsPage =======================
NotificationsPage::NotificationsPage(Database *db, QWidget *parent) : PageBase(db, parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 10, 14, 10);
    root->setSpacing(8);

    auto *head = new QHBoxLayout;
    head->addWidget(Ui2::title("Notifications"));
    head->addStretch();
    auto *bRefresh = Ui2::button("Actualiser", "navy");
    head->addWidget(bRefresh);
    root->addLayout(head);

    table_ = new QTableWidget;
    Ui2::setupTable(table_, {"Date", "ID", "Matière", "Catégorie", "Quantité disponible", "Unité", "Seuil d'alerte", "Statut", "Action"});
    table_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    root->addWidget(table_, 1);
    root->addWidget(Ui2::hint("Une alerte apparaît dès qu'une matière atteint ou passe sous son seuil. Elle n'est pas dupliquée "
                              "tant que la situation du stock ne change pas, et disparaît quand le stock repasse au-dessus du seuil."));

    connect(bRefresh, &QPushButton::clicked, this, [this] {
        db_->refreshAlerts();
        emit message(QString("Alertes actualisées : %1 en cours.").arg(db_->alertCount()), "info");
    });
    connect(db_, &Database::changed, this, &NotificationsPage::refresh);
    refresh();
}

void NotificationsPage::refresh()
{
    const QVector<Alert> alerts = db_->alerts();
    table_->clearSpans();
    table_->setRowCount(0);
    if (alerts.isEmpty()) {
        Ui2::showEmptyRow(table_, "✔ Aucune alerte : toutes les matières sont au-dessus de leur seuil.");
        return;
    }
    table_->setRowCount(alerts.size());
    for (int r = 0; r < alerts.size(); ++r) {
        const Alert &a = alerts[r];
        Material m;
        db_->getMaterial(a.materialId, &m);
        table_->setItem(r, 0, Ui2::cell(Stock::fmtDate(a.date)));
        table_->setItem(r, 1, Ui2::cell(a.materialId));
        table_->setItem(r, 2, Ui2::cell(a.nom));
        table_->setItem(r, 3, Ui2::cell(m.categorie));
        table_->setItem(r, 4, Ui2::cell(Stock::fmtNum(a.quantite), true));
        table_->setItem(r, 5, Ui2::cell(a.unite));
        table_->setItem(r, 6, Ui2::cell(Stock::fmtNum(a.seuil), true));
        table_->setItem(r, 7, Ui2::statusCell(a.statut));
        auto *btn = Ui2::button("Réapprovisionner", "red");
        const QString id = a.materialId;
        connect(btn, &QPushButton::clicked, this, [this, id] { emit restock(id); });
        auto *host = new QWidget;
        auto *hl = new QHBoxLayout(host);
        hl->setContentsMargins(4, 2, 4, 2);
        hl->addWidget(btn);
        table_->setCellWidget(r, 8, host);
        table_->setRowHeight(r, 32);
    }
}

// ======================= PdfExporter =======================
namespace PdfExporter {

bool writeInventory(const QString &path, const QVector<Material> &rows, const QString &scopeText)
{
    QPdfWriter writer(path);
    writer.setResolution(300);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageOrientation(QPageLayout::Landscape);
    writer.setPageMargins(QMarginsF(12, 12, 12, 12), QPageLayout::Millimeter);
    writer.setTitle("Gestion des matières premières — inventaire");

    QPainter p(&writer);
    if (!p.isActive()) return false;

    auto mm = [](double v) { return int(v * 300.0 / 25.4); };
    const int W = writer.width(), H = writer.height();
    const int rowH = mm(7), headH = mm(8), pad = mm(1.5), footerH = mm(10);

    struct Col { QString title; double weight; Qt::Alignment align; };
    const QVector<Col> cols = {
        {"ID", 9, Qt::AlignLeft}, {"Nom", 22, Qt::AlignLeft}, {"Catégorie", 12, Qt::AlignLeft},
        {"Fournisseur", 17, Qt::AlignLeft}, {"Quantité", 8, Qt::AlignRight}, {"Unité", 7, Qt::AlignLeft},
        {"Seuil d'alerte", 9, Qt::AlignRight}, {"Prix unitaire (DT)", 11, Qt::AlignRight}, {"Statut", 11, Qt::AlignLeft}};
    double totalW = 0;
    for (const Col &c : cols) totalW += c.weight;
    QVector<int> widths;
    for (const Col &c : cols) widths << int(c.weight / totalW * W);

    int page = 1;
    auto drawFooter = [&]() {
        p.setFont(QFont("Arial", 8));
        p.setPen(QColor("#555555"));
        p.drawText(QRect(0, H - footerH, W, footerH), Qt::AlignRight | Qt::AlignVCenter, QString("Page %1").arg(page));
    };
    auto drawHeader = [&](int y) {
        int x = 0;
        p.setFont(QFont("Arial", 8, QFont::Bold));
        for (int i = 0; i < cols.size(); ++i) {
            p.fillRect(QRect(x, y, widths[i], headH), QColor("#1F3A4D"));
            p.setPen(Qt::white);
            p.drawText(QRect(x + pad, y, widths[i] - 2 * pad, headH), Qt::AlignVCenter | cols[i].align, cols[i].title);
            x += widths[i];
        }
    };

    // --- en-tête du document
    int y = 0;
    p.setPen(QColor("#1F3A4D"));
    p.setFont(QFont("Arial", 18, QFont::Bold));
    p.drawText(QRect(0, y, W, mm(9)), Qt::AlignVCenter, "Gestion des matières premières");
    y += mm(10);
    p.setFont(QFont("Arial", 10));
    p.setPen(QColor("#333333"));
    p.drawText(QRect(0, y, W, mm(6)), Qt::AlignVCenter,
               "Inventaire exporté le " + Stock::fmtDate(QDate::currentDate()));
    y += mm(6);
    p.drawText(QRect(0, y, W, mm(6)), Qt::AlignVCenter, scopeText);
    y += mm(9);

    drawHeader(y);
    y += headH;

    // --- lignes du tableau
    int index = 0;
    for (const Material &m : rows) {
        if (y + rowH > H - footerH - rowH) {   // saut de page (on garde la place du total)
            drawFooter();
            writer.newPage();
            ++page;
            y = 0;
            drawHeader(y);
            y += headH;
        }
        const QString st = Stock::statusOf(m.quantite, m.seuil);
        const QStringList cells = {m.id, m.nom, m.categorie, m.fournisseur, Stock::fmtNum(m.quantite), m.unite,
                                   Stock::fmtNum(m.seuil), Stock::fmtMoney(m.prix), st};
        if (index % 2) p.fillRect(QRect(0, y, W, rowH), QColor("#F5F1E8"));
        int x = 0;
        for (int i = 0; i < cols.size(); ++i) {
            const bool isStatus = i == cols.size() - 1;
            p.setFont(QFont("Arial", 8, isStatus ? QFont::Bold : QFont::Normal));
            p.setPen(isStatus ? QColor(Stock::statusColor(st)) : QColor("#2B2B2B"));
            const QRect r(x + pad, y, widths[i] - 2 * pad, rowH);
            p.drawText(r, Qt::AlignVCenter | cols[i].align, p.fontMetrics().elidedText(cells[i], Qt::ElideRight, r.width()));
            x += widths[i];
        }
        p.setPen(QColor("#D9CFB5"));
        p.drawLine(0, y + rowH, W, y + rowH);
        y += rowH;
        ++index;
    }

    // --- total
    double total = 0;
    for (const Material &m : rows) total += Stock::valueOf(m);
    y += mm(3);
    p.setPen(QColor("#2B2B2B"));
    p.setFont(QFont("Arial", 10, QFont::Bold));
    p.drawText(QRect(0, y, W, mm(7)), Qt::AlignRight | Qt::AlignVCenter,
               QString("Valeur totale du stock (%1 matière%2) : %3 DT")
                   .arg(rows.size()).arg(rows.size() > 1 ? "s" : "", Stock::fmtMoney(total)));
    drawFooter();
    p.end();
    return true;
}

void configurePurchasePage(QPagedPaintDevice *dev)
{
    dev->setPageSize(QPageSize(QPageSize::A4));
    if (auto *w = dynamic_cast<QPdfWriter *>(dev)) {
        w->setResolution(300);
        w->setPageOrientation(QPageLayout::Portrait);
        w->setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    } else if (auto *pr = dynamic_cast<QPrinter *>(dev)) {
        pr->setPageOrientation(QPageLayout::Portrait);
        pr->setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    }
}

bool writePurchaseOrder(const QString &path, const QVector<PurchaseLine> &lines, const QString &orderNumber)
{
    if (lines.isEmpty()) return false;
    QPdfWriter writer(path);
    configurePurchasePage(&writer);
    writer.setTitle("Bon d'achat " + orderNumber);
    paintPurchaseOrder(&writer, lines, orderNumber);
    return true;
}

void paintPurchaseOrder(QPagedPaintDevice *dev, const QVector<PurchaseLine> &lines, const QString &orderNumber)
{
    if (lines.isEmpty()) return;
    QPainter p(dev);
    if (!p.isActive()) return;

    const double dpi = dev->logicalDpiX();
    auto mm = [dpi](double v) { return int(v * dpi / 25.4); };
    const int W = dev->width(), H = dev->height();
    const int rowH = mm(7), headH = mm(8), barH = mm(8), pad = mm(1.5), footerH = mm(10);

    struct Col { QString title; double weight; Qt::Alignment align; };
    const QVector<Col> cols = {
        {"Réf.", 11, Qt::AlignLeft}, {"Désignation", 31, Qt::AlignLeft}, {"Quantité", 11, Qt::AlignRight},
        {"Unité", 9, Qt::AlignLeft}, {"Prix unit. (DT)", 14, Qt::AlignRight}, {"Total (DT)", 14, Qt::AlignRight}};
    double totalW = 0;
    for (const Col &c : cols) totalW += c.weight;
    QVector<int> widths;
    int used = 0;
    for (const Col &c : cols) { widths << int(c.weight / totalW * W); used += widths.last(); }
    widths.last() += W - used;   // la dernière colonne absorbe l'arrondi

    // regroupement par fournisseur (ordre alphabétique)
    QMap<QString, QVector<PurchaseLine>> bySupplier;
    for (const PurchaseLine &ln : lines) bySupplier[ln.material.fournisseur].push_back(ln);

    int page = 1, y = 0;
    auto drawFooter = [&]() {
        p.setFont(QFont("Arial", 8));
        p.setPen(QColor("#555555"));
        p.drawText(QRect(0, H - footerH, W, footerH), Qt::AlignLeft | Qt::AlignVCenter, "Bon d'achat " + orderNumber);
        p.drawText(QRect(0, H - footerH, W, footerH), Qt::AlignRight | Qt::AlignVCenter, QString("Page %1").arg(page));
    };
    auto newPage = [&]() {
        drawFooter();
        dev->newPage();
        ++page;
        y = 0;
    };
    auto drawSupplierBar = [&](const QString &name, bool cont) {
        p.fillRect(QRect(0, y, W, barH), QColor("#8B1E2D"));
        p.setPen(Qt::white);
        p.setFont(QFont("Arial", 9, QFont::Bold));
        p.drawText(QRect(pad, y, W - 2 * pad, barH), Qt::AlignVCenter,
                   "Fournisseur : " + name + (cont ? "  (suite)" : QString()));
        y += barH;
    };
    auto drawColHeader = [&]() {
        int x = 0;
        p.setFont(QFont("Arial", 8, QFont::Bold));
        for (int i = 0; i < cols.size(); ++i) {
            p.fillRect(QRect(x, y, widths[i], headH), QColor("#1F3A4D"));
            p.setPen(Qt::white);
            p.drawText(QRect(x + pad, y, widths[i] - 2 * pad, headH), Qt::AlignVCenter | cols[i].align, cols[i].title);
            x += widths[i];
        }
        y += headH;
    };

    // --- logo de l'atelier (en haut à droite)
    const QPixmap logo(":/matieres/images/logo_atelier.png");
    int logoBottom = 0, textW = W;   // textW : largeur disponible pour le texte à gauche du logo
    if (!logo.isNull()) {
        const int lh = mm(24), lw = lh * logo.width() / logo.height();
        p.drawPixmap(QRect(W - lw, 0, lw, lh), logo);
        logoBottom = lh;
        textW = W - lw - mm(5);
    }

    // --- en-tête du document
    p.setPen(QColor("#1F3A4D"));
    p.setFont(QFont("Arial", 20, QFont::Bold));
    p.drawText(QRect(0, y, textW, mm(10)), Qt::AlignVCenter, "BON D'ACHAT");
    y += mm(11);
    p.setFont(QFont("Arial", 10));
    p.setPen(QColor("#333333"));
    p.drawText(QRect(0, y, textW, mm(6)), Qt::AlignVCenter, "N° " + orderNumber + "    —    Date : " + Stock::fmtDate(QDate::currentDate()));
    y += mm(6);
    p.drawText(QRect(0, y, textW, mm(12)), Qt::AlignTop | Qt::TextWordWrap,
               QString("Matières premières en rupture ou sous le seuil d'alerte — %1 ligne(s), %2 fournisseur(s)")
                   .arg(lines.size()).arg(bySupplier.size()));
    y = std::max(y + mm(14), logoBottom + mm(6));

    // --- une section par fournisseur
    double grand = 0;
    for (auto sit = bySupplier.cbegin(); sit != bySupplier.cend(); ++sit) {
        const QString &supplier = sit.key();
        const QVector<PurchaseLine> &rows = sit.value();
        if (y + barH + headH + 2 * rowH > H - footerH) newPage();
        drawSupplierBar(supplier, false);
        drawColHeader();

        double sub = 0;
        int index = 0;
        for (const PurchaseLine &ln : rows) {
            if (y + rowH > H - footerH - rowH) {
                newPage();
                drawSupplierBar(supplier, true);
                drawColHeader();
            }
            const Material &m = ln.material;
            const double lineTotal = ln.qty * m.prix;
            sub += lineTotal;
            const QStringList cells = {m.id, m.nom, Stock::fmtNum(ln.qty), m.unite, Stock::fmtMoney(m.prix), Stock::fmtMoney(lineTotal)};
            if (index % 2) p.fillRect(QRect(0, y, W, rowH), QColor("#F5F1E8"));
            int x = 0;
            for (int i = 0; i < cols.size(); ++i) {
                p.setFont(QFont("Arial", 8, i == 2 ? QFont::Bold : QFont::Normal));
                p.setPen(QColor("#2B2B2B"));
                const QRect r(x + pad, y, widths[i] - 2 * pad, rowH);
                p.drawText(r, Qt::AlignVCenter | cols[i].align, p.fontMetrics().elidedText(cells[i], Qt::ElideRight, r.width()));
                x += widths[i];
            }
            p.setPen(QColor("#D9CFB5"));
            p.drawLine(0, y + rowH, W, y + rowH);
            y += rowH;
            ++index;
        }
        grand += sub;
        y += mm(1.5);
        p.setPen(QColor("#2B2B2B"));
        p.setFont(QFont("Arial", 9, QFont::Bold));
        p.drawText(QRect(0, y, W, mm(7)), Qt::AlignRight | Qt::AlignVCenter,
                   QString("Total %1 : %2 DT").arg(supplier, Stock::fmtMoney(sub)));
        y += mm(11);
    }

    // --- total général + signatures
    if (y + mm(48) > H - footerH) newPage();
    p.setPen(QPen(QColor("#1F3A4D"), 3));
    p.drawLine(0, y, W, y);
    y += mm(2);
    p.setPen(QColor("#1F3A4D"));
    p.setFont(QFont("Arial", 12, QFont::Bold));
    p.drawText(QRect(0, y, W, mm(9)), Qt::AlignRight | Qt::AlignVCenter, "TOTAL GÉNÉRAL : " + Stock::fmtMoney(grand) + " DT");
    y += mm(18);
    const int boxW = (W - mm(10)) / 2, boxH = mm(24);
    p.setPen(QPen(QColor("#9aa5ad"), 2));
    p.setFont(QFont("Arial", 9));
    const QStringList sigs = {"Demandé par (date et signature)", "Approuvé par (date et signature)"};
    for (int i = 0; i < 2; ++i) {
        const QRect box(i * (boxW + mm(10)), y, boxW, boxH);
        p.drawRect(box);
        p.drawText(box.adjusted(pad, pad, -pad, -pad), Qt::AlignTop | Qt::AlignLeft, sigs[i]);
    }
    drawFooter();
    p.end();
}

}  // namespace PdfExporter

// ---- encadré sous la fiche : résumé du stock, alertes ou derniers mouvements
void MaterialsPage::refreshExtra()
{
    if (!extraL_) return;
    while (QLayoutItem *it = extraL_->takeAt(0)) {
        if (QWidget *w = it->widget()) { w->hide(); w->deleteLater(); }
        delete it;
    }
    auto title = [this](const QString &t) {
        auto *l = new QLabel(t);
        l->setStyleSheet("font-weight:700; font-size:14px; color:#1F3A4D; background:transparent;");
        extraL_->addWidget(l);
    };
    const QVector<Material> all = db_->materials();
    int rupture = 0, faible = 0, dispo = 0;
    double valeur = 0;
    QVector<Material> alertes;
    for (const Material &m : all) {
        const QString st = Stock::statusOf(m.quantite, m.seuil);
        valeur += m.quantite * m.prix;
        if (st == "Rupture") { ++rupture; alertes.append(m); }
        else if (st == "Stock faible") { ++faible; alertes.append(m); }
        else ++dispo;
    }
    auto kpi = [](const QString &val, const QString &lab, const QString &col) {
        auto *f = new QFrame;
        f->setStyleSheet("QFrame{background:#F5F1E8; border:1px solid #D8CFB8; border-radius:6px;}");
        auto *v = new QVBoxLayout(f);
        v->setContentsMargins(8, 4, 8, 4);
        v->setSpacing(0);
        auto *a = new QLabel(val);
        a->setStyleSheet("border:none; background:transparent; font-size:17px; font-weight:800; color:" + col + ";");
        auto *b = new QLabel(lab);
        b->setStyleSheet("border:none; background:transparent; font-size:11px; color:#5F707D;");
        v->addWidget(a);
        v->addWidget(b);
        return f;
    };
    auto alertRows = [&](int maxN) {
        for (int i = 0; i < std::min<int>(maxN, alertes.size()); ++i) {
            const Material &m = alertes[i];
            const QString st = Stock::statusOf(m.quantite, m.seuil);
            auto *l = new QLabel(QString("<span style='color:%1'>●</span> %2 <span style='color:#5F707D'>— %3 / %4 %5</span>")
                                     .arg(Stock::statusColor(st), m.nom.toHtmlEscaped(), Stock::fmtNum(m.quantite), Stock::fmtNum(m.seuil), m.unite));
            l->setTextFormat(Qt::RichText);
            l->setStyleSheet("background:transparent; font-size:12px;");
            l->setToolTip(m.nom);
            extraL_->addWidget(l);
        }
        if (alertes.isEmpty()) {
            auto *l = new QLabel("Aucune alerte de stock.");
            l->setStyleSheet("background:transparent; color:#5F707D; font-size:12px;");
            extraL_->addWidget(l);
        }
    };

    if (variant_ == "B") {                       // derniers mouvements
        title("Derniers mouvements");
        QVector<Movement> mv = db_->movements();
        std::sort(mv.begin(), mv.end(), [](const Movement &a, const Movement &b) {
            return a.date != b.date ? a.date > b.date : a.id > b.id; });
        for (int i = 0; i < std::min<int>(6, mv.size()); ++i) {
            const Movement &m = mv[i];
            const bool in = m.type.startsWith("Entr");
            auto *l = new QLabel(QString("<span style='color:%1'><b>%2</b></span> %3 <span style='color:#5F707D'>%4 %5<br>%6</span>")
                .arg(in ? "#1F3A4D" : "#8B1E2D", in ? "+" : "−", m.nom.toHtmlEscaped(), Stock::fmtNum(m.quantite), m.unite, Stock::fmtDate(m.date)));
            l->setTextFormat(Qt::RichText);
            l->setStyleSheet("background:transparent; font-size:12px;");
            extraL_->addWidget(l);
        }
        if (mv.isEmpty()) extraL_->addWidget(new QLabel("Aucun mouvement."));
    } else if (variant_ == "C") {                // répartition par statut
        title("Répartition du stock");
        auto *pie = new PieChart;
        QVector<BarItem> it;
        it.append({"Disponible", QString::number(dispo), "", double(dispo), QColor("#1F3A4D")});
        it.append({"Stock faible", QString::number(faible), "", double(faible), QColor("#B39B6A")});
        it.append({"Rupture", QString::number(rupture), "", double(rupture), QColor("#8B1E2D")});
        pie->setItems(it, QString::number(all.size()), "matières");
        extraL_->addWidget(pie, 1);
    } else {                                     // A : résumé + alertes
        title("Résumé du stock");
        auto *g = new QGridLayout;
        g->setSpacing(6);
        g->addWidget(kpi(QString::number(all.size()), "Matières", "#1F3A4D"), 0, 0);
        g->addWidget(kpi(Stock::fmtMoney(valeur) + " DT", "Valeur du stock", "#1F3A4D"), 0, 1);
        g->addWidget(kpi(QString::number(faible), "Stock faible", "#B39B6A"), 1, 0);
        g->addWidget(kpi(QString::number(rupture), "En rupture", "#8B1E2D"), 1, 1);
        extraL_->addLayout(g);
        title("À réapprovisionner");
        alertRows(4);
    }
    extraL_->addStretch();
}
