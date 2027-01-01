#include "connexion.h"
#include "validationui.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QCheckBox>
#include <QToolButton>
#include <QPushButton>
#include <QSettings>
#include <QMessageBox>
#include <QFont>
#include <QPainter>
#include <QPaintEvent>

Connexion::Connexion(QWidget *parent)
    : QDialog(parent)
{
    m_imageFond = QPixmap(":/images/fond_connexion.png");

    construireInterface();
    chargerIdentifiantMemorise();
}

void Connexion::paintEvent(QPaintEvent *event)
{
    if (!m_imageFond.isNull()) {
        QPainter peintre(this);
        const qreal ratioEcran = devicePixelRatioF();
        QPixmap imageMiseAEchelle = m_imageFond.scaled(size() * ratioEcran,
                                                        Qt::KeepAspectRatioByExpanding,
                                                        Qt::SmoothTransformation);
        imageMiseAEchelle.setDevicePixelRatio(ratioEcran);
        int x = (width() - int(imageMiseAEchelle.width() / ratioEcran)) / 2;
        int y = (height() - int(imageMiseAEchelle.height() / ratioEcran)) / 2;
        peintre.drawPixmap(x, y, imageMiseAEchelle);
    }
    QDialog::paintEvent(event);
}

void Connexion::construireInterface()
{
    setWindowTitle("Connexion - SmartStitch");
    resize(900, 560);
    setStyleSheet("QDialog { background-color: #F2EADD; }");

    QFrame *carte = new QFrame(this);
    carte->setObjectName("carteConnexion");
    carte->setFixedWidth(380);
    carte->setStyleSheet(
        "#carteConnexion {"
        "  background-color: #FFFDF8;"
        "  border-radius: 16px;"
        "  border: 1px solid #E6DCC8;"
        "}"
        );

    QVBoxLayout *layoutCarte = new QVBoxLayout(carte);
    layoutCarte->setContentsMargins(36, 22, 36, 18);
    layoutCarte->setSpacing(8);

    QLabel *labelLogo = new QLabel(carte);
    QPixmap imageLogo(":/images/logo_smartstitch.png");
    if (!imageLogo.isNull()) {
        const qreal ratioEcran = devicePixelRatioF();
        QPixmap logoMisEAEchelle = imageLogo.scaledToHeight(
            int(110 * ratioEcran), Qt::SmoothTransformation);
        logoMisEAEchelle.setDevicePixelRatio(ratioEcran);
        labelLogo->setPixmap(logoMisEAEchelle);
    } else {
        labelLogo->setTextFormat(Qt::RichText);
        labelLogo->setText(
            "<span style=\"color:#1F3A4D;\">Smart</span>"
            "<span style=\"color:#8B1E2D;\">Stitch</span>"
            );
        QFont policeLogo("Playfair Display", 26, QFont::Bold);
        labelLogo->setFont(policeLogo);
    }
    labelLogo->setAlignment(Qt::AlignCenter);

    QFrame *ligne = new QFrame(carte);
    ligne->setFixedHeight(1);
    ligne->setStyleSheet("background-color: #E6DCC8;");

    m_champIdentifiant = new QLineEdit(carte);
    m_champIdentifiant->setPlaceholderText("Identifiant ou email");
    m_champIdentifiant->setFixedHeight(42);
    m_champIdentifiant->setStyleSheet(
        "QLineEdit {"
        "  border: 1px solid #DED5C2;"
        "  border-radius: 8px;"
        "  padding: 0 12px;"
        "  background-color: #FFFFFF;"
        "}"
        "QLineEdit:focus { border: 1px solid #8B1E2D; }"
        );

    QFrame *conteneurMotDePasse = new QFrame(carte);
    conteneurMotDePasse->setFixedHeight(42);
    conteneurMotDePasse->setStyleSheet(
        "QFrame {"
        "  border: 1px solid #DED5C2;"
        "  border-radius: 8px;"
        "  background-color: #FFFFFF;"
        "}"
        );
    QHBoxLayout *layoutMotDePasse = new QHBoxLayout(conteneurMotDePasse);
    layoutMotDePasse->setContentsMargins(12, 0, 8, 0);
    layoutMotDePasse->setSpacing(4);

    m_champMotDePasse = new QLineEdit(conteneurMotDePasse);
    m_champMotDePasse->setPlaceholderText("Mot de passe");
    m_champMotDePasse->setEchoMode(QLineEdit::Password);
    m_champMotDePasse->setFrame(false);
    m_champMotDePasse->setStyleSheet("background: transparent;");

    m_boutonOeil = new QToolButton(conteneurMotDePasse);
    m_boutonOeil->setText("Afficher");
    m_boutonOeil->setCursor(Qt::PointingHandCursor);
    m_boutonOeil->setStyleSheet(
        "QToolButton { border: none; background: transparent; color: #8A8375; font-size: 10px; }"
        );
    connect(m_boutonOeil, &QToolButton::clicked, this, &Connexion::onBasculerAffichageMotDePasse);

    layoutMotDePasse->addWidget(m_champMotDePasse);
    layoutMotDePasse->addWidget(m_boutonOeil);

    QHBoxLayout *layoutOptions = new QHBoxLayout();
    m_caseSouvenir = new QCheckBox("Se souvenir de moi", carte);
    m_caseSouvenir->setStyleSheet("color: #5A5347; font-size: 11px;");

    QPushButton *boutonOublie = new QPushButton("Mot de passe oublié ?", carte);
    boutonOublie->setFlat(true);
    boutonOublie->setCursor(Qt::PointingHandCursor);
    boutonOublie->setStyleSheet(
        "QPushButton { border: none; color: #8B1E2D; font-size: 11px; }"
        "QPushButton:hover { text-decoration: underline; }"
        );
    connect(boutonOublie, &QPushButton::clicked, this, &Connexion::onMotDePasseOublieClicked);

    layoutOptions->addWidget(m_caseSouvenir);
    layoutOptions->addStretch();
    layoutOptions->addWidget(boutonOublie);

    m_labelErreur = new QLabel(carte);
    m_labelErreur->setStyleSheet("color: #B3261E; font-size: 11px;");
    m_labelErreur->setWordWrap(true);
    m_labelErreur->hide();

    QPushButton *boutonConnexion = new QPushButton("Se connecter", carte);
    m_boutonConnexion = boutonConnexion;
    boutonConnexion->setFixedHeight(44);
    boutonConnexion->setCursor(Qt::PointingHandCursor);
    boutonConnexion->setStyleSheet(
        "QPushButton {"
        "  background-color: #8B1E2D;"
        "  color: white;"
        "  border-radius: 8px;"
        "  font-weight: bold;"
        "  font-size: 13px;"
        "}"
        "QPushButton:hover { background-color: #7A1A28; }"
        "QPushButton:pressed { background-color: #671621; }"
        "QPushButton:disabled { background-color: #D3C4C7; color: #F7F1F2; }"
        );
    connect(boutonConnexion, &QPushButton::clicked, this, &Connexion::onSeConnecterClicked);
    connect(m_champIdentifiant, &QLineEdit::returnPressed, boutonConnexion, &QPushButton::click);
    connect(m_champMotDePasse, &QLineEdit::returnPressed, boutonConnexion, &QPushButton::click);

    layoutCarte->addWidget(labelLogo);
    layoutCarte->addSpacing(4);
    layoutCarte->addWidget(ligne);
    layoutCarte->addSpacing(6);
    layoutCarte->addWidget(m_champIdentifiant);
    layoutCarte->addWidget(conteneurMotDePasse);
    layoutCarte->addLayout(layoutOptions);
    layoutCarte->addWidget(m_labelErreur);
    layoutCarte->addSpacing(4);
    layoutCarte->addWidget(boutonConnexion);

    m_champIdentifiant->setMaxLength(100);
    m_champMotDePasse->setMaxLength(100);
    m_validation = new ValidationFormulaire(this);
    m_validation->attacherChamp(m_champIdentifiant,
        [](const QString &v, QString *e) { return Employe::emailValide(v, e); });
    m_validation->attacherChamp(m_champMotDePasse,
        [](const QString &v, QString *e) { return Employe::motDePasseValide(v, e, true); },
        conteneurMotDePasse);
    connect(m_validation, &ValidationFormulaire::etatChange, boutonConnexion, &QPushButton::setEnabled);
    m_validation->evaluer();
    connect(m_champIdentifiant, &QLineEdit::textEdited, m_labelErreur, &QLabel::hide);
    connect(m_champMotDePasse, &QLineEdit::textEdited, m_labelErreur, &QLabel::hide);

    QHBoxLayout *layoutPrincipal = new QHBoxLayout(this);
    layoutPrincipal->addStretch();
    layoutPrincipal->addWidget(carte, 0, Qt::AlignVCenter);
    layoutPrincipal->addStretch();
}

