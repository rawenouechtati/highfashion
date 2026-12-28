#include "clientschatbot.h"
#include "themeglobal.h"
#include "clientsachat.h"          // Fidelite : seuils Argent / Or, points par DT
#include "clientsacces.h"          // POINTS_ACCES : points ajoutés par le contrôle d'accès

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTextBrowser>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QLabel>
#include <QFrame>
#include <QScrollBar>
#include <QTimer>
#include <QSettings>
#include <QSet>
#include <QRegularExpression>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QTextStream>
#include <QStandardPaths>
#include <QDateTime>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <algorithm>

namespace Cli {


// =====================================================================
//  INFORMATIONS DE L'ATELIER  (à adapter : l'assistant répond avec ça)
// =====================================================================
namespace {

const QString HORAIRES       = QStringLiteral("du lundi au samedi, de 9h à 18h (fermé le dimanche)");
const QString ADRESSE        = QStringLiteral("Atelier Vintage Couture, Tunis, Tunisie");
const QString TELEPHONE      = QStringLiteral("+216 70 000 000");
const QString EMAIL_ATELIER  = QStringLiteral("contact@atelier-vintage-couture.tn");

// Promotion : l'assistant ne la présente « en cours » que jusqu'à la date de fin (à mettre à jour à chaque campagne)
const QString PROMO_NOM      = QStringLiteral("Black Friday");
const QString PROMO_DETAIL   = QStringLiteral("-20 % sur toutes les créations");
const QDate   PROMO_FIN      = QDate(2026, 12, 1);

const int SEUIL_ARGENT  = int(Fidelite::SEUIL_ARGENT);   // points pour atteindre le niveau Argent
const int SEUIL_OR      = int(Fidelite::SEUIL_OR);       // points pour atteindre le niveau Or
const int ANNIV_BRONZE  = 10;     // réduction d'anniversaire (%) par niveau
const int ANNIV_ARGENT  = 15;
const int ANNIV_OR      = 20;

// Collection actuelle. L'ordre est celui de Demo3DDialog (0 = New Look, 1 = soir, 2 = corolle, 3 = ensemble).
// ageCentre : âge auquel la pièce convient le mieux (sert au calcul de la correspondance).
struct Modele { QString nom; QString maison; int prix; int ageCentre; };
const Modele CATALOGUE[] = {
    { QStringLiteral("Robe cocktail « New Look »"), QStringLiteral("Dior 1950"),     3200, 33 },
    { QStringLiteral("Robe du soir"),               QStringLiteral("Givenchy 1950"), 2600, 48 },
    { QStringLiteral("Robe corolle"),               QStringLiteral("Balmain 1950"),  1950, 25 },
    { QStringLiteral("Ensemble jupe-veste"),        QStringLiteral("Dior 1950"),     2800, 42 }
};
const int NB_MODELES = int(sizeof(CATALOGUE) / sizeof(CATALOGUE[0]));

QString formatPrix(int p)
{
    QString s = QString::number(p);
    if (s.length() > 3)
        s.insert(s.length() - 3, ' ');
    return s + " DT";
}

// minuscules + sans accents, pour comparer les mots
QString normaliser(const QString &s)
{
    const QString d = s.toLower().normalized(QString::NormalizationForm_D);
    QString r;
    for (const QChar ch : d)
        if (ch.category() != QChar::Mark_NonSpacing)
            r += ch;
    r.replace(QChar(0x2019), QChar('\''));
    return r;
}

bool contient(const QString &t, const QStringList &mots)
{
    for (const QString &m : mots)
        if (t.contains(m))
            return true;
    return false;
}

QStringList motsDe(const QString &normalise)
{
    static const QRegularExpression non(R"([^a-z0-9]+)");
    return normalise.split(non, Qt::SkipEmptyParts);
}

QDate prochainAnniversaire(const QDate &naiss, const QDate &auj)
{
    auto faire = [&](int an) {
        const int maxJour = QDate(an, naiss.month(), 1).daysInMonth();
        return QDate(an, naiss.month(), qMin(naiss.day(), maxJour));
    };
    QDate d = faire(auj.year());
    if (d < auj)
        d = faire(auj.year() + 1);
    return d;
}

bool promoEnCours()
{
    return QDate::currentDate() <= PROMO_FIN;
}

QString textePromo()
{
    if (promoEnCours())
        return "Promotion en cours : " + PROMO_NOM + ", " + PROMO_DETAIL + " (jusqu'au " +
               PROMO_FIN.toString("dd/MM/yyyy") + ").";
    return "Aucune promotion en cours : la dernière (" + PROMO_NOM + ", " + PROMO_DETAIL + ") s'est terminée le " +
           PROMO_FIN.toString("dd/MM/yyyy") + ".";
}

QString enregistrerReclamation(const QString &texte, const ClientInfo &c)
{
    const QString ref = "REC-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
    QFile f(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
            + "/AtelierVintageCouture_reclamations.log");
    if (f.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&f);
        out.setEncoding(QStringConverter::Utf8);
        QString t = texte;
        t.replace('\n', ' ');
        out << ref << " | " << (c.connu ? c.nom + " (" + c.cin + ")" : QString("client non précisé"))
            << " | " << t << "\n";
    }
    return ref;
}

// ---------------------------------------------------------------------
//  Retrouver un client cité dans la question
// ---------------------------------------------------------------------
const QSet<QString> &motsVides()
{
    static const QSet<QString> s = {
        "le", "la", "les", "de", "du", "des", "un", "une", "et", "ou", "ben", "bent", "el", "al", "ep",
        "ce", "cet", "cette", "ces", "son", "sa", "ses", "mon", "ma", "qui", "que", "est", "pour", "par",
        "sur", "dans", "avec", "aux", "au", "en", "ne", "pas", "me", "se", "il", "elle", "lui"};
    return s;
}

// Indices des clients désignés par la question : CIN, code d'accès, e-mail ou téléphone (exacts),
// sinon prénom / nom (les clients qui partagent le plus de mots avec la question).
QList<int> clientsCites(const QString &question, const QList<ClientInfo> &tous)
{
    const QString q = normaliser(question);
    QString chiffres = q;
    chiffres.remove(QRegularExpression(R"(\s+)"));            // « 22 345 678 » -> 22345678

    QList<int> exacts;
    for (int i = 0; i < tous.size(); ++i) {
        const ClientInfo &c = tous.at(i);
        bool ok = false;
        const QString mail = normaliser(c.email.trimmed());
        if (!mail.isEmpty() && q.contains(mail))
            ok = true;
        const QString cin = c.cin.trimmed();
        if (!ok && cin.size() == 8 && QRegularExpression("(?<!\\d)" + cin + "(?!\\d)").match(q).hasMatch())
            ok = true;
        const QString code = c.code.trimmed();
        if (!ok && code.size() >= 4 && QRegularExpression("(?<!\\d)" + code + "(?!\\d)").match(q).hasMatch())
            ok = true;
        QString tel = c.tel;
        tel.remove(QRegularExpression(R"(\D)"));
        if (!ok && tel.size() >= 8 && chiffres.contains(tel))
            ok = true;
        if (ok)
            exacts << i;
    }
    if (!exacts.isEmpty())
        return exacts;

    const QStringList mots = motsDe(q);
    const QSet<QString> presents(mots.begin(), mots.end());
    int meilleur = 0;
    QList<int> res;
    for (int i = 0; i < tous.size(); ++i) {
        const ClientInfo &c = tous.at(i);
        const QString complet = (c.prenom.isEmpty() && c.famille.isEmpty()) ? c.nom : c.prenom + " " + c.famille;
        int score = 0;
        for (const QString &m : motsDe(normaliser(complet)))
            if (m.size() >= 2 && !motsVides().contains(m) && presents.contains(m))
                ++score;
        if (score <= 0)
            continue;
        if (score > meilleur) {
            meilleur = score;
            res = {i};
        } else if (score == meilleur) {
            res << i;
        }
    }
    return res;
}

// ---------------------------------------------------------------------
//  Mise en forme des réponses
// ---------------------------------------------------------------------
QString resume(const ClientInfo &c)
{
    return QString("%1 (%2, %3 point(s))").arg(c.nom, c.niveau).arg(c.points);
}

QString ageTexte(const ClientInfo &c)
{
    const int a = c.age();
    return a >= 0 ? QString("%1 ans").arg(a) : QString("âge inconnu");
}

QString fiche(const ClientInfo &c)
{
    QString s = "**" + c.nom + "**\n";
    s += "Niveau : " + c.niveau + " · " + QString::number(c.points) + " point(s)\n";
    s += "E-mail : " + (c.email.isEmpty() ? QString("non renseigné") : c.email) + "\n";
    s += "Téléphone : " + (c.tel.isEmpty() ? QString("non renseigné") : c.tel) + "\n";
    s += "CIN : " + (c.cin.isEmpty() ? QString("non renseigné") : c.cin) + "\n";
    s += "Code d'accès (clavier) : " + (c.code.isEmpty() ? QString("pas encore généré") : c.code) + "\n";
    s += "Date de naissance : " +
         (c.naissance.isValid() ? c.naissance.toString("dd/MM/yyyy") + " (" + ageTexte(c) + ")"
                                : QString("non renseignée (renseignez-la avec « Modifier » pour repérer l'anniversaire)"));
    return s;
}

// points qu'il manque pour le niveau suivant (0 : niveau maximal ou seuil déjà atteint)
int pointsManquants(const ClientInfo &c, QString *suivant)
{
    const QString n = c.niveau.trimmed().toLower();
    if (n == "or") {
        if (suivant) suivant->clear();
        return 0;
    }
    if (n == "argent") {
        if (suivant) *suivant = "Or";
        return qMax(0, SEUIL_OR - c.points);
    }
    if (suivant) *suivant = "Argent";
    return qMax(0, SEUIL_ARGENT - c.points);
}

QString detailPoints(const ClientInfo &c)
{
    QString s = QString("**%1** : %2 point(s), niveau %3.\n").arg(c.nom).arg(c.points).arg(c.niveau);
    QString suivant;
    const int manque = pointsManquants(c, &suivant);
    if (suivant.isEmpty()) {
        s += "C'est le niveau le plus élevé : il ne peut pas descendre (un client ne perd jamais son niveau).";
    } else if (manque > 0) {
        s += QString("Il manque %1 point(s) pour le niveau %2, soit environ %3 DT d'achats (1 point pour %4 DT).")
                 .arg(manque).arg(suivant).arg(int(manque * Fidelite::DT_PAR_POINT)).arg(int(Fidelite::DT_PAR_POINT));
    } else {
        s += QString("Le seuil du niveau %1 est déjà atteint : le niveau sera mis à jour au prochain achat ou "
                     "passage au contrôle d'accès.").arg(suivant);
    }
    s += QString("\nTotal d'achats estimé : environ %1 DT (les achats ne sont pas historisés, seuls les points sont conservés).")
             .arg(int(c.points * Fidelite::DT_PAR_POINT));
    return s;
}

QString regleFidelite()
{
    return QString("Programme de fidélité : 1 point pour %1 DT d'achat ; Bronze dès l'inscription, Argent dès %2 points, "
                   "Or dès %3 points (un client ne perd jamais son niveau). Chaque passage au contrôle d'accès par code "
                   "ajoute %4 points. Cadeau d'anniversaire : -%5 % (Bronze), -%6 % (Argent), -%7 % (Or), valable 7 jours.")
        .arg(int(Fidelite::DT_PAR_POINT)).arg(SEUIL_ARGENT).arg(SEUIL_OR).arg(POINTS_ACCES)
        .arg(ANNIV_BRONZE).arg(ANNIV_ARGENT).arg(ANNIV_OR);
}

// services du client : PASSER (id_service, id_client) + SERVICE, jointure interne simple
QString servicesDuClient(const ClientInfo &c)
{
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isValid() || !db.isOpen())
        return "La base Oracle n'est pas connectée : je ne peux pas lire les services de ce client.";

