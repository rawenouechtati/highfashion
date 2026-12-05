#include "modulematieres.h"
#include "../MatieresPremieres/Pages.h"

#include <QDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QResizeEvent>
#include <QTimer>

namespace Mat {

ModuleMatieres::ModuleMatieres(QWidget *parent)
    : QWidget(parent), db_(new ::Database(this))
{
    setObjectName("matRoot");
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumSize(640, 420);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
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

    toastHost_ = new QWidget(this);
    toastHost_->setAttribute(Qt::WA_TransparentForMouseEvents);
    toastLayout_ = new QVBoxLayout(toastHost_);
    toastLayout_->setContentsMargins(0, 0, 0, 0);
    toastLayout_->setAlignment(Qt::AlignRight | Qt::AlignBottom);
    toastHost_->raise();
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
    auto *categories = new ::CategoriesPage(db_);
    auto *suppliers = new ::SuppliersPage(db_);
    auto *notifications = new ::NotificationsPage(db_);

    referencePage_ = new QWidget;
    auto *referenceLayout = new QVBoxLayout(referencePage_);
    referenceLayout->setContentsMargins(0, 0, 0, 0);
    referenceLayout->addWidget(categories, 1);
    referenceLayout->addWidget(suppliers, 1);

    tabs_ = new QTabWidget;
    tabs_->setObjectName("sections");
    tabs_->setDocumentMode(true);
    tabs_->addTab(dashboard, tr("Tableau de bord"));
    tabs_->addTab(materials_, tr("Matières premières"));
    tabs_->addTab(movements_, tr("Mouvements de stock"));
    tabs_->addTab(referencePage_, tr("Catégories et fournisseurs"));

    for (PageBase *page : {static_cast<PageBase *>(dashboard), static_cast<PageBase *>(materials_),
                            static_cast<PageBase *>(movements_), static_cast<PageBase *>(categories),
                            static_cast<PageBase *>(suppliers), static_cast<PageBase *>(notifications)}) {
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
    if (index >= PgDashboard && index <= PgReference) {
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
