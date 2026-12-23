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
#include "service.h"       // module Service
#include "employe.h"       // module Employe
#include "posteTravail.h"  // module Employe
#include "pointagebadge.h" // module Employe : pointage par badge (Arduino)
#include "evenement.h"      // module Evenement

namespace Mat { class ModuleMatieres; }   // module Matieres premieres (dossier Matieres/)
class Arduino;                             // liaison serie (arduino.h)
class PosterService;                       // module Evenement : affiche generee par IA (Evenements/)
namespace Art { class ModuleArticles; }   // module Articles (dossier Articles/)
namespace Cli { class ModuleClients; }    // module Clients (dossier Clients/)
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
// module Employe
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

// ==========================================================================
// === MODULE CLIENT : widget de diagramme (repartition des clients par niveau) ===
// ==========================================================================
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
    QStringList noms;                       // noms des barres (Bronze, Argent, Or)
};

// === MODULE EVENEMENT : ligne du tableau "Clients invites" (un client + ses evenements) ===
struct ClientInviteEvenement
{
    int     id = 0;
    QString nom, image, email, telephone, niveau, statut, codeAcces;   // table CLIENT (code généré par le module Clients)
};

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    // employeConnecte : l'employe qui vient de se connecter (poste inclus). Il sert a adapter la page
    // Employes : Gerant = gestion complete, autre poste = espace personnel seulement.
    explicit MainWindow(const Employe &employeConnecte = Employe(), QWidget *parent = nullptr);
    ~MainWindow();

    // Pages du QStackedWidget principal (ui->SWSmartStitch) : une page par module
    enum PageModule {
        PageEmploye   = 0,   // PEmpl
        PageService   = 1,   // PServices
        PageClient    = 2,   // PClient
        PageArticle   = 3,   // PArticle
        PageMatiere   = 4,   // PMatiere
        PageEvenement = 5    // PEvenement
    };

signals:
    // Emis par les boutons "Deconnexion" : main.cpp ferme la fenetre et rouvre l'ecran de connexion.
    void deconnexionDemandee();

protected:
    void resizeEvent(QResizeEvent *e) override;

    // ==========================================================================
    // === SLOTS GÉNÉRAUX ===   navigation entre les modules (stackedWidget principal)
    // ==========================================================================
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

    // ==========================================================================
    // === MODULE POINTAGE (badge RFID -> Oracle -> porte -> notification) ===
    // ==========================================================================
private:
    // Bandeau colore en haut a droite apres chaque passage de badge (lecteur ou saisie simulee).
    void notifierPointage(const Employe &employe, Employe::ResultatPointage resultat,
                          const QString &message);
    void afficherNotification(const QString &texte, const QString &couleur);
    // === FIN MODULE POINTAGE ===


    // ==========================================================================
    // === MODULE SERVICE ===
    // ==========================================================================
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
    void onPreparerMailClient();       // e-mail au client (confirmation / rappel / retard) envoye par SMTP
    bool envoyerMailSmtp(const QString &dest, const QString &sujet, const QString &corps, QString &erreur);


