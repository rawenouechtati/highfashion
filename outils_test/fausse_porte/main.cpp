#include <QCoreApplication>
#include <QSerialPort>
#include <QTextStream>
#include <QTimer>
#include <QDateTime>
#include <iostream>
#include <string>
#include <thread>

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QTextStream out(stdout);
    auto trace = [&out](const QString &texte) {
        out << QDateTime::currentDateTime().toString("HH:mm:ss.zzz") << "  " << texte << Qt::endl;
    };

    if (argc < 2) {
        out << "Usage : fausse_porte <port> [lecteur]      exemple : fausse_porte COM11" << Qt::endl;
        return 2;
    }
    const bool modeLecteur = argc > 2 && QByteArray(argv[2]).toLower() == "lecteur";

    QSerialPort port;
    port.setPortName(QString::fromLocal8Bit(argv[1]));
    port.setBaudRate(QSerialPort::Baud9600);
    if (!port.open(QIODevice::ReadWrite)) {
        out << "Impossible d'ouvrir " << port.portName() << " : " << port.errorString() << Qt::endl;
        return 1;
    }
    trace(QString(modeLecteur ? "faux lecteur" : "fausse porte") + " sur " + port.portName() + " (9600 bauds)");

    if (modeLecteur) {
        QByteArray reponses;
        QObject::connect(&port, &QSerialPort::readyRead, &app, [&] {
            reponses += port.readAll();
            int i;
            while ((i = reponses.indexOf('\n')) >= 0) {
                trace("reponse de l'application : " + QString::fromLatin1(reponses.left(i).trimmed()));
                reponses.remove(0, i + 1);
            }
        });
        out << "Tape un numero de badge (8 a 20 caracteres 0-9 A-F) puis Entree. Ctrl+C pour quitter." << Qt::endl;
        std::thread([&app, &port, &trace] {
            std::string saisie;
            while (std::getline(std::cin, saisie)) {
                const QByteArray badge = QByteArray::fromStdString(saisie).trimmed();
                if (badge.isEmpty())
                    continue;
                QMetaObject::invokeMethod(&app, [&port, &trace, badge] {
                    port.write("BADGE:" + badge + "\n");
                    trace("badge envoye : " + QString::fromLatin1(badge));
                });
            }
        }).detach();
        return app.exec();
    }

    auto repondre = [&port, &trace](const QByteArray &texte) {
        port.write(texte + "\n");
        trace("  -> " + QString::fromLatin1(texte));
    };

    auto pret = [&] { QTimer::singleShot(1500, &app, [&] { repondre("READY"); }); };
    pret();
    QObject::connect(&port, &QSerialPort::dataTerminalReadyChanged, &app, [&](bool actif) {
        if (actif) pret();
    });

    QByteArray tampon;
    QObject::connect(&port, &QSerialPort::readyRead, &app, [&] {
        tampon += port.readAll();
        int i;
        while ((i = tampon.indexOf('\n')) >= 0) {
            const QByteArray ligne = tampon.left(i).trimmed();
            tampon.remove(0, i + 1);
            if (ligne.isEmpty())
                continue;
            trace("recu : " + QString::fromLatin1(ligne));
            if (ligne == "OUVRIR")
                trace("  [porte] s'OUVRE 3 s puis se ferme");
            else if (ligne == "REFUSER")
                trace("  [porte] reste fermee et TREMBLE 3 fois");
            else if (ligne == "FERMER")
                trace("  [porte] se FERME");
            else {
                repondre("ERREUR");
                continue;
            }
            repondre("OK");
        }
    });
    return app.exec();
}
