#include "themeglobal.h"

#include "themeswitch.h"

#include <QApplication>
#include <QColor>
#include <QEvent>
#include <QRegularExpression>
#include <QSettings>
#include <QSignalBlocker>
#include <QTimer>
#include <QWidget>

namespace {

// ---------------------------------------------------------------------------------------------------
//  Équivalents sombres des couleurs de la charte. Chaque entrée : couleur claire (minuscules) -> couleur
//  sombre, avec un alpha (255 = opaque). Le sens de la couleur dépend de la propriété où elle apparaît.
// ---------------------------------------------------------------------------------------------------
struct Cible
{
    const char *hex;
    int alpha;
};

using Table = QHash<QString, Cible>;

const Table &fondsSombres()
{
    static const Table t = {
        // page et cartes (les cartes restent légèrement transparentes : la photo d'atelier se devine)
        { "#f5f1e8", { "#111823", 255 } },
        { "#fffdf9", { "#1a2433", ThemeGlobal::kAlphaCarte } },
        { "#fbf8f1", { "#1e2a3a", ThemeGlobal::kAlphaCarte } },
        { "#ffffff", { "#202c3f", 255 } },
        // surfaces secondaires (lignes alternées, survols, pastilles)
        { "#efe6d6", { "#263447", 255 } }, { "#e6dfcc", { "#263447", 255 } }, { "#f6ede4", { "#263447", 255 } },
        { "#f3ece2", { "#263447", 255 } }, { "#f3ebdc", { "#263447", 255 } }, { "#f3ecda", { "#263447", 255 } },
        { "#faf6ec", { "#263447", 255 } }, { "#f5ebd5", { "#263447", 255 } }, { "#e6dcc8", { "#263447", 255 } },
        { "#eef1f4", { "#243349", 255 } }, { "#f5f3ef", { "#243349", 255 } }, { "#e4e7eb", { "#2a3647", 255 } },
        { "#ece8e0", { "#2a3647", 255 } }, { "#ece4d0", { "#2a3647", 255 } }, { "#eadfd0", { "#2a3647", 255 } },
        { "#dccfb0", { "#344258", 255 } }, { "#cdbf9f", { "#344258", 255 } }, { "#d9cfb8", { "#344258", 255 } },
        { "#c9bfa8", { "#44546a", 255 } }, { "#e2d5bf", { "#3a4a5e", 255 } }, { "#e9e5da", { "#3a4452", 255 } },
        // sélection, rose pâle -> bleu profond
        { "#f4dfe2", { "#2b4468", 255 } }, { "#dde3e9", { "#2b4468", 255 } }, { "#fbeeef", { "#3a2226", 255 } },
        { "#fbeff1", { "#3a2226", 255 } },
        // pastilles de statut
        { "#dcebdd", { "#1f4d33", 255 } }, { "#e1ece4", { "#1f4d33", 255 } }, { "#e8f1e9", { "#1f4d33", 255 } },
        { "#dde5ec", { "#1f3f66", 255 } }, { "#dce9f7", { "#1f3f66", 255 } },
        { "#f3e8cf", { "#5a4a14", 255 } }, { "#f7e3a1", { "#5a4a14", 255 } },
        { "#f6dfcb", { "#5e3a22", 255 } }, { "#f4d9c2", { "#5e3a22", 255 } },
        { "#f8e0dd", { "#4a2326", 255 } }, { "#fff3f1", { "#4a2326", 255 } },
        // bandeaux d'état de la borne (Événements) et boutons désactivés
        { "#d4f0dc", { "#1f4d33", 255 } }, { "#fdf0c4", { "#5a4a14", 255 } }, { "#fdecea", { "#4a2326", 255 } },
        { "#eef3f9", { "#1f3f66", 255 } }, { "#d8cfc4", { "#3a4452", 255 } },
        // or : le texte reste lisible sur les bandeaux dorés
        { "#c9a66b", { "#6b5420", 255 } },
    };
    return t;
}

const Table &textesSombres()
{
    static const Table t = {
        { "#1f3a4d", { "#8fb8e8", 255 } }, { "#1f3b4d", { "#8fb8e8", 255 } }, { "#2b4f68", { "#8fb8e8", 255 } },
        { "#2a4b63", { "#8fb8e8", 255 } }, { "#3c5a70", { "#8fb8e8", 255 } }, { "#1d2b36", { "#e3e9f0", 255 } },
        { "#1a303f", { "#8fb8e8", 255 } }, { "#1b2e3b", { "#8fb8e8", 255 } },
        { "#1f2933", { "#e3e9f0", 255 } }, { "#2c2c2c", { "#e3e9f0", 255 } }, { "#000000", { "#e3e9f0", 255 } },
        { "#5f707d", { "#9aa8b8", 255 } }, { "#5d6b75", { "#9aa8b8", 255 } }, { "#5c6b77", { "#9aa8b8", 255 } },
        { "#7a8791", { "#8a97a6", 255 } }, { "#7d8591", { "#8a97a6", 255 } }, { "#8a8375", { "#7d8a99", 255 } },
        { "#2e7d32", { "#7fd9a0", 255 } }, { "#4f7857", { "#7fd9a0", 255 } },
        { "#7a5f1e", { "#f0cf6a", 255 } }, { "#7a5e1a", { "#f0cf6a", 255 } }, { "#8a6d1f", { "#f0cf6a", 255 } },
        { "#a5521a", { "#f5b184", 255 } }, { "#8a4b1f", { "#f5b184", 255 } }, { "#b86e00", { "#f5b184", 255 } },
        { "#1e7e3e", { "#7fd9a0", 255 } }, { "#7d5f00", { "#f0cf6a", 255 } }, { "#17375e", { "#cfe3fa", 255 } },
        { "#404040", { "#c8d2de", 255 } }, { "#797979", { "#8a97a6", 255 } }, { "#33414d", { "#c8d2de", 255 } },
        { "#c0392b", { "#ff7a6b", 255 } }, { "#8b1e2d", { "#ff7a6b", 255 } }, { "#b3261e", { "#ff7a6b", 255 } },
        { "#9b2335", { "#ff7a6b", 255 } }, { "#8c2633", { "#ff7a6b", 255 } }, { "#711824", { "#ff7a6b", 255 } },
    };
    return t;
}

const Table &bordsSombres()
{
    static const Table t = {
        { "#1f3a4d", { "#5f8fc9", 255 } }, { "#1f3b4d", { "#5f8fc9", 255 } },
        { "#cdbf9f", { "#344258", 255 } }, { "#dccfb0", { "#344258", 255 } }, { "#d9cfb8", { "#344258", 255 } },
        { "#eadfd0", { "#2a3647", 255 } }, { "#ece4d0", { "#2a3647", 255 } }, { "#e6dfcc", { "#2a3647", 255 } },
        { "#e2d5bf", { "#3a4a5e", 255 } }, { "#b39b6a", { "#6b7a90", 255 } }, { "#c9bfa8", { "#44546a", 255 } },
        { "#d1c7bd", { "#44546a", 255 } }, { "#c9c4bb", { "#44546a", 255 } },
        { "#1e7e3e", { "#5fa075", 255 } }, { "#a07a00", { "#b8962e", 255 } },
    };
    return t;
}

const Table &selectionFondsSombres()
{
    static const Table t = { { "#f4dfe2", { "#2b4468", 255 } }, { "#1f3a4d", { "#2f5f9a", 255 } } };
    return t;
}

const Table &selectionTextesSombres()
{
    static const Table t = { { "#1f3a4d", { "#e3e9f0", 255 } }, { "#1f2933", { "#e3e9f0", 255 } } };
    return t;
}

// Fonds crème des grandes cartes : en mode jour ils deviennent légèrement transparents.
const Table &cartesClaires()
{
    static const Table t = { { "#fffdf9", { "255,253,249", ThemeGlobal::kAlphaCarte } },
                             { "#fbf8f1", { "251,248,241", ThemeGlobal::kAlphaCarte } } };
    return t;
}

enum class Genre { Aucun, Fond, Texte, Bordure, SelectionFond, SelectionTexte };

Genre genreDe(const QString &propriete)
{
    if (propriete == QLatin1String("background") || propriete == QLatin1String("background-color")
        || propriete == QLatin1String("alternate-background-color"))
        return Genre::Fond;
    if (propriete == QLatin1String("selection-background-color"))
        return Genre::SelectionFond;
    if (propriete == QLatin1String("selection-color"))
        return Genre::SelectionTexte;
    if (propriete == QLatin1String("color") || propriete == QLatin1String("placeholder-text-color"))
        return Genre::Texte;
    if (propriete.startsWith(QLatin1String("border")) || propriete == QLatin1String("outline")
        || propriete == QLatin1String("gridline-color"))
        return Genre::Bordure;
    return Genre::Aucun;
}

// Une couleur écrite dans une feuille de style : #rrggbb, #rgb, white, black, rgb(...) ou rgba(...).
// Renvoie sa forme normalisée « #rrggbb » (minuscules) et, pour rgba(), le texte de l'alpha d'origine.
struct CouleurQss
{
    QString hex;
    QString alpha;      // vide si la couleur est opaque
    bool valide = false;
};

CouleurQss analyserCouleur(const QRegularExpressionMatch &m)
{
    CouleurQss c;
    const QString texte = m.captured().toLower();
    if (texte.startsWith(QLatin1Char('#'))) {
        c.hex = texte.size() == 4 ? QStringLiteral("#%1%1%2%2%3%3").arg(texte[1]).arg(texte[2]).arg(texte[3]) : texte;
        c.valide = true;
    } else if (texte == QLatin1String("white")) {
        c.hex = QStringLiteral("#ffffff");
        c.valide = true;
    } else if (texte == QLatin1String("black")) {
        c.hex = QStringLiteral("#000000");
        c.valide = true;
    } else if (texte.startsWith(QLatin1String("rgb"))) {
        static const QRegularExpression nombres(QStringLiteral("(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*(\\d+)\\s*(?:,\\s*([\\d.]+%?)\\s*)?\\)"));
        const QRegularExpressionMatch n = nombres.match(texte);
        if (n.hasMatch()) {
            c.hex = QStringLiteral("#%1%2%3")
                        .arg(qBound(0, n.captured(1).toInt(), 255), 2, 16, QLatin1Char('0'))
                        .arg(qBound(0, n.captured(2).toInt(), 255), 2, 16, QLatin1Char('0'))
                        .arg(qBound(0, n.captured(3).toInt(), 255), 2, 16, QLatin1Char('0'));
            c.alpha = n.captured(4);
            c.valide = true;
        }
    }
    return c;
}

const QRegularExpression &expressionCouleur()
{
    static const QRegularExpression re(
        QStringLiteral("#[0-9a-fA-F]{6}\\b|#[0-9a-fA-F]{3}\\b|\\bwhite\\b|\\bblack\\b|rgba?\\(\\s*\\d+\\s*,\\s*\\d+\\s*,"
                       "\\s*\\d+\\s*(?:,\\s*[\\d.]+%?\\s*)?\\)"));
    return re;
}

// Remplace chaque couleur de « valeur » trouvée dans la table.
QString remplacerSombre(const QString &valeur, const Table &table, bool alphaAutorise)
{
    QString sortie;
    int dernier = 0;
    for (auto it = expressionCouleur().globalMatch(valeur); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        sortie += valeur.mid(dernier, m.capturedStart() - dernier);
        dernier = m.capturedEnd();
        const CouleurQss c = analyserCouleur(m);
        const auto trouve = c.valide ? table.constFind(c.hex) : table.cend();
        if (trouve == table.cend()) {
            sortie += m.captured();
            continue;
        }
        const QColor cible(QString::fromLatin1(trouve->hex));
        if (!c.alpha.isEmpty()) {            // rgba(...) d'origine : on garde son alpha
            sortie += QStringLiteral("rgba(%1,%2,%3,%4)").arg(cible.red()).arg(cible.green()).arg(cible.blue()).arg(c.alpha);
        } else if (trouve->alpha < 255 && alphaAutorise) {
            sortie += QStringLiteral("rgba(%1,%2,%3,%4)").arg(cible.red()).arg(cible.green()).arg(cible.blue()).arg(trouve->alpha);
        } else {
            sortie += QString::fromLatin1(trouve->hex);
        }
    }
    return sortie + valeur.mid(dernier);
}

QString remplacerClair(const QString &valeur)
{
    QString sortie;
    int dernier = 0;
    for (auto it = expressionCouleur().globalMatch(valeur); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        sortie += valeur.mid(dernier, m.capturedStart() - dernier);
        dernier = m.capturedEnd();
        const CouleurQss c = analyserCouleur(m);
        const auto trouve = c.valide && c.alpha.isEmpty() ? cartesClaires().constFind(c.hex) : cartesClaires().cend();
        if (trouve == cartesClaires().cend())
            sortie += m.captured();
        else
            sortie += QStringLiteral("rgba(%1,%2)").arg(QString::fromLatin1(trouve->hex)).arg(trouve->alpha);
    }
    return sortie + valeur.mid(dernier);
}

// Les fenêtres et les listes déroulantes doivent rester opaques (une fenêtre transparente laisse voir
// n'importe quoi derrière) : on ne rend transparent que le fond des cartes posées dans une page.
bool selecteurOpaque(const QString &selecteur)
{
    static const QRegularExpression fenetre(
        QStringLiteral("\\b(QDialog|QMessageBox|QMainWindow|QMenu|QToolTip|QAbstractItemView|QCalendarWidget|"
                       "QInputDialog|QFileDialog|QProgressDialog)\\b"));
    return fenetre.match(selecteur).hasMatch();
}

QString transformerCorps(const QString &corps, bool sombre, bool alphaAutorise)
{
    static const QRegularExpression declaration(QStringLiteral("(?<![\\w-])([a-z-]+)(\\s*:\\s*)([^;{}]*)"));
    QString sortie;
    int dernier = 0;
    for (auto it = declaration.globalMatch(corps); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const Genre genre = genreDe(m.captured(1));
        if (genre == Genre::Aucun)
            continue;
        QString nouvelle;
        if (!sombre) {
            if (genre != Genre::Fond || !alphaAutorise)
                continue;
            nouvelle = remplacerClair(m.captured(3));
        } else {
            switch (genre) {
            case Genre::Fond:           nouvelle = remplacerSombre(m.captured(3), fondsSombres(), alphaAutorise); break;
            case Genre::Texte:          nouvelle = remplacerSombre(m.captured(3), textesSombres(), false); break;
            case Genre::Bordure:        nouvelle = remplacerSombre(m.captured(3), bordsSombres(), false); break;
            case Genre::SelectionFond:  nouvelle = remplacerSombre(m.captured(3), selectionFondsSombres(), false); break;
            case Genre::SelectionTexte: nouvelle = remplacerSombre(m.captured(3), selectionTextesSombres(), false); break;
            case Genre::Aucun:          break;
            }
        }
        sortie += corps.mid(dernier, m.capturedStart(3) - dernier);
        sortie += nouvelle;
        dernier = m.capturedEnd(3);
    }
    return sortie + corps.mid(dernier);
}

} // namespace

