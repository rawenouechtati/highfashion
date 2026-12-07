#include "Database.h"
#include "connection.h"
#include <QDebug>
#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <algorithm>
#include <cmath>

static const QStringList kDefaultCategories = {"Tissu", "Fil", "Bouton", "Fermeture", "Doublure"};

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

// Remplace (supprime puis insère) une ligne de la table meta : portable Oracle / SQLite.
bool Database::setMeta(const QString &key, const QString &value)
{
    return exec("DELETE FROM MP_META WHERE cle=?", {key}) && exec("INSERT INTO MP_META(cle,valeur) VALUES(?,?)", {key, value});
}

QString Database::defaultTarget() { return QStringLiteral("shared"); }

bool Database::open(const QString &target, QString *error)
{
    // ré-ouverture (ex. repli sur une base temporaire après un échec Oracle)
    if (db_.isValid() && ownsConnection_ && db_.isOpen()) db_.close();
    db_ = QSqlDatabase();
    if (ownsConnection_ && QSqlDatabase::contains(conn_)) QSqlDatabase::removeDatabase(conn_);
    ownsConnection_ = false;
    if (target.compare("shared", Qt::CaseInsensitive) == 0 || target.startsWith("odbc", Qt::CaseInsensitive)) {
        // HighFashion owns the default Oracle connection; the module borrows it and never closes it.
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
    if (!createTables()) {
        if (error) *error = oracle_
            ? "Initialisation des tables matière première impossible. Vérifiez les droits Oracle de smartstitch.\n" + lastError_
            : QString("Impossible de créer les tables de la base de données.");
        return false;
    }
    // Ne jamais injecter les données de démonstration dans la base Oracle partagée.
    QSqlQuery q(db_);
    run(q, "SELECT valeur FROM MP_META WHERE cle='initialised'");
    if (!q.next()) {
        if (oracle_) insertDefaultCategories();
        else loadDemo();
        setMeta("initialised", "1");
    }
    syncAlerts();
    return true;
}

bool Database::createTables()
{
    if (oracle_) {
        const QStringList tables = {"MP_CATEGORIES", "MP_SUPPLIERS", "MP_MATERIALS",
                                    "MP_MOVEMENTS", "MP_ALERTS", "MP_META"};
        QStringList missingTables = tables;
        for (const QString &table : tables) {
            QSqlQuery q(db_);
            if (q.exec(QString("SELECT COUNT(*) FROM %1").arg(table)))
                missingTables.removeAll(table);
            else
                lastError_ = q.lastError().text();
        }
        if (!missingTables.isEmpty()) {
            // Apply only missing CREATE TABLE statements. Existing tables and data are preserved.
            QFile setupScript(QStringLiteral(":/matieres/gestion_matieres_oracle.sql"));
            if (!setupScript.open(QIODevice::ReadOnly | QIODevice::Text)) {
                lastError_ = QStringLiteral("Ressource SQL introuvable : gestion_matieres_oracle.sql.");
                return false;
            }
            QString sql = QString::fromUtf8(setupScript.readAll());
            sql.remove(QRegularExpression(QStringLiteral("(?m)^\\s*--[^\\n]*(?:\\n|$)")));
            const QStringList statements = sql.split(';', Qt::SkipEmptyParts);
            for (const QString &statement : statements) {
                const QString command = statement.trimmed();
                if (command.isEmpty()) continue;
                const QRegularExpressionMatch match = QRegularExpression(
                    QStringLiteral("^CREATE\\s+TABLE\\s+([A-Z0-9_]+)\\b"),
                    QRegularExpression::CaseInsensitiveOption).match(command);
                if (!match.hasMatch()) continue;
                const QString table = match.captured(1).toUpper();
                if (!missingTables.contains(table)) continue;

                QSqlQuery q(db_);
                if (!q.exec(command)) {
                    lastError_ = q.lastError().text();
                    qWarning().noquote() << "Initialisation Oracle des matières échouée:" << lastError_
                                         << "|" << command.left(160);
                    return false;
                }
                missingTables.removeAll(table);
            }
            if (!missingTables.isEmpty()) {
                lastError_ = QStringLiteral("Installation incomplète. Tables non créées : %1")
                                 .arg(missingTables.join(", "));
                return false;
            }
        }

        // Oracle versions used by the team don't all support IDENTITY columns. Use regular
        // sequences instead, starting above any IDs already stored in a partially-created schema.
        const auto ensureSequence = [this](const QString &sequence, const QString &table) {
            QSqlQuery exists(db_);
            exists.prepare("SELECT COUNT(*) FROM USER_SEQUENCES WHERE SEQUENCE_NAME=?");
            exists.addBindValue(sequence);
            if (!exists.exec() || !exists.next()) {
                lastError_ = exists.lastError().text();
                return false;
            }
            if (exists.value(0).toInt() > 0) return true;

            QSqlQuery maxId(db_);
            if (!maxId.exec(QString("SELECT NVL(MAX(id),0)+1 FROM %1").arg(table)) || !maxId.next()) {
                lastError_ = maxId.lastError().text();
                return false;
            }
            const qlonglong firstId = qMax<qlonglong>(1, maxId.value(0).toLongLong());
            QSqlQuery create(db_);
            const QString statement = QString("CREATE SEQUENCE %1 START WITH %2 INCREMENT BY 1 NOCACHE")
                                          .arg(sequence).arg(firstId);
            if (!create.exec(statement)) {
                lastError_ = create.lastError().text();
                qWarning().noquote() << "Création de séquence impossible:" << lastError_ << "|" << statement;
                return false;
            }
            return true;
        };
        if (!ensureSequence("MP_SUPPLIERS_SEQ", "MP_SUPPLIERS") ||
            !ensureSequence("MP_MOVEMENTS_SEQ", "MP_MOVEMENTS"))
            return false;
        return true;
    }
    // SQLite (tests / base temporaire de secours)
    const QStringList ddl = {
        "CREATE TABLE IF NOT EXISTS MP_CATEGORIES(nom TEXT PRIMARY KEY COLLATE NOCASE)",
        "CREATE TABLE IF NOT EXISTS MP_SUPPLIERS(id INTEGER PRIMARY KEY AUTOINCREMENT, nom TEXT NOT NULL UNIQUE COLLATE NOCASE, contact TEXT, telephone TEXT, email TEXT)",
        "CREATE TABLE IF NOT EXISTS MP_MATERIALS(id TEXT PRIMARY KEY COLLATE NOCASE, nom TEXT NOT NULL, "
        "categorie TEXT NOT NULL, fournisseur_id INTEGER NOT NULL, quantite REAL NOT NULL CHECK(quantite>=0), "
        "unite TEXT NOT NULL, seuil REAL NOT NULL CHECK(seuil>=0), prix REAL NOT NULL CHECK(prix>=0))",
        "CREATE TABLE IF NOT EXISTS MP_MOVEMENTS(id INTEGER PRIMARY KEY AUTOINCREMENT, mov_date TEXT NOT NULL, "
        "material_id TEXT NOT NULL, nom TEXT, unite TEXT, type TEXT NOT NULL CHECK(type IN ('Entrée','Sortie')), "
        "quantite REAL NOT NULL CHECK(quantite>0), description TEXT)",
        "CREATE TABLE IF NOT EXISTS MP_ALERTS(material_id TEXT PRIMARY KEY COLLATE NOCASE, nom TEXT, statut TEXT, "
        "quantite REAL, unite TEXT, seuil REAL, signature TEXT, alert_date TEXT)",
        "CREATE TABLE IF NOT EXISTS MP_META(cle TEXT PRIMARY KEY, valeur TEXT)"};
    for (const QString &s : ddl)
        if (!exec(s)) return false;
    return true;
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
    m.id = q.value(0).toString();
    m.nom = q.value(1).toString();
    m.categorie = q.value(2).toString();
    m.fournisseur = q.value(3).toString();
    m.quantite = q.value(4).toDouble();
    m.unite = q.value(5).toString();
    m.seuil = q.value(6).toDouble();
    m.prix = q.value(7).toDouble();
    return m;
}

QVector<Material> Database::materials() const
{
    QVector<Material> v;
    QSqlQuery q(db_);
    run(q, "SELECT m.id,m.nom,m.categorie,s.nom,m.quantite,m.unite,m.seuil,m.prix FROM MP_MATERIALS m JOIN MP_SUPPLIERS s ON s.id=m.fournisseur_id ORDER BY m.id");
    while (q.next()) v.push_back(readMaterial(q));
    return v;
}

bool Database::getMaterial(const QString &id, Material *out) const
{
    QSqlQuery q(db_);
    q.prepare("SELECT m.id,m.nom,m.categorie,s.nom,m.quantite,m.unite,m.seuil,m.prix FROM MP_MATERIALS m JOIN MP_SUPPLIERS s ON s.id=m.fournisseur_id WHERE m.id=?");
    q.addBindValue(id);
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
    run(q, "SELECT nom FROM MP_CATEGORIES ORDER BY " + orderColumn());
    while (q.next()) l << q.value(0).toString();
    return l;
}

int Database::categoryUsage(const QString &name) const
{
    QSqlQuery q(db_);
    q.prepare("SELECT COUNT(*) FROM MP_MATERIALS WHERE categorie=?");
    q.addBindValue(name);
    return (run(q) && q.next()) ? q.value(0).toInt() : 0;
}

bool Database::addCategory(const QString &name)
{
    const bool ok = exec("INSERT INTO MP_CATEGORIES(nom) VALUES(?)", {name.trimmed()});
    if (ok) finishChange();
    return ok;
}

bool Database::renameCategory(const QString &oldName, const QString &newName)
{
    if (!db_.transaction()) return false;
    const bool ok = exec("UPDATE MP_CATEGORIES SET nom=? WHERE nom=?", {newName.trimmed(), oldName}) &&
                    exec("UPDATE MP_MATERIALS SET categorie=? WHERE categorie=?", {newName.trimmed(), oldName});
    if (!ok) { db_.rollback(); return false; }
    if (!db_.commit()) { lastError_ = db_.lastError().text(); db_.rollback(); return false; }
    finishChange();
    return true;
}

bool Database::deleteCategory(const QString &name)
{
    if (categoryUsage(name) > 0) return false;
    const bool ok = exec("DELETE FROM MP_CATEGORIES WHERE nom=?", {name});
    if (ok) finishChange();
    return ok;
}

// ============================ fournisseurs ============================
QVector<Supplier> Database::suppliers() const
{
    QVector<Supplier> v;
    QSqlQuery q(db_);
    run(q, "SELECT nom,contact,telephone,email,id FROM MP_SUPPLIERS ORDER BY id");
    while (q.next())
        v.push_back({q.value(0).toString(), q.value(1).toString(), q.value(2).toString(), q.value(3).toString(), q.value(4).toInt()});
    return v;
}

QStringList Database::supplierNames() const
{
    QStringList l;
    for (const Supplier &s : suppliers()) l << s.nom;
    return l;
}

int Database::supplierUsage(const QString &name) const
{
    QSqlQuery q(db_);
    q.prepare("SELECT COUNT(*) FROM MP_MATERIALS m JOIN MP_SUPPLIERS s ON s.id=m.fournisseur_id WHERE s.nom=?");
    q.addBindValue(name);
    return (run(q) && q.next()) ? q.value(0).toInt() : 0;
}

// ============================ mouvements ============================
QVector<Movement> Database::movements() const
{
    QVector<Movement> v;
    QSqlQuery q(db_);
    run(q, "SELECT id,mov_date,material_id,nom,unite,type,quantite,description FROM MP_MOVEMENTS ORDER BY mov_date DESC, id DESC");
    while (q.next()) {
        Movement m;
        m.id = q.value(0).toInt();
        m.date = q.value(1).toDate();   // DATE Oracle ou texte ISO SQLite
        m.materialId = q.value(2).toString();
        m.nom = q.value(3).toString();
        m.unite = q.value(4).toString();
        m.type = q.value(5).toString();
        m.quantite = q.value(6).toDouble();
        m.description = q.value(7).toString();
        v.push_back(m);
    }
    return v;
}

Stock::Errors Database::recordMovement(const QString &materialId, const QString &type, const QString &qtyText,
                                       const QDate &date, const QString &description, Movement *out)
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

    if (!date.isValid()) e["date"] = "Date invalide.";
    else if (date > QDate::currentDate()) e["date"] = "La date ne peut pas être dans le futur.";
    if (description.trimmed().size() > 200) e["description"] = "200 caractères maximum.";
    if (!e.isEmpty()) return e;

    const double newQty = round3(type == "Entrée" ? m.quantite + q : m.quantite - q);
    if (!db_.transaction()) { e["quantite"] = "Erreur de base de données."; return e; }
    const bool ok = exec("UPDATE MP_MATERIALS SET quantite=? WHERE id=?", {newQty, m.id}) &&
                    exec(oracle_
                             ? "INSERT INTO MP_MOVEMENTS(id,mov_date,material_id,nom,unite,type,quantite,description) VALUES(MP_MOVEMENTS_SEQ.NEXTVAL,?,?,?,?,?,?,?)"
                             : "INSERT INTO MP_MOVEMENTS(mov_date,material_id,nom,unite,type,quantite,description) VALUES(?,?,?,?,?,?,?)",
                         {date, m.id, m.nom, m.unite, type, q, description.trimmed()});   // id : séquence + trigger (Oracle)
    if (!ok) { db_.rollback(); e["quantite"] = "Erreur de base de données."; return e; }
    db_.commit();
    if (out) {
        out->date = date; out->materialId = m.id; out->nom = m.nom; out->unite = m.unite;
        out->type = type; out->quantite = q; out->description = description.trimmed();
    }
    finishChange();
    return e;
}

