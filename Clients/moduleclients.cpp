#include "moduleclients.h"
#include <QStatusBar>
#include <QMenuBar>
#include "ui_moduleclients.h"
#include "clientatelier.h"

#include <QMessageBox>
#include <QRegularExpression>
#include <QTableWidgetItem>
#include <QString>
#include <QComboBox>
#include <QTextDocument>
#include <QPdfWriter>
#include <QPageSize>
#include <QFileDialog>
#include <QDesktopServices>
#include <QUrl>
#include <QDate>
#include <QHeaderView>
#include <QLineEdit>
#include <QSqlQuery>
#include <QSqlError>
#include <QTextFrame>
#include <QColor>
#include <QPainter>
#include <QInputDialog>
#include <QDateTime>
#include <QPixmap>
#include <QVBoxLayout>
#include <QScreen>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QLabel>
#include <QGroupBox>
#include "../chartecartes.h"
#include <QPushButton>
#include <QList>
#include <functional>
#include <QWidget>
#include <QRegularExpressionValidator>
#include <QPageLayout>
#include <QDialog>
#include <QStackedWidget>
#include "clientschatbot.h"
#include "clientsdemo3d.h"
#include "clientsbilan.h"
#include "clientsachat.h"
#include "clientsacces.h"
#include <QDateEdit>
#include <QProgressBar>
#include <QTimer>

namespace Cli {




// Validateur qui bloque la saisie interdite et prévient l'utilisateur
class ValidateurAlerte : public QRegularExpressionValidator
{
public:
    ValidateurAlerte(const QRegularExpression &re, QObject *parent,
                     std::function<void()> siInterdit)
        : QRegularExpressionValidator(re, parent), m_siInterdit(std::move(siInterdit)) {}

    State validate(QString &input, int &pos) const override
    {
        const State s = QRegularExpressionValidator::validate(input, pos);
        if (s == Invalid && m_siInterdit)
            m_siInterdit();
        return s;
    }

private:
    std::function<void()> m_siInterdit;
};

// Item qui se trie selon un nombre (stocké dans Qt::UserRole)
class ItemTri : public QTableWidgetItem
{
public:
    using QTableWidgetItem::QTableWidgetItem;

    bool operator<(const QTableWidgetItem &other) const override
    {
        return data(Qt::UserRole).toInt() < other.data(Qt::UserRole).toInt();
    }
};

// Le titre de la fiche est une ligne « titre + filet » (comme les cartes d'Employés) : on change son texte.
static void definirTitreFiche(QGroupBox *fiche, const QString &texte)
{
    if (QLabel *t = fiche->findChild<QLabel *>("titreFicheClient"))
        t->setText(texte);
}

static int rangNiveau(const QString &niveau)
{
    const QString n = niveau.trimmed().toLower();
    if (n == "or")     return 3;
    if (n == "argent") return 2;
    return 1;               // bronze
}

static void colorerNiveaux(QTableWidget *t)
{
    for (int r = 0; r < t->rowCount(); ++r) {
        QTableWidgetItem *it = t->item(r, 6);
        if (!it) continue;
        const QString n = it->text().trimmed().toLower();
        QColor fond("#F4D9C2"), texte("#8A4B1F");                   // bronze
        if (n == "or")          { fond = QColor("#F7E3A1"); texte = QColor("#8A6D1F"); }
        else if (n == "argent") { fond = QColor("#E4E7EB"); texte = QColor("#33414D"); }
        it->setBackground(fond);
        it->setForeground(texte);
        it->setTextAlignment(Qt::AlignCenter);
    }
}

// Fond de page : image de l'atelier + voile crème (même rendu que la page Services)
class FondWidget : public QWidget
{
public:
    explicit FondWidget(QWidget *parent = nullptr) : QWidget(parent), m_img(":/fond_atelier1.jpeg") {}

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        if (!m_img.isNull()) {
            const QPixmap img = m_img.scaled(size(), Qt::KeepAspectRatioByExpanding,
                                             Qt::SmoothTransformation);
            p.drawPixmap((width() - img.width()) / 2, (height() - img.height()) / 2, img);
        } else {
            p.fillRect(rect(), QColor("#F5F1E8"));
        }
        p.fillRect(rect(), QColor(245, 241, 232, 70));   // voile crème pour garder la lisibilité
    }

private:
    QPixmap m_img;
};

static QList<ClientInfo> lireClients(QTableWidget *t);   // définie plus bas