// ---------------------------------------------------------------------------------------------------

ThemeGlobal &ThemeGlobal::instance()
{
    static ThemeGlobal *theme = [] {
        auto *t = new ThemeGlobal();
        if (QCoreApplication::instance())
            t->setParent(QCoreApplication::instance());
        return t;
    }();
    return *theme;
}

void ThemeGlobal::installer(QApplication &application)
{
    ThemeGlobal &t = instance();
    if (t.m_installe)
        return;
    t.m_installe = true;
    t.m_appOriginale = application.styleSheet();
    t.m_preference = QSettings().value(QStringLiteral("theme/sombre"), false).toBool();
    t.m_sombre = t.m_preference;
    application.installEventFilter(&t);
    t.appliquer();
}

void ThemeGlobal::definirSombre(bool sombre)
{
    m_preference = sombre;
    QSettings().setValue(QStringLiteral("theme/sombre"), sombre);
    actualiser();
}

void ThemeGlobal::forcerClair(bool force)
{
    m_forceClair = force;
    actualiser();
}

void ThemeGlobal::actualiser()
{
    const bool effectif = m_preference && !m_forceClair;
    if (effectif == m_sombre)
        return;
    m_sombre = effectif;
    appliquer();
    emit changed(effectif);
}

void ThemeGlobal::lier(ThemeSwitch *interrupteur)
{
    if (!interrupteur)
        return;
    interrupteur->setDark(m_preference, false);
    connect(interrupteur, &QAbstractButton::toggled, this, [this](bool sombre) { definirSombre(sombre); });
    connect(this, &ThemeGlobal::changed, interrupteur, [interrupteur](bool sombre) {
        if (interrupteur->isDark() != sombre) {
            const QSignalBlocker bloque(interrupteur);
            interrupteur->setDark(sombre, true);
        }
    });
}

