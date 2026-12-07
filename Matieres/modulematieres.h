#pragma once

#include "../MatieresPremieres/Database.h"
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QWidget>

class MaterialsPage;
class MovementsPage;
class NotificationsPage;
class PageBase;

namespace Mat {

class ModuleMatieres : public QWidget
{
    Q_OBJECT
public:
    explicit ModuleMatieres(QWidget *parent = nullptr);
    bool charger();
    void rafraichir();
    void showPage(int index);

protected:
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void showToast(const QString &text, const QString &type);
    void showNotifications();

private:
    void construirePages();
    void connectPage(PageBase *page);

    ::Database *db_;
    QStackedWidget *stack_ = nullptr;
    QTabWidget *tabs_ = nullptr;
    QWidget *erreurPage_ = nullptr;
    QLabel *erreurTexte_ = nullptr;
    QWidget *referencePage_ = nullptr;
    QDialog *notificationsDialog_ = nullptr;
    ::MaterialsPage *materials_ = nullptr;
    ::MovementsPage *movements_ = nullptr;
    QWidget *toastHost_ = nullptr;
    QVBoxLayout *toastLayout_ = nullptr;
    bool initialized_ = false;
};

} // namespace Mat
