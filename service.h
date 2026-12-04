#ifndef SERVICE_H
#define SERVICE_H

#include <QString>
#include <QDate>
#include <QSqlQueryModel>
#include <QVector>
#include <QStringList>
#include <QPair>

typedef QVector<QPair<int, QString>> ListeChoix;

// Alerte intelligente d'un service
struct AlerteService {
    int niveau;        // 0 = urgent, 1 = a surveiller, 2 = information
    QString message;
};

// Charge d'un employe pour un jour donne (planning)
struct ChargeEmploye {
    QString nom;
    int actifs = 0;      // services non termines qui l'occupent ce jour
    int enRetard = 0;    // dont en retard
};

// Caution et penalite de retard d'une location (calcul local, lecture seule)
struct PenaliteLocation {
    bool applicable = false;   // seulement pour le type "Location"
    bool termine = false;      // article deja restitue
    bool plafonnee = false;    // penalite limitee au plafond
    int joursRetard = 0;       // jours entre la date prevue et la restitution (ou aujourd'hui)
    double penaliteJour = 0;   // montant d'une journee de retard
    double caution = 0;
    double penalite = 0;       // penalite totale
    double retenue = 0;        // part de la penalite prelevee sur la caution
    double cautionARendre = 0;
    double resteAPayer = 0;    // penalite qui depasse la caution
};

// E-mails au client
enum class ModeleMail { Auto, Confirmation, Rappel, Retard };

class Service
{
public:
    static constexpr int CAPACITE_EMPLOYE = 3;   // services simultanes qu'un employe peut tenir
    static constexpr double TAUX_CAUTION       = 0.30;  // caution par defaut : 30 % du tarif
    static constexpr double TAUX_PENALITE_JOUR = 0.10;  // penalite : 10 % du tarif par jour de retard
    static constexpr double PLAFOND_PENALITE   = 1.00;  // penalite plafonnee a 100 % du tarif
    // Attributs (données)
    QString id, reference, article, client, type, employe, statut;
    int idClient = 0;      // lien Service-Client (table PASSER), 0 = aucun
    QDate debut, fin;
    double tarif, cout, acompte;
    double caution = 0;    // caution demandee (Location) : stockee localement, pas dans Oracle

    // Constructeurs
    Service();
    Service(QString id, QString article, QString client, QString type, QString employe,
            QDate debut, QDate fin, double tarif, double cout, double acompte, QString statut);

    // CRUD (Fonctionnalités de base)
    bool ajouter();
    bool modifier();
    bool supprimer(QString id);

    // Afficher (retourne un modèle pour la vue)
    QSqlQueryModel* afficher();
    static QVector<Service> chargerDepuisDb();

    // Contrôle de saisie (validation avant enregistrement)
    // Retourne true si le service est valide.
    // En cas d'erreur, retourne false et remplit "erreur" avec un message clair.
    bool valider(QString &erreur) const;

    // Alertes intelligentes (retard, perte, matiere, solde, marge...), triees par niveau
    QVector<AlerteService> genererAlertes() const;

    // Charge de travail par employe pour un jour donne (jauges du Planning)
    static QVector<ChargeEmploye> chargeParEmploye(const QVector<Service> &services,
                                                   const QDate &jour,
                                                   const QStringList &employes);

    // Employes / articles encore rattaches a ce service (ils empechent sa suppression).
    // Retourne false si la verification n'a pas pu etre faite.
    static bool liensBloquants(const QString &id, int &employes, int &articles);

    // Detection d'anomalies (controle qualite) : niveau 0 = grave, 1 = suspect, 2 = information
    static QVector<AlerteService> detecterAnomalies(const Service &s, const QVector<Service> &tous);

    // Caution proposee par defaut (30 % du tarif, arrondie au centime)
    static double cautionParDefaut(double tarif);
    // Penalite de retard d'une location. "retourReel" (facultatif) simule une restitution a cette date.
    static PenaliteLocation calculerPenalite(const Service &s, const QDate &retourReel = QDate());

    // E-mails au client : modele choisi automatiquement, composition, anti-doublon du jour
    static ModeleMail modeleMailAuto(const Service &s);
    static void composerMail(const Service &s, ModeleMail m, const QString &nomClient,
                             QString &sujet, QString &corps);
    static QDate dernierMail(const QString &reference, ModeleMail m);
    static void noterMailPrepare(const QString &reference, ModeleMail m);
    // E-mail du client (table CLIENT, lecture seule) ; vide si introuvable
    static QString emailClient(int idClient);

    static bool existe(const QString &id);

    // Listes pour les ComboBox de la fiche (lues dans Oracle)
    static QStringList listerArticles();
    static ListeChoix listerClients();   // (ID Oracle, "Prénom Nom")
    static QStringList listerEmployes();
};

#endif // SERVICE_H