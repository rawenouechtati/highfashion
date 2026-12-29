#include "posterservice.h"

#include <QBuffer>
#include <QDate>
#include <QFileInfo>
#include <QFont>
#include <QFontMetrics>
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QSettings>
#include <QTimer>
#include <QUrl>

#include <algorithm>

namespace {

const int kW = 1024;     // affiche : 1024 × 1536 (2:3, portrait)
const int kH = 1536;

// ---------------------------------------------------------------- réglages
// ---------------------------------------------------------------- thèmes par type d'événement
struct Theme { QColor top, bottom, accent; QString hint; };

Theme themeFor(const QString &type)
{
    if (type == QStringLiteral("Défilé"))
        return { QColor("#1b2f55"), QColor("#5a1a2b"), QColor("#e2c07a"),
                 QStringLiteral("fashion runway show, catwalk spotlights, elegant haute couture garments") };
    if (type == QStringLiteral("Atelier"))
        return { QColor("#17375e"), QColor("#3f2a2a"), QColor("#e8c98f"),
                 QStringLiteral("sewing workshop, fabrics, threads, scissors, dress form, warm natural light") };
    if (type == QStringLiteral("Vente"))
        return { QColor("#2a2f55"), QColor("#7a1f33"), QColor("#f0d9a0"),
                 QStringLiteral("luxury boutique private sale, garments on hangers, refined shop display") };
    if (type == QStringLiteral("Salon"))
        return { QColor("#1a3a52"), QColor("#4a2a4f"), QColor("#e9cf9a"),
                 QStringLiteral("fashion fair exhibition hall, bridal gowns, floral decoration") };
    if (type == QStringLiteral("Lancement"))
        return { QColor("#14284a"), QColor("#9b2335"), QColor("#f3dca4"),
                 QStringLiteral("collection launch, spotlight reveal, festive and elegant atmosphere") };
    return { QColor("#17375e"), QColor("#6b2431"), QColor("#e6c88c"),
             QStringLiteral("open-house vintage couture atelier, welcoming, fabric and thread details") };
}

QFont sansFont(int px, bool bold = false, qreal spacing = 0)
{
    QFont f;
    f.setFamilies({ "Segoe UI", "Inter", "Helvetica Neue", "Arial", "sans-serif" });
    f.setPixelSize(px);
    f.setBold(bold);
    if (spacing > 0) f.setLetterSpacing(QFont::AbsoluteSpacing, spacing);
    return f;
}

QFont serifFont(int px, bool bold = true, qreal spacing = 0)
{
    QFont f;
    f.setFamilies({ "Georgia", "Playfair Display", "Times New Roman", "serif" });
    f.setPixelSize(px);
    f.setBold(bold);
    if (spacing > 0) f.setLetterSpacing(QFont::AbsoluteSpacing, spacing);
    return f;
}

int textHeight(const QFont &f, int w, const QString &t)
{
    return QFontMetrics(f).boundingRect(QRect(0, 0, w, 100000), Qt::TextWordWrap, t).height();
}

// raccourcit le texte (terminé par « … ») pour qu'il tienne dans w × maxH
QString fitText(const QString &text, const QFont &f, int w, int maxH)
{
    if (textHeight(f, w, text) <= maxH)
        return text;
    int lo = 0, hi = int(text.size());
    while (lo < hi) {
        const int mid = (lo + hi + 1) / 2;
        if (textHeight(f, w, text.left(mid).trimmed() + QStringLiteral("…")) <= maxH) lo = mid;
        else hi = mid - 1;
    }
    return text.left(lo).trimmed() + QStringLiteral("…");
}

// dessine l'image en « cover » (remplit le rectangle, recadrée au centre)
void drawCover(QPainter &p, const QImage &src, const QRectF &r)
{
    if (src.isNull()) return;
    const QImage s = src.scaled(r.size().toSize(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    const QRectF part((s.width() - r.width()) / 2.0, (s.height() - r.height()) / 2.0, r.width(), r.height());
    p.drawImage(r.topLeft(), s, part);
}

QImage loadPhoto(const QString &path)
{
    if (path.isEmpty() || !QFileInfo::exists(path)) return QImage();
    QImage img(path);
    if (img.isNull()) return QImage();
    if (std::max(img.width(), img.height()) > 1024)
        img = img.scaled(1024, 1024, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    return img.convertToFormat(QImage::Format_ARGB32);
}

} // namespace

// ======================================================================
//  Réglages
// ======================================================================
PosterSettings PosterSettings::load()
{
    QSettings s("AtelierVintage", "GEvents");
    PosterSettings r;
    r.apiKey  = s.value("ai/apiKey").toString();
    r.baseUrl = s.value("ai/baseUrl", r.baseUrl).toString();
    r.model   = s.value("ai/model", r.model).toString();
    r.quality = s.value("ai/quality", r.quality).toString();
    r.autoGenerate = s.value("ai/autoGenerate", true).toBool();
    if (r.apiKey.trimmed().isEmpty())
        r.apiKey = qEnvironmentVariable("GEVENTS_AI_API_KEY");
    if (r.baseUrl.trimmed().isEmpty()) r.baseUrl = PosterSettings().baseUrl;
    if (r.model.trimmed().isEmpty())   r.model   = PosterSettings().model;
    return r;
}

void PosterSettings::save() const
{
    QSettings s("AtelierVintage", "GEvents");
    s.setValue("ai/apiKey", apiKey.trimmed());
    s.setValue("ai/baseUrl", baseUrl.trimmed());
    s.setValue("ai/model", model.trimmed());
    s.setValue("ai/quality", quality);
    s.setValue("ai/autoGenerate", autoGenerate);
}

// ======================================================================
//  Service
// ======================================================================
PosterService::PosterService(QObject *parent)
    : QObject(parent), m_nam(new QNetworkAccessManager(this))
{
}

PosterService::~PosterService()
{
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
    }
}

QString PosterService::buildPrompt(const PosterInput &in, bool withPhoto)
{
    const Theme th = themeFor(in.type);
    QString p;
    p += QStringLiteral("Create the background artwork of a professional event poster (portrait format). ");
    p += QStringLiteral("Event title: \"%1\". Event type: %2 (%3). ").arg(in.nom, in.type, th.hint);
    if (!in.lieu.trimmed().isEmpty())
        p += QStringLiteral("Venue: %1. ").arg(in.lieu);
    if (!in.description.trimmed().isEmpty())
        p += QStringLiteral("Description of the event: %1. ").arg(in.description.simplified().left(500));
    if (withPhoto)
        p += QStringLiteral("Use the attached photo as the main visual inspiration: keep its subject and mood "
                            "recognisable, restyle and extend it into a polished poster illustration. ");
    p += QStringLiteral("Style: elegant, refined, editorial, vintage couture atelier aesthetic; "
                        "palette of deep navy blue, burgundy and warm cream with gold accents; soft cinematic light, "
                        "rich fabric textures. The theme of the image must clearly match the event. ");
    p += QStringLiteral("IMPORTANT: no text, no letters, no numbers, no logos and no watermark anywhere in the image. "
                        "Keep the lower third calm, darker and low in detail, because text will be added there.");
    return p;
}

void PosterService::start(const PosterInput &in, const PosterSettings &s)
{
    if (m_running) return;
    m_in = in;
    m_settings = s;
    m_running = true;
    m_cancelled = false;
    m_step = 0;

    if (!s.configured()) {
        QTimer::singleShot(0, this, [this]() {
            if (m_cancelled) emitCancelled();
            else finishLocal(QString());
        });
        return;
    }

    const bool dalle = s.model.startsWith(QLatin1String("dall-e"), Qt::CaseInsensitive);
    const QImage photo = dalle ? QImage() : loadPhoto(in.imagePath);   // dall-e-3 n'accepte pas d'image source
    const bool withPhoto = !photo.isNull();
    const QString prompt = buildPrompt(in, withPhoto);

    QString base = s.baseUrl.trimmed();
    while (base.endsWith('/')) base.chop(1);

    QNetworkRequest req;
    req.setRawHeader("Authorization", "Bearer " + s.apiKey.trimmed().toUtf8());
    req.setTransferTimeout(240000);                      // la génération peut prendre 1 à 2 minutes

    if (withPhoto) {
        // image + texte → /images/edits (formulaire multipart)
        req.setUrl(QUrl(base + QStringLiteral("/images/edits")));
        auto *mp = new QHttpMultiPart(QHttpMultiPart::FormDataType);
        auto addText = [mp](const QString &name, const QString &value) {
            QHttpPart part;
            part.setHeader(QNetworkRequest::ContentDispositionHeader,
                           QVariant(QStringLiteral("form-data; name=\"%1\"").arg(name)));
            part.setBody(value.toUtf8());
            mp->append(part);
        };
        addText(QStringLiteral("model"), s.model);
        addText(QStringLiteral("prompt"), prompt);
        addText(QStringLiteral("size"), QStringLiteral("1024x1536"));
        addText(QStringLiteral("n"), QStringLiteral("1"));
        if (!s.quality.isEmpty() && s.quality != QLatin1String("auto"))
            addText(QStringLiteral("quality"), s.quality);

        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        photo.save(&buf, "PNG");
        QHttpPart img;
        img.setHeader(QNetworkRequest::ContentTypeHeader, QVariant(QStringLiteral("image/png")));
        img.setHeader(QNetworkRequest::ContentDispositionHeader,
                      QVariant(QStringLiteral("form-data; name=\"image\"; filename=\"photo.png\"")));
        img.setBody(png);
        mp->append(img);

        m_reply = m_nam->post(req, mp);
        mp->setParent(m_reply.data());                   // libéré avec la réponse
    } else {
        // texte seul → /images/generations (JSON)
        req.setUrl(QUrl(base + QStringLiteral("/images/generations")));
        req.setHeader(QNetworkRequest::ContentTypeHeader, QVariant(QStringLiteral("application/json")));
        QJsonObject body;
        body.insert(QStringLiteral("model"), s.model);
        body.insert(QStringLiteral("prompt"), prompt);
        body.insert(QStringLiteral("n"), 1);
        if (dalle) {
            body.insert(QStringLiteral("size"), QStringLiteral("1024x1792"));
            body.insert(QStringLiteral("response_format"), QStringLiteral("b64_json"));
        } else {
            body.insert(QStringLiteral("size"), QStringLiteral("1024x1536"));
            if (!s.quality.isEmpty() && s.quality != QLatin1String("auto"))
                body.insert(QStringLiteral("quality"), s.quality);
        }
        m_reply = m_nam->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    }
    connect(m_reply.data(), &QNetworkReply::finished, this, &PosterService::onReplyFinished);
}

void PosterService::startLocal(const PosterInput &in)
{
    if (m_running) return;
    m_in = in;
    m_running = true;
    m_cancelled = false;
    m_step = 0;
    QTimer::singleShot(0, this, [this]() {
        if (m_cancelled) emitCancelled();
        else finishLocal(QString());
    });
}

void PosterService::cancel()
{
    if (!m_running) return;
    m_cancelled = true;
    if (m_reply)
        m_reply->abort();            // déclenche finished() → onReplyFinished()
}

void PosterService::emitCancelled()
{
    m_running = false;
    emit finished(m_in.eventId, QImage(), QStringLiteral("annule"), QString());
}

void PosterService::finishWithArt(const QImage &art)
{
    const QImage poster = compose(m_in, art, true);
    m_running = false;
    emit finished(m_in.eventId, poster, QStringLiteral("ia"), QString());
}

void PosterService::finishLocal(const QString &reason)
{
    const QImage poster = compose(m_in, loadPhoto(m_in.imagePath), false);
    m_running = false;
    emit finished(m_in.eventId, poster, QStringLiteral("local"), reason);
}

void PosterService::onReplyFinished()
{
    QNetworkReply *r = m_reply.data();
    if (!r) return;
    const QByteArray data = r->readAll();
    const QNetworkReply::NetworkError err = r->error();
    const QString errText = r->errorString();
    const int http = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    r->deleteLater();
    m_reply = nullptr;

    if (m_cancelled) { emitCancelled(); return; }

    // 2e étape : téléchargement de l'image quand le service renvoie une URL
    if (m_step == 1) {
        QImage art;
        if (err == QNetworkReply::NoError)
            art.loadFromData(data);
        if (art.isNull()) finishLocal(tr("L'image générée n'a pas pu être téléchargée."));
        else finishWithArt(art);
        return;
    }

    const QJsonObject obj = QJsonDocument::fromJson(data).object();
    const QString apiMsg = obj.value(QStringLiteral("error")).toObject().value(QStringLiteral("message")).toString();
    if (err != QNetworkReply::NoError || !apiMsg.isEmpty()) {
        QString msg = apiMsg.isEmpty() ? errText : apiMsg;
        if (http == 401) msg = tr("clé API refusée (401). ") + msg;
        else if (http == 429) msg = tr("quota ou limite de requêtes atteint (429). ") + msg;
        else if (http > 0) msg = QStringLiteral("(%1) ").arg(http) + msg;
        finishLocal(msg);
        return;
    }

    const QJsonArray arr = obj.value(QStringLiteral("data")).toArray();
    if (!arr.isEmpty()) {
        const QJsonObject first = arr.at(0).toObject();
        const QString b64 = first.value(QStringLiteral("b64_json")).toString();
        if (!b64.isEmpty()) {
            QImage art;
            art.loadFromData(QByteArray::fromBase64(b64.toLatin1()));
            if (!art.isNull()) { finishWithArt(art); return; }
        }
        const QString url = first.value(QStringLiteral("url")).toString();
        if (!url.isEmpty()) {
            m_step = 1;
            m_reply = m_nam->get(QNetworkRequest(QUrl(url)));
            connect(m_reply.data(), &QNetworkReply::finished, this, &PosterService::onReplyFinished);
            return;
        }
    }
    finishLocal(tr("Réponse inattendue du service d'IA."));
}

// ======================================================================
//  Composition de l'affiche (fond + texte)
// ======================================================================
QImage PosterService::compose(const PosterInput &in, const QImage &art, bool aiArt)
{
    const Theme th = themeFor(in.type);
    QImage img(kW, kH, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::black);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    const QRectF page(0, 0, kW, kH);
    const bool framedPhoto = !aiArt && !art.isNull();

    // ---------- 1) fond
    if (aiArt && !art.isNull()) {
        drawCover(p, art, page);                                   // visuel généré par l'IA
    } else {
        QLinearGradient g(0, 0, kW, kH);
        g.setColorAt(0, th.top);
        g.setColorAt(1, th.bottom);
        p.fillRect(page, g);
        if (framedPhoto) {                                         // photo floutée en fond
            const QImage small = art.scaled(kW / 24, kH / 24, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            p.setOpacity(0.55);
            drawCover(p, small, page);
            p.setOpacity(1.0);
        } else {                                                   // décor : grands cercles translucides
            p.setPen(Qt::NoPen);
            QColor c = th.accent;
            c.setAlpha(28);
            p.setBrush(c);
            p.drawEllipse(QPointF(kW * 0.78, kH * 0.22), 340, 340);
            c.setAlpha(18);
            p.setBrush(c);
            p.drawEllipse(QPointF(kW * 0.15, kH * 0.48), 260, 260);
        }
    }

    // ---------- 2) voiles de lisibilité
    {
        QLinearGradient bottom(0, kH * 0.34, 0, kH);
        bottom.setColorAt(0.0, QColor(10, 22, 40, 0));
        bottom.setColorAt(0.5, QColor(10, 22, 40, 205));
        bottom.setColorAt(1.0, QColor(10, 22, 40, 248));
        p.fillRect(QRectF(0, kH * 0.34, kW, kH * 0.66), bottom);
        QLinearGradient top(0, 0, 0, kH * 0.2);
        top.setColorAt(0.0, QColor(10, 22, 40, 150));
        top.setColorAt(1.0, QColor(10, 22, 40, 0));
        p.fillRect(QRectF(0, 0, kW, kH * 0.2), top);
    }

    // ---------- 3) photo encadrée (version locale)
    if (framedPhoto) {
        const QRectF pr(96, 150, kW - 192, 640);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 90));
        p.drawRoundedRect(pr.translated(0, 10), 28, 28);
        p.save();
        QPainterPath clip;
        clip.addRoundedRect(pr, 28, 28);
        p.setClipPath(clip);
        drawCover(p, art, pr);
        p.restore();
        p.setPen(QPen(QColor(255, 255, 255, 200), 3));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(pr, 28, 28);
    }

    // ---------- 4) cadre fin
    p.setPen(QPen(QColor(255, 255, 255, 70), 2));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(24, 24, kW - 48, kH - 48), 18, 18);

