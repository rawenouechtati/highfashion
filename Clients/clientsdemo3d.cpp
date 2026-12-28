#include "clientsdemo3d.h"

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QCheckBox>
#include <QProgressBar>
#include <QFrame>
#include <QPainter>
#include <QPolygonF>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QTimer>
#include <QFileDialog>
#include <QDate>
#include <QPixmap>
#include <QVector>
#include <QVector3D>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace Cli {


namespace {

// ---------------------------------------------------------------------
//  Description des modèles : silhouettes en « surface de révolution »
//  y = hauteur depuis l'ourlet, rx = demi-largeur, rz = demi-profondeur
// ---------------------------------------------------------------------
struct Pt { float y, rx, rz; };

struct Piece {
    QVector<Pt> pts;
    float plis = 0.0f;            // amplitude des plis (0 = lisse)
    int   nbPlis = 0;
    float plisHauteur = 0.0f;     // les plis disparaissent à cette hauteur
    bool  couleurFixe = false;
    QColor fixe;
    float teinte = 1.0f;          // luminosité par rapport au tissu choisi
    bool  monde = false;          // coordonnées du monde (support) : pas de décalage
    int   lignes = 36;
    int   colonnes = 60;
};

struct Modele3D {
    QString nom, detail, description;
    float y0 = 0.0f;              // hauteur de l'ourlet au-dessus du sol
    float haut = 1.0f;            // hauteur du vêtement
    int   tissuDefaut = 0;
    QVector<Piece> pieces;
    int   pieceBoutons = -1;      // pièce qui porte les boutons
    float boutonsY0 = 0.0f, boutonsY1 = 0.0f;
};

Piece piece(std::initializer_list<Pt> pts, float plis = 0.0f, int nb = 0, float plisHauteur = 0.0f,
            float teinte = 1.0f)
{
    Piece p;
    p.pts = QVector<Pt>(pts);
    p.plis = plis;
    p.nbPlis = nb;
    p.plisHauteur = plisHauteur;
    p.teinte = teinte;
    return p;
}

Piece ceintureOr(std::initializer_list<Pt> pts)
{
    Piece p = piece(pts);
    p.couleurFixe = true;
    p.fixe = QColor("#B39B6A");
    p.lignes = 6;
    return p;
}

// interpolation de Catmull-Rom entre les points de contrôle
void echantillon(const QVector<Pt> &p, float y, float &rx, float &rz)
{
    const int n = p.size();
    if (y <= p[0].y)     { rx = p[0].rx;     rz = p[0].rz;     return; }
    if (y >= p[n-1].y)   { rx = p[n-1].rx;   rz = p[n-1].rz;   return; }
    int k = 0;
    while (k < n - 2 && y > p[k + 1].y)
        ++k;
    const Pt &p1 = p[k], &p2 = p[k + 1];
    const Pt &p0 = p[qMax(0, k - 1)], &p3 = p[qMin(n - 1, k + 2)];
    const float t = (y - p1.y) / (p2.y - p1.y);
    auto cr = [t](float a, float b, float c, float d) {
        return 0.5f * ((2.0f * b) + (-a + c) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t
                       + (-a + 3.0f * b - 3.0f * c + d) * t * t * t);
    };
    rx = cr(p0.rx, p1.rx, p2.rx, p3.rx);
    rz = cr(p0.rz, p1.rz, p2.rz, p3.rz);
}

QVector<Modele3D> construire()
{
    QVector<Modele3D> v;

    {   // 0 : robe cocktail « New Look »
        Modele3D m;
        m.nom = "Robe cocktail « New Look »";
        m.detail = "Dior 1950 · 3 200 DT";
        m.description = "Buste ajusté, taille très marquée et grande jupe plissée mi-mollet : la silhouette "
                        "« New Look » des années 50, avec ceinture dorée.";
        m.y0 = 0.45f; m.haut = 1.0f; m.tissuDefaut = 0;
        m.pieces.append(piece({
                                  {0.00f,0.47f,0.47f},{0.12f,0.44f,0.44f},{0.28f,0.36f,0.36f},{0.42f,0.25f,0.25f},
                                  {0.52f,0.17f,0.15f},{0.60f,0.145f,0.115f},{0.70f,0.165f,0.125f},{0.80f,0.185f,0.14f},
                                  {0.90f,0.175f,0.12f},{0.96f,0.15f,0.10f},{1.00f,0.12f,0.09f}}, 0.07f, 16, 0.55f));
        m.pieces.append(ceintureOr({{0.57f,0.168f,0.138f},{0.60f,0.160f,0.130f},{0.63f,0.158f,0.128f}}));
        v.append(m);
    }
    {   // 1 : robe du soir
        Modele3D m;
        m.nom = "Robe du soir";
        m.detail = "Givenchy 1950 · 2 600 DT";
        m.description = "Fourreau long près du corps, taille soulignée d'une ceinture dorée et bas légèrement "
                        "évasé pour un tombé élégant jusqu'au sol.";
        m.y0 = 0.10f; m.haut = 1.35f; m.tissuDefaut = 3;
        m.pieces.append(piece({
            {0.00f,0.31f,0.31f},{0.10f,0.24f,0.24f},{0.28f,0.185f,0.175f},{0.50f,0.185f,0.17f},
            {0.68f,0.19f,0.16f},{0.85f,0.16f,0.125f},{0.98f,0.145f,0.115f},{1.08f,0.165f,0.125f},
            {1.18f,0.18f,0.13f},{1.28f,0.165f,0.11f},{1.35f,0.135f,0.095f}}));
        m.pieces.append(ceintureOr({{0.95f,0.158f,0.128f},{0.98f,0.160f,0.130f},{1.01f,0.158f,0.128f}}));
        v.append(m);
    }
    {   // 2 : robe corolle
        Modele3D m;
        m.nom = "Robe corolle";
        m.detail = "Balmain 1950 · 1 950 DT";
        m.description = "Jupe en cloche très ample et plissée, au-dessus du genou, taille serrée : une robe "
                        "pleine de mouvement, parfaite pour danser.";
        m.y0 = 0.65f; m.haut = 0.80f; m.tissuDefaut = 5;
        m.pieces.append(piece({
                                  {0.00f,0.64f,0.64f},{0.08f,0.57f,0.57f},{0.18f,0.45f,0.45f},{0.28f,0.31f,0.31f},
                                  {0.36f,0.20f,0.19f},{0.42f,0.15f,0.115f},{0.50f,0.17f,0.125f},{0.58f,0.185f,0.135f},
                                  {0.68f,0.17f,0.12f},{0.75f,0.145f,0.10f},{0.80f,0.12f,0.09f}}, 0.09f, 22, 0.40f));
        m.pieces.append(ceintureOr({{0.375f,0.196f,0.176f},{0.405f,0.172f,0.145f},{0.435f,0.165f,0.130f}}));
        v.append(m);
    }
    {   // 3 : ensemble jupe-veste
        Modele3D m;
        m.nom = "Ensemble jupe-veste";
        m.detail = "Dior 1950 · 2 800 DT";
        m.description = "Veste cintrée à basque, fermée par une rangée de boutons dorés, avec sa jupe crayon "
                        "assortie : le tailleur chic des années 50.";
        m.y0 = 0.45f; m.haut = 1.0f; m.tissuDefaut = 1;
        m.pieces.append(piece({   // jupe crayon
                                  {0.00f,0.20f,0.17f},{0.12f,0.205f,0.17f},{0.30f,0.20f,0.17f},{0.44f,0.17f,0.14f},
                                  {0.52f,0.15f,0.12f}}, 0.0f, 0, 0.0f, 0.78f));
        m.pieces.append(piece({   // veste à basque
                                  {0.46f,0.205f,0.17f},{0.52f,0.20f,0.165f},{0.58f,0.165f,0.13f},{0.64f,0.145f,0.115f},
                                  {0.74f,0.18f,0.14f},{0.84f,0.19f,0.145f},{0.93f,0.17f,0.12f},{1.00f,0.13f,0.10f}},
                              0.10f, 12, 0.60f, 1.0f));
        m.pieceBoutons = 1; m.boutonsY0 = 0.66f; m.boutonsY1 = 0.92f;
        v.append(m);
    }
    return v;
}

const QVector<Modele3D> &modeles()
{
    static const QVector<Modele3D> m = construire();
    return m;
}

// ---------------------------------------------------------------------
//  Maillage 3D
// ---------------------------------------------------------------------
struct Maillage {
    int n = 0, m = 0;
    QVector<QVector3D> pos, nor;
    QVector<float> ao;            // occlusion ambiante : creux des plis plus sombres
    bool fixe = false;
    QColor couleurFixe;
    float teinte = 1.0f;
};

Maillage creerMaillage(const Piece &p, float y0, float phase = 0.0f, float amp = 1.0f)
{
    Maillage g;
    g.n = p.lignes;
    g.m = (p.nbPlis > 0) ? qMax(p.colonnes, p.nbPlis * 5) : p.colonnes;   // au moins 5 points par pli
    g.fixe = p.couleurFixe;
    g.couleurFixe = p.fixe;
    g.teinte = p.teinte;

    const int W = g.m + 1;
    const float ymin = p.pts.first().y, ymax = p.pts.last().y;
    g.pos.resize((g.n + 1) * W);
    g.nor.resize((g.n + 1) * W);
    g.ao.resize((g.n + 1) * W);

    for (int i = 0; i <= g.n; ++i) {
        const float y = ymin + (ymax - ymin) * float(i) / float(g.n);
        float rx = 0.0f, rz = 0.0f;
        echantillon(p.pts, y, rx, rz);
        float w = 0.0f;
        if (p.plis > 0.0f && p.plisHauteur > ymin)
            w = qBound(0.0f, (p.plisHauteur - y) / (p.plisHauteur - ymin), 1.0f);
        for (int j = 0; j <= g.m; ++j) {
            const float th = 2.0f * float(M_PI) * float(j) / float(g.m);
            const float c = std::cos(float(p.nbPlis) * th + phase);
            const float k = 1.0f + amp * p.plis * w * c;
            g.pos[i * W + j] = QVector3D(rx * k * std::cos(th), y + (p.monde ? 0.0f : y0), rz * k * std::sin(th));
            g.ao[i * W + j] = (p.plis > 0.0f) ? 1.0f - 0.24f * w * 0.5f * (1.0f - c) : 1.0f;
        }
    }

    // normales (vers l'extérieur)
    for (int i = 0; i <= g.n; ++i) {
        for (int j = 0; j <= g.m; ++j) {
            const int jm = (j == 0) ? g.m - 1 : j - 1;
            const int jp = (j == g.m) ? 1 : j + 1;
            const int im = qMax(0, i - 1), ip = qMin(g.n, i + 1);
            const QVector3D dth = g.pos[i * W + jp] - g.pos[i * W + jm];
            const QVector3D dy  = g.pos[ip * W + j] - g.pos[im * W + j];
            QVector3D n = QVector3D::crossProduct(dy, dth);
            const QVector3D radial(g.pos[i * W + j].x(), 0.0f, g.pos[i * W + j].z());
            if (n.lengthSquared() < 1e-12f) {
                n = QVector3D(0.0f, 1.0f, 0.0f);
            } else {
                n.normalize();
                if (QVector3D::dotProduct(n, radial) < 0.0f)
                    n = -n;
            }
            g.nor[i * W + j] = n;
        }
    }
    return g;
}

// ---------------------------------------------------------------------
//  Vue 3D (rendu logiciel avec QPainter : aucun module supplémentaire)
// ---------------------------------------------------------------------
class Vue3D : public QWidget
{
public:
    explicit Vue3D(int article, QWidget *parent = nullptr) : QWidget(parent)
    {
        setMinimumSize(420, 420);
        setCursor(Qt::OpenHandCursor);

        const QVector<Modele3D> &tous = modeles();
        const Modele3D &mo = tous.at(qBound(0, article, int(tous.size()) - 1));
        m_mo = &mo;

        for (int i = 0; i < mo.pieces.size(); ++i)
            m_maillages.append(creerMaillage(mo.pieces.at(i), mo.y0));

        // boutons dorés
        if (mo.pieceBoutons >= 0) {
            const Piece &pj = mo.pieces.at(mo.pieceBoutons);
            for (int b = 0; b < 5; ++b) {
                const float y = mo.boutonsY0 + (mo.boutonsY1 - mo.boutonsY0) * float(b) / 4.0f;
                float rx = 0.0f, rz = 0.0f;
                echantillon(pj.pts, y, rx, rz);
                m_boutons.append(QVector3D(0.0f, y + mo.y0, rz + 0.006f));
            }
        }

        // support : socle, pied et tête de mannequin
        const float haut = mo.y0 + mo.haut;
        Piece socle = piece({{0.000f,0.02f,0.02f},{0.012f,0.26f,0.26f},{0.035f,0.27f,0.27f},
                             {0.055f,0.20f,0.20f},{0.075f,0.04f,0.04f}});
        Piece pied  = piece({{0.07f,0.014f,0.014f},{haut - 0.10f,0.014f,0.014f}});
        Piece tete  = piece({{haut - 0.06f,0.03f,0.03f},{haut - 0.02f,0.055f,0.05f},{haut + 0.03f,0.06f,0.055f},
                            {haut + 0.08f,0.04f,0.04f},{haut + 0.11f,0.012f,0.012f}});
        socle.monde = pied.monde = tete.monde = true;
        socle.couleurFixe = pied.couleurFixe = tete.couleurFixe = true;
        socle.fixe = pied.fixe = QColor("#3A3A3A");
        tete.fixe = QColor("#CFC6B0");
        socle.lignes = 12; socle.colonnes = 48;
        pied.lignes = 2;   pied.colonnes = 16;
        tete.lignes = 12;  tete.colonnes = 36;
        m_maillages.append(creerMaillage(socle, 0.0f));
        m_maillages.append(creerMaillage(pied, 0.0f));
        m_maillages.append(creerMaillage(tete, 0.0f));

        m_centre = (haut + 0.11f) / 2.0f;

        QTimer *t = new QTimer(this);
        connect(t, &QTimer::timeout, this, [this]() {
            if (m_drag)
                return;
            bool maj = false;
            if (m_versCible) {                       // changement de vue animé (face / profil / dos)
                float d = m_yawCible - m_yaw;
                while (d > float(M_PI))  d -= 2.0f * float(M_PI);
                while (d < -float(M_PI)) d += 2.0f * float(M_PI);
                m_yaw += d * 0.14f;
                m_pitch += (0.16f - m_pitch) * 0.14f;
                if (std::fabs(d) < 0.004f) {
                    m_yaw = m_yawCible;
                    m_pitch = 0.16f;
                    m_versCible = false;
                }
                maj = true;
            } else if (m_auto) {
                m_yaw += 0.011f;
                maj = true;
            } else if (std::fabs(m_vit) > 0.0006f) { // inertie après un glissement
                m_yaw += m_vit;
                m_vit *= 0.93f;
                maj = true;
            }
            if (m_mouvement) {                       // le tissu danse
                m_t += 0.05f;
                reconstruire();
                maj = true;
            }
            if (maj)
                update();
        });
        t->start(16);
    }