ModuleClients::ModuleClients(QWidget *parent, bool integre)
    : QMainWindow(parent)
    , ui(new Ui::ModuleClients)
{
    ui->setupUi(this);          // <-- TOUJOURS en premier
    if (integre) {
        setWindowFlags(Qt::Widget);   // integre : simple page de la fenetre principale
        if (QStatusBar *sb = findChild<QStatusBar *>())
            sb->hide();               // pas de barre d'etat ni de menu dans la page
        if (QMenuBar *mb = findChild<QMenuBar *>())
            mb->hide();
    }

    QTableWidget *t = ui->tableWidget;
    t->verticalHeader()->setVisible(false);                         // enlève les numéros 1, 2, 3
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch); // toutes les colonnes tiennent
    t->horizontalHeader()->setHighlightSections(false);
    t->verticalHeader()->setDefaultSectionSize(26);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    t->setAlternatingRowColors(true);
    t->setShowGrid(false);
    t->setFrameShape(QFrame::NoFrame);
    t->setStyleSheet(
        "QTableWidget { background:rgba(255,253,249,235); alternate-background-color:rgba(251,248,241,235);"
        "  color:#1F2933; border:none; gridline-color:#ECE4D0; selection-background-color:#F4DFE2;"
        "  selection-color:#1F3A4D; }"
        "QTableWidget::item { padding-left:6px; border:none; }"
        "QHeaderView::section { background:#1F3A4D; color:#FFFFFF; border:none;"
        "  padding:6px; font-weight:bold; }");

    ui->tableWidget->setColumnCount(10);
    ui->tableWidget->setHorizontalHeaderLabels(
        {"Id", "Nom", "Email", "Téléphone", "CIN", "Points", "Niveau", "Naissance", "Prénom",
         "Code d'accès"});
    ui->tableWidget->setColumnHidden(0, true);     // l'identifiant reste en mémoire mais n'est plus affiché
    ui->tableWidget->horizontalHeader()->moveSection(8, 2);   // « prenom » s'affiche juste après « nom »
    ui->tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    connect(ui->comboBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int){ trierClients(); });

    ui->tableWidget->setRowCount(0);

    ui->tableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    connect(ui->lineEditRecherche, &QLineEdit::textChanged,
            this, &ModuleClients::rechercherClients);
    QPixmap logo(":/logo_atelier.jpeg");
    ui->label_13->setGeometry(10, 20, 111, 60);
    ui->label_13->setAlignment(Qt::AlignCenter);
    ui->label_13->setPixmap(logo.scaled(ui->label_13->size(),
                                        Qt::KeepAspectRatio,
                                        Qt::SmoothTransformation));
    ui->label_13->raise();

    connect(ui->pushButton_2, &QPushButton::clicked,
            this, &ModuleClients::onAjouterClicked);

    connect(ui->pushButton_3, &QPushButton::clicked,
            this, &ModuleClients::onModifierClicked);

    connect(ui->pushButton_5, &QPushButton::clicked,
            this, &ModuleClients::onExporterPdfClicked);

    // date et heure automatiques
    ui->dateTimeEdit->setDisplayFormat("dd.MM.yyyy HH:mm");
    ui->dateTimeEdit->setDateTime(QDateTime::currentDateTime());
    ui->dateTimeEdit->setReadOnly(true);                          // l'utilisateur ne la modifie pas
    ui->dateTimeEdit->setButtonSymbols(QAbstractSpinBox::NoButtons); // enlève les flèches ^ v

    timerHorloge = new QTimer(this);
    connect(timerHorloge, &QTimer::timeout, this, [this]() {
        ui->dateTimeEdit->setDateTime(QDateTime::currentDateTime());
    });
    timerHorloge->start(1000);   // mise à jour chaque seconde


    // diagramme dans le cadre "Répartition"
    diagramme = new DiagrammeWidget(ui->groupBox_2);
    diagramme->setGeometry(8, 22, ui->groupBox_2->width() - 16,
                           ui->groupBox_2->height() - 30);
    diagramme->show();

    connect(ui->tableWidget, &QTableWidget::currentCellChanged,
            this, [this](int, int, int, int){ majDiagramme(); });
    chargerClients();

    // =====================================================================
    //  Interface « propre » (même rendu que la page Clients de l'appli intégrée)
    // =====================================================================
    // couleurs du menu définies directement ici
    styleMenuActif =
        "QPushButton { background:#8B1E2D; color:#FFFFFF;"
        " border:1px solid #8B1E2D; border-radius:4px; padding:4px; }";
    styleMenuNormal =
        "QPushButton { background:#2A4B63; color:#FFFFFF;"
        " border:1px solid #3C5A70; border-radius:4px; padding:4px; }"
        "QPushButton:hover { background:#355F7C; }";

    const QStringList titres = {"tableau de bord", "article", "service", "client", "employ"};
    const auto boutons = ui->centralwidget->findChildren<QPushButton*>();
    for (QPushButton *b : boutons) {
        const QString tx = b->text().trimmed().toLower();
        for (const QString &titre : titres) {
            if (tx.startsWith(titre)) { boutonsMenu.append(b); break; }
        }
    }

    qDebug() << "boutons du menu trouves :" << boutonsMenu.size();

    for (QPushButton *b : boutonsMenu)                       // "Client" actif au démarrage
        if (b->text().trimmed().toLower() == "client")
            activerMenu(b);


    // =====================================================================
    //  NOUVELLE INTERFACE : vrais layouts, occupe toute la fenêtre
    // =====================================================================
    const QString cadreCarte =
        "#carte { background:#FFFDF9; border:1px solid #EADFD0; border-radius:14px; }";
    auto carte = [cadreCarte]() {
        QFrame *f = new QFrame;
        f->setObjectName("carte");
        f->setStyleSheet(cadreCarte);
        return f;
    };

    // carte de section identique à Employés : fond crème, bordure beige, coins arrondis ; le titre
    // (Playfair + filet) est une ligne placée en haut de la carte (Charte::enteteCarte)
    const QString styleGroupe =
        "QGroupBox { background:#FFFDF9; border:1px solid #EADFD0; border-radius:14px; margin-top:0; color:#1F3A4D; }";

    // les 4 types de boutons du projet : ajouter/enregistrer/exporter (bordeaux), modifier (marine),
    // supprimer (blanc, bordeaux), annuler/secondaire (blanc, marine)
    const QString btnPlein =
        "QPushButton { background:#8B1E2D; color:#FFFFFF; border:1px solid #8B1E2D;"
        "  border-radius:7px; padding:7px 16px; font-weight:bold; }"
        "QPushButton:hover { background:#711824; border-color:#711824; }"
        "QPushButton:disabled { background:#E6DFCC; color:#8A8375; border-color:#E6DFCC; }";
    const QString btnContour =
        "QPushButton { background:#FFFFFF; color:#1F3A4D; border:1px solid #1F3A4D;"
        "  border-radius:7px; padding:7px 16px; font-weight:bold; }"
        "QPushButton:hover { background:#EEF1F4; }"
        "QPushButton:disabled { background:#E6DFCC; color:#8A8375; border-color:#E6DFCC; }";
    const QString btnRouge =
        "QPushButton { background:#FFFFFF; color:#8B1E2D; border:1px solid #8B1E2D;"
        "  border-radius:7px; padding:7px 16px; font-weight:bold; }"
        "QPushButton:hover { background:#FBEEEF; }"
        "QPushButton:disabled { background:#E6DFCC; color:#8A8375; border-color:#E6DFCC; }";
    const QString btnMarine =
        "QPushButton { background:#1F3A4D; color:#FFFFFF; border:1px solid #1F3A4D;"
        "  border-radius:7px; padding:7px 16px; font-weight:bold; }"
        "QPushButton:hover { background:#2B4F68; border-color:#2B4F68; }"
        "QPushButton:disabled { background:#E6DFCC; color:#8A8375; border-color:#E6DFCC; }";
    const QString styleChamp =
        "QLineEdit { background:#FFFFFF; border:1px solid #CDBF9F; border-radius:7px;"
        "  padding:6px 10px; color:#1F3A4D; }"
        "QLineEdit:focus { border:1px solid #B39B6A; }";

    // cache les anciens widgets posés à la main dans un conteneur
    auto nettoyer = [](QWidget *conteneur, const QList<QWidget*> &garder) {
        const auto enfants = conteneur->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
        for (QWidget *w : enfants)
            if (!garder.contains(w))
                w->hide();
    };
    nettoyer(ui->groupBox, {ui->lineEditNom, ui->lineEditEmail, ui->lineEditTel,
                            ui->lineEditCin,
                            ui->pushButtonEnregistrer, ui->pushButtonAnnuler});
    nettoyer(ui->groupBox_2, {diagramme});
    delete ui->groupBox->layout();
    delete ui->groupBox_2->layout();

    // un champ de saisie : la saisie interdite est bloquée, un message prévient l'utilisateur
    auto ajouterChamp = [this, styleChamp](QVBoxLayout *lay, const QString &libelle,
                                           QLineEdit *champ, const QString &autorise,
                                           int longueurMax, const QString &msgBloque,
                                           std::function<QString(const QString &)> verif) {
        QLabel *lbl = new QLabel(libelle);
        lbl->setStyleSheet("color:#5F707D; font-weight:bold; background:transparent;");
        QLabel *err = new QLabel;
        err->setStyleSheet("color:#C0392B; font-size:8pt; background:transparent;");
        err->setWordWrap(true);
        err->hide();
        champ->setStyleSheet(styleChamp);
        champ->setMinimumHeight(34);
        champ->setMaxLength(longueurMax);
        lay->addWidget(lbl);
        lay->addWidget(champ);
        lay->addWidget(err);

        auto majMessage = [err, champ, verif]() {
            const QString v = champ->text().trimmed();
            const QString msg = v.isEmpty() ? QString() : verif(v);
            err->setText(msg);
            err->setVisible(!msg.isEmpty());
        };

        // caractère interdit : il n'est pas écrit, on affiche pourquoi (2,5 s)
        champ->setValidator(new ValidateurAlerte(QRegularExpression(autorise), champ,
            [err, msgBloque, majMessage]() {
                err->setText(msgBloque);
                err->show();
                QTimer::singleShot(2500, err, majMessage);
            }));
        connect(champ, &QLineEdit::textChanged, this, [majMessage](const QString &) { majMessage(); });
    };

    FondWidget *racine = new FondWidget;
    racine->setObjectName("racine");
    QHBoxLayout *principal = new QHBoxLayout(racine);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);

    // ---------------- barre latérale ----------------
    QFrame *side = new QFrame;
    side->setObjectName("side");
    side->setStyleSheet("#side { background:rgba(31,58,77,215); }");
    side->setMinimumWidth(190);
    side->setMaximumWidth(250);
    QVBoxLayout *ls = new QVBoxLayout(side);
    ls->setContentsMargins(12, 16, 12, 14);
    ls->setSpacing(8);

    const QPixmap logoRedim = logo.scaledToWidth(170, Qt::SmoothTransformation);
    ui->label_13->setPixmap(logoRedim);
    ui->label_13->setAlignment(Qt::AlignCenter);
    ui->label_13->setFixedHeight(qMax(60, logoRedim.height() + 4));
    ls->addWidget(ui->label_13);
    ls->addSpacing(14);

    QPushButton *btnEvt = new QPushButton("Événements");
    btnEvt->setMinimumHeight(40);
    btnEvt->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    boutonsMenu.append(btnEvt);
    ls->addWidget(btnEvt);

    QList<QPushButton*> ordre;
    for (const QString &nomMenu : titres)
        for (QPushButton *bm : boutonsMenu)
            if (bm->text().trimmed().toLower().startsWith(nomMenu) && !ordre.contains(bm))
                ordre.append(bm);
    for (QPushButton *bm : ordre) {
        bm->setMinimumHeight(40);
        bm->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        ls->addWidget(bm);
    }
    QPushButton *btnMat = new QPushButton("Matières premières");
    btnMat->setMinimumHeight(40);
    btnMat->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    boutonsMenu.append(btnMat);
    ls->addWidget(btnMat);
    ls->addStretch();

    QLabel *lblUser = new QLabel("r.clientele");
    lblUser->setStyleSheet("color:#FFFFFF; font-weight:bold; background:transparent;");
    QLabel *lblRole = new QLabel("Responsable clientèle");
    lblRole->setStyleSheet("color:#B39B6A; background:transparent;");
    ls->addWidget(lblUser);
    ls->addWidget(lblRole);
    ui->pushButton_13->setText("Déconnexion");
    ui->pushButton_13->setMinimumHeight(36);
    ui->pushButton_13->setStyleSheet(
        "QPushButton { background:transparent; color:#FFFFFF; border:1px solid #3C5A70;"
        "  border-radius:6px; padding:6px; }"
        "QPushButton:hover { background:#2B4F68; }");
    ls->addWidget(ui->pushButton_13);
    principal->addWidget(side);
    side->setVisible(!integre);   // integre : le menu de la fenetre principale suffit

    // styles du menu (texte aligné à gauche)
    styleMenuActif =
        "QPushButton { background:#8B1E2D; color:#FFFFFF; border:none; border-radius:6px;"
        "  padding:8px 14px; text-align:left; font-weight:bold; }";
    styleMenuNormal =
        "QPushButton { background:transparent; color:#E8E2D2; border:none; border-radius:6px;"
        "  padding:8px 14px; text-align:left; }"
        "QPushButton:hover { background:#2B4F68; }";
    for (QPushButton *bm : boutonsMenu)
        if (bm->text().trimmed().toLower() == "client")
            activerMenu(bm);

    // icônes du menu (comme la page Services)
    for (QPushButton *bm : boutonsMenu) {
        const QString tx = bm->text().trimmed().toLower();
        QString icone;
        if (tx.startsWith("événements"))      icone = QString::fromUtf8("\xF0\x9F\x97\x93\xEF\xB8\x8F");   // 🗓️
        else if (tx.startsWith("article"))    icone = QString::fromUtf8("\xF0\x9F\x91\x97");   // 👗
        else if (tx.startsWith("service"))    icone = QString::fromUtf8("\xE2\x9A\x99\xEF\xB8\x8F");   // ⚙️
        else if (tx.startsWith("client"))     icone = QString::fromUtf8("\xF0\x9F\x91\xA5");   // 👥
        else if (tx.startsWith("employ"))     icone = QString::fromUtf8("\xF0\x9F\x91\xA4");   // 👤
        else if (tx.startsWith("matières"))   icone = QString::fromUtf8("\xF0\x9F\xA7\xB5");   // 🧵
        if (!icone.isEmpty()) {
            QString nom = bm->text().trimmed();
            if (tx == "article" || tx == "service" || tx == "client")
                nom += "s";                                   // Articles, Services, Clients
            bm->setText(icone + "  " + nom);
        }
    }

    // ---------------- colonne principale ----------------
    QVBoxLayout *colonne = new QVBoxLayout;
    colonne->setContentsMargins(20, 16, 20, 10);
    colonne->setSpacing(12);
    principal->addLayout(colonne, 1);

    // en-tête
    QHBoxLayout *entete = new QHBoxLayout;
    // titre + sous-titre dans une carte crème (lisible sur la photo de fond)
    QFrame *carteTitre = carte();
    QVBoxLayout *blocTitre = new QVBoxLayout(carteTitre);
    blocTitre->setContentsMargins(18, 8, 18, 8);
    blocTitre->setSpacing(0);
    QLabel *lblTitre = new QLabel("Gestion des clients");
    lblTitre->setStyleSheet("font-family:'Playfair Display'; font-size:20pt; font-weight:bold; color:#1F3A4D;"
                            " background:transparent; border:none;");
    QLabel *lblSous = new QLabel("Fichier clientèle, fidélité et recommandations personnalisées");
    lblSous->setStyleSheet("color:#5F707D; font-weight:bold; font-size:9pt; background:transparent; border:none;");
    blocTitre->addWidget(lblTitre);
    blocTitre->addWidget(lblSous);
    entete->addWidget(carteTitre, 0, Qt::AlignTop);
    entete->addStretch();

    // La date/heure et la ligne « Session ouverte » ne sont plus affichées en haut à droite :
    // les autres modules n'ont pas cet en-tête (le champ reste en interne, caché).
    ui->dateTimeEdit->hide();
    QVBoxLayout *blocDate = new QVBoxLayout;

    // controle d'acces : clavier Arduino -> code d'acces verifie dans la base -> resultat dans la fenetre
    QPushButton *btnAcces = new QPushButton("Contrôle d'accès par code (Arduino)");
    btnAcces->setStyleSheet(btnContour);
    btnAcces->setMinimumHeight(38);
    btnAcces->setCursor(Qt::PointingHandCursor);
    connect(btnAcces, &QPushButton::clicked, this, [this]() {
        AccesDialog dlg(this, [this]() { chargerClients(); });   // +10 points -> tableau relu
        dlg.exec();
    });
    blocDate->addWidget(btnAcces, 0, Qt::AlignTop);
    entete->addLayout(blocDate);
    colonne->addLayout(entete);

    // onglets « Clients | Statistiques » (comme la page des articles)
    const QString styleOnglet =
        "QPushButton { background:transparent; border:none; border-bottom:3px solid transparent;"
        "  color:#1F3A4D; font-weight:bold; padding:8px 24px; }"
        "QPushButton:hover { color:#8B1E2D; }"
        "QPushButton:checked { color:#8B1E2D; border-bottom:3px solid #8B1E2D; }";
    ongletClients = new QPushButton("Clients");
    ongletStats = new QPushButton("Statistiques");
    ongletIA = new QPushButton("Assistant IA");
    ongletBilan = new QPushButton("Bilan");
    for (QPushButton *o : {ongletClients, ongletStats, ongletIA, ongletBilan}) {
        o->setCheckable(true);
        o->setCursor(Qt::PointingHandCursor);
        o->setStyleSheet(styleOnglet);
    }
    ongletClients->setChecked(true);
    QHBoxLayout *ligneOnglets = new QHBoxLayout;
    ligneOnglets->setContentsMargins(0, 0, 0, 0);
    ligneOnglets->setSpacing(0);
    ligneOnglets->addWidget(ongletClients);
    ligneOnglets->addWidget(ongletStats);
    ligneOnglets->addWidget(ongletIA);
    ligneOnglets->addWidget(ongletBilan);
    ligneOnglets->addStretch();
    // bandeau d'onglets sur fond crème (lisible sur la photo de fond)
    QFrame *bandeauOnglets = carte();
    QVBoxLayout *lBandeau = new QVBoxLayout(bandeauOnglets);
    lBandeau->setContentsMargins(10, 0, 10, 0);
    lBandeau->setSpacing(0);
    lBandeau->addLayout(ligneOnglets);
    colonne->addWidget(bandeauOnglets);

    // corps : colonne gauche + fiche client
    QHBoxLayout *corps = new QHBoxLayout;
    corps->setSpacing(14);
    QVBoxLayout *gauche = new QVBoxLayout;
    gauche->setSpacing(12);

    // barre d'outils
    QFrame *barre = carte();
    QHBoxLayout *lb = new QHBoxLayout(barre);
    lb->setContentsMargins(10, 8, 10, 8);
    lb->setSpacing(8);
    ui->lineEditRecherche->clear();   // le .ui contenait un vrai texte qui filtrait tout le tableau
    ui->lineEditRecherche->setPlaceholderText("Rechercher par nom, email ou CIN...");
    ui->lineEditRecherche->setStyleSheet(styleChamp);
    ui->lineEditRecherche->setMinimumHeight(34);
    ui->comboBox->setStyleSheet(QString());   // style commun de l'application (champs Employés)
    ui->comboBox->setMinimumHeight(34);
    ui->pushButton_2->setText("+ Ajouter");
    ui->pushButton_3->setText("Modifier");
    ui->pushButton_4->setText("Supprimer");
    ui->pushButton_5->setText("Export PDF");
    ui->pushButton_2->setStyleSheet(btnPlein);
    ui->pushButton_3->setStyleSheet(btnMarine);
    ui->pushButton_4->setStyleSheet(btnRouge);
    ui->pushButton_5->setStyleSheet(btnPlein);
    lb->addWidget(ui->lineEditRecherche, 1);
    lb->addWidget(ui->comboBox);
    lb->addWidget(ui->pushButton_2);
    lb->addWidget(ui->pushButton_3);
    lb->addWidget(ui->pushButton_4);
    lb->addWidget(ui->pushButton_5);
    gauche->addWidget(barre);

    // tableau
    QFrame *cTable = carte();
    QVBoxLayout *lt = new QVBoxLayout(cTable);
    lt->setContentsMargins(20, 16, 20, 14);
    lt->setSpacing(10);
    lt->addLayout(Charte::enteteCarte(new QLabel("Liste des clients")));
    ui->tableWidget->setMinimumHeight(150);
    ui->tableWidget->verticalHeader()->setDefaultSectionSize(30);
    ui->lblCount->setStyleSheet("color:#5F707D; font-weight:bold; font-size:9pt; background:rgba(255,253,249,215); border-radius:6px; padding:3px 8px;");
    lt->addWidget(ui->tableWidget, 1);
    lt->addWidget(ui->lblCount);
    gauche->addWidget(cTable, 3);

    // répartition + recommandations
    QHBoxLayout *bas = new QHBoxLayout;
    bas->setSpacing(12);

    ui->groupBox_2->setTitle("Répartition par points");
    ui->groupBox_2->setStyleSheet(styleGroupe);
    QVBoxLayout *lg2 = new QVBoxLayout(ui->groupBox_2);
    lg2->setContentsMargins(10, 22, 10, 10);
    diagramme->hide();      // le graphique s'affiche dans la page « Statistiques »
    QLabel *lblResume = new QLabel("—");
    lblResume->setObjectName("lblResumeStats");
    lblResume->setAlignment(Qt::AlignCenter);
    lblResume->setWordWrap(true);
    lblResume->setStyleSheet("color:#1F3A4D; font-size:10pt; background:transparent;");
    QPushButton *btnStats = new QPushButton("Ouvrir les statistiques  ›");
    btnStats->setCursor(Qt::PointingHandCursor);
    btnStats->setMinimumHeight(42);
    btnStats->setStyleSheet(btnMarine);
    connect(btnStats, &QPushButton::clicked, this, [this]() { afficherOnglet(1); });
    lg2->addStretch();
    lg2->addWidget(lblResume);
    lg2->addSpacing(10);
    lg2->addWidget(btnStats);
    lg2->addStretch();
    ui->groupBox_2->hide();          // remplacé par l'onglet « Statistiques »

    QGroupBox *reco = new QGroupBox;
    reco->setStyleSheet(styleGroupe);
    QGridLayout *lr = new QGridLayout(reco);
    lr->setContentsMargins(20, 16, 20, 14);
    lr->setHorizontalSpacing(10);
    lr->setVerticalSpacing(2);
    lr->setColumnStretch(0, 1);
    lr->addLayout(Charte::enteteCarte(new QLabel("Recommandations : Sarra ben ali")), 0, 0, 1, 3);
    lr->setRowMinimumHeight(1, 6);
    struct Reco { QString nom, detail, taux; };
    const Reco recos[] = {
        {"Robe cocktail « New Look »", "Dior 1950 · 3 200 DT", "96 %"},
        {"Robe du soir",               "Givenchy 1950 · 2 600 DT", "91 %"},
        {"Robe corolle",               "Balmain 1950 · 1 950 DT", "84 %"},
        {"Ensemble jupe-veste",        "Dior 1950 · 2 800 DT", "78 %"}
    };
    int ligne = 2;
    for (const Reco &r : recos) {
        QLabel *n = new QLabel(r.nom);
        n->setStyleSheet("color:#1F3A4D; font-weight:bold; background:transparent;");
        QLabel *d = new QLabel(r.detail);
        d->setStyleSheet("color:#5F707D; background:transparent;");
        QPushButton *demo = new QPushButton("Démonstration");
        demo->setStyleSheet(
            "QPushButton { background:#FFFFFF; color:#1F3A4D; border:1px solid #1F3A4D;"
            "  border-radius:7px; padding:5px 12px; font-weight:bold; }"
            "QPushButton:hover { background:#EEF1F4; }");
        const int idxArticle = ligne / 2;
        const int tauxInt = r.taux.section(' ', 0, 0).toInt();
        demo->setCursor(Qt::PointingHandCursor);
        connect(demo, &QPushButton::clicked, this, [this, idxArticle, tauxInt]() {
            Demo3DDialog *d = new Demo3DDialog(idxArticle, tauxInt, this);
            d->show();                      // démonstration 3D de l'article
        });
        QLabel *p = new QLabel(r.taux);
        p->setStyleSheet("color:#1F3A4D; font-weight:bold; background:transparent;");
        lr->addWidget(n, ligne, 0);
        lr->addWidget(d, ligne + 1, 0);
        lr->addWidget(demo, ligne, 1, 2, 1, Qt::AlignVCenter);
        lr->addWidget(p, ligne, 2, 2, 1, Qt::AlignVCenter);
        ligne += 2;
    }
    QLabel *lblStyle = new QLabel("Style : années 50 · budget : 4 000 DT");
    lblStyle->setStyleSheet("color:#5F707D; font-size:8pt; background:transparent;");
    lr->addWidget(lblStyle, ligne, 0, 1, 3);
    bas->addWidget(reco, 1);

    gauche->addLayout(bas, 2);
    corps->addLayout(gauche, 3);

    // ---------------- fiche client ----------------
    ui->groupBox->setStyleSheet(styleGroupe);
    ui->groupBox->setMinimumWidth(300);
    ui->groupBox->setMaximumWidth(430);
    QVBoxLayout *lf = new QVBoxLayout(ui->groupBox);
    lf->setContentsMargins(20, 16, 20, 18);
    lf->setSpacing(4);
    ui->groupBox->setTitle(QString());          // le titre est la ligne « titre + filet » ci-dessous
    QLabel *titreFiche = new QLabel("Fiche client");
    titreFiche->setObjectName("titreFicheClient");
    lf->addLayout(Charte::enteteCarte(titreFiche));
    lf->addSpacing(6);

    ajouterChamp(lf, "Nom", ui->lineEditNom,
                 R"(^[\p{L} '\-]*$)", 40,
                 "Le nom ne peut contenir que des lettres",
                 [](const QString &) { return QString(); });
    editPrenom = new QLineEdit;
    ajouterChamp(lf, "Prénom", editPrenom,
                 R"(^[\p{L} '\-]*$)", 40,
                 "Le prénom ne peut contenir que des lettres",
                 [](const QString &) { return QString(); });
    ajouterChamp(lf, "Email", ui->lineEditEmail,
                 R"(^[A-Za-z0-9._%+\-]*(@[A-Za-z0-9.\-]*)?$)", 60,
                 "Caractère non autorisé dans l'email",
                 [this](const QString &v) {
                     return emailValide(v) ? QString()
                                           : QString("Email incomplet ou invalide (ex : nom@domaine.com)");
                 });
    ajouterChamp(lf, "Téléphone", ui->lineEditTel,
                 R"(^[0-9]*$)", 12,
                 "Le téléphone ne peut contenir que des chiffres",
                 [](const QString &v) {
                     return (v.length() >= 8) ? QString()
                                              : QString("Le téléphone doit contenir 8 à 12 chiffres");
                 });
    ajouterChamp(lf, "CIN", ui->lineEditCin,
                 R"(^[0-9]*$)", 8,
                 "Le CIN ne peut contenir que des chiffres",
                 [](const QString &v) {
                     return (v.length() == 8) ? QString()
                                              : QString("Le CIN doit contenir exactement 8 chiffres");
                 });
    {
        QLabel *lblN = new QLabel("Date de naissance");
        lblN->setStyleSheet("color:#5F707D; font-weight:bold; background:transparent;");
        editNaissance = new QDateEdit;
        editNaissance->setDisplayFormat("dd/MM/yyyy");
        editNaissance->setCalendarPopup(true);
        editNaissance->setMinimumDate(QDate(1949, 12, 31));   // « Non renseignée » ; le choix commence en 1950
        editNaissance->setMaximumDate(QDate::currentDate());
        editNaissance->setSpecialValueText("Non renseignée");
        editNaissance->setDate(editNaissance->minimumDate());
        editNaissance->setMinimumHeight(34);
        editNaissance->setStyleSheet(
            "QDateEdit { background:#FFFFFF; border:1px solid #CDBF9F; border-radius:7px;"
            "  padding:6px 30px 6px 10px; color:#1F3A4D; }"
            "QDateEdit:focus { border:1px solid #B39B6A; }"
            "QDateEdit::drop-down { subcontrol-origin:padding; subcontrol-position:center right;"
            "  width:28px; border:none; background:transparent; }"
            "QDateEdit::down-arrow { image:url(:/images/fleche_bas.png); width:12px; height:7px; }");
        lf->addWidget(lblN);
        lf->addWidget(editNaissance);
    }
    {
        QLabel *lblC = new QLabel("Code d'accès");
        lblC->setStyleSheet("color:#5F707D; font-weight:bold; background:transparent;");
        editCode = new QLineEdit;
        editCode->setReadOnly(true);
        editCode->setPlaceholderText("Généré automatiquement");
        editCode->setMinimumHeight(34);
        editCode->setStyleSheet(
            "QLineEdit { background:#F5F1E8; border:1px solid #CDBF9F; border-radius:7px;"
            "  padding:6px 10px; color:#8B1E2D; font-weight:bold; }");
        lf->addWidget(lblC);
        lf->addWidget(editCode);
    }
    lf->addSpacing(6);


    lf->addStretch();

    // achat d'un article : ajoute des points au client, son niveau suit (Bronze / Argent / Or)
    QPushButton *btnAchat = new QPushButton("Achat d'un article  (+ points)");
    btnAchat->setStyleSheet(btnContour);
    btnAchat->setMinimumHeight(38);
    btnAchat->setCursor(Qt::PointingHandCursor);
    connect(btnAchat, &QPushButton::clicked, this, &ModuleClients::onAchatClicked);
    lf->addWidget(btnAchat);


    QHBoxLayout *lbtn = new QHBoxLayout;
    ui->pushButtonEnregistrer->setText("Enregistrer");
    ui->pushButtonAnnuler->setText("Annuler");
    ui->pushButtonEnregistrer->setStyleSheet(btnPlein);
    ui->pushButtonAnnuler->setStyleSheet(btnContour);
    ui->pushButtonEnregistrer->setMinimumHeight(38);
    ui->pushButtonAnnuler->setMinimumHeight(38);
    lbtn->addWidget(ui->pushButtonEnregistrer, 1);
    lbtn->addWidget(ui->pushButtonAnnuler, 1);
    lf->addLayout(lbtn);

    corps->addWidget(ui->groupBox, 1);
    QWidget *pageListe = new QWidget;
    corps->setContentsMargins(0, 0, 0, 0);
    pageListe->setLayout(corps);

    QWidget *pageStats = new QWidget;
    layStats = new QVBoxLayout(pageStats);
    layStats->setContentsMargins(0, 0, 0, 0);
    layStats->setSpacing(12);

    pagesCentre = new QStackedWidget;
    pagesCentre->addWidget(pageListe);
    pagesCentre->addWidget(pageStats);

    // page « Assistant IA » : la discussion s'ouvre dans la fenêtre, comme Clients et Statistiques
    pageIA = new QWidget;
    layIA = new QVBoxLayout(pageIA);
    layIA->setContentsMargins(0, 0, 0, 0);
    pagesCentre->addWidget(pageIA);

    // page « Bilan » : revenus (services) et depenses (matieres premieres + salaires)
    pageBilan = new BilanPage;
    pagesCentre->addWidget(pageBilan);
    colonne->addWidget(pagesCentre, 1);

    connect(ongletClients, &QPushButton::clicked, this, [this]() { afficherOnglet(0); });
    connect(ongletStats,   &QPushButton::clicked, this, [this]() { afficherOnglet(1); });
    connect(ongletIA,      &QPushButton::clicked, this, [this]() { afficherOnglet(2); });
    connect(ongletBilan,   &QPushButton::clicked, this, [this]() { afficherOnglet(3); });

    // intégration : la nouvelle interface Clients remplit la page "pageClients"
    const auto anciens = ui->centralwidget->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    for (QWidget *w : anciens)
        w->hide();                                   // anciens widgets posés à la main
    QVBoxLayout *layClients = new QVBoxLayout(ui->centralwidget);
    layClients->setContentsMargins(0, 0, 0, 0);
    layClients->addWidget(racine);

    majDiagramme();

    if (integre)
        return;                   // taille et titre : geres par la fenetre principale

    setWindowTitle("Atelier Vintage Couture - Gestion des clients");
    setMinimumSize(900, 600);
    const QRect avail = screen()->availableGeometry();
    resize(qMin(1500, avail.width()), qMin(860, avail.height()));
}

