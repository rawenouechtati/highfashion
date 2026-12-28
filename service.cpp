#include "service.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QSqlDatabase>
#include <QDebug>
#include <QVector>
#include <QStringList>
#include <QDate>
#include <QMap>
#include <QtGlobal>
#include <QSettings>
#include <algorithm>

// ---------------------------------------------------------------------------
// Schéma Oracle (export1_corrige v5) :
//   SERVICE(ID, TYPE_SERVICE, DATE_DEBUT, DATE_FIN_PREVUE, TARIF, COUT_SERVICE,
//           ACOMPTE_VERSE, SOLDE_RESTANT, BENEFICE, STATUT, REFERENCE)
//   PASSER(ID_SERVICE, ID_CLIENT)  : lien Service-Client (géré ici)
//   ARTICLE.ID_SERVICE / EMPLOYE.ID_SERVICE : appartiennent aux modules Article / Employé,
//   donc la fiche ne les modifie pas.
// ID : généré par SERVICE_SEQ, jamais affiché.
// Référence (SRV-2026-0001) : colonne SERVICE.REFERENCE, UNIQUE (contrainte UQ_SERVICE_REFERENCE),
// générée à l'ajout à partir de l'ID. C'est la valeur unique visible dans le tableau.
// ---------------------------------------------------------------------------

// Référence lisible : SRV-<année de début>-<ID sur 4 chiffres> (unique car l'ID l'est)
static QString construireReference(int id, const QDate &debut)
{
    const int annee = debut.isValid() ? debut.year() : QDate::currentDate().year();
    return QString("SRV-%1-%2").arg(annee).arg(id, 4, 10, QChar('0'));
}

// La base écrit "Termine" (sans accent, contrainte CK_SERVICE_STATUT), l'interface "Terminé"
static QString statutVersDb(const QString &s)
{
    return s == QString::fromUtf8("Terminé") ? QString("Termine") : s;
}

static QString statutDepuisDb(const QString &s)
{
    return s == "Termine" ? QString::fromUtf8("Terminé") : s;
}

// Employe assigne : stocke LOCALEMENT (QSettings), cle = reference du service.
// La base Oracle n'est pas modifiee (aucune colonne ajoutee).
static QString employeAssigneLocal(const QString &reference)
{
    if (reference.isEmpty()) return QString();
    QSettings st("AtelierVintageCouture", "Services");
    return st.value("employe_assigne/" + reference).toString().trimmed();
}

static void enregistrerEmployeLocal(const QString &reference, const QString &employe)
{
    if (reference.isEmpty()) return;
    QSettings st("AtelierVintageCouture", "Services");
    if (employe.trimmed().isEmpty())
        st.remove("employe_assigne/" + reference);
    else
        st.setValue("employe_assigne/" + reference, employe.trimmed());
}

// Date de restitution REELLE : memorisee localement la premiere fois que le service passe a
// "Termine" (la base n'a pas de colonne pour ca), effacee s'il est rouvert.
static void memoriserFinReelle(const QString &reference, const QString &statut)
{
    if (reference.isEmpty()) return;
    QSettings st("AtelierVintageCouture", "Services");
    const QString cle = "date_fin_reelle/" + reference;
    if (statut == QString::fromUtf8("Terminé")) {
        if (!st.contains(cle))
            st.setValue(cle, QDate::currentDate().toString(Qt::ISODate));
    } else {
        st.remove(cle);
    }
}

static QDate finReelleLocale(const QString &reference)
{
    if (reference.isEmpty()) return QDate();
    QSettings st("AtelierVintageCouture", "Services");
    return QDate::fromString(st.value("date_fin_reelle/" + reference).toString(), Qt::ISODate);
}

// Caution : stockee LOCALEMENT (QSettings), cle = reference. Oracle n'est pas modifie.
static void enregistrerCautionLocale(const QString &reference, const QString &type, double caution)
{
    if (reference.isEmpty()) return;
    QSettings st("AtelierVintageCouture", "Services");
    if (type == "Location")
        st.setValue("caution/" + reference, caution);
    else
        st.remove("caution/" + reference);
}