private:
    void initialiserModuleService();
    void remplirListesService();   // combos Article / Client / Employe (Oracle)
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
    void trierServices(int col, Qt::SortOrder ordre);   // tri du tableau (clic sur un en-tete)
    int m_triCol = -1;                                  // colonne de tri courante (-1 = aucun)
    Qt::SortOrder m_triOrdre = Qt::AscendingOrder;
    void updateCount();
    QVector<int> trouverConflits(const Service &s, int ignore) const;
    void verifierConflit();
    void rafraichirAlertes(const Service &s);   // panneau "Alertes du service" (alertes intelligentes)
    QTimer *m_timerAlertes = nullptr;           // re-verifie les alertes toutes les heures

    QVector<Service> m_services;
    int m_current = -1;

    QComboBox   *cmbEmploye = nullptr;
    QLabel      *lblSoldeVal = nullptr;
    QLabel      *lblBenefVal = nullptr;
    QLabel      *lblCount = nullptr;
    QTextEdit   *txtAlertes = nullptr;          // panneau "Caution & penalite de retard"
    QDoubleSpinBox *spinCaution = nullptr;      // caution demandee (Location)
    QComboBox   *cmbModeleMail = nullptr;       // Automatique / Confirmation / Rappel / Retard
    bool m_cautionManuelle = false;             // true si la caution a ete saisie a la main
    Service serviceDepuisFormulaire() const;    // service courant avec les valeurs du formulaire
    QPushButton *btnMailClient = nullptr;
    QPushButton *btnExportPDF = nullptr;
    QPushButton *btnRappels = nullptr;
    QPushButton *btnGenerer = nullptr;
    QPushButton *btnEnregistrer = nullptr;
    QPushButton *btnAnnuler = nullptr;

    QLabel      *lblSousTitre = nullptr;
    QLabel      *lblConflit = nullptr;
    QWidget *colDetails = nullptr;         // colonne de droite (fiche service) : fixe, sans défilement
    QBoxLayout  *m_content = nullptr;
    int          m_layoutState = -1;
    // === FIN MODULE SERVICE ===


    // ==========================================================================
    // === MODULE EMPLOYE ===
    // ==========================================================================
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
    void initialiserModuleEmploye();            // ex-constructeur de la fenetre Employes : connexions, plan, timer
    void actualiserTableauEmployes();
    void viderFormulaireEmploye();
    void chargerFormulaireDepuisEmploye(const Employe &e);
    void chargerEmployesDepuisBase(); // va chercher les employes dans Oracle (SELECT)
    void appliquerRestrictionsSelonPosteEmploye(); // bascule page Gerant / page employe selon le poste
    // --- Plan de disponibilite des postes de travail (Modele : PosteTravail / Employe) ---
    void chargerPostesTravailDepuisBase();      // recharge m_occupants (qui occupe quel poste)
    void construirePlanDisponibilitePostes();   // (re)construit la grille de cartes
    void configurerFormulaireEmploye();                // listes, longueurs max et validation en temps reel de la fiche
    void afficherErreurModeleEmploye(const QString &champ, const QString &message); // message du Modele sous le bon champ
    void adapterMiseEnPageEmploye();                   // layouts adaptatifs (remplacent les positions absolues du .ui)
    void remplirComboServicesEmploye();                // combo "Service" du formulaire (obligatoire, ID_SERVICE)
    void remplirComboPostesTravail();           // combo "Poste de travail" du formulaire (+ "Aucun")
    void changerMonPosteTravail(const QString &poste); // l'employe connecte prend (ou libere avec "") un poste
    void construireRadarStatistiques();         // "Mes statistiques" : diagramme araignee par type de service
    void rafraichirPostesTravail();             // recharge + reconstruit le plan (timer et apres chaque ecriture)
    void construireGraphiqueStatistiquesEmploye();// graphique "employes par poste", base sur m_employes

    Employe m_employeConnecte;              // l'employe qui s'est connecte (poste inclus)
    PointageBadge *m_pointage = nullptr;    // "Passer le badge" + porte Arduino (sous le tableau des employes)
    QList<Employe> m_employes;
    int m_ligneEmployeSelectionnee = -1;
    bool m_modeModificationEmploye = false;

    QMap<QString, Employe> m_occupants;     // POSTE_TRAVAIL -> employe qui l'occupe (absent = libre)
    bool m_erreurPostesSignalee = false;    // n'avertit qu'une fois si la lecture des postes echoue
    QComboBox *m_comboServiceEmploye = nullptr;         // liste des services (SERVICE.ID memorise, TYPE_SERVICE affiche)
    ValidationFormulaire *m_validationEmploye = nullptr; // messages d'erreur sous les champs de la fiche
    RepartitionPostes *m_repartition = nullptr;   // "Statistiques des employes" : barre de repartition par poste
    PlanPostes *m_planPostesGerant = nullptr;   // plan de l'atelier (page Gerant, lecture seule)
    PlanPostes *m_planPostesEmploye = nullptr;  // plan de l'atelier (Mon espace, avec Prendre/Liberer)
    QPushButton *m_boutonMonPoste = nullptr;    // puce "Mon poste : ..." (Mon espace), ouvre le plan 3D
    QLabel *m_pictoMonPoste = nullptr;          // carte "Mon poste de travail" (Mon espace)
    QLabel *m_titreMonPoste = nullptr;
    QLabel *m_detailMonPoste = nullptr;
    QLabel *m_valeursStatut[3] = {nullptr, nullptr, nullptr};   // tuiles "Actifs / En conge / Inactifs"
    QMap<int, QString> m_libellesServices;      // ID_SERVICE -> type de service (fiche d'un poste en 3D)
    QTimer *m_timerPostes = nullptr;        // rafraichit le plan : plusieurs instances partagent la base
    QLabel *m_lblRoleEmpl = nullptr;
    // === FIN MODULE EMPLOYE ===


    // ==========================================================================
    // === MODULE CLIENT ===
    // ==========================================================================
