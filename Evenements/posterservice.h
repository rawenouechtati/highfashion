#ifndef POSTERSERVICE_H
#define POSTERSERVICE_H

#include <QImage>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QString>

class QNetworkAccessManager;

// Réglages du service d'IA (enregistrés dans QSettings, clé API aussi lisible via GEVENTS_AI_API_KEY)
struct PosterSettings
{
    QString apiKey;
    QString baseUrl = QStringLiteral("https://api.openai.com/v1");
    QString model   = QStringLiteral("gpt-image-1");
    QString quality = QStringLiteral("medium");
    bool    autoGenerate = true;      // génération automatique à la création d'un événement

    bool configured() const { return !apiKey.trimmed().isEmpty(); }
    static PosterSettings load();
    void save() const;
};

// Données de l'événement utilisées pour l'affiche
struct PosterInput
{
    int     eventId = 0;
    QString nom, type, date, heure, lieu, description, imagePath;
};

// Génération d'affiche : l'IA crée le visuel (à partir du titre, de la description, du lieu et de
// l'image de l'événement) ; l'application ajoute ensuite le texte (titre, date, lieu) elle-même,
// pour qu'il soit net et sans faute. Sans clé API, une version « locale » (sans IA) est composée.
class PosterService : public QObject
{
    Q_OBJECT
public:
    explicit PosterService(QObject *parent = nullptr);
    ~PosterService() override;

    bool isRunning() const { return m_running; }
    int  runningEventId() const { return m_running ? m_in.eventId : -1; }

    void start(const PosterInput &in, const PosterSettings &settings);   // IA si clé, sinon version locale
    void startLocal(const PosterInput &in);                              // version locale (sans IA)
    void cancel();

    static QImage  compose(const PosterInput &in, const QImage &art, bool aiArt);
    static QString buildPrompt(const PosterInput &in, bool withPhoto);

signals:
    // mode : "ia", "local" ou "annule" ; message : raison du repli local (éventuellement vide)
    void finished(int eventId, const QImage &poster, const QString &mode, const QString &message);

private slots:
    void onReplyFinished();

private:
    void finishWithArt(const QImage &art);
    void finishLocal(const QString &reason);
    void emitCancelled();

    QNetworkAccessManager *m_nam = nullptr;
    QPointer<QNetworkReply> m_reply;
    PosterInput    m_in;
    PosterSettings m_settings;
    bool m_running = false;
    bool m_cancelled = false;
    int  m_step = 0;                  // 0 = génération, 1 = téléchargement de l'image par URL
};

#endif // POSTERSERVICE_H
