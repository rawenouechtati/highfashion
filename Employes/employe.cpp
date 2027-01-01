#include "employe.h"
#include "motdepasseutils.h"
#include "erreurbase.h"
#include "posteTravail.h"

#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QSqlError>
#include <QDebug>
#include <QRegularExpression>
#include <QVariant>

Employe::Employe()
    : m_id(-1), m_statut("Actif"), m_idService(-1)
{
}

Employe::Employe(int id, const QString &nom, const QString &prenom, const QString &poste,
                  const QString &email, const QString &telephone,
                  const QString &statut, const QString &motDePasse,
                  const QString &posteTravail, int idService)
    : m_id(id), m_nom(nom), m_prenom(prenom), m_poste(poste), m_email(email),
      m_telephone(telephone), m_statut(statut), m_motDePasse(motDePasse),
      m_posteTravail(posteTravail), m_idService(idService)
{
}

int Employe::id() const { return m_id; }
void Employe::setId(int id) { m_id = id; }

QString Employe::nom() const { return m_nom; }
void Employe::setNom(const QString &nom) { m_nom = nom; }

QString Employe::prenom() const { return m_prenom; }
void Employe::setPrenom(const QString &prenom) { m_prenom = prenom; }

QString Employe::poste() const { return m_poste; }
void Employe::setPoste(const QString &poste) { m_poste = poste; }

QString Employe::email() const { return m_email; }
void Employe::setEmail(const QString &email) { m_email = email; }

QString Employe::telephone() const { return m_telephone; }
void Employe::setTelephone(const QString &telephone) { m_telephone = telephone; }

QString Employe::statut() const { return m_statut; }
void Employe::setStatut(const QString &statut) { m_statut = statut; }

bool Employe::estGerant() const
{
    return m_poste.compare("Gérant", Qt::CaseInsensitive) == 0
           || m_poste.compare("Gerant", Qt::CaseInsensitive) == 0;
}

QString Employe::motDePasse() const { return m_motDePasse; }
void Employe::setMotDePasse(const QString &motDePasse) { m_motDePasse = motDePasse; }

QString Employe::posteTravail() const { return m_posteTravail; }
void Employe::setPosteTravail(const QString &posteTravail) { m_posteTravail = posteTravail; }

int Employe::idService() const { return m_idService; }
void Employe::setIdService(int idService) { m_idService = idService; }

QString Employe::idBadge() const { return m_idBadge; }
void Employe::setIdBadge(const QString &idBadge) { m_idBadge = idBadge; }

QString Employe::presence() const { return m_presence; }
void Employe::setPresence(const QString &presence) { m_presence = presence; }

QDateTime Employe::dernierPointage() const { return m_dernierPointage; }
void Employe::setDernierPointage(const QDateTime &dernierPointage) { m_dernierPointage = dernierPointage; }

QList<Employe> Employe::chargerTous(QString *erreur)
{
    QList<Employe> employes;

    QSqlQuery requete;
    if (!requete.exec("SELECT ID, NOM, PRENOM, POSTE, EMAIL, TELEPHONE, STATUT, MOT_DE_PASSE, "
                       "POSTE_TRAVAIL, ID_SERVICE FROM EMPLOYE ORDER BY ID")) {
        if (erreur)
            *erreur = erreurLisible(requete.lastError());
        return employes;
    }

    while (requete.next()) {
        const QVariant posteBrut = requete.value(8);
        employes.append(Employe(
            requete.value(0).toInt(),
            requete.value(1).toString(),
            requete.value(2).toString(),
            requete.value(3).toString(),
            requete.value(4).toString(),
            requete.value(5).toString(),
            requete.value(6).toString(),
            requete.value(7).toString(),
            posteBrut.toString(),
            requete.value(9).isNull() ? -1 : requete.value(9).toInt()
            ));
    }

    QSqlQuery pointages;
    if (pointages.exec("SELECT ID, ID_BADGE, PRESENCE, DERNIER_POINTAGE FROM EMPLOYE")) {
        QMap<int, int> position;
        for (int i = 0; i < employes.size(); ++i)
            position.insert(employes.at(i).m_id, i);
        while (pointages.next()) {
            const auto trouve = position.constFind(pointages.value(0).toInt());
            if (trouve == position.constEnd())
                continue;
            Employe &e = employes[trouve.value()];
            e.m_idBadge = pointages.value(1).toString();
            e.m_presence = pointages.value(2).toString();
            e.m_dernierPointage = pointages.value(3).toDateTime();
        }
    }
    return employes;
}