private slots:
    void on_cli_pushButton_6_clicked();            // bouton "generer" (recu)
    void on_cli_pushButtonOuvrir_clicked();        // bouton "ouvrir" (contrat)
    void on_cli_pushButtonEnregistrer_clicked();
    void on_cli_pushButtonAnnuler_clicked();
    void on_cli_pushButton_4_clicked();            // bouton "supprimer"
    void onDeconnexionClientClicked();
    void rechercherClients(const QString &texte);
    void trierClients();
    void onAjouterClientClicked();
    void onModifierClientClicked();
    void exporterListeClientsPdf();

private:
    void initialiserModuleClient();     // ex-constructeur du module : connexions, interface, style
    void ouvrirModuleClients();         // nouvelle interface Clients (Clients/moduleclients.*), creee au 1er affichage
    Cli::ModuleClients *m_moduleClients = nullptr;
    void viderChampsClient();
    bool emailClientValide(const QString &email) const;
    void chargerClients();              // SELECT via Client::afficher, appele a chaque affichage de la page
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
    QComboBox *m_cmbNiveauClient = nullptr;     // niveau de fidelite (Bronze, Argent, Or)
    QComboBox *m_cmbStatutClient = nullptr;     // statut (Actif, Inactif)
    QHash<QWidget*, QRect> m_geomOrigClient;
    QSize m_baseSizeClient;
    // === FIN MODULE CLIENT ===


    // ==========================================================================
    // === MODULE ARTICLE ===   (Aziz)
    // ==========================================================================
private slots:
    void onDeconnexionArticleClicked();

private:
    void initialiserModuleArticle();      // menu lateral : utilisateur, logo
    void ouvrirModuleArticle();           // cree le widget au 1er affichage, puis relit Oracle a chaque affichage
    Art::ModuleArticles *m_moduleArticles = nullptr;   // onglets Catalogue / Statistiques / Estimation (Articles/)
    // === FIN MODULE ARTICLE ===


    // ==========================================================================
    // === MODULE MATIERE PREMIERE ===   (Ahmed)
    // ==========================================================================
private slots:
    void onDeconnexionMatiereClicked();

private:
    void initialiserModuleMatiere();      // menu lateral : utilisateur, logo
    void ouvrirModuleMatiere();           // cree le widget au 1er affichage, puis relit Oracle a chaque affichage
    Mat::ModuleMatieres *m_moduleMatieres = nullptr;   // onglets Tableau de bord / Matieres / Mouvements (Matieres/)
    MaterialsStandaloneWindow *m_materialsStandaloneWindow = nullptr;
    // === FIN MODULE MATIERE PREMIERE ===


    // ==========================================================================
    // === MODULE EVENEMENT ===   (Melek : ex-projet GEvents, version "fond Atelier")
    // ==========================================================================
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

    // navigation interne : tableau de bord / Calendrier / par type / par lieu / clients invites
    void afficherListeEvenements();
    void afficherCalendrierEvenements();
    void afficherEvenementsParType();
    void afficherEvenementsParLieu();
    void afficherClientsEvenement();
    void majListeJourEvenement();
    void ouvrirEvenementDuJour();
    void onJourEvenementActivated(QListWidgetItem *item);

    // page "Clients" : liste, PDF, invitations
    void onTousLesClientsEvenement();
    void exporterInvitationClient();          // invitation du client selectionne (page Clients) : evenement au choix
    void exporterInvitationEvenement();       // invitation a l'evenement selectionne (page Evenements) : client au choix

    // clients partages avec le module Clients (table CLIENT)
    void ajouterClientEvenement();
    void modifierClientEvenement();
    void supprimerClientEvenement();
    void nouveauClientDepuisFicheEvenement(); // bouton "+" de la fiche

    // affiche generee par IA
    void genererAfficheEvenement();
    void voirAfficheEvenement();
    void parametresIAEvenement();
    void onAfficheEvenementTerminee(int idEvenement, const QImage &affiche, const QString &mode,
                                    const QString &message);

    // borne Arduino (capteur + LCD) : comptage des entrees, limite = capacite de l'evenement
    void onBoutonBorneEvenement();                       // connecter (choix du port) / deconnecter
    void reconnecterBorneEvenement();                    // port memorise : (re)connexion automatique
    void onBorneDetectee(const QString &port);           // reconnue par le pointage a son message PASSAGE
    void traiterMessageBorne(const QString &ligne);      // READY / PASSAGE
    void afficherCompteurEvenement();                    // bandeau de la fiche