void ModuleClients::activerMenu(QPushButton *actif)
{
    for (QPushButton *b : boutonsMenu)
        b->setStyleSheet(b == actif ? styleMenuActif : styleMenuNormal);
}

ModuleClients::~ModuleClients()
{
    delete ui;
}

bool ModuleClients::emailValide(const QString &email) const
{
    static const QRegularExpression re(
        R"(^[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}$)");
    return re.match(email).hasMatch();
}

void ModuleClients::on_pushButtonEnregistrer_clicked()
{
    const QString nom   = ui->lineEditNom->text().trimmed();
    const QString prenom = editPrenom ? editPrenom->text().trimmed() : QString();
    const QString email = ui->lineEditEmail->text().trimmed();
    const QString tel   = ui->lineEditTel->text().trimmed();
    const QString cin   = ui->lineEditCin->text().trimmed();

    if (nom.isEmpty() || prenom.isEmpty() || email.isEmpty() || tel.isEmpty() || cin.isEmpty()) {
        QMessageBox::warning(this, "Champs manquants", "Veuillez remplir tous les champs.");
        return;
    }
    if (!emailValide(email)) {
        QMessageBox::warning(this, "Email invalide", "Veuillez saisir un email valide.");
        return;
    }
    if (cin.length() != 8 || cin.toInt() == 0) {
        QMessageBox::warning(this, "CIN invalide", "Le CIN doit contenir 8 chiffres.");
        return;
    }

    const bool modification = (modeModif && ligneModif >= 0);
    int id = 0;
    if (modification)
        id = ui->tableWidget->item(ligneModif, 0)->text().mid(1).toInt();

    QDate naissance;
    if (editNaissance && editNaissance->date() != editNaissance->minimumDate())
        naissance = editNaissance->date();

    Client c(id, nom, prenom, email, tel, cin, naissance,
             editCode ? editCode->text().trimmed() : QString());
    const bool ok = modification ? c.modifier() : c.ajouter();
    if (!ok) {
        const QString err = c.derniereErreur();
        if (err.contains("ORA-00001"))
            QMessageBox::warning(this, "Doublon", "Un client avec ce CIN existe déjà.");
        else
            QMessageBox::critical(this, "Erreur", err);
        return;
    }
    chargerClients();
    QMessageBox::information(this, "Succès",
                             modification ? "Client modifié avec succès." : "Client enregistré avec succès.");
    viderChamps();
    modeAjout = false;
    modeModif = false;
    ligneModif = -1;
    definirTitreFiche(ui->groupBox, "Fiche client");
}

