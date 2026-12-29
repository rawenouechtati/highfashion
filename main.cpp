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

    // Connexion Oracle commune a toute l'equipe (DSN Projet2A25), ouverte une seule fois au demarrage.
    if (!Connection::createInstance().createconnect()) {
        QMessageBox::critical(nullptr, QObject::tr("Base de données"),
                              QObject::tr("Échec de connexion à la base Oracle.\n"
                                          "Vérifiez le DSN Projet2A25 puis relancez l'application."));
        return 1;
    }

    // ===== A SUPPRIMER apres un seul lancement reussi =====
    {
        Employe admin;
        admin.setNom("Srairi");
        admin.setPrenom("Maysam");
        admin.setPoste("Gerant");              // doit correspondre a Employe::postes()
        admin.setEmail("maysam.srairi@mail.tn");
        admin.setTelephone("12345678");        // adapte au format de telephoneValide()
        admin.setStatut("Actif");              // doit correspondre a Employe::statuts()
        admin.setMotDePasse("0000");           // mot de passe demande
        admin.setIdService(1);                 // un ID qui existe dans la table SERVICE

        QString erreur, champ;
        if (admin.ajouter(&erreur, &champ))
            qDebug() << "Compte recréé, ID =" << admin.id();
        else
            qWarning() << "Création échouée :" << erreur << "(champ :" << champ << ")";
    }
    // ===== FIN DU BLOC A SUPPRIMER =====

    ThemeClair::appliquer(a);
    // Feuille de style du module Employes (declaree sous l'alias style_employes.qss dans
    // Employes/ressources.qrc, pour ne pas entrer en conflit avec le style.qss de la racine).
    QFile fichierStyle(":/style_employes.qss");
    if (!fichierStyle.exists())
        fichierStyle.setFileName(":/style.qss");
    if (fichierStyle.open(QFile::ReadOnly | QFile::Text)) {
        a.setStyleSheet(fichierStyle.readAll());
        fichierStyle.close();
    }
    // Theme jour / nuit commun a tous les modules (choix memorise) + cartes legerement transparentes :
    // apres le chargement de la feuille de style, avant la creation des fenetres.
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

    // Boucle connexion -> fenetre principale : "Deconnexion" ferme la fenetre et rouvre l'ecran
    // de connexion ; fermer la fenetre autrement quitte l'application.
    while (true) {
        // l'ecran de connexion garde toujours sa presentation claire ; le theme choisi par l'utilisateur
        // (jour / nuit) s'applique a partir de la fenetre principale
        ThemeGlobal::instance().forcerClair(true);
        Connexion fenetreConnexion;
        if (fenetreConnexion.exec() != QDialog::Accepted)
            return 0;
        ThemeGlobal::instance().forcerClair(false);

        // On transmet l'employe connecte : la page Employes affiche la gestion complete pour un
        // Gerant, ou "Mon espace" pour les autres postes.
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