    // tissu : couleur, brillance (satin = forte, lin = faible), reflet de bord (velours)
    void setTissu(const QColor &c, float brillance, float reflet)
    {
        m_couleur = c;
        m_spec = brillance;
        m_rim = reflet;
        update();
    }
    void setAuto(bool a) { m_auto = a; }
    void setAngle(float yaw) { m_yawCible = yaw; m_versCible = true; m_vit = 0.0f; }
    void setAide(bool a) { m_aide = a; update(); }
    void setMouvement(bool on)
    {
        m_mouvement = on;
        if (!on) {
            reconstruire();                          // retour aux plis immobiles
            update();
        }
    }
    void reinitialiser()
    {
        m_yaw = 0.5f;
        m_pitch = 0.16f;
        m_zoom = 1.0f;
        m_vit = 0.0f;
        m_versCible = false;
        update();
    }

protected:
    void mousePressEvent(QMouseEvent *e) override
    {
        m_drag = true;
        m_vit = 0.0f;
        m_versCible = false;
        m_dernier = e->pos();
        setCursor(Qt::ClosedHandCursor);
    }
    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!m_drag) return;
        const QPoint d = e->pos() - m_dernier;
        m_dernier = e->pos();
        m_yaw += d.x() * 0.012f;
        m_vit = d.x() * 0.012f;
        m_pitch = qBound(-0.15f, m_pitch + d.y() * 0.008f, 0.75f);
        update();
    }
    void mouseDoubleClickEvent(QMouseEvent *) override { reinitialiser(); }
    void mouseReleaseEvent(QMouseEvent *) override
    {
        m_drag = false;
        setCursor(Qt::OpenHandCursor);
    }
    void wheelEvent(QWheelEvent *e) override
    {
        const int d = e->angleDelta().y();
        m_zoom = qBound(0.6f, m_zoom * (d > 0 ? 1.1f : 0.9f), 2.4f);
        update();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        QLinearGradient fond(0, 0, 0, height());
        fond.setColorAt(0.0, QColor("#FBF8F0"));
        fond.setColorAt(1.0, QColor("#E6DCC6"));
        p.fillRect(rect(), fond);

        const float cs = std::cos(m_yaw), sn = std::sin(m_yaw);
        const float cp = std::cos(m_pitch), sp = std::sin(m_pitch);
        const float D = 3.2f;
        const float echelle = height() * 0.56f * m_zoom;
        const float cx = width() / 2.0f, cy = height() * 0.52f;

        auto tourner = [&](const QVector3D &v, bool centrer) {
            const float x = v.x();
            const float y = v.y() - (centrer ? m_centre : 0.0f);
            const float z = v.z();
            const float x1 = x * cs + z * sn;
            const float z1 = -x * sn + z * cs;
            const float y2 = y * cp - z1 * sp;
            const float z2 = y * sp + z1 * cp;
            return QVector3D(x1, y2, z2);
        };
        auto projeter = [&](const QVector3D &r) {
            const float f = D / (D - r.z());
            return QPointF(cx + r.x() * echelle * f, cy - r.y() * echelle * f);
        };

        // ombre au sol
        {
            p.setPen(Qt::NoPen);
            for (int s = 0; s < 7; ++s) {            // plusieurs cercles superposés : ombre douce
                const float r = 0.82f - 0.095f * float(s);
                QPolygonF ombre;
                for (int i = 0; i < 40; ++i) {
                    const float a = 2.0f * float(M_PI) * float(i) / 40.0f;
                    ombre << projeter(tourner(QVector3D(r * std::cos(a), 0.0f, r * std::sin(a)), true));
                }
                p.setBrush(QColor(70, 50, 30, 13 + 4 * s));
                p.drawPolygon(ombre);
            }
        }

        const QVector3D L = QVector3D(-0.45f, 0.65f, 0.75f).normalized();
        const QVector3D H = (L + QVector3D(0.0f, 0.0f, 1.0f)).normalized();
        const QVector3D L2 = QVector3D(0.80f, 0.10f, 0.20f).normalized();   // lumière d'appoint

        struct Face { QPointF p[4]; float z; QRgb rgb; };
        QVector<Face> faces;
        faces.reserve(9000);

        for (const Maillage &g : m_maillages) {
            const int W = g.m + 1;
            QVector<QVector3D> R(g.pos.size()), N(g.pos.size());
            QVector<QPointF> S(g.pos.size());
            for (int k = 0; k < g.pos.size(); ++k) {
                R[k] = tourner(g.pos[k], true);
                N[k] = tourner(g.nor[k], false);
                S[k] = projeter(R[k]);
            }
            const QColor base = g.fixe ? g.couleurFixe : m_couleur;

            for (int i = 0; i < g.n; ++i) {
                for (int j = 0; j < g.m; ++j) {
                    const int k00 = i * W + j, k01 = k00 + 1, k10 = k00 + W, k11 = k00 + W + 1;
                    QVector3D n = N[k00] + N[k01] + N[k11] + N[k10];
                    if (n.lengthSquared() < 1e-8f)
                        continue;
                    n.normalize();
                    if (n.z() < 0.0f)
                        n = -n;                        // face intérieure : éclairée aussi
                    const float diff = qMax(0.0f, QVector3D::dotProduct(n, L));
                    const float diff2 = qMax(0.0f, QVector3D::dotProduct(n, L2));
                    const float brillance = g.fixe ? 0.45f : m_spec;
                    const float spec = std::pow(qMax(0.0f, QVector3D::dotProduct(n, H)), 12.0f + 70.0f * brillance)
                                       * brillance;
                    const float reflet = g.fixe ? 0.0f : std::pow(1.0f - qBound(0.0f, n.z(), 1.0f), 3.0f) * m_rim;
                    const float ao = 0.25f * (g.ao[k00] + g.ao[k01] + g.ao[k11] + g.ao[k10]);
                    const float I = (0.26f + 0.62f * diff + 0.14f * diff2) * ao * (g.fixe ? 1.0f : g.teinte);
                    const int r = qMin(255, int(base.red()   * I + 255.0f * spec + 150.0f * reflet));
                    const int gr = qMin(255, int(base.green() * I + 255.0f * spec + 150.0f * reflet));
                    const int b = qMin(255, int(base.blue()  * I + 255.0f * spec + 150.0f * reflet));

                    Face f;
                    f.p[0] = S[k00]; f.p[1] = S[k01]; f.p[2] = S[k11]; f.p[3] = S[k10];
                    f.z = (R[k00].z() + R[k01].z() + R[k11].z() + R[k10].z()) / 4.0f;
                    f.rgb = qRgb(r, gr, b);
                    faces.append(f);
                }
            }
        }

        // les plus éloignées d'abord
        std::sort(faces.begin(), faces.end(), [](const Face &a, const Face &b) { return a.z < b.z; });

        p.setRenderHint(QPainter::Antialiasing, true);
        for (const Face &f : faces) {
            const QColor c(f.rgb);
            p.setPen(QPen(c, 1.0));
            p.setBrush(c);
            p.drawConvexPolygon(f.p, 4);
        }

        // boutons dorés (visibles seulement quand la face avant regarde la caméra)
        if (!m_boutons.isEmpty() && tourner(QVector3D(0.0f, 0.0f, 1.0f), false).z() > 0.25f) {
            for (const QVector3D &b : m_boutons) {
                const QVector3D r = tourner(b, true);
                const QPointF c = projeter(r);
                const float rayon = echelle * 0.018f * (D / (D - r.z()));
                p.setPen(QPen(QColor("#7A5F22"), 1.0));
                p.setBrush(QColor("#D4B25E"));
                p.drawEllipse(c, rayon, rayon);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(255, 255, 255, 140));
                p.drawEllipse(c + QPointF(-rayon * 0.3, -rayon * 0.3), rayon * 0.3, rayon * 0.3);
            }
        }

        if (m_aide) {
            p.setPen(QColor("#8A8375"));
            p.drawText(rect().adjusted(0, 0, 0, -10), Qt::AlignHCenter | Qt::AlignBottom,
                       QString::fromUtf8("Glissez pour tourner · Molette pour zoomer · Double-clic : réinitialiser"));
        }
    }

