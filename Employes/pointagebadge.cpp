#include "pointagebadge.h"
#include "arduino.h"

#include <QComboBox>
#include <QDebug>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QShowEvent>
#include <QTimer>
#include <QVBoxLayout>

#ifdef SMARTSTITCH_WITH_SERIALPORT
#include <QSerialPortInfo>
#endif

namespace {
const char *VERT = "#2E7D32";
const char *ROUGE = "#8B1E2D";
const char *BLEU = "#1F3A4D";

QString couleur(const char *c) { return QString("color:%1; font-weight:bold;").arg(c); }
}

PointageBadge::PointageBadge(QWidget *parent) : QWidget(parent)
{
    setObjectName("pointageBadge");
    setStyleSheet(
        "QWidget#pointageBadge QPushButton#btnLecteurPointage, "
        "QWidget#pointageBadge QPushButton#btnPortePointage { background:white; color:#1F3A4D; border:1px solid #1F3A4D; }"
        "QWidget#pointageBadge QPushButton#btnLecteurPointage:hover, "
        "QWidget#pointageBadge QPushButton#btnPortePointage:hover { background:#EEF1F4; }"
        "QWidget#pointageBadge QPushButton#btnRetirerBadge { background:white; color:#8B1E2D; border:1px solid #8B1E2D; }"
        "QWidget#pointageBadge QPushButton#btnRetirerBadge:hover { background:#F8ECEE; }");

    auto *consigne = new QLabel("Passe le badge devant le lecteur pour pointer. Badge jamais utilisé : sélectionne dans le tableau "
                                "un employé qui n'a pas encore de badge, puis passe le badge pour le lui attribuer.", this);
    consigne->setWordWrap(true);
    consigne->setStyleSheet("color:#5F707D;");

    auto *btnRetirer = new QPushButton("Retirer le badge", this);
    btnRetirer->setObjectName("btnRetirerBadge");
    btnRetirer->setCursor(Qt::PointingHandCursor);
    btnRetirer->setToolTip("Retire le badge de l'employé sélectionné dans le tableau, pour pouvoir l'attribuer à quelqu'un d'autre");
    connect(btnRetirer, &QPushButton::clicked, this, &PointageBadge::retraitBadgeDemande);

    m_lblMessage = new QLabel(this);
    m_lblMessage->setWordWrap(true);
    m_lblMessage->setMinimumHeight(20);

    m_lblLecteur = new QLabel(this);
    m_comboLecteur = new QComboBox(this);
    m_btnLecteur = new QPushButton("Connecter le lecteur", this);
    m_btnLecteur->setObjectName("btnLecteurPointage");

    m_lblPorte = new QLabel(this);
    m_comboPort = new QComboBox(this);
    m_btnPorte = new QPushButton("Connecter la porte", this);
    m_btnPorte->setObjectName("btnPortePointage");

    for (QComboBox *c : {m_comboLecteur, m_comboPort}) {
        c->setEditable(true);
        c->setMinimumHeight(34);
        c->setFixedWidth(230);
    }
    m_btnTesterPorte = new QPushButton("Tester la porte (ouvrir)", this);
    m_btnTesterPorte->setObjectName("btnPortePointage");
    m_btnTesterPorte->setToolTip("Envoie OUVRIR à la carte de la porte, sans passer par la base : "
                                 "vérifie le câblage du servo et la liaison série.");
    m_lblEtat = new QLabel(this);
    m_lblEtat->setObjectName("etatCartesPointage");
    m_lblEtat->setWordWrap(true);
    m_lblEtat->setStyleSheet("color:#5F707D; font-size:8pt; background:transparent;");

    for (QPushButton *b : {m_btnLecteur, m_btnPorte, m_btnTesterPorte}) {
        b->setMinimumHeight(34);
        b->setFixedWidth(200);
        b->setCursor(Qt::PointingHandCursor);
    }

    auto *ligneLecteur = new QHBoxLayout();
    ligneLecteur->setSpacing(10);
    ligneLecteur->addWidget(m_lblLecteur, 1);
    ligneLecteur->addWidget(m_comboLecteur);
    ligneLecteur->addWidget(m_btnLecteur);

    auto *lignePorte = new QHBoxLayout();
    lignePorte->setSpacing(10);
    lignePorte->addWidget(m_lblPorte, 1);
    lignePorte->addWidget(m_comboPort);
    lignePorte->addWidget(m_btnPorte);
    lignePorte->addWidget(m_btnTesterPorte);

    m_zoneCartes = new QWidget(this);
    auto *cartes = new QVBoxLayout(m_zoneCartes);
    cartes->setContentsMargins(0, 0, 0, 0);
    cartes->setSpacing(8);
    cartes->addLayout(ligneLecteur);
    cartes->addLayout(lignePorte);
    m_journal = new QPlainTextEdit(m_zoneCartes);
    m_journal->setReadOnly(true);
    m_journal->setMaximumBlockCount(14);
    m_journal->setFixedHeight(104);
    m_journal->setPlaceholderText("Échanges avec les cartes : → envoyé, ← reçu");
    cartes->addWidget(m_journal);
    m_zoneCartes->hide();

    m_btnCartes = new QPushButton("Cartes Arduino : lecteur et porte  ▾", this);
    m_btnCartes->setObjectName("btnCartesPointage");
    m_btnCartes->setFlat(true);
    m_btnCartes->setCursor(Qt::PointingHandCursor);
    m_btnCartes->setStyleSheet("QPushButton { color:#1F3A4D; font-weight:bold; border:none; text-align:left; padding:2px 0; }"
                               "QPushButton:hover { color:#8B1E2D; }");
    connect(m_btnCartes, &QPushButton::clicked, this, [this] {
        const bool afficher = m_zoneCartes->isHidden();
        m_zoneCartes->setVisible(afficher);
        m_btnCartes->setText(afficher ? "Cartes Arduino : lecteur et porte  ▴"
                                      : "Cartes Arduino : lecteur et porte  ▾");
    });
    m_btnCartes->hide();
    auto *depannage = new QShortcut(QKeySequence("Ctrl+Shift+A"), this);
    depannage->setContext(Qt::WindowShortcut);
    connect(depannage, &QShortcut::activated, this, [this] {
        const bool afficher = m_btnCartes->isHidden();
        m_btnCartes->setVisible(afficher);
        if (!afficher)
            m_zoneCartes->hide();
    });

    m_lblMessage->hide();

    auto *principal = new QVBoxLayout(this);
    principal->setContentsMargins(0, 4, 0, 0);
    principal->setSpacing(6);
    auto *ligneConsigne = new QHBoxLayout();
    ligneConsigne->setContentsMargins(0, 0, 0, 0);
    ligneConsigne->setSpacing(10);
    ligneConsigne->addWidget(consigne, 1);
    ligneConsigne->addWidget(btnRetirer, 0, Qt::AlignTop);
    principal->addLayout(ligneConsigne);
    principal->addWidget(m_lblEtat);
    principal->addWidget(m_lblMessage);
    principal->addWidget(m_btnCartes, 0, Qt::AlignLeft);
    principal->addWidget(m_zoneCartes);

    connect(m_btnTesterPorte, &QPushButton::clicked, this, &PointageBadge::onTesterPorte);

    m_lecteur = new Arduino(this);
    m_arduino = new Arduino(this);

#ifdef SMARTSTITCH_WITH_SERIALPORT
    remplirPorts(m_comboLecteur);
    remplirPorts(m_comboPort);
    connect(m_btnLecteur, &QPushButton::clicked, this, &PointageBadge::onBasculerLecteur);
    connect(m_btnPorte, &QPushButton::clicked, this, &PointageBadge::onBasculerPorte);

    QObject::connect(m_lecteur->getserial(), SIGNAL(readyRead()), this, SLOT(update_label()));
    connect(m_lecteur, &Arduino::etatChange, this, [this](bool connecte) {
        majEtat();
        m_btnLecteur->setText(connecte ? "Déconnecter le lecteur" : "Connecter le lecteur");
        if (!connecte)
            afficherEtatLecteur("Lecteur : carte non connectée", false);
    });

    QObject::connect(m_arduino->getserial(), SIGNAL(readyRead()), this, SLOT(update_label_porte()));
    connect(m_arduino, &Arduino::etatChange, this, [this](bool connecte) {
        m_btnPorte->setText(connecte ? "Déconnecter la porte" : "Connecter la porte");
        if (!connecte) {
            m_sonde = Sonde::Aucune;
            m_porteNonConfirmee = false;
            m_carteUnique = false;
            m_dernierRecuPorte.clear();
            m_delaiSonde->stop();
            afficherEtatPorte("Porte : carte non connectée", false);
        }
        majEtat();
    });

    m_delaiSonde = new QTimer(this);
    m_delaiSonde->setSingleShot(true);
    connect(m_delaiSonde, &QTimer::timeout, this, [this] {
        if (m_sonde == Sonde::Attente)
            poserQuestion();
        else if (m_sonde == Sonde::Question) {
            if (m_essaisSonde < 3)
                poserQuestion();
            else
                conclureSonde(false, true);
        }
    });
    m_minuterieCartes = new QTimer(this);
    m_minuterieCartes->setInterval(2500);
    connect(m_minuterieCartes, &QTimer::timeout, this, &PointageBadge::scruterCartes);
    m_minuterieCartes->start();
    QTimer::singleShot(200, this, &PointageBadge::scruterCartes);
    afficherEtatLecteur("Lecteur : carte non connectée", false);
    afficherEtatPorte("Porte : carte non connectée", false);
    majEtat();
#else
    m_comboLecteur->hide();
    m_btnLecteur->hide();
    m_comboPort->hide();
    m_btnPorte->hide();
    afficherEtatLecteur("Lecteur : module Qt Serial Port absent", false);
    afficherEtatPorte("Porte : module Qt Serial Port absent (seule la base est mise à jour)", false);
    m_btnTesterPorte->hide();
    majEtat();
#endif
}