void Connexion::chargerIdentifiantMemorise()
{
    QSettings parametres;
    const QString identifiant = parametres.value("connexion/identifiant").toString();
    if (!identifiant.isEmpty()) {
        m_champIdentifiant->setText(identifiant);
        m_caseSouvenir->setChecked(true);
        m_champMotDePasse->setFocus();
    }
}

void Connexion::onBasculerAffichageMotDePasse()
{
    m_motDePasseVisible = !m_motDePasseVisible;
    m_champMotDePasse->setEchoMode(m_motDePasseVisible ? QLineEdit::Normal : QLineEdit::Password);
    m_boutonOeil->setText(m_motDePasseVisible ? "Masquer" : "Afficher");
}

void Connexion::onMotDePasseOublieClicked()
{
    QMessageBox::information(this, "Mot de passe oublié",
                              "Contacte un administrateur pour réinitialiser ton mot de passe.");
}

void Connexion::onSeConnecterClicked()
{
    const QString identifiant = m_champIdentifiant->text().trimmed();
    const QString motDePasse = m_champMotDePasse->text();

    if (!m_validation->revalider()) {
        if (QWidget *fautif = m_validation->premierEnErreur())
            fautif->setFocus();
        return;
    }

    Employe employeTrouve;
    QString erreur;
    if (!Employe::authentifier(identifiant, motDePasse, employeTrouve, &erreur)) {
        m_labelErreur->setText(erreur.isEmpty()
            ? "Identifiant ou mot de passe incorrect."
            : erreur);
        m_labelErreur->show();
        return;
    }

    if (!employeTrouve.estGerant()) {
        m_labelErreur->setText("Accès réservé au gérant. Cette application est un outil de gestion de l'atelier, "
                               "elle n'est pas destinée aux employés.");
        m_labelErreur->show();
        return;
    }

    if (employeTrouve.statut().compare("Inactif", Qt::CaseInsensitive) == 0) {
        m_labelErreur->setText("Ce compte est désactivé. Contacte un administrateur.");
        m_labelErreur->show();
        return;
    }

    m_employeConnecte = employeTrouve;

    QSettings parametres;
    if (m_caseSouvenir->isChecked())
        parametres.setValue("connexion/identifiant", identifiant);
    else
        parametres.remove("connexion/identifiant");

    accept();
}
