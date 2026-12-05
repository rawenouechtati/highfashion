#include "materialsstandalonewindow.h"
#include <QHBoxLayout>
#include <QTabBar>
#include <QEvent>
#include <QPainter>
#include <QIcon>
#include <QPixmap>
#include "ui_materialsstandalonewindow.h"
#include "Pages.h"
#include <QCloseEvent>
#include <QDialog>
#include <QDir>
#include <QLabel>
#include <QVBoxLayout>
#include <QMessageBox>
#include <QStandardPaths>
#include <QTimer>
#include <QFile>

MaterialsStandaloneWindow::MaterialsStandaloneWindow(const QString &dbPath, QWidget *parent, bool embeddedMode)
    : QMainWindow(parent), ui(new Ui::MaterialsStandaloneWindow), db_(new Database(this))
{
    ui->setupUi(this);
    QFile styleFile(":/matieres/Standalone/materials.qss");
    if (styleFile.open(QIODevice::ReadOnly))
        setStyleSheet(QString::fromUtf8(styleFile.readAll()));
    setMinimumSize(embeddedMode ? QSize(0, 0) : QSize(1050, 680));
    ui->brand->setObjectName("brand");
    ui->sidebar->setObjectName("sidebar");
    ui->centralwidget->setObjectName("central");

    // --- logo en haut à gauche de la barre latérale (Atelier Vintage Couture)
    auto *logo = new QLabel;
    logo->setObjectName("logo");
    logo->setAlignment(Qt::AlignCenter);
    logo->setPixmap(QPixmap(":/matieres/images/logo_atelier.png")
                        .scaledToWidth(188, Qt::SmoothTransformation));
    logo->setToolTip("Atelier Vintage Couture — Élégance & Tradition");
    ui->sidebar->setFixedWidth(208);                // un peu plus large pour que le logo reste lisible
    ui->sidebarLayout->insertWidget(0, logo);
    setWindowIcon(QIcon(":/matieres/images/icone_atelier.png"));

    // --- photo d'arrière-plan : dessinée derrière toute la fenêtre (cf. maquette « Gestion des services »)
    fond_ = QPixmap(":/matieres/images/fond_atelier.jpg");
    ui->centralwidget->installEventFilter(this);

    // --- base de données : Oracle via ODBC (DSN de l’équipe défini dans connection.cpp).
    //     Variable GMP_DB (tests) : « :memory: » ou un fichier .sqlite pour utiliser SQLite à la place.
    QString path = dbPath;
    if (path.isEmpty()) path = Database::defaultTarget();
    QString error;
    if (!db_->open(path, &error)) {
        QMessageBox::critical(this, "Base de données",
                              "Impossible d'ouvrir la base de données :\n" + error +
                                  "\n\nL'application utilisera une base temporaire (les données ne seront pas conservées).");
        db_->open(":memory:", &error);
    }

    // --- pages : 4 onglets (Catégories + Fournisseurs partagent un même onglet ; Notifications s'ouvre en fenêtre)
    dashboard_ = new DashboardPage(db_);
    materials_ = new MaterialsPage(db_);
    movements_ = new MovementsPage(db_);
    categories_ = new CategoriesPage(db_);
    suppliers_ = new SuppliersPage(db_);
    notifications_ = new NotificationsPage(db_);
    notifications_->setParent(this);   // affichée seulement dans la fenêtre « Notifications »
    notifications_->hide();

    auto *reference = new QWidget;
    auto *refLayout = new QVBoxLayout(reference);
    refLayout->setContentsMargins(0, 0, 0, 0);
    refLayout->setSpacing(0);
    refLayout->addWidget(categories_, 1);
    refLayout->addWidget(suppliers_, 1);

    tabs_ = new QTabWidget;
    tabs_->setObjectName("sections");
    tabs_->setDocumentMode(true);
    tabs_->addTab(dashboard_, "Tableau de bord");
    tabs_->addTab(materials_, "Matières premières");
    tabs_->addTab(movements_, "Mouvements de stock");
    tabs_->addTab(reference, "Catégories et fournisseurs");
    tabs_->tabBar()->hide();      // plus d'onglets : on change de section avec les boutons de la page Matières premières

    // Conteneur : un bouton « Retour » (visible hors de la page Matières premières) au-dessus des sections
    auto *holder = new QWidget;
    auto *holderLayout = new QVBoxLayout(holder);
    holderLayout->setContentsMargins(0, 0, 0, 0);
    holderLayout->setSpacing(0);
    auto *backBar = new QWidget;
    auto *backLayout = new QHBoxLayout(backBar);
    backLayout->setContentsMargins(16, 10, 16, 0);
    auto *back = new QPushButton("◀  Matières premières");
    back->setCursor(Qt::PointingHandCursor);
    back->setMinimumHeight(32);
    backLayout->addWidget(back);
    backLayout->addStretch();
    holderLayout->addWidget(backBar);
    holderLayout->addWidget(tabs_, 1);
    ui->stack->addWidget(holder);
    connect(back, &QPushButton::clicked, this, [this] { showPage(PgMaterials); });
    connect(tabs_, &QTabWidget::currentChanged, this, [backBar](int i) { backBar->setVisible(i != PgMaterials); });

    if (embeddedMode) {
        ui->sidebar->hide();
        ui->rootLayout->removeWidget(ui->stack);
        embeddedView_ = new QWidget(this);
        embeddedView_->setObjectName("central");
        embeddedView_->setStyleSheet(styleSheet());
        auto *embeddedLayout = new QVBoxLayout(embeddedView_);
        embeddedLayout->setContentsMargins(0, 0, 0, 0);
        embeddedLayout->setSpacing(0);
        ui->stack->setParent(embeddedView_);
        embeddedLayout->addWidget(ui->stack);
        embeddedView_->installEventFilter(this);
    }

    const QVector<PageBase *> pages = {dashboard_, materials_, categories_, suppliers_, movements_, notifications_};
    for (PageBase *p : pages) {
        connect(p, &PageBase::message, this, &MaterialsStandaloneWindow::showToast);
        connect(p, &PageBase::navigate, this, &MaterialsStandaloneWindow::showPage);
        connect(p, &PageBase::openMaterial, this, [this](const QString &id) {
            showPage(PgMaterials);
            materials_->selectMaterial(id);
        });
        connect(p, &PageBase::restock, this, [this](const QString &id) {
            showPage(PgMovements);
            movements_->prefill(id, "Entrée");
        });
    }

    // --- barre latérale : une seule entrée « Matières premières » ; les sections sont des onglets
    ui->navMaterials->setCursor(Qt::PointingHandCursor);
    ui->navMaterials->setChecked(true);
    connect(ui->navMaterials, &QPushButton::clicked, this, [this] { ui->navMaterials->setChecked(true); });

    // --- zone de notifications flottantes (coin inférieur droit)
    toastHost_ = new QWidget(embeddedView_ ? embeddedView_ : ui->centralwidget);
    toastHost_->setAttribute(Qt::WA_TransparentForMouseEvents);
    toastLayout_ = new QVBoxLayout(toastHost_);
    toastLayout_->setContentsMargins(0, 0, 0, 0);
    toastLayout_->setSpacing(6);
    toastLayout_->addStretch();

    // --- notifications du système : une icône dans la zone de notification de Windows
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        tray_ = new QSystemTrayIcon(windowIcon(), this);
        tray_->setToolTip("Gestion des matières premières");
        connect(tray_, &QSystemTrayIcon::messageClicked, this, [this] {
            if (embeddedView_) {
                emit notificationActivated();
            } else {
                showNormal();
                raise();
                activateWindow();
                showNotifications();
            }
        });
        tray_->show();
    }
    connect(db_, &Database::alertsCreated, this, &MaterialsStandaloneWindow::onAlertsCreated);
    showPage(PgMaterials);        // page d'accueil : Matières premières
    backBar->setVisible(false);
}

