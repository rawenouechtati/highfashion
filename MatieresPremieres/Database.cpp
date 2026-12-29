#include "Database.h"
#include <QCollator>
#include <QDebug>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <algorithm>
#include <cmath>

// Liste de départ proposée dans la fiche matière (suggestions seulement : une catégorie n'existe en base
// que lorsqu'une matière l'utilise, car le modèle relationnel n'a pas de table CATEGORIE).
static const QStringList kStartCategories = {"Tissu", "Fil", "Bouton", "Fermeture", "Doublure"};

// Colonnes lues dans MATIERE_PREMIERE (dans cet ordre : voir readMaterial)
static const char *kMaterialColumns = "ID, NOM, CATEGORIE, FOURNISSEUR, QUANTITE, UNITE, SEUIL_ALERTE, PRIX_UNITAIRE";

// Préfixe des fournisseurs fictifs du jeu de démonstration
static const char *kDemoSupplierPrefix = "Fournisseur Demo";

// Les paramètres de connexion Oracle (DSN, utilisateur, mot de passe) sont dans la classe Connection.

static double round3(double v) { return std::round(v * 1000.0) / 1000.0; }

Database::Database(QObject *parent) : QObject(parent)
{
    conn_ = QString("gmp_%1").arg(reinterpret_cast<quintptr>(this));
}

Database::~Database()
{
    if (db_.isValid() && ownsConnection_) {
        if (db_.isOpen()) db_.close();
        db_ = QSqlDatabase();
        QSqlDatabase::removeDatabase(conn_);
    }
}

void Database::noteError(const QSqlQuery &q, const QString &sql) const
{
    lastError_ = q.lastError().text();
    qWarning().noquote() << "Erreur SQL :" << lastError_ << "|" << sql;
}

bool Database::run(QSqlQuery &q, const QString &sql) const
{
    const bool ok = sql.isEmpty() ? q.exec() : q.exec(sql);
    if (ok) lastError_.clear();
    else noteError(q, sql.isEmpty() ? q.lastQuery() : sql);
    return ok;
}

// Requête préparée : toutes les valeurs passent par des paramètres liés (jamais concaténées).
bool Database::exec(const QString &sql, const QVariantList &args) const
{
    QSqlQuery q(db_);
    if (!q.prepare(sql)) { noteError(q, sql); return false; }
    for (const QVariant &a : args) q.addBindValue(a);
    return run(q);
}

QString Database::defaultTarget() { return QStringLiteral("shared"); }

bool Database::open(const QString &target, QString *error)
{
    // ré-ouverture (ex. repli sur une base temporaire après un échec Oracle)
    if (db_.isValid() && ownsConnection_ && db_.isOpen()) db_.close();
    db_ = QSqlDatabase();
    if (ownsConnection_ && QSqlDatabase::contains(conn_)) QSqlDatabase::removeDatabase(conn_);
    ownsConnection_ = false;
    consumptionTables_ = -1;
    alertState_.clear();
    if (target.compare("shared", Qt::CaseInsensitive) == 0 || target.startsWith("odbc", Qt::CaseInsensitive)) {
        // SmartStitch possède la connexion Oracle par défaut ; le module l'emprunte et ne la ferme jamais.
        oracle_ = true;
        db_ = QSqlDatabase::database();
    } else {
        oracle_ = false;
        db_ = QSqlDatabase::addDatabase("QSQLITE", conn_);
        db_.setDatabaseName(target);
        ownsConnection_ = true;
    }
    if (!db_.isOpen() && !db_.open()) {
        if (error) *error = db_.lastError().text();
        qWarning().noquote() << "Connexion impossible :" << db_.lastError().text();
        return false;
    }
    if (!checkSchema()) {
        if (error) *error = oracle_
            ? "La table MATIERE_PREMIERE est introuvable ou illisible. Exécutez d'abord le script SQL de l'équipe "
              "(smartstitch_base_v7.sql) dans SQL Developer, connecté en SMARTSTITCH.\n" + lastError_
            : QString("Impossible de préparer la base temporaire.");
        return false;
    }
    // Base temporaire (SQLite) vide : on y met le jeu de démonstration. Jamais dans la base Oracle de l'équipe.
    if (!oracle_) {
        QSqlQuery q(db_);
        if (run(q, "SELECT COUNT(*) FROM MATIERE_PREMIERE") && q.next() && q.value(0).toInt() == 0) loadDemo();
    }
    syncAlerts();     // état de départ : les alertes déjà présentes à l'ouverture ne sont pas « nouvelles »
    return true;
}