static bool lireCautionLocale(const QString &reference, double &caution)
{
    if (reference.isEmpty()) return false;
    QSettings st("AtelierVintageCouture", "Services");
    if (!st.contains("caution/" + reference)) return false;
    caution = st.value("caution/" + reference).toDouble();
    return true;
}

static double arrondi2(double v) { return qRound(v * 100.0) / 100.0; }
static QString montant(double v) { return QString::number(v, 'f', 2) + " DT"; }

// Constructeur par défaut
Service::Service()
    : tarif(0), cout(0), acompte(0)
{}

// Constructeur avec paramètres
Service::Service(QString id, QString article, QString client, QString type, QString employe,
                 QDate debut, QDate fin, double tarif, double cout, double acompte, QString statut)
    : id(id), article(article), client(client), type(type), employe(employe), statut(statut),
    debut(debut), fin(fin), tarif(tarif), cout(cout), acompte(acompte)
{}

// Enregistre le client du service dans PASSER (remplace l'ancien lien)
static bool enregistrerClient(int idService, int idClient)
{
    QSqlQuery del;
    del.prepare("DELETE FROM passer WHERE id_service = :s");
    del.bindValue(":s", idService);
    if (!del.exec()) {
        qDebug() << "Erreur DELETE passer :" << del.lastError().text();
        return false;
    }
    if (idClient <= 0)
        return true;                       // client facultatif

    QSqlQuery ins;
    ins.prepare("INSERT INTO passer (id_service, id_client) VALUES (:s, :c)");
    ins.bindValue(":s", idService);
    ins.bindValue(":c", idClient);
    if (!ins.exec()) {
        qDebug() << "Erreur INSERT passer :" << ins.lastError().text();
        return false;
    }
    return true;
}

// Article du service : stocke LOCALEMENT (QSettings), cle = reference. Oracle n'est pas modifie.
static void enregistrerArticleLocal(const QString &reference, const QString &article)
{
    if (reference.isEmpty()) return;
    QSettings st("AtelierVintageCouture", "Services");
    st.setValue("article/" + reference, article);
}

static QString articleLocal(const QString &reference)
{
    if (reference.isEmpty()) return QString();
    QSettings st("AtelierVintageCouture", "Services");
    return st.value("article/" + reference).toString();
}

// 1. AJOUTER : ID pris dans SERVICE_SEQ, puis SERVICE + PASSER dans une même transaction
bool Service::ajouter()
{
    QSqlDatabase db = QSqlDatabase::database();
    QSqlQuery q;
    if (!q.exec("SELECT service_seq.NEXTVAL FROM dual") || !q.next()) {
        qDebug() << "Erreur SERVICE_SEQ :" << q.lastError().text();
        return false;
    }
    const int nouvelId = q.value(0).toInt();

    const QString nouvelleRef = construireReference(nouvelId, debut);

    db.transaction();
    QSqlQuery query;
    query.prepare("INSERT INTO service (id, reference, type_service, date_debut, date_fin_prevue, "
                  "tarif, cout_service, acompte_verse, solde_restant, benefice, statut) "
                  "VALUES (:id, :ref, :type, :debut, :fin, :tarif, :cout, :acompte, :solde, :benef, :statut)");
    query.bindValue(":id", nouvelId);
    query.bindValue(":ref", nouvelleRef);
    query.bindValue(":type", type);
    query.bindValue(":debut", debut);
    query.bindValue(":fin", fin);
    query.bindValue(":tarif", tarif);
    query.bindValue(":cout", cout);
    query.bindValue(":acompte", acompte);
    query.bindValue(":solde", tarif - acompte);
    query.bindValue(":benef", tarif - cout);
    query.bindValue(":statut", statutVersDb(statut));

    if (!query.exec()) {
        qDebug() << "Erreur INSERT :" << query.lastError().text();
        db.rollback();
        return false;
    }
    if (!enregistrerClient(nouvelId, idClient)) {
        db.rollback();
        return false;
    }
    if (!db.commit()) {
        qDebug() << "Erreur COMMIT :" << db.lastError().text();
        return false;
    }
    id = QString::number(nouvelId);
    reference = nouvelleRef;
    enregistrerEmployeLocal(reference, employe);
    enregistrerArticleLocal(reference, article);
    memoriserFinReelle(reference, statut);
    enregistrerCautionLocale(reference, type, caution);
    return true;
}