MaterialsStandaloneWindow::~MaterialsStandaloneWindow() { delete ui; }

void MaterialsStandaloneWindow::showPage(int index)
{
    if (index == PgNotifications) {   // la liste des alertes s'ouvre dans une fenêtre
        QDialog dlg(embeddedView_ ? embeddedView_ : this);
        dlg.setWindowTitle("Notifications");
        dlg.resize(980, 460);
        auto *l = new QVBoxLayout(&dlg);
        l->setContentsMargins(0, 0, 0, 0);
        l->addWidget(notifications_);
        notifications_->show();
        dlg.exec();
        notifications_->setParent(this);   // reprend la page avant la destruction de la fenêtre
        notifications_->hide();
        return;
    }
    if (index < 0 || index >= tabs_->count()) return;
    tabs_->setCurrentIndex(index);
}

void MaterialsStandaloneWindow::showNotifications()
{
    showPage(PgNotifications);
}

void MaterialsStandaloneWindow::onAlertsCreated(const QVector<Alert> &created)
{
    if (tray_ && !created.isEmpty()) {   // notification du système (centre de notifications de Windows)
        QStringList lignes;
        for (int i = 0; i < created.size() && i < 4; ++i)
            lignes << QString("%1 — %2 %3 (seuil %4)").arg(created[i].nom, Stock::fmtNum(created[i].quantite),
                                                          created[i].unite, Stock::fmtNum(created[i].seuil));
        if (created.size() > 4) lignes << QString("… et %1 autre(s)").arg(created.size() - 4);
        tray_->showMessage(created.size() == 1 ? "Alerte de stock" : QString("%1 alertes de stock").arg(created.size()),
                           lignes.join("\n"), QSystemTrayIcon::Warning, 10000);
    }
    for (int i = 0; i < created.size() && i < 3; ++i) {
        const Alert &a = created[i];
        showToast(QString("Alerte : %1 — %2 %3 (seuil %4)")
                      .arg(a.nom, Stock::fmtNum(a.quantite), a.unite, Stock::fmtNum(a.seuil)), "warn");
    }
    if (created.size() > 3) showToast(QString("… et %1 autre(s) alerte(s).").arg(created.size() - 3), "warn");
}

