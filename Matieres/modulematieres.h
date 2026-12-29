#pragma once

#include "../MatieresPremieres/Database.h"
#include "../arduino.h"
#include <QComboBox>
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
    void actualiserPortsArduino();
    void connecterArduino();

private:
    void construirePages();
    void connectPage(PageBase *page);
    void envoyerStockArduino();

    ::Database *db_;
    ::Arduino arduino_;
    QStackedWidget *stack_ = nullptr;
    QComboBox *arduinoPort_ = nullptr;
    QPushButton *arduinoButton_ = nullptr;
    QPushButton *arduinoRefresh_ = nullptr;
    QLabel *arduinoStatus_ = nullptr;
    QTabWidget *tabs_ = nullptr;
    QWidget *erreurPage_ = nullptr;
    QLabel *erreurTexte_ = nullptr;
    QDialog *notificationsDialog_ = nullptr;
    ::MaterialsPage *materials_ = nullptr;
    ::MovementsPage *movements_ = nullptr;
    QWidget *toastHost_ = nullptr;
    QVBoxLayout *toastLayout_ = nullptr;
    bool initialized_ = false;
};

} // namespace Mat