// Oracle : la table doit déjà exister (créée par le script de l'équipe) — le programme ne crée AUCUNE table.
// SQLite : base jetable de secours / de test, on y crée la même table pour que le module puisse tourner.
bool Database::checkSchema()
{
    if (oracle_) {
        QSqlQuery q(db_);
        return run(q, "SELECT COUNT(*) FROM MATIERE_PREMIERE");
    }
    return exec("CREATE TABLE IF NOT EXISTS MATIERE_PREMIERE(ID INTEGER PRIMARY KEY AUTOINCREMENT, "
                "NOM TEXT NOT NULL, CATEGORIE TEXT NOT NULL, FOURNISSEUR TEXT NOT NULL, "
                "QUANTITE REAL NOT NULL DEFAULT 0 CHECK(QUANTITE>=0), UNITE TEXT NOT NULL, "
                "SEUIL_ALERTE REAL NOT NULL DEFAULT 0 CHECK(SEUIL_ALERTE>=0), "
                "PRIX_UNITAIRE REAL NOT NULL DEFAULT 0 CHECK(PRIX_UNITAIRE>=0), STATUT TEXT, "
                "FOURNISSEUR_CONTACT TEXT, FOURNISSEUR_TELEPHONE TEXT, FOURNISSEUR_EMAIL TEXT, "
                "UNIQUE(NOM, FOURNISSEUR))");
}

void Database::finishChange()
{
    const QVector<Alert> created = syncAlerts();
    emit changed();
    if (!created.isEmpty()) emit alertsCreated(created);
}

// ============================ matières ============================
static Material readMaterial(QSqlQuery &q)
{
    Material m;
    m.id = Stock::idLabel(q.value(0).toLongLong());     // ID numérique en base -> « MP-001 » à l'écran
    m.nom = q.value(1).toString();
    m.categorie = q.value(2).toString();
    m.fournisseur = q.value(3).toString();
    m.quantite = q.value(4).toDouble();
    m.unite = Stock::unitFromDb(q.value(5).toString());
    m.seuil = q.value(6).toDouble();
    m.prix = q.value(7).toDouble();
    return m;
}

QVector<Material> Database::materials() const
{
    QVector<Material> v;
    QSqlQuery q(db_);
    run(q, QString("SELECT %1 FROM MATIERE_PREMIERE ORDER BY ID").arg(kMaterialColumns));
    while (q.next()) v.push_back(readMaterial(q));
    return v;
}

bool Database::getMaterial(const QString &id, Material *out) const
{
    qlonglong n = 0;
    if (!Stock::idNumber(id, &n)) return false;
    QSqlQuery q(db_);
    q.prepare(QString("SELECT %1 FROM MATIERE_PREMIERE WHERE ID=?").arg(kMaterialColumns));
    q.addBindValue(Stock::dbId(n));
    if (!run(q) || !q.next()) return false;
    if (out) *out = readMaterial(q);
    return true;
}

bool Database::materialExists(const QString &id) const { return getMaterial(id, nullptr); }

// ============================ catégories ============================
QStringList Database::categories() const
{
    QStringList l;
    QSqlQuery q(db_);
    run(q, "SELECT DISTINCT CATEGORIE FROM MATIERE_PREMIERE WHERE CATEGORIE IS NOT NULL");
    while (q.next()) {
        const QString c = q.value(0).toString();
        if (!c.trimmed().isEmpty()) l << c;
    }
    QCollator coll;
    coll.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(l.begin(), l.end(), [&](const QString &a, const QString &b) { return coll.compare(a, b) < 0; });
    return l;
}

QStringList Database::categorySuggestions() const
{
    QStringList l = categories();
    for (const QString &c : kStartCategories)
        if (!l.contains(c, Qt::CaseInsensitive)) l << c;
    QCollator coll;
    coll.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(l.begin(), l.end(), [&](const QString &a, const QString &b) { return coll.compare(a, b) < 0; });
    return l;
}

int Database::categoryUsage(const QString &name) const
{
    QSqlQuery q(db_);
    q.prepare("SELECT COUNT(*) FROM MATIERE_PREMIERE WHERE CATEGORIE=?");
    q.addBindValue(name);
    return (run(q) && q.next()) ? q.value(0).toInt() : 0;
}

