#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QDate>
#include <QList>
#include <QMap>
#include <QString>
#include <QVector>
#include <QHash>
#include <QRect>
#include <QSize>
#include <QStringList>
#include "service.h"
#include "employe.h"
#include "posteTravail.h"
#include "pointagebadge.h"
#include "evenement.h"

namespace Mat { class ModuleMatieres; }
class Arduino;
class PosterService;
namespace Art { class ModuleArticles; }
namespace Cli { class ModuleClients; }
class MaterialsStandaloneWindow;

class QLabel;
class QListWidgetItem;
class QTextEdit;
class QPushButton;
class QComboBox;
class QSpinBox;
class QDoubleSpinBox;
class QScrollArea;
class QBoxLayout;
class QResizeEvent;
class PlanPostes;
class RepartitionPostes;
class ValidationFormulaire;
class QFrame;
class QGridLayout;
class QTimer;
class QWidget;

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

// === MODULE CLIENT : widget de diagramme (repartition des clients par niveau) ===
class DiagrammeWidget : public QWidget
{
public:
    explicit DiagrammeWidget(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumHeight(120);
    }
    void setDonnees(const QVector<int> &c, int sel, const QStringList &n = QStringList())
    { comptes = c; trancheSel = sel; noms = n; update(); }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QVector<int> comptes = QVector<int>(5, 0);
    int trancheSel = -1;
    QStringList noms;
};

// === MODULE EVENEMENT : ligne du tableau "Clients invites" (un client + ses evenements) ===
struct ClientInviteEvenement
{
    int     id = 0;
    QString nom, image, email, telephone, niveau, statut, codeAcces;
};

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(const Employe &employeConnecte = Employe(), QWidget *parent = nullptr);
    ~MainWindow();

    enum PageModule {
        PageEmploye   = 0,
        PageService   = 1,
        PageClient    = 2,
        PageArticle   = 3,
        PageMatiere   = 4,
        PageEvenement = 5
    };

signals:
    void deconnexionDemandee();

protected:
    void resizeEvent(QResizeEvent *e) override;

    // === SLOTS GÉNÉRAUX ===   navigation entre les modules (stackedWidget principal)
private slots:
    void allerVersEmployes();
    void allerVersServices();
    void allerVersClients();
    void allerVersArticles();
    void allerVersMatieres();
    void allerVersEvenements();

private:
    void connecterNavigation();
    Ui::MainWindow *ui;
    // === FIN SLOTS GÉNÉRAUX ===

    // === MODULE POINTAGE (badge RFID -> Oracle -> porte -> notification) ===
private:
    void notifierPointage(const Employe &employe, Employe::ResultatPointage resultat,
                          const QString &message);
    void afficherNotification(const QString &texte, const QString &couleur);
    // === FIN MODULE POINTAGE ===

    // === MODULE SERVICE ===
private slots:
    void onRowSelected();
    void recalc();
    void onSave();
    void onCancel();
    void onSearch(const QString &text);
    void exportPdf();
    void genererRecu();
    void envoyerRappels();
    void onAjouter();
    void onModifier();
    void onSupprimer();
    void onPlanning();
    void onPreparerMailClient();
    bool envoyerMailSmtp(const QString &dest, const QString &sujet, const QString &corps, QString &erreur);