void ModuleClients::on_pushButtonAnnuler_clicked()
{


    modeAjout = false;
    modeModif = false;
    ligneModif = -1;
    viderChamps();
    definirTitreFiche(ui->groupBox, "Fiche client");
}



void ModuleClients::viderChamps() {
    ui->lineEditNom->clear();
    if (editPrenom)
        editPrenom->clear();
    ui->lineEditEmail->clear();
    ui->lineEditTel->clear();
    ui->lineEditCin->clear();
    if (editNaissance)
        editNaissance->setDate(editNaissance->minimumDate());
    if (editCode)
        editCode->clear();
    ui->lineEditNom->setFocus();
}

void ModuleClients::on_pushButton_4_clicked()
{
    int row = ui->tableWidget->currentRow();

    if (row < 0) {
        QMessageBox::warning(this, "Aucune sélection",
                             "Veuillez sélectionner un client dans le tableau.");
        return;
    }

    const QString nom = ui->tableWidget->item(row, 1)->text();

    QMessageBox::StandardButton rep = QMessageBox::question(
        this, "Confirmation",
        "Voulez-vous vraiment supprimer le client « " + nom + " » ?",
        QMessageBox::Yes | QMessageBox::No);

    if (rep == QMessageBox::Yes) {
        const int id = ui->tableWidget->item(row, 0)->text().mid(1).toInt();

        Client c(id);
        if (!c.supprimer()) {
            QMessageBox::critical(this, "Erreur", c.derniereErreur());
            return;
        }
        chargerClients();
        QMessageBox::information(this, "Succès", "Client supprimé.");
    }
    majDiagramme();
}