// 2. MODIFIER
bool Service::modifier()
{
    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();

    QSqlQuery query;
    query.prepare("UPDATE service SET type_service=:type, date_debut=:debut, date_fin_prevue=:fin, "
                  "tarif=:tarif, cout_service=:cout, acompte_verse=:acompte, "
                  "solde_restant=:solde, benefice=:benef, statut=:statut WHERE id=:id");
    query.bindValue(":type", type);
    query.bindValue(":debut", debut);
    query.bindValue(":fin", fin);
    query.bindValue(":tarif", tarif);
    query.bindValue(":cout", cout);
    query.bindValue(":acompte", acompte);
    query.bindValue(":solde", tarif - acompte);
    query.bindValue(":benef", tarif - cout);
    query.bindValue(":statut", statutVersDb(statut));
    query.bindValue(":id", id.toInt());

    if (!query.exec()) {
        qDebug() << "Erreur UPDATE :" << query.lastError().text();
        db.rollback();
        return false;
    }
    if (!enregistrerClient(id.toInt(), idClient)) {
        db.rollback();
        return false;
    }
    if (!db.commit()) {
        qDebug() << "Erreur COMMIT :" << db.lastError().text();
        return false;
    }
    enregistrerEmployeLocal(reference, employe);
    enregistrerArticleLocal(reference, article);
    memoriserFinReelle(reference, statut);
    enregistrerCautionLocale(reference, type, caution);
    return true;           // la référence ne change jamais
}

// 3. SUPPRIMER : retire d'abord les liens PASSER / UTILISER (tables d'association)
//    Oracle refuse (ORA-02292) si un article ou un employé référence encore ce service.
bool Service::supprimer(QString id)
{
    QSqlDatabase db = QSqlDatabase::database();
    db.transaction();

    for (const char *table : {"passer", "utiliser"}) {
        QSqlQuery d;
        d.prepare(QString("DELETE FROM %1 WHERE id_service = :id").arg(table));
        d.bindValue(":id", id.toInt());
        if (!d.exec()) {
            qDebug() << "Erreur DELETE" << table << ":" << d.lastError().text();
            db.rollback();
            return false;
        }
    }

    QSqlQuery query;
    query.prepare("DELETE FROM service WHERE id = :id");
    query.bindValue(":id", id.toInt());
    if (!query.exec()) {
        qDebug() << "Erreur DELETE :" << query.lastError().text();
        db.rollback();
        return false;
    }
    return db.commit();
}

// 4. AFFICHER (QSqlQueryModel) : référence affichée, ID non affiché
QSqlQueryModel* Service::afficher()
{
    QSqlQueryModel* model = new QSqlQueryModel();
    model->setQuery("SELECT reference, type_service, date_debut, date_fin_prevue, tarif, "
                    "cout_service, acompte_verse, statut FROM service ORDER BY id");
    if (model->lastError().isValid())
        qDebug() << "Erreur afficher :" << model->lastError().text();

    model->setHeaderData(0, Qt::Horizontal, QObject::tr("Référence"));
    model->setHeaderData(1, Qt::Horizontal, QObject::tr("Type"));
    model->setHeaderData(2, Qt::Horizontal, QObject::tr("Début"));
    model->setHeaderData(3, Qt::Horizontal, QObject::tr("Fin"));
    model->setHeaderData(4, Qt::Horizontal, QObject::tr("Tarif"));
    model->setHeaderData(5, Qt::Horizontal, QObject::tr("Coût"));
    model->setHeaderData(6, Qt::Horizontal, QObject::tr("Acompte"));
    model->setHeaderData(7, Qt::Horizontal, QObject::tr("Statut"));
    return model;
}

