#include "repartitionpostes.h"
#include "themeglobal.h"

#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolTip>
#include <QtMath>
#include <algorithm>

namespace {

// couleurs du mode courant (jour / nuit) : relues a chaque dessin
QColor marine() { return ThemeGlobal::choisir(QColor("#1F3A4D"), QColor("#8FB8E8")); }
QColor gris()   { return ThemeGlobal::choisir(QColor("#8A8375"), QColor("#8A97A6")); }
QColor piste()  { return ThemeGlobal::choisir(QColor("#DDD0B5"), QColor("#2F3D52")); }   // fond de l'anneau et des barres

// une couleur par poste, dans l'ordre
const QList<QColor> &couleursSegments()
{
    static const QList<QColor> jour = {
        QColor("#1F3A4D"), QColor("#8B1E2D"), QColor("#C9A66B"), QColor("#4F7857"), QColor("#B9A98A")};
    static const QList<QColor> nuit = {
        QColor("#5F8FC9"), QColor("#C8485A"), QColor("#C9A66B"), QColor("#5FA075"), QColor("#8C9AB0")};
    return ThemeGlobal::sombre() ? nuit : jour;
}

QColor couleurPoste(int i)
{
    return couleursSegments().at(i % couleursSegments().size());
}

QString texteEmployes(int n)
{
    return n > 1 ? QString::fromUtf8("%1 employés").arg(n) : QString::fromUtf8("%1 employé").arg(n);
}

} // namespace

RepartitionPostes::RepartitionPostes(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
}

void RepartitionPostes::setDonnees(const QList<QPair<QString, int>> &parts)
{
    m_parts = parts;
    m_survol = -1;
    update();
}

int RepartitionPostes::total() const
{
    int t = 0;
    for (const auto &part : std::as_const(m_parts))
        t += part.second;
    return t;
}

RepartitionPostes::Geometrie RepartitionPostes::calculerGeometrie() const
{
    Geometrie g;
    const qreal marge = 4;
    const qreal diametre = qMin<qreal>(qMax<qreal>(80, height() - 2 * marge), 124);
    g.epaisseur = diametre * 0.15;
    g.anneau = QRectF(marge + 2, (height() - diametre) / 2.0, diametre, diametre);

    const int n = qMax(1, int(m_parts.size()));
    const qreal xLegende = g.anneau.right() + 26;
    const qreal largeurLegende = qMax<qreal>(120, width() - xLegende - marge);
    const qreal hauteurLigne = qMin<qreal>(28, (height() - 2 * marge) / n);
    const qreal y0 = (height() - hauteurLigne * n) / 2.0;
    for (int i = 0; i < m_parts.size(); ++i)
        g.lignes.append(QRectF(xLegende, y0 + i * hauteurLigne, largeurLegende, hauteurLigne));
    return g;
}

int RepartitionPostes::indexSous(const QPointF &position) const
{
    const Geometrie g = calculerGeometrie();

    // lignes de la legende
    for (int i = 0; i < g.lignes.size(); ++i)
        if (g.lignes[i].contains(position))
            return i;

    // arcs de l'anneau
    const int t = total();
    if (t <= 0)
        return -1;
    const QPointF centre = g.anneau.center();
    const qreal dx = position.x() - centre.x();
    const qreal dy = centre.y() - position.y();            // y vers le haut
    const qreal distance = std::hypot(dx, dy);
    const qreal rayonExt = g.anneau.width() / 2.0 + 2;
    const qreal rayonInt = rayonExt - g.epaisseur - 4;
    if (distance < rayonInt || distance > rayonExt)
        return -1;
    qreal angle = qRadiansToDegrees(std::atan2(dy, dx));   // 0 = est, sens trigonometrique
    qreal depuisHaut = 90 - angle;                         // sens horaire depuis le haut
    while (depuisHaut < 0)
        depuisHaut += 360;
    while (depuisHaut >= 360)
        depuisHaut -= 360;
    qreal cumul = 0;
    for (int i = 0; i < m_parts.size(); ++i) {
        const qreal arc = 360.0 * m_parts[i].second / t;
        if (m_parts[i].second > 0 && depuisHaut >= cumul && depuisHaut < cumul + arc)
            return i;
        cumul += arc;
    }
    return -1;
}

void RepartitionPostes::mouseMoveEvent(QMouseEvent *event)
{
    const int i = indexSous(event->position());
    if (i != m_survol) {
        m_survol = i;
        update();
    }
    if (i >= 0) {
        const int t = total();
        const int pct = t > 0 ? qRound(100.0 * m_parts[i].second / t) : 0;
        QToolTip::showText(event->globalPosition().toPoint(),
                           QString::fromUtf8("%1 : %2 (%3 %)").arg(m_parts[i].first, texteEmployes(m_parts[i].second)).arg(pct),
                           this);
    } else {
        QToolTip::hideText();
    }
}

void RepartitionPostes::leaveEvent(QEvent *)
{
    if (m_survol != -1) {
        m_survol = -1;
        update();
    }
}

