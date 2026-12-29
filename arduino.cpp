#include "arduino.h"
#ifdef SMARTSTITCH_WITH_SERIALPORT
#include <QSerialPortInfo>
#endif
#include <QDebug>
#include <QChar>
#include <QSet>
#include <QRegularExpression>

#ifdef SMARTSTITCH_WITH_SERIALPORT
namespace {
// Ports ouverts par les objets Arduino de l'application (lecteur, porte, clavier...) : la
// detection automatique les saute, pour qu'une carte ne prenne jamais le port d'une autre.
QSet<QString> &portsOuverts()
{
    static QSet<QString> ports;
    return ports;
}

// QSerialPort::portName() donne "COM5" ou "ttyACM0" : "/dev/ttyACM0" et "\\\\.\\COM5" designent les memes ports.
QString nomCourt(QString nom)
{
    for (const QString &prefixe : {QString("\\\\.\\"), QString("/dev/")})
        if (nom.startsWith(prefixe, Qt::CaseInsensitive))
            nom.remove(0, prefixe.size());
    return nom;
}

QStringList &portsImposes()
{
    static QStringList ports;
    return ports;
}

// Port de la borne de comptage (module Evenements), ecarte de la detection automatique
QString &portReserve()
{
    static QString port;
    return port;
}

bool estReserve(const QString &nom)
{
    return !portReserve().isEmpty() && Arduino::memePort(nom, portReserve());
}

// Ports a utiliser a la place de la detection : liste imposee (tests) ou variable d'environnement
// SMARTSTITCH_PORTS="COM10,COM12" (essai avec une fausse carte).
QStringList portsForces()
{
    if (!portsImposes().isEmpty())
        return portsImposes();
    const QString env = qEnvironmentVariable("SMARTSTITCH_PORTS");
    return env.isEmpty() ? QStringList() : env.split(QRegularExpression("[,; ]+"), Qt::SkipEmptyParts);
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

// Cherche les cartes Arduino (ou clones) parmi les ports série disponibles : seuls les ports
// libres sont rendus (ceux deja ouverts par le lecteur, la porte ou le clavier sont sautes).
QStringList Arduino::portsDisponibles()
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    QStringList trouves;
    const QStringList forces = portsForces();
    if (!forces.isEmpty()) {
        for (const QString &nom : forces)
            if (!portsOuverts().contains(nomCourt(nom)) && !estReserve(nom))
                trouves << nom;
        return trouves;
    }
    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &p : ports) {
        if (portsOuverts().contains(p.portName()) || estReserve(p.portName()))
            continue;
        if (p.hasVendorIdentifier()) {
            const quint16 v = p.vendorIdentifier();
            // Uno d'origine (identifiant de l'atelier), puis 0x2A03 = Arduino.org, 0x1A86 = CH340,
            // 0x0403 = FTDI, 0x10C4 = CP210x (clones)
            if (v == arduino_uno_vendor_id || v == 0x2A03 || v == 0x1A86 || v == 0x0403 || v == 0x10C4) {
                trouves << p.portName();
                continue;
            }
        }
        if (p.description().contains("Arduino", Qt::CaseInsensitive))
            trouves << p.portName();
    }
    return trouves;
#else
    return QStringList();
#endif
}

void Arduino::imposerPorts(const QStringList &ports)
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    portsImposes() = ports;
#else
    Q_UNUSED(ports);
#endif
}

void Arduino::reserverPort(const QString &nomPort)
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    portReserve() = nomPort;
#else
    Q_UNUSED(nomPort);
#endif
}

QString Arduino::portReserveActuel()
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    return ::portReserve();
#else
    return QString();
#endif
}

QMap<QString, QString> Arduino::tousLesPorts()
{
    QMap<QString, QString> ports;
#ifdef SMARTSTITCH_WITH_SERIALPORT
    const QStringList forces = portsForces();
    for (const QString &nom : forces)
        ports.insert(nom, QString());
    if (forces.isEmpty()) {
        const auto infos = QSerialPortInfo::availablePorts();
        for (const QSerialPortInfo &p : infos)
            ports.insert(p.portName(), p.description());
    }
#endif
    return ports;
}

bool Arduino::memePort(const QString &a, const QString &b)
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    return nomCourt(a).compare(nomCourt(b), Qt::CaseInsensitive) == 0;
#else
    return a.compare(b, Qt::CaseInsensitive) == 0;
#endif
}

bool Arduino::connecter(const QString &nomPort)
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    if (m_port.isOpen()) return true;

    const QStringList libres = nomPort.isEmpty() ? portsDisponibles() : QStringList();
    const QString nom = nomPort.isEmpty() ? libres.value(0) : nomPort;
    if (nom.isEmpty()) {
        qDebug() << "Arduino : aucune carte détectée";
        return false;
    }
    m_nomPort = nom;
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
    m_port.setDataTerminalReady(true);
    m_lignes.clear();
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
        m_lignes.clear();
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

// ---------------------------------------------------------------------------------------------
// Fonctions de l'atelier Arduino (mêmes noms et mêmes valeurs de retour que dans le cours)
// ---------------------------------------------------------------------------------------------

// Cherche une carte et s'y connecte : 0 = trouvée et connectée, 1 = trouvée mais pas connectée
// (port occupé), -1 = aucune carte.
int Arduino::connect_arduino()
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    if (m_port.isOpen())
        return 0;
    const QStringList libres = portsDisponibles();
    if (libres.isEmpty())
        return -1;
    m_nomPort = libres.first();
    return connecter(m_nomPort) ? 0 : 1;
#else
    return -1;
#endif
}

// Ferme la connexion : 0 = fermée, 1 = elle n'était pas ouverte.
int Arduino::close_arduino()
{
    if (!estConnecte())
        return 1;
    deconnecter();
    return 0;
}

// Envoie des données vers la carte (rien n'est ajouté : pour une commande, finir par '\n').
void Arduino::write_to_arduino(QByteArray d)
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    if (m_port.isWritable())
        m_port.write(d);
    else
        qDebug() << "Couldn't write to serial!";
#else
    Q_UNUSED(d);
#endif
}

// Prochaine ligne envoyée par la carte, sans le '\n' (vide s'il n'y en a pas). Elle s'appelle depuis
// le slot branché sur readyRead(), comme dans l'atelier, en boucle jusqu'à ce qu'elle rende vide.
QByteArray Arduino::read_from_arduino()
{
    return m_lignes.isEmpty() ? QByteArray() : m_lignes.takeFirst().toLatin1();
}

QSerialPort *Arduino::getserial()
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    return &m_port;
#else
    return nullptr;
#endif
}

QString Arduino::getarduino_port_name()
{
    return m_nomPort.isEmpty() ? portUtilise() : m_nomPort;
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
        m_lignes << ligne;                           // pour read_from_arduino()
        while (m_lignes.size() > 200)
            m_lignes.removeFirst();                  // personne ne les lit (clavier d'Isra) : on ne les garde pas indefiniment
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