bool Database::getMovement(int id, Movement *out) const
{
    QSqlQuery q(db_);
    q.prepare("SELECT id,mov_date,material_id,nom,unite,type,quantite,description FROM MP_MOVEMENTS WHERE id=?");
    q.addBindValue(id);
    if (!run(q) || !q.next()) return false;
    if (out) {
        out->id = q.value(0).toInt();
        out->date = q.value(1).toDate();
        out->materialId = q.value(2).toString();
        out->nom = q.value(3).toString();
        out->unite = q.value(4).toString();
        out->type = q.value(5).toString();
        out->quantite = q.value(6).toDouble();
        out->description = q.value(7).toString();
    }
    return true;
}

// Stock de la matière une fois l'effet du mouvement « old » annulé.
static double undoEffect(double stock, const Movement &old)
{
    return round3(old.type == "Entrée" ? stock - old.quantite : stock + old.quantite);
}

Stock::Errors Database::updateMovement(int id, const QString &type, const QString &qtyText,
                                       const QDate &date, const QString &description)
{
    Stock::Errors e;
    Movement old;
    if (!getMovement(id, &old)) { e["materialId"] = "Ce mouvement n'existe plus."; return e; }
    Material m;
    if (!getMaterial(old.materialId, &m)) {
        e["materialId"] = "Modification impossible : la matière de ce mouvement a été supprimée.";
        return e;
    }
    if (type != "Entrée" && type != "Sortie") e["type"] = "Type de mouvement invalide.";

    const double base = undoEffect(m.quantite, old);      // stock sans ce mouvement
    double q = 0;
    if (!Stock::parseNum(qtyText, &q)) e["quantite"] = "La quantité est obligatoire (nombre).";
    else if (q <= 0) e["quantite"] = "La quantité doit être supérieure à zéro.";
    else if (Stock::isIntUnit(m.unite) && q != std::floor(q)) e["quantite"] = "Cette unité n'accepte que des quantités entières.";
    else if (base < -1e-9) e["quantite"] = "Modification impossible : le stock deviendrait négatif.";
    else if (type == "Sortie" && q > base + 1e-9)
        e["quantite"] = QString("Stock insuffisant : disponible %1 %2.").arg(Stock::fmtNum(base), m.unite);

    if (!date.isValid()) e["date"] = "Date invalide.";
    else if (date > QDate::currentDate()) e["date"] = "La date ne peut pas être dans le futur.";
    if (description.trimmed().size() > 200) e["description"] = "200 caractères maximum.";
    if (!e.isEmpty()) return e;

    const double newQty = round3(type == "Entrée" ? base + q : base - q);
    if (!db_.transaction()) { e["quantite"] = "Erreur de base de données."; return e; }
    const bool ok = exec("UPDATE MP_MATERIALS SET quantite=? WHERE id=?", {newQty, m.id}) &&
                    exec("UPDATE MP_MOVEMENTS SET mov_date=?, type=?, quantite=?, description=? WHERE id=?",
                         {date, type, q, description.trimmed(), id});
    if (!ok) { db_.rollback(); e["quantite"] = "Erreur de base de données."; return e; }
    db_.commit();
    finishChange();
    return e;
}