// 5. CHARGER POUR LE QTableWidget
QVector<Service> Service::chargerDepuisDb()
{
    QVector<Service> liste;
    QSqlQuery q;
    if (!q.exec("SELECT s.id, s.type_service, s.date_debut, s.date_fin_prevue, s.tarif, "
                "s.cout_service, s.acompte_verse, s.statut, s.reference, "
                "(SELECT MIN(p.id_client) FROM passer p WHERE p.id_service = s.id) "
                "FROM service s ORDER BY s.id")) {
        qDebug() << "Erreur chargerDepuisDb :" << q.lastError().text();
        return liste;
    }
    while (q.next()) {
        Service s;
        const int idNum = q.value(0).toInt();
        s.id        = QString::number(idNum);
        s.type      = q.value(1).toString();
        s.debut     = q.value(2).toDate();
        s.fin       = q.value(3).toDate();
        s.tarif     = q.value(4).toDouble();
        s.cout      = q.value(5).toDouble();
        s.acompte   = q.value(6).toDouble();
        s.statut    = statutDepuisDb(q.value(7).toString());
        s.reference = q.value(8).toString();
        if (s.reference.isEmpty())                 // ancienne ligne sans référence : on la calcule
            s.reference = construireReference(idNum, s.debut);
        s.idClient  = q.value(9).toInt();          // NULL -> 0
        s.employe   = employeAssigneLocal(s.reference);   // employe assigne (stockage local)
        s.article   = articleLocal(s.reference);          // article (stockage local)
        double cautionStockee = 0;                         // caution (stockage local)
        if (lireCautionLocale(s.reference, cautionStockee))
            s.caution = cautionStockee;
        else if (s.type == "Location")
            s.caution = cautionParDefaut(s.tarif);
        liste.append(s);
    }
    return liste;
}

// 6. VALIDER (contrôle de saisie)
bool Service::valider(QString &erreur) const
{
    if (!debut.isValid() || !fin.isValid()) {
        erreur = "Les dates de début et de fin doivent être renseignées.";
        return false;
    }
    if (fin < debut) {
        erreur = "La date de fin doit être postérieure ou égale à la date de début.";
        return false;
    }
    if (tarif <= 0) {
        erreur = "Le tarif doit être strictement supérieur à 0.";
        return false;
    }
    if (cout < 0) {
        erreur = "Le coût ne peut pas être négatif.";
        return false;
    }
    if (acompte < 0) {
        erreur = "L'acompte ne peut pas être négatif.";
        return false;
    }
    if (caution < 0) {
        erreur = "La caution ne peut pas être négative.";
        return false;
    }
    if (acompte > tarif) {
        erreur = "L'acompte ne peut pas dépasser le tarif.";
        return false;
    }
    const QStringList typesValides = {
        "Location", "Restauration", "Nettoyage", "Authentification"
    };
    if (!typesValides.contains(type)) {
        erreur = "Le type doit être : Location, Restauration, Nettoyage ou Authentification.";
        return false;
    }
    const QStringList statutsValides = {
        "En cours", "En attente", QString::fromUtf8("Terminé"), "En retard"
    };
    if (!statutsValides.contains(statut)) {
        erreur = "Le statut doit être : En cours, En attente, Terminé ou En retard.";
        return false;
    }
    erreur.clear();
    return true;
}

// 7. EXISTE
bool Service::existe(const QString &id)
{
    QSqlQuery q;
    q.prepare("SELECT COUNT(*) FROM service WHERE id = :id");
    q.bindValue(":id", id.toInt());
    if (!q.exec()) {
        qDebug() << "Erreur existe :" << q.lastError().text();
        return false;
    }
    return q.next() && q.value(0).toInt() > 0;
}

// 8. LISTES POUR LES COMBOBOX (la vue ne contient aucune requête SQL)
static QStringList lireListe(const QString &sql)
{
    QStringList l;
    QSqlQuery q;
    if (!q.exec(sql)) {
        qDebug() << "Erreur liste :" << sql << q.lastError().text();
        return l;
    }
    while (q.next()) {
        const QString v = q.value(0).toString().trimmed();
        if (!v.isEmpty())
            l << v;
    }
    return l;
}

QStringList Service::listerArticles()
{
    return lireListe("SELECT nom FROM article ORDER BY nom");
}