PointageBadge::~PointageBadge()
{
    if (m_lecteur)
        m_lecteur->disconnect(this);
    if (m_arduino)
        m_arduino->disconnect(this);
}

void PointageBadge::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
#ifdef SMARTSTITCH_WITH_SERIALPORT
    if (!m_lecteur->estConnecte())
        remplirPorts(m_comboLecteur);
    if (!m_arduino->estConnecte())
        remplirPorts(m_comboPort);
#endif
}

void PointageBadge::remplirPorts(QComboBox *combo)
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    const QString precedent = portChoisi(combo);
    combo->clear();
    combo->addItem("Détection automatique", QString());
    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &p : ports)
        combo->addItem(p.portName() + " — " + p.description(), p.portName());
    const int i = combo->findData(precedent);
    if (i >= 0)
        combo->setCurrentIndex(i);
#else
    Q_UNUSED(combo);
#endif
}

QString PointageBadge::portChoisi(const QComboBox *combo)
{
    const QString donnee = combo->currentData().toString();
    if (!donnee.isEmpty())
        return donnee;
    if (combo->currentIndex() == 0 && combo->currentText() == combo->itemText(0))
        return QString();
    return combo->currentText().section(' ', 0, 0).trimmed();
}

void PointageBadge::afficherMessage(const QString &texte, bool erreur)
{
    m_lblMessage->setStyleSheet(couleur(erreur ? ROUGE : VERT));
    m_lblMessage->setText(texte);
    m_lblMessage->setVisible(!texte.isEmpty());
}