QMap<QString, Employe> Employe::occupantsParPoste(QString *erreur)
{
    QMap<QString, Employe> occupants;

    QSqlQuery requete;
    if (!requete.exec("SELECT POSTE_TRAVAIL, ID, NOM, PRENOM, POSTE, ID_SERVICE FROM EMPLOYE "
                       "WHERE POSTE_TRAVAIL IS NOT NULL")) {
        if (erreur)
            *erreur = erreurLisible(requete.lastError());
        return occupants;
    }

    while (requete.next()) {
        const QString poste = requete.value(0).toString();
        Employe e;
        e.setId(requete.value(1).toInt());
        e.setNom(requete.value(2).toString());
        e.setPrenom(requete.value(3).toString());
        e.setPoste(requete.value(4).toString());
        if (!requete.value(5).isNull())
            e.setIdService(requete.value(5).toInt());
        e.setPosteTravail(poste);
        occupants.insert(poste, e);
    }
    return occupants;
}

bool Employe::authentifier(const QString &email, const QString &motDePasseClair,
                            Employe &employeTrouve, QString *erreur)
{
    QSqlQuery requete;
    requete.prepare("SELECT ID, NOM, PRENOM, POSTE, EMAIL, TELEPHONE, STATUT, MOT_DE_PASSE, "
                     "POSTE_TRAVAIL, ID_SERVICE FROM EMPLOYE WHERE LOWER(EMAIL) = LOWER(:email)");
    requete.bindValue(":email", email.trimmed());

    if (!requete.exec()) {
        if (erreur)
            *erreur = erreurLisible(requete.lastError());
        return false;
    }

    if (!requete.next()) {
        qWarning() << "Connexion refusee : aucun employe avec l'email" << email.trimmed();
        return false;
    }

    const QString motDePasseHacheStocke = requete.value(7).toString().trimmed();
    if (hacherMotDePasse(motDePasseClair).compare(motDePasseHacheStocke, Qt::CaseInsensitive) != 0) {
        qWarning() << "Connexion refusee : mot de passe different pour" << email.trimmed()
                   << "- longueur en base :" << motDePasseHacheStocke.size()
                   << "(attendu 64 : empreinte SHA-256 en hexadecimal)";
        return false;
    }

    const QVariant posteBrut = requete.value(8);
    employeTrouve = Employe(
        requete.value(0).toInt(),
        requete.value(1).toString(),
        requete.value(2).toString(),
        requete.value(3).toString(),
        requete.value(4).toString(),
        requete.value(5).toString(),
        requete.value(6).toString(),
        motDePasseHacheStocke,
        posteBrut.toString(),
        requete.value(9).isNull() ? -1 : requete.value(9).toInt()
        );
    return true;
}

bool Employe::posteDejaOccupe(QString *erreur) const
{
    if (m_posteTravail.isEmpty())
        return false;

    QSqlQuery requete;
    requete.prepare("SELECT PRENOM, NOM FROM EMPLOYE WHERE POSTE_TRAVAIL = :poste AND ID != :monId");
    requete.bindValue(":poste", m_posteTravail);
    requete.bindValue(":monId", m_id);

    if (!requete.exec()) {
        if (erreur)
            *erreur = erreurLisible(requete.lastError());
        return true;
    }
    if (requete.next()) {
        if (erreur)
            *erreur = "Ce poste est déjà occupé par " + requete.value(0).toString()
                      + " " + requete.value(1).toString();
        return true;
    }
    return false;
}

