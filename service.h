#ifndef SERVICE_H
#define SERVICE_H

#include <QString>
#include <QDate>
#include <QSqlQueryModel>
#include <QVector>
#include <QStringList>
#include <QPair>

typedef QVector<QPair<int, QString>> ListeChoix;

struct AlerteService {
    int niveau;
    QString message;
};

struct ChargeEmploye {
    QString nom;
    int actifs = 0;
    int enRetard = 0;
};

struct PenaliteLocation {
    bool applicable = false;
    bool termine = false;
    bool plafonnee = false;
    int joursRetard = 0;
    double penaliteJour = 0;
    double caution = 0;
    double penalite = 0;
    double retenue = 0;
    double cautionARendre = 0;
    double resteAPayer = 0;
};

enum class ModeleMail { Auto, Confirmation, Rappel, Retard };

class Service
{
public:
    static constexpr int CAPACITE_EMPLOYE = 3;
    static constexpr double TAUX_CAUTION       = 0.30;
    static constexpr double TAUX_PENALITE_JOUR = 0.10;
    static constexpr double PLAFOND_PENALITE   = 1.00;
    QString id, reference, article, client, type, employe, statut;
    int idClient = 0;
    QDate debut, fin;
    double tarif, cout, acompte;
    double caution = 0;

    Service();
    Service(QString id, QString article, QString client, QString type, QString employe,
            QDate debut, QDate fin, double tarif, double cout, double acompte, QString statut);

    bool ajouter();
    bool modifier();
    bool supprimer(QString id);

    QSqlQueryModel* afficher();
    static QVector<Service> chargerDepuisDb();

    bool valider(QString &erreur) const;

    QVector<AlerteService> genererAlertes() const;

    static QVector<ChargeEmploye> chargeParEmploye(const QVector<Service> &services,
                                                   const QDate &jour,
                                                   const QStringList &employes);

    static bool liensBloquants(const QString &id, int &employes, int &articles);

    static QVector<AlerteService> detecterAnomalies(const Service &s, const QVector<Service> &tous);

    static double cautionParDefaut(double tarif);
    static PenaliteLocation calculerPenalite(const Service &s, const QDate &retourReel = QDate());

    static ModeleMail modeleMailAuto(const Service &s);
    static void composerMail(const Service &s, ModeleMail m, const QString &nomClient,
                             QString &sujet, QString &corps);
    static QDate dernierMail(const QString &reference, ModeleMail m);
    static void noterMailPrepare(const QString &reference, ModeleMail m);
    static QString emailClient(int idClient);

    static bool existe(const QString &id);

    static QStringList listerArticles();
    static ListeChoix listerClients();
    static QStringList listerEmployes();
};

#endif