Stock::Errors Database::deleteMovement(int id)
{
    Stock::Errors e;
    Movement old;
    if (!getMovement(id, &old)) { e["materialId"] = "Ce mouvement n'existe plus."; return e; }
    Material m;
    const bool hasMaterial = getMaterial(old.materialId, &m);     // matière supprimée depuis : on retire juste la ligne
    double base = 0;
    if (hasMaterial) {
        base = undoEffect(m.quantite, old);
        if (base < -1e-9) {
            e["quantite"] = QString("Suppression impossible : le stock de « %1 » deviendrait négatif (%2 %3).")
                                .arg(m.nom, Stock::fmtNum(base), m.unite);
            return e;
        }
    }
    if (!db_.transaction()) { e["quantite"] = "Erreur de base de données."; return e; }
    bool ok = !hasMaterial || exec("UPDATE MP_MATERIALS SET quantite=? WHERE id=?", {base, m.id});
    ok = ok && exec("DELETE FROM MP_MOVEMENTS WHERE id=?", {id});
    if (!ok) { db_.rollback(); e["quantite"] = "Erreur de base de données."; return e; }
    db_.commit();
    finishChange();
    return e;
}

double Database::consumedSum(const QString &materialId, int windowDays) const
{
    const QDate today = QDate::currentDate();
    QSqlQuery q(db_);
    q.prepare("SELECT COALESCE(SUM(quantite),0) FROM MP_MOVEMENTS WHERE type='Sortie' AND material_id=? AND mov_date>=? AND mov_date<=?");
    q.addBindValue(materialId);
    q.addBindValue(today.addDays(-(windowDays - 1)));
    q.addBindValue(today);
    return (run(q) && q.next()) ? round3(q.value(0).toDouble()) : 0.0;
}