// Renommer une catégorie = mettre à jour la colonne CATEGORIE de toutes les matières concernées.
bool Database::renameCategory(const QString &oldName, const QString &newName)
{
    const bool ok = exec("UPDATE MATIERE_PREMIERE SET CATEGORIE=? WHERE CATEGORIE=?", {newName.trimmed(), oldName});
    if (ok) finishChange();
    return ok;
}

// ============================ fournisseurs ============================
QVector<Supplier> Database::suppliers() const
{
    QVector<Supplier> v;
    QSqlQuery q(db_);
    run(q, "SELECT FOURNISSEUR, MAX(FOURNISSEUR_CONTACT), MAX(FOURNISSEUR_TELEPHONE), MAX(FOURNISSEUR_EMAIL) "
           "FROM MATIERE_PREMIERE WHERE FOURNISSEUR IS NOT NULL GROUP BY FOURNISSEUR ORDER BY FOURNISSEUR");
    while (q.next())
        v.push_back({q.value(0).toString(), q.value(1).toString(), q.value(2).toString(), q.value(3).toString()});
    return v;
}

QStringList Database::supplierNames() const
{
    QStringList l;
    for (const Supplier &s : suppliers()) l << s.nom;
    return l;
}

Supplier Database::supplierInfo(const QString &name) const
{
    Supplier s;
    s.nom = name;
    QSqlQuery q(db_);
    q.prepare("SELECT MAX(FOURNISSEUR_CONTACT), MAX(FOURNISSEUR_TELEPHONE), MAX(FOURNISSEUR_EMAIL) "
              "FROM MATIERE_PREMIERE WHERE FOURNISSEUR=?");
    q.addBindValue(name);
    if (run(q) && q.next()) {
        s.contact = q.value(0).toString();
        s.telephone = q.value(1).toString();
        s.email = q.value(2).toString();
    }
    return s;
}

int Database::supplierUsage(const QString &name) const
{
    QSqlQuery q(db_);
    q.prepare("SELECT COUNT(*) FROM MATIERE_PREMIERE WHERE FOURNISSEUR=?");
    q.addBindValue(name);
    return (run(q) && q.next()) ? q.value(0).toInt() : 0;
}

// ============================ entrées / sorties ============================
// Pas d'historique : le mouvement modifie directement MATIERE_PREMIERE.QUANTITE (et STATUT).
Stock::Errors Database::recordMovement(const QString &materialId, const QString &type, const QString &qtyText,
                                       Movement *out)
{
    Stock::Errors e;
    Material m;
    const bool found = getMaterial(materialId, &m);
    if (!found) e["materialId"] = "Choisissez une matière première.";
    if (type != "Entrée" && type != "Sortie") e["type"] = "Type de mouvement invalide.";

    double q = 0;
    if (!Stock::parseNum(qtyText, &q)) e["quantite"] = "La quantité est obligatoire (nombre).";
    else if (q <= 0) e["quantite"] = "La quantité doit être supérieure à zéro.";
    else if (found && Stock::isIntUnit(m.unite) && q != std::floor(q))
        e["quantite"] = "Cette unité n'accepte que des quantités entières.";
    else if (found && type == "Sortie" && q > m.quantite + 1e-9)   // jamais de stock négatif
        e["quantite"] = QString("Stock insuffisant : disponible %1 %2.").arg(Stock::fmtNum(m.quantite), m.unite);
    else if (found && type == "Entrée" && m.quantite + q > 99999999999.0)
        e["quantite"] = "Quantité trop grande.";
    if (!e.isEmpty()) return e;

    qlonglong id = 0;
    Stock::idNumber(m.id, &id);
    const double newQty = round3(type == "Entrée" ? m.quantite + q : m.quantite - q);
    if (!exec("UPDATE MATIERE_PREMIERE SET QUANTITE=?, STATUT=? WHERE ID=?",
              {newQty, Stock::statusOf(newQty, m.seuil), Stock::dbId(id)})) {
        e["quantite"] = "Erreur de base de données.";
        return e;
    }
    if (out) {
        out->materialId = m.id; out->nom = m.nom; out->unite = m.unite;
        out->type = type; out->quantite = q;
    }
    finishChange();
    return e;
}

