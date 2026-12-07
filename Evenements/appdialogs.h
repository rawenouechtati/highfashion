#ifndef APPDIALOGS_H
#define APPDIALOGS_H

#include <QDialog>
#include <QImage>
#include <QString>

#include <functional>
#include <utility>

#include "posterservice.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QValidator;

// ----------------------------------------------------------------------
//  Ajout / modification d'un client depuis le module Evenements.
//  Le client est enregistre dans la table Oracle CLIENT (classe Client du module Clients) :
//  nom, prenom, email, telephone. La photo (facultative) reste sur ce PC.
// ----------------------------------------------------------------------
class ClientDialog : public QDialog
{
    Q_OBJECT
public:
    explicit ClientDialog(const QString &title, QWidget *parent = nullptr);

    // renvoie un message d'erreur (non vide) si la saisie est refusee
    void setCheckFunction(std::function<QString(const ClientDialog &)> fn) { m_check = std::move(fn); }
    void setClient(const QString &nom, const QString &prenom, const QString &email,
                   const QString &telephone, const QString &image);

    QString nom() const;
    QString prenom() const;
    QString email() const;
    QString telephone() const;
    QString imagePath() const { return m_image; }

    void accept() override;

private slots:
    void choisirPhoto();
    void retirerPhoto();

private:
    void updatePreview();

    QLineEdit   *m_nom;
    QLineEdit   *m_prenom;
    QLineEdit   *m_email;
    QLineEdit   *m_tel;
    QLabel      *m_preview;
    QPushButton *m_btnPhoto;
    QPushButton *m_btnRetirer;
    QString      m_image;
    std::function<QString(const ClientDialog &)> m_check;
};

// ----------------------------------------------------------------------
//  Visualisation de l'affiche générée
// ----------------------------------------------------------------------
class PosterViewerDialog : public QDialog
{
    Q_OBJECT
public:
    PosterViewerDialog(const QImage &poster, const QString &eventName, const QString &modeText,
                       QWidget *parent = nullptr);

signals:
    void regenerateRequested();

private slots:
    void enregistrerSous();

private:
    QImage  m_poster;
    QString m_name;
};

// ----------------------------------------------------------------------
//  Réglages du service d'IA
// ----------------------------------------------------------------------
class AiSettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit AiSettingsDialog(QWidget *parent = nullptr);

private slots:
    void enregistrer();

private:
    QLineEdit *m_key;
    QLineEdit *m_url;
    QLineEdit *m_model;
    QComboBox *m_quality;
    QCheckBox *m_auto;
};

#endif // APPDIALOGS_H