void ModuleClients::rechercherClients(const QString &texte)
{
    const QString recherche = texte.trimmed().toLower();
    int visibles = 0;
    for (int r = 0; r < ui->tableWidget->rowCount(); ++r) {
        bool trouve = recherche.isEmpty();   // champ vide : tout afficher

        // colonnes : 1 = nom, 2 = email, 4 = cin
        const int colonnes[] = {1, 8, 2, 4, 9};
        for (int c : colonnes) {
            QTableWidgetItem *it = ui->tableWidget->item(r, c);
            if (it && it->text().toLower().contains(recherche)) {
                trouve = true;
                break;
            }
        }

        ui->tableWidget->setRowHidden(r, !trouve);
        if (trouve) ++visibles;

    }

    ui->lblCount->setText(QString("%1 clients affichés sur %2")
                              .arg(visibles).arg(ui->tableWidget->rowCount()));


}
void ModuleClients::on_pushButtonOuvrir_clicked()
{
    // infos du formulaire, sinon du client sélectionné dans le tableau
    QString nom   = ui->lineEditNom->text().trimmed();
    QString prenom = editPrenom ? editPrenom->text().trimmed() : QString();
    QString email = ui->lineEditEmail->text().trimmed();
    QString tel   = ui->lineEditTel->text().trimmed();
    QString cin   = ui->lineEditCin->text().trimmed();

    const int row = ui->tableWidget->currentRow();
    if (nom.isEmpty() && row >= 0) {
        auto texte = [&](int c) {
            QTableWidgetItem *it = ui->tableWidget->item(row, c);
            return it ? it->text() : QString();
        };
        nom   = texte(1);
        prenom = texte(8);
        email = texte(2);
        tel   = texte(3);
        cin   = texte(4);
    }

    if (nom.isEmpty()) {
        QMessageBox::warning(this, "Contrat",
                             "Remplissez le formulaire ou sélectionnez un client dans le tableau.");
        return;
    }
    nom = (prenom + " " + nom).trimmed();          // « Prénom Nom » sur le contrat

    const QString fichier = QFileDialog::getSaveFileName(
        this, "Enregistrer le contrat",
        "contrat_" + cin + ".pdf", "Fichiers PDF (*.pdf)");
    if (fichier.isEmpty())
        return;

    const QString html = QString(R"HTML(
<body style="font-family:'Lato','Arial',sans-serif; color:#1F3A4D; font-size:10pt;">

<table width="100%" cellpadding="18" cellspacing="0" bgcolor="#1F3A4D">
<tr>
  <td width="68%" bgcolor="#1F3A4D">
    <span style="font-size:22pt; font-weight:bold; color:#F5F1E8;">ATELIER VINTAGE COUTURE</span><br>
    <span style="font-size:9pt; color:#B39B6A;">ÉLÉGANCE &amp; TRADITION — GESTION DES SERVICES</span>
  </td>
  <td width="32%" align="right" bgcolor="#1F3A4D">
    <table cellpadding="9" cellspacing="0"><tr>
      <td bgcolor="#8B1E2D" align="center">
        <span style="font-size:11pt; font-weight:bold; color:#F5F1E8;">CONTRAT DE SERVICE</span>
      </td></tr></table>
  </td>
</tr>
</table>
<table width="100%" cellpadding="0" cellspacing="0"><tr><td bgcolor="#B39B6A" height="4"></td></tr></table>

<table width="100%" cellpadding="14" cellspacing="0" bgcolor="#F5F1E8"><tr><td>

<table width="58%" cellpadding="14" cellspacing="0" bgcolor="#FFFFFF" style="border:1px solid #DCCFB0;">
<tr><td>
  <table width="100%" cellpadding="0" cellspacing="0"><tr>
    <td><span style="font-size:13pt; font-weight:bold; color:#8B1E2D;">INFORMATIONS CLIENT</span></td>
    <td align="right"><span style="background-color:#F5F1E8; color:#1F3A4D; font-size:9pt;">&nbsp;Client Vérifié&nbsp;</span></td>
  </tr></table>
  <table width="100%" cellpadding="0" cellspacing="0"><tr><td bgcolor="#DCCFB0" height="1"></td></tr></table>
  <p style="margin-top:10px; line-height:170%;">
    Nom &amp; Prénom : <b>%2</b><br>
    Email : <b>%3</b><br>
    Téléphone : <b>%4</b><br>
    N° CIN : <b>%5</b>
  </p>
  <span style="font-size:8pt; color:#B39B6A;">Date du contrat : %1</span>
</td></tr>
</table>

<br>

<table width="100%" cellpadding="14" cellspacing="0" bgcolor="#FFFFFF" style="border:1px solid #DCCFB0;">
<tr><td>
  <span style="font-size:13pt; font-weight:bold; color:#8B1E2D;">CONDITIONS GÉNÉRALES D'EXÉCUTION</span>
  <table width="100%" cellpadding="0" cellspacing="0"><tr><td bgcolor="#DCCFB0" height="1"></td></tr></table>
  <p style="margin-top:10px; line-height:170%;">
    1. <b>Exactitude des informations :</b> Le client garantit la véracité des coordonnées transmises lors de la commande.<br>
    2. <b>Délais et Livraison :</b> L'atelier s'engage à respecter les délais de livraison spécifiés ci-dessus, sauf cas de force majeure.<br>
    3. <b>Politique d'acompte :</b> Tout acompte versé lors de la signature reste définitivement acquis à l'atelier en cas d'annulation.<br>
    4. <b>Garantie Qualité :</b> L'atelier garantit un travail d'artisanat conforme aux standards de la haute couture vintage.<br>
    5. <b>Programme de fidélité :</b> Les points acquis sont strictement personnels et non cessibles à un tiers.
  </p>
</td></tr>
</table>

<br>

<table width="100%" cellpadding="0" cellspacing="12">
<tr>
  <td width="50%" bgcolor="#FFFFFF" style="border:1px solid #DCCFB0;">
    <table width="100%" cellpadding="14" cellspacing="0"><tr><td align="center">
      <b>Signature &amp; Bon pour accord Client</b>
      <br><br>
      <span style="color:#B39B6A;">- - - - - - - - - - - - - - - - - - - - - - - -</span><br>
      <span style="font-size:8pt;">Nom : %2</span>
      <br><br><br>
    </td></tr></table>
  </td>
  <td width="50%" bgcolor="#FFFFFF" style="border:1px solid #DCCFB0;">
    <table width="100%" cellpadding="14" cellspacing="0"><tr><td align="center">
      <b>Pour l'Atelier Vintage Couture</b>
      <br><br>
      <span style="color:#B39B6A;">- - - - - - - - - - - - - - - - - - - - - - - -</span><br>
      <span style="font-size:8pt;">Cachet et signature autorisée</span>
      <br><br><br>
    </td></tr></table>
  </td>
</tr>
</table>

</td></tr></table>
</body>
)HTML")
                             .arg(QDate::currentDate().toString("dd/MM/yyyy"),
                                  nom.toHtmlEscaped(), email.toHtmlEscaped(),
                                  tel.toHtmlEscaped(), cin.toHtmlEscaped());

    QPdfWriter pdf(fichier);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
    pdf.setResolution(96);

    QTextDocument doc;
    doc.setHtml(html);
    doc.setPageSize(QSizeF(pdf.width(), pdf.height()));

    // fond crème sur toute la page
    QTextFrameFormat ff = doc.rootFrame()->frameFormat();
    ff.setBackground(QColor("#F5F1E8"));
    ff.setMargin(0);
    doc.rootFrame()->setFrameFormat(ff);

    // échelle : si le contenu dépasse la page, on le réduit pour tenir sur 1 page
    const qreal hauteurDoc  = doc.size().height();
    const qreal hauteurPage = pdf.height();
    qreal echelle = 1.0;
    if (hauteurDoc > hauteurPage)
        echelle = hauteurPage / hauteurDoc;

    QPainter painter(&pdf);
    painter.fillRect(QRectF(0, 0, pdf.width(), pdf.height()), QColor("#F5F1E8"));
    painter.scale(echelle, echelle);
    doc.drawContents(&painter);
    painter.end();

    QDesktopServices::openUrl(QUrl::fromLocalFile(fichier));
}