void PointageBadge::afficherEtatPorte(const QString &texte, bool ok)
{
    m_lblPorte->setStyleSheet(couleur(ok ? VERT : BLEU));
    m_lblPorte->setText(texte);
    majEtat();
}

void PointageBadge::afficherEtatLecteur(const QString &texte, bool ok)
{
    m_lblLecteur->setStyleSheet(couleur(ok ? VERT : BLEU));
    m_lblLecteur->setText(texte);
    majEtat();
}

void PointageBadge::majEtat()
{
    if (!m_lblEtat || !m_arduino || !m_lecteur)
        return;
#ifdef SMARTSTITCH_WITH_SERIALPORT
    QString porte, lecteur;
    if (!m_arduino->estConnecte()) {
        porte = "non connectée";
    } else if (m_sonde != Sonde::Aucune) {
        porte = "test de la carte " + m_arduino->portUtilise() + "…";
    } else if (m_porteNonConfirmee) {
        porte = m_arduino->portUtilise() + " — la carte ne répond pas ("
                + (m_dernierRecuPorte.isEmpty() ? QString("aucun message reçu")
                                                 : "dernier message : « " + QString::fromLatin1(m_dernierRecuPorte) + " »")
                + "), les commandes lui sont envoyées quand même";
    } else {
        porte = "connectée (" + m_arduino->portUtilise() + ")";
    }
    if (m_carteUnique && m_arduino->estConnecte())
        lecteur = "sur la même carte (" + m_arduino->portUtilise() + ")";
    else
        lecteur = m_lecteur->estConnecte() ? "connecté (" + m_lecteur->portUtilise() + ")" : "non connecté";

    QString texte = "Porte : " + porte + "  ·  Lecteur : " + lecteur;
    if (!m_dernierBadge.isEmpty())
        texte += "  ·  dernier badge lu : " + m_dernierBadge;

    const QString reserve = Arduino::portReserveActuel();
    bool reserveBranche = false;
    if (!reserve.isEmpty())
        for (const QString &p : Arduino::tousLesPorts().keys())
            reserveBranche = reserveBranche || Arduino::memePort(p, reserve);
    if (reserveBranche && !m_arduino->estConnecte())
        texte += "\n" + reserve + " est réservé à la borne du module Événements : bouton « Déconnecter la borne » "
                 "dans ce module pour libérer la carte.";
    else if (!m_arduino->estConnecte() && !m_lecteur->estConnecte() && Arduino::portsDisponibles().isEmpty()
             && Arduino::tousLesPorts().isEmpty())
        texte += "\nAucune carte détectée : branche l'Arduino (câble USB de données) et ferme le moniteur série de l'IDE.";
    m_lblEtat->setText(texte);
#else
    m_lblEtat->setText("Module Qt Serial Port absent : seule la base est mise à jour.");
#endif
}