ListeChoix Service::listerClients()
{
    ListeChoix l;
    QSqlQuery q;
    if (!q.exec("SELECT id, TRIM(prenom || ' ' || nom) FROM client ORDER BY nom, prenom")) {
        qDebug() << "Erreur listerClients :" << q.lastError().text();
        return l;
    }
    while (q.next())
        l.append({q.value(0).toInt(), q.value(1).toString().trimmed()});
    return l;
}

QStringList Service::listerEmployes()
{
    return lireListe("SELECT TRIM(prenom || ' ' || nom) FROM employe ORDER BY nom, prenom");
}

// 9. ALERTES INTELLIGENTES
//    Niveau 0 = urgent, 1 = a surveiller, 2 = information.
//    Matieres : table UTILISER(id_service, id_matiere, quantite) et MATIERE_PREMIERE(id, nom, quantite)
//    -> ADAPTER les noms de colonnes a votre schema Oracle si besoin.
QVector<AlerteService> Service::genererAlertes() const
{
    QVector<AlerteService> a;
    const QDate auj    = QDate::currentDate();
    const bool termine = (statut == QString::fromUtf8("Terminé"));
    const double solde = tarif - acompte;
    const double benef = tarif - cout;

    // ---- URGENT ----
    if (!termine && fin.isValid() && fin < auj)
        a.append({0, QString("%1 dépasse la date prévue de %2 jour(s)")
                         .arg(reference).arg(fin.daysTo(auj))});

    if (benef < 0)
        a.append({0, QString("Perte : le coût dépasse le tarif de %1 DT").arg(-benef, 0, 'f', 2)});

    if (!termine && !id.isEmpty()) {
        QSqlQuery q;
        q.prepare("SELECT m.nom, m.quantite, u.quantite_utilisee "
                  "FROM utiliser u JOIN matiere_premiere m ON m.id = u.id_matiere "
                  "WHERE u.id_service = :id AND m.quantite < u.quantite_utilisee");
        q.bindValue(":id", id.toInt());
        if (q.exec()) {
            while (q.next())
                a.append({0, QString("%1 : besoin %2, reste %3")
                                 .arg(q.value(0).toString())
                                 .arg(q.value(2).toDouble()).arg(q.value(1).toDouble())});
        } else {
            qDebug() << "Erreur alerte matière :" << q.lastError().text();
        }
    }

    // ---- A SURVEILLER ----
    if (!termine && fin.isValid()) {
        const int j = auj.daysTo(fin);
        if (j == 0)
            a.append({1, "Échéance aujourd'hui"});
        else if (j > 0 && j <= 2)
            a.append({1, QString("Échéance dans %1 jour(s)").arg(j)});
    }
    if (termine && solde > 0)
        a.append({1, QString("Le client doit encore %1 DT : ne pas remettre l'article")
                         .arg(solde, 0, 'f', 2)});
    if (tarif > 0 && benef >= 0 && benef < 0.10 * tarif)
        a.append({1, "Marge faible (moins de 10 % du tarif)"});

    // ---- INFORMATION ----
    if (termine)
        a.append({2, "Service terminé : prévenir le client que son article est prêt"});
    if (statut == "En cours" && acompte <= 0)
        a.append({2, "Aucun acompte versé pour un service en cours"});

    std::stable_sort(a.begin(), a.end(),
                     [](const AlerteService &x, const AlerteService &y) { return x.niveau < y.niveau; });
    return a;
}