QString ThemeGlobal::feuilleOriginale(const QWidget *w)
{
    if (!w)
        return QString();
    const QVariant origine = w->property("_themeOrig");
    return origine.isValid() ? origine.toString() : w->styleSheet();
}

namespace {
QColor convertir(const QString &hex, const Table &table)
{
    if (!ThemeGlobal::sombre())
        return QColor(hex);
    const auto trouve = table.constFind(hex.toLower());
    if (trouve == table.cend())
        return QColor(hex);
    QColor c(QString::fromLatin1(trouve->hex));
    c.setAlpha(trouve->alpha);
    return c;
}
} // namespace

QColor ThemeGlobal::texte(const QString &hexClair) { return convertir(hexClair, textesSombres()); }
QColor ThemeGlobal::fond(const QString &hexClair)  { return convertir(hexClair, fondsSombres()); }
QColor ThemeGlobal::trait(const QString &hexClair) { return convertir(hexClair, bordsSombres()); }
QColor ThemeGlobal::adapter(const QColor &couleurClaire)
{
    return convertir(couleurClaire.name(QColor::HexRgb), textesSombres());
}

QPalette ThemeGlobal::paletteClaire()
{
    // valeurs de la palette claire standard de Fusion (voir Employes/themeclair.cpp)
    QPalette p;
    p.setColor(QPalette::Window, QColor(239, 239, 239));
    p.setColor(QPalette::WindowText, Qt::black);
    p.setColor(QPalette::Base, Qt::white);
    p.setColor(QPalette::AlternateBase, QColor(247, 247, 247));
    p.setColor(QPalette::ToolTipBase, QColor(255, 255, 220));
    p.setColor(QPalette::ToolTipText, Qt::black);
    p.setColor(QPalette::Text, Qt::black);
    p.setColor(QPalette::Button, QColor(239, 239, 239));
    p.setColor(QPalette::ButtonText, Qt::black);
    p.setColor(QPalette::BrightText, Qt::white);
    p.setColor(QPalette::Link, QColor(0, 0, 255));
    p.setColor(QPalette::Highlight, QColor(48, 140, 198));
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::PlaceholderText, QColor(0, 0, 0, 128));
    p.setColor(QPalette::Disabled, QPalette::WindowText, QColor(120, 120, 120));
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(120, 120, 120));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(120, 120, 120));
    return p;
}

