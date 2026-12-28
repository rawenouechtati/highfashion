#include "pointagebadge.h"
#include "arduino.h"

#include <QComboBox>
#include <QDebug>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QShowEvent>
#include <QTimer>
#include <QVBoxLayout>

// La liste des ports et la connexion ne marchent que si le kit Qt a le module Serial Port
// (SmartStitch.pro definit alors SMARTSTITCH_WITH_SERIALPORT). Sans lui, le pointage dans la base
// fonctionne quand meme : seules les deux cartes (lecteur et porte) sont desactivees.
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
        "QWidget#pointageBadge QPushButton#btnPasserBadge { background:#8B1E2D; color:white; border:none; }"
        "QWidget#pointageBadge QPushButton#btnPasserBadge:hover { background:#711824; }"
        "QWidget#pointageBadge QPushButton#btnAttribuerBadge { background:#1F3A4D; color:white; border:none; }"
        "QWidget#pointageBadge QPushButton#btnAttribuerBadge:hover { background:#2B4F68; }"
        "QWidget#pointageBadge QPushButton#btnLecteurPointage, "
        "QWidget#pointageBadge QPushButton#btnPortePointage { background:white; color:#1F3A4D; border:1px solid #1F3A4D; }"
        "QWidget#pointageBadge QPushButton#btnLecteurPointage:hover, "
        "QWidget#pointageBadge QPushButton#btnPortePointage:hover { background:#EEF1F4; }");

    m_champBadge = new QLineEdit(this);
    m_champBadge->setPlaceholderText("Badge simulé — exemple 04A31B2C");
    m_champBadge->setMaxLength(32);                  // laisse la place aux separateurs ':' d'un lecteur
    m_champBadge->setMinimumHeight(36);
    m_champBadge->setToolTip("Numéro de la puce, en hexadécimal (8 à 20 caractères). "
                             "Remplace le lecteur RFID pour tester la porte.");

    m_btnPasser = new QPushButton("Passer le badge", this);
    m_btnPasser->setObjectName("btnPasserBadge");
    m_btnPasser->setMinimumHeight(36);
    m_btnPasser->setCursor(Qt::PointingHandCursor);

    m_btnAttribuer = new QPushButton("Attribuer à l'employé sélectionné", this);
    m_btnAttribuer->setObjectName("btnAttribuerBadge");
    m_btnAttribuer->setMinimumHeight(36);
    m_btnAttribuer->setCursor(Qt::PointingHandCursor);
    m_btnAttribuer->setToolTip("Sélectionne un employé dans le tableau, tape le numéro de son badge, puis clique ici.");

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
        c->setEditable(true);                        // on peut taper COM5 si la liste ne montre rien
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

    auto *ligneBadge = new QHBoxLayout();
    ligneBadge->setSpacing(10);
    ligneBadge->addWidget(m_champBadge, 1);
    ligneBadge->addWidget(m_btnPasser);
    ligneBadge->addWidget(m_btnAttribuer);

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

    // Les deux cartes Arduino sont rangees dans une zone repliable : elle ne sert qu'a brancher le
    // materiel, et la page Employes n'a pas de place a perdre.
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
    // Les cartes se connectent seules : rien n'est affiche. Ctrl+Maj+A montre la zone de depannage.
    m_btnCartes->hide();
    auto *depannage = new QShortcut(QKeySequence("Ctrl+Shift+A"), this);
    depannage->setContext(Qt::WindowShortcut);
    connect(depannage, &QShortcut::activated, this, [this] {
        const bool afficher = m_btnCartes->isHidden();
        m_btnCartes->setVisible(afficher);
        if (!afficher)
            m_zoneCartes->hide();
    });

    m_lblMessage->hide();                            // visible apres le premier passage de badge

    auto *principal = new QVBoxLayout(this);
    principal->setContentsMargins(0, 4, 0, 0);
    principal->setSpacing(6);
    principal->addLayout(ligneBadge);
    principal->addWidget(m_lblEtat);
    principal->addWidget(m_lblMessage);
    principal->addWidget(m_btnCartes, 0, Qt::AlignLeft);
    principal->addWidget(m_zoneCartes);

    connect(m_btnPasser, &QPushButton::clicked, this, &PointageBadge::onPasserBadge);
    connect(m_champBadge, &QLineEdit::returnPressed, this, &PointageBadge::onPasserBadge);
    connect(m_btnAttribuer, &QPushButton::clicked, this, &PointageBadge::onAttribuer);
    connect(m_btnTesterPorte, &QPushButton::clicked, this, &PointageBadge::onTesterPorte);

    m_lecteur = new Arduino(this);
    m_arduino = new Arduino(this);