// ============================ alertes ============================
// Une alerte par matière en alerte. Sa « signature » (statut|quantité|seuil)
// décrit la situation : tant qu'elle ne change pas, aucune nouvelle alerte
// n'est créée. Si la situation change, l'alerte est remplacée. Si la matière
// sort de l'alerte, l'alerte disparaît.
QVector<Alert> Database::syncAlerts()
{
    QVector<Alert> created;
    QSet<QString> keep;
    for (const Material &m : materials()) {
        const QString st = Stock::statusOf(m.quantite, m.seuil);
        if (st == Stock::Disponible) continue;
        const QString sig = QString("%1|%2|%3").arg(st).arg(m.quantite, 0, 'g', 12).arg(m.seuil, 0, 'g', 12);
        keep.insert(m.id.toLower());
        QSqlQuery q(db_);
        q.prepare("SELECT signature FROM MP_ALERTS WHERE material_id=?");
        q.addBindValue(m.id);
        if (run(q) && q.next() && q.value(0).toString() == sig) continue;   // inchangée : pas de doublon
        exec("DELETE FROM MP_ALERTS WHERE material_id=?", {m.id});   // remplace l'alerte précédente (portable Oracle / SQLite)
        exec("INSERT INTO MP_ALERTS(material_id,nom,statut,quantite,unite,seuil,signature,alert_date) VALUES(?,?,?,?,?,?,?,?)",
             {m.id, m.nom, st, m.quantite, m.unite, m.seuil, sig, QDate::currentDate()});
        Alert a;
        a.materialId = m.id; a.nom = m.nom; a.statut = st; a.unite = m.unite;
        a.quantite = m.quantite; a.seuil = m.seuil; a.signature = sig; a.date = QDate::currentDate();
        created.push_back(a);
    }
    // supprime les alertes des matières qui ne sont plus en alerte
    QStringList stale;
    QSqlQuery q(db_);
    run(q, "SELECT material_id FROM MP_ALERTS");
    while (q.next())
        if (!keep.contains(q.value(0).toString().toLower())) stale << q.value(0).toString();
    for (const QString &id : stale) exec("DELETE FROM MP_ALERTS WHERE material_id=?", {id});
    return created;
}