void PointageBadge::onTesterPorte()
{
    if (!m_arduino->estConnecte()) {
        afficherMessage("Porte non connectée : branche la carte de la porte, ou utilise « Connecter la porte » "
                        "(Ctrl+Maj+A).", true);
        return;
    }
    if (m_sonde != Sonde::Aucune) {
        afficherMessage("La carte est en cours de reconnaissance, réessaie dans quelques secondes.", true);
        return;
    }
    ecrirePorte("OUVRIR\n");
    afficherMessage("Test : OUVRIR envoyé à la porte (" + m_arduino->portUtilise() + ")."
                    + (m_porteNonConfirmee ? " Si rien ne bouge : voir la ligne « Porte » ci-dessus et le journal (Ctrl+Maj+A)." : QString()),
                    false);
}

bool PointageBadge::commanderPorte(const QString &commande)
{
    if (m_arduino && m_arduino->estConnecte() && m_sonde == Sonde::Aucune) {
        ecrirePorte((commande + "\n").toLatin1());
        return true;
    }
    return false;
}

void PointageBadge::scruterCartes()
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    if (!m_automatique || m_sonde != Sonde::Aucune || m_carteUnique)
        return;
    if (m_arduino->estConnecte() && m_lecteur->estConnecte())
        return;
    const QStringList libres = Arduino::portsDisponibles();
    if (!m_portLecteurAttendu.isEmpty() && !m_lecteur->estConnecte()) {
        const QString attendu = m_portLecteurAttendu;
        bool branchee = false;
        for (const QString &p : libres)
            branchee = branchee || Arduino::memePort(p, attendu);
        if (!branchee || m_lecteur->connecter(attendu))
            m_portLecteurAttendu.clear();
        return;
    }
    m_portsRefuses.intersect(QSet<QString>(libres.begin(), libres.end()));
    QString port;
    for (const QString &p : libres)
        if (!m_portsRefuses.contains(p)) {
            port = p;
            break;
        }
    if (port.isEmpty())
        return;
    if (m_arduino->estConnecte()) {
        journaliserConnexion(m_lecteur->connecter(port) ? 0 : 1, m_lecteur);
        return;
    }
    sonderPorte(port);
#endif
}

void PointageBadge::sonderPorte(const QString &port)
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    const bool ouvert = m_arduino->connecter(port);
    journaliserConnexion(ouvert ? 0 : 1, m_arduino);
    if (!ouvert)
        return;
    m_sonde = Sonde::Attente;
    m_portSonde = port;
    m_essaisSonde = 0;
    m_delaiSonde->start(3500);
    majEtat();
