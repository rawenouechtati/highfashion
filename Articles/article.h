#pragma once
#include <QDate>
#include <QList>
#include <QMap>
#include <QSqlQueryModel>
#include <QString>
#include <QStringList>
#include <QVector>

class Article
{
public:
    struct Saisie {
        QString nom, maison, decennie, etat, prix, categorie, origine, statut;
        int idService = 0;
        QDate date;
    };

    Article() = default;
    Article(int id, const QString &nom, const QString &maison, int decennie, const QString &etat, double prix,
            const QString &categorie, const QString &origine, const QString &statut, int idService, const QDate &date);

    int getId() const { return id; }
    QString getNom() const { return nom; }
    QString getMaison() const { return maison; }
    int getDecennie() const { return decennie; }
    QString getEtat() const { return etat; }
    double getPrix() const { return prix; }
    QString getCategorie() const { return categorie; }
    QString getOrigine() const { return origine; }
    QString getStatut() const { return statut; }
    int getIdService() const { return idService; }
    QDate getDate() const { return date; }
    void setId(int v) { id = v; }
    void setPrix(double v) { prix = v; }
    QString erreur() const { return erreur_; }

    bool ajouter();
    QSqlQueryModel *afficher();
    bool modifier();
    bool supprimer(int idArticle);

    static QVector<Article> tous(QString *erreur = nullptr);
    static bool tableAccessible(QString *erreur = nullptr);
    static bool existe(const QString &nom, const QString &maison, int ignorerId = 0);
    static QList<int> services(QString *erreur = nullptr);
    static QString messageErreur(const QString &texteOracle);

    static QMap<QString, QString> verifier(const Saisie &s, Article *out = nullptr);
    static QString verifierChamp(const QString &champ, const Saisie &s);

    static QStringList etats();
    static QStringList statuts();
    static QStringList categories();
    static bool categoriesFermees();
    static QStringList valeursAutorisees(const QString &colonne);
    static void relireContraintes();
    static void analyserCondition(const QString &condition, QMap<QString, QStringList> &out);
    static QStringList maisons();
    static QList<int> decennies();

    struct Prescription {
        QString matierePremiere;
        QString temperatureLavage;
        QString temperatureRepassage;
        QString modeEmploi;
    };
    static Prescription prescriptionEntretien(const Article &a);
    struct Estimation { double total = 0; double base = 0, maison = 0, decennie = 0, etat = 0; };
    static Estimation estimerPrix(const QString &maison, int decennie, const QString &etat);

private:
    int id = 0;
    QString nom, maison;
    int decennie = 0;
    QString etat;
    double prix = 0;
    QString categorie, origine, statut;
    int idService = 0;
    QDate date;
    QString erreur_;
};
