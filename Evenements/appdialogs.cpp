#include "appdialogs.h"

#include <QCheckBox>
#include <QDir>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QRegularExpressionValidator>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QStandardPaths>
#include <QValidator>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QLabel *fieldLabel(const QString &text, QWidget *parent)
{
    auto *l = new QLabel(text, parent);
    l->setProperty("cssClass", "field");           // style « field » du QSS de l'application
    return l;
}

QLabel *hintLabel(const QString &text, QWidget *parent)
{
    auto *l = new QLabel(text, parent);
    l->setProperty("cssClass", "hint");
    l->setWordWrap(true);
    return l;
}

QPushButton *primaryButton(const QString &text, QWidget *parent)
{
    auto *b = new QPushButton(text, parent);
    b->setObjectName("btnEnregistrerEvt");             // même style que « Enregistrer » de la fiche
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QPushButton *plainButton(const QString &text, QWidget *parent)
{
    auto *b = new QPushButton(text, parent);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QString safeName(const QString &s)
{
    QString r = s.simplified();
    r.replace(QRegularExpression(QStringLiteral("[^\\p{L}\\p{N}]+")), QStringLiteral("_"));
    while (r.startsWith('_')) r.remove(0, 1);
    while (r.endsWith('_'))   r.chop(1);
    return r.isEmpty() ? QStringLiteral("Evenement") : r;
}

} // namespace

// ======================================================================
//  ClientDialog
// ======================================================================
ClientDialog::ClientDialog(const QString &title, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(title);
    setModal(true);
    setMinimumWidth(440);

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(20, 18, 20, 18);
    lay->setSpacing(8);

    // memes regles de saisie que le module Clients (Client::valider)
    const QRegularExpression lettres(QStringLiteral("^[\\p{L} '\\-]*$"));
    auto *grille = new QGridLayout;
    grille->setHorizontalSpacing(12);
    grille->setVerticalSpacing(6);
    grille->addWidget(fieldLabel(QStringLiteral("Nom"), this), 0, 0);
    grille->addWidget(fieldLabel(QStringLiteral("Prénom"), this), 0, 1);
    m_nom = new QLineEdit(this);
    m_nom->setPlaceholderText(QStringLiteral("Nom (lettres uniquement)"));
    m_nom->setValidator(new QRegularExpressionValidator(lettres, m_nom));
    m_nom->setMaxLength(100);
    m_prenom = new QLineEdit(this);
    m_prenom->setPlaceholderText(QStringLiteral("Prénom (lettres uniquement)"));
    m_prenom->setValidator(new QRegularExpressionValidator(lettres, m_prenom));
    m_prenom->setMaxLength(100);
    grille->addWidget(m_nom, 1, 0);
    grille->addWidget(m_prenom, 1, 1);
    grille->addWidget(fieldLabel(QStringLiteral("Email"), this), 2, 0);
    grille->addWidget(fieldLabel(QStringLiteral("Téléphone"), this), 2, 1);
    m_email = new QLineEdit(this);
    m_email->setPlaceholderText(QStringLiteral("nom@domaine.com"));
    m_email->setMaxLength(100);
    m_tel = new QLineEdit(this);
    m_tel->setPlaceholderText(QStringLiteral("8 à 12 chiffres"));
    m_tel->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("^[0-9 ]{0,12}$")), m_tel));
    grille->addWidget(m_email, 3, 0);
    grille->addWidget(m_tel, 3, 1);
    lay->addLayout(grille);

    lay->addWidget(fieldLabel(QStringLiteral("Photo (facultatif, conservée sur ce PC)"), this));
    auto *row = new QHBoxLayout;
    row->setSpacing(8);
    m_preview = new QLabel(QStringLiteral("🖼"), this);
    m_preview->setProperty("cssClass", "imagePreview");
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setFixedSize(56, 56);
    m_btnPhoto = plainButton(QStringLiteral("Choisir une photo…"), this);
    m_btnRetirer = plainButton(QStringLiteral("Retirer"), this);
    row->addWidget(m_preview);
    row->addWidget(m_btnPhoto, 1);
    row->addWidget(m_btnRetirer);
    lay->addLayout(row);

    lay->addWidget(hintLabel(QStringLiteral("Le client est enregistré dans la base (module Clients) : il est aussitôt "
                                            "disponible dans les événements et dans la page Clients."), this));

    lay->addSpacing(8);
    auto *btns = new QHBoxLayout;
    btns->setSpacing(10);
    auto *ok = primaryButton(QStringLiteral("💾  Enregistrer"), this);
    auto *cancel = plainButton(QStringLiteral("✖  Annuler"), this);
    btns->addWidget(ok);
    btns->addWidget(cancel);
    lay->addLayout(btns);

    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_btnPhoto, &QPushButton::clicked, this, &ClientDialog::choisirPhoto);
    connect(m_btnRetirer, &QPushButton::clicked, this, &ClientDialog::retirerPhoto);
    ok->setDefault(true);
    updatePreview();
}