bool Employe::ajouter(QString *erreur, QString *champ)
{
    if (!valider(erreur, champ, true))
        return false;

    if (m_statut.compare("Inactif", Qt::CaseInsensitive) == 0)
        m_posteTravail.clear();

    if (posteDejaOccupe(erreur)) {
        if (champ)
            *champ = "posteTravail";
        return false;
    }

    QSqlQuery requete;
    requete.prepare("INSERT INTO EMPLOYE (NOM, PRENOM, POSTE, EMAIL, TELEPHONE, STATUT, MOT_DE_PASSE, "
                     "POSTE_TRAVAIL, ID_SERVICE) "
                     "VALUES (:nom, :prenom, :poste, :email, :telephone, :statut, :motDePasse, "
                     ":posteTravail, :idService)");
    requete.bindValue(":idService", m_idService);
    requete.bindValue(":posteTravail", m_posteTravail.isEmpty() ? QVariant(QMetaType(QMetaType::QString))
                                                               : QVariant(m_posteTravail));
    requete.bindValue(":nom", m_nom);
    requete.bindValue(":prenom", m_prenom);
    requete.bindValue(":poste", m_poste);
    requete.bindValue(":email", m_email);
    requete.bindValue(":telephone", m_telephone);
    requete.bindValue(":statut", m_statut);
    requete.bindValue(":motDePasse", hacherMotDePasse(m_motDePasse));

    if (!requete.exec()) {
        if (erreur)
            *erreur = erreurLisible(requete.lastError(), champ);
        return false;
    }

    QSqlQuery requeteId;
    if (requeteId.exec("SELECT EMPLOYE_SEQ.CURRVAL FROM DUAL") && requeteId.next())
        m_id = requeteId.value(0).toInt();

    return true;
}

bool Employe::modifier(QString *erreur, QString *champ)
{
    if (!valider(erreur, champ, true))
        return false;

    if (m_statut.compare("Inactif", Qt::CaseInsensitive) == 0)
        m_posteTravail.clear();

    if (posteDejaOccupe(erreur)) {
        if (champ)
            *champ = "posteTravail";
        return false;
    }

    QSqlQuery requete;
    requete.prepare("UPDATE EMPLOYE SET NOM=:nom, PRENOM=:prenom, POSTE=:poste, EMAIL=:email, "
                     "TELEPHONE=:telephone, STATUT=:statut, POSTE_TRAVAIL=:posteTravail, "
                     "ID_SERVICE=:idService, MOT_DE_PASSE=:motDePasse WHERE ID=:id");
    requete.bindValue(":motDePasse", hacherMotDePasse(m_motDePasse));
    requete.bindValue(":posteTravail", m_posteTravail.isEmpty() ? QVariant(QMetaType(QMetaType::QString))
                                                               : QVariant(m_posteTravail));
    requete.bindValue(":nom", m_nom);
    requete.bindValue(":prenom", m_prenom);
    requete.bindValue(":poste", m_poste);
    requete.bindValue(":email", m_email);
    requete.bindValue(":telephone", m_telephone);
    requete.bindValue(":statut", m_statut);
    requete.bindValue(":idService", m_idService);
    requete.bindValue(":id", m_id);

    if (!requete.exec()) {
        if (erreur)
            *erreur = erreurLisible(requete.lastError(), champ);
        return false;
    }
    return true;
}

bool Employe::supprimer(QString *erreur)
{
    QSqlQuery requete;
    requete.prepare("DELETE FROM EMPLOYE WHERE ID = :id");
    requete.bindValue(":id", m_id);

    if (!requete.exec()) {
        if (erreur)
            *erreur = erreurLisible(requete.lastError());
        return false;
    }
    return true;
}

bool Employe::changerPosteTravail(const QString &poste, QString *erreur)
{
    const QString nouveauPoste = m_statut.compare("Inactif", Qt::CaseInsensitive) == 0 ? QString() : poste;

    const QString ancienPoste = m_posteTravail;
    m_posteTravail = nouveauPoste;
    if (posteDejaOccupe(erreur)) {
        m_posteTravail = ancienPoste;
        return false;
    }

    QSqlQuery requete;
    requete.prepare("UPDATE EMPLOYE SET POSTE_TRAVAIL = :poste WHERE ID = :id");
    requete.bindValue(":poste", nouveauPoste.isEmpty() ? QVariant(QMetaType(QMetaType::QString))
                                                       : QVariant(nouveauPoste));
    requete.bindValue(":id", m_id);

    if (!requete.exec()) {
        m_posteTravail = ancienPoste;
        if (erreur)
            *erreur = erreurLisible(requete.lastError());
        return false;
    }
    return true;
}

