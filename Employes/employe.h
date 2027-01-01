#ifndef EMPLOYE_H
#define EMPLOYE_H

#include <QString>
#include <QStringList>
#include <QList>
#include <QMap>
#include <QDateTime>

class QSqlQueryModel;

class Employe
{
public:
    Employe();
    Employe(int id, const QString &nom, const QString &prenom, const QString &poste,
            const QString &email, const QString &telephone,
            const QString &statut, const QString &motDePasse,
            const QString &posteTravail = QString(), int idService = -1);

    int id() const;
    void setId(int id);

    QString nom() const;
    void setNom(const QString &nom);

    QString prenom() const;
    void setPrenom(const QString &prenom);

    QString poste() const;
    void setPoste(const QString &poste);

    QString email() const;
    void setEmail(const QString &email);

    QString telephone() const;
    void setTelephone(const QString &telephone);

    QString statut() const;
    void setStatut(const QString &statut);

    QString motDePasse() const;
    void setMotDePasse(const QString &motDePasse);

    QString posteTravail() const;
    void setPosteTravail(const QString &posteTravail);

    int idService() const;
    void setIdService(int idService);

    bool estGerant() const;

    QString idBadge() const;
    void setIdBadge(const QString &idBadge);
    QString presence() const;
    void setPresence(const QString &presence);
    QDateTime dernierPointage() const;
    void setDernierPointage(const QDateTime &dernierPointage);

    static bool nomValide(const QString &nom, QString *erreur = nullptr);
    static bool prenomValide(const QString &prenom, QString *erreur = nullptr);
    static bool telephoneValide(const QString &telephone, QString *erreur = nullptr);
    static bool emailValide(const QString &email, QString *erreur = nullptr);
    static bool motDePasseValide(const QString &motDePasse, QString *erreur = nullptr, bool obligatoire = true);
    static bool posteValide(const QString &poste, QString *erreur = nullptr);
    static bool statutValide(const QString &statut, QString *erreur = nullptr);
    static bool posteTravailValide(const QString &poste, QString *erreur = nullptr);
    static bool serviceValide(const QString &idService, QString *erreur = nullptr);
    static bool badgeValide(const QString &badge, QString *erreur = nullptr);
    static QString normaliserBadge(const QString &badge);
    static bool badgeConnu(const QString &badge);
    static void protegerBadgeExistant(bool actif);
    static QStringList postes();
    static QStringList statuts();

    static QList<Employe> chargerTous(QString *erreur = nullptr);

    static QSqlQueryModel *listerServices(QString *erreur = nullptr);

    static QStringList typesService();

    static QMap<QString, int> compterServicesParType(int idEmploye, QString *erreur = nullptr);

    static QMap<QString, Employe> occupantsParPoste(QString *erreur = nullptr);

    static bool authentifier(const QString &email, const QString &motDePasseClair,
                              Employe &employeTrouve, QString *erreur = nullptr);

    bool ajouter(QString *erreur = nullptr, QString *champ = nullptr);
    bool modifier(QString *erreur = nullptr, QString *champ = nullptr);
    bool supprimer(QString *erreur = nullptr);

    bool changerPosteTravail(const QString &poste, QString *erreur = nullptr);

    bool attribuerBadge(const QString &badge, QString *erreur = nullptr);

    enum class ResultatPointage {
        Entree,
        Sortie,
        BadgeInvalide,
        BadgeInconnu,
        EmployeInactif,
        ErreurBase
    };

    static ResultatPointage pointerBadge(const QString &badge, Employe *employe = nullptr,
                                         QString *message = nullptr);

private:
    bool valider(QString *erreur, QString *champ, bool motDePasseObligatoire) const;

    bool posteDejaOccupe(QString *erreur) const;

    int m_id;
    QString m_nom;
    QString m_prenom;
    QString m_poste;
    QString m_email;
    QString m_telephone;
    QString m_statut;
    QString m_motDePasse;
    QString m_posteTravail;
    int m_idService;
    QString m_idBadge;
    QString m_presence;
    QDateTime m_dernierPointage;
};

#endif