// 10. CHARGE PAR EMPLOYE (jauges du Planning)
//     Un service non termine occupe son employe de DATE_DEBUT a DATE_FIN_PREVUE
//     (jusqu'a aujourd'hui s'il est en retard).
QVector<ChargeEmploye> Service::chargeParEmploye(const QVector<Service> &services,
                                                 const QDate &jour,
                                                 const QStringList &employes)
{
    QMap<QString, ChargeEmploye> m;
    for (const QString &nom : employes) {
        ChargeEmploye c;
        c.nom = nom;
        m.insert(nom, c);
    }
    const QDate auj = QDate::currentDate();
    for (const Service &s : services) {
        if (s.employe.isEmpty() || s.statut == QString::fromUtf8("Terminé"))
            continue;
        if (!s.debut.isValid() || !s.fin.isValid())
            continue;
        const QDate finEff = (s.statut == "En retard") ? qMax(s.fin, auj) : s.fin;
        if (jour < s.debut || jour > finEff)
            continue;
        ChargeEmploye &c = m[s.employe];     // cree l'entree si l'employe n'est plus dans la liste
        c.nom = s.employe;
        c.actifs++;
        if (s.statut == "En retard")
            c.enRetard++;
    }
    QVector<ChargeEmploye> r;
    for (auto it = m.cbegin(); it != m.cend(); ++it)
        r.append(it.value());
    std::stable_sort(r.begin(), r.end(), [](const ChargeEmploye &a, const ChargeEmploye &b) {
        return a.actifs != b.actifs ? a.actifs > b.actifs : a.nom < b.nom;
    });
    return r;
}

// 11. LIENS QUI BLOQUENT LA SUPPRESSION (lecture seule, aucune modification de la base)
bool Service::liensBloquants(const QString &id, int &employes, int &articles)
{
    employes = articles = 0;
    QSqlQuery q;
    q.prepare("SELECT (SELECT COUNT(*) FROM employe WHERE id_service = :e), "
              "(SELECT COUNT(*) FROM article WHERE id_service = :a) FROM dual");
    q.bindValue(":e", id.toInt());
    q.bindValue(":a", id.toInt());
    if (!q.exec() || !q.next()) {
        qDebug() << "Erreur liensBloquants :" << q.lastError().text();
        return false;
    }
    employes = q.value(0).toInt();
    articles = q.value(1).toInt();
    return true;
}

// 12. E-MAIL DU CLIENT (lecture seule)
// 12-bis. DETECTION D'ANOMALIES (controle qualite des donnees, calcul local)
//   - perte (cout > tarif), acompte > tarif, cout non renseigne
//   - tarif tres eloigne de la moyenne des services du meme type (< 50 % ou > 200 %)
//   - duree anormale : > 90 jours, ou tres differente de la duree moyenne du type
//   La comparaison au type n'a lieu qu'avec au moins 3 autres services du meme type.
QVector<AlerteService> Service::detecterAnomalies(const Service &s, const QVector<Service> &tous)
{
    QVector<AlerteService> a;

    if (s.tarif > 0 && s.cout > s.tarif)
        a.append({0, QString("Perte : le coût (%1) dépasse le tarif (%2).").arg(montant(s.cout), montant(s.tarif))});
    if (s.acompte > s.tarif + 0.005)
        a.append({0, QString("Acompte (%1) supérieur au tarif (%2).").arg(montant(s.acompte), montant(s.tarif))});

    // moyennes du type (hors ce service)
    int n = 0;
    double sommeTarif = 0, sommeDuree = 0;
    for (const Service &o : tous) {
        if (o.type != s.type || (!s.id.isEmpty() && o.id == s.id)) continue;
        if (o.tarif <= 0 || !o.debut.isValid() || !o.fin.isValid() || o.fin < o.debut) continue;
        ++n;
        sommeTarif += o.tarif;
        sommeDuree += o.debut.daysTo(o.fin);
    }

    if (n >= 3 && s.tarif > 0) {
        const double moy = sommeTarif / n;
        if (s.tarif < 0.5 * moy)
            a.append({1, QString("Tarif très inférieur à la moyenne : %1 contre %2 en moyenne pour « %3 » (%4 services comparés).")
                             .arg(montant(s.tarif), montant(moy), s.type).arg(n)});
        else if (s.tarif > 2.0 * moy)
            a.append({1, QString("Tarif très supérieur à la moyenne : %1 contre %2 en moyenne pour « %3 » (%4 services comparés).")
                             .arg(montant(s.tarif), montant(moy), s.type).arg(n)});
    }

    if (s.debut.isValid() && s.fin.isValid() && s.fin >= s.debut) {
        const int d = s.debut.daysTo(s.fin);
        if (d > 90) {
            a.append({1, QString("Durée anormale : %1 jours (plus de 90 jours).").arg(d)});
        } else if (n >= 3) {
            const double moyD = sommeDuree / n;
            if (d > 2.0 * moyD && d - moyD >= 5)
                a.append({1, QString("Durée anormalement longue : %1 jours contre %2 en moyenne pour « %3 ».")
                                 .arg(d).arg(moyD, 0, 'f', 1).arg(s.type)});
            else if (moyD >= 6 && d < 0.25 * moyD)
                a.append({1, QString("Durée anormalement courte : %1 jours contre %2 en moyenne pour « %3 ».")
                                 .arg(d).arg(moyD, 0, 'f', 1).arg(s.type)});
        }
    }

    if (s.tarif > 0 && s.cout <= 0)
        a.append({2, "Coût non renseigné : la marge ne peut pas être contrôlée."});

    std::stable_sort(a.begin(), a.end(),
                     [](const AlerteService &x, const AlerteService &y) { return x.niveau < y.niveau; });
    return a;
}