    const int mx = 72;
    const int cw = kW - 2 * mx;

    // ---------- 5) pastille « type »
    {
        const QString t = in.type.trimmed().isEmpty() ? QStringLiteral("ÉVÉNEMENT") : in.type.toUpper();
        const QFont f = sansFont(22, true, 5);
        const int tw = QFontMetrics(f).horizontalAdvance(t) + 44;
        const QRectF pill(mx, 70, tw, 50);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#9b2335"));
        p.drawRoundedRect(pill, 25, 25);
        p.setFont(f);
        p.setPen(Qt::white);
        p.drawText(pill, Qt::AlignCenter, t);
    }

    // ---------- 6) bloc bas : pied de page, infos, séparateur, description, titre (construit de bas en haut)
    // pied de page : logo + nom
    {
        const qreal lineY = kH - 128;
        p.setPen(QPen(QColor(255, 255, 255, 60), 2));
        p.drawLine(QPointF(mx, lineY), QPointF(kW - mx, lineY));
        const QPixmap logo(QStringLiteral(":/evenements/logo_evenements.png"));
        qreal textX = mx;
        if (!logo.isNull()) {
            const QPixmap l = logo.scaledToHeight(72, Qt::SmoothTransformation);
            p.drawPixmap(QPointF(mx, lineY + 22), l);
            textX = mx + l.width() + 24;
        }
        p.setFont(sansFont(22, true, 5));
        p.setPen(QColor(255, 255, 255, 215));
        p.drawText(QRectF(textX, lineY + 22, kW - mx - textX, 72), Qt::AlignVCenter | Qt::AlignLeft,
                   QStringLiteral("ATELIER VINTAGE COUTURE"));
    }