namespace {
bool s_protegerBadgeExistant = false;
}

void Employe::protegerBadgeExistant(bool actif)
{
    s_protegerBadgeExistant = actif;
}

bool Employe::badgeConnu(const QString &badge)
{
    const QString numero = normaliserBadge(badge);
    if (numero.isEmpty())
        return false;
    QSqlQuery recherche;
    recherche.prepare("SELECT 1 FROM EMPLOYE "
                      "WHERE REPLACE(REPLACE(REPLACE(UPPER(ID_BADGE), ' ', ''), ':', ''), '-', '') = :badge");
    recherche.bindValue(":badge", numero);
    return recherche.exec() && recherche.next();
}

bool Employe::attribuerBadge(const QString &badge, QString *erreur)
{
    const QString numero = normaliserBadge(badge);
    if (!numero.isEmpty() && !badgeValide(numero, erreur))
        return false;

    if (s_protegerBadgeExistant && !numero.isEmpty() && !m_idBadge.isEmpty()
            && normaliserBadge(m_idBadge) != numero) {
        if (erreur)
            *erreur = "Cet employé a déjà un badge";
        return false;
    }

    if (!numero.isEmpty()) {
        QSqlQuery autre;
        autre.prepare("SELECT PRENOM, NOM FROM EMPLOYE WHERE REPLACE(REPLACE(REPLACE(UPPER(ID_BADGE), ' ', ''), ':', ''), '-', '') = :badge AND ID != :monId");
        autre.bindValue(":badge", numero);
        autre.bindValue(":monId", m_id);
        if (!autre.exec()) {
            if (erreur)
                *erreur = erreurLisible(autre.lastError());
            return false;
        }
        if (autre.next()) {
            if (erreur)
                *erreur = "Ce badge est déjà attribué à " + autre.value(0).toString() + " "
                          + autre.value(1).toString();
            return false;
        }
    }

    QSqlQuery requete;
    requete.prepare("UPDATE EMPLOYE SET ID_BADGE = :badge WHERE ID = :id");
    requete.bindValue(":badge", numero.isEmpty() ? QVariant(QMetaType(QMetaType::QString))
                                                  : QVariant(numero));
    requete.bindValue(":id", m_id);
    if (!requete.exec()) {
        if (erreur)
            *erreur = erreurLisible(requete.lastError());
        return false;
    }
    m_idBadge = numero;
    return true;
}

Employe::ResultatPointage Employe::pointerBadge(const QString &badge, Employe *employe,
                                                QString *message)
{
    auto dire = [message](const QString &texte) { if (message) *message = texte; };

    const QString numero = normaliserBadge(badge);
    QString erreurFormat;
    if (!badgeValide(numero, &erreurFormat)) {
        dire(erreurFormat);
        return ResultatPointage::BadgeInvalide;
    }

    QSqlQuery recherche;
    recherche.prepare("SELECT ID, NOM, PRENOM, POSTE, STATUT, PRESENCE, ID_SERVICE FROM EMPLOYE "
                      "WHERE REPLACE(REPLACE(REPLACE(UPPER(ID_BADGE), ' ', ''), ':', ''), '-', '') = :badge");
    recherche.bindValue(":badge", numero);
    if (!recherche.exec()) {
        dire(erreurLisible(recherche.lastError()));
        return ResultatPointage::ErreurBase;
    }
    if (!recherche.next()) {
        dire("Badge inconnu : accès refusé");
        return ResultatPointage::BadgeInconnu;
    }

    Employe trouve;
    trouve.setId(recherche.value(0).toInt());
    trouve.setNom(recherche.value(1).toString());
    trouve.setPrenom(recherche.value(2).toString());
    trouve.setPoste(recherche.value(3).toString());
    trouve.setStatut(recherche.value(4).toString());
    trouve.setIdBadge(numero);
    trouve.setPresence(recherche.value(5).toString());
    trouve.setIdService(recherche.value(6).isNull() ? -1 : recherche.value(6).toInt());
    const QString nomComplet = trouve.prenom() + " " + trouve.nom();
    if (employe)
        *employe = trouve;

    if (trouve.statut().compare("Actif", Qt::CaseInsensitive) != 0) {
        dire(nomComplet + " n'est pas actif : accès refusé");
        return ResultatPointage::EmployeInactif;
    }

    const bool etaitPresent = trouve.presence() == "Present";
    const QString nouvellePresence = etaitPresent ? "Absent" : "Present";

    QSqlQuery maj;
    maj.prepare("UPDATE EMPLOYE SET PRESENCE = :presence, DERNIER_POINTAGE = CURRENT_TIMESTAMP "
                "WHERE ID = :id");
    maj.bindValue(":presence", nouvellePresence);
    maj.bindValue(":id", trouve.id());
    if (!maj.exec()) {
        dire(erreurLisible(maj.lastError()));
        return ResultatPointage::ErreurBase;
    }

    trouve.setPresence(nouvellePresence);
    trouve.setDernierPointage(QDateTime::currentDateTime());
    if (employe)
        *employe = trouve;
    dire(nomComplet + (etaitPresent ? " : sortie enregistrée" : " : entrée enregistrée"));
    return etaitPresent ? ResultatPointage::Sortie : ResultatPointage::Entree;
}