    QSqlQuery q;
    q.prepare("SELECT s.id, s.reference, s.type_service, s.date_debut, s.statut, s.tarif "
              "FROM service s JOIN passer p ON p.id_service = s.id WHERE p.id_client = :id "
              "ORDER BY s.date_debut DESC, s.id DESC");
    q.bindValue(":id", c.id);
    bool avecReference = true;
    if (!q.exec()) {                                    // colonne REFERENCE absente ?
        avecReference = false;
        q.prepare("SELECT s.id, s.type_service, s.date_debut, s.statut, s.tarif "
                  "FROM service s JOIN passer p ON p.id_service = s.id WHERE p.id_client = :id "
                  "ORDER BY s.date_debut DESC, s.id DESC");
        q.bindValue(":id", c.id);
        if (!q.exec())
            return "Lecture des services impossible : " + q.lastError().text().simplified().left(160);
    }
    QString s;
    int n = 0;
    double total = 0;
    while (q.next() && n < 8) {
        const int k = avecReference ? 1 : 0;
        const int id = q.value(0).toInt();
        const QString type = q.value(1 + k).toString();
        const QDate date = q.value(2 + k).toDate();
        const QString statut = q.value(3 + k).toString();
        const double tarif = q.value(4 + k).toDouble();
        QString ref = avecReference ? q.value(1).toString().trimmed() : QString();
        if (ref.isEmpty())
            ref = QString("SRV-%1-%2").arg(date.isValid() ? date.year() : QDate::currentDate().year())
                      .arg(id, 4, 10, QChar('0'));
        s += QString("- %1 · %2 · %3 · %4 · %5 DT\n")
                 .arg(ref, type, date.isValid() ? date.toString("dd/MM/yyyy") : QString("date inconnue"), statut)
                 .arg(tarif, 0, 'f', 2);
        total += tarif;
        ++n;
    }
    if (n == 0)
        return c.nom + " n'a aucun service enregistré (table PASSER).";
    return QString("Services de %1 (les %2 plus récents, %3 DT au total) :\n%4")
        .arg(c.nom).arg(n).arg(total, 0, 'f', 2).arg(s.trimmed());
}

}  // namespace

// =====================================================================
//  CLIENT : âge
// =====================================================================
int ClientInfo::age(const QDate &jour) const
{
    if (!naissance.isValid())
        return -1;
    int a = jour.year() - naissance.year();
    const int maxJour = QDate(jour.year(), naissance.month(), 1).daysInMonth();
    if (jour < QDate(jour.year(), naissance.month(), qMin(naissance.day(), maxJour)))
        --a;
    return qMax(0, a);
}

// =====================================================================
//  ASSISTANT : anniversaires
// =====================================================================
int AssistantIA::reductionAnniversaire(const QString &niveau)
{
    const QString n = niveau.trimmed().toLower();
    if (n == "or")     return ANNIV_OR;
    if (n == "argent") return ANNIV_ARGENT;
    return ANNIV_BRONZE;
}

QString AssistantIA::codeAnniversaire(const ClientInfo &c)
{
    return QString("ANNIV-%1-%2").arg(c.id).arg(QDate::currentDate().year());
}