#else
    Q_UNUSED(port);
#endif
}

void PointageBadge::libererPort(const QString &port)
{
    m_portsRefuses.clear();
    if (m_arduino->estConnecte() && Arduino::memePort(m_arduino->portUtilise(), port))
        m_arduino->deconnecter();
    if (m_lecteur->estConnecte() && Arduino::memePort(m_lecteur->portUtilise(), port))
        m_lecteur->deconnecter();
}

void PointageBadge::poserQuestion()
{
    m_sonde = Sonde::Question;
    ++m_essaisSonde;
    qDebug() << "[porte] test de la carte" << m_portSonde << ": FERMER, essai" << m_essaisSonde;
    ecrirePorte("FERMER\n");
    m_delaiSonde->start(2000);
}

void PointageBadge::conclureSonde(bool estPorte, bool silencieuse)
{
    m_delaiSonde->stop();
    m_sonde = Sonde::Aucune;
    if (estPorte) {
        qDebug() << "[porte] la carte" << m_portSonde << "a repondu OK : c'est la porte";
        m_porteNonConfirmee = false;
        majEtat();
        return;
    }
    if (silencieuse) {
        qDebug() << "[porte] la carte" << m_portSonde << "n'a pas repondu a FERMER : gardee comme porte (non confirmee)";
        m_porteNonConfirmee = true;
        majEtat();
        return;
    }
    const QString port = m_portSonde;
    qDebug() << "[lecteur] la carte" << port << "envoie des badges : prise pour le lecteur";
    m_porteNonConfirmee = false;
    m_arduino->deconnecter();
    if (m_lecteur->estConnecte())
        m_portsRefuses.insert(port);
    else if (!m_lecteur->connecter(port))
        m_portLecteurAttendu = port;
    majEtat();
}

QString PointageBadge::connecterCarte(Arduino *carte, const Arduino *autre, const QComboBox *combo,
                                      const QString &nom, bool *ok)
{
    *ok = false;
    if (carte->estConnecte()) {
        carte->deconnecter();
        return QString();
    }
    const QString nomPort = portChoisi(combo);
    auto simple = [](QString n) {
        for (const QString &prefixe : {QString("\\\\.\\"), QString("/dev/")})
            if (n.startsWith(prefixe, Qt::CaseInsensitive))
                n.remove(0, prefixe.size());
        return n.toLower();
    };
    if (!nomPort.isEmpty() && autre->estConnecte() && simple(autre->portUtilise()) == simple(nomPort))
        return nom + " : ce port est déjà utilisé par l'autre carte.";
    const int ret = nomPort.isEmpty() ? carte->connect_arduino() : (carte->connecter(nomPort) ? 0 : 1);
    journaliserConnexion(ret, carte);
    if (ret == -1)
        return nom + " : aucune carte détectée. Branche l'Arduino puis réessaie.";
    if (ret == 1)
        return nom + " : carte introuvable ou occupée. Branche l'Arduino, ferme le moniteur série "
                     "de l'IDE Arduino, puis choisis son port.";
    return nom + " : démarrage de la carte (" + carte->portUtilise() + ")…";
}

void PointageBadge::journaliserConnexion(int ret, Arduino *carte)
{
    switch (ret) {
    case 0:
        qDebug() << "arduino is available and connected to :" << carte->getarduino_port_name();
        break;
    case 1:
        qDebug() << "arduino is available but not connected to :" << carte->getarduino_port_name();
        break;
    case -1:
        qDebug() << "arduino is not available";
        break;
    }
}

void PointageBadge::onBasculerLecteur()
{
    m_automatique = false;
    bool ok = false;
    const QString texte = connecterCarte(m_lecteur, m_arduino, m_comboLecteur, "Lecteur", &ok);
    if (!texte.isEmpty())
        afficherEtatLecteur(texte, ok);
}

void PointageBadge::onBasculerPorte()
{
    m_automatique = false;
    bool ok = false;
    const QString texte = connecterCarte(m_arduino, m_lecteur, m_comboPort, "Porte", &ok);
    if (!texte.isEmpty())
        afficherEtatPorte(texte, ok);
}