QStringList Employe::postes()
{
    return {"Gerant", "Couturier", "Vendeur", "Styliste"};
}

QStringList Employe::statuts()
{
    return {"Actif", "Inactif", "Conge"};
}

QString Employe::normaliserBadge(const QString &badge)
{
    QString propre = badge.trimmed().toUpper();
    propre.remove(QRegularExpression("[\\s:\\-]"));
    return propre;
}

bool Employe::badgeValide(const QString &badge, QString *erreur)
{
    static const QRegularExpression format("\\A[0-9A-F]{8,20}\\z");
    if (!format.match(badge).hasMatch()) {
        if (erreur)
            *erreur = "Le badge doit contenir de 8 à 20 chiffres ou lettres A à F (exemple 04A31B2C)";
        return false;
    }
    return true;
}

namespace {

bool nomOuPrenomValide(const QString &texte, const QString &libelle, const QString &article,
                       QString *erreur)
{
    auto echec = [erreur](const QString &message) {
        if (erreur)
            *erreur = message;
        return false;
    };

    const QString propre = texte.trimmed();
    if (propre.isEmpty())
        return echec(article + libelle + " est obligatoire");
    if (propre.size() > 100)
        return echec(article + libelle + " ne doit pas dépasser 100 caractères");

    static const QRegularExpression format(QStringLiteral("^[\\p{L} '\\-]+$"));
    if (!format.match(propre).hasMatch())
        return echec(article + libelle + " ne doit contenir que des lettres, espaces, apostrophes et tirets");
    return true;
}

}

bool Employe::nomValide(const QString &nom, QString *erreur)
{
    return nomOuPrenomValide(nom, "nom", "Le ", erreur);
}

bool Employe::prenomValide(const QString &prenom, QString *erreur)
{
    return nomOuPrenomValide(prenom, "prénom", "Le ", erreur);
}

bool Employe::telephoneValide(const QString &telephone, QString *erreur)
{
    auto echec = [erreur](const QString &message) {
        if (erreur)
            *erreur = message;
        return false;
    };
    if (telephone.trimmed().isEmpty())
        return echec("Le téléphone est obligatoire");
    static const QRegularExpression format(QStringLiteral("^\\d{8}$"));
    if (!format.match(telephone).hasMatch())
        return echec("Le téléphone doit contenir exactement 8 chiffres");
    return true;
}