bool AssistantIA::estAnniversaire(const ClientInfo &c, const QDate &jour)
{
    return c.naissance.isValid() && prochainAnniversaire(c.naissance, jour) == jour;
}

QString AssistantIA::texteAnniversaire(const ClientInfo &c)
{
    return QString("Anniversaire aujourd'hui : %1 (%2). Réduction à proposer : -%3 % sur son prochain achat, "
                   "avec le code %4 (valable 7 jours).")
        .arg(c.nom, ageTexte(c)).arg(reductionAnniversaire(c.niveau)).arg(codeAnniversaire(c));
}

// =====================================================================
//  ASSISTANT : recommandations
//    correspondance = 55 % budget + 45 % âge
//    budget estimé  = 1 500 DT + 7 DT par point (plafonné à 5 000 DT) ; un client Argent / Or compte au moins
//                     200 / 500 points, car le niveau ne baisse jamais
//    âge            = chaque modèle a un âge « idéal » ; l'écart réduit la correspondance
//                     (âge inconnu : valeur neutre)
// =====================================================================
int AssistantIA::budgetEstime(const ClientInfo &c)
{
    const QString n = c.niveau.trimmed().toLower();
    int pts = c.points;
    if (n == "or")          pts = qMax(pts, SEUIL_OR);
    else if (n == "argent") pts = qMax(pts, SEUIL_ARGENT);
    const int brut = qMin(5000, 1500 + 7 * pts);
    return ((brut + 50) / 100) * 100;                          // arrondi à la centaine
}

QString AssistantIA::profil(const ClientInfo &c)
{
    return QString("%1 · %2 point(s) · %3 · budget estimé %4")
        .arg(c.niveau).arg(c.points).arg(ageTexte(c), formatPrix(budgetEstime(c)));
}

QList<AssistantIA::Recommandation> AssistantIA::recommander(const ClientInfo &c)
{
    const int budget = budgetEstime(c);
    const int age = c.age();

    QList<Recommandation> liste;
    for (int i = 0; i < NB_MODELES; ++i) {
        const Modele &m = CATALOGUE[i];

        double sBudget;
        QString rBudget;
        if (m.prix <= budget) {
            sBudget = 1.0 - 0.35 * double(budget - m.prix) / budget;      // le budget est bien utilisé
            rBudget = "dans le budget";
        } else {
            const double depasse = double(m.prix - budget) / budget;
            sBudget = qMax(0.0, 1.0 - 1.2 * depasse);
            rBudget = depasse <= 0.15 ? "un peu au-dessus du budget" : "au-dessus du budget";
        }

        double sAge = 0.7;                                                 // âge inconnu : neutre
        QString rAge;
        if (age >= 0) {
            const int ecart = qAbs(age - m.ageCentre);
            sAge = qBound(0.25, 1.0 - double(ecart) / 45.0, 1.0);
            if (ecart <= 8)
                rAge = "adaptée à son âge";
        }

        Recommandation r;
        r.modele = i;
        r.nom = m.nom;
        r.maison = m.maison;
        r.prix = m.prix;
        r.taux = qBound(35, int(100.0 * (0.55 * sBudget + 0.45 * sAge) + 0.5), 98);
        r.raison = rAge.isEmpty() ? rBudget : rBudget + " · " + rAge;
        liste.append(r);
    }
    std::stable_sort(liste.begin(), liste.end(),
                     [](const Recommandation &a, const Recommandation &b) { return a.taux > b.taux; });
    return liste;
}

// =====================================================================
//  ASSISTANT : connaissances (envoyées à l'IA locale)
// =====================================================================
QString AssistantIA::connaissances()
{
    QString t;
    t += "Atelier Vintage Couture : atelier de couture et de créations inspirées de la mode des années 1950.\n";
    t += "Horaires : " + HORAIRES + ".\n";
    t += "Adresse : " + ADRESSE + ". Téléphone : " + TELEPHONE + ". Email : " + EMAIL_ATELIER + ".\n";
    t += textePromo() + "\n";
    t += "Collection actuelle :\n";
    for (const Modele &m : CATALOGUE)
        t += "- " + m.nom + " (" + m.maison + ") : " + formatPrix(m.prix) + "\n";
    t += regleFidelite() + "\n";
    t += "Les achats d'articles ne sont pas historisés : seuls les points du client sont conservés.\n";
    t += "Le module Clients permet : ajouter, modifier, supprimer, rechercher et trier les clients ; enregistrer un "
         "achat d'article (+ points) ; contrôle d'accès par code (clavier Arduino) ; onglets Statistiques, "
         "Assistant IA et Bilan (revenus, dépenses, résultat net, export .csv) ; bloc Recommandations par client "
         "avec démonstration 3D.\n";
    return t;
}

