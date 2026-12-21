#include "modulearticles.h"
#include "cataloguepdf.h"
#include <QIcon>
#include <QListWidget>
#include <QPainter>
#include <QPlainTextEdit>
#include <QAbstractItemView>
#include "codeqr.h"
#include <QDesktopServices>
#include <QDir>
#include <QSettings>
#include <QStandardPaths>
#include <QFileInfo>
#include <QLocale>
#include <QMarginsF>
#include <QPageLayout>
#include <QStyle>
#include <QUrl>
#include <QBarCategoryAxis>
#include <QBarSeries>
#include <QBarSet>
#include <QChart>
#include <QChartView>
#include <QComboBox>
#include <QDateEdit>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPageSize>
#include <QPdfWriter>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QSortFilterProxyModel>
#include <QSqlQueryModel>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTableView>
#include <QTextDocument>
#include <QTimer>
#include <QValueAxis>
#include <QVBoxLayout>
#include <algorithm>
#include "../chartecartes.h"

// Qt 5 : les classes QChart, QBarSet... sont dans l'espace de noms QtCharts
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
QT_CHARTS_USE_NAMESPACE
#endif

namespace Art {

// Thème du module (feuille de style portée par ce widget : elle ne touche pas les autres modules)
static const char *kStyle = R"QSS(
/* Charte graphique commune a tous les modules (reference : module Employes) :
   Lato pour le texte, Playfair Display pour les titres, bleu #1F3A4D, bordeaux #8B1E2D, dore #B39B6A, creme #F5F1E8. */
QWidget#artRoot, QWidget#artPage, QWidget#artErreur { background: rgba(245, 241, 232, 0.34); }
QScrollArea#artScroll, QWidget#artScrollInner { background: transparent; }
* { font-family: "Lato", "Segoe UI", "Noto Sans", "DejaVu Sans", sans-serif; font-size: 10pt; color: #1F3A4D; }
QScrollArea { background: transparent; border: 0; }
QToolTip { background: #FFFDF9; color: #1F3A4D; border: 1px solid #B39B6A; }
QLabel#h1 { font-family: "Playfair Display", "Georgia", serif; font-size: 20pt; font-weight: bold; color: #1F3A4D; background: transparent; }
QLabel#panelTitle { font-family: "Playfair Display", "Georgia", serif; font-size: 14pt; font-weight: bold; color: #1F3A4D; }
QLabel#hint { color: #5F707D; font-size: 9pt; font-weight: bold; background: transparent; }
QLabel#fieldLabel { font-size: 9pt; font-weight: bold; color: #5F707D; }
QLabel#err { color: #C0392B; font-size: 9pt; }
QFrame#panel { background: #FFFDF9; border: 1px solid #EADFD0; border-radius: 14px; }
QFrame#panel QLabel { background: transparent; }
QFrame#carteTitre { background: #FFFDF9; border: 1px solid #EADFD0; border-radius: 14px; }
QFrame#carteTitre QLabel { background: transparent; }
QFrame#kpi { background: rgba(255, 253, 249, 0.92); border: 1px solid #1F3A4D; border-radius: 8px; }
QLabel#kpiHead { background: #1F3A4D; color: white; padding: 5px 8px; font-weight: bold; border-top-left-radius: 7px; border-top-right-radius: 7px; }
QLabel#kpiValue { font-size: 15pt; font-weight: bold; padding: 6px 8px 6px 8px; background: transparent; }
QLabel#resultat { background: #FFFDF9; border: 1px solid #EADFD0; border-radius: 14px; padding: 12px; }
QPushButton { background: #1F3A4D; color: white; border: 0; border-radius: 7px; padding: 7px 16px; min-height: 18px; font-weight: bold; font-size: 10pt; }
QPushButton:hover { background: #2B4F68; }
QPushButton:pressed { background: #162B3A; }
QPushButton[variant="red"] { background: #8B1E2D; }
QPushButton[variant="red"]:hover { background: #711824; }
QPushButton[variant="danger"] { background: white; color: #8B1E2D; border: 1px solid #8B1E2D; }
QPushButton[variant="danger"]:hover { background: #FBEEEF; }
QPushButton[variant="light"] { background: white; color: #1F3A4D; border: 1px solid #1F3A4D; }
QPushButton[variant="light"]:hover { background: #EEF1F4; }
QPushButton:disabled, QPushButton[variant]:disabled { background: #E6DFCC; color: #8A8375; border: 0; }
QLineEdit, QComboBox, QDateEdit { background: white; border: 1px solid #CDBF9F; border-radius: 7px; padding: 6px 10px; min-height: 18px; font-size: 10pt;
    selection-background-color: #1F3A4D; selection-color: white; }
QLineEdit:focus, QComboBox:focus, QDateEdit:focus { border: 1px solid #B39B6A; }
QLineEdit[invalid="true"], QComboBox[invalid="true"], QDateEdit[invalid="true"] { border: 1.5px solid #C0392B; background: #FFF3F1; }
QComboBox QAbstractItemView { background: white; selection-background-color: #F4DFE2; selection-color: #1F3A4D; }
QComboBox::drop-down, QDateEdit::drop-down { border: 0; width: 20px; subcontrol-origin: padding; subcontrol-position: center right; }
QTableView { font-size: 10pt; color: #1F2933; background: white; border: 1px solid #DCCFB0; border-radius: 6px; gridline-color: #ECE4D0;
    alternate-background-color: #FBF8F1; selection-background-color: #F4DFE2; selection-color: #1F3A4D; }
QTableView::item { padding: 3px 5px; border-bottom: 1px solid #ECE4D0; }
QTableView::item:hover { background: #FBEEEF; }
QHeaderView { background: #1F3A4D; }
QHeaderView::section { font-size: 10pt; background: #1F3A4D; color: white; padding: 6px 6px; border: 0;
    border-right: 1px solid #3A5568; font-weight: bold; }
QTableCornerButton::section { background: #1F3A4D; border: 0; }
QScrollBar:vertical { background: rgba(236, 228, 208, 0.7); width: 10px; margin: 0; border-radius: 5px; }
QScrollBar::handle:vertical { background: #C9BFA8; min-height: 24px; border-radius: 5px; margin: 2px; }
QScrollBar:horizontal { background: rgba(236, 228, 208, 0.7); height: 10px; margin: 0; border-radius: 5px; }
QScrollBar::handle:horizontal { background: #C9BFA8; min-width: 24px; border-radius: 5px; margin: 2px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QLabel#toast { color: white; padding: 9px 14px; border-radius: 8px; font-weight: bold; }
QLabel#toast[type="ok"] { background: #2E7D32; }
QLabel#toast[type="err"] { background: #C0392B; }
QLabel#toast[type="warn"] { background: #B86E00; }
QLabel#toast[type="info"] { background: #1F3A4D; }
QListWidget { background: white; border: 1px solid #DCCFB0; border-radius: 6px; outline: 0; }
QListWidget::item { padding: 4px 6px; border-bottom: 1px solid #ECE4D0; }
QListWidget::item:hover { background: #FBEEEF; }
QListWidget::item:selected { background: #F4DFE2; color: #1F3A4D; }
QPlainTextEdit { background: white; border: 1px solid #CDBF9F; border-radius: 7px; padding: 6px 10px;
    selection-background-color: #1F3A4D; selection-color: white; }
QPlainTextEdit:focus { border: 1px solid #B39B6A; }
QPlainTextEdit:disabled { background: #F6EDE4; }
QFrame#panel QLabel#photoCadre { background: #F6EDE4; border: 1px dashed #CDBF9F; border-radius: 6px; color: #5F707D; }
QMessageBox, QDialog { background: #F5F1E8; }
QMessageBox QLabel, QDialog QLabel { background: transparent; }
QTabWidget#sections::pane { border: 0; background: transparent; }
QTabBar { background: #FFFDF9; border-radius: 14px; }
QTabBar::tab { background: transparent; color: #1F3A4D; padding: 8px 16px; margin-right: 2px; border: 0;
               border-bottom: 3px solid transparent; font-weight: bold; }
QTabBar::tab:hover { background: rgba(236, 228, 208, 0.85); }
QTabBar::tab:selected { color: #8B1E2D; border-bottom: 3px solid #8B1E2D; }
)QSS";

static QPushButton *bouton(const QString &texte, const char *variante = nullptr)
{
    auto *b = new QPushButton(texte);
    b->setCursor(Qt::PointingHandCursor);
    if (variante) b->setProperty("variant", variante);
    return b;
}

static void marquer(QWidget *w, bool invalide)
{
    w->setProperty("invalid", invalide);
    w->style()->unpolish(w);
    w->style()->polish(w);
}

static QString formatPrix(double v) { return QLocale(QLocale::French).toString(v, 'f', 3) + " DT"; }

ModuleArticles::ModuleArticles(QWidget *parent) : QWidget(parent)
{
    setObjectName("artRoot");
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet(QString::fromUtf8(kStyle));
    setMinimumSize(640, 420);
    construire();
}

void ModuleArticles::construire()
{
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);
    stack_ = new QStackedWidget;
    lay->addWidget(stack_);

    // page d'erreur : table ARTICLE absente ou colonnes différentes
    erreurPage_ = new QWidget;
    erreurPage_->setObjectName("artErreur");
    erreurPage_->setAttribute(Qt::WA_StyledBackground, true);
    auto *el = new QVBoxLayout(erreurPage_);
    el->setContentsMargins(40, 40, 40, 40);
    el->addStretch();
    auto *titre = new QLabel("Articles : base de données inaccessible");
    titre->setObjectName("h1");
    erreurTexte_ = new QLabel;
    erreurTexte_->setWordWrap(true);
    erreurTexte_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *retry = bouton("Réessayer", "red");
    el->addWidget(titre);
    el->addWidget(erreurTexte_);
    el->addWidget(retry, 0, Qt::AlignLeft);
    el->addStretch();
    connect(retry, &QPushButton::clicked, this, [this] { charger(); });
    stack_->addWidget(erreurPage_);

    // message flottant (coin inférieur droit)
    toast_ = new QLabel(this);
    toast_->setObjectName("toast");
    toast_->setWordWrap(true);
    toast_->hide();
    toastTimer_ = new QTimer(this);
    toastTimer_->setSingleShot(true);
    connect(toastTimer_, &QTimer::timeout, toast_, &QLabel::hide);
}

bool ModuleArticles::charger()
{
    Article::relireContraintes();     // listes (état, statut, catégorie) = valeurs acceptées par les CHECK de la table
    QString err;
    if (!Article::tableAccessible(&err)) {
        erreurTexte_->setText("La table ARTICLE n'est pas accessible dans Oracle.\n\n" + err +
                              "\n\nVérifiez que le script de la base (v5) a été exécuté, puis cliquez sur « Réessayer ».");
        stack_->setCurrentWidget(erreurPage_);
        return false;
    }
    if (!construit_) {
        auto *page = new QWidget;
        page->setObjectName("artPage");
        page->setAttribute(Qt::WA_StyledBackground, true);
        auto *pl = new QVBoxLayout(page);
        pl->setContentsMargins(20, 14, 20, 12);
        pl->setSpacing(6);
        auto *h1 = new QLabel("Gestion des articles");
        h1->setObjectName("h1");
        auto *sous = new QLabel("Catalogue de l'atelier : fiches, statistiques, estimation du prix, certificats d'authenticité et catalogue illustré en PDF");
        sous->setObjectName("hint");
        auto *carteTitre = new QFrame;      // titre + sous-titre dans une carte crème, comme les autres modules
        carteTitre->setObjectName("carteTitre");
        auto *ct = new QVBoxLayout(carteTitre);
        ct->setContentsMargins(18, 8, 18, 8);
        ct->setSpacing(0);
        ct->addWidget(h1);
        ct->addWidget(sous);
        pl->addWidget(carteTitre, 0, Qt::AlignLeft);
        tabs_ = new QTabWidget;
        tabs_->setObjectName("sections");
        tabs_->setDocumentMode(true);
        tabs_->addTab(construireCatalogue(), "Catalogue");
        tabs_->addTab(construireStatistiques(), "Statistiques");
        tabs_->addTab(construireEstimation(), "Estimation et certificat");
        tabs_->addTab(construireCatalogueIllustre(), "Catalogue illustré (PDF)");
        pl->addWidget(tabs_, 1);
        stack_->addWidget(page);
        construit_ = true;
    }
    stack_->setCurrentIndex(1);
    recharger();
    return true;
}

void ModuleArticles::rafraichir()
{
    if (!construit_) { charger(); return; }
    QString err;
    if (!Article::tableAccessible(&err)) { charger(); return; }
    stack_->setCurrentIndex(1);
    recharger(idCourant_);
}

// ----------------------------------------------------------------------------------------------------------
// Catalogue
// ----------------------------------------------------------------------------------------------------------

QWidget *ModuleArticles::construireCatalogue()
{
    auto *w = new QWidget;
    auto *root = new QHBoxLayout(w);
    root->setContentsMargins(0, 8, 0, 0);
    root->setSpacing(14);

    // ----- colonne gauche : recherche, tri, boutons, tableau -----
    auto *gauche = new QVBoxLayout;
    gauche->setSpacing(8);
    auto *barre = new QHBoxLayout;
    recherche_ = new QLineEdit;
    recherche_->setPlaceholderText("Rechercher par nom, maison, catégorie...");
    recherche_->setClearButtonEnabled(true);
    tri_ = new QComboBox;
    tri_->addItems({"Trier par : Ordre d'ajout", "Trier par : Nom (A → Z)", "Trier par : Maison", "Trier par : Décennie",
                    "Trier par : Prix croissant", "Trier par : Prix décroissant"});
    barre->addWidget(recherche_, 1);
    barre->addWidget(tri_);
    // barre d'outils : carte crème (recherche, tri, boutons)
    auto *carteBarre = new QFrame;
    carteBarre->setObjectName("panel");
    auto *cbl = new QVBoxLayout(carteBarre);
    cbl->setContentsMargins(12, 10, 12, 10);
    cbl->setSpacing(8);
    cbl->addLayout(barre);
    gauche->addWidget(carteBarre);

    auto *actions = new QHBoxLayout;
    auto *btnAjouter = bouton("+ Ajouter", "red");
    btnModifier_ = bouton("Modifier");
    btnSupprimer_ = bouton("Supprimer", "danger");
    compte_ = new QLabel;
    compte_->setObjectName("hint");
    actions->addWidget(btnAjouter);
    actions->addWidget(btnModifier_);
    actions->addWidget(btnSupprimer_);
    actions->addStretch();
    actions->addWidget(compte_);
    cbl->addLayout(actions);

    table_ = new QTableView;
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setAlternatingRowColors(true);
    table_->setSortingEnabled(false);
    table_->verticalHeader()->hide();
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table_->setWordWrap(false);
    proxy_ = new QSortFilterProxyModel(this);
    proxy_->setFilterCaseSensitivity(Qt::CaseInsensitive);
    proxy_->setFilterKeyColumn(-1);
    proxy_->setSortCaseSensitivity(Qt::CaseInsensitive);
    table_->setModel(proxy_);
    // tableau : carte crème avec « titre + filet » (comme le module Employés)
    auto *carteTable = new QFrame;
    carteTable->setObjectName("panel");
    auto *ctl = new QVBoxLayout(carteTable);
    ctl->setContentsMargins(20, 16, 20, 14);
    ctl->setSpacing(10);
    auto *titreTable = new QLabel("Catalogue des articles");
    titreTable->setObjectName("panelTitle");
    ctl->addLayout(Charte::enteteCarte(titreTable, false));
    ctl->addWidget(table_, 1);
    auto *astuce = new QLabel("Cliquez sur une ligne pour ouvrir la fiche de l'article.");
    astuce->setObjectName("hint");
    ctl->addWidget(astuce);
    gauche->addWidget(carteTable, 1);
    root->addLayout(gauche, 3);

    // ----- colonne droite : fiche article (formulaire avec contrôle de saisie en direct) -----
    auto *panel = new QFrame;
    panel->setObjectName("panel");
    panel->setMinimumWidth(360);
    panel->setMaximumWidth(430);
    auto *pv = new QVBoxLayout(panel);
    pv->setContentsMargins(0, 0, 0, 0);
    auto *scroll = new QScrollArea;
    scroll->setObjectName("artScroll");
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *inner = new QWidget;
    inner->setObjectName("artScrollInner");
    auto *grid = new QGridLayout(inner);
    grid->setContentsMargins(20, 16, 20, 18);
    grid->setHorizontalSpacing(12);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);
    grid->setVerticalSpacing(2);
    ficheTitre_ = new QLabel("Fiche article");
    ficheTitre_->setObjectName("panelTitle");
    grid->addLayout(Charte::enteteCarte(ficheTitre_, false), 0, 0, 1, 2);

    auto champ = [&](int ligne, int col, int span, const QString &cle, const QString &libelle, QWidget *editeur) {
        auto *cell = new QWidget;
        cell->setAttribute(Qt::WA_StyledBackground, false);
        auto *cv = new QVBoxLayout(cell);
        cv->setContentsMargins(0, 4, 0, 0);
        cv->setSpacing(2);
        auto *l = new QLabel(libelle);
        l->setObjectName("fieldLabel");
        auto *e = new QLabel;
        e->setObjectName("err");
        e->setWordWrap(true);
        e->setMinimumHeight(14);
        erreurs_[cle] = e;
        cv->addWidget(l);
        cv->addWidget(editeur);
        cv->addWidget(e);
        grid->addWidget(cell, ligne, col, 1, span);
    };
    nom_ = new QLineEdit;       nom_->setMaxLength(80);
    maison_ = new QComboBox;    // liste deroulante des grandes maisons (remplie dans remplirListes)
    decennie_ = new QComboBox;
    categorie_ = new QComboBox; categorie_->setEditable(true); categorie_->lineEdit()->setMaxLength(40);
    etat_ = new QComboBox;
    statut_ = new QComboBox;
    prix_ = new QLineEdit;
    prix_->setPlaceholderText("ex. 4500,500");
    prix_->setValidator(new QRegularExpressionValidator(QRegularExpression(R"(^\d{0,7}([.,]\d{0,3})?$)"), prix_));
    date_ = new QDateEdit(QDate::currentDate());
    date_->setDisplayFormat("dd/MM/yyyy");
    date_->setMaximumDate(QDate::currentDate());
    // date d'entree automatique : affichee seulement, l'utilisateur ne peut pas la changer
    date_->setReadOnly(true);
    date_->setCalendarPopup(false);
    date_->setButtonSymbols(QAbstractSpinBox::NoButtons);
    date_->setFocusPolicy(Qt::NoFocus);
    date_->setToolTip("Date d'entree remplie automatiquement");
    service_ = new QComboBox;
    origine_ = new QLineEdit;   origine_->setMaxLength(100);
    origine_->setPlaceholderText("Provenance et historique");
    for (QComboBox *cb : {maison_, decennie_, categorie_, etat_, statut_, service_}) {   // colonnes de même largeur
        cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        cb->setMinimumContentsLength(6);
    }
    champ(1, 0, 2, "nom", "Nom de l'article *", nom_);
    champ(2, 0, 2, "maison", "Maison de couture *", maison_);
    champ(3, 0, 1, "decennie", "Décennie *", decennie_);
    champ(3, 1, 1, "categorie", "Catégorie *", categorie_);
    champ(4, 0, 1, "etat", "État *", etat_);
    champ(4, 1, 1, "statut", "Statut *", statut_);
    champ(5, 0, 1, "prix", "Prix (DT) *", prix_);
    champ(5, 1, 1, "date", "Date d'entrée (automatique)", date_);
    champ(6, 0, 2, "service", "Service associé *", service_);
    champ(7, 0, 2, "origine", "Origine *", origine_);
    auto *boutons = new QHBoxLayout;
    btnEnregistrer_ = bouton("Enregistrer", "red");
    auto *btnAnnuler = bouton("Annuler", "light");
    boutons->addWidget(btnEnregistrer_, 1);
    boutons->addWidget(btnAnnuler, 1);
    grid->addLayout(boutons, 8, 0, 1, 2);
    grid->setRowStretch(9, 1);
    scroll->setWidget(inner);
    pv->addWidget(scroll);
    root->addWidget(panel, 2);

    // ----- connexions -----
    connect(btnAjouter, &QPushButton::clicked, this, &ModuleArticles::onAjouter);
    connect(btnModifier_, &QPushButton::clicked, this, &ModuleArticles::onModifier);
    connect(btnSupprimer_, &QPushButton::clicked, this, &ModuleArticles::onSupprimer);
    connect(btnEnregistrer_, &QPushButton::clicked, this, &ModuleArticles::onEnregistrer);
    connect(btnAnnuler, &QPushButton::clicked, this, &ModuleArticles::onAnnuler);
    connect(recherche_, &QLineEdit::textChanged, this, &ModuleArticles::onRecherche);
    connect(tri_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ModuleArticles::onTri);
    connect(table_->selectionModel(), &QItemSelectionModel::currentRowChanged, this, [this] { onLigneChoisie(); });
    connect(nom_, &QLineEdit::textEdited, this, [this] { validerChamp("nom", true); });
    connect(maison_, QOverload<int>::of(&QComboBox::activated), this, [this] { validerChamp("maison", true); });
    connect(categorie_, &QComboBox::editTextChanged, this, [this] { if (categorie_->lineEdit() && (categorie_->hasFocus() || categorie_->lineEdit()->hasFocus())) validerChamp("categorie", true); });
    connect(categorie_, QOverload<int>::of(&QComboBox::activated), this, [this] { validerChamp("categorie", true); });
    connect(decennie_, QOverload<int>::of(&QComboBox::activated), this, [this] { validerChamp("decennie", true); });
    connect(etat_, QOverload<int>::of(&QComboBox::activated), this, [this] { validerChamp("etat", true); });
    connect(statut_, QOverload<int>::of(&QComboBox::activated), this, [this] { validerChamp("statut", true); });
    connect(service_, QOverload<int>::of(&QComboBox::activated), this, [this] { validerChamp("service", true); });
    connect(prix_, &QLineEdit::textEdited, this, [this] { validerChamp("prix", true); });
    connect(origine_, &QLineEdit::textEdited, this, [this] { validerChamp("origine", true); });
    connect(date_, &QDateEdit::dateChanged, this, [this] { validerChamp("date", true); });
    return w;
}

void ModuleArticles::remplirListes()
{
    auto garder = [](QComboBox *cb) { return cb->currentText(); };
    // listes éditables : valeurs proposées + celles déjà utilisées dans la table
    QStringList maisons = Article::maisons(), cats = Article::categories();
    for (const Article &a : cache_) {
        if (!maisons.contains(a.getMaison(), Qt::CaseInsensitive)) maisons << a.getMaison();
        if (!Article::categoriesFermees() && !cats.contains(a.getCategorie(), Qt::CaseInsensitive)) cats << a.getCategorie();
    }
    maisons.sort(Qt::CaseInsensitive);
    cats.sort(Qt::CaseInsensitive);
    categorie_->setEditable(!Article::categoriesFermees());   // liste imposée par un CHECK : pas de saisie libre
    const QString m = maison_->currentData().toString(), c = garder(categorie_);
    maison_->blockSignals(true);
    maison_->clear();
    maison_->addItem("— Choisir —", "");
    for (const QString &x : maisons) maison_->addItem(x, x);
    maison_->setCurrentIndex(std::max(0, maison_->findData(m)));
    maison_->blockSignals(false);
    categorie_->blockSignals(true); categorie_->clear(); categorie_->addItems(cats); categorie_->setCurrentIndex(-1);
    if (categorie_->isEditable()) categorie_->setEditText(c); else categorie_->setCurrentIndex(categorie_->findText(c));
    categorie_->blockSignals(false);

    auto remplirSimple = [](QComboBox *cb, const QString &vide, const QStringList &items) {
        const QString cur = cb->currentData().toString();
        cb->blockSignals(true);
        cb->clear();
        cb->addItem(vide, "");
        for (const QString &i : items) cb->addItem(i, i);
        const int idx = cb->findData(cur);
        cb->setCurrentIndex(idx < 0 ? 0 : idx);
        cb->blockSignals(false);
    };
    remplirSimple(etat_, "— Choisir —", Article::etats());
    remplirSimple(statut_, "— Choisir —", Article::statuts());

    const QString dc = decennie_->currentData().toString();
    decennie_->blockSignals(true);
    decennie_->clear();
    decennie_->addItem("— Choisir —", "");
    for (int d : Article::decennies()) decennie_->addItem(QString::number(d), QString::number(d));
    decennie_->setCurrentIndex(std::max(0, decennie_->findData(dc)));
    decennie_->blockSignals(false);

    const int sv = service_->currentData().toInt();
    service_->blockSignals(true);
    service_->clear();
    service_->addItem("— Choisir —", 0);
    QString errSrv;
    for (int id : Article::services(&errSrv)) service_->addItem(QString("Service n° %1").arg(id), id);
    service_->setCurrentIndex(std::max(0, service_->findData(sv)));
    service_->blockSignals(false);
    service_->setToolTip(service_->count() <= 1 ? "Aucun service dans la base : créez d'abord un service (module Services)." : QString());
}

void ModuleArticles::recharger(int idASelectionner)
{
    QString err;
    cache_ = Article::tous(&err);
    Article modele;
    QSqlQueryModel *nouveau = modele.afficher();
    proxy_->setSourceModel(nouveau);
    delete model_;
    model_ = nouveau;
    model_->setParent(this);
    // colonnes visibles : ID, Nom, Maison, Décennie, État, Prix, Catégorie, Statut (Origine, Service et Date restent dans la fiche)
    // colonne 0 (ID) cachee : l'ID reste utilise en interne pour modifier / supprimer
    for (int c : {0, 7, 9, 10}) table_->setColumnHidden(c, true);
    onTri(tri_->currentIndex());
    remplirListes();
    compte_->setText(QString("%1 article(s)").arg(cache_.size()));
    mettreAJourStatistiques();

    // liste de l'onglet Estimation
    estArticle_->blockSignals(true);
    estArticle_->clear();
    estArticle_->addItem("— Choisir un article —", 0);
    for (const Article &a : cache_)
        estArticle_->addItem(QString("%1 — %2 (%3)").arg(a.getId()).arg(a.getNom(), a.getMaison()), a.getId());
    estArticle_->blockSignals(false);

    if (idASelectionner > 0 && trouver(idASelectionner)) {
        for (int r = 0; r < proxy_->rowCount(); ++r)
            if (proxy_->index(r, 0).data().toInt() == idASelectionner) { table_->selectRow(r); break; }
        if (const Article *a = trouver(idASelectionner)) remplirFiche(*a);   // fiche toujours à jour apres une relecture
        const int ie = estArticle_->findData(idASelectionner);
        if (ie > 0) estArticle_->setCurrentIndex(ie);
    } else {
        viderFiche();
    }
    remplirCatalogueIllustre();
}

const Article *ModuleArticles::trouver(int id) const
{
    for (const Article &a : cache_) if (a.getId() == id) return &a;
    return nullptr;
}

void ModuleArticles::onTri(int index)
{
    static const int colonnes[] = {0, 1, 2, 3, 5, 5};
    static const Qt::SortOrder ordres[] = {Qt::AscendingOrder, Qt::AscendingOrder, Qt::AscendingOrder, Qt::AscendingOrder,
                                           Qt::AscendingOrder, Qt::DescendingOrder};
    if (index < 0 || index > 5) return;
    proxy_->sort(colonnes[index], ordres[index]);
}

void ModuleArticles::onRecherche(const QString &texte)
{
    proxy_->setFilterFixedString(texte.trimmed());
    compte_->setText(QString("%1 article(s) affiché(s) sur %2").arg(proxy_->rowCount()).arg(cache_.size()));
}

// ----------------------------------------------------------------------------------------------------------
// Fiche : remplissage, lecture, contrôle en direct
// ----------------------------------------------------------------------------------------------------------

void ModuleArticles::viderFiche()
{
    idCourant_ = 0;
    touches_.clear();
    ficheTitre_->setText("Nouvel article");
    nom_->clear();
    prix_->clear();
    origine_->clear();
    maison_->setCurrentIndex(0);
    categorie_->setCurrentIndex(-1); if (categorie_->isEditable()) categorie_->setEditText(QString());
    decennie_->setCurrentIndex(0);
    etat_->setCurrentIndex(0);
    statut_->setCurrentIndex(0);
    service_->setCurrentIndex(0);
    date_->setDate(QDate::currentDate());
    for (auto it = erreurs_.begin(); it != erreurs_.end(); ++it) it.value()->clear();
    for (QWidget *w : QList<QWidget *>{nom_, prix_, origine_, maison_, categorie_, decennie_, etat_, statut_, service_, date_}) marquer(w, false);
    table_->clearSelection();
    table_->setCurrentIndex(QModelIndex());   // sinon un clic sur la meme ligne ne rouvrirait pas la fiche
    btnEnregistrer_->setText("Enregistrer");
}

void ModuleArticles::remplirFiche(const Article &a)
{
    idCourant_ = a.getId();
    touches_.clear();
    ficheTitre_->setText("Fiche : " + a.getNom());
    nom_->setText(a.getNom());
    int im = maison_->findText(a.getMaison(), Qt::MatchFixedString);   // insensible a la casse
    if (im < 0) { maison_->addItem(a.getMaison(), a.getMaison()); im = maison_->count() - 1; }
    maison_->setCurrentIndex(im);
    if (categorie_->isEditable()) categorie_->setEditText(a.getCategorie());
    else categorie_->setCurrentIndex(categorie_->findText(a.getCategorie()));
    decennie_->setCurrentIndex(std::max(0, decennie_->findData(QString::number(a.getDecennie()))));
    etat_->setCurrentIndex(std::max(0, etat_->findData(a.getEtat())));
    statut_->setCurrentIndex(std::max(0, statut_->findData(a.getStatut())));
    service_->setCurrentIndex(std::max(0, service_->findData(a.getIdService())));
    prix_->setText(QString::number(a.getPrix(), 'f', 3).replace('.', ','));
    date_->setDate(a.getDate().isValid() ? a.getDate() : QDate::currentDate());
    origine_->setText(a.getOrigine());
    for (auto it = erreurs_.begin(); it != erreurs_.end(); ++it) it.value()->clear();
    for (QWidget *w : QList<QWidget *>{nom_, prix_, origine_, maison_, categorie_, decennie_, etat_, statut_, service_, date_}) marquer(w, false);
    btnEnregistrer_->setText("Enregistrer les modifications");
}

Article::Saisie ModuleArticles::lireSaisie() const
{
    Article::Saisie s;
    s.nom = nom_->text();
    s.maison = maison_->currentData().toString();
    s.decennie = decennie_->currentData().toString();
    s.etat = etat_->currentData().toString();
    s.prix = prix_->text();
    s.categorie = categorie_->currentText();
    s.origine = origine_->text();
    s.statut = statut_->currentData().toString();
    s.idService = service_->currentData().toInt();
    s.date = date_->date();
    return s;
}

void ModuleArticles::validerChamp(const QString &cle, bool force)
{
    if (force) touches_.insert(cle);
    QWidget *w = nullptr;
    if (cle == "nom") w = nom_; else if (cle == "maison") w = maison_; else if (cle == "decennie") w = decennie_;
    else if (cle == "etat") w = etat_; else if (cle == "prix") w = prix_; else if (cle == "categorie") w = categorie_;
    else if (cle == "origine") w = origine_; else if (cle == "statut") w = statut_; else if (cle == "service") w = service_;
    else if (cle == "date") w = date_;
    if (!w || !touches_.contains(cle)) return;
    const QString msg = Article::verifierChamp(cle, lireSaisie());
    erreurs_[cle]->setText(msg);
    marquer(w, !msg.isEmpty());
}

bool ModuleArticles::validerTout()
{
    for (const char *c : {"nom", "maison", "decennie", "categorie", "etat", "statut", "prix", "date", "service", "origine"})
        validerChamp(c, true);
    const Article::Saisie s = lireSaisie();
    return Article::verifier(s).isEmpty();
}

void ModuleArticles::onLigneChoisie()
{
    const QModelIndex cur = table_->currentIndex();
    if (!cur.isValid()) return;
    const int id = proxy_->index(cur.row(), 0).data().toInt();
    if (const Article *a = trouver(id)) {
        remplirFiche(*a);
        const int ie = estArticle_->findData(id);
        if (ie > 0) estArticle_->setCurrentIndex(ie);
    }
}

// ----------------------------------------------------------------------------------------------------------
// Actions CRUD (la page n'exécute aucune requête : tout passe par la classe Article)
// ----------------------------------------------------------------------------------------------------------

void ModuleArticles::onAjouter()
{
    viderFiche();
    tabs_->setCurrentIndex(0);
    nom_->setFocus();
}

void ModuleArticles::onModifier()
{
    if (idCourant_ <= 0) {
        montrerToast("Sélectionnez d'abord un article dans le tableau.", "warn");
        return;
    }
    nom_->setFocus();
    nom_->selectAll();
}

void ModuleArticles::onEnregistrer()
{
    if (!validerTout()) {
        montrerToast("Corrigez les champs en rouge avant d'enregistrer.", "warn");
        return;
    }
    Article a;
    a.setId(idCourant_);
    Article::verifier(lireSaisie(), &a);
    a.setId(idCourant_);
    const bool ajout = idCourant_ <= 0;
    if (!(ajout ? a.ajouter() : a.modifier())) {
        montrerToast(a.erreur(), "err");
        return;
    }
    montrerToast(ajout ? "Article ajouté." : "Article modifié.", "ok");
    recharger(a.getId());
}

void ModuleArticles::onAnnuler()
{
    if (idCourant_ > 0) {
        if (const Article *a = trouver(idCourant_)) { remplirFiche(*a); return; }
    }
    viderFiche();
}

void ModuleArticles::onSupprimer()
{
    if (idCourant_ <= 0) {
        montrerToast("Sélectionnez d'abord un article dans le tableau.", "warn");
        return;
    }
    const Article *cible = trouver(idCourant_);
    const QString nomA = cible ? cible->getNom() : QString::number(idCourant_);
    if (QMessageBox::question(this, "Confirmation",
                              QString("Supprimer l'article « %1 » ?\nCette action est définitive.").arg(nomA),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    Article a;
    if (!a.supprimer(idCourant_)) {
        montrerToast(a.erreur(), "err");
        return;
    }
    CataloguePdf::retirerPhoto(idCourant_);
    CataloguePdf::enregistrerDescription(idCourant_, QString());
    montrerToast("Article supprimé.", "ok");
    idCourant_ = 0;
    recharger();
}

// ----------------------------------------------------------------------------------------------------------
// Statistiques
// ----------------------------------------------------------------------------------------------------------

QWidget *ModuleArticles::construireStatistiques()
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 10, 0, 0);
    v->setSpacing(10);
    auto *ligne = new QHBoxLayout;
    auto carte = [&](const QString &titre, QLabel *&val) {
        auto *f = new QFrame;
        f->setObjectName("kpi");
        auto *fl = new QVBoxLayout(f);
        fl->setContentsMargins(0, 0, 0, 0);
        fl->setSpacing(0);
        auto *h = new QLabel(titre);
        h->setObjectName("kpiHead");
        val = new QLabel("0");
        val->setObjectName("kpiValue");
        fl->addWidget(h);
        fl->addWidget(val);
        ligne->addWidget(f, 1);
    };
    carte("Articles au catalogue", kpiTotal_);
    carte("Valeur du catalogue", kpiValeur_);
    carte("Prix moyen", kpiMoyen_);
    carte("Articles disponibles", kpiDispo_);
    v->addLayout(ligne);
    // graphique : carte crème avec « titre + filet » (comme les cartes du module Employés), de hauteur
    // limitée pour que la photo de fond reste visible en dessous
    graphique_ = new QChartView;
    graphique_->setRenderHint(QPainter::Antialiasing);
    graphique_->setMinimumHeight(280);
    graphique_->setMaximumHeight(400);
    graphique_->setStyleSheet("background: transparent; border: none;");
    auto *carteGraph = new QFrame;
    carteGraph->setObjectName("panel");
    auto *cg = new QVBoxLayout(carteGraph);
    cg->setContentsMargins(20, 16, 20, 14);
    cg->setSpacing(10);
    auto *titreGraph = new QLabel("Articles par décennie");
    titreGraph->setObjectName("panelTitle");
    cg->addLayout(Charte::enteteCarte(titreGraph, false));
    cg->addWidget(graphique_);
    v->addWidget(carteGraph);
    v->addStretch(1);
    return w;
}

void ModuleArticles::mettreAJourStatistiques()
{
    double valeur = 0;
    int dispo = 0;
    QMap<int, int> parDecennie;
    for (const Article &a : cache_) {
        valeur += a.getPrix();
        if (a.getStatut() == "Disponible") ++dispo;
        parDecennie[a.getDecennie()]++;
    }
    kpiTotal_->setText(QString::number(cache_.size()));
    kpiValeur_->setText(formatPrix(valeur));
    kpiMoyen_->setText(cache_.isEmpty() ? "—" : formatPrix(valeur / cache_.size()));
    kpiDispo_->setText(QString::number(dispo));

    auto *chart = new QChart;
    chart->setBackgroundBrush(Qt::NoBrush);                 // le fond est celui de la carte
    chart->setBackgroundRoundness(0);
    chart->legend()->hide();
    auto *set = new QBarSet("Articles");
    set->setColor(QColor("#8B1E2D"));
    QStringList cats;
    int maxi = 1;
    for (int d : Article::decennies()) {
        set->append(parDecennie.value(d));
        cats << QString("%1s").arg(d);
        maxi = std::max(maxi, parDecennie.value(d));
    }
    auto *serie = new QBarSeries;
    serie->append(set);
    serie->setLabelsVisible(true);
    chart->addSeries(serie);
    auto *ax = new QBarCategoryAxis;
    ax->append(cats);
    chart->addAxis(ax, Qt::AlignBottom);
    serie->attachAxis(ax);
    auto *ay = new QValueAxis;
    ay->setRange(0, maxi + 1);
    ay->setLabelFormat("%d");
    ay->setTickCount(std::min(maxi + 2, 8));
    chart->addAxis(ay, Qt::AlignLeft);
    serie->attachAxis(ay);
    QChart *ancien = graphique_->chart();
    graphique_->setChart(chart);
    delete ancien;
}

// ----------------------------------------------------------------------------------------------------------
// Estimation du prix + certificat d'authenticité avec QR code (métier innovant)
// ----------------------------------------------------------------------------------------------------------

QWidget *ModuleArticles::construireEstimation()
{
    auto *w = new QWidget;
    auto *root = new QHBoxLayout(w);
    root->setContentsMargins(0, 10, 0, 0);
    root->setSpacing(16);

    // ----- colonne gauche : critères + estimation -----
    auto *panel = new QFrame;
    panel->setObjectName("panel");
    panel->setMaximumWidth(430);
    auto *pl = new QVBoxLayout(panel);
    pl->setContentsMargins(20, 16, 20, 16);
    pl->setSpacing(6);
    auto *t = new QLabel("Estimation et certificat");
    t->setObjectName("panelTitle");
    pl->addLayout(Charte::enteteCarte(t, false));
    auto *aide = new QLabel("Choisissez un article du catalogue (ou modifiez les critères pour simuler un autre cas), "
                            "puis lancez l'estimation. Le prix est calculé selon la maison de couture, la décennie et l'état.");
    aide->setObjectName("hint");
    aide->setWordWrap(true);
    pl->addWidget(aide);
    auto etiquette = [&](const QString &texte, QWidget *e) {
        auto *l = new QLabel(texte);
        l->setObjectName("fieldLabel");
        pl->addWidget(l);
        pl->addWidget(e);
    };
    estArticle_ = new QComboBox;
    estMaison_ = new QComboBox;  estMaison_->setEditable(true);
    estDecennie_ = new QComboBox;
    estEtat_ = new QComboBox;
    for (const QString &m : Article::maisons()) estMaison_->addItem(m);
    estMaison_->setCurrentIndex(-1);
    for (int d : Article::decennies()) estDecennie_->addItem(QString::number(d), d);
    for (const QString &e : Article::etats()) estEtat_->addItem(e, e);
    etiquette("Article", estArticle_);
    etiquette("Maison de couture", estMaison_);
    etiquette("Décennie", estDecennie_);
    etiquette("État", estEtat_);
    auto *btnEstimer = bouton("Estimer le prix", "red");
    pl->addSpacing(6);
    pl->addWidget(btnEstimer);
    pl->addStretch();
    root->addWidget(panel, 2);

    // ----- colonne droite : résultat, QR code, boutons -----
    auto *droite = new QVBoxLayout;
    droite->setSpacing(8);
    estResultat_ = new QLabel("<span style='color:#5F707D'>Aucune estimation pour le moment.</span>");
    estResultat_->setObjectName("resultat");
    estResultat_->setWordWrap(true);
    estResultat_->setTextFormat(Qt::RichText);
    estResultat_->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    droite->addWidget(estResultat_, 1);

    // certificat : le QR code renvoie vers la fiche d'origine (PDF) de l'article
    auto *cadreQr = new QFrame;
    cadreQr->setObjectName("panel");
    cadreQr->setMinimumHeight(200);
    auto *ql = new QHBoxLayout(cadreQr);
    ql->setContentsMargins(14, 12, 14, 12);
    ql->setSpacing(14);
    estQr_ = new QLabel;
    estQr_->setFixedSize(150, 150);
    estQr_->setAlignment(Qt::AlignCenter);
    estQr_->setStyleSheet("background: #ffffff; border: 1px dashed #CDBF9F;");
    estQr_->setText("QR code");
    auto *colQr = new QVBoxLayout;
    auto *titreQr = new QLabel("Certificat d'authenticité");
    titreQr->setObjectName("panelTitle");
    auto *texteQr = new QLabel("Le certificat (PDF) porte un QR code. Il renvoie vers la fiche d'origine de l'article, "
                               "un second PDF : provenance, historique, état et prix.");
    texteQr->setObjectName("hint");
    texteQr->setWordWrap(true);
    estLien_ = new QLineEdit;
    estLien_->setPlaceholderText("Adresse en ligne des fiches (facultatif), ex. https://mon-site.tn/fiches");
    estLien_->setToolTip("Si vous publiez les PDF sur un site, saisissez l'adresse du dossier : le QR contiendra ce lien "
                         "et pourra être lu avec un téléphone. Sinon, le QR ouvre le fichier sur cet ordinateur.");
    estLienInfo_ = new QLabel;
    estLienInfo_->setObjectName("hint");
    estLienInfo_->setWordWrap(true);
    colQr->addLayout(Charte::enteteCarte(titreQr, false));
    colQr->addWidget(texteQr);
    colQr->addWidget(estLien_);
    colQr->addWidget(estLienInfo_);
    colQr->addStretch();
    ql->addWidget(estQr_);
    ql->addLayout(colQr, 1);
    droite->addWidget(cadreQr);
    {
        QSettings reglages;
        estLien_->setText(reglages.value("articles/lienFiches").toString());
    }

    auto *bas = new QHBoxLayout;
    btnAppliquer_ = bouton("Appliquer ce prix à l'article", "light");
    btnCertificat_ = bouton("Générer le certificat + la fiche d'origine (PDF)");
    btnOuvrirFiche_ = bouton("Ouvrir la fiche d'origine", "light");
    btnAppliquer_->setEnabled(false);
    btnCertificat_->setEnabled(false);
    btnOuvrirFiche_->setEnabled(false);
    bas->addWidget(btnAppliquer_);
    bas->addWidget(btnCertificat_);
    bas->addWidget(btnOuvrirFiche_);
    bas->addStretch();
    droite->addLayout(bas);
    root->addLayout(droite, 3);

    connect(btnEstimer, &QPushButton::clicked, this, &ModuleArticles::onEstimer);
    connect(btnAppliquer_, &QPushButton::clicked, this, &ModuleArticles::onAppliquerPrix);
    connect(btnCertificat_, &QPushButton::clicked, this, &ModuleArticles::onCertificat);
    connect(btnOuvrirFiche_, &QPushButton::clicked, this, &ModuleArticles::onOuvrirFiche);
    connect(estArticle_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ModuleArticles::onArticleEstimation);
    connect(estLien_, &QLineEdit::editingFinished, this, [this] {
        QSettings reglages;
        reglages.setValue("articles/lienFiches", estLien_->text().trimmed());
    });
    return w;
}

void ModuleArticles::onArticleEstimation(int)
{
    const int id = estArticle_->currentData().toInt();
    const Article *a = trouver(id);
    btnAppliquer_->setEnabled(false);
    btnCertificat_->setEnabled(a != nullptr);
    btnOuvrirFiche_->setEnabled(false);
    derniereFiche_.clear();
    estQr_->setPixmap(QPixmap());
    estQr_->setText("QR code");
    estLienInfo_->clear();
    if (!a) return;
    estMaison_->setEditText(a->getMaison());
    estDecennie_->setCurrentIndex(std::max(0, estDecennie_->findData(a->getDecennie())));
    estEtat_->setCurrentIndex(std::max(0, estEtat_->findData(a->getEtat())));
    derniereEstimation_ = 0;
    estResultat_->setText(QString("<span style='color:#5F707D'>Article « %1 » — prix actuel : <b>%2</b>. "
                                  "Cliquez sur « Estimer le prix ».</span>").arg(a->getNom().toHtmlEscaped(), formatPrix(a->getPrix())));
}

void ModuleArticles::onEstimer()
{
    const QString maison = estMaison_->currentText().simplified();
    if (maison.isEmpty()) {
        montrerToast("Choisissez ou saisissez la maison de couture.", "warn");
        return;
    }
    const int dec = estDecennie_->currentData().toInt();
    const Article::Estimation e = Article::estimerPrix(maison, dec, estEtat_->currentData().toString());
    derniereEstimation_ = e.total;
    auto ligne = [](const QString &lib, double v) {
        return QString("<tr><td style='padding:2px 14px 2px 0'>%1</td><td align='right'>%2</td></tr>").arg(lib, formatPrix(v));
    };
    estResultat_->setText(QString("<p style='font-size:11pt'><b>Prix estimé : <span style='color:#8B1E2D'>%1</span></b></p>"
                                  "<table>%2%3%4%5</table>"
                                  "<p style='color:#5F707D'>Estimation indicative : base de l'atelier + valeur de la maison, "
                                  "de la décennie et de l'état de conservation.</p>")
                              .arg(formatPrix(e.total), ligne("Base atelier", e.base), ligne("Maison de couture", e.maison),
                                   ligne("Décennie", e.decennie), ligne("État de conservation", e.etat)));
    btnAppliquer_->setEnabled(trouver(estArticle_->currentData().toInt()) != nullptr);
}

void ModuleArticles::onAppliquerPrix()
{
    const Article *src = trouver(estArticle_->currentData().toInt());
    if (!src || derniereEstimation_ <= 0) return;
    Article a = *src;
    a.setPrix(derniereEstimation_);
    if (!a.modifier()) {
        montrerToast(a.erreur(), "err");
        return;
    }
    montrerToast(QString("Prix de « %1 » mis à jour : %2.").arg(a.getNom(), formatPrix(a.getPrix())), "ok");
    recharger(a.getId());
}

void ModuleArticles::onCertificat()
{
    if (!trouver(estArticle_->currentData().toInt())) {
        montrerToast("Choisissez d'abord un article dans la liste.", "warn");
        return;
    }
    const QString dossier = QFileDialog::getExistingDirectory(this, "Dossier où enregistrer le certificat et la fiche d'origine",
                                                              QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    if (dossier.isEmpty()) return;
    genererDocuments(dossier);
}

// Écrit dans le dossier : la fiche d'origine (PDF) puis le certificat (PDF) dont le QR code renvoie vers cette fiche.
bool ModuleArticles::genererDocuments(const QString &dossier)
{
    const Article *a = trouver(estArticle_->currentData().toInt());
    if (!a) return false;
    const double prix = derniereEstimation_ > 0 ? derniereEstimation_ : a->getPrix();
    const QDir d(dossier);
    const QString cheminFiche = d.filePath(QString("Fiche_origine_%1.pdf").arg(a->getId(), 4, 10, QChar('0')));
    const QString cheminCert = d.filePath(QString("Certificat_%1.pdf").arg(a->getId(), 4, 10, QChar('0')));
    QString err;
    if (!ecrireFicheOrigine(*a, prix, cheminFiche, &err)) { montrerToast(err, "err"); return false; }
    const QString lien = lienFiche(cheminFiche, estLien_->text());
    if (!ecrireCertificat(*a, prix, cheminCert, lien, &err)) { montrerToast(err, "err"); return false; }

    CodeQr qr;
    if (CodeQr::encoder(lien.toUtf8(), qr)) {
        estQr_->setText(QString());
        estQr_->setPixmap(QPixmap::fromImage(qr.image(4, 2)).scaled(estQr_->size() - QSize(8, 8), Qt::KeepAspectRatio, Qt::FastTransformation));
    }
    derniereFiche_ = cheminFiche;
    btnOuvrirFiche_->setEnabled(true);
    estLienInfo_->setText(estLien_->text().trimmed().isEmpty()
                              ? "Le QR ouvre la fiche d'origine sur cet ordinateur : " + QDir::toNativeSeparators(cheminFiche)
                              : "Le QR renvoie vers : " + lien);
    montrerToast("Certificat et fiche d'origine enregistrés dans " + QDir::toNativeSeparators(dossier), "ok");
    return true;
}

void ModuleArticles::onOuvrirFiche()
{
    if (derniereFiche_.isEmpty() || !QFileInfo::exists(derniereFiche_)) {
        montrerToast("Générez d'abord le certificat.", "warn");
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(derniereFiche_));
}

// Adresse contenue dans le QR : adresse en ligne (si saisie) + nom du fichier, sinon fichier local (file:///...)
QString ModuleArticles::lienFiche(const QString &cheminFiche, const QString &base)
{
    QString b = base.trimmed();
    if (b.isEmpty()) return QUrl::fromLocalFile(QFileInfo(cheminFiche).absoluteFilePath()).toString();
    while (b.endsWith('/')) b.chop(1);
    return b + "/" + QFileInfo(cheminFiche).fileName();
}

// Écrit un document HTML dans un PDF A4 (résolution 96 ppp : les tailles en pt et px du HTML sont respectées)
static bool htmlVersPdf(const QString &html, const QMap<QString, QImage> &images, const QString &chemin,
                        const QString &titre, QString *erreur)
{
    QPdfWriter writer(chemin);
    writer.setResolution(96);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageMargins(QMarginsF(20, 18, 20, 18), QPageLayout::Millimeter);
    writer.setTitle(titre);
    QTextDocument doc;
    for (auto it = images.begin(); it != images.end(); ++it)
        doc.addResource(QTextDocument::ImageResource, QUrl(it.key()), it.value());
    doc.setHtml(html);
    doc.setPageSize(QSizeF(writer.width(), writer.height()));
    doc.print(&writer);
    if (!QFileInfo::exists(chemin) || QFileInfo(chemin).size() == 0) {
        if (erreur) *erreur = "Impossible d'écrire le fichier PDF (dossier protégé ?) : " + chemin;
        return false;
    }
    return true;
}

static QString lignePdf(const QString &l, const QString &v)
{
    return QString("<tr><td style='padding:6px 24px 6px 0;color:#5F707D'>%1</td><td style='padding:6px 0'><b>%2</b></td></tr>")
        .arg(l, v.toHtmlEscaped());
}

static QString enteteLogo(QMap<QString, QImage> &images)
{
    const QImage logo(":/images/logo.png");
    if (logo.isNull()) return QString();
    images["logo"] = logo.scaledToWidth(420, Qt::SmoothTransformation);
    return "<img src='logo'/><br/>";
}

static QString referencePdf(const Article &a)
{
    return QString("%1-%2").arg(a.getId(), 4, 10, QChar('0')).arg(QDate::currentDate().year());
}

bool ModuleArticles::ecrireFicheOrigine(const Article &a, double prixEstime, const QString &chemin, QString *erreur)
{
    QMap<QString, QImage> images;
    const QString html = QString(
        "<div align='center'>%1"
        "<h1 style='color:#1F3A4D;font-size:24pt;margin-bottom:0'>Fiche d'origine</h1>"
        "<p style='color:#8B1E2D;font-size:12pt;margin-top:2px'>Atelier Vintage Couture — catalogue des articles</p></div>"
        "<hr/>"
        "<h2 style='color:#1F3A4D;font-size:16pt'>%2</h2>"
        "<table style='font-size:11pt'>%3%4%5%6%7%8</table>"
        "<h3 style='color:#1F3A4D;font-size:13pt;margin-top:18px'>Provenance et historique</h3>"
        "<p style='font-size:11pt;line-height:140%'>%9</p>"
        "<p style='font-size:11pt'>Prix estimé : <b style='color:#8B1E2D;font-size:13pt'>%10</b></p>"
        "<p style='font-size:9pt;color:#5F707D'>Fiche n° %11 — éditée le %12 — document consulté depuis le QR code du certificat d'authenticité.</p>")
        .arg(enteteLogo(images), a.getNom().toHtmlEscaped(),
             lignePdf("Maison de couture", a.getMaison()), lignePdf("Décennie", QString::number(a.getDecennie()) + "s"),
             lignePdf("Catégorie", a.getCategorie()), lignePdf("État de conservation", a.getEtat()),
             lignePdf("Statut", a.getStatut()), lignePdf("Date d'entrée à l'atelier", a.getDate().toString("dd/MM/yyyy")))
        .arg(a.getOrigine().toHtmlEscaped(), formatPrix(prixEstime), referencePdf(a), QDate::currentDate().toString("dd/MM/yyyy"));
    return htmlVersPdf(html, images, chemin, QString("Fiche d'origine — %1").arg(a.getNom()), erreur);
}

bool ModuleArticles::ecrireCertificat(const Article &a, double prixEstime, const QString &chemin, const QString &lien,
                                      QString *erreur)
{
    CodeQr qr;
    if (!CodeQr::encoder(lien.toUtf8(), qr)) {
        if (erreur) *erreur = "Le lien est trop long pour être placé dans un QR code.";
        return false;
    }
    QMap<QString, QImage> images;
    const QString logo = enteteLogo(images);
    images["qr"] = qr.image(10, 4);          // 10 pixels par module : net à l'impression comme à l'écran
    const QString html = QString(
        "<div align='center'>%1"
        "<h1 style='color:#1F3A4D;font-size:26pt;margin-bottom:0'>Certificat d'authenticité</h1>"
        "<p style='color:#8B1E2D;font-size:12pt;margin-top:2px'>Atelier Vintage Couture</p></div>"
        "<hr/><p style='font-size:11pt'>L'atelier certifie que l'article ci-dessous figure à son catalogue "
        "et a été examiné par ses soins.</p>"
        "<table style='font-size:11pt'>%2%3%4%5%6%7</table>"
        "<p style='font-size:11pt'>Prix estimé : <b style='color:#8B1E2D;font-size:14pt'>%8</b></p>"
        "<table style='margin-top:14px'><tr>"
        "<td style='padding-right:18px'><img src='qr' width='170' height='170'/></td>"
        "<td style='vertical-align:middle'><p style='font-size:12pt;color:#1F3A4D'><b>Fiche d'origine</b></p>"
        "<p style='font-size:10pt'>Scannez ce QR code pour consulter la fiche d'origine de l'article "
        "(provenance et historique) au format PDF.</p>"
        "<p style='font-size:8pt;color:#5F707D'>%9</p></td></tr></table>"
        "<p style='font-size:9pt;color:#5F707D'>Référence du certificat : <b>CERT-%10</b> — délivré le %11</p>"
        "<br/><p style='font-size:10pt'>Signature de l'atelier : ______________________</p>")
        .arg(logo, lignePdf("Article", a.getNom()), lignePdf("Maison de couture", a.getMaison()),
             lignePdf("Décennie", QString::number(a.getDecennie()) + "s"), lignePdf("Catégorie", a.getCategorie()),
             lignePdf("État", a.getEtat()), lignePdf("Statut", a.getStatut()))
        .arg(formatPrix(prixEstime), lien.toHtmlEscaped(), referencePdf(a), QDate::currentDate().toString("dd/MM/yyyy"));
    return htmlVersPdf(html, images, chemin, QString("Certificat d'authenticité — %1").arg(a.getNom()), erreur);
}

// ----------------------------------------------------------------------------------------------------------
static void filtrerListe(QListWidget *liste, const QString &texte)
{
    const QString t = texte.simplified().toLower();
    for (int i = 0; i < liste->count(); ++i) {
        QListWidgetItem *it = liste->item(i);
        it->setHidden(!t.isEmpty() && !it->data(Qt::UserRole + 1).toString().contains(t));
    }
}

QWidget *ModuleArticles::construireCatalogueIllustre()
{
    auto *w = new QWidget;
    auto *root = new QHBoxLayout(w);
    root->setContentsMargins(0, 8, 0, 0);
    root->setSpacing(14);

    // ----- colonne gauche : recherche, liste des articles avec miniature, export -----
    auto *gauche = new QVBoxLayout;
    gauche->setSpacing(8);
    catRecherche_ = new QLineEdit;
    catRecherche_->setPlaceholderText("Rechercher un article du catalogue...");
    catRecherche_->setClearButtonEnabled(true);
    gauche->addWidget(catRecherche_);
    catListe_ = new QListWidget;
    catListe_->setIconSize(QSize(56, 56));
    catListe_->setSelectionMode(QAbstractItemView::SingleSelection);
    catListe_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    gauche->addWidget(catListe_, 1);

    auto *bas = new QHBoxLayout;
    btnCatExporter_ = bouton("Exporter le catalogue (PDF)", "red");
    btnCatOuvrir_ = bouton("Ouvrir le PDF", "light");
    btnCatOuvrir_->setEnabled(false);
    catCompte_ = new QLabel;
    catCompte_->setObjectName("hint");
    bas->addWidget(btnCatExporter_);
    bas->addWidget(btnCatOuvrir_);
    bas->addStretch();
    bas->addWidget(catCompte_);
    gauche->addLayout(bas);
    root->addLayout(gauche, 3);

    // ----- colonne droite : photo et description de l'article choisi -----
    auto *panel = new QFrame;
    panel->setObjectName("panel");
    panel->setMinimumWidth(380);
    panel->setMaximumWidth(430);
    auto *pv = new QVBoxLayout(panel);
    pv->setContentsMargins(16, 14, 16, 14);
    pv->setSpacing(6);
    catTitre_ = new QLabel("Sélectionnez un article");
    catTitre_->setObjectName("panelTitle");
    catTitre_->setWordWrap(true);
    pv->addWidget(catTitre_);

    catPhoto_ = new QLabel;
    catPhoto_->setObjectName("photoCadre");
    catPhoto_->setFixedSize(340, 300);
    catPhoto_->setAlignment(Qt::AlignCenter);
    catPhoto_->setWordWrap(true);
    pv->addWidget(catPhoto_, 0, Qt::AlignHCenter);

    auto *photoBoutons = new QHBoxLayout;
    btnCatPhoto_ = bouton("Insérer / changer la photo…", "red");
    btnCatRetirer_ = bouton("Retirer", "danger");
    photoBoutons->addWidget(btnCatPhoto_, 1);
    photoBoutons->addWidget(btnCatRetirer_);
    pv->addLayout(photoBoutons);

    auto *lib = new QLabel("Description");
    lib->setObjectName("fieldLabel");
    pv->addSpacing(4);
    pv->addWidget(lib);
    catDescription_ = new QPlainTextEdit;
    catDescription_->setFixedHeight(104);
    pv->addWidget(catDescription_);
    catInfo_ = new QLabel;
    catInfo_->setObjectName("hint");
    catInfo_->setWordWrap(true);
    pv->addWidget(catInfo_);
    auto *descBoutons = new QHBoxLayout;
    btnCatDescription_ = bouton("Enregistrer la description", "light");
    btnCatAuto_ = bouton("Description automatique", "light");
    descBoutons->addWidget(btnCatDescription_);
    descBoutons->addWidget(btnCatAuto_);
    pv->addLayout(descBoutons);
    pv->addStretch();
    root->addWidget(panel, 2);

    connect(catRecherche_, &QLineEdit::textChanged, this, [this](const QString &t) { filtrerListe(catListe_, t); });
    connect(catListe_, &QListWidget::currentItemChanged, this, [this] { onCatArticle(); });
    connect(btnCatPhoto_, &QPushButton::clicked, this, &ModuleArticles::onCatPhoto);
    connect(btnCatRetirer_, &QPushButton::clicked, this, &ModuleArticles::onCatRetirerPhoto);
    connect(btnCatDescription_, &QPushButton::clicked, this, &ModuleArticles::onCatDescription);
    connect(btnCatAuto_, &QPushButton::clicked, this, &ModuleArticles::onCatDescriptionAuto);
    connect(btnCatExporter_, &QPushButton::clicked, this, &ModuleArticles::onCatExporter);
    connect(btnCatOuvrir_, &QPushButton::clicked, this, &ModuleArticles::onCatOuvrir);
    afficherArticleIllustre();
    return w;
}

// Reconstruit la liste (miniatures comprises) depuis cache_ ; garde l'article choisi, sinon prend le premier.
void ModuleArticles::remplirCatalogueIllustre()
{
    QPixmap vide(56, 56);
    vide.fill(QColor("#F6EDE4"));
    QListWidgetItem *aChoisir = nullptr;
    int avecPhoto = 0;

    catListe_->blockSignals(true);
    catListe_->clear();
    for (const Article &a : cache_) {
        QPixmap icone = vide;                              // case 56 x 56 : texte aligné que l'article ait une photo ou non
        const QImage mini = CataloguePdf::miniature(a.getId(), 56);
        if (!mini.isNull()) {
            QPainter p(&icone);
            p.drawImage((56 - mini.width()) / 2, (56 - mini.height()) / 2, mini);
            ++avecPhoto;
        }
        QIcon icon;                                        // même image dans tous les états : pas de teinte bleue à la sélection
        icon.addPixmap(icone, QIcon::Normal);
        icon.addPixmap(icone, QIcon::Active);
        icon.addPixmap(icone, QIcon::Selected);
        auto *it = new QListWidgetItem(icon,
                                       QString("%1\n%2 — %3s").arg(a.getNom(), a.getMaison()).arg(a.getDecennie()), catListe_);
        it->setData(Qt::UserRole, a.getId());
        it->setData(Qt::UserRole + 1, (a.getNom() + " " + a.getMaison() + " " + a.getCategorie()).toLower());
        it->setSizeHint(QSize(0, 64));
        if (a.getId() == catIdCourant_) aChoisir = it;
    }
    if (!aChoisir && catListe_->count() > 0) aChoisir = catListe_->item(0);
    catListe_->setCurrentItem(aChoisir);
    catIdCourant_ = aChoisir ? aChoisir->data(Qt::UserRole).toInt() : 0;
    catListe_->blockSignals(false);

    filtrerListe(catListe_, catRecherche_->text());
    catCompte_->setText(QString("%1 article(s) — %2 avec photo").arg(cache_.size()).arg(avecPhoto));
    afficherArticleIllustre();
}

void ModuleArticles::afficherArticleIllustre()
{
    const Article *a = trouver(catIdCourant_);
    const bool ok = a != nullptr;
    catDescription_->setEnabled(ok);
    btnCatPhoto_->setEnabled(ok);
    btnCatDescription_->setEnabled(ok);
    btnCatAuto_->setEnabled(ok);
    btnCatRetirer_->setEnabled(ok && CataloguePdf::aUnePhoto(catIdCourant_));
    btnCatExporter_->setEnabled(!cache_.isEmpty());
    if (!ok) {
        catTitre_->setText("Sélectionnez un article");
        catPhoto_->setPixmap(QPixmap());
        catPhoto_->setText("Aucun article");
        catDescription_->clear();
        catInfo_->clear();
        return;
    }
    catTitre_->setText(QString("%1 — %2").arg(a->getNom(), a->getMaison()));
    const QImage image = CataloguePdf::photo(a->getId());
    if (image.isNull()) {
        catPhoto_->setPixmap(QPixmap());
        catPhoto_->setText("Aucune photo.\nCliquez sur « Insérer / changer la photo… ».");
    } else {
        catPhoto_->setText(QString());
        catPhoto_->setPixmap(QPixmap::fromImage(image.scaled(catPhoto_->size() - QSize(6, 6), Qt::KeepAspectRatio,
                                                             Qt::SmoothTransformation)));
    }
    catDescription_->setPlainText(CataloguePdf::description(*a));
    catInfo_->setText(CataloguePdf::descriptionPersonnalisee(a->getId()).trimmed().isEmpty()
                          ? "Description automatique, construite à partir de la fiche. Modifiez le texte puis enregistrez pour la personnaliser."
                          : "Description personnalisée.");
}

void ModuleArticles::onCatArticle()
{
    QListWidgetItem *it = catListe_->currentItem();
    catIdCourant_ = it ? it->data(Qt::UserRole).toInt() : 0;
    afficherArticleIllustre();
}

void ModuleArticles::onCatPhoto()
{
    if (!trouver(catIdCourant_)) {
        montrerToast("Sélectionnez d'abord un article dans la liste.", "warn");
        return;
    }
    const QString fichier = QFileDialog::getOpenFileName(this, "Choisir la photo de l'article",
                                                         QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
                                                         "Images (*.png *.jpg *.jpeg *.bmp *.gif *.webp *.tif *.tiff);;Tous les fichiers (*)");
    if (fichier.isEmpty()) return;
    QString err;
    if (!CataloguePdf::enregistrerPhoto(catIdCourant_, fichier, &err)) {
        montrerToast(err, "err");
        return;
    }
    const QString brouillon = catDescription_->toPlainText();   // la description en cours de saisie n'est pas perdue
    remplirCatalogueIllustre();
    catDescription_->setPlainText(brouillon);
    montrerToast("Photo enregistrée.", "ok");
}

void ModuleArticles::onCatRetirerPhoto()
{
    const Article *a = trouver(catIdCourant_);
    if (!a || !CataloguePdf::aUnePhoto(catIdCourant_)) return;
    if (QMessageBox::question(this, "Confirmation", QString("Retirer la photo de l'article « %1 » ?").arg(a->getNom()),
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    const QString brouillon = catDescription_->toPlainText();
    CataloguePdf::retirerPhoto(catIdCourant_);
    remplirCatalogueIllustre();
    catDescription_->setPlainText(brouillon);
    montrerToast("Photo retirée.", "ok");
}

void ModuleArticles::onCatDescription()
{
    const Article *a = trouver(catIdCourant_);
    if (!a) return;
    const QString texte = catDescription_->toPlainText().trimmed();
    if (texte.size() > CataloguePdf::LONGUEUR_MAX_DESCRIPTION) {
        montrerToast(QString("Description trop longue : %1 caractères saisis, %2 au maximum.")
                         .arg(texte.size()).arg(int(CataloguePdf::LONGUEUR_MAX_DESCRIPTION)), "warn");
        return;
    }
    // un texte identique à la description automatique n'a pas besoin d'être mémorisé
    const bool identique = (texte == CataloguePdf::descriptionAuto(*a));
    if (!CataloguePdf::enregistrerDescription(catIdCourant_, identique ? QString() : texte)) {
        montrerToast("Impossible d'enregistrer la description : " + QDir::toNativeSeparators(CataloguePdf::dossierDonnees()), "err");
        return;
    }
    afficherArticleIllustre();
    montrerToast("Description enregistrée.", "ok");
}

void ModuleArticles::onCatDescriptionAuto()
{
    if (!trouver(catIdCourant_)) return;
    CataloguePdf::enregistrerDescription(catIdCourant_, QString());
    afficherArticleIllustre();
    montrerToast("Description automatique rétablie.", "info");
}

void ModuleArticles::onCatExporter()
{
    if (cache_.isEmpty()) {
        montrerToast("Le catalogue est vide : aucun article à exporter.", "warn");
        return;
    }
    QString chemin = QFileDialog::getSaveFileName(this, "Enregistrer le catalogue illustré",
                                                  QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) +
                                                      "/Catalogue_articles.pdf",
                                                  "Documents PDF (*.pdf)");
    if (chemin.isEmpty()) return;
    if (!chemin.endsWith(".pdf", Qt::CaseInsensitive)) chemin += ".pdf";
    exporterCatalogue(chemin);
}

// Écrit le catalogue complet (tous les articles de la base, avec leur photo et leur description) dans un PDF.
bool ModuleArticles::exporterCatalogue(const QString &chemin)
{
    QString err;
    if (!CataloguePdf::ecrire(cache_, chemin, &err)) {
        montrerToast(err, "err");
        return false;
    }
    dernierCatalogue_ = chemin;
    btnCatOuvrir_->setEnabled(true);
    int sansPhoto = 0;
    for (const Article &a : cache_) if (!CataloguePdf::aUnePhoto(a.getId())) ++sansPhoto;
    const int pages = (cache_.size() + CataloguePdf::articlesParPage() - 1) / CataloguePdf::articlesParPage();
    montrerToast(QString("Catalogue enregistré : %1 article(s), %2 page(s)%3.\n%4")
                     .arg(cache_.size()).arg(pages)
                     .arg(sansPhoto > 0 ? QString(", %1 sans photo").arg(sansPhoto) : QString(),
                          QDir::toNativeSeparators(chemin)),
                 sansPhoto > 0 ? "warn" : "ok");
    return true;
}

void ModuleArticles::onCatOuvrir()
{
    if (dernierCatalogue_.isEmpty() || !QFileInfo::exists(dernierCatalogue_)) {
        montrerToast("Exportez d'abord le catalogue.", "warn");
        return;
    }
    QDesktopServices::openUrl(QUrl::fromLocalFile(dernierCatalogue_));
}

// ----------------------------------------------------------------------------------------------------------

// Message flottant
// ----------------------------------------------------------------------------------------------------------

void ModuleArticles::montrerToast(const QString &texte, const QString &type)
{
    toast_->setProperty("type", type);
    toast_->style()->unpolish(toast_);
    toast_->style()->polish(toast_);
    toast_->setText(texte);
    toast_->setMaximumWidth(std::max(240, width() / 2));
    toast_->adjustSize();
    toast_->move(width() - toast_->width() - 20, height() - toast_->height() - 20);
    toast_->raise();
    toast_->show();
    toastTimer_->start(type == "err" ? 6000 : 3500);
}

void ModuleArticles::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (toast_ && toast_->isVisible())
        toast_->move(width() - toast_->width() - 20, height() - toast_->height() - 20);
}

}  // namespace Art