#ifdef SMARTSTITCH_WITH_SERIALPORT
    remplirPorts(m_comboLecteur);
    remplirPorts(m_comboPort);
    connect(m_btnLecteur, &QPushButton::clicked, this, &PointageBadge::onBasculerLecteur);
    connect(m_btnPorte, &QPushButton::clicked, this, &PointageBadge::onBasculerPorte);

    // --- lecteur RFID : lignes "BADGE:xxxx". Comme dans l'atelier : le signal readyRead() du port
    // serie lance le slot update_label(), qui lit la carte avec read_from_arduino(). ---
    QObject::connect(m_lecteur->getserial(), SIGNAL(readyRead()), this, SLOT(update_label()));
    connect(m_lecteur, &Arduino::etatChange, this, [this](bool connecte) {
        majEtat();
        m_btnLecteur->setText(connecte ? "Déconnecter le lecteur" : "Connecter le lecteur");
        if (!connecte)
            afficherEtatLecteur("Lecteur : carte non connectée", false);
    });

    // --- porte (servo) : "READY" au demarrage, puis "OK" apres chaque commande ---
    QObject::connect(m_arduino->getserial(), SIGNAL(readyRead()), this, SLOT(update_label_porte()));
    connect(m_arduino, &Arduino::etatChange, this, [this](bool connecte) {
        m_btnPorte->setText(connecte ? "Déconnecter la porte" : "Connecter la porte");
        if (!connecte) {
            m_sonde = Sonde::Aucune;                 // carte debranchee pendant le test
            m_porteNonConfirmee = false;
            m_dernierRecuPorte.clear();
            m_delaiSonde->stop();
            afficherEtatPorte("Porte : carte non connectée", false);
        }
        majEtat();
    });

    // --- connexion automatique : le delai de reponse de la carte testee, puis la recherche periodique ---
    m_delaiSonde = new QTimer(this);
    m_delaiSonde->setSingleShot(true);
    connect(m_delaiSonde, &QTimer::timeout, this, [this] {
        if (m_sonde == Sonde::Attente)
            poserQuestion();                         // pas de READY (la carte n'a pas redemarre) : on demande quand meme
        else if (m_sonde == Sonde::Question) {
            // La carte peut redemarrer au premier mouvement du servo (appel de courant) : FERMER est alors perdu.
            // On repose la question 3 fois avant de conclure que ce n'est pas la porte.
            if (m_essaisSonde < 3)
                poserQuestion();
            else
                conclureSonde(false, true);          // aucune reponse : carte gardee comme porte « non confirmee »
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

// Les cartes se ferment avec le widget, apres les boutons deja detruits : leurs signaux ne doivent
// plus atteindre ce widget (sinon plantage a la fermeture de l'application, porte connectee).
PointageBadge::~PointageBadge()
{
    if (m_lecteur)
        m_lecteur->disconnect(this);
    if (m_arduino)
        m_arduino->disconnect(this);
}

// La liste est relue a chaque affichage : une carte branchee apres le demarrage apparait.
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

// Nom du port choisi : celui de la liste, ou celui tape a la main (COM5). Vide = detection auto.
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

// Ligne d'etat toujours visible sous le champ « badge » : dit tout de suite si la porte et le lecteur sont
// connectes, et pourquoi une carte branchee n'est pas utilisee (port pris par la borne des evenements...).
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
    lecteur = m_lecteur->estConnecte() ? "connecté (" + m_lecteur->portUtilise() + ")" : "non connecté";

    QString texte = "Porte : " + porte + "  ·  Lecteur : " + lecteur;
    if (!m_dernierBadge.isEmpty())
        texte += "  ·  dernier badge lu : " + m_dernierBadge;

    // carte branchee mais ni utilisee ni libre : on dit pourquoi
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

// Depannage : OUVRIR directement, sans badge ni base. Dit clairement ce qui manque.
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
    // Pendant le test d'une carte, on ne sait pas encore si c'est la porte : rien ne lui est envoye.
    if (m_arduino && m_arduino->estConnecte() && m_sonde == Sonde::Aucune) {
        ecrirePorte((commande + "\n").toLatin1());   // OUVRIR ou REFUSER : une ligne
        return true;
    }
    return false;
}

// Connexion automatique des deux cartes (appelee toutes les 2,5 s).
//  - la porte est deja connectee : toute autre carte libre est le lecteur ;
//  - sinon la carte libre est testee comme porte ; si elle ne repond pas, elle devient le lecteur.
void PointageBadge::scruterCartes()
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    if (!m_automatique || m_sonde != Sonde::Aucune)
        return;
    if (m_arduino->estConnecte() && m_lecteur->estConnecte())
        return;
    const QStringList libres = Arduino::portsDisponibles();
    // Une carte reconnue comme lecteur mais dont le port n'a pas pu etre rouvert tout de suite (Windows rend le
    // port avec un petit delai) : on reessaie, au lieu de l'oublier.
    if (!m_portLecteurAttendu.isEmpty() && !m_lecteur->estConnecte()) {
        const QString attendu = m_portLecteurAttendu;
        bool branchee = false;
        for (const QString &p : libres)
            branchee = branchee || Arduino::memePort(p, attendu);
        if (!branchee || m_lecteur->connecter(attendu))
            m_portLecteurAttendu.clear();
        return;
    }
    m_portsRefuses.intersect(QSet<QString>(libres.begin(), libres.end()));   // une carte debranchee est oubliee
    QString port;
    for (const QString &p : libres)
        if (!m_portsRefuses.contains(p)) {
            port = p;
            break;
        }
    if (port.isEmpty())
        return;
    if (m_arduino->estConnecte()) {
        journaliserConnexion(m_lecteur->connecter(port) ? 0 : 1, m_lecteur);   // occupe : on reessaie au prochain passage
        return;
    }
    sonderPorte(port);
#endif
}

// Ouvre le port ; la carte redemarre (READY pour le sketch de la porte), puis on lui envoie FERMER.
void PointageBadge::sonderPorte(const QString &port)
{
#ifdef SMARTSTITCH_WITH_SERIALPORT
    const bool ouvert = m_arduino->connecter(port);
    journaliserConnexion(ouvert ? 0 : 1, m_arduino);
    if (!ouvert)
        return;                                      // port occupe : on reessaie au prochain passage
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
    m_portsRefuses.clear();                          // les autres cartes libres seront retestees
    if (m_arduino->estConnecte() && Arduino::memePort(m_arduino->portUtilise(), port))
        m_arduino->deconnecter();                    // arrete aussi un test en cours (signal etatChange)
    if (m_lecteur->estConnecte() && Arduino::memePort(m_lecteur->portUtilise(), port))
        m_lecteur->deconnecter();
}

void PointageBadge::poserQuestion()
{
    m_sonde = Sonde::Question;
    ++m_essaisSonde;
    qDebug() << "[porte] test de la carte" << m_portSonde << ": FERMER, essai" << m_essaisSonde;
    ecrirePorte("FERMER\n");                          // la porte repond OK ; le servo reste ferme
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
        // Aucun OK, aucun badge : un ancien sketch de la porte (sans reponses), une carte qui redemarre au
        // premier mouvement du servo, ou un lecteur qui n'a encore rien lu. Plutot que de prendre la carte pour
        // le lecteur (et de ne plus jamais envoyer de commande), on la garde comme porte : les commandes lui sont
        // envoyees quand meme, et si elle envoie un jour un badge elle devient le lecteur (echangerEnLecteur).
        qDebug() << "[porte] la carte" << m_portSonde << "n'a pas repondu a FERMER : gardee comme porte (non confirmee)";
        m_porteNonConfirmee = true;
        majEtat();
        return;
    }
    // La carte a envoye un badge : c'est le lecteur.
    const QString port = m_portSonde;
    qDebug() << "[lecteur] la carte" << port << "envoie des badges : prise pour le lecteur";
    m_porteNonConfirmee = false;
    m_arduino->deconnecter();
    if (m_lecteur->estConnecte())
        m_portsRefuses.insert(port);                 // troisieme carte : ignoree
    else if (!m_lecteur->connecter(port))
        m_portLecteurAttendu = port;                 // port pas encore rendu : reessaye au prochain passage
    majEtat();
}

