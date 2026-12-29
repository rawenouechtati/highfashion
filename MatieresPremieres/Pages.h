#pragma once
#include "Database.h"
#include "Models.h"
#include "Stock.h"
#include <QAbstractItemView>
#include <QColor>
#include <QComboBox>
#include <QDateEdit>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPagedPaintDevice>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QResizeEvent>
#include <QString>
#include <QStyle>
#include <QTableView>
#include <QTableWidget>
#include <QSqlQueryModel>
#include "Matiere.h"
#include <QVBoxLayout>
#include <QVector>
#include <QWidget>

struct BarItem {
    QString label;
    QString valueText;
    QString subText;
    double value = 0;
    QColor color;
};

class PieChart : public QWidget
{
    Q_OBJECT
public:
    explicit PieChart(QWidget *parent = nullptr);
    void setItems(const QVector<BarItem> &items, const QString &centerTop = QString(), const QString &centerSub = QString());
    void setEmptyText(const QString &text) { empty_ = text; update(); }
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QVector<BarItem> items_;
    QString centerTop_, centerSub_;
    QString empty_ = "Aucune donnée.";
};

class PageBase : public QWidget
{
    Q_OBJECT
public:
    explicit PageBase(Database *db, QWidget *parent = nullptr) : QWidget(parent), db_(db)
    {
        setObjectName("page");
        setAttribute(Qt::WA_StyledBackground, true);
    }
signals:
    void message(const QString &text, const QString &type);
    void navigate(int page);
    void openMaterial(const QString &id);
    void restock(const QString &id);

protected:
    Database *db_;
};

enum PageIndex { PgDashboard, PgMaterials, PgMovements, PgNotifications };

