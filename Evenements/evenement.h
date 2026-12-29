#ifndef EVENEMENT_H
#define EVENEMENT_H

#include <QDate>
#include <QString>
#include <QStringList>
#include <QVector>

struct ClientEvenement
{
    int     id = 0;
    QString nom, prenom, email, telephone, niveau, statut;
    QString codeAcces;
    QString nomComplet() const { return (prenom + QLatin1Char(' ') + nom).simplified(); }
};

class Evenement
{
public:
    Evenement() = default;
    Evenement(int id, const QString &nom, const QString &type, const QDate &date,
              const QString &heure, const QString &lieu, const QString &description,
              int capacite, const QString &statut, const QString &imageAffiche);

    int     id() const            { return m_id; }
    QString nom() const           { return m_nom; }
    QString type() const          { return m_type; }
    QDate   date() const          { return m_date; }
    QString heure() const         { return m_heure; }
    QString lieu() const          { return m_lieu; }
    QString description() const   { return m_description; }
    int     capacite() const      { return m_capacite; }
    QString statut() const        { return m_statut; }
    QString imageAffiche() const  { return m_image; }
    int     idClient() const      { return m_idClient; }
    QString nomClient() const     { return m_nomClient; }

    void setId(int v)                      { m_id = v; }
    void setNom(const QString &v)          { m_nom = v; }
    void setType(const QString &v)         { m_type = v; }
    void setDate(const QDate &v)           { m_date = v; }
    void setHeure(const QString &v)        { m_heure = v; }
    void setLieu(const QString &v)         { m_lieu = v; }
    void setDescription(const QString &v)  { m_description = v; }
    void setCapacite(int v)                { m_capacite = v; }
    void setStatut(const QString &v)       { m_statut = v; }
    void setImageAffiche(const QString &v) { m_image = v; }
    void setIdClient(int v)                { m_idClient = v; }
    void setNomClient(const QString &v)    { m_nomClient = v; }

    bool valider(QString *erreur = nullptr) const;

    bool ajouter();
    bool modifier() const;
    static bool supprimer(int id);
    static QVector<Evenement> afficher();
    static bool trouver(int id, Evenement *resultat);

    enum class Tri { DateAsc, DateDesc, LieuPlusFrequent, NomAsc };
    static QVector<Evenement> rechercher(const QString &texte, Tri tri = Tri::DateAsc);

    static bool ajouterParticipant(int idEvenement, int idEmploye);
    static bool retirerParticipant(int idEvenement, int idEmploye);
    static int  nombreParticipants(int idEvenement);

    static QStringList typesAutorises();
    static QStringList statutsAutorises();

    static bool liaisonClientDisponible();
    static QVector<ClientEvenement> listerClients();

    static QString derniereErreur();

private:
    static Evenement depuisRequete(class QSqlQuery &q);
    void lierValeurs(class QSqlQuery &q) const;

    int     m_id = 0;
    QString m_nom, m_type, m_heure, m_lieu, m_description, m_statut, m_image;
    QDate   m_date;
    int     m_capacite = 0;
    int     m_idClient = 0;
    QString m_nomClient;
};

#endif
