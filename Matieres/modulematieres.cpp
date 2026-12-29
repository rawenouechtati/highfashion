#include "modulematieres.h"
#include "../MatieresPremieres/Pages.h"
#include "../MatieresPremieres/Stock.h"

#include <QHBoxLayout>
#include <QDialog>
#include <QFrame>
#include <QResizeEvent>
#include <QTimer>

namespace Mat {

// Restore the materials module's original marine-and-cream palette.
static const char *kStyle = R"QSS(
QWidget#matRoot, QWidget#page, QWidget#scrollInner, QWidget#matErreur { background: #f5f3ef; }
* { font-family: "Lato", "Segoe UI", "Noto Sans", "DejaVu Sans", sans-serif; font-size: 9pt; color: #1d2b36; }
QScrollArea { background: transparent; border: 0; }
QToolTip { background: #fffdf6; color: #1d2b36; border: 1px solid #17375e; }
QLabel#h1 { font-size: 17pt; font-weight: 700; color: #17375e; }
QLabel#formTitle { font-size: 13pt; font-weight: 700; color: #17375e; }
QLabel#panelTitle { font-size: 10.5pt; font-weight: 700; color: #17375e; }
QLabel#hint, QLabel#muted { color: #5d6b75; font-size: 8.5pt; }
QLabel#muted { font-style: italic; }
QLabel#fieldLabel { font-weight: 700; }
QLabel#err { color: #b3261e; font-size: 8pt; }
QLabel#note { background: #fbf1cd; border: 1px solid #b9a45a; padding: 5px 10px; }
QLabel#mvInfo { background: #ffffff; border: 1px solid #e3e0da; padding: 6px 8px; }
QLabel#mvInfo[invalid="true"] { color: #b3261e; border-color: #b3261e; }
QFrame#panel { background: #f5f3ef; border: 1px solid #e3e0da; }
QFrame#panel QLabel { background: transparent; }
QFrame#kpi { background: #ffffff; border: 1px solid #17375e; }
QLabel#kpiHead { background: #17375e; color: white; padding: 4px 8px; font-weight: 600; }
QLabel#kpiValue { font-size: 16pt; font-weight: 700; padding: 6px 8px 0 8px; background: transparent; }
QLabel#kpiSub { color: #5d6b75; padding: 2px 8px 6px 8px; background: transparent; }
QPushButton { background: #17375e; color: white; border: 0; border-radius: 3px; padding: 5px 14px; min-height: 16px; }
QPushButton:hover { background: #2c527f; }
QPushButton:pressed { background: #102a49; }
QPushButton[variant="red"] { background: #9b2335; }
QPushButton[variant="red"]:hover { background: #831c2c; }
QPushButton[variant="light"] { background: #ece8e0; color: #1d2b36; border: 1px solid #d9d5ce; }
QPushButton[variant="light"]:hover { background: #e2ddd2; }
QPushButton:focus { border: 1px solid #f0b429; }
QPushButton#banner { background: #f9e3e1; color: #8a1f17; border: 1px solid #c0392b; border-radius: 2px; text-align: left; padding: 4px 10px; }
QPushButton#banner:hover { background: #f5d3d0; }
QLineEdit, QComboBox, QDateEdit, QSpinBox, QDoubleSpinBox, QPlainTextEdit { background: white; border: 1px solid #b8b3a8; border-radius: 2px; padding: 2px 6px; min-height: 18px; selection-background-color: #17375e; selection-color: white; }
QLineEdit:focus, QComboBox:focus, QDateEdit:focus, QSpinBox:focus, QPlainTextEdit:focus { border: 1px solid #2c527f; }
QLineEdit[readOnly="true"] { background: #ece8e0; }
QLineEdit[invalid="true"], QComboBox[invalid="true"], QDateEdit[invalid="true"], QPlainTextEdit[invalid="true"] { border: 1px solid #b3261e; background: #fff3f1; }
QComboBox QAbstractItemView { background: white; selection-background-color: #dce9f7; selection-color: #1d2b36; }
QRadioButton { background: transparent; spacing: 6px; }
QRadioButton::indicator { width: 12px; height: 12px; border-radius: 7px; border: 1px solid #5d6b75; background: white; }
QRadioButton::indicator:checked { border-color: #17375e; background: qradialgradient(cx:0.5, cy:0.5, radius:0.5, fx:0.5, fy:0.5, stop:0 #9b2335, stop:0.55 #9b2335, stop:0.65 white, stop:1 white); }
QComboBox::drop-down, QDateEdit::drop-down { border: 0; width: 20px; subcontrol-origin: padding; subcontrol-position: center right; }
QTableView, QTableWidget { font-size: 8.5pt; background: #ffffff; border: 1px solid #17375e; gridline-color: #ece8e0; selection-background-color: #dce9f7; selection-color: #1d2b36; }
QTableView::item, QTableWidget::item { padding: 2px 4px; border-bottom: 1px solid #ece8e0; }
QTableView::item:hover, QTableWidget::item:hover { background: #f2f6fb; }
QTableView::item:selected, QTableWidget::item:selected { background: #dce9f7; }
QHeaderView { background: #17375e; }
QHeaderView::section { font-size: 8.5pt; background: #17375e; color: white; padding: 4px 6px; border: 0; border-right: 1px solid #35566e; font-weight: 600; }
QTableCornerButton::section { background: #17375e; border: 0; }
QScrollBar:vertical { background: #ece8e0; width: 12px; margin: 0; }
QScrollBar::handle:vertical { background: #c9c4bb; min-height: 24px; border-radius: 3px; margin: 2px; }
QScrollBar:horizontal { background: #ece8e0; height: 12px; margin: 0; }
QScrollBar::handle:horizontal { background: #c9c4bb; min-width: 24px; border-radius: 3px; margin: 2px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QLabel#toast { color: white; padding: 9px 14px; border-radius: 3px; }
QLabel#toast[type="ok"] { background: #2e7d32; }
QLabel#toast[type="err"] { background: #b3261e; }
QLabel#toast[type="warn"] { background: #b86e00; }
QLabel#toast[type="info"] { background: #17375e; }
QMessageBox, QDialog { background: #f5f3ef; }
QMessageBox QLabel, QDialog QLabel { background: transparent; }
QTabWidget#sections::pane, QTabWidget#sections QTabBar { border: 0; background: #f5f3ef; }
QTabBar::tab { background: transparent; color: #17375e; padding: 9px 16px; margin-right: 2px; border: 0; border-bottom: 3px solid transparent; font-weight: 600; }
QTabBar::tab:hover { background: #ece8e0; }
QTabBar::tab:selected { color: #9b2335; border-bottom: 3px solid #9b2335; }
)QSS";

ModuleMatieres::ModuleMatieres(QWidget *parent)
    : QWidget(parent), db_(new ::Database(this))
{
    setObjectName("matRoot");
    setAttribute(Qt::WA_StyledBackground, true);
    setStyleSheet(QString::fromUtf8(kStyle));
    setMinimumSize(640, 420);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *arduinoBar = new QWidget(this);
    auto *arduinoLayout = new QHBoxLayout(arduinoBar);
    arduinoLayout->setContentsMargins(10, 5, 10, 5);
    arduinoLayout->setSpacing(8);
    arduinoLayout->addWidget(new QLabel(tr("Écran LCD :"), arduinoBar));
    arduinoPort_ = new QComboBox(arduinoBar);
    arduinoPort_->setMinimumWidth(130);
    arduinoLayout->addWidget(arduinoPort_);
    arduinoButton_ = new QPushButton(tr("Connecter"), arduinoBar);
    arduinoLayout->addWidget(arduinoButton_);
    arduinoRefresh_ = new QPushButton(tr("Actualiser"), arduinoBar);
    arduinoLayout->addWidget(arduinoRefresh_);
    arduinoStatus_ = new QLabel(tr("Déconnecté"), arduinoBar);
    arduinoStatus_->setObjectName("muted");
    arduinoLayout->addWidget(arduinoStatus_, 1);
    layout->addWidget(arduinoBar);
    connect(arduinoButton_, &QPushButton::clicked, this, &ModuleMatieres::connecterArduino);
    connect(arduinoRefresh_, &QPushButton::clicked, this, &ModuleMatieres::actualiserPortsArduino);
    connect(&arduino_, &Arduino::pret, this, [this] {
        arduinoStatus_->setText(tr("Connecté (%1)").arg(arduino_.portUtilise()));
        envoyerStockArduino();
    });
    connect(&arduino_, &Arduino::etatChange, this, [this](bool connecte) {
        arduinoStatus_->setText(connecte ? tr("Synchronisation de l’écran…") : tr("Déconnecté"));
        arduinoButton_->setText(connecte ? tr("Déconnecter") : tr("Connecter"));
        arduinoPort_->setEnabled(!connecte);
    });
    connect(&arduino_, &Arduino::ligneRecue, this, [this](const QString &ligne) {
        if (ligne.startsWith(QStringLiteral("LCD trouve")))
            arduinoStatus_->setText(tr("Écran LCD détecté (%1)").arg(arduino_.portUtilise()));
    });
    actualiserPortsArduino();

    stack_ = new QStackedWidget(this);
    layout->addWidget(stack_);

    erreurPage_ = new QWidget(this);
    auto *errorLayout = new QVBoxLayout(erreurPage_);
    errorLayout->setContentsMargins(40, 40, 40, 40);
    errorLayout->addStretch();
    auto *title = new QLabel(tr("Matières premières : base de données inaccessible"), erreurPage_);
    title->setStyleSheet("font-size: 17pt; font-weight: 700; color: #17375e;");
    erreurTexte_ = new QLabel(erreurPage_);
    erreurTexte_->setWordWrap(true);
    erreurTexte_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *retry = new QPushButton(tr("Réessayer"), erreurPage_);
    errorLayout->addWidget(title);
    errorLayout->addWidget(erreurTexte_);
    errorLayout->addWidget(retry, 0, Qt::AlignLeft);
    errorLayout->addStretch();
    connect(retry, &QPushButton::clicked, this, [this] { charger(); });
    stack_->addWidget(erreurPage_);

    connect(db_, &::Database::changed, this, [this] {
        if (arduino_.estConnecte()) envoyerStockArduino();
    });

    toastHost_ = new QWidget(this);
    toastHost_->setAttribute(Qt::WA_TransparentForMouseEvents);
    toastLayout_ = new QVBoxLayout(toastHost_);
    toastLayout_->setContentsMargins(0, 0, 0, 0);
    toastLayout_->setAlignment(Qt::AlignRight | Qt::AlignBottom);
    toastHost_->raise();
}

void ModuleMatieres::actualiserPortsArduino()
{
    if (!arduinoPort_) return;
    const QString selection = arduinoPort_->currentData().toString();
    arduinoPort_->clear();
    for (const QString &port : Arduino::portsDisponibles())
        arduinoPort_->addItem(port, port);
    const int index = arduinoPort_->findData(selection);
    if (index >= 0) arduinoPort_->setCurrentIndex(index);
    if (arduinoPort_->count() == 0) {
        arduinoPort_->addItem(tr("Aucun port Arduino"), QString());
        arduinoPort_->setEnabled(false);
    } else {
        arduinoPort_->setEnabled(true);
    }
}

void ModuleMatieres::connecterArduino()
{
    if (arduino_.estConnecte()) {
        arduino_.deconnecter();
        actualiserPortsArduino();
        return;
    }
    const QString port = arduinoPort_->currentData().toString();
    if (port.isEmpty() || !arduino_.connecter(port)) {
        arduinoStatus_->setText(tr("Connexion impossible"));
        actualiserPortsArduino();
        return;
    }
    arduinoStatus_->setText(tr("Attente de la carte…"));
}

void ModuleMatieres::envoyerStockArduino()
{
    if (!arduino_.estConnecte()) return;
    const QVector<Material> materials = db_->materials();
    int disponible = 0, faible = 0, rupture = 0;
    for (const Material &material : materials) {
        const QString status = Stock::statusOf(material.quantite, material.seuil);
        if (status == Stock::Disponible) ++disponible;
        else if (status == Stock::Rupture) ++rupture;
        else ++faible;
    }
    if (!arduino_.envoyer(QStringLiteral("S:%1,%2,%3,%4").arg(materials.size()).arg(disponible).arg(faible).arg(rupture)))
        return;
    const int count = qMin(20, static_cast<int>(materials.size()));
    for (int i = 0; i < count; ++i) {
        QString name = materials.at(i).nom;
        name.replace(QLatin1Char('|'), QLatin1Char('/'));
        name.replace(QLatin1Char('\n'), QLatin1Char(' '));
        name.replace(QLatin1Char('\r'), QLatin1Char(' '));
        const QString status = Stock::statusOf(materials.at(i).quantite, materials.at(i).seuil);
        arduino_.envoyer(QStringLiteral("M:%1|%2").arg(name.left(16), status));
    }
}

bool ModuleMatieres::charger()
{
    QString error;
    if (!db_->open(::Database::defaultTarget(), &error)) {
        erreurTexte_->setText(error);
        stack_->setCurrentWidget(erreurPage_);
        return false;
    }
    if (!initialized_) construirePages();
    stack_->setCurrentWidget(tabs_);
    return true;
}

void ModuleMatieres::rafraichir()
{
    if (!initialized_) {
        charger();
        return;
    }
    db_->refreshAlerts();
}

void ModuleMatieres::construirePages()
{
    auto *dashboard = new ::DashboardPage(db_);
    materials_ = new ::MaterialsPage(db_);
    movements_ = new ::MovementsPage(db_);
    auto *notifications = new ::NotificationsPage(db_);

    tabs_ = new QTabWidget;
    tabs_->setObjectName("sections");
    tabs_->setDocumentMode(true);
    tabs_->addTab(dashboard, tr("Tableau de bord"));
    tabs_->addTab(materials_, tr("Matières premières"));
    tabs_->addTab(movements_, tr("Mouvements de stock"));

    for (PageBase *page : {static_cast<PageBase *>(dashboard), static_cast<PageBase *>(materials_),
                            static_cast<PageBase *>(movements_), static_cast<PageBase *>(notifications)}) {
        connectPage(page);
    }

    notificationsDialog_ = new QDialog(this, Qt::Window);
    notificationsDialog_->setWindowTitle(tr("Notifications de stock"));
    notificationsDialog_->resize(900, 600);
    auto *dialogLayout = new QVBoxLayout(notificationsDialog_);
    dialogLayout->addWidget(notifications);
    stack_->addWidget(tabs_);
    initialized_ = true;
}

void ModuleMatieres::connectPage(PageBase *page)
{
    connect(page, &PageBase::message, this, &ModuleMatieres::showToast);
    connect(page, &PageBase::navigate, this, &ModuleMatieres::showPage);
    connect(page, &PageBase::openMaterial, this, [this](const QString &id) {
        materials_->selectMaterial(id);
        showPage(PgMaterials);
    });
    connect(page, &PageBase::restock, this, [this](const QString &id) {
        movements_->prefill(id, QStringLiteral("Entrée"));
        showPage(PgMovements);
    });
}

void ModuleMatieres::showPage(int index)
{
    if (!tabs_) return;
    if (index == PgNotifications) {
        showNotifications();
        return;
    }
    if (index >= PgDashboard && index <= PgMovements) {
        tabs_->setCurrentIndex(index);
        stack_->setCurrentWidget(tabs_);
    }
}

void ModuleMatieres::showNotifications()
{
    if (notificationsDialog_) {
        notificationsDialog_->show();
        notificationsDialog_->raise();
        notificationsDialog_->activateWindow();
    }
}

void ModuleMatieres::showToast(const QString &text, const QString &type)
{
    auto *label = new QLabel(text, toastHost_);
    label->setObjectName("toast");
    label->setProperty("type", type);
    label->setWordWrap(true);
    label->setMaximumWidth(460);
    label->setStyleSheet(QStringLiteral("QLabel#toast { color: white; background: %1; padding: 9px 14px; border-radius: 3px; }")
                             .arg(type == "err" ? "#b3261e" : type == "warn" ? "#b86e00" : type == "ok" ? "#2e7d32" : "#17375e"));
    toastLayout_->addWidget(label, 0, Qt::AlignRight);
    toastHost_->raise();
    QTimer::singleShot(4200, label, &QLabel::deleteLater);
}

void ModuleMatieres::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (toastHost_) {
        const int width = qMin(480, event->size().width() - 32);
        toastHost_->setGeometry(event->size().width() - width - 16, 16, width, event->size().height() - 32);
    }
}

} // namespace Mat