private:
    void initialiserModuleService();
    void remplirListesService();
    void setupSidebar();
    void setupHeader();
    void setupFiche();
    void setupTable();
    void setupChart();
    void setupStatusBar();
    void setupLayout();
    void applyResponsive();

    void loadDemoData();
    void fillRow(int row);
    void applyRowStyle(int row);
    void fillForm(int idx);
    void updateChart();
    void updateBanner();
    void trierServices(int col, Qt::SortOrder ordre);
    int m_triCol = -1;
    Qt::SortOrder m_triOrdre = Qt::AscendingOrder;
    void updateCount();
    QVector<int> trouverConflits(const Service &s, int ignore) const;
    void verifierConflit();
    void rafraichirAlertes(const Service &s);
    QTimer *m_timerAlertes = nullptr;

    QVector<Service> m_services;
    int m_current = -1;

    QComboBox   *cmbEmploye = nullptr;
    QLabel      *lblSoldeVal = nullptr;
    QLabel      *lblBenefVal = nullptr;
    QLabel      *lblCount = nullptr;
    QTextEdit   *txtAlertes = nullptr;
    QDoubleSpinBox *spinCaution = nullptr;
    QComboBox   *cmbModeleMail = nullptr;
    bool m_cautionManuelle = false;
    Service serviceDepuisFormulaire() const;
    QPushButton *btnMailClient = nullptr;
    QPushButton *btnExportPDF = nullptr;
    QPushButton *btnRappels = nullptr;
    QPushButton *btnGenerer = nullptr;
    QPushButton *btnEnregistrer = nullptr;
    QPushButton *btnAnnuler = nullptr;

    QLabel      *lblSousTitre = nullptr;
    QLabel      *lblConflit = nullptr;
    QWidget *colDetails = nullptr;
    QBoxLayout  *m_content = nullptr;
    int          m_layoutState = -1;
    // === FIN MODULE SERVICE ===

    // === MODULE EMPLOYE ===
private slots:
    void onAjouterEmployeClicked();
    void onModifierEmployeClicked();
    void onSupprimerEmployeClicked();
    void onEnregistrerEmployeClicked();
    void onAnnulerEmployeClicked();
    void onLigneEmployeSelectionnee(int row, int column);
    void onRechercheEmployeChanged(const QString &texte);
    void onExporterDocumentRHClicked();

private:
    void initialiserModuleEmploye();
    void actualiserTableauEmployes();
    void viderFormulaireEmploye();
    void chargerFormulaireDepuisEmploye(const Employe &e);
    void chargerEmployesDepuisBase();
    void appliquerRestrictionsSelonPosteEmploye();
    void chargerPostesTravailDepuisBase();
    void construirePlanDisponibilitePostes();
    void configurerFormulaireEmploye();
    void afficherErreurModeleEmploye(const QString &champ, const QString &message);
    void adapterMiseEnPageEmploye();
    void remplirComboServicesEmploye();
    void remplirComboPostesTravail();
    void changerMonPosteTravail(const QString &poste);
    void construireRadarStatistiques();
    void rafraichirPostesTravail();
    void construireGraphiqueStatistiquesEmploye();

    Employe m_employeConnecte;
    PointageBadge *m_pointage = nullptr;
    QList<Employe> m_employes;
    int m_ligneEmployeSelectionnee = -1;
    bool m_modeModificationEmploye = false;

    QMap<QString, Employe> m_occupants;
    bool m_erreurPostesSignalee = false;
    QComboBox *m_comboServiceEmploye = nullptr;
    ValidationFormulaire *m_validationEmploye = nullptr;
    RepartitionPostes *m_repartition = nullptr;
    PlanPostes *m_planPostesGerant = nullptr;
    PlanPostes *m_planPostesEmploye = nullptr;
    QPushButton *m_boutonMonPoste = nullptr;
    QLabel *m_pictoMonPoste = nullptr;
    QLabel *m_titreMonPoste = nullptr;
    QLabel *m_detailMonPoste = nullptr;
    QLabel *m_valeursStatut[3] = {nullptr, nullptr, nullptr};
    QMap<int, QString> m_libellesServices;
    QTimer *m_timerPostes = nullptr;
    QLabel *m_lblRoleEmpl = nullptr;
    // === FIN MODULE EMPLOYE ===

    // === MODULE CLIENT ===
