#include "themeswitch.h"

#include <QEasingCurve>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QVariantAnimation>

#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace {

constexpr int    kHeight = 34;     // même hauteur que les autres boutons de la ligne
constexpr int    kPad    = 12;     // marge intérieure gauche/droite
constexpr int    kGap    = 8;      // espace entre libellé et piste
constexpr qreal  kTrackW = 58;
constexpr qreal  kTrackH = 26;

QColor mix(const QColor &a, const QColor &b, qreal t)
{
    return QColor::fromRgbF(a.redF()   + (b.redF()   - a.redF())   * t,
                            a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF()  + (b.blueF()  - a.blueF())  * t,
                            a.alphaF() + (b.alphaF() - a.alphaF()) * t);
}

} // namespace

ThemeSwitch::ThemeSwitch(QWidget *parent)
    : QAbstractButton(parent), m_anim(new QVariantAnimation(this))
{
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setToolTip(QStringLiteral("Basculer entre le mode clair et le mode sombre"));

    m_anim->setDuration(320);
    m_anim->setEasingCurve(QEasingCurve::InOutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_pos = v.toReal();
        update();
    });
}

QSize ThemeSwitch::sizeHint() const
{
    QFont f = font();
    f.setBold(true);
    const QFontMetrics fm(f);
    const int w = kPad + fm.horizontalAdvance(QStringLiteral("Light")) + kGap + int(kTrackW) + kGap
                  + fm.horizontalAdvance(QStringLiteral("Dark")) + kPad;
    return QSize(w, kHeight);
}

QRectF ThemeSwitch::trackRect() const
{
    QFont f = font();
    f.setBold(true);
    const QFontMetrics fm(f);
    const qreal x = kPad + fm.horizontalAdvance(QStringLiteral("Light")) + kGap;
    return QRectF(x, (height() - kTrackH) / 2.0, kTrackW, kTrackH);
}

void ThemeSwitch::setDark(bool dark, bool animate)
{
    if (animate) {
        setChecked(dark);
        return;
    }
    m_instant = true;
    const bool old = blockSignals(true);
    setChecked(dark);
    blockSignals(old);
    m_instant = false;
    m_anim->stop();
    m_pos = dark ? 1.0 : 0.0;
    update();
}

void ThemeSwitch::checkStateSet()
{
    const qreal target = isChecked() ? 1.0 : 0.0;
    m_anim->stop();
    if (m_instant) {
        m_pos = target;
        update();
        return;
    }
    m_anim->setStartValue(m_pos);
    m_anim->setEndValue(target);
    m_anim->start();
}

void ThemeSwitch::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() != Qt::LeftButton) {
        QAbstractButton::mouseReleaseEvent(e);
        return;
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPointF pt = e->position();
#else
    const QPointF pt = e->localPos();
#endif
    if (rect().contains(pt.toPoint())) {
        const QRectF tr = trackRect();
        if (pt.x() < tr.left())       setChecked(false);      // clic sur « Light »
        else if (pt.x() > tr.right()) setChecked(true);       // clic sur « Dark »
        else                          setChecked(!isChecked());
    }
    setDown(false);
    e->accept();
}