QPalette ThemeGlobal::paletteSombre()
{
    QPalette p;
    p.setColor(QPalette::Window,          QColor("#111823"));
    p.setColor(QPalette::WindowText,      QColor("#e3e9f0"));
    p.setColor(QPalette::Base,            QColor("#1a2433"));
    p.setColor(QPalette::AlternateBase,   QColor("#1e2a3a"));
    p.setColor(QPalette::Text,            QColor("#e3e9f0"));
    p.setColor(QPalette::Button,          QColor("#1a2433"));
    p.setColor(QPalette::ButtonText,      QColor("#e3e9f0"));
    p.setColor(QPalette::BrightText,      Qt::white);
    p.setColor(QPalette::ToolTipBase,     QColor("#1a2433"));
    p.setColor(QPalette::ToolTipText,     QColor("#e3e9f0"));
    p.setColor(QPalette::PlaceholderText, QColor("#7d8a99"));
    p.setColor(QPalette::Link,            QColor("#8fb8e8"));
    p.setColor(QPalette::Highlight,       QColor("#2f5f9a"));
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#5b6776"));
    p.setColor(QPalette::Disabled, QPalette::Text,       QColor("#5b6776"));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#5b6776"));
    return p;
}

QString ThemeGlobal::transformer(const QString &qss, const QWidget *w) const
{
    if (qss.trimmed().isEmpty())
        return qss;

    // feuille sans accolades : simples déclarations, appliquées au widget lui-même
    if (!qss.contains(QLatin1Char('{')))
        return transformerCorps(qss, m_sombre, w && !w->isWindow());

    QString sortie;
    int i = 0;
    const int n = qss.size();
    while (i < n) {
        const int ouvre = qss.indexOf(QLatin1Char('{'), i);
        const int ferme = ouvre < 0 ? -1 : qss.indexOf(QLatin1Char('}'), ouvre);
        if (ouvre < 0 || ferme < 0) {
            sortie += qss.mid(i);
            break;
        }
        const QString selecteur = qss.mid(i, ouvre - i);
        const QString corps = qss.mid(ouvre + 1, ferme - ouvre - 1);
        sortie += selecteur + QLatin1Char('{') + transformerCorps(corps, m_sombre, !selecteurOpaque(selecteur))
                  + QLatin1Char('}');
        i = ferme + 1;
    }
    return sortie;
}