void ModuleClients::on_pushButton_13_clicked()
{
    QMessageBox::StandardButton rep = QMessageBox::question(
        this, "Déconnexion",
        "Voulez-vous vraiment vous déconnecter ?",
        QMessageBox::Yes | QMessageBox::No);

    if (rep == QMessageBox::Yes)
        close();
}


void ModuleClients::onAjouterClicked()
{
    modeModif = false;
    ligneModif = -1;
    modeAjout = true;
    viderChamps();                       // vide les champs + focus sur "nom et prenom"
    ui->tableWidget->clearSelection();   // désélectionne la ligne du tableau
    if (editCode)
        editCode->setText(Client::genererCode());   // nouveau code d'accès aléatoire

    definirTitreFiche(ui->groupBox, "Fiche client  (nouveau)");

}
void ModuleClients::onAchatClicked()
{
    const int row = ui->tableWidget->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "Achat d'un article",
                             "Veuillez sélectionner un client dans le tableau.");
        return;
    }
    auto texte = [&](int c) {
        QTableWidgetItem *it = ui->tableWidget->item(row, c);
        return it ? it->text() : QString();
    };
    const int id = texte(0).mid(1).toInt();                       // « C005 » -> 5
    const QString nom = (texte(8) + " " + texte(1)).trimmed();    // prénom + nom

    AchatDialog dlg(id, nom, texte(5).toInt(), texte(6), this);
    dlg.exec();
    if (dlg.achatFait())
        chargerClients();                                         // points et niveau mis à jour
}

void ModuleClients::onModifierClicked()
{
    const int row = ui->tableWidget->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "Aucune sélection",
                             "Veuillez sélectionner un client dans le tableau.");
        return;
    }

    auto texte = [&](int c) {
        QTableWidgetItem *it = ui->tableWidget->item(row, c);
        return it ? it->text() : QString();
    };

    // remplir la fiche avec les coordonnées du client
    ui->lineEditNom->setText(texte(1));
    if (editPrenom)
        editPrenom->setText(texte(8));
    ui->lineEditEmail->setText(texte(2));
    ui->lineEditTel->setText(texte(3));
    ui->lineEditCin->setText(texte(4));
    if (editNaissance) {
        const QDate dn = QDate::fromString(texte(7), "dd/MM/yyyy");
        editNaissance->setDate(dn.isValid() ? dn : editNaissance->minimumDate());
    }
    if (editCode)
        editCode->setText(texte(9));

    modeAjout = false;
    modeModif = true;
    ligneModif = row;

    definirTitreFiche(ui->groupBox, "Fiche client  " + (texte(8) + " " + texte(1)).trimmed() + "  (modification)");
    ui->lineEditNom->setFocus();
}

void ModuleClients::onExporterPdfClicked()
{
    // clients affichés dans le tableau (la recherche et le tri sont respectés)
    QList<int> lignes;
    for (int r = 0; r < ui->tableWidget->rowCount(); ++r)
        if (!ui->tableWidget->isRowHidden(r))
            lignes.append(r);

    if (lignes.isEmpty()) {
        QMessageBox::warning(this, "Export PDF", "Aucun client à exporter.");
        return;
    }

    const QString fichier = QFileDialog::getSaveFileName(
        this, "Exporter la liste des clients",
        "clients_" + QDate::currentDate().toString("yyyyMMdd") + ".pdf",
        "Fichiers PDF (*.pdf)");
    if (fichier.isEmpty())
        return;

    QPdfWriter pdf(fichier);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageOrientation(QPageLayout::Landscape);
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
    pdf.setResolution(96);

    const int premierePage = 13;     // lignes sur la 1re page (avec l'en-tête)
    const int autresPages  = 17;     // lignes sur les pages suivantes
    int nbPages = 1;
    if (lignes.size() > premierePage)
        nbPages += (lignes.size() - premierePage + autresPages - 1) / autresPages;

    auto cellule = [this](int r, int c) {
        QTableWidgetItem *it = ui->tableWidget->item(r, c);
        return it ? it->text().toHtmlEscaped() : QString();
    };

    const QString dateJour = QDate::currentDate().toString("dd/MM/yyyy");

    QPainter painter(&pdf);
    int debut = 0;
    for (int page = 0; page < nbPages; ++page) {
        const int nb  = (page == 0) ? premierePage : autresPages;
        const int fin = qMin(debut + nb, int(lignes.size()));

        QString html = "<body style=\"font-family:'Lato','Arial',sans-serif; color:#1F3A4D; font-size:10pt;\">";

        if (page == 0) {
            html += QString(
                "<table width=\"100%\" cellpadding=\"16\" cellspacing=\"0\" bgcolor=\"#1F3A4D\"><tr>"
                "<td width=\"68%\" bgcolor=\"#1F3A4D\">"
                "<span style=\"font-size:20pt; font-weight:bold; color:#F5F1E8;\">ATELIER VINTAGE COUTURE</span><br>"
                "<span style=\"font-size:9pt; color:#B39B6A;\">ÉLÉGANCE &amp; TRADITION — GESTION DES CLIENTS</span>"
                "</td>"
                "<td width=\"32%\" align=\"right\" bgcolor=\"#1F3A4D\">"
                "<table cellpadding=\"8\" cellspacing=\"0\"><tr><td bgcolor=\"#8B1E2D\" align=\"center\">"
                "<span style=\"font-size:11pt; font-weight:bold; color:#F5F1E8;\">LISTE DES CLIENTS</span>"
                "</td></tr></table></td></tr></table>"
                "<table width=\"100%\" cellpadding=\"0\" cellspacing=\"0\"><tr><td bgcolor=\"#B39B6A\" height=\"4\"></td></tr></table>"
                "<p style=\"margin:10px 4px 8px 4px; color:#5F707D;\">Exporté le <b>%1</b> — <b>%2</b> client(s)</p>")
                .arg(dateJour).arg(lignes.size());
        } else {
            html += "<p style=\"margin:14px 4px 8px 4px; color:#8B1E2D; font-size:12pt;\"><b>Liste des clients (suite)</b></p>";
        }

        html += "<table width=\"100%\" cellpadding=\"7\" cellspacing=\"0\" style=\"border:1px solid #DCCFB0;\">"
                "<tr bgcolor=\"#1F3A4D\">"
                "<td width=\"8%\"><span style=\"color:#FFFFFF;\"><b>ID</b></span></td>"
                "<td width=\"22%\"><span style=\"color:#FFFFFF;\"><b>Nom et prénom</b></span></td>"
                "<td width=\"27%\"><span style=\"color:#FFFFFF;\"><b>Email</b></span></td>"
                "<td width=\"15%\"><span style=\"color:#FFFFFF;\"><b>Téléphone</b></span></td>"
                "<td width=\"12%\"><span style=\"color:#FFFFFF;\"><b>CIN</b></span></td>"
                "<td width=\"8%\" align=\"right\"><span style=\"color:#FFFFFF;\"><b>Points</b></span></td>"
                "<td width=\"8%\" align=\"center\"><span style=\"color:#FFFFFF;\"><b>Niveau</b></span></td>"
                "</tr>";

        for (int i = debut; i < fin; ++i) {
            const int r = lignes.at(i);
            const QString niv = ui->tableWidget->item(r, 6) ? ui->tableWidget->item(r, 6)->text().trimmed().toLower() : QString();
            QString fond = "#F4D9C2", texte = "#8A4B1F";                       // bronze
            if (niv == "or")          { fond = "#F7E3A1"; texte = "#8A6D1F"; }
            else if (niv == "argent") { fond = "#E4E7EB"; texte = "#33414D"; }
            const QString ligneFond = (i % 2 == 0) ? "#FFFFFF" : "#FBF8F1";

            html += QString("<tr bgcolor=\"%1\">"
                            "<td>%2</td><td>%3</td><td>%4</td><td>%5</td><td>%6</td>"
                            "<td align=\"right\">%7</td>"
                            "<td align=\"center\" bgcolor=\"%8\"><span style=\"color:%9;\"><b>%10</b></span></td>"
                            "</tr>")
                        .arg(ligneFond, cellule(r, 0), (cellule(r, 8) + " " + cellule(r, 1)).trimmed(), cellule(r, 2),
                             cellule(r, 3), cellule(r, 4), cellule(r, 5),
                             fond, texte)
                        .arg(cellule(r, 6));
        }
        html += "</table>";
        html += QString("<p align=\"center\" style=\"font-size:8pt; color:#B39B6A; margin-top:10px;\">"
                        "Atelier Vintage Couture — page %1 / %2</p></body>")
                    .arg(page + 1).arg(nbPages);

        QTextDocument doc;
        doc.setHtml(html);
        doc.setPageSize(QSizeF(pdf.width(), pdf.height()));
        QTextFrameFormat ff = doc.rootFrame()->frameFormat();
        ff.setMargin(24);
        doc.rootFrame()->setFrameFormat(ff);

        if (page > 0)
            pdf.newPage();
        painter.fillRect(QRectF(0, 0, pdf.width(), pdf.height()), QColor("#F5F1E8"));
        doc.drawContents(&painter);

        debut = fin;
    }
    painter.end();

    QDesktopServices::openUrl(QUrl::fromLocalFile(fichier));
}