// =====================================================================
//  ASSISTANT : réponses (assistant intégré, hors ligne)
// =====================================================================
QString AssistantIA::repondreLocal(const QString &question, ClientInfo &courant, const QList<ClientInfo> &tous)
{
    const QString q = normaliser(question);
    const QString qm = " " + q + " ";                    // pour tester des mots entiers
    const QDate auj = QDate::currentDate();

    // ---------- 1) client désigné ----------
    const QList<int> cites = clientsCites(question, tous);
    const bool citeExplicite = (cites.size() == 1);
    if (citeExplicite) {
        courant = tous.at(cites.first());
        courant.connu = true;
    }
    const bool aSujet = courant.connu;
    auto noms = [&](const QList<int> &idx, int max = 6) {
        QStringList l;
        for (int k = 0; k < idx.size() && k < max; ++k)
            l << tous.at(idx.at(k)).nom;
        QString s = l.join(", ");
        if (idx.size() > max)
            s += QString(" et %1 autre(s)").arg(idx.size() - max);
        return s;
    };
    auto besoinClient = [&]() -> QString {
        if (cites.size() > 1)
            return "Plusieurs clients correspondent : " + noms(cites) +
                   ".\nPrécisez avec le nom complet, l'e-mail, le téléphone ou le CIN.";
        return "De quel client s'agit-il ? Sélectionnez-le dans le tableau, ou donnez son nom, son e-mail, "
               "son téléphone, son CIN ou son code d'accès.";
    };
    const bool veutListe = contient(q, {"aujourd", "du jour", "semaine", "mois", "prochain", "a venir", "bientot",
                                        "liste", "tous", "quels", "quelles", "qui "});

    // ---------- 2) salutations courtes ----------
    if (q.size() <= 28) {
        if (contient(q, {"merci", "thanks"}))
            return "Avec plaisir. Je reste disponible pour toute question sur les clients.";
        if (contient(q, {"au revoir", "bonne journee", "bonne soiree", "a bientot"}))
            return "À bientôt.";
        if (contient(q, {"bonjour", "bonsoir", "salut", "hello", "coucou", "salam", "ahla"})) {
            QString s = "Bonjour. Que souhaitez-vous consulter ?";
            if (courant.connu)
                s += "\nClient sélectionné : " + resume(courant) + ".";
            s += "\nTapez « aide » pour voir ce que je sais faire.";
            return s;
        }
    }

    // ---------- 3) aide ----------
    if (contient(q, {"aide", "que sais", "que peux", "qu'est-ce que tu", "fonctionnalite", "help", "exemples", "possibilites"})) {
        return "Je suis l'assistant de l'équipe de l'atelier. Je peux :\n"
               "- retrouver un client : tapez son nom, son e-mail, son téléphone, son CIN ou son code d'accès ;\n"
               "- donner ses points, son niveau et ce qu'il lui manque pour le niveau suivant ;\n"
               "- lister les anniversaires du jour et à venir, avec la réduction à proposer ;\n"
               "- citer les clients proches du niveau supérieur et les meilleurs clients ;\n"
               "- proposer les modèles à présenter à un client (recommandations) ;\n"
               "- donner les statistiques de la clientèle et rappeler les règles de fidélité ;\n"
               "- lire les services d'un client ;\n"
               "- expliquer comment faire : ajouter, modifier, supprimer, rechercher, enregistrer un achat, "
               "contrôle d'accès, bilan.\n"
               "Sans nom, je parle du client sélectionné dans le tableau.";
    }

    // ---------- 4) réclamation à consigner ----------
    if (contient(q, {"reclamation", "plainte", "doleance"})) {
        const QString ref = enregistrerReclamation(question, courant);
        return "Réclamation enregistrée sous la référence " + ref + (courant.connu ? " (client : " + courant.nom + ")" : QString()) +
               ".\nElle est consignée dans le fichier AtelierVintageCouture_reclamations.log du dossier Documents ; "
               "le suivi (rappel du client, geste commercial) reste à faire par l'équipe.";
    }

    // ---------- 5) comment faire ? (procédures dans le module) ----------
    if (contient(q, {"comment", "procedure", "etapes", "mode d'emploi", "ou cliquer", "ou trouver"})) {
        if (contient(q, {"ajout", "nouveau client", "creer", "inscrire", "enregistrer un client"}))
            return "Ajouter un client :\n"
                   "1. Cliquez sur « + Ajouter » (la fiche à droite se vide).\n"
                   "2. Renseignez nom, prénom, e-mail (unique), téléphone (8 à 12 chiffres), CIN (8 chiffres, unique) ; "
                   "la date de naissance est facultative mais nécessaire pour l'anniversaire.\n"
                   "3. Cliquez sur « Enregistrer ». Le code d'accès (6 chiffres) est généré automatiquement.";
        if (contient(q, {"modifi", "corrig", "changer"}))
            return "Modifier un client : sélectionnez sa ligne, cliquez sur « Modifier », corrigez la fiche à droite puis « Enregistrer ». "
                   "Les points et le niveau ne se modifient pas à la main : ils changent par les achats et le contrôle d'accès.";
        if (contient(q, {"supprim", "effac", "retirer"}))
            return "Supprimer un client : sélectionnez sa ligne, cliquez sur « Supprimer » puis confirmez. "
                   "Si le client est lié à des services (table PASSER), Oracle peut refuser la suppression : un message d'erreur s'affiche.";
        if (contient(q, {"recherch", "trouver un client", "filtrer", "trier", "tri"}))
            return "Rechercher : tapez dans le champ de recherche (nom, prénom, e-mail, CIN ou code d'accès) ; la liste se filtre au fil de la frappe. "
                   "Trier : la liste déroulante à côté classe les clients par points ou par niveau. "
                   "Ou posez-moi la question ici avec un nom, un e-mail, un téléphone ou un CIN.";
        if (contient(q, {"point", "achat", "acheter", "fidelit", "vente"}))
            return QString("Enregistrer un achat : sélectionnez le client, cliquez sur « Achat d'un article (+ points) », choisissez l'article "
                           "disponible puis confirmez. L'article passe à « Vendu » et le client gagne 1 point pour %1 DT ; son niveau suit "
                           "(Argent dès %2 points, Or dès %3).").arg(int(Fidelite::DT_PAR_POINT)).arg(SEUIL_ARGENT).arg(SEUIL_OR);
        if (contient(q, {"acces", "clavier", "arduino", "code"}))
            return QString("Contrôle d'accès : cliquez sur « Contrôle d'accès par code (Arduino) », connectez la carte, puis le client tape son code "
                           "(6 chiffres) sur le clavier et valide avec #. Si le code existe, le client gagne %1 points. "
                           "Le champ « Tester » permet de vérifier un code sans clavier.").arg(POINTS_ACCES);
        if (contient(q, {"bilan", "export", "excel", "csv", "revenu", "depense"}))
            return "Bilan : onglet « Bilan » puis « Actualiser ». Revenus = tarif des services ; dépenses = achats de matières premières + salaires ; "
                   "« Exporter Excel (.csv) » enregistre le tableau pour Excel.";
        if (contient(q, {"recommand", "demonstration", "3d", "modele"}))
            return "Recommandations : sélectionnez un client dans le tableau, le bloc « Recommandations » en bas se met à jour avec son nom et les modèles "
                   "les plus adaptés à son niveau, ses points et son âge. Le bouton « Démonstration » ouvre le modèle en 3D.";
        if (contient(q, {"invitation", "evenement"}))
            return "Invitation à un événement : dans le module Événements, sélectionnez l'événement ou le client puis « Invitation PDF ». "
                   "Le code d'accès imprimé est celui du client (clavier d'accès).";
    }

    // ---------- 6) anniversaires ----------
    if (contient(q, {"anniversaire", "birthday", "fete"})) {
        const bool pluriel = contient(q, {"anniversaires", "birthdays"});      // « anniversaires » seul = la liste de tous les clients
        if (citeExplicite || (aSujet && !veutListe && !pluriel)) {
            if (!courant.naissance.isValid())
                return "La date de naissance de " + courant.nom + " n'est pas renseignée : renseignez-la avec « Modifier » "
                       "pour que son anniversaire soit repéré.";
            if (AssistantIA::estAnniversaire(courant, auj))
                return texteAnniversaire(courant);
            const QDate prochain = prochainAnniversaire(courant.naissance, auj);
            return QString("L'anniversaire de %1 est le %2 (dans %3 jour(s), %4 ans).\nRéduction à proposer ce jour-là : -%5 % "
                           "(niveau %6), code %7, valable 7 jours.")
                .arg(courant.nom, prochain.toString("dd/MM")).arg(auj.daysTo(prochain))
                .arg(prochain.year() - courant.naissance.year()).arg(reductionAnniversaire(courant.niveau))
                .arg(courant.niveau, codeAnniversaire(courant));
        }
        if (cites.size() > 1)
            return besoinClient();

        QString s;
        int sansDate = 0;
        QStringList aujourdhui, aVenir;
        struct Proche { int jours; QString texte; };
        QList<Proche> proches;
        for (const ClientInfo &c : tous) {
            if (!c.naissance.isValid()) {
                ++sansDate;
                continue;
            }
            const QDate p = prochainAnniversaire(c.naissance, auj);
            const int jours = int(auj.daysTo(p));
            const int ans = p.year() - c.naissance.year();
            if (jours == 0)
                aujourdhui << QString("- %1 (%2 ans), %3 : -%4 %, code %5")
                                  .arg(c.nom).arg(ans).arg(c.niveau).arg(reductionAnniversaire(c.niveau)).arg(codeAnniversaire(c));
            else if (jours <= 30)
                proches.append({jours, QString("- %1 : %2 (dans %3 jour(s)), %4 ans, niveau %5")
                                           .arg(c.nom, p.toString("dd/MM")).arg(jours).arg(ans).arg(c.niveau)});
        }
        std::sort(proches.begin(), proches.end(), [](const Proche &a, const Proche &b) { return a.jours < b.jours; });
        s += aujourdhui.isEmpty() ? QString("Aucun anniversaire aujourd'hui (%1).").arg(auj.toString("dd/MM"))
                                  : QString("Anniversaires du jour (%1) :\n%2").arg(auj.toString("dd/MM"), aujourdhui.join("\n"));
        if (proches.isEmpty()) {
            s += "\nAucun anniversaire dans les 30 prochains jours.";
        } else {
            s += "\n\nDans les 30 prochains jours :";
            for (int k = 0; k < proches.size() && k < 10; ++k)
                s += "\n" + proches.at(k).texte;
            if (proches.size() > 10)
                s += QString("\net %1 autre(s).").arg(proches.size() - 10);
        }
        if (sansDate > 0)
            s += QString("\n\n%1 client(s) n'ont pas de date de naissance renseignée : leur anniversaire ne peut pas être repéré.").arg(sansDate);
        return s;
    }

    // ---------- 7) recommandations ----------
    if (contient(q, {"recommand", "conseil", "suggere", "proposer", "presenter", "quelle robe", "quel modele", "quelle tenue"})) {
        if (!(citeExplicite || aSujet))
            return besoinClient();
        QString s = "Modèles à présenter à **" + courant.nom + "** :\n";
        int rang = 1;
        for (const Recommandation &r : AssistantIA::recommander(courant))
            s += QString("%1. %2 (%3), %4 : correspondance %5 % — %6\n")
                     .arg(rang++).arg(r.nom, r.maison, formatPrix(r.prix)).arg(r.taux).arg(r.raison);
        s += "\nProfil pris en compte : " + AssistantIA::profil(courant) + ".\n"
             "La correspondance combine le budget (niveau et points) et l'âge ; le bloc « Recommandations » du module affiche la même liste "
             "avec la démonstration 3D.";
        return s;
    }

    // ---------- 8) services / historique ----------
    if (contient(q, {"service", "prestation", "historique", "commande", "achats de", "achats du", "ses achats", "restauration", "nettoyage"})) {
        if (!(citeExplicite || aSujet))
            return besoinClient();
        QString s = servicesDuClient(courant);
        s += "\n\nLes achats d'articles ne sont pas historisés : pour " + courant.nom + ", seul le total de points (" +
             QString::number(courant.points) + ") est conservé, soit environ " +
             QString::number(int(courant.points * Fidelite::DT_PAR_POINT)) + " DT d'achats.";
        return s;
    }

    // ---------- 9) clients proches du niveau supérieur ----------
    if (contient(q, {"proche", "presque", "bientot", "niveau superieur", "niveau suivant", "prochain niveau", "passer argent", "passer or"}) &&
        contient(q, {"niveau", "client"}) && !citeExplicite) {
        struct Proche { int manque; QString texte; };
        QList<Proche> l;
        for (const ClientInfo &c : tous) {
            QString suivant;
            const int manque = pointsManquants(c, &suivant);
            if (suivant.isEmpty() || manque > 50)
                continue;
            l.append({manque, QString("- %1 : %2 point(s), %3 → %4 dans %5 point(s) (environ %6 DT d'achats)")
                                  .arg(c.nom).arg(c.points).arg(c.niveau, suivant).arg(manque)
                                  .arg(int(manque * Fidelite::DT_PAR_POINT))});
        }
        std::sort(l.begin(), l.end(), [](const Proche &a, const Proche &b) { return a.manque < b.manque; });
        if (l.isEmpty())
            return "Aucun client n'est à 50 points ou moins du niveau supérieur.";
        QString s = "Clients à 50 points ou moins du niveau supérieur :";
        for (int k = 0; k < l.size() && k < 10; ++k)
            s += "\n" + l.at(k).texte;
        s += "\n\nUn achat ou un passage au contrôle d'accès peut les faire monter de niveau : à signaler lors de leur prochaine visite.";
        return s;
    }

    // ---------- 10) meilleurs clients ----------
    if (contient(q, {"meilleur", "top ", "classement", "plus de points", "plus fidele", "fideles", "vip"}) && !citeExplicite) {
        QList<ClientInfo> l = tous;
        std::stable_sort(l.begin(), l.end(), [](const ClientInfo &a, const ClientInfo &b) { return a.points > b.points; });
        if (l.isEmpty())
            return "Aucun client au fichier.";
        QString s = "Meilleurs clients (par points) :";
        for (int k = 0; k < l.size() && k < 5; ++k)
            s += QString("\n%1. %2 : %3 point(s), niveau %4").arg(k + 1).arg(l.at(k).nom).arg(l.at(k).points).arg(l.at(k).niveau);
        return s;
    }

    // ---------- 11) clients d'un niveau ----------
    if (!citeExplicite && contient(q, {"client", "liste", "qui sont", "quels"})) {
        QString niveau;
        const QStringList mots = motsDe(q);
        if (mots.contains("or"))          niveau = "Or";
        else if (mots.contains("argent")) niveau = "Argent";
        else if (mots.contains("bronze")) niveau = "Bronze";
        if (!niveau.isEmpty()) {
            QStringList l;
            for (const ClientInfo &c : tous)
                if (c.niveau.trimmed().compare(niveau, Qt::CaseInsensitive) == 0)
                    l << QString("%1 (%2 pts)").arg(c.nom).arg(c.points);
            if (l.isEmpty())
                return "Aucun client de niveau " + niveau + ".";
            QString s = QString("Clients de niveau %1 : %2.\n").arg(niveau).arg(l.size());
            s += l.mid(0, 12).join(", ");
            if (l.size() > 12)
                s += QString(" et %1 autre(s)").arg(l.size() - 12);
            return s + ".";
        }
    }

    // ---------- 12) statistiques ----------
    if (contient(q, {"statistique", "combien de client", "nombre de client", "repartition", "moyenne", "total des points", "chiffres"}) && !citeExplicite) {
        if (tous.isEmpty())
            return "Aucun client au fichier.";
        int nb[3] = {0, 0, 0};
        long long somme = 0;
        int sansDate = 0;
        const ClientInfo *meilleurClient = &tous.first();
        for (const ClientInfo &c : tous) {
            const QString n = c.niveau.trimmed().toLower();
            ++nb[n == "or" ? 2 : (n == "argent" ? 1 : 0)];
            somme += c.points;
            if (!c.naissance.isValid())
                ++sansDate;
            if (c.points > meilleurClient->points)
                meilleurClient = &c;
        }
        QString s = QString("Clientèle : %1 client(s).\nBronze : %2 · Argent : %3 · Or : %4.\n"
                            "Points : %5 au total, %6 en moyenne ; meilleur score : %7 (%8 points).")
                        .arg(tous.size()).arg(nb[0]).arg(nb[1]).arg(nb[2])
                        .arg(somme).arg(double(somme) / tous.size(), 0, 'f', 0).arg(meilleurClient->nom).arg(meilleurClient->points);
        if (sansDate > 0)
            s += QString("\n%1 client(s) sans date de naissance (pas d'offre d'anniversaire possible).").arg(sansDate);
        s += "\nLe graphique par tranche de points est dans l'onglet « Statistiques ».";
        return s;
    }

    // ---------- 13) coordonnées / fiche ----------
    {
        const bool veutMail = contient(q, {"email", "e-mail", "mail", "adresse mail"});
        const bool veutTel  = contient(q, {"telephone", "numero de tel", "portable", "gsm"}) || qm.contains(" tel ");
        const bool veutCin  = qm.contains(" cin ") || contient(q, {"carte d'identite"});
        const bool veutCode = contient(q, {"code d'acces", "code acces", "son code", "le code de"});
        const bool verbeRecherche = contient(q, {"cherche", "trouve", "recherche", "qui est"});
        const bool veutFiche = verbeRecherche || contient(q, {"fiche", "coordonnee", "dossier", "profil"}) ||
                               (citeExplicite && contient(q, {"info", "detail", "montre"}));
        if (veutMail || veutTel || veutCin || veutCode || veutFiche) {
            // recherche d'un nom qui ne correspond à aucun client : on ne répond pas avec le client sélectionné
            if (verbeRecherche && cites.isEmpty()) {
                static const QSet<QString> neutres = {
                    "cherche", "chercher", "trouve", "trouver", "recherche", "rechercher", "qui", "est", "client", "cliente",
                    "clients", "le", "la", "les", "de", "du", "des", "un", "une", "moi", "pour", "svp", "stp", "s", "il", "plait",
                    "selectionne", "selectionnee", "ce", "cette", "fiche", "montre", "dossier", "coordonnees", "infos", "info",
                    "je", "voudrais", "veux", "peux", "tu", "m", "l", "d", "a"};
                QStringList reste;
                for (const QString &m : motsDe(q))
                    if (!neutres.contains(m))
                        reste << m;
                if (!reste.isEmpty())
                    return "Aucun client ne correspond à « " + reste.join(" ") + " ». Vérifiez l'orthographe ou essayez avec "
                           "l'e-mail, le téléphone ou le CIN.";
            }
            if (!(citeExplicite || aSujet))
                return besoinClient();
            if (veutFiche && !(veutMail || veutTel || veutCin || veutCode))
                return fiche(courant);
            QString s = "**" + courant.nom + "**";
            if (veutMail) s += "\nE-mail : " + (courant.email.isEmpty() ? QString("non renseigné") : courant.email);
            if (veutTel)  s += "\nTéléphone : " + (courant.tel.isEmpty() ? QString("non renseigné") : courant.tel);
            if (veutCin)  s += "\nCIN : " + (courant.cin.isEmpty() ? QString("non renseigné") : courant.cin);
            if (veutCode) s += "\nCode d'accès : " + (courant.code.isEmpty() ? QString("pas encore généré") : courant.code);
            return s;
        }
    }

    // ---------- 14) points / niveau / fidélité ----------
    if (contient(q, {"point", "fidelite", "solde", "cumul", "niveau", "bronze", "argent", "avantage", "carte de"})) {
        if (citeExplicite || (aSujet && !contient(q, {"regle", "programme", "comment", "seuil"})))
            return detailPoints(courant);
        if (cites.size() > 1)
            return besoinClient();
        return regleFidelite();
    }

    // ---------- 15) bilan financier ----------
    if (contient(q, {"bilan", "revenu", "depense", "benefice", "chiffre d'affaires", "resultat net", "salaire"})) {
        return "Le bilan financier est dans l'onglet « Bilan » : revenus (tarif des services), dépenses (matières premières utilisées + "
               "salaires), résultat net, marge et trésorerie, avec le détail par service. Cliquez sur « Actualiser » pour relire Oracle, "
               "puis « Exporter Excel (.csv) » pour l'enregistrer.";
    }

    // ---------- 16) promotions ----------
    if (contient(q, {"promo", "remise", "reduction", "soldes", "black friday", "vente flash", "offre", "code de reduction"})) {
        QString s = textePromo() + "\n" +
                    QString("Cadeau d'anniversaire : -%1 % (Bronze), -%2 % (Argent), -%3 % (Or), code ANNIV-<n° client>-<année>, valable 7 jours.")
                        .arg(ANNIV_BRONZE).arg(ANNIV_ARGENT).arg(ANNIV_OR);
        if (courant.connu && estAnniversaire(courant, auj))
            s += "\n\n" + texteAnniversaire(courant);
        return s;
    }

    // ---------- 17) horaires / contact de l'atelier ----------
    if (contient(q, {"horaire", "ouvert", "ferme", "adresse", "ou etes", "localisation", "contact de l'atelier", "joindre l'atelier"})) {
        return "À donner aux clients : l'atelier est ouvert " + HORAIRES + ".\nAdresse : " + ADRESSE + ".\nTéléphone : " + TELEPHONE +
               "\nE-mail : " + EMAIL_ATELIER;
    }

    // ---------- 18) collection / prix / budget ----------
    if (contient(q, {"robe", "creation", "collection", "modele", "sur mesure", "couture", "tarif", "prix", "budget", "tenue", "ensemble", "jupe", "catalogue"})) {
        int budget = 0;
        static const QRegularExpression reBudget(R"((\d[\d ]{2,6}))");
        const QRegularExpressionMatch m = reBudget.match(question);
        if (m.hasMatch()) {
            QString nb = m.captured(1);
            nb.remove(' ');
            budget = nb.toInt();
        }
        QString s = budget >= 100 ? QString("Modèles à moins de %1 DT :\n").arg(budget)
                                  : QString("Collection actuelle (années 50) :\n");
        int n = 0;
        for (const Modele &mo : CATALOGUE) {
            if (budget >= 100 && mo.prix > budget)
                continue;
            s += "- " + mo.nom + " (" + mo.maison + ") : " + formatPrix(mo.prix) + "\n";
            ++n;
        }
        if (n == 0)
            return QString("Aucun modèle de la collection n'est à moins de %1 DT : le plus accessible est la robe corolle à %2. "
                           "Pour une création sur mesure, relevez l'occasion et le style souhaités.")
                .arg(budget).arg(formatPrix(CATALOGUE[2].prix));
        s += "Pour un conseil adapté à un client, sélectionnez-le : je classe les modèles selon son profil.";
        return s;
    }

    // ---------- 19) un client cité sans autre demande : sa fiche ----------
    if (citeExplicite)
        return fiche(courant);
    if (cites.size() > 1)
        return "Plusieurs clients correspondent : " + noms(cites) + ".\nPrécisez avec le nom complet, l'e-mail, le téléphone ou le CIN.";

    // ---------- 20) bonjour / merci dans une phrase plus longue ----------
    if (contient(q, {"merci", "thanks"}))
        return "Avec plaisir. Je reste disponible pour toute question sur les clients.";
    if (contient(q, {"bonjour", "bonsoir", "salut", "hello"}))
        return "Bonjour. Que souhaitez-vous consulter ? Tapez « aide » pour voir ce que je sais faire.";

    return "Je n'ai pas compris la demande. Exemples : « fiche de Sarra Ben Ali », « points du client sélectionné », "
           "« anniversaires ce mois-ci », « clients proches du niveau supérieur », « quels modèles proposer à ce client ? », "
           "« statistiques », « comment ajouter un client ? ». Tapez « aide » pour la liste complète.";
}