void MaterialsStandaloneWindow::showToast(const QString &text, const QString &type)
{
    while (toastLayout_->count() > 5) {   // pas plus de 4 messages à la fois
        QLayoutItem *it = toastLayout_->takeAt(1);
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }
    auto *label = new QLabel(text, toastHost_);
    label->setObjectName("toast");
    label->setProperty("type", type);
    label->setWordWrap(true);
    label->setFixedWidth(380);
    label->ensurePolished();
    // heightForWidth ignore le remplissage (padding) de la feuille de style : 28 px horizontaux, 18 px verticaux
    label->setMinimumHeight(label->heightForWidth(380 - 28) + 18);
    toastLayout_->addWidget(label);
    toastHost_->raise();
    QTimer::singleShot(3800, label, &QWidget::deleteLater);
}

void MaterialsStandaloneWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    QWidget *background = embeddedView_ ? embeddedView_ : ui->centralwidget;
    const QRect c = background->rect();
    toastHost_->setGeometry(c.width() - 394, 0, 380, c.height() - 14);
    toastHost_->raise();
}

// Photo de fond : « cover » (remplit toute la fenêtre sans déformer), puis un voile crème sur la zone des pages
// pour que les tableaux et les formulaires restent lisibles. La barre latérale est un voile marine translucide.
bool MaterialsStandaloneWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == embeddedView_ && event->type() == QEvent::Resize && toastHost_) {
        const QRect c = embeddedView_->rect();
        toastHost_->setGeometry(c.width() - 394, 0, 380, c.height() - 14);
        toastHost_->raise();
    }
    if ((watched == ui->centralwidget || watched == embeddedView_) && event->type() == QEvent::Paint && !fond_.isNull()) {
        QWidget *w = qobject_cast<QWidget *>(watched);
        const QSize sz = w->size();
        if (fondAjuste_.size() != sz * w->devicePixelRatioF()) {
            const qreal dpr = w->devicePixelRatioF();
            QPixmap scaled = fond_.scaled(sz * dpr, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            const QRect crop((scaled.width() - sz.width() * dpr) / 2, (scaled.height() - sz.height() * dpr) / 2,
                             sz.width() * dpr, sz.height() * dpr);
            fondAjuste_ = scaled.copy(crop);
            fondAjuste_.setDevicePixelRatio(dpr);
        }
        QPainter p(w);
        p.drawPixmap(0, 0, fondAjuste_);
        const int side = (embeddedView_ && w == embeddedView_) ? 0 : ui->sidebar->width();
        p.fillRect(QRect(side, 0, sz.width() - side, sz.height()), QColor(245, 241, 232, 105));   // voile crème
    }
    return QMainWindow::eventFilter(watched, event);
}

void MaterialsStandaloneWindow::closeEvent(QCloseEvent *event)
{
    emit returnToHighFashion();
    QMainWindow::closeEvent(event);
}