void PointageBadge::onLigneLecteur(const QString &ligne)
{
    static const QString prefixe = "BADGE:";
    if (!ligne.startsWith(prefixe, Qt::CaseInsensitive))
        return;
    traiterBadgeLecteur(ligne.mid(prefixe.size()));
}

void PointageBadge::traiterBadgeLecteur(const QString &brut, Arduino *repondreA)
{
    const QString recu = brut.trimmed();
    const QString numero = Employe::normaliserBadge(recu);
    m_dernierBadge = numero.isEmpty() ? recu : numero;
    qDebug().noquote() << "[lecteur] badge reçu :" << recu << "-> numéro" << numero;

    const Employe::ResultatPointage resultat = traiterBadge(recu);

    if (resultat == Employe::ResultatPointage::BadgeInconnu) {
        afficherMessage("Badge inconnu : " + numero + " — sélectionne dans le tableau un employé qui n'a pas encore "
                        "de badge, puis repasse le badge pour le lui attribuer.", true);
    } else if (resultat == Employe::ResultatPointage::BadgeInvalide) {
        afficherMessage("Le lecteur a envoyé « " + recu + " » : numéro illisible (il faut 8 à 20 caractères "
                        "0-9 et A-F, sans séparateur ; vérifie le sketch du lecteur : un 0 manque souvent devant "
                        "les octets inférieurs à 0x10).", true);
    }
    majEtat();

    QString reponse = "INCONNU";
    if (resultat == Employe::ResultatPointage::Entree)
        reponse = "OK;ENTREE";
    else if (resultat == Employe::ResultatPointage::Sortie)
        reponse = "OK;SORTIE";
    Arduino *carte = repondreA ? repondreA : m_lecteur;
    journaliser("→", carte->portUtilise(), reponse.toLatin1());
    carte->write_to_arduino((reponse + "\n").toLatin1());
}

void PointageBadge::update_label()
{
    QByteArray data;
    while (!(data = m_lecteur->read_from_arduino()).isEmpty()) {
        qDebug().noquote() << "[lecteur] reçu :" << data;
        journaliser("←", m_lecteur->portUtilise(), data);
        traiterLigneLecteur(data);
    }
}

void PointageBadge::update_label_porte()
{
    QByteArray data;
    while (!(data = m_arduino->read_from_arduino()).isEmpty()) {
        qDebug().noquote() << "[porte] reçu :" << data;
        journaliser("←", m_arduino->portUtilise(), data);
        m_dernierRecuPorte = data;
        if (data == "READY") {
            afficherEtatPorte("Porte : prête (" + m_arduino->portUtilise() + ")", true);
            if ((m_sonde == Sonde::Attente || m_sonde == Sonde::Question) && m_essaisSonde < 6)
                poserQuestion();
        } else if (data == "CARTE:UNIQUE") {
            passerEnCarteUnique();
        } else if (data == "OK") {
            afficherEtatPorte("Porte : commande exécutée (" + m_arduino->portUtilise() + ")", true);
            m_porteNonConfirmee = false;
            if (m_sonde != Sonde::Aucune)
                conclureSonde(true);
            else
                majEtat();
        } else if (data.startsWith("BADGE:") || data == "PASSAGE") {
            if (m_sonde != Sonde::Aucune) {
                const QByteArray ligne = data;
                conclureSonde(false);
                if (ligne.startsWith("BADGE:") && m_lecteur->estConnecte())
                    traiterBadgeLecteur(QString::fromLatin1(ligne.mid(6)));
                return;
            }
            if (m_porteNonConfirmee) {
                echangerEnLecteur(data);
                return;
            }
            if (data.startsWith("BADGE:")) {
                passerEnCarteUnique();
                traiterBadgeLecteur(QString::fromLatin1(data.mid(6)), m_arduino);
            }
        } else if (m_porteNonConfirmee) {
            majEtat();
        }
    }
}

void PointageBadge::passerEnCarteUnique()
{
    if (m_carteUnique)
        return;
    m_carteUnique = true;
    qDebug() << "[carte unique] la carte" << m_arduino->portUtilise() << "est a la fois la porte et le lecteur";
    afficherEtatLecteur("Lecteur : sur la même carte que la porte (" + m_arduino->portUtilise() + ")", true);
}