namespace Ui2 {

inline QPushButton *button(const QString &text, const QString &variant)
{
    auto *b = new QPushButton(text);
    b->setProperty("variant", variant);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

inline QLabel *title(const QString &t)
{
    auto *l = new QLabel(t);
    l->setObjectName("h1");
    return l;
}

inline QLabel *hint(const QString &t)
{
    auto *l = new QLabel(t);
    l->setObjectName("hint");
    l->setWordWrap(true);
    return l;
}

inline QFrame *titleCard(const QString &t, const QString &subtitle)
{
    auto *f = new QFrame;
    f->setObjectName("carteTitre");
    f->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    auto *l = new QVBoxLayout(f);
    l->setContentsMargins(18, 8, 18, 8);
    l->setSpacing(0);
    l->addWidget(title(t));
    auto *s = new QLabel(subtitle);
    s->setObjectName("subtitle");
    l->addWidget(s);
    return f;
}

inline QHBoxLayout *cardHeader(QLabel *titre)
{
    auto *h = new QHBoxLayout;
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(12);
    h->addWidget(titre, 0, Qt::AlignVCenter);
    auto *filet = new QFrame;
    filet->setObjectName("filet");
    filet->setFixedHeight(1);
    filet->setFrameShape(QFrame::NoFrame);
    h->addWidget(filet, 1, Qt::AlignVCenter);
    return h;
}

inline QFrame *panel(const QString &heading, QWidget *content)
{
    auto *f = new QFrame;
    f->setObjectName("panel");
    auto *l = new QVBoxLayout(f);
    l->setContentsMargins(20, 16, 20, 16);
    l->setSpacing(10);
    if (!heading.isEmpty()) {
        auto *t = new QLabel(heading);
        t->setObjectName("panelTitle");
        l->addLayout(cardHeader(t));
    }
    if (content) l->addWidget(content);
    return f;
}

inline void setupTable(QTableWidget *t, const QStringList &headers)
{
    t->setColumnCount(headers.size());
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->hide();
    t->verticalHeader()->setDefaultSectionSize(28);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setShowGrid(false);
    t->setAlternatingRowColors(true);
    t->setFocusPolicy(Qt::StrongFocus);
    t->horizontalHeader()->setHighlightSections(false);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->horizontalHeader()->setStretchLastSection(true);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setStretchLastSection(true);
}

inline QTableWidgetItem *cell(const QString &text, bool right = false)
{
    auto *it = new QTableWidgetItem(text);
    it->setTextAlignment((right ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter);
    return it;
}

inline QTableWidgetItem *statusCell(const QString &status)
{
    auto *it = cell(status);
    it->setForeground(QColor(Stock::statusColor(status)));
    QFont f = it->font();
    f.setBold(true);
    it->setFont(f);
    return it;
}

inline void showEmptyRow(QTableWidget *t, const QString &text)
{
    t->clearSpans();
    t->setRowCount(1);
    auto *it = new QTableWidgetItem(text);
    it->setTextAlignment(Qt::AlignCenter);
    it->setFlags(Qt::NoItemFlags);
    it->setForeground(QColor("#5F707D"));
    it->setBackground(QColor("#FFFFFF"));
    t->setItem(0, 0, it);
    t->setSpan(0, 0, 1, t->columnCount());
    t->setRowHeight(0, 70);
}

inline void setInvalid(QWidget *w, bool invalid)
{
    w->setProperty("invalid", invalid);
    w->style()->unpolish(w);
    w->style()->polish(w);
}

inline bool confirm(QWidget *parent, const QString &title, const QString &text, const QString &okText)
{
    QMessageBox box(QMessageBox::Question, title, text, QMessageBox::NoButton, parent);
    QPushButton *ok = box.addButton(okText, QMessageBox::AcceptRole);
    box.addButton("Annuler", QMessageBox::RejectRole);
    box.setDefaultButton(qobject_cast<QPushButton *>(ok));
    box.exec();
    return box.clickedButton() == ok;
}

struct FormField {
    QWidget *container = nullptr;
    QLabel *error = nullptr;
};

inline FormField field(const QString &label, QWidget *input)
{
    FormField f;
    f.container = new QWidget;
    auto *l = new QVBoxLayout(f.container);
    l->setContentsMargins(0, 0, 0, 0);
    l->setSpacing(2);
    auto *lab = new QLabel(label);
    lab->setObjectName("fieldLabel");
    l->addWidget(lab);
    input->setMinimumHeight(34);
    l->addWidget(input);
    f.error = new QLabel;
    f.error->setObjectName("err");
    f.error->setWordWrap(true);
    f.error->hide();
    l->addWidget(f.error);
    return f;
}

class FormErrors
{
public:
    void add(const QString &key, QWidget *input, QLabel *err) { map_.insert(key, {input, err}); }
    void clear()
    {
        for (auto it = map_.begin(); it != map_.end(); ++it) {
            it.value().second->clear();
            it.value().second->hide();
            setInvalid(it.value().first, false);
        }
    }
    void show(const Stock::Errors &errs)
    {
        clear();
        QWidget *first = nullptr;
        for (auto it = errs.begin(); it != errs.end(); ++it) {
            if (!map_.contains(it.key())) continue;
            auto pair = map_.value(it.key());
            pair.second->setText(it.value());
            pair.second->show();
            setInvalid(pair.first, true);
            if (!first) first = pair.first;
        }
        if (first) first->setFocus();
    }

private:
    QMap<QString, QPair<QWidget *, QLabel *>> map_;
};

}

class DashboardPage : public PageBase
{
    Q_OBJECT
public:
    explicit DashboardPage(Database *db, QWidget *parent = nullptr);

private slots:
    void refresh();

private:
    QFrame *kpi(const QString &head, const QString &big, const QString &sub, const QString &color = QString()) const;

    QPushButton *btnNotif_{};
    QLabel *demoNote_{};
    QWidget *kpiHost_{};
    PieChart *chartRefs_{}, *chartValue_{};
    PieChart *replenish_{};
    PieChart *topCatChart_{}, *topValueChart_{};
    QLabel *totalLabel_{};
    PieChart *forecast_{};
};

class MaterialsPage : public PageBase
{
    Q_OBJECT
public:
    explicit MaterialsPage(Database *db, QWidget *parent = nullptr);
    void selectMaterial(const QString &id);

private slots:
    void refresh();
    void onSelectionChanged();
    void clearFilters();
    void onAdd();
    void onEdit();
    void onDelete();
    void onExportPdf();
    void onEstimate();
    void onSave();
    void onCancel();
    void liveForm();

protected:
    void resizeEvent(QResizeEvent *e) override;

private:
    void buildUi();
    void fillCombos();
    void fillTable();
    void updateBanner();
    void refreshExtra();
    void updateExtraVisibility();
    void loadForm(const Material *m);
    void fillForm(const Material &m);
    void highlightSelected();
    QVector<Material> viewRows() const;
    QString filterDescription() const;

    QLineEdit *search_{};
    QComboBox *fltCat_{}, *fltSup_{}, *fltStatus_{}, *sortCombo_{};
    QLabel *count_{};
    QPushButton *banner_{}, *btnNotif_{};
    QTableWidget *table_{};
    QFrame *extra_{};
    QFrame *formPanel_{};
    QVBoxLayout *extraL_{};
    QString variant_ = "A";
    QLabel *formMode_{};
    QLineEdit *leId_{}, *leNom_{}, *leQty_{}, *leSeuil_{}, *lePrix_{}, *leStatut_{}, *leValeur_{};
    QComboBox *cbCat_{}, *cbSup_{}, *cbUnit_{};
    QLabel *supHint_{};
    Ui2::FormErrors errors_;

    QString selectedId_;
    bool isNew_ = true;
    bool loading_ = false;
    QString sortKey_ = "nom";
    bool sortAsc_ = true;
};

class MovementsPage : public PageBase
{
    Q_OBJECT
public:
    explicit MovementsPage(Database *db, QWidget *parent = nullptr);
    void prefill(const QString &materialId, const QString &type);

private slots:
    void refresh();
    void fillTable();
    void updateInfo();
    void onSave();
    void onReset();
    void onRowSelected();

private:
    QComboBox *fStatus_{}, *fCat_{};
    QLabel *count_{};
    QTableWidget *table_{};
    QComboBox *mat_{}, *type_{};
    QLineEdit *qty_{};
    QLabel *info_{};
    Ui2::FormErrors errors_;
};

class NotificationsPage : public PageBase
{
    Q_OBJECT
public:
    explicit NotificationsPage(Database *db, QWidget *parent = nullptr);

private slots:
    void refresh();

private:
    QTableWidget *table_{};
};

namespace PdfExporter {
bool writeInventory(const QString &path, const QVector<Material> &rows, const QString &scopeText);

struct PurchaseLine {
    Material material;
    double qty = 0;
};

bool writePurchaseOrder(const QString &path, const QVector<PurchaseLine> &lines, const QString &orderNumber);

void paintPurchaseOrder(QPagedPaintDevice *dev, const QVector<PurchaseLine> &lines, const QString &orderNumber);
void configurePurchasePage(QPagedPaintDevice *dev);

}