QVector<Alert> Database::alerts() const
{
    QVector<Alert> v;
    QSqlQuery q(db_);
    run(q, "SELECT material_id,nom,statut,quantite,unite,seuil,signature,alert_date FROM MP_ALERTS "
           "ORDER BY CASE statut WHEN 'Rupture' THEN 0 ELSE 1 END, nom");
    while (q.next()) {
        Alert a;
        a.materialId = q.value(0).toString(); a.nom = q.value(1).toString(); a.statut = q.value(2).toString();
        a.quantite = q.value(3).toDouble(); a.unite = q.value(4).toString(); a.seuil = q.value(5).toDouble();
        a.signature = q.value(6).toString(); a.date = q.value(7).toDate();
        v.push_back(a);
    }
    return v;
}

int Database::alertCount() const
{
    QSqlQuery q(db_);
    return (run(q, "SELECT COUNT(*) FROM MP_ALERTS") && q.next()) ? q.value(0).toInt() : 0;
}

void Database::refreshAlerts() { finishChange(); }

// ============================ statistiques ============================
Stats Database::stats() const
{
    Stats s;
    QMap<QString, CategoryStat> cats;
    for (const QString &c : categories()) { CategoryStat cs; cs.categorie = c; cats.insert(c, cs); }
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
    for (const QString &name : order) s.byCategory.push_back(cats.take(name));
    for (const CategoryStat &c : cats) s.byCategory.push_back(c);   // catégories orphelines éventuelles
    std::sort(s.replenish.begin(), s.replenish.end(), [](const Material &a, const Material &b) {
        if (Stock::statusRank(a) != Stock::statusRank(b)) return Stock::statusRank(a) < Stock::statusRank(b);
        return (a.seuil - a.quantite) > (b.seuil - b.quantite);
    });
    return s;
}