void ThemeSwitch::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal t = m_pos;

    // --- cadre (mêmes couleurs que les boutons voisins, selon le thème) ---
    const QColor surface = mix(QColor("#ffffff"), QColor("#1a2433"), t);
    const QColor border  = mix(QColor("#17375e"), QColor("#5f8fc9"), t);
    const QColor text    = mix(QColor("#17375e"), QColor("#e3e9f0"), t);
    p.setPen(QPen(border, 1));
    p.setBrush(surface);
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);

    // --- libellés « Light » / « Dark » (celui qui est actif ressort) ---
    QFont f = font();
    f.setBold(true);
    p.setFont(f);
    const QFontMetrics fm(f);
    const QRectF tr = trackRect();
    QColor c = text;
    c.setAlphaF(1.0 - 0.6 * t);
    p.setPen(c);
    p.drawText(QRectF(kPad, 0, fm.horizontalAdvance(QStringLiteral("Light")), height()),
               Qt::AlignVCenter | Qt::AlignLeft, QStringLiteral("Light"));
    c.setAlphaF(0.4 + 0.6 * t);
    p.setPen(c);
    p.drawText(QRectF(tr.right() + kGap, 0, fm.horizontalAdvance(QStringLiteral("Dark")), height()),
               Qt::AlignVCenter | Qt::AlignLeft, QStringLiteral("Dark"));

    // --- piste : ciel de jour -> ciel de nuit ---
    QPainterPath track;
    track.addRoundedRect(tr, tr.height() / 2, tr.height() / 2);
    QLinearGradient sky(tr.topLeft(), tr.bottomRight());
    sky.setColorAt(0, mix(QColor("#6fbaf5"), QColor("#0b1424"), t));
    sky.setColorAt(1, mix(QColor("#c5e6ff"), QColor("#1f3156"), t));
    p.setPen(Qt::NoPen);
    p.setBrush(sky);
    p.drawPath(track);

    p.save();
    p.setClipPath(track);
    const qreal cy = tr.center().y();

    // nuages (visibles en mode clair, côté droit)
    p.setBrush(QColor(255, 255, 255, int(235 * (1.0 - t))));
    p.drawEllipse(QPointF(tr.right() - 13, cy + 5), 8.0, 4.0);
    p.drawEllipse(QPointF(tr.right() - 21, cy + 7), 6.0, 3.2);
    p.drawEllipse(QPointF(tr.right() - 9,  cy - 5), 5.5, 3.0);

    // étoiles (visibles en mode sombre, côté gauche)
    p.setBrush(QColor(255, 255, 255, int(255 * t)));
    p.drawEllipse(QPointF(tr.left() + 10, cy - 6), 1.5, 1.5);
    p.drawEllipse(QPointF(tr.left() + 18, cy + 5), 1.1, 1.1);
    p.drawEllipse(QPointF(tr.left() + 25, cy - 4), 1.0, 1.0);
    p.drawEllipse(QPointF(tr.left() + 14, cy + 8), 0.9, 0.9);
    p.drawEllipse(QPointF(tr.left() + 31, cy + 6), 1.2, 1.2);

    // --- curseur : soleil (avec rayons) -> croissant de lune ---
    const qreal rr = 8.0;
    const QPointF center(tr.left() + 14 + (tr.width() - 28) * t, cy);

    if (t < 0.99) {                                          // rayons du soleil
        QColor ray("#ffd84d");
        ray.setAlphaF((1.0 - t) * 0.95);
        p.setPen(QPen(ray, 1.5, Qt::SolidLine, Qt::RoundCap));
        for (int i = 0; i < 8; ++i) {
            const qreal a = i * M_PI / 4.0 + t * M_PI;      // les rayons tournent en s'effaçant
            p.drawLine(center + QPointF(std::cos(a), std::sin(a)) * (rr + 2.2),
                       center + QPointF(std::cos(a), std::sin(a)) * (rr + 4.2));
        }
    }

    QPainterPath body;
    body.addEllipse(center, rr, rr);
    QPainterPath bite;                                       // « morsure » qui transforme le disque en croissant
    bite.addEllipse(center + QPointF(rr * 0.55, -rr * 0.35) * t, rr * 0.82 * t, rr * 0.82 * t);
    const QPainterPath knob = body.subtracted(bite);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0, 0, 0, 40));                         // ombre douce
    p.drawPath(knob.translated(0, 1));
    p.setBrush(mix(QColor("#ffc933"), QColor("#f4f6fb"), t));
    p.drawPath(knob);
    p.restore();

    // anneau de focus (clavier)
    if (hasFocus()) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#5f8fc9"), 1.5));
        p.drawRoundedRect(QRectF(rect()).adjusted(2, 2, -2, -2), 7, 7);
    }
}