private slots:
    void on_cli_pushButton_6_clicked();
    void on_cli_pushButtonOuvrir_clicked();
    void on_cli_pushButtonEnregistrer_clicked();
    void on_cli_pushButtonAnnuler_clicked();
    void on_cli_pushButton_4_clicked();
    void onDeconnexionClientClicked();
    void rechercherClients(const QString &texte);
    void trierClients();
    void onAjouterClientClicked();
    void onModifierClientClicked();
    void exporterListeClientsPdf();

private:
    void initialiserModuleClient();
    void ouvrirModuleClients();
    Cli::ModuleClients *m_moduleClients = nullptr;
    void viderChampsClient();
    bool emailClientValide(const QString &email) const;
    void chargerClients();
    void majDiagrammeClient();
    void activerMenuClient(QPushButton *actif);
    void collecterGeometriesClient(QWidget *parent);
    void appliquerEchelleClient();

    bool m_modeAjoutClient = false;
    bool m_modeModifClient = false;
    int m_ligneModifClient = -1;
    int m_idModifClient = -1;
    QTimer *m_timerHorlogeClient = nullptr;
    QList<QPushButton*> m_boutonsMenuClient;
    QString m_styleMenuActifClient;
    QString m_styleMenuNormalClient;
    DiagrammeWidget *m_diagrammeClient = nullptr;
    QComboBox *m_cmbNiveauClient = nullptr;
    QComboBox *m_cmbStatutClient = nullptr;
    QHash<QWidget*, QRect> m_geomOrigClient;
    QSize m_baseSizeClient;
    // === FIN MODULE CLIENT ===

    // === MODULE ARTICLE ===   (Aziz)
private slots:
    void onDeconnexionArticleClicked();

private:
    void initialiserModuleArticle();
    void ouvrirModuleArticle();
    Art::ModuleArticles *m_moduleArticles = nullptr;
    // === FIN MODULE ARTICLE ===

    // === MODULE MATIERE PREMIERE ===   (Ahmed)
private slots:
    void onDeconnexionMatiereClicked();

private:
    void initialiserModuleMatiere();
    void ouvrirModuleMatiere();
    Mat::ModuleMatieres *m_moduleMatieres = nullptr;
    MaterialsStandaloneWindow *m_materialsStandaloneWindow = nullptr;
    // === FIN MODULE MATIERE PREMIERE ===

    // === MODULE EVENEMENT ===   (Melek : ex-projet GEvents, version "fond Atelier")
private slots:
    void enregistrerEvenement();
    void supprimerEvenement();
    void modifierEvenement();
    void choisirImageEvenement();
    void rechercherEvenements(const QString &texte);
    void trierEvenements(int index);
    void filtrerEvenements(int index);

    void onAjouterEvenementClicked();
    void onAnnulerEvenementClicked();
    void onReinitialiserEvenementClicked();
    void onSelectionEvenementChanged();
    void onCalendrierEvenementClicked(const QDate &date);
    void onDeconnexionEvenementClicked();

    void afficherListeEvenements();
    void afficherCalendrierEvenements();
    void afficherEvenementsParType();
    void afficherEvenementsParLieu();
    void afficherClientsEvenement();
    void majListeJourEvenement();
    void ouvrirEvenementDuJour();
    void onJourEvenementActivated(QListWidgetItem *item);

    void onTousLesClientsEvenement();
    void exporterInvitationClient();
    void exporterInvitationEvenement();

    void ajouterClientEvenement();
    void modifierClientEvenement();
    void supprimerClientEvenement();
    void nouveauClientDepuisFicheEvenement();

    void genererAfficheEvenement();
    void voirAfficheEvenement();
    void parametresIAEvenement();
    void onAfficheEvenementTerminee(int idEvenement, const QImage &affiche, const QString &mode,
                                    const QString &message);

    void onBoutonBorneEvenement();
    void reconnecterBorneEvenement();
    void onBorneDetectee(const QString &port);
    void traiterMessageBorne(const QString &ligne);
    void afficherCompteurEvenement();

