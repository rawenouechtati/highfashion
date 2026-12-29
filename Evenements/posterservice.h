#ifndef POSTERSERVICE_H
#define POSTERSERVICE_H

#include <QImage>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QString>

class QNetworkAccessManager;

struct PosterSettings
{
    QString apiKey;
    QString baseUrl = QStringLiteral("https://api.openai.com/v1");
    QString model   = QStringLiteral("gpt-image-1");
    QString quality = QStringLiteral("medium");
    bool    autoGenerate = true;

    bool configured() const { return !apiKey.trimmed().isEmpty(); }
    static PosterSettings load();
    void save() const;
};

struct PosterInput
{
    int     eventId = 0;
    QString nom, type, date, heure, lieu, description, imagePath;
};

class PosterService : public QObject
{
    Q_OBJECT
public:
    explicit PosterService(QObject *parent = nullptr);
    ~PosterService() override;

    bool isRunning() const { return m_running; }
    int  runningEventId() const { return m_running ? m_in.eventId : -1; }

    void start(const PosterInput &in, const PosterSettings &settings);
    void startLocal(const PosterInput &in);
    void cancel();

    static QImage  compose(const PosterInput &in, const QImage &art, bool aiArt);
    static QString buildPrompt(const PosterInput &in, bool withPhoto);

signals:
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
    int  m_step = 0;
};

#endif