void PointageBadge::echangerEnLecteur(const QByteArray &premiereLigne)
{
    const QString port = m_arduino->portUtilise();
    qDebug() << "[lecteur] la carte" << port << "envoie des badges : c'est le lecteur";
    if (m_lecteur->estConnecte()) {
        permuterCartes(false);
        if (premiereLigne.startsWith("BADGE:"))
            traiterBadge(QString::fromLatin1(premiereLigne.mid(6)));
        return;
    }
    m_porteNonConfirmee = false;
    m_arduino->deconnecter();
    if (!m_lecteur->connecter(port))
        m_portLecteurAttendu = port;
    if (m_lecteur->estConnecte())
        traiterLigneLecteur(premiereLigne);
    else if (premiereLigne.startsWith("BADGE:"))
        traiterBadge(QString::fromLatin1(premiereLigne.mid(6)));
    majEtat();
}

void PointageBadge::traiterLigneLecteur(const QByteArray &data)
{
    if (data == "READY") {
        afficherEtatLecteur("Lecteur : prêt (" + m_lecteur->portUtilise() + ")", true);
        if (m_porteNonConfirmee && m_arduino->estConnecte()) {
            journaliser("→", m_lecteur->portUtilise(), "FERMER");
            m_lecteur->write_to_arduino("FERMER\n");
        }
    } else if (data == "OK") {
        if (m_arduino->estConnecte() && m_porteNonConfirmee) {
            permuterCartes(true);
        } else if (!m_arduino->estConnecte()) {
            const QString port = m_lecteur->portUtilise();
            m_lecteur->deconnecter();
            QTimer::singleShot(500, this, [this, port] {
                if (!m_arduino->estConnecte() && m_arduino->connecter(port))
                    m_porteNonConfirmee = false;
                majEtat();
            });
        }
    } else if (data == "PASSAGE") {
        emit borneDetectee(m_lecteur->portUtilise());
    } else {
        onLigneLecteur(QString::fromLatin1(data));
    }
}

void PointageBadge::permuterCartes(bool porteConfirmee)
{
    const QString portPorte = m_arduino->portUtilise();
    const QString portLecteur = m_lecteur->portUtilise();
    qDebug() << "[cartes] les cartes echangent leur role :" << portLecteur << "= porte," << portPorte << "= lecteur";
    m_arduino->deconnecter();
    m_lecteur->deconnecter();
    m_porteNonConfirmee = false;
    QTimer::singleShot(500, this, [this, portPorte, portLecteur, porteConfirmee] {
        if (m_arduino->connecter(portLecteur))
            m_porteNonConfirmee = !porteConfirmee;
        if (!m_lecteur->connecter(portPorte))
            m_portLecteurAttendu = portPorte;
        majEtat();
    });
}

void PointageBadge::ecrirePorte(const QByteArray &ligne)
{
    journaliser("→", m_arduino->portUtilise(), ligne.trimmed());
    m_arduino->write_to_arduino(ligne);
}

void PointageBadge::journaliser(const QString &sens, const QString &port, const QByteArray &texte)
{
    if (m_journal)
        m_journal->appendPlainText(sens + " " + port + " : " + QString::fromLatin1(texte));
}

Employe::ResultatPointage PointageBadge::traiterBadge(const QString &numero)
{
    const QString badgeNormalise = Employe::normaliserBadge(numero);
    if (!badgeNormalise.isEmpty() && !Employe::badgeConnu(badgeNormalise)) {
        Employe::protegerBadgeExistant(true);
        emit attributionDemandee(badgeNormalise);
        Employe::protegerBadgeExistant(false);
    }

    Employe employe;
    QString message;
    const Employe::ResultatPointage resultat = Employe::pointerBadge(numero, &employe, &message);

    const bool acces = resultat == Employe::ResultatPointage::Entree
                       || resultat == Employe::ResultatPointage::Sortie;

    const bool envoye = commanderPorte(acces ? "OUVRIR" : "REFUSER");

    const QString suite = !envoye ? " · porte non connectée"
                                  : m_porteNonConfirmee ? " · commande envoyée à " + m_arduino->portUtilise()
                                                          + " (la carte n'a encore jamais répondu)"
                                  : (acces ? " · porte ouverte" : " · porte fermée");
    afficherMessage(message + suite, !acces);

    emit pointageEffectue(employe, resultat, message);
    return resultat;
}