private:
    void initialiserModuleEvenement();

    void chargerEvenements();
    void chargerClientsEvenement();
    QString dossierDonneesEvenement() const;
    const Evenement *trouverEvenementParId(int id) const;
    const ClientEvenement *trouverClientEvenement(int id) const;

    void rafraichirEvenements(int selectId = -1);
    void remplirTableEvenements(int selectId);
    void ajusterLignesEvenements();
    QVector<Evenement> evenementsFiltresTries() const;
    void majCombosFiltreEvenement();
    void majCartesEvenement();
    void majBarresEvenement();
    void majLieuxEvenement();
    void majMarquesCalendrierEvenement();
    void ouvrirEvenementDansFiche(int id);
    QDate dateInitialeCalendrierEvenement() const;
    static QWidget *creerBadgeEvenement(const QString &statut);
    static int largeurBadgeEvenement(const QString &statut);

    void appliquerThemeEvenement(bool sombre);
    QString styleFondEvenement() const;

    int  idEvenementSelectionne() const;
    void viderFicheEvenement();
    void remplirFicheEvenement(const Evenement &e);
    Evenement donneesFicheEvenement();
    void definirApercuEvenement(const QString &path);
    QString copierImageEvenement(const QString &path) const;
    bool sauvegarderFicheEvenement(bool silencieux);

    QVector<ClientInviteEvenement> construireClientsEvenement() const;
    void remplirClientsEvenement();
    void majComboClientsEvenement();
    void selectionnerClientFicheEvenement(int idClient);
    void selectionnerLigneClientEvenement(int idClient);
    bool dialogueClientEvenement(ClientEvenement &c, QString &photo, bool nouveau);
    bool enregistrerClientEvenement(ClientEvenement &c, bool nouveau);
    QString photoClientEvenement(int idClient) const;
    void definirPhotoClientEvenement(int idClient, const QString &photo);

    void telechargerPdfClientsEvenement(const QVector<ClientInviteEvenement> &lignes, const QString &nomBase,
                                        const QString &filtre);
    bool ecrirePdfClientsEvenement(const QString &path, const QVector<ClientInviteEvenement> &lignes,
                                   const QString &filtre) const;
    void telechargerInvitation(const Evenement &e, const ClientEvenement &c);
    bool ecrireInvitationPdf(const QString &path, const Evenement &e, const ClientEvenement &c,
                             const QString &codeAcces) const;

    QString dossierAffichesEvenement() const;
    QString cheminAfficheEvenement(int id) const;
    QString signatureAfficheEvenement(const Evenement &e) const;
    void lancerAfficheEvenement(const Evenement &e, bool forcerLocal);
    void montrerAfficheEvenement(const Evenement &e);
    void majAfficheEvenementUi();

    void initialiserBorneEvenement();
    void attribuerPortBorne(const QString &port);
    void notifierBorne(const QString &texte, const QString &type);
    void envoyerEtatBorne();
    void actualiserComptageEvenement();
    void onPassageBorne();
    int  clientsEntresEvenement(int id) const;
    Arduino *m_borne = nullptr;
    QTimer  *m_timerNotifBorne = nullptr;
    QTimer  *m_timerBorne = nullptr;
    bool     m_borneArretee = false;
    QString  m_portBorne;

    QVector<Evenement> m_evenements;
    QVector<Evenement> m_evenementsVisibles;
    QVector<ClientEvenement> m_clientsEvenement;
    QVector<ClientInviteEvenement> m_clientsInvitesAffiches;
    int     m_idEvenementCourant = -1;
    QString m_imageEvenementCourante;
    PosterService *m_afficheService = nullptr;
    QString m_signatureAfficheEnCours;
    QString m_qssClairEvenement;
    bool    m_themeSombreEvenement = false;
    bool    m_themeEvenementPret = false;
    // === FIN MODULE EVENEMENT ===
};

#endif
