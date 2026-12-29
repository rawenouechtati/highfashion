#include <QApplication>
#include <QFile>
#include <QStyleFactory>
#include <QFontDatabase>
#include <QIcon>
#include <QDebug>
#include <QMessageBox>
#include "mainwindow.h"
#include "connexion.h"
#include "connection.h"
#include "employe.h"
#include "themeclair.h"
#include "themeglobal.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setOrganizationName("SmartStitch");
    a.setApplicationName("SmartStitch");

    if (!Connection::createInstance().createconnect()) {
        QMessageBox::critical(nullptr, QObject::tr("Base de données"),
                              QObject::tr("Échec de connexion à la base Oracle.\n"
                                          "Vérifiez le DSN Projet2A25 puis relancez l'application."));
        return 1;
    }

    {
        Employe admin;
        admin.setNom("Srairi");
        admin.setPrenom("Maysam");
        admin.setPoste("Gerant");
        admin.setEmail("maysam.srairi@mail.tn");
        admin.setTelephone("12345678");
        admin.setStatut("Actif");
        admin.setMotDePasse("0000");
        admin.setIdService(1);

        QString erreur, champ;
        if (admin.ajouter(&erreur, &champ))
            qDebug() << "Compte recréé, ID =" << admin.id();
        else
            qWarning() << "Création échouée :" << erreur << "(champ :" << champ << ")";
    }

    ThemeClair::appliquer(a);
    QFile fichierStyle(":/style_employes.qss");
    if (!fichierStyle.exists())
        fichierStyle.setFileName(":/style.qss");
    if (fichierStyle.open(QFile::ReadOnly | QFile::Text)) {
        a.setStyleSheet(fichierStyle.readAll());
        fichierStyle.close();
    }
    ThemeGlobal::installer(a);

    const QStringList polices = {
        ":/fonts/PlayfairDisplay-Regular.ttf",
        ":/fonts/PlayfairDisplay-Bold.ttf",
        ":/fonts/Lato-Regular.ttf",
        ":/fonts/Lato-Bold.ttf"
    };
    for (const QString &chemin : polices) {
        int id = QFontDatabase::addApplicationFont(chemin);
        if (id == -1)
            qWarning() << "Police introuvable :" << chemin;
        else
            qDebug() << chemin << "->" << QFontDatabase::applicationFontFamilies(id);
    }

    a.setFont(QFont("Lato", 10));
    a.setWindowIcon(QIcon(":/images/icone.png"));

    while (true) {
        ThemeGlobal::instance().forcerClair(true);
        Connexion fenetreConnexion;
        if (fenetreConnexion.exec() != QDialog::Accepted)
            return 0;
        ThemeGlobal::instance().forcerClair(false);

        MainWindow w(fenetreConnexion.employeConnecte());
        bool deconnexion = false;
        QObject::connect(&w, &MainWindow::deconnexionDemandee, &w, [&]() {
            deconnexion = true;
            w.close();
        });
        w.showMaximized();
        a.exec();
        if (!deconnexion)
            return 0;
    }
}