void ClientDialog::setClient(const QString &nom, const QString &prenom, const QString &email,
                             const QString &telephone, const QString &image)
{
    m_nom->setText(nom);
    m_prenom->setText(prenom);
    m_email->setText(email);
    m_tel->setText(telephone);
    m_image = image;
    updatePreview();
}

QString ClientDialog::nom() const       { return m_nom->text().simplified(); }
QString ClientDialog::prenom() const    { return m_prenom->text().simplified(); }
QString ClientDialog::email() const     { return m_email->text().trimmed(); }
QString ClientDialog::telephone() const { return m_tel->text().trimmed(); }

void ClientDialog::updatePreview()
{
    if (!m_image.isEmpty() && QFileInfo::exists(m_image)) {
        m_preview->setPixmap(QPixmap(m_image).scaled(56, 56, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
        m_btnPhoto->setText(QFileInfo(m_image).fileName());
        m_btnRetirer->setEnabled(true);
    } else {
        m_preview->setPixmap(QPixmap());
        m_preview->setText(QStringLiteral("🖼"));
        m_btnPhoto->setText(QStringLiteral("Choisir une photo…"));
        m_btnRetirer->setEnabled(false);
    }
}

void ClientDialog::choisirPhoto()
{
    const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Choisir une photo"), QString(),
                                                      QStringLiteral("Images (*.png *.jpg *.jpeg *.bmp *.webp)"));
    if (path.isEmpty()) return;
    m_image = path;
    updatePreview();
}

void ClientDialog::retirerPhoto()
{
    m_image.clear();
    updatePreview();
}

void ClientDialog::accept()
{
    if (m_check) {
        const QString err = m_check(*this);
        if (!err.isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("Client"), err);
            return;
        }
    }
    QDialog::accept();
}

// ======================================================================
//  PosterViewerDialog
// ======================================================================
PosterViewerDialog::PosterViewerDialog(const QImage &poster, const QString &eventName, const QString &modeText,
                                       QWidget *parent)
    : QDialog(parent), m_poster(poster), m_name(eventName)
{
    setWindowTitle(QStringLiteral("Affiche — %1").arg(eventName));
    setModal(true);

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(20, 16, 20, 16);
    lay->setSpacing(10);

    lay->addWidget(hintLabel(modeText, this));

    // l'affiche est affichée en entier, à une taille adaptée à l'écran
    int maxH = 900;
    if (QScreen *sc = QGuiApplication::primaryScreen())
        maxH = std::max(480, int(sc->availableGeometry().height() * 0.72));
    const QImage shown = poster.scaledToHeight(maxH, Qt::SmoothTransformation);
    auto *img = new QLabel(this);
    img->setPixmap(QPixmap::fromImage(shown));
    img->setAlignment(Qt::AlignCenter);
    lay->addWidget(img, 1, Qt::AlignCenter);

    auto *btns = new QHBoxLayout;
    btns->setSpacing(10);
    auto *save = primaryButton(QStringLiteral("💾  Enregistrer sous…"), this);
    auto *regen = plainButton(QStringLiteral("🔄  Régénérer"), this);
    auto *close = plainButton(QStringLiteral("OK"), this);
    btns->addWidget(save);
    btns->addWidget(regen);
    btns->addStretch(1);
    btns->addWidget(close);
    lay->addLayout(btns);

    connect(save, &QPushButton::clicked, this, &PosterViewerDialog::enregistrerSous);
    connect(regen, &QPushButton::clicked, this, [this]() { accept(); emit regenerateRequested(); });
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
}

