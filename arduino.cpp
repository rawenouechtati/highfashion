#include "arduino.h"
#ifdef SMARTSTITCH_WITH_SERIALPORT
#include <QSerialPortInfo>
#endif
#include <QDebug>
#include <QChar>
#include <QSet>

#ifdef SMARTSTITCH_WITH_SERIALPORT
namespace {
// Ports ouverts par les objets Arduino de l'application (lecteur, porte, clavier...) : la
// detection automatique les saute, pour qu'une carte ne prenne jamais le port d'une autre.
QSet<QString> &portsOuverts()
{
    static QSet<QString> ports;
    return ports;
}
}
#endif

Arduino::Arduino(QObject *parent) : QObject(parent)
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    connect(&m_port, &QSerialPort::readyRead, this, &Arduino::lire);
    connect(&m_port, &QSerialPort::errorOccurred, this, &Arduino::onErreur);
#endif
}

Arduino::~Arduino() { deconnecter(); }

// Cherche une carte Arduino (ou clone) parmi les ports série disponibles
#ifdef SMARTSTITCH_WITH_SERIALPORT
QString Arduino::detecterPort()
{
    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &p : ports) {
        if (portsOuverts().contains(p.portName()))
            continue;
        if (p.hasVendorIdentifier()) {
            const quint16 v = p.vendorIdentifier();
            // 0x2341/0x2A03 = Arduino, 0x1A86 = CH340, 0x0403 = FTDI, 0x10C4 = CP210x
            if (v == 0x2341 || v == 0x2A03 || v == 0x1A86 || v == 0x0403 || v == 0x10C4)
                return p.portName();
        }
        if (p.description().contains("Arduino", Qt::CaseInsensitive))
            return p.portName();
    }
    return QString();
}

#endif

bool Arduino::connecter(const QString &nomPort)
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    if (m_port.isOpen()) return true;

    const QString nom = nomPort.isEmpty() ? detecterPort() : nomPort;
    if (nom.isEmpty()) {
        qDebug() << "Arduino : aucune carte détectée";
        return false;
    }
    m_port.setPortName(nom);
    m_port.setBaudRate(QSerialPort::Baud9600);       // même vitesse que Serial.begin(9600)
    m_port.setDataBits(QSerialPort::Data8);
    m_port.setParity(QSerialPort::NoParity);
    m_port.setStopBits(QSerialPort::OneStop);
    m_port.setFlowControl(QSerialPort::NoFlowControl);

    if (!m_port.open(QIODevice::ReadWrite)) {
        qDebug() << "Arduino : ouverture impossible :" << m_port.errorString();
        return false;
    }
    m_tampon.clear();
    portsOuverts().insert(m_port.portName());
    emit etatChange(true);
    return true;                                     // la carte redémarre : attendre le signal pret()
#else
    Q_UNUSED(nomPort);
    qWarning() << "Arduino unavailable: install Qt Serial Port for the selected Qt kit";
    return false;
#endif
}

void Arduino::deconnecter()
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    if (m_port.isOpen()) {
        portsOuverts().remove(m_port.portName());
        m_port.close();
        emit etatChange(false);
    }
#endif
}

bool Arduino::estConnecte() const
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    return m_port.isOpen();
#else
    return false;
#endif
}

QString Arduino::portUtilise() const
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    return m_port.portName();
#else
    return QString();
#endif
}

bool Arduino::envoyer(const QString &ligne)
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    if (!m_port.isOpen()) return false;
    const QByteArray data = sansAccents(ligne).toLatin1() + '\n';
    return m_port.write(data) == data.size();
#else
    Q_UNUSED(ligne);
    return false;
#endif
}

// Reçoit les octets par morceaux : on ne traite que les lignes complètes
#ifdef SMARTSTITCH_WITH_SERIALPORT
void Arduino::lire()
{
    m_tampon += m_port.readAll();
    int fin;
    while ((fin = m_tampon.indexOf('\n')) >= 0) {
        const QString ligne = QString::fromLatin1(m_tampon.left(fin)).trimmed();
        m_tampon.remove(0, fin + 1);
        if (ligne.isEmpty()) continue;
        if (ligne == "READY") emit pret();
        emit ligneRecue(ligne);
    }
}

// Carte débranchée en cours d'utilisation
void Arduino::onErreur(QSerialPort::SerialPortError e)
{
    if (e == QSerialPort::ResourceError) {
        qDebug() << "Arduino : carte débranchée";
        deconnecter();
    }
}
#endif

QString Arduino::sansAccents(const QString &t)
{
    QString d = t.normalized(QString::NormalizationForm_D);
    QString r;
    for (const QChar c : d)
        if (c.category() != QChar::Mark_NonSpacing) r += c;
    return r;
}