void ThemeGlobal::inspecter(QWidget *w)
{
    if (m_enCours || !w || w->property("themeGeree").toBool())
        return;

    const QString courante = w->styleSheet();
    if (courante.isEmpty()) {
        if (w->property("_themeOrig").isValid()) {
            w->setProperty("_themeOrig", QVariant());
            w->setProperty("_themeApp", QVariant());
        }
        return;
    }
    const QString appliquee = w->property("_themeApp").toString();
    if (courante == appliquee)
        return;

    // nouvelle feuille posée par le module : retrouver l'original (feuille déjà transformée par nos soins,
    // ou ancienne feuille à laquelle le module a ajouté des règles)
    QString original = courante;
    const auto connue = m_memoire.constFind(courante);
    if (connue != m_memoire.cend())
        original = connue.value();
    else if (!appliquee.isEmpty() && courante.startsWith(appliquee))
        original = w->property("_themeOrig").toString() + courante.mid(appliquee.size());

    const QString transformee = transformer(original, w);
    w->setProperty("_themeOrig", original);
    w->setProperty("_themeApp", transformee);
    if (transformee != original)
        m_memoire.insert(transformee, original);
    if (transformee != courante) {
        m_enCours = true;
        w->setStyleSheet(transformee);
        m_enCours = false;
    }
}