void RepartitionPostes::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);

    const int t = total();
    const Geometrie g = calculerGeometrie();

    // --- anneau : piste de fond puis un arc par poste (departs en haut, sens horaire) ---
    const QRectF cadre = g.anneau.adjusted(g.epaisseur / 2, g.epaisseur / 2, -g.epaisseur / 2, -g.epaisseur / 2);
    QPen stylePiste(piste(), g.epaisseur, Qt::SolidLine, Qt::FlatCap);
    p.setPen(stylePiste);
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(cadre);

    if (t > 0) {
        qreal depart = 90;                                  // en degres, 0 = est ; 90 = haut
        const int nbNonNuls = int(std::count_if(m_parts.cbegin(), m_parts.cend(),
                                                [](const QPair<QString, int> &x) { return x.second > 0; }));
        const qreal ecart = nbNonNuls > 1 ? 2.5 : 0;        // petit espace entre deux arcs
        for (int i = 0; i < m_parts.size(); ++i) {
            if (m_parts[i].second <= 0)
                continue;
            const qreal arc = 360.0 * m_parts[i].second / t;
            const bool actif = (i == m_survol);
            const qreal epaisseur = g.epaisseur + (actif ? 4 : 0);
            QPen stylo(couleurPoste(i), epaisseur, Qt::SolidLine, Qt::FlatCap);
            p.setPen(stylo);
            const QRectF r = actif ? cadre.adjusted(-2, -2, 2, 2) : cadre;
            const qreal debut = depart - ecart / 2;
            const qreal etendue = -(arc - ecart);
            p.drawArc(r, int(debut * 16), int(etendue * 16));
            depart -= arc;
        }
    }

    // --- centre : nombre total d'employes (chiffre puis libelle, centres verticalement) ---
    QFont fonteNombre("Playfair Display");
    fonteNombre.setPointSizeF(g.anneau.width() > 100 ? 20 : 16);
    fonteNombre.setBold(true);
    QFont fonteSous("Lato");
    fonteSous.setPointSizeF(8.5);
    const QFontMetricsF fmNombre(fonteNombre), fmSous(fonteSous);
    const qreal hNombre = fmNombre.height(), hSous = fmSous.height();
    const QPointF c = g.anneau.center();
    const qreal haut = c.y() - (hNombre + hSous - 4) / 2.0;
    p.setFont(fonteNombre);
    p.setPen(marine());
    p.drawText(QRectF(c.x() - 50, haut, 100, hNombre), Qt::AlignCenter, QString::number(t));
    p.setFont(fonteSous);
    p.setPen(gris());
    p.drawText(QRectF(c.x() - 50, haut + hNombre - 4, 100, hSous), Qt::AlignCenter,
               t > 1 ? QString::fromUtf8("employés") : QString::fromUtf8("employé"));

    // --- legende : une ligne par poste (pastille, nom, barre de part, nombre, pourcentage) ---
    QFont fonteNom("Lato");
    fonteNom.setPointSizeF(10);
    QFont fonteNombreLigne("Lato");
    fonteNombreLigne.setPointSizeF(10);
    fonteNombreLigne.setBold(true);
    QFont fontePct("Lato");
    fontePct.setPointSizeF(9);
    const QFontMetricsF fmNom(fonteNom);

    qreal largeurNom = 0;
    for (const auto &part : std::as_const(m_parts))
        largeurNom = qMax(largeurNom, fmNom.horizontalAdvance(part.first));

    for (int i = 0; i < m_parts.size(); ++i) {
        const QRectF ligne = g.lignes[i];
        const bool actif = (i == m_survol);
        const int n = m_parts[i].second;
        const int pct = t > 0 ? qRound(100.0 * n / t) : 0;
        const bool vide = (n == 0);

        if (actif) {
            p.setPen(Qt::NoPen);
            p.setBrush(ThemeGlobal::choisir(QColor("#F6EFDF"), QColor("#263447")));
            p.drawRoundedRect(ligne.adjusted(-6, 1, 4, -1), 7, 7);
        }

        // pastille
        p.setPen(Qt::NoPen);
        p.setBrush(vide ? ThemeGlobal::choisir(QColor("#D9CDB6"), QColor("#44546A")) : couleurPoste(i));
        p.drawEllipse(QRectF(ligne.left() + 2, ligne.center().y() - 5, 10, 10));

        // nom du poste
        p.setFont(fonteNom);
        p.setPen(vide ? gris() : marine());
        const qreal xNom = ligne.left() + 20;
        p.drawText(QRectF(xNom, ligne.top(), largeurNom + 6, ligne.height()), Qt::AlignLeft | Qt::AlignVCenter, m_parts[i].first);

        // pourcentage et nombre a droite
        const qreal largeurPct = 42, largeurN = 24;
        const QRectF zonePct(ligne.right() - largeurPct, ligne.top(), largeurPct, ligne.height());
        const QRectF zoneN(zonePct.left() - largeurN, ligne.top(), largeurN, ligne.height());
        p.setFont(fontePct);
        p.setPen(gris());
        p.drawText(zonePct, Qt::AlignRight | Qt::AlignVCenter, QString("%1 %").arg(pct));
        p.setFont(fonteNombreLigne);
        p.setPen(vide ? gris() : marine());
        p.drawText(zoneN, Qt::AlignRight | Qt::AlignVCenter, QString::number(n));

        // barre de part : entre le nom et le nombre, si la place le permet
        const qreal xBarre = xNom + largeurNom + 14;
        const qreal largeurBarre = zoneN.left() - 8 - xBarre;
        if (largeurBarre > 26) {
            const QRectF piste2(xBarre, ligne.center().y() - 3, largeurBarre, 6);
            p.setPen(Qt::NoPen);
            p.setBrush(piste());
            p.drawRoundedRect(piste2, 3, 3);
            if (n > 0 && t > 0) {
                p.setBrush(couleurPoste(i));
                p.drawRoundedRect(QRectF(piste2.left(), piste2.top(), qMax<qreal>(6, piste2.width() * n / t), piste2.height()), 3, 3);
            }
        }
    }
}
