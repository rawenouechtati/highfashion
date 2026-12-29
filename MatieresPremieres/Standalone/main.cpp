#include "materialsstandalonewindow.h"
#include <QApplication>
#include <QMessageBox>
#include <QFile>
#include "../../connection.h"


int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setOrganizationName("GestionMatieres");
    app.setApplicationName("GestionMatieres");
    app.setStyle("Fusion");
    QFile styleFile(":/matieres/Standalone/materials.qss");
    if (styleFile.open(QIODevice::ReadOnly))
        app.setStyleSheet(QString::fromUtf8(styleFile.readAll()));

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