bool ThemeGlobal::eventFilter(QObject *objet, QEvent *evenement)
{
    switch (evenement->type()) {
    case QEvent::StyleChange:
    case QEvent::Polish:
    case QEvent::Show:
        if (objet->isWidgetType())
            inspecter(static_cast<QWidget *>(objet));
        break;
    default:
        break;
    }
    return false;
}

void ThemeGlobal::appliquer()
{
    const QList<QWidget *> widgets = QApplication::allWidgets();
    for (QWidget *w : widgets)
        w->setUpdatesEnabled(false);

    qApp->setPalette(m_sombre ? paletteSombre() : paletteClaire());

    m_enCours = true;
    if (!m_appOriginale.isNull())
        qApp->setStyleSheet(transformer(m_appOriginale, nullptr));
    m_enCours = false;

    for (QWidget *w : widgets) {
        if (w->property("themeGeree").toBool() || w->styleSheet().isEmpty())
            continue;
        inspecter(w);                                   // prend en compte une feuille posée sans que nous l'ayons vue
        const QString original = w->property("_themeOrig").toString();
        if (original.isEmpty())
            continue;
        const QString transformee = transformer(original, w);
        w->setProperty("_themeApp", transformee);
        if (transformee != original)
            m_memoire.insert(transformee, original);
        if (transformee != w->styleSheet()) {
            m_enCours = true;
            w->setStyleSheet(transformee);
            m_enCours = false;
        }
    }

    for (QWidget *w : widgets) {
        w->setUpdatesEnabled(true);
        w->update();
    }
}