// 12a. CAUTION ET PENALITE DE RETARD (location) : calculs locaux, aucune ecriture dans Oracle
double Service::cautionParDefaut(double tarif)
{
    return tarif <= 0 ? 0.0 : arrondi2(tarif * TAUX_CAUTION);
}

PenaliteLocation Service::calculerPenalite(const Service &s, const QDate &retourReel)
{
    PenaliteLocation p;
    if (s.type != "Location")
        return p;
    p.applicable = true;
    p.termine = (s.statut == QString::fromUtf8("Terminé"));
    p.caution = qMax(0.0, s.caution);

    // Date de restitution : reelle si le service est termine, sinon aujourd'hui (le retard continue)
    QDate retour;
    if (retourReel.isValid())
        retour = retourReel;
    else if (p.termine) {
        retour = finReelleLocale(s.reference);
        if (!retour.isValid()) retour = s.fin;          // ancien service sans date reelle : pas de retard connu
    } else {
        retour = QDate::currentDate();
    }
    p.joursRetard = s.fin.isValid() ? qMax(0, s.fin.daysTo(retour)) : 0;

    p.penaliteJour = arrondi2(s.tarif * TAUX_PENALITE_JOUR);
    const double brut    = s.tarif * TAUX_PENALITE_JOUR * p.joursRetard;
    const double plafond = s.tarif * PLAFOND_PENALITE;
    p.plafonnee = brut > plafond + 0.005;
    p.penalite  = arrondi2(qMin(brut, plafond));
    p.retenue   = arrondi2(qMin(p.penalite, p.caution));
    p.cautionARendre = arrondi2(p.caution - p.retenue);
    p.resteAPayer    = arrondi2(p.penalite - p.retenue);
    return p;
}

// 12b. E-MAILS AU CLIENT (confirmation / rappel / retard)
ModeleMail Service::modeleMailAuto(const Service &s)
{
    const QDate auj = QDate::currentDate();
    const bool termine = (s.statut == QString::fromUtf8("Terminé"));
    const PenaliteLocation p = calculerPenalite(s);
    if (p.applicable && p.joursRetard > 0)
        return ModeleMail::Retard;
    if (!termine && s.fin.isValid()) {
        if (s.fin < auj)
            return ModeleMail::Retard;
        if (auj.daysTo(s.fin) <= 1)
            return ModeleMail::Rappel;
    }
    return ModeleMail::Confirmation;
}

