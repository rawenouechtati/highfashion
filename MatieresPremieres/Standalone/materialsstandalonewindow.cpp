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

    auto *logo = new QLabel;
    logo->setObjectName("logo");
    logo->setAlignment(Qt::AlignCenter);
    logo->setPixmap(QPixmap(":/matieres/images/logo_atelier.png")
                        .scaledToWidth(188, Qt::SmoothTransformation));
    logo->setToolTip("Atelier Vintage Couture — Élégance & Tradition");
    ui->sidebar->setFixedWidth(208);
    ui->sidebarLayout->insertWidget(0, logo);
    setWindowIcon(QIcon(":/matieres/images/icone_atelier.png"));

    fond_ = QPixmap(":/matieres/images/fond_atelier.jpg");
    ui->centralwidget->installEventFilter(this);

    QString path = dbPath;
    if (path.isEmpty()) path = Database::defaultTarget();
    QString error;
    if (!db_->open(path, &error)) {
        QMessageBox::critical(this, "Base de données",
                              "Impossible d'ouvrir la base de données :\n" + error +
                                  "\n\nL'application utilisera une base temporaire (les données ne seront pas conservées).");
        db_->open(":memory:", &error);
    }

    dashboard_ = new DashboardPage(db_);
    materials_ = new MaterialsPage(db_);
    movements_ = new MovementsPage(db_);
    notifications_ = new NotificationsPage(db_);
    notifications_->setParent(this);
    notifications_->hide();

    tabs_ = new QTabWidget;
    tabs_->setObjectName("sections");
    tabs_->setDocumentMode(true);
    tabs_->addTab(dashboard_, "Tableau de bord");
    tabs_->addTab(materials_, "Matières premières");
    tabs_->addTab(movements_, "Mouvements de stock");
    tabs_->tabBar()->hide();

    auto *holder = new QWidget;
    auto *holderLayout = new QVBoxLayout(holder);
    holderLayout->setContentsMargins(0, 0, 0, 0);
    holderLayout->setSpacing(0);
    auto *backBar = new QWidget;
    auto *backLayout = new QHBoxLayout(backBar);
    backLayout->setContentsMargins(14, 12, 14, 0);
    auto *back = new QPushButton("Retour aux matières premières");
    back->setProperty("variant", "outline");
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

    const QVector<PageBase *> pages = {dashboard_, materials_, movements_, notifications_};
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

    ui->navMaterials->setCursor(Qt::PointingHandCursor);
    ui->navMaterials->setChecked(true);
    connect(ui->navMaterials, &QPushButton::clicked, this, [this] { ui->navMaterials->setChecked(true); });

    toastHost_ = new QWidget(embeddedView_ ? embeddedView_ : ui->centralwidget);
    toastHost_->setAttribute(Qt::WA_TransparentForMouseEvents);
    toastLayout_ = new QVBoxLayout(toastHost_);
    toastLayout_->setContentsMargins(0, 0, 0, 0);
    toastLayout_->setSpacing(6);
    toastLayout_->addStretch();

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
    showPage(PgMaterials);
    backBar->setVisible(false);
}

MaterialsStandaloneWindow::~MaterialsStandaloneWindow() { delete ui; }

void MaterialsStandaloneWindow::showPage(int index)
{
    if (index == PgNotifications) {
        QDialog dlg(embeddedView_ ? embeddedView_ : this);
        dlg.setWindowTitle("Notifications");
        dlg.resize(980, 460);
        auto *l = new QVBoxLayout(&dlg);
        l->setContentsMargins(0, 0, 0, 0);
        l->addWidget(notifications_);
        notifications_->show();
        dlg.exec();
        notifications_->setParent(this);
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
    if (tray_ && !created.isEmpty()) {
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
    while (toastLayout_->count() > 5) {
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

bool MaterialsStandaloneWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == embeddedView_ && event->type() == QEvent::Resize && toastHost_) {
        const QRect c = embeddedView_->rect();
        toastHost_->setGeometry(c.width() - 394, 0, 380, c.height() - 14);
        toastHost_->raise();
    }
    if ((watched == ui->centralwidget || watched == embeddedView_) && event->type() == QEvent::Paint && !fond_.isNull()
        && !qobject_cast<QWidget *>(watched)->property("fondExterne").toBool()) {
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
        p.fillRect(QRect(side, 0, sz.width() - side, sz.height()), QColor(245, 241, 232, 105));
    }
    return QMainWindow::eventFilter(watched, event);
}

void MaterialsStandaloneWindow::closeEvent(QCloseEvent *event)
{
    emit returnToHighFashion();
    QMainWindow::closeEvent(event);
}