// Consommation = matière utilisée par les services démarrés pendant la fenêtre (UTILISER ⋈ SERVICE).
double Database::consumedSum(const QString &materialId, int windowDays) const
{
    if (consumptionTables_ < 0) {   // base de secours SQLite : pas de tables de l'équipe, donc rien à compter
        QSqlQuery t(db_);
        consumptionTables_ = (t.exec("SELECT COUNT(*) FROM UTILISER") && t.exec("SELECT COUNT(*) FROM SERVICE")) ? 1 : 0;
    }
    if (consumptionTables_ == 0) return 0.0;
    qlonglong id = 0;
    if (!Stock::idNumber(materialId, &id)) return 0.0;
    const QDate today = QDate::currentDate();
    QSqlQuery q(db_);
    q.prepare("SELECT COALESCE(SUM(u.QUANTITE_UTILISEE),0) FROM UTILISER u JOIN SERVICE s ON s.ID=u.ID_SERVICE "
              "WHERE u.ID_MATIERE=? AND s.DATE_DEBUT>=? AND s.DATE_DEBUT<=?");
    q.addBindValue(Stock::dbId(id));
    q.addBindValue(today.addDays(-(windowDays - 1)));
    q.addBindValue(today);
    return (run(q) && q.next()) ? round3(q.value(0).toDouble()) : 0.0;
}

// ============================ alertes ============================
// Une alerte par matière en stock faible ou en rupture, calculée à partir de QUANTITE et SEUIL_ALERTE.
// Sa « signature » (statut|quantité|seuil) décrit la situation : tant qu'elle ne change pas, aucune nouvelle
// notification n'est émise ; si elle change, la matière est signalée de nouveau ; si la matière sort de
// l'alerte, l'alerte disparaît. Rien n'est enregistré en base.
QVector<Alert> Database::liveAlerts() const
{
    QVector<Alert> v;
    for (const Material &m : materials()) {
        const QString st = Stock::statusOf(m.quantite, m.seuil);
        if (st == Stock::Disponible) continue;
        Alert a;
        a.materialId = m.id; a.nom = m.nom; a.statut = st; a.unite = m.unite;
        a.quantite = m.quantite; a.seuil = m.seuil;
        a.signature = QString("%1|%2|%3").arg(st).arg(m.quantite, 0, 'g', 12).arg(m.seuil, 0, 'g', 12);
        a.date = QDate::currentDate();
        v.push_back(a);
    }
    QCollator coll;
    coll.setCaseSensitivity(Qt::CaseInsensitive);
    std::stable_sort(v.begin(), v.end(), [&](const Alert &a, const Alert &b) {
        const int ra = a.statut == Stock::Rupture ? 0 : 1, rb = b.statut == Stock::Rupture ? 0 : 1;
        if (ra != rb) return ra < rb;
        return coll.compare(a.nom, b.nom) < 0;
    });
    return v;
}

QVector<Alert> Database::syncAlerts()
{
    QVector<Alert> created;
    QMap<QString, QPair<QString, QDate>> next;
    for (const Alert &a : liveAlerts()) {
        const auto old = alertState_.value(a.materialId);
        if (old.first != a.signature) created.push_back(a);        // nouvelle situation : nouvelle alerte
        next.insert(a.materialId, {a.signature, old.first == a.signature ? old.second : a.date});
    }
    alertState_ = next;
    return created;
}

QVector<Alert> Database::alerts() const
{
    QVector<Alert> v = liveAlerts();
    for (Alert &a : v) {
        const auto old = alertState_.value(a.materialId);
        if (old.first == a.signature && old.second.isValid()) a.date = old.second;   // date de début de l'alerte
    }
    return v;
}

int Database::alertCount() const { return liveAlerts().size(); }

void Database::refreshAlerts() { finishChange(); }

// ============================ statistiques ============================
Stats Database::stats() const
{
    Stats s;
    QMap<QString, CategoryStat> cats;
    const QStringList order = categories();
    const QVector<Material> mats = materials();
    s.refs = mats.size();
    for (const Material &m : mats) {
        const QString st = Stock::statusOf(m.quantite, m.seuil);
        s.byUnit[m.unite] = round3(s.byUnit.value(m.unite) + m.quantite);
        if (st == Stock::StockFaible) s.low++;
        if (st == Stock::Rupture) s.out++;
        s.totalValue += Stock::valueOf(m);
        CategoryStat &c = cats[m.categorie];
        c.categorie = m.categorie;
        c.refs++;
        c.value += Stock::valueOf(m);
        c.units[m.unite] = round3(c.units.value(m.unite) + m.quantite);
        if (st != Stock::Disponible) s.replenish.push_back(m);
    }
    for (const QString &name : order)
        if (cats.contains(name)) s.byCategory.push_back(cats.take(name));
    for (const CategoryStat &c : cats) s.byCategory.push_back(c);   // matières sans catégorie renseignée
    std::sort(s.replenish.begin(), s.replenish.end(), [](const Material &a, const Material &b) {
        if (Stock::statusRank(a) != Stock::statusRank(b)) return Stock::statusRank(a) < Stock::statusRank(b);
        return (a.seuil - a.quantite) > (b.seuil - b.quantite);
    });
    return s;
}