    // infos : date / heure et lieu
    const QFont fLabel = sansFont(21, true, 5);
    const QFont fValue = sansFont(34, true);
    const QLocale fr(QLocale::French, QLocale::France);
    const QDate d = QDate::fromString(in.date, QStringLiteral("yyyy-MM-dd"));
    QString dateTxt = d.isValid() ? fr.toString(d, QStringLiteral("dddd d MMMM yyyy")) : in.date;
    if (!dateTxt.isEmpty()) dateTxt[0] = dateTxt.at(0).toUpper();
    QString heure = in.heure;
    heure.replace(':', 'h');
    if (!heure.isEmpty()) dateTxt += QStringLiteral("\n") + heure;
    const int colL = 480, gap = 30, colR = cw - colL - gap;
    const int lineH = QFontMetrics(fValue).lineSpacing();
    const QString lieuTxt = fitText(in.lieu.trimmed(), fValue, colR, 2 * lineH);
    const int valH = std::min(std::max(textHeight(fValue, colL, dateTxt), textHeight(fValue, colR, lieuTxt)), 3 * lineH);
    const int infoH = 30 + 10 + valH;
    const qreal infoTop = (kH - 128) - 44 - infoH;

    p.setFont(fLabel);
    p.setPen(th.accent);
    p.drawText(QRectF(mx, infoTop, colL, 30), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("DATE ET HEURE"));
    p.drawText(QRectF(mx + colL + gap, infoTop, colR, 30), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("LIEU"));
    p.setFont(fValue);
    p.setPen(Qt::white);
    p.drawText(QRectF(mx, infoTop + 40, colL, valH), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, dateTxt);
    p.drawText(QRectF(mx + colL + gap, infoTop + 40, colR, valH), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, lieuTxt);