// Connecte ou deconnecte une carte et retourne le message a afficher (vide apres une
// deconnexion : le signal etatChange s'en charge). Un port deja pris par l'autre carte est refuse.
QString PointageBadge::connecterCarte(Arduino *carte, const Arduino *autre, const QComboBox *combo,
                                      const QString &nom, bool *ok)
{
    *ok = false;
    if (carte->estConnecte()) {
        carte->deconnecter();
        return QString();
    }
    const QString nomPort = portChoisi(combo);
    // "COM5", "com5", "\\\\.\\COM5" ou "/dev/ttyACM0" designent le meme port : on compare sans prefixe ni casse.
    auto simple = [](QString n) {
        for (const QString &prefixe : {QString("\\\\.\\"), QString("/dev/")})
            if (n.startsWith(prefixe, Qt::CaseInsensitive))
                n.remove(0, prefixe.size());
        return n.toLower();
    };
    if (!nomPort.isEmpty() && autre->estConnecte() && simple(autre->portUtilise()) == simple(nomPort))
        return nom + " : ce port est déjà utilisé par l'autre carte.";
    // Detection automatique : connect_arduino() de l'atelier ; port choisi : connecter(port).
    const int ret = nomPort.isEmpty() ? carte->connect_arduino() : (carte->connecter(nomPort) ? 0 : 1);
    journaliserConnexion(ret, carte);
    if (ret == -1)
        return nom + " : aucune carte détectée. Branche l'Arduino puis réessaie.";
    if (ret == 1)
        return nom + " : carte introuvable ou occupée. Branche l'Arduino, ferme le moniteur série "
                     "de l'IDE Arduino, puis choisis son port.";
    return nom + " : démarrage de la carte (" + carte->portUtilise() + ")…";
}