// =====================================================================
//  FENÊTRE DE DISCUSSION
// =====================================================================
void ChatDialog::integrer()
{
    m_integre = true;
    setAttribute(Qt::WA_DeleteOnClose, false);
    setWindowFlags(Qt::Widget);
    setMinimumSize(0, 0);
}

void ChatDialog::reject()
{
    if (!m_integre)
        QDialog::reject();
}

ChatDialog::ChatDialog(const QList<ClientInfo> &clients, int indexSelection, QWidget *parent)
    : QDialog(parent), m_clients(clients)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle("Atelier Vintage Couture - Assistant de l'atelier");
    setMinimumSize(500, 600);
    resize(580, 780);
    setStyleSheet(
        "QDialog { background:#F5F1E8; }"
        "QLabel { background:transparent; color:#1F3A4D; font-weight:normal; font-size:10pt; }"
        "QLineEdit, QComboBox { background:#FFFFFF; border:1px solid #CDBF9F; border-radius:7px;"
        "  padding:6px 10px; color:#1F3A4D; }"
        "QLineEdit:focus { border:1px solid #B39B6A; }");

    if (indexSelection >= 0 && indexSelection < m_clients.size())
        m_courant = m_clients.at(indexSelection);

    QVBoxLayout *main = new QVBoxLayout(this);
    main->setContentsMargins(16, 14, 16, 12);
    main->setSpacing(10);

    // en-tête
    QFrame *entete = new QFrame;
    entete->setObjectName("entete");
    entete->setStyleSheet("#entete { background:#1F3A4D; border-radius:14px; }");
    QVBoxLayout *le = new QVBoxLayout(entete);
    le->setContentsMargins(16, 12, 16, 12);
    le->setSpacing(2);
    QLabel *titre = new QLabel("Assistant de l'atelier");
    titre->setStyleSheet("color:#F5F1E8; font-family:'Playfair Display'; font-size:14pt; font-weight:bold;");
    QLabel *sous = new QLabel("Aide à la gestion de la clientèle — réservé aux employés et au gérant");
    sous->setStyleSheet("color:#B39B6A;");
    le->addWidget(titre);
    le->addWidget(sous);
    main->addWidget(entete);

    // conversation
    m_chat = new QTextBrowser;
    m_chat->setOpenLinks(false);
    m_chat->setStyleSheet("QTextBrowser { background:#F5F1E8; border:1px solid #DCCFB0; border-radius:10px; padding:6px; }");
    main->addWidget(m_chat, 1);
    // changement jour / nuit : les bulles sont du HTML, on les redessine avec les couleurs du nouveau mode
    connect(&ThemeGlobal::instance(), &ThemeGlobal::changed, this, [this]() {
        const auto deja = m_affiches;
        m_affiches.clear();
        m_chat->clear();
        for (const auto &m : deja)
            ajouterMessage(m.first, m.second);
    });

    m_etat = new QLabel("L'assistant écrit…");
    m_etat->setStyleSheet("color:#8A8375; font-style:italic;");
    m_etat->hide();
    main->addWidget(m_etat);

    // questions rapides (libellé, question envoyée)
    struct Puce { QString libelle, question; };
    const QList<Puce> suggestions = {
        {"Fiche du client", "Fiche du client sélectionné"},
        {"Anniversaires", "Quels anniversaires aujourd'hui et dans les prochains jours ?"},
        {"Prochain niveau", "Quels clients sont proches du niveau supérieur ?"},
        {"Meilleurs clients", "Qui sont les meilleurs clients ?"},
        {"Statistiques", "Statistiques de la clientèle"},
        {"Aide", "Aide : que peux-tu faire ?"}};
    QHBoxLayout *puces = new QHBoxLayout;
    puces->setSpacing(6);
    for (const Puce &p : suggestions) {
        QPushButton *b = new QPushButton(p.libelle);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet("QPushButton { background:#F6EDE4; color:#1F3A4D; border:1px solid #EADFD0;"
                         "  border-radius:12px; padding:5px 10px; font-weight:normal; }"
                         "QPushButton:hover { background:#EFE6D6; }");
        const QString question = p.question;
        connect(b, &QPushButton::clicked, this, [this, question]() { envoyer(question); });
        puces->addWidget(b);
    }
    puces->addStretch();
    main->addLayout(puces);

    // saisie
    QHBoxLayout *ls = new QHBoxLayout;
    m_saisie = new QLineEdit;
    m_saisie->setPlaceholderText("Posez une question, ou tapez un nom, un e-mail, un téléphone ou un CIN…");
    m_saisie->setMinimumHeight(38);
    m_envoyer = new QPushButton("Envoyer");
    m_envoyer->setMinimumHeight(38);
    m_envoyer->setStyleSheet(
        "QPushButton { background:#8B1E2D; color:#FFFFFF; border:1px solid #8B1E2D; border-radius:7px;"
        "  padding:7px 18px; font-weight:bold; }"
        "QPushButton:hover { background:#711824; border-color:#711824; }");
    ls->addWidget(m_saisie, 1);
    ls->addWidget(m_envoyer);
    main->addLayout(ls);
    connect(m_saisie, &QLineEdit::returnPressed, this, [this]() { envoyer(m_saisie->text()); });
    connect(m_envoyer, &QPushButton::clicked, this, [this]() { envoyer(m_saisie->text()); });

    // réglages du moteur : assistant intégré ou IA locale (Ollama)
    QSettings reglages("AtelierVintageCouture", "gestion-clients");
    QHBoxLayout *lr = new QHBoxLayout;
    m_mode = new QComboBox;
    m_mode->addItems({"Assistant intégré (hors ligne)", "IA locale Ollama (gratuit, sans clé)"});
    m_mode->setCurrentIndex(qBound(0, reglages.value("ia/moteur", 1).toInt(), 1));
    m_modele = new QLineEdit;
    m_modele->setPlaceholderText("Modèle Ollama (ex : llama3.2)");
    m_modele->setText(reglages.value("ia/modele", "llama3.2").toString());
    m_modele->setVisible(m_mode->currentIndex() == 1);
    lr->addWidget(m_mode);
    lr->addWidget(m_modele, 1);
    main->addLayout(lr);
    connect(m_mode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int i) {
        m_modele->setVisible(i == 1);
        QSettings("AtelierVintageCouture", "gestion-clients").setValue("ia/moteur", i);
    });
    connect(m_modele, &QLineEdit::editingFinished, this, [this]() {
        QSettings("AtelierVintageCouture", "gestion-clients").setValue("ia/modele", m_modele->text().trimmed());
    });

    ajouterMessage(true, salutation());
    m_saisie->setFocus();
}