// lit les clients affichés dans le tableau
static QList<ClientInfo> lireClients(QTableWidget *t)
{
    QList<ClientInfo> liste;
    for (int r = 0; r < t->rowCount(); ++r) {
        auto txt = [&](int c) {
            QTableWidgetItem *it = t->item(r, c);
            return it ? it->text().trimmed() : QString();
        };
        ClientInfo ci;
        ci.connu   = true;
        ci.id      = txt(0).mid(1).toInt();
        {
            const QString pre = txt(8);
            ci.nom = pre.isEmpty() ? txt(1) : pre + " " + txt(1);
        }
        ci.email   = txt(2);
        ci.tel     = txt(3);
        ci.cin     = txt(4);
        ci.points  = txt(5).toInt();
        ci.niveau  = txt(6);
        QTableWidgetItem *dn = t->item(r, 7);
        ci.naissance = dn ? dn->data(Qt::UserRole).toDate() : QDate();
        liste.append(ci);
    }
    return liste;
}

void ModuleClients::ouvrirChatbot()
{
    // fenêtre de discussion : le client sélectionné dans le tableau est reconnu d'office
    ChatDialog *dlg = new ChatDialog(lireClients(ui->tableWidget), ui->tableWidget->currentRow(), this);
    dlg->show();
}

void ModuleClients::afficherNotificationAnniversaire(const ClientInfo &c)
{
    QFrame *toast = new QFrame(this);
    toast->setObjectName("toast");
    toast->setStyleSheet("#toast { background:#FFFDF9; border:1px solid #B39B6A; border-radius:14px; }"
                         "QLabel { background:transparent; color:#1F3A4D; }");
    toast->setFixedWidth(380);
    QVBoxLayout *l = new QVBoxLayout(toast);
    l->setContentsMargins(16, 12, 16, 12);
    l->setSpacing(6);

    QLabel *titre = new QLabel("Joyeux anniversaire !");
    titre->setStyleSheet("color:#8B1E2D; font-family:'Playfair Display'; font-size:14pt; font-weight:bold;");
    l->addWidget(titre);

    QLabel *ligne = new QLabel(
        QString("<b>%1</b> — réduction de <b>%2 %</b> sur le prochain achat<br>"
                "<span style='color:#5F707D;'>Code : %3 · valable 7 jours</span>")
            .arg(c.nom.toHtmlEscaped())
            .arg(AssistantIA::reductionAnniversaire(c.niveau))
            .arg(AssistantIA::codeAnniversaire(c)));
    ligne->setWordWrap(true);
    l->addWidget(ligne);

    QPushButton *ok = new QPushButton("OK");
    ok->setCursor(Qt::PointingHandCursor);
    ok->setStyleSheet("QPushButton { background:#8B1E2D; color:#FFFFFF; border:none; border-radius:7px;"
                      "  padding:7px 18px; font-weight:bold; }"
                      "QPushButton:hover { background:#711824; }");
    connect(ok, &QPushButton::clicked, toast, &QObject::deleteLater);
    l->addWidget(ok, 0, Qt::AlignRight);

    toast->adjustSize();
    toast->move(width() - toast->width() - 24, height() - toast->height() - 24);
    toast->show();
    toast->raise();
    QTimer::singleShot(20000, toast, &QObject::deleteLater);   // disparaît toute seule
}

// graphique en barres (même style que la page « Statistiques » des articles)
class GraphiqueBarres : public QWidget
{
public:
    GraphiqueBarres(const QString &titre, const QStringList &noms, const QVector<int> &valeurs,
                    int selection, QWidget *parent = nullptr)
        : QWidget(parent), m_titre(titre), m_noms(noms), m_valeurs(valeurs), m_sel(selection)
    {
        setMinimumHeight(260);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);

        QFont fTitre = font();
        fTitre.setPointSize(11);
        p.setFont(fTitre);
        p.setPen(QColor("#1F3A4D"));
        p.drawText(QRect(0, 8, width(), 24), Qt::AlignCenter, m_titre);

        const int margeG = 44, margeD = 24, margeH = 52, margeB = 40;
        const QRect zone(margeG, margeH, width() - margeG - margeD, height() - margeH - margeB);
        if (zone.width() < 20 || zone.height() < 20 || m_valeurs.isEmpty())
            return;

        int maxVal = 1;
        for (int v : m_valeurs) maxVal = qMax(maxVal, v);
        const int pas = qMax(1, (maxVal + 3) / 4);
        const int ymax = (maxVal / pas + 1) * pas;          // toujours un peu de place au-dessus

        // repères horizontaux + échelle
        QFont fAxe = font();
        fAxe.setPointSize(10);
        p.setFont(fAxe);
        for (int v = 0; v <= ymax; v += pas) {
            const int y = zone.bottom() - int(double(v) * zone.height() / ymax);
            p.setPen(QColor("#ECE4D0"));
            p.drawLine(zone.left(), y, zone.right(), y);
            p.setPen(QColor("#5F707D"));
            p.drawText(QRect(0, y - 9, margeG - 8, 18), Qt::AlignRight | Qt::AlignVCenter, QString::number(v));
        }

        // repères verticaux
        const int n = m_valeurs.size();
        const double cell = double(zone.width()) / n;
        p.setPen(QColor("#F3EDDD"));
        for (int i = 0; i <= n; ++i) {
            const int x = zone.left() + int(i * cell);
            p.drawLine(x, zone.top(), x, zone.bottom());
        }

        // barres + valeurs
        for (int i = 0; i < n; ++i) {
            const int val = m_valeurs[i];
            if (val <= 0) continue;
            const double bw = cell * 0.5;
            const double x = zone.left() + i * cell + (cell - bw) / 2.0;
            const double h = double(val) * zone.height() / ymax;
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(i == m_sel ? "#1F3A4D" : "#8B1E2D"));
            p.drawRect(QRectF(x, zone.bottom() - h, bw, h));

            p.setFont(fAxe);
            if (h >= 26) {
                p.setPen(QColor("#FFFFFF"));
                p.drawText(QRectF(x, zone.bottom() - h, bw, h), Qt::AlignCenter, QString::number(val));
            } else {
                p.setPen(QColor("#1F2933"));
                p.drawText(QRectF(x, zone.bottom() - h - 20, bw, 18), Qt::AlignCenter, QString::number(val));
            }
        }

        // axe + libellés
        p.setPen(QColor("#CDBF9F"));
        p.drawLine(zone.left(), zone.bottom(), zone.right(), zone.bottom());
        QFont fx("Lato", 10);
        p.setFont(fx);
        p.setPen(QColor("#1F2933"));
        for (int i = 0; i < n && i < m_noms.size(); ++i)
            p.drawText(QRectF(zone.left() + i * cell, zone.bottom() + 6, cell, 24),
                       Qt::AlignHCenter | Qt::AlignTop, m_noms[i]);
    }

private:
    QString m_titre;
    QStringList m_noms;
    QVector<int> m_valeurs;
    int m_sel;
};

void ModuleClients::afficherOnglet(int i)
{
    ongletClients->setChecked(i == 0);
    ongletStats->setChecked(i == 1);
    ongletIA->setChecked(i == 2);
    ongletBilan->setChecked(i == 3);
    pagesCentre->setCurrentIndex(i);
    if (i == 1)
        rafraichirStatistiques();
    if (i == 2)
        afficherPageIA();
    if (i == 3)
        pageBilan->rafraichir();
}

void ModuleClients::afficherPageIA()
{
    // la conversation est conservée tant que le client sélectionné et la liste ne changent pas
    const int ligne = ui->tableWidget->currentRow();
    if (chatPage && iaAJour && iaLigne == ligne)
        return;

    delete chatPage;
    chatPage = new ChatDialog(lireClients(ui->tableWidget), ligne, pageIA);
    chatPage->integrer();
    layIA->addWidget(chatPage);
    chatPage->show();
    iaLigne = ligne;
    iaAJour = true;
}