// Les trois cas de l'atelier : 0 = connectee, 1 = trouvee mais pas connectee, -1 = absente.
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
    m_automatique = false;                           // depannage manuel : la recherche automatique s'arrete
    bool ok = false;
    const QString texte = connecterCarte(m_lecteur, m_arduino, m_comboLecteur, "Lecteur", &ok);
    if (!texte.isEmpty())
        afficherEtatLecteur(texte, ok);
}

void PointageBadge::onBasculerPorte()
{
    m_automatique = false;                           // depannage manuel : la recherche automatique s'arrete
    bool ok = false;
    const QString texte = connecterCarte(m_arduino, m_lecteur, m_comboPort, "Porte", &ok);
    if (!texte.isEmpty())
        afficherEtatPorte(texte, ok);
}

// Une ligne du lecteur RFID : "BADGE:04A31B2C". La carte du lecteur recoit en retour
// "OK;ENTREE" ou "OK;SORTIE" (badge accepte) ou "INCONNU" (tout le reste).
void PointageBadge::onLigneLecteur(const QString &ligne)
{
    static const QString prefixe = "BADGE:";
    if (!ligne.startsWith(prefixe, Qt::CaseInsensitive))
        return;                                      // "READY" et autres lignes : ignorees
    traiterBadgeLecteur(ligne.mid(prefixe.size()));
}

