#include "materialsstandalonewindow.h"
#include <QApplication>
#include <QMessageBox>
#include "../../connection.h"

// Thème marine + crème (feuille de style intégrée, aucun fichier externe)
static const char *kStyle = R"QSS(
* { font-family: "Segoe UI", "Noto Sans", "DejaVu Sans", sans-serif; font-size: 9pt; color: #2B2B2B; }
QMainWindow { background: #F5F1E8; }
QWidget#central, QWidget#page, QWidget#scrollInner { background: transparent; }   /* la photo de fond passe derrière */
QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; border: 0; }
QToolTip { background: #FBF8F1; color: #2B2B2B; border: 1px solid #1F3A4D; }
QFrame#sidebar { background: rgba(31,58,77,0.90); border: 0; }
QLabel#logo { background: transparent; margin: 0 10px 14px 10px; padding: 0; }
QLabel#brand { color: white; background: transparent; font-size: 13pt; font-weight: 600; padding: 0 16px 22px 16px; }
QFrame#sidebar QPushButton { background: transparent; color: white; border: 0; border-radius: 4px;
    text-align: left; padding: 8px 8px; margin: 2px 8px; font-size: 9.5pt; }
QFrame#sidebar QPushButton:hover { background: rgba(255,255,255,0.14); }
QFrame#sidebar QPushButton:checked { background: #8B1E2D; }
QLabel#h1 { font-size: 17pt; font-weight: 700; color: #1F3A4D; }
QLabel#formTitle { font-size: 13pt; font-weight: 700; }
QLabel#panelTitle { font-size: 10.5pt; font-weight: 700; }
QLabel#hint, QLabel#muted { color: #5F707D; font-size: 8.5pt; }
QLabel#muted { font-style: italic; }
QLabel#fieldLabel { font-weight: 700; }
QLabel#err { color: #8B1E2D; font-size: 8pt; }
QLabel#note { background: rgba(241,235,221,0.92); border: 1px solid #B39B6A; padding: 5px 10px; }
QLabel#mvInfo { background: #FBF8F1; border: 1px solid #D9CFB5; padding: 6px 8px; }
QLabel#mvInfo[invalid="true"] { color: #8B1E2D; border-color: #8B1E2D; }
QLabel#estResult { background: #FBF8F1; border: 1px solid #1F3A4D; padding: 8px; }
QLabel#estResult[error="true"] { background: #F6E7E8; border-color: #8B1E2D; color: #8B1E2D; }
QFrame#panel { background: rgba(251,248,241,0.80); border: 1px solid #D9CFB5; }
QFrame#panel QLabel { background: transparent; }
QFrame#kpi { background: rgba(251,248,241,0.92); border: 1px solid #1F3A4D; }
QLabel#kpiHead { background: #1F3A4D; color: white; padding: 4px 8px; font-weight: 600; }
QLabel#kpiValue { font-size: 16pt; font-weight: 700; padding: 6px 8px 0 8px; background: transparent; }
QLabel#kpiSub { color: #5F707D; padding: 2px 8px 6px 8px; background: transparent; }
QPushButton { background: #1F3A4D; color: white; border: 0; border-radius: 3px; padding: 5px 14px; min-height: 16px; }
QPushButton:hover { background: #2c5069; }
QPushButton:pressed { background: #16303f; }
QPushButton[variant="red"] { background: #8B1E2D; }
QPushButton[variant="red"]:hover { background: #A02535; }
QPushButton[variant="light"] { background: #EAE3D0; color: #2B2B2B; border: 1px solid #D9CFB5; }
QPushButton[variant="light"]:hover { background: #DDD3B8; }
QPushButton:focus { border: 1px solid #B39B6A; }
QPushButton#banner { background: #F0DCDD; color: #8B1E2D; border: 1px solid #8B1E2D; border-radius: 2px;
    text-align: left; padding: 4px 10px; }
QPushButton#banner:hover { background: #E8CDCF; }
QLineEdit, QComboBox, QDateEdit, QSpinBox, QDoubleSpinBox, QPlainTextEdit {
    background: white; border: 1px solid #8d99a3; border-radius: 2px; padding: 2px 6px; min-height: 18px;
    selection-background-color: #1F3A4D; selection-color: white; }
QLineEdit:focus, QComboBox:focus, QDateEdit:focus, QSpinBox:focus, QPlainTextEdit:focus { border: 1px solid #2c5069; }
QLineEdit[readOnly="true"] { background: #ece6d1; }
QLineEdit[invalid="true"], QComboBox[invalid="true"], QDateEdit[invalid="true"], QPlainTextEdit[invalid="true"] {
    border: 1px solid #8B1E2D; background: #F6E7E8; }
QComboBox QAbstractItemView { background: white; selection-background-color: #E3D9BE; selection-color: #2B2B2B; }
QRadioButton { background: transparent; spacing: 6px; }
QRadioButton::indicator { width: 12px; height: 12px; border-radius: 7px; border: 1px solid #5F707D; background: white; }
QRadioButton::indicator:checked { border-color: #1F3A4D; background: qradialgradient(cx:0.5, cy:0.5, radius:0.5, fx:0.5, fy:0.5, stop:0 #8B1E2D, stop:0.55 #8B1E2D, stop:0.65 white, stop:1 white); }
QComboBox::drop-down, QDateEdit::drop-down { border: 0; width: 20px; subcontrol-origin: padding; subcontrol-position: center right; }
QTableView { font-size: 8.5pt; background: rgba(251,248,241,0.93); border: 1px solid #1F3A4D; gridline-color: #E6DFCD;
    selection-background-color: #E3D9BE; selection-color: #2B2B2B; }
QTableView::item { padding: 2px 4px; border-bottom: 1px solid #E6DFCD; }
QTableView::item:hover { background: #f2ebd3; }
QTableView::item:selected { background: #E3D9BE; }
QHeaderView { background: #1F3A4D; }
QHeaderView::section { font-size: 8.5pt; background: #1F3A4D; color: white; padding: 4px 6px; border: 0;
    border-right: 1px solid #35566e; font-weight: 600; }
QTableCornerButton::section { background: #1F3A4D; border: 0; }
QScrollBar:vertical { background: #ece6d1; width: 12px; margin: 0; }
QScrollBar::handle:vertical { background: #b9ad88; min-height: 24px; border-radius: 3px; margin: 2px; }
QScrollBar:horizontal { background: #ece6d1; height: 12px; margin: 0; }
QScrollBar::handle:horizontal { background: #b9ad88; min-width: 24px; border-radius: 3px; margin: 2px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QLabel#toast { color: white; padding: 9px 14px; border-radius: 3px; }
QLabel#toast[type="ok"] { background: #1F3A4D; }
QLabel#toast[type="err"] { background: #8B1E2D; }
QLabel#toast[type="warn"] { background: #9A7F45; }
QLabel#toast[type="info"] { background: #1F3A4D; }
QMessageBox, QDialog { background: #F5F1E8; }
QMessageBox QLabel, QDialog QLabel { background: transparent; }
QTabWidget#sections::pane { border: 0; background: transparent; }
QTabWidget#sections QTabBar { background: transparent; }
QTabBar::tab { background: transparent; color: #1F3A4D; padding: 9px 16px; margin-right: 2px;
               border: 0; border-bottom: 3px solid transparent; font-weight: 600; }
QTabBar::tab:hover { background: #e9e0c4; }
QTabBar::tab:selected { color: #8B1E2D; border-bottom: 3px solid #8B1E2D; }
)QSS";

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setOrganizationName("GestionMatieres");
    app.setApplicationName("GestionMatieres");
    app.setStyle("Fusion");
    app.setStyleSheet(QString::fromUtf8(kStyle));

    // GMP_DB permet de choisir SQLite pour les tests. Sinon, use HighFashion's shared Oracle connection.
    const QString dbPath = qEnvironmentVariable("GMP_DB");
    if (dbPath.isEmpty() && !Connection::createInstance().createconnect()) {
        QMessageBox::critical(nullptr, QObject::tr("Base de données"),
                              QObject::tr("Connexion Oracle impossible. Vérifiez le DSN Projet2A25."));
        return 1;
    }
    MaterialsStandaloneWindow w(dbPath);
    w.showMaximized();
    return app.exec();
}