private:
    QVector<Maillage> m_maillages;
    QVector<QVector3D> m_boutons;
    QColor m_couleur = QColor("#8B1E2D");
    float m_yaw = 0.5f;
    float m_pitch = 0.16f;
    float m_zoom = 1.0f;
    float m_centre = 0.75f;
    bool  m_auto = true;
    bool  m_drag = false;
    QPoint m_dernier;

    float m_spec = 0.30f;               // brillance du tissu
    float m_rim = 0.0f;                 // reflet de bord (velours, mousseline)
    float m_vit = 0.0f;                 // vitesse de rotation (inertie)
    bool  m_versCible = false;          // changement de vue animé
    float m_yawCible = 0.0f;
    bool  m_aide = true;
    bool  m_mouvement = false;          // tissu qui danse
    float m_t = 0.0f;
    const Modele3D *m_mo = nullptr;

    // recalcule les pièces plissées (phase et amplitude des plis animées)
    void reconstruire()
    {
        if (!m_mo)
            return;
        const float phase = m_mouvement ? 0.55f * std::sin(m_t * 0.9f) : 0.0f;
        const float amp = m_mouvement ? 1.0f + 0.50f * std::sin(m_t * 1.7f) : 1.0f;
        for (int i = 0; i < m_mo->pieces.size(); ++i) {
            if (m_mo->pieces.at(i).plis > 0.0f)
                m_maillages[i] = creerMaillage(m_mo->pieces.at(i), m_mo->y0, phase, amp);
        }
    }
};