bool Employe::emailValide(const QString &email, QString *erreur)
{
    auto echec = [erreur](const QString &message) {
        if (erreur)
            *erreur = message;
        return false;
    };
    const QString propre = email.trimmed();
    if (propre.isEmpty())
        return echec("L'email est obligatoire");
    if (propre.size() > 100)
        return echec("L'email ne doit pas dépasser 100 caractères");
    static const QRegularExpression format(
        QStringLiteral("^[A-Za-z0-9._%+\\-]+@[A-Za-z0-9.\\-]+\\.[A-Za-z]{2,}$"));
    if (!format.match(propre).hasMatch())
        return echec("L'email n'est pas valide (exemple : prenom.nom@exemple.com)");
    return true;
}

bool Employe::motDePasseValide(const QString &motDePasse, QString *erreur, bool obligatoire)
{
    if (motDePasse.isEmpty() && !obligatoire)
        return true;
    if (motDePasse.isEmpty()) {
        if (erreur)
            *erreur = "Le mot de passe est obligatoire";
        return false;
    }
    if (motDePasse.size() < 4) {
        if (erreur)
            *erreur = "Le mot de passe doit contenir au moins 4 caractères";
        return false;
    }
    return true;
}

bool Employe::posteValide(const QString &poste, QString *erreur)
{
    if (postes().contains(poste))
        return true;
    if (erreur)
        *erreur = "Veuillez choisir un poste";
    return false;
}

bool Employe::statutValide(const QString &statut, QString *erreur)
{
    if (statuts().contains(statut))
        return true;
    if (erreur)
        *erreur = "Veuillez choisir un statut";
    return false;
}

bool Employe::posteTravailValide(const QString &poste, QString *erreur)
{
    if (poste.isEmpty() || PosteTravail::estValide(poste))
        return true;
    if (erreur)
        *erreur = "Ce poste de travail n'est pas valide";
    return false;
}

QStringList Employe::typesService()
{
    return {"Location", "Restauration", "Nettoyage", "Authentification"};
}

QMap<QString, int> Employe::compterServicesParType(int idEmploye, QString *erreur)
{
    QMap<QString, int> nombreParType;
    for (const QString &type : typesService())
        nombreParType[type] = 0;

    QSqlQuery requete;
    requete.prepare("SELECT S.TYPE_SERVICE, COUNT(*) FROM EMPLOYE E "
                    "JOIN SERVICE S ON S.ID = E.ID_SERVICE "
                    "WHERE E.ID = :id GROUP BY S.TYPE_SERVICE");
    requete.bindValue(":id", idEmploye);

    if (!requete.exec()) {
        if (erreur)
            *erreur = erreurLisible(requete.lastError());
        return nombreParType;
    }

    while (requete.next())
        nombreParType[requete.value(0).toString()] = requete.value(1).toInt();
    return nombreParType;
}

bool Employe::serviceValide(const QString &idService, QString *erreur)
{
    bool ok = false;
    if (idService.toInt(&ok) > 0 && ok)
        return true;
    if (erreur)
        *erreur = "Veuillez choisir un service";
    return false;
}

QSqlQueryModel *Employe::listerServices(QString *erreur)
{
    auto *modele = new QSqlQueryModel();
    modele->setQuery("SELECT ID, TYPE_SERVICE FROM SERVICE ORDER BY ID");
    if (modele->lastError().isValid() && erreur)
        *erreur = erreurLisible(modele->lastError());
    return modele;
}

bool Employe::valider(QString *erreur, QString *champ, bool motDePasseObligatoire) const
{
    struct Controle { const char *champ; bool ok; QString message; };
    QString message;
    auto verifie = [&](const char *nomChamp, bool ok) {
        if (ok)
            return true;
        if (erreur)
            *erreur = message;
        if (champ)
            *champ = nomChamp;
        return false;
    };
    if (champ)
        champ->clear();

    return verifie("nom", nomValide(m_nom, &message))
        && verifie("prenom", prenomValide(m_prenom, &message))
        && verifie("poste", posteValide(m_poste, &message))
        && verifie("statut", statutValide(m_statut, &message))
        && verifie("email", emailValide(m_email, &message))
        && verifie("telephone", telephoneValide(m_telephone, &message))
        && verifie("posteTravail", posteTravailValide(m_posteTravail, &message))
        && verifie("service", serviceValide(QString::number(m_idService), &message))
        && verifie("motDePasse", motDePasseValide(m_motDePasse, &message, motDePasseObligatoire));
}
