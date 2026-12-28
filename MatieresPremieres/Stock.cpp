#include "themeglobal.h"
#include "Stock.h"
#include <QRegularExpression>
#include <cmath>

namespace Stock {

QString statusOf(double q, double seuil)
{
    if (q <= 0) return Rupture;
    if (q <= seuil) return StockFaible;
    return Disponible;
}

int statusRank(const Material &m)
{
    const QString s = statusOf(m.quantite, m.seuil);
    return s == Rupture ? 0 : (s == StockFaible ? 1 : 2);
}

QString statusColor(const QString &s)
{
    if (ThemeGlobal::sombre())      // mode nuit : couleurs claires, lisibles sur fond sombre
        return s == Rupture ? "#FF7A6B" : (s == StockFaible ? "#F0CF6A" : "#7FD9A0");
    return s == Rupture ? "#8B1E2D" : (s == StockFaible ? "#7A5E1A" : "#4F7857");
}

QString statusTint(const QString &s)
{
    if (ThemeGlobal::sombre())
        return s == Rupture ? "#4A2326" : (s == StockFaible ? "#5A4A14" : "#1F4D33");
    return s == Rupture ? "#F4DFE2" : (s == StockFaible ? "#F5EBD5" : "#E1ECE4");
}

double valueOf(const Material &m) { return m.quantite * m.prix; }

QStringList defaultUnits()
{
    return {"mètre", "pièce", "bobine", "rouleau", "kg", "boîte", "paquet", "litre"};
}

bool isIntUnit(const QString &u)
{
    static const QStringList ints = {"pièce", "bobine", "rouleau", "boîte", "paquet"};
    return ints.contains(u);
}

QString unitToDb(const QString &u)
{
    static const QMap<QString, QString> map = {{"mètre", "metre"}, {"pièce", "piece"}, {"boîte", "boite"}};
    return map.value(u, u);
}

QString unitFromDb(const QString &u)
{
    static const QMap<QString, QString> map = {{"metre", "mètre"}, {"piece", "pièce"}, {"boite", "boîte"}};
    return map.value(u, u);
}

QVariant dbId(qlonglong n)
{
    if (n >= -2147483647LL && n <= 2147483647LL) return QVariant(int(n));
    return QVariant(QString::number(n));   // très grand identifiant : texte, converti par Oracle
}

QString idLabel(qlonglong n) { return QString("MP-%1").arg(n, 3, 10, QChar('0')); }

bool idNumber(const QString &label, qlonglong *out)
{
    static const QRegularExpression re("^(?:MP-)?(\\d{1,15})$", QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = re.match(label.trimmed());
    if (!m.hasMatch()) return false;
    if (out) *out = m.captured(1).toLongLong();
    return true;
}

static QString group(const QString &digits)
{
    QString out;
    const int n = digits.size();
    for (int i = 0; i < n; ++i) {
        out += digits[i];
        const int rest = n - i - 1;
        if (rest > 0 && rest % 3 == 0) out += ' ';
    }
    return out;
}

QString fmtNum(double n)
{
    const bool neg = n < 0;
    const double r = std::round(std::fabs(n) * 100.0) / 100.0;
    const QStringList p = QString::number(r, 'f', 2).split('.');
    QString dec = p.value(1);
    while (dec.endsWith('0')) dec.chop(1);
    QString res = group(p[0]) + (dec.isEmpty() ? QString() : "," + dec);
    return neg ? "-" + res : res;
}

QString fmtMoney(double n)
{
    const bool neg = n < 0;
    const QStringList p = QString::number(std::fabs(n), 'f', 3).split('.');
    const QString res = group(p[0]) + "," + p[1];
    return neg ? "-" + res : res;
}

QString fmtDate(const QDate &d) { return d.toString("dd/MM/yyyy"); }

QString normalize(const QString &s)
{
    const QString d = s.normalized(QString::NormalizationForm_D);
    QString out;
    for (const QChar &c : d)
        if (c.category() != QChar::Mark_NonSpacing) out += c;
    return out.toLower().trimmed();
}

bool parseNum(const QString &text, double *out)
{
    QString s = text.trimmed();
    s.replace(',', '.');
    s.remove(' ');
    if (s.isEmpty()) return false;
    bool ok = false;
    const double v = s.toDouble(&ok);
    if (!ok || !std::isfinite(v)) return false;
    if (out) *out = v;
    return true;
}

static bool checkNum(const QString &raw, const QString &required, const QString &negative, bool integer,
                     const QString &key, Errors &e, double *out)
{
    double v = 0;
    if (!parseNum(raw, &v)) { e[key] = required; return false; }
    if (v < 0) { e[key] = negative; return false; }
    if (v > 1e9) { e[key] = "Valeur trop grande."; return false; }
    if (integer && v != std::floor(v)) { e[key] = "Cette unité n'accepte que des quantités entières."; return false; }
    *out = v;
    return true;
}

bool isName(const QString &s)
{
    static const QRegularExpression re("^\\p{L}[\\p{L} '\u2019-]*$");
    return re.match(s.trimmed()).hasMatch();
}

bool isPhone(const QString &s)
{
    static const QRegularExpression re("^[0-9]{8,15}$");
    return re.match(s.trimmed()).hasMatch();
}

bool isEmail(const QString &s)
{
    static const QRegularExpression re(
        "^[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(\\.[A-Za-z0-9-]+)*\\.(com|tn|fr|net|org|edu|info|gov|de|uk|it|es)$",
        QRegularExpression::CaseInsensitiveOption);
    return re.match(s.trimmed()).hasMatch();
}

QString namePattern() { return QStringLiteral("[\\p{L} '\u2019-]*"); }

Errors validateMaterial(const RawMaterial &raw, bool isNew, bool idUsed, Material *out)
{
    Errors e;
    Material m;
    m.id = raw.id.trimmed();
    if (isNew) {
        static const QRegularExpression idRe("^[A-Za-z0-9_-]{1,20}$");
        if (m.id.isEmpty()) e["id"] = "L'ID est obligatoire.";
        else if (!idRe.match(m.id).hasMatch()) e["id"] = "ID invalide (lettres, chiffres, - et _ ; 20 caractères max).";
        else if (idUsed) e["id"] = "Cet ID existe déjà : il doit être unique.";
    }
    m.nom = raw.nom.trimmed();
    if (m.nom.isEmpty()) e["nom"] = "Le nom est obligatoire.";
    else if (m.nom.size() > 80) e["nom"] = "80 caractères maximum.";
    else if (!isName(m.nom)) e["nom"] = "Le nom ne doit contenir que des lettres.";

    m.categorie = raw.categorie.trimmed();
    if (m.categorie.isEmpty()) e["categorie"] = "La catégorie est obligatoire.";
    else if (m.categorie.size() > 40) e["categorie"] = "40 caractères maximum.";
    else if (!isName(m.categorie)) e["categorie"] = "La catégorie ne doit contenir que des lettres.";

    m.fournisseur = raw.fournisseur.trimmed();
    if (m.fournisseur.isEmpty()) e["fournisseur"] = "Le fournisseur est obligatoire.";
    else if (m.fournisseur.size() > 60) e["fournisseur"] = "60 caractères maximum.";
    else if (!isName(m.fournisseur)) e["fournisseur"] = "Le fournisseur ne doit contenir que des lettres.";

    m.unite = raw.unite;
    if (m.unite.isEmpty()) e["unite"] = "Choisissez une unité.";

    checkNum(raw.quantite, "La quantité est obligatoire (nombre).", "La quantité ne peut pas être négative.",
             isIntUnit(m.unite), "quantite", e, &m.quantite);
    checkNum(raw.seuil, "Le seuil d'alerte est obligatoire (nombre).", "Le seuil ne peut pas être négatif.",
             false, "seuil", e, &m.seuil);
    checkNum(raw.prix, "Le prix unitaire est obligatoire (nombre).", "Le prix ne peut pas être négatif.",
             false, "prix", e, &m.prix);

    if (out) *out = m;
    return e;
}

QString validateCategory(const QString &name, const QStringList &existing, const QString &ignore)
{
    const QString n = name.trimmed();
    if (n.isEmpty()) return "Le nom de la catégorie est obligatoire.";
    if (n.size() > 40) return "40 caractères maximum.";
    if (!isName(n)) return "Le nom ne doit contenir que des lettres.";
    for (const QString &c : existing)
        if (c != ignore && normalize(c) == normalize(n)) return "Cette catégorie existe déjà.";
    return QString();
}

Errors validateSupplier(const Supplier &s, const QStringList &names, const QString &ignore)
{
    Errors e;
    const QString n = s.nom.trimmed();
    if (n.isEmpty()) e["nom"] = "Le nom du fournisseur est obligatoire.";
    else if (n.size() > 60) e["nom"] = "60 caractères maximum.";
    else if (!isName(n)) e["nom"] = "Le nom ne doit contenir que des lettres.";
    else for (const QString &x : names)
        if (x != ignore && normalize(x) == normalize(n)) { e["nom"] = "Ce fournisseur existe déjà."; break; }
    if (!s.contact.trimmed().isEmpty() && !isName(s.contact))
        e["contact"] = "Le contact ne doit contenir que des lettres.";
    if (!s.telephone.trimmed().isEmpty() && !isPhone(s.telephone))
        e["telephone"] = "Le téléphone ne doit contenir que des chiffres (8 à 15).";
    if (!s.email.trimmed().isEmpty() && !isEmail(s.email))
        e["email"] = "E-mail invalide : exemple nom@domaine.com (ou .tn, .fr, .net, .org...).";
    return e;
}

Estimate estimate(const Material &m, double days, bool manual, double manualQty, const QString &per,
                  double historySum, int windowDays)
{
    Estimate r;
    r.material = m;
    r.manual = manual;
    if (!(days > 0)) { r.error = "Saisissez une période valide (supérieure à zéro)."; return r; }
    double daily = 0;
    if (manual) {
        if (manualQty < 0) { r.error = "Saisissez une consommation valide (nombre positif ou nul)."; return r; }
        const double div = per == "semaine" ? 7.0 : (per == "mois" ? 30.0 : 1.0);
        daily = manualQty / div;
    } else {
        if (historySum <= 0) {
            r.noHistory = true;
            r.error = QString("Aucun service n'a utilisé cette matière ces %1 derniers jours (table UTILISER). "
                              "Utilisez la saisie manuelle.").arg(windowDays);
            return r;
        }
        daily = historySum / windowDays;
        r.sum = historySum;
        r.windowDays = windowDays;
    }
    r.ok = true;
    r.daily = daily;
    r.days = days;
    r.need = daily * days;
    r.stock = m.quantite;
    r.diff = m.quantite - r.need;
    r.sufficient = r.diff >= 0;
    r.autonomy = daily > 0 ? m.quantite / daily : INFINITY;
    return r;
}

}  // namespace Stock