private:
    void initialiserModuleEvenement();      // ex-constructeur de la fenetre GEvents : connexions, chargement

    // donnees : table Oracle EVENEMENT (+ CLIENT), via la classe Evenement (Evenements/evenement.h)
    void chargerEvenements();
    void chargerClientsEvenement();
    QString dossierDonneesEvenement() const;      // copies locales : images, affiches, photos des clients
    const Evenement *trouverEvenementParId(int id) const;
    const ClientEvenement *trouverClientEvenement(int id) const;

    // affichage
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

    // fond "Atelier" et theme clair / sombre (limites a la page Evenements)
    void appliquerThemeEvenement(bool sombre);
    QString styleFondEvenement() const;

    // fiche evenement
    int  idEvenementSelectionne() const;
    void viderFicheEvenement();
    void remplirFicheEvenement(const Evenement &e);
    Evenement donneesFicheEvenement();
    void definirApercuEvenement(const QString &path);
    QString copierImageEvenement(const QString &path) const;
    bool sauvegarderFicheEvenement(bool silencieux);

    // clients invites
    QVector<ClientInviteEvenement> construireClientsEvenement() const;
    void remplirClientsEvenement();
    void majComboClientsEvenement();
    void selectionnerClientFicheEvenement(int idClient);
    void selectionnerLigneClientEvenement(int idClient);
    bool dialogueClientEvenement(ClientEvenement &c, QString &photo, bool nouveau);
    bool enregistrerClientEvenement(ClientEvenement &c, bool nouveau);
    QString photoClientEvenement(int idClient) const;
    void definirPhotoClientEvenement(int idClient, const QString &photo);

    // exports PDF
    void telechargerPdfClientsEvenement(const QVector<ClientInviteEvenement> &lignes, const QString &nomBase,
                                        const QString &filtre);
    bool ecrirePdfClientsEvenement(const QString &path, const QVector<ClientInviteEvenement> &lignes,
                                   const QString &filtre) const;
    // invitation : coordonnees du client + evenement + code d'acces (CLIENT.CODE_ACCES) ; aucune table de plus
    void telechargerInvitation(const Evenement &e, const ClientEvenement &c);
    bool ecrireInvitationPdf(const QString &path, const Evenement &e, const ClientEvenement &c,
                             const QString &codeAcces) const;

    // affiche IA (fichier affiches/affiche_<id>.png + empreinte dans les reglages)
    QString dossierAffichesEvenement() const;
    QString cheminAfficheEvenement(int id) const;
    QString signatureAfficheEvenement(const Evenement &e) const;
    void lancerAfficheEvenement(const Evenement &e, bool forcerLocal);
    void montrerAfficheEvenement(const Evenement &e);
    void majAfficheEvenementUi();

    // borne Arduino
    void initialiserBorneEvenement();
    void attribuerPortBorne(const QString &port);        // reserve + memorise le port, puis connecte
    void notifierBorne(const QString &texte, const QString &type);   // type : ok / max / refus / info
    void envoyerEtatBorne();                             // EVENT:Nom + COUNT:12/40 vers le LCD
    void actualiserComptageEvenement();                  // bandeau + LCD (evenement ou capacite change)
    void onPassageBorne();                               // une personne est passee devant le capteur
    int  clientsEntresEvenement(int id) const;           // compteur conserve dans les reglages de ce PC
    Arduino *m_borne = nullptr;
    QTimer  *m_timerNotifBorne = nullptr;                // la notification reste 5 s, puis le compteur revient
    QTimer  *m_timerBorne = nullptr;                     // reconnexion automatique
    bool     m_borneArretee = false;                     // deconnectee a la main : pas de reprise automatique
    QString  m_portBorne;                                // port attribue a la borne (vide = aucun)

    QVector<Evenement> m_evenements;          // toutes les donnees
    QVector<Evenement> m_evenementsVisibles;  // lignes affichees (apres filtres + tri)
    QVector<ClientEvenement> m_clientsEvenement;            // table CLIENT
    QVector<ClientInviteEvenement> m_clientsInvitesAffiches; // tableau "Clients invites" (apres recherche)
    int     m_idEvenementCourant = -1;        // -1 = nouvel evenement
    QString m_imageEvenementCourante;
    PosterService *m_afficheService = nullptr;
    QString m_signatureAfficheEnCours;        // empreinte de l'evenement dont l'affiche est en cours
    QString m_qssClairEvenement;              // feuille de style claire d'origine (page PEvenement du .ui)
    bool    m_themeSombreEvenement = false;
    bool    m_themeEvenementPret = false;     // faux tant que le theme initial n'est pas applique
    // === FIN MODULE EVENEMENT ===
};

#endif // MAINWINDOW_H
