#include "pointagebadge.h"
#include "arduino.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QShowEvent>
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
    for (QPushButton *b : {m_btnLecteur, m_btnPorte}) {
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

    // Les deux cartes Arduino sont rangees dans une zone repliable : elle ne sert qu'a brancher le
    // materiel, et la page Employes n'a pas de place a perdre.
    m_zoneCartes = new QWidget(this);
    auto *cartes = new QVBoxLayout(m_zoneCartes);
    cartes->setContentsMargins(0, 0, 0, 0);
    cartes->setSpacing(8);
    cartes->addLayout(ligneLecteur);
    cartes->addLayout(lignePorte);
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

    m_lblMessage->hide();                            // visible apres le premier passage de badge

    auto *principal = new QVBoxLayout(this);
    principal->setContentsMargins(0, 4, 0, 0);
    principal->setSpacing(6);
    principal->addLayout(ligneBadge);
    principal->addWidget(m_lblMessage);
    principal->addWidget(m_btnCartes, 0, Qt::AlignLeft);
    principal->addWidget(m_zoneCartes);

    connect(m_btnPasser, &QPushButton::clicked, this, &PointageBadge::onPasserBadge);
    connect(m_champBadge, &QLineEdit::returnPressed, this, &PointageBadge::onPasserBadge);
    connect(m_btnAttribuer, &QPushButton::clicked, this, &PointageBadge::onAttribuer);

    m_lecteur = new Arduino(this);
    m_arduino = new Arduino(this);

#ifdef SMARTSTITCH_WITH_SERIALPORT
    remplirPorts(m_comboLecteur);
    remplirPorts(m_comboPort);
    connect(m_btnLecteur, &QPushButton::clicked, this, &PointageBadge::onBasculerLecteur);
    connect(m_btnPorte, &QPushButton::clicked, this, &PointageBadge::onBasculerPorte);

    // --- lecteur RFID : lignes "BADGE:xxxx" ---
    connect(m_lecteur, &Arduino::pret, this, [this] {
        afficherEtatLecteur("Lecteur : prêt (" + m_lecteur->portUtilise() + ")", true);
    });
    connect(m_lecteur, &Arduino::ligneRecue, this, &PointageBadge::onLigneLecteur);
    connect(m_lecteur, &Arduino::etatChange, this, [this](bool connecte) {
        m_btnLecteur->setText(connecte ? "Déconnecter le lecteur" : "Connecter le lecteur");
        if (!connecte)
            afficherEtatLecteur("Lecteur : carte non connectée", false);
    });

    // --- porte (servo) : repond "OK" a chaque commande ---
    connect(m_arduino, &Arduino::pret, this, [this] {
        afficherEtatPorte("Porte : prête (" + m_arduino->portUtilise() + ")", true);
    });
    connect(m_arduino, &Arduino::ligneRecue, this, [this](const QString &ligne) {
        if (ligne == "OK")
            afficherEtatPorte("Porte : commande exécutée (" + m_arduino->portUtilise() + ")", true);
    });
    connect(m_arduino, &Arduino::etatChange, this, [this](bool connecte) {
        m_btnPorte->setText(connecte ? "Déconnecter la porte" : "Connecter la porte");
        if (!connecte)
            afficherEtatPorte("Porte : carte non connectée", false);
    });
    afficherEtatLecteur("Lecteur : carte non connectée", false);
    afficherEtatPorte("Porte : carte non connectée", false);
#else
    m_comboLecteur->hide();
    m_btnLecteur->hide();
    m_comboPort->hide();
    m_btnPorte->hide();
    afficherEtatLecteur("Lecteur : module Qt Serial Port absent", false);
    afficherEtatPorte("Porte : module Qt Serial Port absent (seule la base est mise à jour)", false);
#endif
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
}

void PointageBadge::afficherEtatLecteur(const QString &texte, bool ok)
{
    m_lblLecteur->setStyleSheet(couleur(ok ? VERT : BLEU));
    m_lblLecteur->setText(texte);
}

bool PointageBadge::commanderPorte(const QString &commande)
{
    if (m_arduino && m_arduino->estConnecte())
        return m_arduino->envoyer(commande);
    return false;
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
    if (!carte->connecter(nomPort))
        return nom + " : carte introuvable ou occupée. Branche l'Arduino, ferme le moniteur série "
                     "de l'IDE Arduino, puis choisis son port.";
    return nom + " : démarrage de la carte (" + carte->portUtilise() + ")…";
}

void PointageBadge::onBasculerLecteur()
{
    bool ok = false;
    const QString texte = connecterCarte(m_lecteur, m_arduino, m_comboLecteur, "Lecteur", &ok);
    if (!texte.isEmpty())
        afficherEtatLecteur(texte, ok);
}

void PointageBadge::onBasculerPorte()
{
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
    const Employe::ResultatPointage resultat = traiterBadge(ligne.mid(prefixe.size()));

    QString reponse = "INCONNU";
    if (resultat == Employe::ResultatPointage::Entree)
        reponse = "OK;ENTREE";
    else if (resultat == Employe::ResultatPointage::Sortie)
        reponse = "OK;SORTIE";
    m_lecteur->envoyer(reponse);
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

    QString suite = acces ? " · porte ouverte" : " · porte fermée";
    if (!envoye)
        suite += " (carte non connectée : seule la base est mise à jour)";
    afficherMessage(message + suite, !acces);

    if (resultat != Employe::ResultatPointage::BadgeInvalide)
        m_champBadge->clear();                       // un numero mal tape reste affiche pour etre corrige
    emit pointageEffectue(employe, resultat, message);
    return resultat;
}