QString ChatDialog::salutation() const
{
    QString s = "Bonjour. Je suis l'assistant de l'atelier, réservé à l'équipe et au gérant. "
                "Je peux retrouver un client (nom, e-mail, téléphone, CIN ou code d'accès), donner ses points, son niveau et son "
                "anniversaire, proposer les modèles à lui présenter, sortir des statistiques et rappeler comment faire une "
                "opération dans le module. Tapez « aide » pour le détail.\n\n";
    if (m_courant.connu) {
        s += "Client sélectionné : " + resume(m_courant) + ".";
        if (AssistantIA::estAnniversaire(m_courant))
            s += "\n\n" + AssistantIA::texteAnniversaire(m_courant);
    } else {
        s += "Aucun client n'est sélectionné dans le tableau : donnez-moi un nom, un e-mail, un téléphone ou un CIN.";
    }
    return s;
}

void ChatDialog::ajouterMessage(bool bot, const QString &texte)
{
    m_affiches.append({bot, texte});
    QString html = texte.toHtmlEscaped();
    html.replace("\n", "<br>");
    static const QRegularExpression gras(R"(\*\*(.+?)\*\*)");
    html.replace(gras, "<b>\\1</b>");

    // bulles : creme / bordeaux le jour, bleu nuit / bordeaux la nuit
    const bool nuit = ThemeGlobal::sombre();
    const QString fondBot = nuit ? "#1E2A3A" : "#FFFDF9", bordBot = nuit ? "#344258" : "#EADFD0",
                  texteBot = nuit ? "#E3E9F0" : "#1F3A4D";
    QString bulle;
    if (bot) {
        bulle = QString("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr>"
                        "<td width=\"84%\"><table cellpadding=\"10\" cellspacing=\"0\" bgcolor=\"%2\" "
                        "style=\"border:1px solid %3;\"><tr><td><span style=\"color:%4;\">%1</span></td></tr></table></td>"
                        "<td></td></tr></table><br>").arg(html, fondBot, bordBot, texteBot);
    } else {
        bulle = QString("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr>"
                        "<td width=\"16%\"></td><td align=\"right\">"
                        "<table cellpadding=\"10\" cellspacing=\"0\" bgcolor=\"#8B1E2D\"><tr><td>"
                        "<span style=\"color:#FFFFFF;\">%1</span></td></tr></table></td></tr></table><br>").arg(html);
    }
    m_chat->append(bulle);
    m_chat->verticalScrollBar()->setValue(m_chat->verticalScrollBar()->maximum());
}