    // séparateur
    const qreal sepY = infoTop - 34;
    p.setPen(QPen(th.accent, 4));
    p.drawLine(QPointF(mx, sepY), QPointF(mx + 110, sepY));

    // description (4 lignes maximum)
    qreal bottomOfTitle = sepY - 30;
    const QFont fDesc = [] { QFont f = sansFont(27); f.setItalic(true); return f; }();
    const QString descRaw = in.description.simplified();
    if (!descRaw.isEmpty()) {
        const int maxH = 4 * QFontMetrics(fDesc).lineSpacing();
        const QString desc = fitText(descRaw, fDesc, cw, maxH);
        const int dh = textHeight(fDesc, cw, desc);
        const qreal top = sepY - 28 - dh;
        p.setFont(fDesc);
        p.setPen(QColor(255, 255, 255, 220));
        p.drawText(QRectF(mx, top, cw, dh), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, desc);
        bottomOfTitle = top - 30;
    }

    // titre : la plus grande taille qui tient sur 3 lignes, sans couper de mot
    {
        const QString title = in.nom.trimmed().toUpper();
        int px = 104;
        QFont f = serifFont(px, true, 2);
        for (; px >= 44; px -= 4) {
            f = serifFont(px, true, 2);
            const QFontMetrics fm(f);
            bool wordsFit = true;
            for (const QString &w : title.split(' ', Qt::SkipEmptyParts))
                if (fm.horizontalAdvance(w) > cw) { wordsFit = false; break; }
            if (wordsFit && textHeight(f, cw, title) <= 3 * fm.lineSpacing())
                break;
        }
        const int th2 = textHeight(f, cw, title);
        const QRectF r(mx, bottomOfTitle - th2, cw, th2);
        p.setFont(f);
        p.setPen(QColor(0, 0, 0, 150));
        p.drawText(r.translated(3, 3), Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, title);
        p.setPen(Qt::white);
        p.drawText(r, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, title);
    }

    p.end();
    return img.convertToFormat(QImage::Format_ARGB32);
}
