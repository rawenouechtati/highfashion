#include "cataloguepdf.h"
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QLocale>
#include <QMarginsF>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QSettings>
#include <QStandardPaths>
#include <QTextDocument>
#include <algorithm>

namespace Art {

static QString g_dossier;   // dossier imposé (tests) ; vide = dossier de données de l'application

// ----------------------------------------------------------------------------------------------------------
// Dossier de données
// ----------------------------------------------------------------------------------------------------------

static QString racine()
{
    if (!g_dossier.isEmpty()) return g_dossier;
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/catalogue";
}

QString CataloguePdf::dossierDonnees()
{
    const QString d = racine();
    QDir().mkpath(d + "/photos");
    return d;
}

void CataloguePdf::definirDossier(const QString &dossier) { g_dossier = dossier; }

// ----------------------------------------------------------------------------------------------------------
// Photos
// ----------------------------------------------------------------------------------------------------------

QString CataloguePdf::cheminPhoto(int idArticle)
{
    return racine() + QString("/photos/article_%1.jpg").arg(idArticle, 4, 10, QChar('0'));
}

bool CataloguePdf::aUnePhoto(int idArticle) { return QFileInfo::exists(cheminPhoto(idArticle)); }

QImage CataloguePdf::photo(int idArticle)
{
    if (!aUnePhoto(idArticle)) return QImage();
    return QImage(cheminPhoto(idArticle));
}

QImage CataloguePdf::miniature(int idArticle, int cote)
{
    if (!aUnePhoto(idArticle)) return QImage();
    QImageReader lecteur(cheminPhoto(idArticle));
    QSize taille = lecteur.size();
    if (!taille.isValid()) return QImage();
    taille.scale(cote, cote, Qt::KeepAspectRatio);
    lecteur.setScaledSize(taille);   // décodage JPEG directement à la bonne taille : rapide même avec beaucoup d'articles
    return lecteur.read();
}

// Copie la photo choisie dans le dossier de données : réduite à 1600 px maximum, enregistrée en JPEG sur fond blanc
// (les PNG transparents et les formats peu courants deviennent ainsi des fichiers que le PDF sait toujours insérer).
bool CataloguePdf::enregistrerPhoto(int idArticle, const QString &source, QString *erreur)
{
    QImageReader lecteur(source);
    lecteur.setAutoTransform(true);          // respecte l'orientation EXIF des photos de téléphone
    QImage image = lecteur.read();
    if (image.isNull()) {
        if (erreur) *erreur = "Image illisible : " + lecteur.errorString();
        return false;
    }
    const int maxi = 1600;
    if (image.width() > maxi || image.height() > maxi)
        image = image.scaled(maxi, maxi, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    QImage fond(image.size(), QImage::Format_RGB32);
    fond.fill(Qt::white);
    {
        QPainter p(&fond);
        p.drawImage(0, 0, image);
    }
    dossierDonnees();                        // crée les dossiers si besoin
    const QString chemin = cheminPhoto(idArticle);
    if (!fond.save(chemin, "JPG", 90)) {
        if (erreur) *erreur = "Impossible d'enregistrer la photo : " + QDir::toNativeSeparators(chemin);
        return false;
    }
    return true;
}

void CataloguePdf::retirerPhoto(int idArticle) { QFile::remove(cheminPhoto(idArticle)); }

// ----------------------------------------------------------------------------------------------------------
// Descriptions
// ----------------------------------------------------------------------------------------------------------

static QString formatPrix(double v) { return QLocale(QLocale::French).toString(v, 'f', 3) + " DT"; }

QString CataloguePdf::descriptionAuto(const Article &a)
{
    return QString("Pièce de la catégorie « %1 » signée %2, datant des années %3 et provenant de %4. "
                   "État de conservation : %5. Statut : %6.")
        .arg(a.getCategorie(), a.getMaison())
        .arg(a.getDecennie())
        .arg(a.getOrigine(), a.getEtat(), a.getStatut());
}

QString CataloguePdf::descriptionPersonnalisee(int idArticle)
{
    const QString fichier = racine() + "/descriptions.ini";
    if (!QFileInfo::exists(fichier)) return QString();
    QSettings reglages(fichier, QSettings::IniFormat);
    return reglages.value(QString("description/%1").arg(idArticle)).toString();
}

QString CataloguePdf::description(const Article &a)
{
    const QString perso = descriptionPersonnalisee(a.getId());
    return perso.trimmed().isEmpty() ? descriptionAuto(a) : perso;
}

bool CataloguePdf::enregistrerDescription(int idArticle, const QString &texte)
{
    const QString fichier = racine() + "/descriptions.ini";
    const QString propre = texte.trimmed();
    if (propre.isEmpty() && !QFileInfo::exists(fichier)) return true;   // rien à retirer
    if (propre.size() > LONGUEUR_MAX_DESCRIPTION) return false;
    dossierDonnees();
    QSettings reglages(fichier, QSettings::IniFormat);
    const QString cle = QString("description/%1").arg(idArticle);
    if (propre.isEmpty()) reglages.remove(cle); else reglages.setValue(cle, propre);
    reglages.sync();
    return reglages.status() == QSettings::NoError;
}

// ----------------------------------------------------------------------------------------------------------
// PDF
// ----------------------------------------------------------------------------------------------------------

static QString ligneFiche(const QString &libelle, const QString &valeur)
{
    return QString("<tr><td style='color:#5d6b75;padding-right:14px'>%1</td><td><b>%2</b></td></tr>")
        .arg(libelle, valeur.toHtmlEscaped());
}

static QString texteCarte(const Article &a, const QString &description)
{
    const Article::Prescription presc = Article::prescriptionEntretien(a);
    QString desc = description.toHtmlEscaped();
    desc.replace('\n', "<br/>");
    return QString("<div style='font-size:14pt;color:#1e2f47'><b>%1</b></div>"
                   "<div style='font-size:10pt;color:#8b2635'>%2 — %3s</div>"
                   "<table cellspacing='0' cellpadding='1' style='font-size:8.5pt;margin-top:6px'>%4%5%6%7%8%9</table>"
                   "<p style='font-size:8.5pt;margin-top:6px;margin-bottom:4px;color:#3d4b55'><i>%10</i></p>"
                   "<div style='font-size:12pt;color:#8b2635'><b>%11</b></div>")
        .arg(a.getNom().toHtmlEscaped(),
             a.getMaison().toHtmlEscaped(),
             QString::number(a.getDecennie()),
             ligneFiche("Catégorie", a.getCategorie()),
             ligneFiche("Origine", a.getOrigine()),
             ligneFiche("Matière première", presc.matierePremiere),
             ligneFiche("Température de lavage", presc.temperatureLavage))
        .arg(ligneFiche("Température de repassage", presc.temperatureRepassage),
             ligneFiche("Mode d'emploi", presc.modeEmploi),
             desc,
             formatPrix(a.getPrix()));
}

// Une « carte » : photo à gauche (cadre portrait, image entière sans déformation), fiche et description à droite.
static void dessinerCarte(QPainter &p, const Article &a, const QRectF &r)
{
    p.save();
    p.setPen(QPen(QColor("#d9d5ce"), 1));
    p.setBrush(Qt::white);
    p.drawRect(r);

    const qreal marge = 10;
    const QRectF cadre(r.left() + marge, r.top() + marge, 250, r.height() - 2 * marge);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#f1eee8"));
    p.drawRect(cadre);

    QImage image = CataloguePdf::photo(a.getId());
    if (!image.isNull()) {
        if (image.width() > 900 || image.height() > 900)   // inutile d'alourdir le PDF au-delà
            image = image.scaled(900, 900, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        QSize s = image.size();
        s.scale(cadre.size().toSize(), Qt::KeepAspectRatio);
        const QRectF dest(cadre.left() + (cadre.width() - s.width()) / 2.0, cadre.top() + (cadre.height() - s.height()) / 2.0,
                          s.width(), s.height());
        p.drawImage(dest, image);
    } else {
        QFont f = p.font();
        f.setPointSize(9);
        f.setItalic(true);
        p.setFont(f);
        p.setPen(QColor("#8a8f94"));
        p.drawText(cadre, Qt::AlignCenter, "Photo non disponible");
    }

    // texte : la description est raccourcie (…) si la fiche dépasse la hauteur de la carte
    const qreal xTexte = cadre.right() + 16;
    const qreal largeur = r.right() - marge - xTexte;
    const qreal hauteur = r.height() - 2 * marge;
    const QString complete = CataloguePdf::description(a);
    int longueur = complete.size();
    QTextDocument doc;
    doc.setDocumentMargin(0);
    doc.setTextWidth(largeur);
    QFont base;
    base.setPointSize(9);
    doc.setDefaultFont(base);
    for (;;) {
        QString desc = complete;
        if (longueur < complete.size()) {
            desc = complete.left(longueur);
            const int espace = desc.lastIndexOf(' ');       // coupe à la fin d'un mot
            if (espace > 20) desc.truncate(espace);
            desc = desc.trimmed() + QString::fromUtf8("…");
        }
        doc.setHtml(texteCarte(a, desc));
        if (doc.size().height() <= hauteur || longueur <= 20) break;
        longueur = std::max(20, int(longueur * 0.85));
    }
    p.setPen(Qt::NoPen);
    p.translate(xTexte, r.top() + marge);
    doc.drawContents(&p, QRectF(0, 0, largeur, hauteur));
    p.restore();
}

bool CataloguePdf::ecrire(const QVector<Article> &articles, const QString &chemin, QString *erreur)
{
    if (articles.isEmpty()) {
        if (erreur) *erreur = "Le catalogue est vide : aucun article à exporter.";
        return false;
    }
    {
        QPdfWriter writer(chemin);
        writer.setResolution(96);                    // 96 ppp : une unité du dessin = un pixel d'écran (comme les autres PDF du module)
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setPageMargins(QMarginsF(15, 14, 15, 14), QPageLayout::Millimeter);
        writer.setTitle("Catalogue des articles — Atelier Vintage Couture");

        QPainter p;
        if (!p.begin(&writer)) {
            if (erreur) *erreur = "Impossible d'écrire le fichier PDF (dossier protégé ?) : " + chemin;
            return false;
        }
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::TextAntialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);

        const int W = writer.width(), H = writer.height();
        const int enteteH = 52, pied = 28, ecart = 14, parPage = articlesParPage();
        const int carteH = (H - enteteH - pied - ecart * (parPage - 1)) / parPage;
        const int pages = (articles.size() + parPage - 1) / parPage;
        const QImage logo(":/images/logo.png");      // facultatif : même logo que le certificat s'il existe dans les ressources
        const QString dateEdition = QDate::currentDate().toString("dd/MM/yyyy");

        QFont titre;  titre.setPointSize(16);  titre.setBold(true);
        QFont petit;  petit.setPointSize(8);

        for (int page = 0; page < pages; ++page) {
            if (page > 0) writer.newPage();

            int xTitre = 0;
            if (!logo.isNull()) {
                const QImage l = logo.scaledToHeight(36, Qt::SmoothTransformation);
                p.drawImage(0, 4, l);
                xTitre = l.width() + 12;
            }
            p.setFont(titre);
            p.setPen(QColor("#1e2f47"));
            p.drawText(QRect(xTitre, 0, W - xTitre, 30), Qt::AlignLeft | Qt::AlignVCenter, "Catalogue des articles");
            p.setFont(petit);
            p.setPen(QColor("#8b2635"));
            p.drawText(QRect(xTitre, 28, W - xTitre, 18), Qt::AlignLeft | Qt::AlignVCenter,
                       QString("Atelier Vintage Couture — %1 article(s)").arg(articles.size()));
            p.setPen(QPen(QColor("#8b2635"), 2));
            p.drawLine(0, enteteH - 4, W, enteteH - 4);

            for (int k = 0; k < parPage; ++k) {
                const int i = page * parPage + k;
                if (i >= articles.size()) break;
                dessinerCarte(p, articles[i], QRectF(0, enteteH + k * (carteH + ecart), W, carteH));
            }

            p.setFont(petit);
            p.setPen(QColor("#5d6b75"));
            p.drawText(QRect(0, H - pied + 6, W, pied - 6), Qt::AlignRight | Qt::AlignVCenter,
                       QString("Édité le %1 — page %2 / %3").arg(dateEdition).arg(page + 1).arg(pages));
        }
        p.end();
    }
    if (!QFileInfo::exists(chemin) || QFileInfo(chemin).size() == 0) {
        if (erreur) *erreur = "Impossible d'écrire le fichier PDF (dossier protégé ?) : " + chemin;
        return false;
    }
    return true;
}

}  // namespace Art