void ChatDialog::memoriser(const QString &role, const QString &texte)
{
    Message m;
    m.role = role;
    m.texte = texte;
    m_hist.append(m);
}

void ChatDialog::afficherReponse(const QString &reponse)
{
    m_etat->hide();
    m_occupe = false;
    m_envoyer->setEnabled(true);
    ajouterMessage(true, reponse);
    memoriser("assistant", reponse);
    m_saisie->setFocus();
}

void ChatDialog::envoyer(const QString &brut)
{
    const QString texte = brut.trimmed();
    if (texte.isEmpty() || m_occupe)
        return;

    ajouterMessage(false, texte);
    m_saisie->clear();
    memoriser("user", texte);

    m_occupe = true;
    m_envoyer->setEnabled(false);
    m_etat->show();

    if (m_mode->currentIndex() == 1) {
        repondreOllama(texte);
        return;
    }

    // assistant intégré : petite pause pour un échange naturel
    QTimer::singleShot(350, this, [this, texte]() {
        afficherReponse(AssistantIA::repondreLocal(texte, m_courant, m_clients));
    });
}

QString ChatDialog::promptSysteme() const
{
    QString s;
    s += "Tu es l'assistant interne de l'Atelier Vintage Couture. Tu t'adresses uniquement aux employés et au gérant de "
         "l'atelier (jamais à un client) pour les aider à gérer la clientèle : retrouver un client, consulter ses points, son "
         "niveau et son anniversaire, choisir les modèles à lui présenter, lire des statistiques, retrouver comment faire une "
         "opération dans le module Clients. Réponds toujours en français, de façon claire, professionnelle et concise "
         "(6 phrases maximum), sans mise en forme Markdown. Pour toute donnée sur un client ou sur l'atelier, utilise uniquement "
         "les informations ci-dessous ; n'invente ni client, ni prix, ni chiffre, et dis simplement quand l'information manque. "
         "Si la question est sans rapport avec le travail de l'atelier, réponds brièvement et ramène la conversation vers la "
         "gestion de la clientèle.\n\n";
    s += "INFORMATIONS DE L'ATELIER :\n" + AssistantIA::connaissances() + "\n";
    s += "DATE DU JOUR : " + QDate::currentDate().toString("dd/MM/yyyy") + "\n\n";

    // statistiques et annuaire (données de la base, lues dans le tableau de l'application ; le CIN n'est pas transmis)
    long long somme = 0;
    int nb[3] = {0, 0, 0};
    for (const ClientInfo &c : m_clients) {
        somme += c.points;
        const QString n = c.niveau.trimmed().toLower();
        ++nb[n == "or" ? 2 : (n == "argent" ? 1 : 0)];
    }
    s += QString("CLIENTÈLE : %1 client(s) ; Bronze %2, Argent %3, Or %4 ; %5 point(s) au total.\n")
             .arg(m_clients.size()).arg(nb[0]).arg(nb[1]).arg(nb[2]).arg(somme);
    s += "ANNUAIRE (nom ; niveau ; points ; naissance ; e-mail ; téléphone ; code d'accès) :\n";
    int n = 0;
    for (const ClientInfo &c : m_clients) {
        if (n++ >= 80) {
            s += QString("... et %1 autre(s) client(s) non listés.\n").arg(m_clients.size() - 80);
            break;
        }
        s += QString("- %1 ; %2 ; %3 ; %4 ; %5 ; %6 ; %7\n")
                 .arg(c.nom, c.niveau).arg(c.points)
                 .arg(c.naissance.isValid() ? c.naissance.toString("dd/MM/yyyy") : QString("inconnue"),
                      c.email, c.tel, c.code);
    }
    if (m_courant.connu) {
        s += "\nCLIENT SÉLECTIONNÉ DANS LE TABLEAU : " + m_courant.nom + " (" + AssistantIA::profil(m_courant) + ").\n";
        s += "Quand la question ne nomme personne, elle concerne ce client.\n";
        s += "Modèles les mieux adaptés à ce client :\n";
        for (const AssistantIA::Recommandation &r : AssistantIA::recommander(m_courant))
            s += QString("- %1 (%2), %3, correspondance %4 % : %5\n")
                     .arg(r.nom, r.maison, formatPrix(r.prix)).arg(r.taux).arg(r.raison);
        if (AssistantIA::estAnniversaire(m_courant))
            s += "C'est son anniversaire aujourd'hui : réduction à proposer de "
                 + QString::number(AssistantIA::reductionAnniversaire(m_courant.niveau))
                 + " % avec le code " + AssistantIA::codeAnniversaire(m_courant) + ".\n";
    } else {
        s += "\nAucun client n'est sélectionné dans le tableau.\n";
    }
    s += "Les réclamations sont consignées par l'employé ; propose de les enregistrer avec la commande « réclamation ».";
    return s;
}