// ============================ jeux de données ============================
bool Database::isDemo() const
{
    QSqlQuery q(db_);
    return run(q, "SELECT valeur FROM MP_META WHERE cle='demo'") && q.next() && q.value(0).toString() == "1";
}

void Database::insertDefaultCategories()
{
    const QStringList have = categories();
    for (const QString &c : kDefaultCategories)
        if (!have.contains(c, Qt::CaseInsensitive)) exec("INSERT INTO MP_CATEGORIES(nom) VALUES(?)", {c});
}

void Database::clearAll()
{
    db_.transaction();
    for (const char *t : {"MP_MATERIALS", "MP_SUPPLIERS", "MP_MOVEMENTS", "MP_ALERTS", "MP_CATEGORIES"})
        exec(QString("DELETE FROM %1").arg(t));
    insertDefaultCategories();
    setMeta("demo", "0");
    db_.commit();
    finishChange();
}

// Données de DÉMONSTRATION uniquement : fournisseurs et stocks fictifs.
void Database::loadDemo()
{
    db_.transaction();
    for (const char *t : {"MP_MATERIALS", "MP_SUPPLIERS", "MP_MOVEMENTS", "MP_ALERTS", "MP_CATEGORIES"})
        exec(QString("DELETE FROM %1").arg(t));
    insertDefaultCategories();
    for (const char *s : {"Fournisseur démo Alpha", "Fournisseur démo Bêta", "Fournisseur démo Gamma"})
        exec(oracle_
                 ? "INSERT INTO MP_SUPPLIERS(id,nom,contact,telephone,email) VALUES(MP_SUPPLIERS_SEQ.NEXTVAL,?, '', '', '')"
                 : "INSERT INTO MP_SUPPLIERS(nom,contact,telephone,email) VALUES(?, '', '', '')",
             {QString(s)});

    struct M { const char *id, *nom, *cat, *sup; double q; const char *u; double seuil, prix; };
    const M mats[] = {
        {"MP-001", "Tissu coton blanc", "Tissu", "Fournisseur démo Alpha", 120, "mètre", 30, 8.5},
        {"MP-002", "Tissu lin naturel", "Tissu", "Fournisseur démo Bêta", 18, "mètre", 25, 14},
        {"MP-003", "Fil polyester noir", "Fil", "Fournisseur démo Alpha", 45, "bobine", 10, 2.25},
        {"MP-004", "Fil coton blanc", "Fil", "Fournisseur démo Alpha", 8, "bobine", 10, 2},
        {"MP-005", "Bouton quatre trous", "Bouton", "Fournisseur démo Gamma", 500, "pièce", 100, 0.12},
        {"MP-006", "Bouton métal", "Bouton", "Fournisseur démo Gamma", 0, "pièce", 80, 0.35},
        {"MP-007", "Fermeture éclair courte", "Fermeture", "Fournisseur démo Bêta", 150, "pièce", 40, 0.9},
        {"MP-008", "Fermeture invisible longue", "Fermeture", "Fournisseur démo Bêta", 35, "pièce", 35, 1.2},
        {"MP-009", "Doublure satin", "Doublure", "Fournisseur démo Alpha", 80, "mètre", 20, 5.75},
        {"MP-010", "Doublure viscose", "Doublure", "Fournisseur démo Gamma", 12, "mètre", 20, 6.4}};
    for (const M &m : mats)
        exec("INSERT INTO MP_MATERIALS(id,nom,categorie,fournisseur_id,quantite,unite,seuil,prix) "
             "VALUES(?,?,?,(SELECT id FROM MP_SUPPLIERS WHERE nom=?),?,?,?,?)",
             {QString(m.id), QString(m.nom), QString(m.cat), QString(m.sup), m.q, QString(m.u), m.seuil, m.prix});

    struct H { const char *id; int daysAgo; const char *type; double q; };
    const H hist[] = {
        {"MP-001", 70, "Entrée", 250}, {"MP-001", 55, "Sortie", 40}, {"MP-001", 38, "Sortie", 35},
        {"MP-001", 21, "Sortie", 30}, {"MP-001", 9, "Sortie", 25}, {"MP-002", 60, "Entrée", 100},
        {"MP-002", 45, "Sortie", 30}, {"MP-002", 30, "Sortie", 28}, {"MP-002", 14, "Sortie", 24},
        {"MP-003", 50, "Sortie", 6}, {"MP-003", 25, "Sortie", 8}, {"MP-003", 6, "Sortie", 7},
        {"MP-004", 40, "Sortie", 9}, {"MP-004", 18, "Sortie", 8}, {"MP-004", 4, "Sortie", 6},
        {"MP-005", 33, "Sortie", 120}, {"MP-005", 12, "Sortie", 100},
        {"MP-006", 28, "Sortie", 90}, {"MP-006", 3, "Sortie", 60}};
    for (const H &h : hist) {
        Material m;
        getMaterial(QString(h.id), &m);
        exec(oracle_
                 ? "INSERT INTO MP_MOVEMENTS(id,mov_date,material_id,nom,unite,type,quantite,description) VALUES(MP_MOVEMENTS_SEQ.NEXTVAL,?,?,?,?,?,?,?)"
                 : "INSERT INTO MP_MOVEMENTS(mov_date,material_id,nom,unite,type,quantite,description) VALUES(?,?,?,?,?,?,?)",
             {QDate::currentDate().addDays(-h.daysAgo), m.id, m.nom, m.unite, QString(h.type), h.q,
              QString("Mouvement de démonstration")});
    }
    setMeta("demo", "1");
    db_.commit();
    finishChange();
}