void ModuleClients::rafraichirStatistiques()
{
    if (!layStats)
        return;

    // vide la page avant de la reconstruire
    while (QLayoutItem *it = layStats->takeAt(0)) {
        if (QWidget *w = it->widget()) {
            w->hide();
            w->deleteLater();
        }
        delete it;
    }

    auto tranche = [](int pts) {
        if (pts < 100) return 0;
        if (pts < 200) return 1;
        if (pts < 300) return 2;
        if (pts < 500) return 3;
        return 4;
    };

    const int total = ui->tableWidget->rowCount();
    if (total == 0) {
        QLabel *vide = new QLabel("Aucun client à analyser.");
        vide->setAlignment(Qt::AlignCenter);
        vide->setStyleSheet("color:#5F707D; font-size:12pt; background:transparent;");
        layStats->addWidget(vide, 1);
        return;
    }

    // ---- calculs à partir du tableau ----
    QVector<int> comptes(5, 0);
    long long somme = 0;
    int maxPts = 0;
    int nbOr = 0;
    for (int r = 0; r < total; ++r) {
        QTableWidgetItem *ip = ui->tableWidget->item(r, 5);
        QTableWidgetItem *in = ui->tableWidget->item(r, 6);
        const int pts = ip ? ip->text().toInt() : 0;
        comptes[tranche(pts)]++;
        somme += pts;
        maxPts = qMax(maxPts, pts);
        if (in && in->text().trimmed().toLower() == "or")
            ++nbOr;
    }
    const double moyenne = double(somme) / total;

    int sel = -1;
    const int row = ui->tableWidget->currentRow();
    if (row >= 0 && ui->tableWidget->item(row, 5))
        sel = tranche(ui->tableWidget->item(row, 5)->text().toInt());

    // ---- cartes d'indicateurs : bandeau marine + valeur ----
    // bandeau de la palette du projet (marine, bordeaux, vert, or) ; texte sombre sur le bandeau or
    auto kpi = [](const QString &t, const QString &v, const QString &bandeau, const QString &texte) {
        QFrame *f = new QFrame;
        f->setObjectName("kpi");
        f->setStyleSheet("#kpi { background:#FFFDF9; border:1px solid #EADFD0; border-radius:12px; }");
        QVBoxLayout *l = new QVBoxLayout(f);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(0);
        QLabel *lt = new QLabel(t);
        lt->setStyleSheet(QString("background:%1; color:%2; font-weight:bold; font-size:10pt; padding:6px 14px;"
                                  " border-top-left-radius:11px; border-top-right-radius:11px;")
                              .arg(bandeau, texte));
        QLabel *lv = new QLabel(v);
        lv->setStyleSheet("background:transparent; color:#1F3A4D; font-size:22pt; padding:6px 14px;");
        l->addWidget(lt);
        l->addWidget(lv);
        return f;
    };
    QWidget *rangee = new QWidget;
    QHBoxLayout *kpis = new QHBoxLayout(rangee);
    kpis->setContentsMargins(0, 0, 0, 0);
    kpis->setSpacing(14);
    kpis->addWidget(kpi("Clients au fichier", QString::number(total), "#1F3A4D", "#FFFFFF"), 1);
    kpis->addWidget(kpi("Points moyens", QString::number(moyenne, 'f', 0) + " pts", "#8B1E2D", "#FFFFFF"), 1);
    kpis->addWidget(kpi("Meilleur score", QString::number(maxPts) + " pts", "#4F7857", "#FFFFFF"), 1);
    kpis->addWidget(kpi("Clients niveau Or", QString::number(nbOr), "#C9A66B", "#1F3A4D"), 1);
    layStats->addWidget(rangee);

    // ---- graphique : carte claire sur fond sombre ----
    QFrame *fond = new QFrame;
    fond->setObjectName("sombre");
    fond->setStyleSheet("#sombre { background:#1F3A4D; border-radius:14px; }");
    QVBoxLayout *lf = new QVBoxLayout(fond);
    lf->setContentsMargins(12, 12, 12, 12);
    QFrame *carte = new QFrame;
    carte->setObjectName("carteGraph");
    carte->setStyleSheet("#carteGraph { background:#FFFDF9; border-radius:10px; }");
    QVBoxLayout *lcg = new QVBoxLayout(carte);
    lcg->setContentsMargins(8, 8, 8, 8);
    GraphiqueBarres *graph = new GraphiqueBarres(
        "Clients par tranche de points",
        {"0 – 99", "100 – 199", "200 – 299", "300 – 499", "500 et +"}, comptes, sel);
    lcg->addWidget(graph);
    lf->addWidget(carte);
    layStats->addWidget(fond, 1);
}

void ModuleClients::majDiagramme()
{
    auto tranche = [](int pts) {
        if (pts < 100) return 0;
        if (pts < 200) return 1;
        if (pts < 300) return 2;
        if (pts < 500) return 3;
        return 4;
    };

    QVector<int> comptes(5, 0);
    for (int r = 0; r < ui->tableWidget->rowCount(); ++r) {
        QTableWidgetItem *it = ui->tableWidget->item(r, 5);
        if (it)
            comptes[tranche(it->text().toInt())]++;
    }

    int sel = -1;
    const int row = ui->tableWidget->currentRow();
    if (row >= 0 && ui->tableWidget->item(row, 5))
        sel = tranche(ui->tableWidget->item(row, 5)->text().toInt());

    diagramme->setDonnees(comptes, sel);

    if (pagesCentre && pagesCentre->currentIndex() == 1)
        rafraichirStatistiques();

    // résumé affiché sur la carte « Répartition par points »
    if (QLabel *l = ui->groupBox_2->findChild<QLabel*>("lblResumeStats")) {
        const int total = ui->tableWidget->rowCount();
        long long somme = 0;
        for (int r = 0; r < total; ++r)
            if (ui->tableWidget->item(r, 5))
                somme += ui->tableWidget->item(r, 5)->text().toInt();
        const double moyenne = total ? double(somme) / total : 0.0;
        l->setText(QString("%1 client(s)\nMoyenne : %2 points").arg(total).arg(moyenne, 0, 'f', 0));
    }
}

void DiagrammeWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QStringList noms = {"0-99", "100-199", "200-299", "300-499", "500+"};
    int maxVal = 4;
    for (int v : comptes) maxVal = qMax(maxVal, v);

    const int margeG = 30, margeB = 25, margeH = 10, margeD = 10;
    const QRect zone(margeG, margeH, width() - margeG - margeD,
                     height() - margeH - margeB);

    // lignes de repère
    p.setPen(QColor("#DCCFB0"));
    for (int i = 0; i <= 4; ++i) {
        const int y = zone.bottom() - i * zone.height() / 4;
        p.drawLine(zone.left(), y, zone.right(), y);
        p.setPen(QColor("#1F3A4D"));
        p.drawText(0, y - 8, margeG - 5, 16, Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(i * maxVal / 4));
        p.setPen(QColor("#DCCFB0"));
    }

    // barres
    const int n = comptes.size();
    const int largeurCase = zone.width() / n;
    const int largeurBarre = largeurCase * 6 / 10;

    for (int i = 0; i < n; ++i) {
        const int h = comptes[i] * zone.height() / maxVal;
        const QRect barre(zone.left() + i * largeurCase + (largeurCase - largeurBarre) / 2,
                          zone.bottom() - h, largeurBarre, h);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(i == trancheSel ? "#8B1E2D" : "#1F3A4D"));
        p.drawRoundedRect(barre, 3, 3);

        p.setPen(QColor("#1F3A4D"));
        p.drawText(barre.left() - 10, barre.top() - 16, largeurBarre + 20, 14,
                   Qt::AlignCenter, QString::number(comptes[i]));
        p.drawText(zone.left() + i * largeurCase, zone.bottom() + 4, largeurCase, 16,
                   Qt::AlignCenter, noms[i]);
    }
}



void ModuleClients::trierClients()
{
    for (int r = 0; r < ui->tableWidget->rowCount(); ++r) {
        QTableWidgetItem *ip = ui->tableWidget->item(r, 5);
        QTableWidgetItem *in = ui->tableWidget->item(r, 6);
        if (!ip || !in) continue;

        const QString pts = ip->text();
        const QString niv = in->text();

        ItemTri *p = new ItemTri(pts);
        p->setData(Qt::UserRole, pts.toInt());
        ui->tableWidget->setItem(r, 5, p);

        ItemTri *n = new ItemTri(niv);
        n->setData(Qt::UserRole, rangNiveau(niv));
        ui->tableWidget->setItem(r, 6, n);
    }

    const bool parNiveau = ui->comboBox->currentText().toLower().contains("niveau");
    ui->tableWidget->sortItems(parNiveau ? 6 : 5, Qt::DescendingOrder);
    ui->tableWidget->scrollToTop();
    colorerNiveaux(ui->tableWidget);
}

void ModuleClients::chargerClients()
{
    iaAJour = false;                 // la page Assistant IA relira la liste des clients
    ui->tableWidget->setRowCount(0);

    QSqlQuery q;
    if (!Client::afficher(q))  {
        QMessageBox::critical(this, "Base de données", q.lastError().text());
        return;
    }

    while (q.next()) {
        const int r = ui->tableWidget->rowCount();
        ui->tableWidget->insertRow(r);

        ui->tableWidget->setItem(r, 0, new QTableWidgetItem(
                                           QString("C%1").arg(q.value(0).toInt(), 3, 10, QChar('0'))));
        ui->tableWidget->setItem(r, 1, new QTableWidgetItem(q.value(1).toString()));
        ui->tableWidget->setItem(r, 2, new QTableWidgetItem(q.value(2).toString()));
        ui->tableWidget->setItem(r, 3, new QTableWidgetItem(q.value(3).toString()));
        ui->tableWidget->setItem(r, 4, new QTableWidgetItem(q.value(4).toString()));

        const int pts = q.value(5).toInt();
        auto *ip = new ItemTri(QString::number(pts));
        ip->setData(Qt::UserRole, pts);
        ui->tableWidget->setItem(r, 5, ip);

        const QString niv = q.value(6).toString();
        auto *in = new ItemTri(niv);
        in->setData(Qt::UserRole, rangNiveau(niv));
        ui->tableWidget->setItem(r, 6, in);

        const QDate dn = q.value(7).toDate();
        auto *inaiss = new QTableWidgetItem(dn.isValid() ? dn.toString("dd/MM/yyyy") : QString());
        inaiss->setData(Qt::UserRole, dn);
        ui->tableWidget->setItem(r, 7, inaiss);
        ui->tableWidget->setItem(r, 8, new QTableWidgetItem(q.value(8).toString()));
        ui->tableWidget->setItem(r, 9, new QTableWidgetItem(q.value(9).toString()));
    }
    colorerNiveaux(ui->tableWidget);
    const int total = ui->tableWidget->rowCount();
    ui->lblCount->setText(QString("%1 clients affichés sur %2").arg(total).arg(total));
    majDiagramme();
}

}  // namespace Cli