// ============================ jeu de démonstration ============================
bool Database::isDemo() const
{
    QSqlQuery q(db_);
    q.prepare("SELECT COUNT(*) FROM MATIERE_PREMIERE WHERE FOURNISSEUR LIKE ?");
    q.addBindValue(QString("%1%").arg(kDemoSupplierPrefix));
    return run(q) && q.next() && q.value(0).toInt() > 0;
}

// Supprime les matières qui ne sont pas utilisées par un service (UTILISER référence MATIERE_PREMIERE :
// une matière utilisée ne peut pas disparaître). Retourne le nombre de matières conservées.
int Database::clearAll()
{
    if (consumptionTables_ < 0) {
        QSqlQuery t(db_);
        consumptionTables_ = (t.exec("SELECT COUNT(*) FROM UTILISER") && t.exec("SELECT COUNT(*) FROM SERVICE")) ? 1 : 0;
    }
    if (consumptionTables_ == 1)
        exec("DELETE FROM MATIERE_PREMIERE WHERE ID NOT IN (SELECT ID_MATIERE FROM UTILISER WHERE ID_MATIERE IS NOT NULL)");
    else
        exec("DELETE FROM MATIERE_PREMIERE");
    QSqlQuery q(db_);
    const int kept = (run(q, "SELECT COUNT(*) FROM MATIERE_PREMIERE") && q.next()) ? q.value(0).toInt() : 0;
    finishChange();
    return kept;
}

// Données de DÉMONSTRATION uniquement : fournisseurs et stocks fictifs. Ajoutées sans rien supprimer ;
// une matière déjà présente (même nom, même fournisseur) n'est pas dupliquée.
void Database::loadDemo()
{
    struct M { const char *nom, *cat, *sup; double q; const char *u; double seuil, prix; };
    const M mats[] = {
        {"Tissu coton blanc", "Tissu", "Fournisseur Demo Alpha", 120, "mètre", 30, 8.5},
        {"Tissu lin naturel", "Tissu", "Fournisseur Demo Beta", 18, "mètre", 25, 14},
        {"Fil polyester noir", "Fil", "Fournisseur Demo Alpha", 45, "bobine", 10, 2.25},
        {"Fil coton blanc", "Fil", "Fournisseur Demo Alpha", 8, "bobine", 10, 2},
        {"Bouton quatre trous", "Bouton", "Fournisseur Demo Gamma", 500, "pièce", 100, 0.12},
        {"Bouton métal", "Bouton", "Fournisseur Demo Gamma", 0, "pièce", 80, 0.35},
        {"Fermeture éclair courte", "Fermeture", "Fournisseur Demo Beta", 150, "pièce", 40, 0.9},
        {"Fermeture invisible longue", "Fermeture", "Fournisseur Demo Beta", 35, "pièce", 35, 1.2},
        {"Doublure satin", "Doublure", "Fournisseur Demo Alpha", 80, "mètre", 20, 5.75},
        {"Doublure viscose", "Doublure", "Fournisseur Demo Gamma", 12, "mètre", 20, 6.4}};
    db_.transaction();
    for (const M &m : mats) {
        QSqlQuery q(db_);
        q.prepare("SELECT COUNT(*) FROM MATIERE_PREMIERE WHERE NOM=? AND FOURNISSEUR=?");
        q.addBindValue(QString::fromUtf8(m.nom));
        q.addBindValue(QString::fromUtf8(m.sup));
        if (run(q) && q.next() && q.value(0).toInt() > 0) continue;
        const QString unite = Stock::unitToDb(QString::fromUtf8(m.u));
        exec("INSERT INTO MATIERE_PREMIERE (NOM, CATEGORIE, FOURNISSEUR, QUANTITE, UNITE, SEUIL_ALERTE, PRIX_UNITAIRE, STATUT) "
             "VALUES (?,?,?,?,?,?,?,?)",
             {QString::fromUtf8(m.nom), QString::fromUtf8(m.cat), QString::fromUtf8(m.sup), m.q, unite, m.seuil, m.prix,
              Stock::statusOf(m.q, m.seuil)});
    }
    db_.commit();
    finishChange();
}
