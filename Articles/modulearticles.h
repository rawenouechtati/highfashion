#pragma once
#include "article.h"
#include <QMap>
#include <QSet>
#include <QWidget>
#include <QListWidget>
#include <QPlainTextEdit>

class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPushButton;
class QSortFilterProxyModel;
class QSqlQueryModel;
class QStackedWidget;
class QTabWidget;
class QTableView;
class QTimer;
class QVBoxLayout;
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
#include <QChartView>
QT_CHARTS_USE_NAMESPACE
#else
class QChartView;
#endif

namespace Art {

class ModuleArticles : public QWidget
{
    Q_OBJECT
public:
    explicit ModuleArticles(QWidget *parent = nullptr);

    bool charger();
    void rafraichir();

    static bool ecrireFicheOrigine(const Article &a, double prixEstime, const QString &chemin, QString *erreur = nullptr);
    static bool ecrireCertificat(const Article &a, double prixEstime, const QString &chemin, const QString &lien,
                                 QString *erreur = nullptr);
    static QString lienFiche(const QString &cheminFiche, const QString &adresseEnLigne);
    bool genererDocuments(const QString &dossier);
    bool exporterCatalogue(const QString &chemin);

protected:
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void onAjouter();
    void onModifier();
    void onSupprimer();
    void onEnregistrer();
    void onAnnuler();
    void onLigneChoisie();
    void onTri(int index);
    void onRecherche(const QString &texte);
    void onEstimer();
    void onAppliquerPrix();
    void onCertificat();
    void onOuvrirFiche();
    void onArticleEstimation(int index);
    void onCatArticle();
    void onCatPhoto();
    void onCatRetirerPhoto();
    void onCatDescription();
    void onCatDescriptionAuto();
    void onCatExporter();
    void onCatOuvrir();

private:
    void construire();
    QWidget *construireCatalogue();
    QWidget *construireStatistiques();
    QWidget *construireEstimation();
    QWidget *construireCatalogueIllustre();
    void remplirCatalogueIllustre();
    void afficherArticleIllustre();
    void recharger(int idASelectionner = 0);
    void remplirListes();
    void mettreAJourStatistiques();
    void viderFiche();
    void remplirFiche(const Article &a);
    Article::Saisie lireSaisie() const;
    void validerChamp(const QString &cle, bool force = false);
    bool validerTout();
    void montrerToast(const QString &texte, const QString &type);
    const Article *trouver(int id) const;
    int idCourant() const { return idCourant_; }

    QVector<Article> cache_;
    int idCourant_ = 0;
    QSet<QString> touches_;
    double derniereEstimation_ = 0;
    QString derniereFiche_;
    QString dernierCatalogue_;

    QStackedWidget *stack_ = nullptr;
    QWidget *erreurPage_ = nullptr;
    QLabel *erreurTexte_ = nullptr;
    QTabWidget *tabs_ = nullptr;
    bool construit_ = false;

    QSqlQueryModel *model_ = nullptr;
    QSortFilterProxyModel *proxy_ = nullptr;
    QTableView *table_ = nullptr;
    QLineEdit *recherche_ = nullptr;
    QComboBox *tri_ = nullptr;
    QLabel *compte_ = nullptr;
    QLabel *ficheTitre_ = nullptr;
    QLineEdit *nom_ = nullptr, *prix_ = nullptr, *origine_ = nullptr;
    QComboBox *maison_ = nullptr, *decennie_ = nullptr, *categorie_ = nullptr, *etat_ = nullptr, *statut_ = nullptr, *service_ = nullptr;
    QDateEdit *date_ = nullptr;
    QMap<QString, QLabel *> erreurs_;
    QPushButton *btnEnregistrer_ = nullptr, *btnModifier_ = nullptr, *btnSupprimer_ = nullptr;

    QChartView *graphique_ = nullptr;
    QLabel *kpiTotal_ = nullptr, *kpiValeur_ = nullptr, *kpiMoyen_ = nullptr, *kpiDispo_ = nullptr;

    QComboBox *estArticle_ = nullptr, *estMaison_ = nullptr, *estDecennie_ = nullptr, *estEtat_ = nullptr;
    QLabel *estResultat_ = nullptr, *estQr_ = nullptr, *estLienInfo_ = nullptr;
    QLineEdit *estLien_ = nullptr;
    QPushButton *btnAppliquer_ = nullptr, *btnCertificat_ = nullptr, *btnOuvrirFiche_ = nullptr;

    QListWidget *catListe_ = nullptr;
    QLineEdit *catRecherche_ = nullptr;
    QLabel *catTitre_ = nullptr, *catPhoto_ = nullptr, *catInfo_ = nullptr, *catCompte_ = nullptr;
    QPlainTextEdit *catDescription_ = nullptr;
    QPushButton *btnCatPhoto_ = nullptr, *btnCatRetirer_ = nullptr, *btnCatDescription_ = nullptr, *btnCatAuto_ = nullptr;
    QPushButton *btnCatExporter_ = nullptr, *btnCatOuvrir_ = nullptr;
    int catIdCourant_ = 0;
    QLabel *toast_ = nullptr;
    QTimer *toastTimer_ = nullptr;
};

}
