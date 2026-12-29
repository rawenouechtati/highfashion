#ifndef ARDUINO_H
#define ARDUINO_H

#include <QObject>
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QMap>

class QSerialPort;
#ifdef SMARTSTITCH_WITH_SERIALPORT
#include <QSerialPort>
#endif

class Arduino : public QObject
{
    Q_OBJECT
public:
    explicit Arduino(QObject *parent = nullptr);
    ~Arduino();

    int connect_arduino();
    int close_arduino();
    void write_to_arduino(QByteArray d);
    QByteArray read_from_arduino();
    QSerialPort *getserial();
    QString getarduino_port_name();

    static constexpr quint16 arduino_uno_vendor_id = 9025;
    static constexpr quint16 arduino_uno_product_id = 67;

    bool connecter(const QString &nomPort = QString());
    void deconnecter();
    bool estConnecte() const;
    QString portUtilise() const;

    static QStringList portsDisponibles();
    static void imposerPorts(const QStringList &ports);

    static void reserverPort(const QString &nomPort);
    static QString portReserveActuel();
    static QMap<QString, QString> tousLesPorts();
    static bool memePort(const QString &a, const QString &b);

    bool envoyer(const QString &ligne);

    static QString sansAccents(const QString &t);

signals:
    void pret();
    void ligneRecue(const QString &ligne);
    void etatChange(bool connecte);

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
    QString     m_nomPort;
    QStringList m_lignes;
};

#endif