void Service::composerMail(const Service &s, ModeleMail m, const QString &nomClient,
                           QString &sujet, QString &corps)
{
    if (m == ModeleMail::Auto)
        m = modeleMailAuto(s);
    const PenaliteLocation p = calculerPenalite(s);
    const QString ref  = s.reference.isEmpty() ? QString("(nouveau)") : s.reference;
    const QString fin  = s.fin.toString("dd/MM/yyyy");
    const QString salut = QString("Bonjour %1,\n\n").arg(nomClient.isEmpty() ? QString("cher client") : nomClient);
    const QString signature = "\n\nCordialement,\nAtelier Vintage Couture";

    // Rappel des regles de la location (reprises dans confirmation et rappel)
    QString regles;
    if (p.applicable)
        regles = QString("Conditions de la location : caution de %1. En cas de retard, une pénalité de %2 % du tarif "
                         "(%3) par jour est retenue sur la caution.")
                     .arg(montant(p.caution)).arg(TAUX_PENALITE_JOUR * 100.0, 0, 'f', 0).arg(montant(p.penaliteJour));

    if (m == ModeleMail::Confirmation) {
        sujet = "Atelier Vintage Couture - Confirmation de votre service " + ref;
        corps = salut + QString("Nous confirmons votre service %1 (%2).\n"
                                "Tarif : %3 - Acompte versé : %4 - Reste à payer : %5.\n"
                                "Date de fin prévue : %6.")
                            .arg(ref, s.type, montant(s.tarif), montant(s.acompte), montant(s.tarif - s.acompte), fin);
        if (!regles.isEmpty())
            corps += "\n\n" + regles;
        corps += signature;
    } else if (m == ModeleMail::Rappel) {
        const int j = QDate::currentDate().daysTo(s.fin);
        const QString quand = (j <= 0) ? "aujourd'hui" : "demain";
        sujet = "Atelier Vintage Couture - Rappel : restitution " + quand + " (" + ref + ")";
        corps = salut + QString("Nous vous rappelons que votre service %1 (%2) arrive à échéance %3 (%4).")
                            .arg(ref, s.type, quand, fin);
        if (!regles.isEmpty())
            corps += "\n\nMerci de rapporter l'article à temps pour récupérer votre caution en totalité.\n" + regles;
        corps += signature;
    } else {   // Retard
        const int jours = p.applicable ? p.joursRetard
                                       : qMax(0, s.fin.daysTo(QDate::currentDate()));
        sujet = QString("Atelier Vintage Couture - Retard sur votre service %1").arg(ref);
        corps = salut + QString("Votre service %1 (%2) devait se terminer le %3 : il est en retard de %4 jour(s).")
                            .arg(ref, s.type, fin).arg(jours);
        if (p.applicable) {
            corps += QString("\n\nPénalité de retard : %1 jour(s) x %2 = %3%4.")
                         .arg(jours).arg(montant(p.penaliteJour), montant(p.penalite),
                              p.plafonnee ? QString(" (plafond atteint)") : QString());
            corps += QString("\nCaution : %1 - Retenue : %2 - Caution à vous rendre : %3.")
                         .arg(montant(p.caution), montant(p.retenue), montant(p.cautionARendre));
            if (p.resteAPayer > 0)
                corps += QString("\nLa pénalité dépasse la caution : il vous reste %1 à régler.").arg(montant(p.resteAPayer));
            if (!p.termine)
                corps += "\n\nChaque jour de retard supplémentaire augmente la pénalité : merci de rapporter l'article rapidement.";
        } else {
            corps += "\n\nMerci de nous contacter pour convenir d'une nouvelle date.";
        }
        corps += signature;
    }
}

static QString cleMail(const QString &reference, ModeleMail m)
{
    const char *nom = (m == ModeleMail::Rappel) ? "rappel" : (m == ModeleMail::Retard) ? "retard" : "confirmation";
    return QString("mail_envoye/%1/%2").arg(reference, nom);
}

QDate Service::dernierMail(const QString &reference, ModeleMail m)
{
    if (reference.isEmpty() || m == ModeleMail::Auto) return QDate();
    QSettings st("AtelierVintageCouture", "Services");
    return QDate::fromString(st.value(cleMail(reference, m)).toString(), Qt::ISODate);
}

void Service::noterMailPrepare(const QString &reference, ModeleMail m)
{
    if (reference.isEmpty() || m == ModeleMail::Auto) return;
    QSettings st("AtelierVintageCouture", "Services");
    st.setValue(cleMail(reference, m), QDate::currentDate().toString(Qt::ISODate));
}

QString Service::emailClient(int idClient)
{
    QSqlQuery q;
    q.prepare("SELECT email FROM client WHERE id = :id");
    q.bindValue(":id", idClient);
    if (!q.exec() || !q.next()) {
        qDebug() << "Erreur emailClient :" << q.lastError().text();
        return QString();
    }
    return q.value(0).toString().trimmed();
}