QJsonArray ChatDialog::historique() const
{
    // 12 derniers messages, en alternant user / assistant
    QJsonArray msgs;
    const int debut = qMax(0, int(m_hist.size()) - 12);
    QString dernierRole;
    for (int i = debut; i < m_hist.size(); ++i) {
        const Message &m = m_hist.at(i);
        if (msgs.isEmpty() && m.role != "user")
            continue;
        if (!msgs.isEmpty() && m.role == dernierRole) {
            QJsonObject o = msgs.at(msgs.size() - 1).toObject();
            o["content"] = o.value("content").toString() + "\n" + m.texte;
            msgs.replace(msgs.size() - 1, o);
        } else {
            QJsonObject o;
            o["role"] = m.role;
            o["content"] = m.texte;
            msgs.append(o);
        }
        dernierRole = m.role;
    }
    return msgs;
}

void ChatDialog::repondreOllama(const QString &texte)
{
    QString modele = m_modele->text().trimmed();
    if (modele.isEmpty())
        modele = "llama3.2";

    QJsonArray msgs;
    QJsonObject sys;
    sys["role"] = "system";
    sys["content"] = promptSysteme();
    msgs.append(sys);
    const QJsonArray h = historique();
    for (const QJsonValue &v : h)
        msgs.append(v);

    QJsonObject corps;
    corps["model"] = modele;
    corps["messages"] = msgs;
    corps["stream"] = false;

    QNetworkRequest req(QUrl("http://localhost:11434/api/chat"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setTransferTimeout(180000);             // un modèle local peut être lent au premier message

    QNetworkReply *rep = m_net.post(req, QJsonDocument(corps).toJson(QJsonDocument::Compact));
    connect(rep, &QNetworkReply::finished, this, [this, rep, texte]() {
        const QByteArray data = rep->readAll();
        const QNetworkReply::NetworkError err = rep->error();
        const QString erreurReseau = rep->errorString();
        rep->deleteLater();

        const QJsonObject o = QJsonDocument::fromJson(data).object();
        const QString reponse = o.value("message").toObject().value("content").toString().trimmed();
        if (!reponse.isEmpty()) {
            afficherReponse(reponse);
            return;
        }

        QString detail = o.value("error").toString();
        if (err == QNetworkReply::ConnectionRefusedError)
            detail = "Ollama n'est pas lancé sur cet ordinateur";
        else if (detail.isEmpty())
            detail = erreurReseau;
        afficherReponse(AssistantIA::repondreLocal(texte, m_courant, m_clients) +
                        "\n\n(IA locale indisponible : " + detail + " — réponse de l'assistant intégré.)");
    });
}

}  // namespace Cli
