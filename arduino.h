#ifndef ARDUINO_H
#define ARDUINO_H

#include <QObject>
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QMap>

class QSerialPort;                               // declaree ici : getserial() existe meme sans le module
#ifdef SMARTSTITCH_WITH_SERIALPORT
#include <QSerialPort>
#endif

// Classe C++ pure de communication Qt <-> Arduino (liaison série USB, 9600 bauds).
// Protocole : une commande = une ligne de texte terminée par '\n'.
// Le support serie est active par SmartStitch.pro si le kit Qt contient serialport.
class Arduino : public QObject
{
    Q_OBJECT
public:
    explicit Arduino(QObject *parent = nullptr);
    ~Arduino();

    // ---- Mêmes fonctions que dans l'atelier Arduino (Atelier 4) ----
    int connect_arduino();                        // 0 : carte trouvée et connectée ; 1 : trouvée mais pas connectée ; -1 : aucune carte
    int close_arduino();                          // 0 : connexion fermée ; 1 : il n'y avait rien à fermer
    void write_to_arduino(QByteArray d);          // envoyer des données vers la carte
    QByteArray read_from_arduino();               // recevoir la prochaine ligne envoyée par la carte (vide s'il n'y en a pas)
    QSerialPort *getserial();                     // accesseur : permet de se brancher sur le signal readyRead()
    QString getarduino_port_name();               // port de la carte

    // Identifiants de la carte Uno d'origine, comme dans l'atelier. La détection accepte aussi les
    // clones courants (CH340, FTDI, CP210x) : voir portsDisponibles().
    static constexpr quint16 arduino_uno_vendor_id = 9025;     // 0x2341
    static constexpr quint16 arduino_uno_product_id = 67;      // 0x0043

    // ---- Version avec signaux, utilisée par le clavier d'Isra et par le pointage ----
    // nomPort vide = détection automatique de la carte (Uno, Nano CH340, FTDI...)
    bool connecter(const QString &nomPort = QString());
    void deconnecter();
    bool estConnecte() const;
    QString portUtilise() const;

    // Ports des cartes Arduino (ou clones) branchees et pas encore ouvertes par un objet Arduino
    // de l'application. Vide sans le module Qt Serial Port.
    static QStringList portsDisponibles();
    // Remplace la detection par une liste fixe de ports (tests avec de fausses cartes). Vide = normal.
    static void imposerPorts(const QStringList &ports);

    // ---- Borne de comptage du module Evenements ----
    // Port reserve a la borne : portsDisponibles() ne le propose plus au lecteur, a la porte ni au clavier.
    static void reserverPort(const QString &nomPort);           // vide = plus de reservation
    static QString portReserveActuel();                            // port actuellement reserve a la borne (vide = aucun)
    // Tous les ports serie du PC, meme deja ouverts par l'application : nom -> description.
    static QMap<QString, QString> tousLesPorts();
    static bool memePort(const QString &a, const QString &b);   // "COM5" et "\\\\.\\COM5" : meme port

    bool envoyer(const QString &ligne);          // ajoute '\n' automatiquement

    static QString sansAccents(const QString &t); // l'écran LCD n'affiche pas les accents

signals:
    void pret();                                  // la carte a envoyé "READY" (elle a fini de redémarrer)
    void ligneRecue(const QString &ligne);        // une ligne complète reçue de la carte
    void etatChange(bool connecte);               // branchée / débranchée

private slots:
#ifdef SMARTSTITCH_WITH_SERIALPORT
    void lire();
    void onErreur(QSerialPort::SerialPortError e);
#endif

private:
#ifdef SMARTSTITCH_WITH_SERIALPORT
    QSerialPort m_port;
    QByteArray  m_tampon;
#endif
    QString     m_nomPort;                        // port de la carte (dernier port essayé)
    QStringList m_lignes;                         // lignes reçues, lues par read_from_arduino()
};

#endif // ARDUINO_H