void PosterViewerDialog::enregistrerSous()
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (dir.isEmpty())
        dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    const QString def = dir + QStringLiteral("/Affiche_") + safeName(m_name) + QStringLiteral(".png");
    QString selected;
    QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Enregistrer l'affiche"), def,
                                                QStringLiteral("PNG (*.png);;JPEG (*.jpg *.jpeg)"), &selected);
    if (path.isEmpty()) return;
    if (QFileInfo(path).suffix().isEmpty())
        path += selected.startsWith(QLatin1String("JPEG")) ? QStringLiteral(".jpg") : QStringLiteral(".png");
    const bool ok = m_poster.save(path, nullptr, 95);
    if (!ok)
        QMessageBox::warning(this, QStringLiteral("Enregistrer l'affiche"),
                             QStringLiteral("L'affiche n'a pas pu être enregistrée :\n") + QDir::toNativeSeparators(path));
}

// ======================================================================
//  AiSettingsDialog
// ======================================================================
AiSettingsDialog::AiSettingsDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Paramètres de l'IA — affiches"));
    setModal(true);
    setMinimumWidth(480);

    const PosterSettings s = PosterSettings::load();

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(20, 18, 20, 18);
    lay->setSpacing(8);

    lay->addWidget(hintLabel(
        QStringLiteral("L'IA crée le visuel de l'affiche à partir du titre, du type, de la description, du lieu et de "
                       "l'image de l'événement. Le texte (titre, date, heure, lieu) est ensuite ajouté par l'application "
                       "pour qu'il reste net et sans faute."), this));

    lay->addWidget(fieldLabel(QStringLiteral("Clé API"), this));
    m_key = new QLineEdit(s.apiKey, this);
    m_key->setEchoMode(QLineEdit::Password);
    m_key->setPlaceholderText(QStringLiteral("sk-…  (ou variable d'environnement GEVENTS_AI_API_KEY)"));
    lay->addWidget(m_key);
    lay->addWidget(hintLabel(QStringLiteral("La clé est enregistrée sur cet ordinateur, dans les réglages de l'application."), this));

    lay->addWidget(fieldLabel(QStringLiteral("Adresse de l'API (compatible OpenAI Images)"), this));
    m_url = new QLineEdit(s.baseUrl, this);
    lay->addWidget(m_url);

    lay->addWidget(fieldLabel(QStringLiteral("Modèle"), this));
    m_model = new QLineEdit(s.model, this);
    lay->addWidget(m_model);

    lay->addWidget(fieldLabel(QStringLiteral("Qualité"), this));
    m_quality = new QComboBox(this);
    m_quality->addItems({ QStringLiteral("low"), QStringLiteral("medium"), QStringLiteral("high"), QStringLiteral("auto") });
    m_quality->setCurrentText(s.quality);
    lay->addWidget(m_quality);

    m_auto = new QCheckBox(QStringLiteral("Générer automatiquement l'affiche à la création d'un événement"), this);
    m_auto->setChecked(s.autoGenerate);
    lay->addWidget(m_auto);

    lay->addSpacing(8);
    auto *btns = new QHBoxLayout;
    btns->setSpacing(10);
    auto *ok = primaryButton(QStringLiteral("💾  Enregistrer"), this);
    auto *cancel = plainButton(QStringLiteral("✖  Annuler"), this);
    btns->addWidget(ok);
    btns->addWidget(cancel);
    lay->addLayout(btns);

    connect(ok, &QPushButton::clicked, this, &AiSettingsDialog::enregistrer);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
}

void AiSettingsDialog::enregistrer()
{
    PosterSettings s;
    s.apiKey = m_key->text().trimmed();
    s.baseUrl = m_url->text().trimmed();
    s.model = m_model->text().trimmed();
    s.quality = m_quality->currentText();
    s.autoGenerate = m_auto->isChecked();
    if (s.baseUrl.isEmpty()) s.baseUrl = PosterSettings().baseUrl;
    if (s.model.isEmpty())   s.model   = PosterSettings().model;
    s.save();
    accept();
}