// Badge lu par le lecteur : meme traitement que le champ « badge simule », puis reponse a la carte du lecteur.
// Le numero recu est toujours affiche et ecrit dans le journal : si le badge n'est pas reconnu, on voit
// exactement ce que le lecteur a envoye (zeros manquants, minuscules, separateurs...).
void PointageBadge::traiterBadgeLecteur(const QString &brut)
{
    const QString recu = brut.trimmed();
    const QString numero = Employe::normaliserBadge(recu);
    m_dernierBadge = numero.isEmpty() ? recu : numero;
    qDebug().noquote() << "[lecteur] badge reçu :" << recu << "-> numéro" << numero;

    const Employe::ResultatPointage resultat = traiterBadge(recu);

    if (resultat == Employe::ResultatPointage::BadgeInconnu) {
        // un clic sur « Attribuer à l'employé sélectionné » suffit pour enregistrer ce badge
        m_champBadge->setText(numero);
        afficherMessage("Badge inconnu : " + numero + " — sélectionne l'employé dans le tableau puis clique sur "
                        "« Attribuer à l'employé sélectionné ».", true);
    } else if (resultat == Employe::ResultatPointage::BadgeInvalide) {
        m_champBadge->setText(recu);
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
    journaliser("→", m_lecteur->portUtilise(), reponse.toLatin1());
    m_lecteur->write_to_arduino((reponse + "\n").toLatin1());
}

// Lecteur : le signal readyRead() du port serie arrive ici (comme update_label() dans l'atelier).
// read_from_arduino() rend les lignes une par une : "READY", puis "BADGE:04A31B2C" a chaque badge.
void PointageBadge::update_label()
{
    QByteArray data;
    while (!(data = m_lecteur->read_from_arduino()).isEmpty()) {
        qDebug().noquote() << "[lecteur] reçu :" << data;
        journaliser("←", m_lecteur->portUtilise(), data);
        traiterLigneLecteur(data);
    }
}

// Porte : "READY" quand la carte a redemarre, "OK" apres chaque commande (OUVRIR, REFUSER, FERMER).
void PointageBadge::update_label_porte()
{
    QByteArray data;
    while (!(data = m_arduino->read_from_arduino()).isEmpty()) {
        qDebug().noquote() << "[porte] reçu :" << data;
        journaliser("←", m_arduino->portUtilise(), data);
        m_dernierRecuPorte = data;
        if (data == "READY") {
            afficherEtatPorte("Porte : prête (" + m_arduino->portUtilise() + ")", true);
            // la carte vient de (re)demarrer : on peut l'interroger (une carte qui redemarre en plein test est reinterrogee)
            if ((m_sonde == Sonde::Attente || m_sonde == Sonde::Question) && m_essaisSonde < 6)
                poserQuestion();
        } else if (data == "OK") {
            afficherEtatPorte("Porte : commande exécutée (" + m_arduino->portUtilise() + ")", true);
            m_porteNonConfirmee = false;             // la carte a execute une commande : c'est bien la porte
            if (m_sonde != Sonde::Aucune)
                conclureSonde(true);                 // elle a repondu a FERMER : c'est la porte
            else
                majEtat();
        } else if (data.startsWith("BADGE:") || data == "PASSAGE") {
            if (m_sonde != Sonde::Aucune) {
                // la carte testee envoie un badge : c'est le lecteur, inutile d'attendre la fin du test
                const QByteArray ligne = data;
                conclureSonde(false);
                if (ligne.startsWith("BADGE:") && m_lecteur->estConnecte())
                    traiterBadgeLecteur(QString::fromLatin1(ligne.mid(6)));   // ce passage de badge n'est pas perdu
                return;
            }
            if (m_porteNonConfirmee) {
                echangerEnLecteur(data);             // la carte « porte » envoie des badges : c'est le lecteur
                return;
            }
        } else if (m_porteNonConfirmee) {
            majEtat();                               // la ligne d'etat cite le dernier message recu
        }
    }
}

// La carte gardee comme porte (non confirmee) vient d'envoyer BADGE:xxxx ou PASSAGE : c'est le lecteur (ou la borne).
// Si un lecteur etait deja connecte, c'etait en realite la porte : les deux cartes echangent leur role.
void PointageBadge::echangerEnLecteur(const QByteArray &premiereLigne)
{
    const QString port = m_arduino->portUtilise();
    qDebug() << "[lecteur] la carte" << port << "envoie des badges : c'est le lecteur";
    if (m_lecteur->estConnecte()) {
        // un lecteur etait deja connecte : c'etait en realite la porte. Le badge de ce passage est quand meme
        // enregistre dans la base ; la porte, pas encore redemarree, ne peut pas lui repondre.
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
        traiterBadge(QString::fromLatin1(premiereLigne.mid(6)));      // le badge n'est pas perdu : la base est mise a jour
    majEtat();
}

void PointageBadge::traiterLigneLecteur(const QByteArray &data)
{
    if (data == "READY") {
        afficherEtatLecteur("Lecteur : prêt (" + m_lecteur->portUtilise() + ")", true);
        // Une carte « porte » non confirmee existe : cette carte-ci est peut-etre la vraie porte. On lui pose la
        // meme question (FERMER) : si elle repond OK, les deux cartes echangent leur role.
        if (m_porteNonConfirmee && m_arduino->estConnecte()) {
            journaliser("→", m_lecteur->portUtilise(), "FERMER");
            m_lecteur->write_to_arduino("FERMER\n");
        }
    } else if (data == "OK") {
        // seule la carte de la porte repond « OK » : celle-ci est la porte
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
    const QString portPorte = m_arduino->portUtilise();    // etait pris pour la porte
    const QString portLecteur = m_lecteur->portUtilise();  // etait pris pour le lecteur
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

void PointageBadge::onPasserBadge()
{
    traiterBadge(m_champBadge->text());
}

void PointageBadge::onAttribuer()
{
    const QString numero = Employe::normaliserBadge(m_champBadge->text());
    QString erreur;
    if (!Employe::badgeValide(numero, &erreur)) {
        afficherMessage(erreur, true);
        return;
    }
    emit attributionDemandee(numero);
}

Employe::ResultatPointage PointageBadge::traiterBadge(const QString &numero)
{
    Employe employe;
    QString message;
    const Employe::ResultatPointage resultat = Employe::pointerBadge(numero, &employe, &message);

    const bool acces = resultat == Employe::ResultatPointage::Entree
                       || resultat == Employe::ResultatPointage::Sortie;

    // La base est a jour ; la porte suit : OUVRIR pour un badge accepte, REFUSER dans tous les
    // autres cas (inconnu, employe inactif, numero illisible, base indisponible).
    const bool envoye = commanderPorte(acces ? "OUVRIR" : "REFUSER");

    const QString suite = !envoye ? " · porte non connectée"
                                  : m_porteNonConfirmee ? " · commande envoyée à " + m_arduino->portUtilise()
                                                          + " (la carte n'a encore jamais répondu)"
                                  : (acces ? " · porte ouverte" : " · porte fermée");
    afficherMessage(message + suite, !acces);

    if (resultat != Employe::ResultatPointage::BadgeInvalide)
        m_champBadge->clear();                       // un numero mal tape reste affiche pour etre corrige
    emit pointageEffectue(employe, resultat, message);
    return resultat;
}