// nom, couleur, finition, brillance (0 mat -> 0.6 très brillant), reflet de bord
struct Tissu { const char *nom; const char *hex; const char *finition; float brillance; float reflet; };
const Tissu TISSUS[] = {
    {"Bordeaux",    "#8B1E2D", "satin",      0.55f, 0.05f},
    {"Bleu nuit",   "#1F3A4D", "velours",    0.06f, 0.40f},
    {"Noir",        "#2B2B2B", "crêpe",      0.18f, 0.10f},
    {"Émeraude",    "#1F6B52", "soie",       0.42f, 0.08f},
    {"Ivoire",      "#E8DEC6", "lin",        0.08f, 0.05f},
    {"Rose poudré", "#D9A5AE", "mousseline", 0.22f, 0.20f}
};

} // namespace

// =====================================================================
//  Fenêtre de démonstration
// =====================================================================
Demo3DDialog::Demo3DDialog(int article, int correspondance, QWidget *parent,
                           const QString &client, const QString &profil)
    : QDialog(parent)
{
    setAttribute(Qt::WA_DeleteOnClose);
    const QVector<Modele3D> &tous = modeles();
    const Modele3D &mo = tous.at(qBound(0, article, int(tous.size()) - 1));

    setWindowTitle("Atelier Vintage Couture - Démonstration 3D");
    setStyleSheet("QDialog { background:#F5F1E8; }"
                  "QLabel { background:transparent; color:#1F3A4D; font-weight:normal; font-size:10pt; }");
    setMinimumSize(860, 580);
    resize(1040, 720);

    QHBoxLayout *main = new QHBoxLayout(this);
    main->setContentsMargins(16, 16, 16, 16);
    main->setSpacing(16);

    // ---- vue 3D ----
    QFrame *cadre = new QFrame;
    cadre->setObjectName("cadre");
    cadre->setStyleSheet("#cadre { border:1px solid #EADFD0; border-radius:14px; background:#FFFDF9; }");
    QVBoxLayout *lc = new QVBoxLayout(cadre);
    lc->setContentsMargins(1, 1, 1, 1);
    Vue3D *vue = new Vue3D(article);
    lc->addWidget(vue);
    main->addWidget(cadre, 1);

    // ---- panneau d'informations ----
    QWidget *panneau = new QWidget;
    panneau->setFixedWidth(300);
    QVBoxLayout *lp = new QVBoxLayout(panneau);
    lp->setContentsMargins(0, 0, 0, 0);
    lp->setSpacing(10);

    QLabel *etiquette = new QLabel("DÉMONSTRATION 3D");
    etiquette->setStyleSheet("color:#B39B6A; font-weight:bold; letter-spacing:2px;");
    QLabel *nom = new QLabel(mo.nom);
    nom->setWordWrap(true);
    nom->setStyleSheet("font-family:'Playfair Display'; font-size:14pt; font-weight:bold; color:#1F3A4D;");
    QLabel *detail = new QLabel(mo.detail);
    detail->setStyleSheet("color:#5F707D; font-size:10pt;");
    lp->addWidget(etiquette);
    lp->addWidget(nom);
    lp->addWidget(detail);

    const QString qui = client.isEmpty() ? QString("du client") : QString("de <b>%1</b>").arg(client.toHtmlEscaped());
    QLabel *corr = new QLabel(QString("Correspondance avec le profil %1 : <b>%2 %</b>").arg(qui).arg(correspondance));
    corr->setStyleSheet("color:#8B1E2D;");
    QProgressBar *barre = new QProgressBar;
    barre->setRange(0, 100);
    barre->setValue(correspondance);
    barre->setTextVisible(false);
    barre->setFixedHeight(8);
    barre->setStyleSheet("QProgressBar { background:#EFE6D6; border:none; border-radius:4px; }"
                         "QProgressBar::chunk { background:#8B1E2D; border-radius:4px; }");
    lp->addWidget(corr);
    lp->addWidget(barre);

    QLabel *desc = new QLabel(mo.description);
    desc->setWordWrap(true);
    desc->setStyleSheet("color:#1F3A4D;");
    QLabel *style = new QLabel(profil.isEmpty() ? QString("Style : années 50") : profil);
    style->setWordWrap(true);
    style->setStyleSheet("color:#8A8375; font-size:9pt;");
    lp->addSpacing(4);
    lp->addWidget(desc);
    lp->addWidget(style);

    // ---- tissu ----
    QLabel *tTissu = new QLabel("Tissu / couleur");
    tTissu->setStyleSheet("font-weight:bold;");
    QLabel *nomTissu = new QLabel;
    nomTissu->setStyleSheet("color:#5F707D;");
    lp->addSpacing(6);
    lp->addWidget(tTissu);

    QHBoxLayout *ligneTissus = new QHBoxLayout;
    ligneTissus->setSpacing(8);
    QList<QPushButton*> boutons;
    const int nbTissus = int(sizeof(TISSUS) / sizeof(TISSUS[0]));
    for (int i = 0; i < nbTissus; ++i) {
        QPushButton *b = new QPushButton;
        b->setFixedSize(36, 36);
        b->setCursor(Qt::PointingHandCursor);
        b->setToolTip(QString::fromUtf8(TISSUS[i].nom) + " · " + QString::fromUtf8(TISSUS[i].finition));
        boutons.append(b);
        ligneTissus->addWidget(b);
    }
    ligneTissus->addStretch();
    lp->addLayout(ligneTissus);
    lp->addWidget(nomTissu);

    auto choisir = [vue, boutons, nomTissu](int idx) {
        vue->setTissu(QColor(TISSUS[idx].hex), TISSUS[idx].brillance, TISSUS[idx].reflet);
        nomTissu->setText(QString::fromUtf8(TISSUS[idx].nom) + " · " + QString::fromUtf8(TISSUS[idx].finition));
        for (int i = 0; i < boutons.size(); ++i) {
            boutons[i]->setStyleSheet(
                QString("QPushButton { background:%1; border:3px solid %2; border-radius:18px; }")
                    .arg(QString(TISSUS[i].hex), QString(i == idx ? "#8B1E2D" : "#FFFFFF")));
        }
    };
    for (int i = 0; i < boutons.size(); ++i)
        connect(boutons[i], &QPushButton::clicked, this, [choisir, i]() { choisir(i); });
    choisir(mo.tissuDefaut);

    // ---- rotation et points de vue ----
    QCheckBox *rot = new QCheckBox("Rotation automatique");
    rot->setChecked(true);
    rot->setStyleSheet("QCheckBox { color:#1F3A4D; }");
    lp->addSpacing(6);
    lp->addWidget(rot);

    QCheckBox *mouv = new QCheckBox("Effet mouvement (le tissu danse)");
    mouv->setStyleSheet("QCheckBox { color:#1F3A4D; }");
    lp->addWidget(mouv);
    connect(mouv, &QCheckBox::toggled, this, [vue](bool on) { vue->setMouvement(on); });

    const QString styleBouton =
        "QPushButton { background:#FFFFFF; color:#1F3A4D; border:1px solid #1F3A4D; border-radius:7px; padding:7px 10px;"
        "  font-weight:bold; }"
        "QPushButton:hover { background:#EEF1F4; }";
    QHBoxLayout *vues = new QHBoxLayout;
    vues->setSpacing(6);
    const QStringList nomsVues = {"Face", "Profil", "Dos"};
    const float anglesVues[] = {0.0f, 1.5708f, 3.1416f};
    for (int i = 0; i < 3; ++i) {
        QPushButton *b = new QPushButton(nomsVues[i]);
        b->setStyleSheet(styleBouton);
        const float angle = anglesVues[i];
        connect(b, &QPushButton::clicked, this, [vue, rot, angle]() {
            rot->setChecked(false);
            vue->setAngle(angle);
        });
        vues->addWidget(b);
    }
    lp->addLayout(vues);
    connect(rot, &QCheckBox::toggled, this, [vue](bool on) { vue->setAuto(on); });

    QHBoxLayout *actions = new QHBoxLayout;
    actions->setSpacing(6);
    QPushButton *reinit = new QPushButton("Réinitialiser");
    QPushButton *capture = new QPushButton("Enregistrer l'image");
    reinit->setStyleSheet(styleBouton);
    capture->setStyleSheet(styleBouton);
    actions->addWidget(reinit);
    actions->addWidget(capture);
    lp->addLayout(actions);
    connect(reinit, &QPushButton::clicked, this, [vue, rot]() {
        rot->setChecked(true);
        vue->reinitialiser();
    });
    connect(capture, &QPushButton::clicked, this, [this, vue]() {
        const QString nomFichier = "demonstration3d_" + QDate::currentDate().toString("yyyy-MM-dd") + ".png";
        const QString chemin = QFileDialog::getSaveFileName(this, "Enregistrer l'image", nomFichier,
                                                            "Image PNG (*.png)");
        if (chemin.isEmpty())
            return;
        vue->setAide(false);                         // sans le texte d'aide
        const QPixmap image = vue->grab();
        vue->setAide(true);
        image.save(chemin, "PNG");
    });

    lp->addStretch();
    QPushButton *fermer = new QPushButton("Fermer");
    fermer->setMinimumHeight(40);
    fermer->setStyleSheet(
        "QPushButton { background:#8B1E2D; color:#FFFFFF; border:1px solid #8B1E2D; border-radius:7px;"
        "  padding:7px 20px; font-weight:bold; }"
        "QPushButton:hover { background:#711824; border-color:#711824; }");
    connect(fermer, &QPushButton::clicked, this, &QDialog::accept);
    lp->addWidget(fermer);

    main->addWidget(panneau);
}

}  // namespace Cli
