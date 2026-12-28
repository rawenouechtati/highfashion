#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "service.h"
#include "smtpclient.h"      // envoi e-mail direct par SMTP
#include "arduino.h"         // borne de comptage du module Evenements
#include <QGuiApplication>
#include "modulematieres.h"   // module Matieres premieres (dossier Matieres/)
#include "modulearticles.h"    // module Articles (dossier Articles/)
#include "moduleclients.h"     // module Clients (dossier Clients/)
#include "MatieresPremieres/Standalone/materialsstandalonewindow.h"
#include <QSqlQuery>
#include <QSqlError>
#include <algorithm>
#include <QApplication>
#include <QComboBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QSignalBlocker>
#include <QDesktopServices>
#include <QUrl>
#include <QDebug>
#include <QDirIterator>
#include <QDateEdit>
#include <QCalendarWidget>
#include <QDialog>
#include <QListWidget>
#include <QSet>
#include <QPair>
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QProgressBar>
#include <QResizeEvent>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPainter>
#include <QPdfWriter>
#include <QPixmap>
#include <QImage>
#include <QGraphicsDropShadowEffect>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QTextDocument>
#include <QTextEdit>
#include <QtMath>
#include <QStackedWidget>
#include <QStatusBar>
// --- includes du module Client ---
#include "client.h"
#include "clientatelier.h"      // Cli::Client : code d'acces genere par le module Clients
#include "chartecartes.h"
#include <QToolButton>
#include <QPageSize>
#include <QInputDialog>
#include <QDateTime>
#include <QTextFrame>
#include <QColor>
#include <QEvent>
#include <QFont>
#include <functional>
// --- includes du module Employe ---
#include "employe.h"
#include <QHeaderView>
#include <QBarSet>
#include <QBarSeries>
#include <QChart>
#include <QBarCategoryAxis>
#include <QValueAxis>
#include <QMessageBox>
#include <QTableWidgetItem>
#include <QMap>
#include <QFrame>
#include <QGridLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLayoutItem>
#include <QLabel>
#include <QGroupBox>
#include <QTimer>
#include <QLabel>
#include <QSqlQueryModel>
#include <QRegularExpression>
#include "posteTravail.h"
#include "planpostes.h"
#include "validationui.h"
#include "repartitionpostes.h"
#include "pictogrammes.h"
#include <QAction>
#include <QIcon>
#include <QComboBox>
#include <QLabel>
#include <QGroupBox>
#include <QLineEdit>
#include <QScrollArea>
#include <QMenuBar>
#include <QStatusBar>
#include "documentrh.h"
#include "radarstatistiques.h"
#include <QChartView>
#include <QLineSeries>
#include <QSplineSeries>
#include <QCategoryAxis>
#include <QTextBrowser>
#include <QTime>
#include <QPainterPath>
#include <QStyle>
#include <QToolTip>
#include <QCursor>
#include <QButtonGroup>
#include <QPageLayout>
#include <QMarginsF>
#include <QDate>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QPainter>
#include <QPushButton>
#include <QUrl>
// --- module Evenement ---
#include <QCollator>
#include <QDebug>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTextCharFormat>
#include <QTime>
#include <QCalendarWidget>
#include <QListWidget>
#include <QCryptographicHash>
#include <QFontMetrics>
#include <QPointer>
#include <QRegularExpressionValidator>
#include <QSettings>
#include "posterservice.h"   // module Evenement : affiche generee par IA
#include "appdialogs.h"      // module Evenement : fiche client, visionneuse d'affiche, parametres IA
#include "themeswitch.h"     // module Evenement : interrupteur clair / sombre
#include "themeglobal.h"      // theme jour / nuit commun a tous les modules + cartes legerement transparentes
#include <climits>

// ====================================================================================
// === SLOTS GÉNÉRAUX ===
// Construction de la fenetre principale et navigation entre les modules (stackedWidget principal).
// Les boutons de navigation sont programmes ici, pas dans les modules.
// ====================================================================================
MainWindow::MainWindow(const Employe &employeConnecte, QWidget *parent)
    : QMainWindow(parent), ui(new Ui::MainWindow), m_employeConnecte(employeConnecte)
{
    ui->setupUi(this);
    setWindowTitle("SmartStitch - Atelier Vintage Couture");
    setMinimumSize(640, 480);
    const QRect avail = screen()->availableGeometry();
    resize(qMin(1600, avail.width()), qMin(860, avail.height()));

    connecterNavigation();        // zone SLOTS GÉNÉRAUX
    initialiserModuleService();   // zone MODULE SERVICE
    initialiserModuleEmploye();   // zone MODULE EMPLOYE
    initialiserModuleClient();    // zone MODULE CLIENT
    initialiserModuleEvenement(); // zone MODULE EVENEMENT
    initialiserModuleMatiere();   // zone MODULE MATIERE PREMIERE
    initialiserModuleArticle();   // zone MODULE ARTICLE

    // Page d'accueil : la page Employes (elle s'adapte au poste de l'employe connecte).
    // La barre d'etat "Role : Responsable des services" ne concerne que la page Services.
    ui->SWSmartStitch->setCurrentIndex(PageEmploye);
    statusBar()->setVisible(false);
}

MainWindow::~MainWindow()
{
    // la borne se ferme avant l'interface : ses signaux ne doivent plus atteindre la fenetre
    if (m_borne) {
        m_borne->disconnect(this);
        m_borne->deconnecter();
    }
    delete ui;
}

void MainWindow::connecterNavigation()
{
    // menu lateral du module Services
    connect(ui->navTableauBordServ, &QPushButton::clicked, this, &MainWindow::allerVersServices);
    connect(ui->navArticlesServ,    &QPushButton::clicked, this, &MainWindow::allerVersArticles);
    connect(ui->navServicesServ,    &QPushButton::clicked, this, &MainWindow::allerVersServices);
    connect(ui->navClientsServ,     &QPushButton::clicked, this, &MainWindow::allerVersClients);
    connect(ui->navEmployesServ,    &QPushButton::clicked, this, &MainWindow::allerVersEmployes);

    // menu lateral du module Employes
    connect(ui->navArticlesEmpl,    &QPushButton::clicked, this, &MainWindow::allerVersArticles);
    connect(ui->navServicesEmpl,    &QPushButton::clicked, this, &MainWindow::allerVersServices);
    connect(ui->navClientsEmpl,     &QPushButton::clicked, this, &MainWindow::allerVersClients);
    connect(ui->navEmployesEmpl,    &QPushButton::clicked, this, &MainWindow::allerVersEmployes);

    // menu lateral du module Clients
    connect(ui->navTableauBordClient, &QPushButton::clicked, this, &MainWindow::allerVersServices);
    connect(ui->navArticlesClient,    &QPushButton::clicked, this, &MainWindow::allerVersArticles);
    connect(ui->navServicesClient,    &QPushButton::clicked, this, &MainWindow::allerVersServices);
    connect(ui->navClientsClient,     &QPushButton::clicked, this, &MainWindow::allerVersClients);
    connect(ui->navEmployesClient,    &QPushButton::clicked, this, &MainWindow::allerVersEmployes);

    // boutons "Evenements" et "Matieres premieres" ajoutes aux menus des autres modules
    connect(ui->navEvenementsServ,   &QPushButton::clicked, this, &MainWindow::allerVersEvenements);
    connect(ui->navMatieresServ,     &QPushButton::clicked, this, &MainWindow::allerVersMatieres);
    connect(ui->navEvenementsEmpl,   &QPushButton::clicked, this, &MainWindow::allerVersEvenements);
    connect(ui->navMatieresEmpl,     &QPushButton::clicked, this, &MainWindow::allerVersMatieres);
    connect(ui->navEvenementsClient, &QPushButton::clicked, this, &MainWindow::allerVersEvenements);
    connect(ui->navMatieresClient,   &QPushButton::clicked, this, &MainWindow::allerVersMatieres);

    // menu lateral du module Evenements
    connect(ui->btnNavEvenementsEvt,  &QPushButton::clicked, this, &MainWindow::allerVersEvenements);
    connect(ui->btnNavArticlesEvt,    &QPushButton::clicked, this, &MainWindow::allerVersArticles);
    connect(ui->btnNavServicesEvt,    &QPushButton::clicked, this, &MainWindow::allerVersServices);
    connect(ui->btnNavClientsEvt,     &QPushButton::clicked, this, &MainWindow::allerVersClients);
    connect(ui->btnNavEmployesEvt,    &QPushButton::clicked, this, &MainWindow::allerVersEmployes);
    connect(ui->btnNavMatieresEvt,    &QPushButton::clicked, this, &MainWindow::allerVersMatieres);
    connect(ui->btnNavDeconnexionEvt, &QPushButton::clicked, this, &MainWindow::onDeconnexionEvenementClicked);

    // menu lateral du module Matieres premieres
    connect(ui->btnNavEvenementsMat,  &QPushButton::clicked, this, &MainWindow::allerVersEvenements);
    connect(ui->btnNavArticlesMat,    &QPushButton::clicked, this, &MainWindow::allerVersArticles);
    connect(ui->btnNavServicesMat,    &QPushButton::clicked, this, &MainWindow::allerVersServices);
    connect(ui->btnNavClientsMat,     &QPushButton::clicked, this, &MainWindow::allerVersClients);
    connect(ui->btnNavEmployesMat,    &QPushButton::clicked, this, &MainWindow::allerVersEmployes);
    connect(ui->btnNavMatieresMat,    &QPushButton::clicked, this, &MainWindow::allerVersMatieres);
    connect(ui->btnNavDeconnexionMat, &QPushButton::clicked, this, &MainWindow::onDeconnexionMatiereClicked);

    // menu lateral du module Articles
    connect(ui->btnNavEvenementsArt,  &QPushButton::clicked, this, &MainWindow::allerVersEvenements);
    connect(ui->btnNavArticlesArt,    &QPushButton::clicked, this, &MainWindow::allerVersArticles);
    connect(ui->btnNavServicesArt,    &QPushButton::clicked, this, &MainWindow::allerVersServices);
    connect(ui->btnNavClientsArt,     &QPushButton::clicked, this, &MainWindow::allerVersClients);
    connect(ui->btnNavEmployesArt,    &QPushButton::clicked, this, &MainWindow::allerVersEmployes);
    connect(ui->btnNavMatieresArt,    &QPushButton::clicked, this, &MainWindow::allerVersMatieres);
    connect(ui->btnNavDeconnexionArt, &QPushButton::clicked, this, &MainWindow::onDeconnexionArticleClicked);

    // a chaque changement de page : la barre d'etat ("Role : Responsable des services") ne concerne
    // que la page Services, et la liste des clients est rechargee depuis la base
    connect(ui->SWSmartStitch, &QStackedWidget::currentChanged, this, [this](int index) {
        statusBar()->setVisible(index == PageService);
        if (index == PageClient) {
            chargerClients();
            ouvrirModuleClients();   // nouvelle interface Clients (Clients/)
        }
        if (index == PageMatiere)
            ouvrirModuleMatiere();   // les matieres sont relues dans Oracle a chaque affichage
        if (index == PageArticle)
            ouvrirModuleArticle();   // les articles sont relus dans Oracle a chaque affichage
    });
}

void MainWindow::allerVersEmployes()   { ui->SWSmartStitch->setCurrentIndex(PageEmploye); }
void MainWindow::allerVersServices()
{
    remplirListesService();   // relit articles, clients et employés à chaque ouverture de la page
    ui->SWSmartStitch->setCurrentIndex(PageService);
}
void MainWindow::allerVersClients()    { ui->SWSmartStitch->setCurrentIndex(PageClient); }
void MainWindow::allerVersArticles()   { ui->SWSmartStitch->setCurrentIndex(PageArticle); }
void MainWindow::allerVersMatieres()
{
    ui->SWSmartStitch->setCurrentIndex(PageMatiere);
}
void MainWindow::allerVersEvenements() { ui->SWSmartStitch->setCurrentIndex(PageEvenement); }
// === FIN SLOTS GÉNÉRAUX ===


// ====================================================================================
// === MODULE SERVICE ===
// ====================================================================================
// ---------- Badges colorés (colonnes Type et Statut) ----------
class BadgeDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &idx) const override
    {
        QSize s = QStyledItemDelegate::sizeHint(opt, idx);
        s.setWidth(QFontMetrics(opt.font).horizontalAdvance(idx.data().toString()) + 30);
        return s;
    }
    void paint(QPainter *p, const QStyleOptionViewItem &opt,
               const QModelIndex &idx) const override
    {
        QStyleOptionViewItem o(opt);
        initStyleOption(&o, idx);
        const QString t = o.text;
        o.text.clear();
        QStyle *st = o.widget ? o.widget->style() : QApplication::style();
        st->drawControl(QStyle::CE_ItemViewItem, &o, p, o.widget);
        static const QHash<QString, QPair<QColor, QColor>> map = {
            {"Location",         {QColor("#F5EBD5"), QColor("#7A5E1A")}},
            {"Restauration",     {QColor("#E1ECE4"), QColor("#4F7857")}},
            {"Nettoyage",        {QColor("#E3E8EC"), QColor("#1F3A4D")}},
            {"Authentification", {QColor("#E3E8EC"), QColor("#1F3A4D")}},
            {"En cours",         {QColor("#DDE5EB"), QColor("#1F3A4D")}},
            {"En retard",        {QColor("#F4DFE2"), QColor("#8B1E2D")}},
            {"Terminé",          {QColor("#E1ECE4"), QColor("#4F7857")}},
            {"En attente",       {QColor("#ECE4D0"), QColor("#8A8375")}}
        };
        auto it = map.constFind(t);
        if (it == map.constEnd()) {
            p->save();
            p->drawText(opt.rect.adjusted(6, 0, 0, 0), Qt::AlignVCenter, t);
            p->restore();
            return;
        }
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        QFontMetrics fm(opt.font);
        QRect r(opt.rect.left() + 6, opt.rect.center().y() - 9, fm.horizontalAdvance(t) + 18, 18);
        p->setBrush(it->first);
        p->setPen(Qt::NoPen);
        p->drawRoundedRect(r, 9, 9);
        p->setPen(it->second);
        p->drawText(r, Qt::AlignCenter, t);
        p->restore();
    }
};

// colonne de droite du module Services : sa hauteur « souhaitée » est sa hauteur minimale, pour que la page
// n'ait jamais de barre de défilement tant que la fenêtre est au moins aussi haute que la fiche compactée
namespace {
class ColonneFixe : public QWidget
{
public:
    using QWidget::QWidget;
    QSize sizeHint() const override { return minimumSizeHint(); }
};
}

static void setCombo(QComboBox *c, const QString &t)
{
    if (t.isEmpty()) { c->setCurrentIndex(-1); return; }
    int i = c->findText(t);
    if (i < 0) { c->addItem(t); i = c->count() - 1; }
    c->setCurrentIndex(i);
}

static QString dt(double v)
{
    return QString("%1 DT").arg(v, 0, 'f', (v == qFloor(v)) ? 0 : 2);
}

// Libellé affiché à l'utilisateur pour un service : la référence (jamais l'ID interne)
static QString refService(const Service &s)
{
    return s.reference.isEmpty() ? s.type : s.reference;
}

// Remplit les combos Article / Client / Employé avec les données Oracle (en gardant la sélection)
void MainWindow::remplirListesService()
{
    auto remplir = [](QComboBox *c, const QStringList &liste, bool ligneVide) {
        if (!c || liste.isEmpty()) return;          // base injoignable : on ne vide pas la liste
        const QString courant = c->currentText();
        QSignalBlocker blocage(c);
        c->clear();
        if (ligneVide) c->addItem("");              // première ligne vide (champ facultatif)
        c->addItems(liste);
        if (courant.isEmpty())
            c->setCurrentIndex(ligneVide ? 0 : -1);
        else
            c->setCurrentIndex(c->findText(courant));
    };
    remplir(ui->cmbArticle, Service::listerArticles(), false);
    {   // Client : l'ID Oracle de chaque client est mémorisé dans les données de la ligne
        const ListeChoix clients = Service::listerClients();
        if (!clients.isEmpty()) {
            const int courant = ui->cmbClient->currentData().toInt();
            QSignalBlocker blocage(ui->cmbClient);
            ui->cmbClient->clear();
            ui->cmbClient->addItem("", 0);               // ligne vide : client facultatif
            for (const auto &c : clients)
                ui->cmbClient->addItem(c.second, c.first);
            const int i = ui->cmbClient->findData(courant);
            ui->cmbClient->setCurrentIndex(i >= 0 ? i : 0);
        }
    }
    remplir(cmbEmploye,     Service::listerEmployes(), false);
}

// ---------- Fond image de la page Services ----------
// Dessine une image en fond d'un widget (remplit toute la surface, centrée, sans déformation),
// puis un voile crème semi-transparent pour que le texte et le tableau restent lisibles.
namespace {
class FondImage : public QObject
{
public:
    // voileAlpha : voile crème (0 à 255) ; flou : 1 = net, 3 = léger, 6 = fort ;
    // desaturation : 0 à 100 (% de gris mélangé aux couleurs, pour les adoucir)
    FondImage(QWidget *cible, const QPixmap &image, int voileAlpha, int flou = 3, int desaturation = 30,
              const QColor &couleurVoile = QColor(250, 245, 238))
        : QObject(cible), m_src(image), m_alpha(voileAlpha),
          m_flou(qMax(1, flou)), m_desat(qBound(0, desaturation, 100)), m_couleurVoile(couleurVoile)
    {
        cible->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Paint && !m_src.isNull()) {
            QWidget *w = static_cast<QWidget *>(o);
            const qreal dpr = w->devicePixelRatioF();
            const QSize cible = (w->size() * dpr).expandedTo(QSize(1, 1));
            if (cible != m_cibleCache || !qFuzzyCompare(dpr, m_dprCache)) {   // recalcul seulement si la taille change
                m_cibleCache = cible;
                m_dprCache = dpr;
                // flou : on réduit l'image puis on la ré-agrandit (lissage), et on adoucit les couleurs
                // sur la petite version (rapide, même pendant le redimensionnement)
                QImage petit = m_src.scaled(cible / m_flou, Qt::KeepAspectRatioByExpanding,
                                            Qt::SmoothTransformation)
                                   .toImage().convertToFormat(QImage::Format_ARGB32);
                for (int y = 0; y < petit.height(); ++y) {
                    QRgb *ligne = reinterpret_cast<QRgb *>(petit.scanLine(y));
                    for (int x = 0; x < petit.width(); ++x) {
                        const int g = qGray(ligne[x]);
                        ligne[x] = qRgb((qRed(ligne[x])   * (100 - m_desat) + g * m_desat) / 100,
                                        (qGreen(ligne[x]) * (100 - m_desat) + g * m_desat) / 100,
                                        (qBlue(ligne[x])  * (100 - m_desat) + g * m_desat) / 100);
                    }
                }
                m_cache = QPixmap::fromImage(petit).scaled(cible, Qt::KeepAspectRatioByExpanding,
                                                           Qt::SmoothTransformation);
                m_cache.setDevicePixelRatio(dpr);
            }
            QPainter p(w);
            const QSizeF s = QSizeF(m_cache.size()) / dpr;
            p.drawPixmap(QPointF((w->width() - s.width()) / 2.0,
                                 (w->height() - s.height()) / 2.0), m_cache);
            if (m_alpha > 0) {
                QColor voile = m_couleurVoile;
                int alpha = m_alpha;
                if (ThemeGlobal::sombre()) {     // mode nuit : voile sombre (contenu) ou plus profond (menu lateral)
                    if (voile.lightness() > 128) { voile = QColor(17, 24, 35); alpha = qMax(alpha, 195); }
                    else                         { voile = QColor(9, 15, 25);  alpha = qMin(255, alpha + 35); }
                }
                p.fillRect(w->rect(), QColor(voile.red(), voile.green(), voile.blue(), alpha));
            }
        }
        return false;   // le widget se dessine ensuite normalement
    }

private:
    QPixmap m_src, m_cache;
    QSize   m_cibleCache;
    qreal   m_dprCache = 0;
    int     m_alpha;
    int     m_flou;
    int     m_desat;
    QColor  m_couleurVoile;
};

// Cherche l'image de fond dans les ressources (.qrc), quel que soit son préfixe,
// puis à côté de l'exécutable.
QPixmap chargerFondService()
{
    const QStringList noms = { "atelier_vintage", "atelier_de_couture" };
    QDirIterator it(":/", QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString chemin = it.next();
        const QString nom = QFileInfo(chemin).fileName().toLower();
        for (const QString &n : noms)
            if (nom.startsWith(n)) {
                QPixmap pm(chemin);
                if (!pm.isNull()) {
                    qDebug() << "Fond Services charge depuis :" << chemin << pm.size();
                    return pm;
                }
            }
    }
    QPixmap pm(QCoreApplication::applicationDirPath() + "/atelier_vintage.png");
    if (pm.isNull())
        qWarning("Image de fond du module Services introuvable (atelier_vintage.png dans le .qrc)");
    return pm;
}

// Ajoute une règle à la feuille de style existante d'un widget (sans écraser l'ancienne)
void ajouterStyle(QWidget *w, const QString &regle)
{
    QString ss = w->styleSheet().trimmed();
    if (!ss.isEmpty() && !ss.contains('{'))      // ancienne feuille sans sélecteur : on la conserve telle quelle
        ss = "*{" + ss + "}";
    w->setStyleSheet(ss + regle);
}

// Fin halo blanc autour d'un texte : le noir reste lisible même sur les zones sombres de la photo,
// sans avoir besoin d'un fond blanc ou crème.
void ajouterHalo(QWidget *w, int flou = 7)
{
    if (!w) return;
    auto *ombre = new QGraphicsDropShadowEffect(w);
    ombre->setOffset(0, 0);
    ombre->setBlurRadius(flou);
    ombre->setColor(QColor(255, 255, 255, 255));
    w->setGraphicsEffect(ombre);
}

// Boutons de la charte graphique commune (modèle : module Employés)
const char *kBtnPlein =      // ajouter / enregistrer / exporter
    "QPushButton{background:#8B1E2D;color:white;border:none;border-radius:7px;padding:7px 16px;font-weight:bold;}"
    "QPushButton:hover{background:#711824;}QPushButton:disabled{background:#E6DFCC;color:#8A8375;}";
const char *kBtnMarine =     // modifier / actions secondaires
    "QPushButton{background:#1F3A4D;color:white;border:none;border-radius:7px;padding:7px 16px;font-weight:bold;}"
    "QPushButton:hover{background:#2B4F68;}QPushButton:disabled{background:#E6DFCC;color:#8A8375;}";
const char *kBtnRouge =      // supprimer
    "QPushButton{background:white;color:#8B1E2D;border:1px solid #8B1E2D;border-radius:7px;padding:7px 16px;font-weight:bold;}"
    "QPushButton:hover{background:#FBEEEF;}QPushButton:disabled{background:#E6DFCC;color:#8A8375;border:none;}";
const char *kBtnContour =    // annuler / fermer / planning
    "QPushButton{background:white;color:#1F3A4D;border:1px solid #1F3A4D;border-radius:7px;padding:7px 16px;font-weight:bold;}"
    "QPushButton:hover{background:#EEF1F4;}QPushButton:disabled{background:#E6DFCC;color:#8A8375;border:none;}";

void styliserBouton(QPushButton *b, const char *style)
{
    if (!b) return;
    b->setStyleSheet(QString::fromUtf8(style));
    b->setCursor(Qt::PointingHandCursor);
}
} // namespace

// Cle de tri speciale : date de debut (pas de colonne dans le tableau)
static const int kTriDebut = 100;

void MainWindow::initialiserModuleService()
{
    // métier innovant : planning intelligent (remplace les notifications système)
    ui->btnNotifications->setText("Planning");
    connect(ui->btnNotifications, &QPushButton::clicked, this, &MainWindow::onPlanning);

    setupSidebar();
    setupHeader();
    setupFiche();
    setupTable();
    setupChart();
    setupStatusBar();
    setupLayout();      // assemble tous les layouts (responsive)

    remplirListesService();   // Article / Client / Employé depuis la base

    // Chargement via la classe Service
    m_services = Service::chargerDepuisDb();
    for (Service &sv : m_services) {             // nom du client lié (table PASSER)
        const int ic = ui->cmbClient->findData(sv.idClient);
        if (sv.idClient > 0 && ic >= 0) sv.client = ui->cmbClient->itemText(ic);
    }
    ui->tableServices->setRowCount(m_services.size());
    for (int r = 0; r < m_services.size(); ++r) fillRow(r);

    updateChart();
    updateBanner();
    updateCount();
    if (ui->tableServices->rowCount() > 0)
        ui->tableServices->selectRow(0);

    // alertes intelligentes : re-verifiees toutes les heures pour le service affiche
    m_timerAlertes = new QTimer(this);
    connect(m_timerAlertes, &QTimer::timeout, this, [this]() {
        if (m_current >= 0 && m_current < m_services.size())
            rafraichirAlertes(m_services[m_current]);
    });
    m_timerAlertes->start(60 * 60 * 1000);

}

// ---------- Menu latéral : logo + navigation avec pictogrammes (layout vertical) ----------
// Pictogramme en couleur (emoji) dessiné dans une icône : aucun fichier image à ajouter au projet
static QIcon iconeEmoji(const QString &emoji, int px = 22)
{
    QPixmap pm(px * 2, px * 2);
    pm.fill(Qt::transparent);
    pm.setDevicePixelRatio(2.0);
    QPainter p(&pm);
    p.setRenderHint(QPainter::TextAntialiasing);
    QFont f;
    f.setFamilies({"Segoe UI Emoji", "Apple Color Emoji", "Noto Color Emoji"});
    f.setPixelSize(int(px * 0.8));
    p.setFont(f);
    p.drawText(QRect(0, 0, px, px), Qt::AlignCenter, emoji);
    p.end();
    return QIcon(pm);
}

using SidebarEntry = QPair<QPushButton *, QPair<QString, QString>>;

static void appliquerSidebarAtelier(QWidget *sidebar, QLabel *logo, QLabel *userName, QLabel *userRole,
                                    QPushButton *logout, const QList<SidebarEntry> &entries,
                                    QPushButton *activeButton, const QString &name, const QString &role)
{
    if (!sidebar || !logo || !logout)
        return;
    sidebar->setFixedWidth(240);
    sidebar->setStyleSheet(
        QString("#%1{background:transparent;}"
                "QLabel{background:transparent;color:white;}"
                "QPushButton{background:transparent;color:white;border:none;border-radius:8px;"
                "text-align:left;padding:0 14px;font-size:14px;font-weight:bold;}"
                "QPushButton:hover{background:#2B4F68;}"
                "QPushButton[actif=\"true\"]{background:#8B1E2D;}"
                "QPushButton[actif=\"true\"]:hover{background:#711824;}").arg(sidebar->objectName()));
    new FondImage(sidebar, chargerFondService(), 185, 3, 30, QColor(31, 58, 77));   // marine de la charte (#1F3A4D)

    auto *layout = qobject_cast<QVBoxLayout *>(sidebar->layout());
    if (!layout)
        layout = new QVBoxLayout(sidebar);
    while (QLayoutItem *item = layout->takeAt(0))
        delete item;
    layout->setContentsMargins(14, 20, 14, 18);
    layout->setSpacing(6);

    logo->setMinimumSize(0, 0);
    logo->setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    logo->setFixedHeight(92);
    logo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    logo->setAlignment(Qt::AlignCenter);
    logo->setScaledContents(false);          // l'image est deja a la bonne taille : pas d'etirement
    logo->setText(QString());
    const qreal dpr = logo->devicePixelRatioF();
    const QPixmap source(":/matieres/images/logo_atelier.png");
    QPixmap image = source.scaled(QSize(212, 88) * dpr, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    image.setDevicePixelRatio(dpr);
    QPixmap rounded(image.size());
    rounded.setDevicePixelRatio(dpr);
    rounded.fill(Qt::transparent);
    QPainter painter(&rounded);
    painter.setRenderHint(QPainter::Antialiasing);
    QPainterPath clip;
    clip.addRoundedRect(QRectF(QPointF(0, 0), QSizeF(image.size()) / dpr), 14, 14);
    painter.setClipPath(clip);
    painter.drawPixmap(0, 0, image);
    logo->setPixmap(rounded);
    logo->show();
    layout->addWidget(logo);
    layout->addSpacing(22);

    for (const SidebarEntry &entry : entries) {
        QPushButton *button = entry.first;
        if (!button)
            continue;
        button->setText("  " + entry.second.first);
        button->setIcon(iconeEmoji(entry.second.second));
        button->setIconSize(QSize(22, 22));
        button->setCursor(Qt::PointingHandCursor);
        button->setFlat(true);
        button->setMinimumHeight(48);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        button->setProperty("actif", button == activeButton);
        button->style()->unpolish(button);
        button->style()->polish(button);
        button->show();
        layout->addWidget(button);
    }
    layout->addStretch(1);

    // Interrupteur jour / nuit : present dans le menu lateral de chaque module, tous synchronises
    auto *interrupteurTheme = new ThemeSwitch(sidebar);
    ThemeGlobal::instance().lier(interrupteurTheme);
    layout->addWidget(interrupteurTheme, 0, Qt::AlignHCenter);
    layout->addSpacing(16);

    if (userName && userRole) {
        userName->setText(name);
        userRole->setText(role);
        userName->setWordWrap(true);
        userRole->setWordWrap(true);
        userName->show();
        userRole->show();
        userName->setStyleSheet("background:transparent;color:white;font-weight:bold;");
        userRole->setStyleSheet("background:transparent;color:white;font-size:11px;");

        QString initials;
        const QStringList parts = name.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        for (const QString &part : parts)
            if (!part.isEmpty() && initials.size() < 2)
                initials += part.left(1);
        auto *avatar = new QLabel(initials.isEmpty() ? QStringLiteral("U") : initials.toUpper(), sidebar);
        avatar->setFixedSize(38, 38);
        avatar->setAlignment(Qt::AlignCenter);
        avatar->setStyleSheet("background:#B39B6A;color:white;font-weight:bold;border-radius:19px;");

        auto *text = new QWidget(sidebar);
        text->setStyleSheet("background:transparent;");
        auto *textLayout = new QVBoxLayout(text);
        textLayout->setContentsMargins(0, 0, 0, 0);
        textLayout->setSpacing(0);
        textLayout->addWidget(userName);
        textLayout->addWidget(userRole);
        auto *profile = new QHBoxLayout;
        profile->setSpacing(8);
        profile->addWidget(avatar);
        profile->addWidget(text, 1);
        layout->addLayout(profile);
    }

    logout->setText("Déconnexion");
    logout->setCheckable(false);
    logout->setAutoExclusive(false);
    logout->setMinimumHeight(32);
    logout->setFlat(true);
    logout->setCursor(Qt::PointingHandCursor);
    logout->setStyleSheet("QPushButton{background:transparent;color:#D8CFBC;text-align:left;padding-left:8px;"
                          "font-size:13px;font-weight:bold;}"
                          "QPushButton:hover{color:white;background:transparent;}");
    logout->show();
    layout->addWidget(logout);
}

void MainWindow::setupSidebar()
{
    QFrame *sb = ui->frameSidebar;
    auto *logo = new QLabel(sb);
    auto *userName = new QLabel(sb);
    auto *userRole = new QLabel(sb);
    auto *logout = new QPushButton(sb);

    // Services uses the exact same shared sidebar layout as every other module.
    ui->navTableauBordServ->hide();
    appliquerSidebarAtelier(sb, logo, userName, userRole, logout,
                            {{ui->navServicesServ, {"Services", "⚙️"}},
                             {ui->navClientsServ, {"Clients", "👥"}},
                             {ui->navEmployesServ, {"Employés", "👤"}},
                             {ui->navMatieresServ, {"Matières premières", "🧵"}},
                             {ui->navArticlesServ, {"Articles", "👗"}},
                             {ui->navEvenementsServ, {"Événements", "🗓️"}}},
                            ui->navServicesServ,
                            m_employeConnecte.prenom() + " " + m_employeConnecte.nom(),
                            m_employeConnecte.poste());
    connect(logout, &QPushButton::clicked, this, &MainWindow::deconnexionDemandee);
}
// ---------- En-tête : création des widgets (placés par setupLayout) ----------
void MainWindow::setupHeader()
{
    lblSousTitre = new QLabel("Location, restauration, nettoyage, authentification — "
                              "planning intelligent et alertes par e-mail",
                              ui->contenuServices);
    lblSousTitre->setWordWrap(true);
    lblSousTitre->setStyleSheet("color:#5F707D; font-size:9pt; font-weight:bold; background:transparent; border:none;");

    ui->txtRecherche->setPlaceholderText("Rechercher par client ou tarif...");
    ui->txtRecherche->setMinimumHeight(32);
    ui->cmbTri->setMinimumHeight(32);
    ui->cmbTri->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    ui->cmbTri->setMinimumContentsLength(10);
    // la liste "Trier par" trie le tableau selon le mot-cle de l'option choisie
    connect(ui->cmbTri, QOverload<int>::of(&QComboBox::activated), this, [this](int) {
        const QString t = ui->cmbTri->currentText().toLower();
        int col = -1;
        if (t.contains("tarif") || t.contains("prix") || t.contains("montant")) col = 6;
        else if (t.contains("début") || t.contains("debut"))                  col = kTriDebut;
        else if (t.contains("fin"))                                          col = 5;
        else if (t.contains("client"))                                       col = 2;
        else if (t.contains("type"))                                         col = 3;
        else if (t.contains("employ"))                                       col = 4;
        else if (t.contains("statut"))                                       col = 7;
        else if (t.contains("article"))                                      col = 1;
        else if (t.contains("réf") || t.contains("ref"))                     col = 0;
        if (col >= 0) trierServices(col, Qt::AscendingOrder);
    });

    btnExportPDF = new QPushButton("Export PDF", ui->contenuServices);
    btnExportPDF->setMinimumSize(130, 32);
    styliserBouton(btnExportPDF, kBtnPlein);
    connect(btnExportPDF, &QPushButton::clicked, this, &MainWindow::exportPdf);

    btnRappels = new QPushButton("Envoyer les rappels", ui->contenuServices);
    btnRappels->setMinimumSize(170, 32);
    styliserBouton(btnRappels, kBtnMarine);
    connect(btnRappels, &QPushButton::clicked, this, &MainWindow::envoyerRappels);

    // la bannière s'adapte à la largeur : le texte passe à la ligne si nécessaire
    ui->lblAlerte->setWordWrap(true);
    ui->lblAlerte->setMinimumHeight(41);
    for (auto *b : {ui->btnAjouter, ui->btnModifier, ui->btnSupprimer, ui->btnNotifications})
        b->setMinimumSize(90, 32);
    styliserBouton(ui->btnAjouter,       kBtnPlein);
    styliserBouton(ui->btnModifier,      kBtnMarine);
    styliserBouton(ui->btnSupprimer,     kBtnRouge);
    styliserBouton(ui->btnNotifications, kBtnContour);
    ui->lblAlerte->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    connect(ui->btnAjouter,   &QPushButton::clicked, this, &MainWindow::onAjouter);
    connect(ui->btnModifier,  &QPushButton::clicked, this, &MainWindow::onModifier);
    connect(ui->btnSupprimer, &QPushButton::clicked, this, &MainWindow::onSupprimer);
    connect(ui->txtRecherche, &QLineEdit::textChanged, this, &MainWindow::onSearch);
}

// ---------- Fiche service (QGridLayout / QVBoxLayout) ----------
void MainWindow::setupFiche()
{
    QWidget *f = ui->frameDetails;

    auto *lblEmp = new QLabel("Employé assigné", f);
    lblEmp->setFont(ui->lblType->font());

    cmbEmploye = new QComboBox(f);
    // la liste des employés vient d'Oracle : voir remplirListesService()

    for (QWidget *w : {(QWidget *)ui->lblSoldeTitre, (QWidget *)ui->lblSolde,
                       (QWidget *)ui->lblBenefice, (QWidget *)ui->lblValeurBenefice})
        w->hide();

    auto makeCard = [f](const QString &name, const QString &titre, QLabel *&valeur,
                        const QString &bg, const QString &fg) -> QFrame * {
        // carte de statistique : bandeau coloré + valeur (même principe que les cartes de Clients)
        auto *card = new QFrame(f);
        card->setObjectName(name);
        card->setMinimumHeight(46);
        card->setStyleSheet(QString("QFrame#%1{background:#FFFDF9; border:1px solid #EADFD0; border-radius:10px;}").arg(name));
        auto *v = new QVBoxLayout(card);
        v->setContentsMargins(0, 0, 0, 0);
        v->setSpacing(0);
        auto *t = new QLabel(titre, card);
        t->setStyleSheet(QString("background:%1; color:%2; font-size:9pt; font-weight:bold; padding:2px 12px;"
                                 " border-top-left-radius:9px; border-top-right-radius:9px; border:none;").arg(bg, fg));
        valeur = new QLabel("0 DT", card);
        valeur->setStyleSheet("font-size:14pt; font-weight:bold; color:#1F3A4D; background:transparent;"
                              " border:none; padding:1px 12px 2px 12px;");
        v->addWidget(t);
        v->addWidget(valeur);
        return card;
    };
    QFrame *cardSolde = makeCard("cardSoldeNew", "Solde restant", lblSoldeVal, "#8B1E2D", "#FFFFFF");
    QFrame *cardBenef = makeCard("cardBenefNew", "Bénéfice",      lblBenefVal, "#4F7857", "#FFFFFF");

    connect(ui->spinTarif,   QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &MainWindow::recalc);
    connect(ui->spinCout,    QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &MainWindow::recalc);
    // Par défaut un QDoubleSpinBox est limité à 99,99 : un tarif de 300 était écrasé en 99.99
    // à l'affichage, puis enregistré tel quel dans Oracle. On élargit les limites (NUMBER(10,2)).
    for (QDoubleSpinBox *sp : {ui->spinTarif, ui->spinCout, ui->spinAcompte}) {
        sp->setDecimals(2);
        sp->setRange(0.0, 99999999.99);
    }

    connect(ui->spinAcompte, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &MainWindow::recalc);

    // --- reçu
    auto *recu = new QFrame(f);
    recu->setObjectName("cardRecu");
    recu->setMinimumHeight(42);
    recu->setStyleSheet("QFrame#cardRecu{background:#FBF8F1; border:1px solid #EADFD0; border-radius:10px;}"
                        "QLabel{background:transparent; border:none;}");
    auto *rl = new QHBoxLayout(recu);
    rl->setContentsMargins(12, 4, 12, 4);
    auto *rt = new QLabel("<b>Reçu de service</b><br><small>Ticket : tarif, acompte, solde</small>", recu);
    rt->setWordWrap(false);
    btnGenerer = new QPushButton("Générer", recu);
    btnGenerer->setMinimumSize(100, 28);
    styliserBouton(btnGenerer, kBtnPlein);
    rl->addWidget(rt, 1);
    rl->addWidget(btnGenerer);
    connect(btnGenerer, &QPushButton::clicked, this, &MainWindow::genererRecu);

    // --- caution, penalite de retard & e-mails client (remplace les alertes systeme)
    ui->chkEcheance->hide();
    ui->chkRetard->hide();
    ui->btnConfigurerAlertes->hide();
    ui->frameAlertesEmail->setTitle(QString());
    ui->frameAlertesEmail->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    ui->frameAlertesEmail->setMaximumHeight(190);
    ui->frameAlertesEmail->setStyleSheet("QGroupBox#frameAlertesEmail{background:#FBF8F1; border:1px solid #EADFD0;"
                                         " border-radius:10px; margin-top:0; padding-top:0;}");
    auto *alColonne = new QVBoxLayout(ui->frameAlertesEmail);
    alColonne->setContentsMargins(14, 8, 14, 8);
    alColonne->setSpacing(6);
    auto *titreAlertes = new QLabel("Location : caution, retard et e-mail client");
    titreAlertes->setStyleSheet("font-family:'Playfair Display'; font-weight:bold; font-size:12pt; color:#1F3A4D;"
                                " background:transparent; border:none;");
    alColonne->addLayout(Charte::enteteCarte(titreAlertes, false));
    auto *al = new QHBoxLayout;
    alColonne->addLayout(al, 1);
    al->setContentsMargins(0, 0, 0, 0);
    al->setSpacing(10);
    txtAlertes = new QTextEdit(ui->frameAlertesEmail);
    txtAlertes->setReadOnly(true);
    txtAlertes->setMinimumHeight(40);
    txtAlertes->setStyleSheet("QTextEdit{background:#FFFFFF; border:1px solid #CDBF9F; border-radius:7px; color:#1F2933;}");
    al->addWidget(txtAlertes, 1);

    auto *colPrix = new QVBoxLayout;
    colPrix->setSpacing(3);
    auto *lblCaution = new QLabel("Caution", ui->frameAlertesEmail);
    lblCaution->setStyleSheet("font-weight:bold; color:#5F707D; font-size:9pt; background:transparent;");
    spinCaution = new QDoubleSpinBox(ui->frameAlertesEmail);
    spinCaution->setRange(0, 100000);
    spinCaution->setDecimals(2);
    spinCaution->setSuffix(" DT");
    spinCaution->setMinimumHeight(26);
    cmbModeleMail = new QComboBox(ui->frameAlertesEmail);
    cmbModeleMail->addItems({"E-mail : automatique", "E-mail : confirmation", "E-mail : rappel", "E-mail : retard"});
    cmbModeleMail->setMinimumHeight(26);
    btnMailClient = new QPushButton("Envoyer le mail", ui->frameAlertesEmail);
    btnMailClient->setMinimumHeight(27);
    styliserBouton(btnMailClient, kBtnMarine);
    colPrix->addWidget(lblCaution);
    colPrix->addWidget(spinCaution);
    colPrix->addStretch();
    colPrix->addWidget(cmbModeleMail);
    colPrix->addWidget(btnMailClient);
    al->addLayout(colPrix, 0);
    connect(btnMailClient, &QPushButton::clicked, this, &MainWindow::onPreparerMailClient);

    // le panneau suit le formulaire en direct (tarif, type, dates, statut, caution, client)
    auto majPanneau = [this]() {
        const bool ok = m_current >= 0 && m_current < m_services.size();
        rafraichirAlertes(ok ? m_services[m_current] : Service());
    };
    // caution proposee automatiquement (30 % du tarif) tant qu'elle n'a pas ete saisie a la main
    auto majCaution = [this, majPanneau]() {
        if (!m_cautionManuelle && ui->cmdType->currentText() == "Location") {
            const QSignalBlocker bloc(spinCaution);
            spinCaution->setValue(Service::cautionParDefaut(ui->spinTarif->value()));
        }
        majPanneau();
    };
    connect(ui->spinTarif, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, majCaution);
    connect(ui->cmdType,   QOverload<int>::of(&QComboBox::currentIndexChanged), this, majCaution);
    connect(spinCaution,   QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, [this, majPanneau]() {
        m_cautionManuelle = true;
        majPanneau();
    });
    connect(ui->cmbClient,     QOverload<int>::of(&QComboBox::currentIndexChanged), this, majPanneau);
    connect(ui->cmbStatut,     QOverload<int>::of(&QComboBox::currentIndexChanged), this, majPanneau);
    connect(ui->dateDebutEdit, &QDateEdit::dateChanged, this, majPanneau);
    connect(ui->dateFin,       &QDateEdit::dateChanged, this, majPanneau);

    // --- boutons du bas
    btnEnregistrer = new QPushButton("Enregistrer", f);
    btnEnregistrer->setMinimumHeight(32);
    styliserBouton(btnEnregistrer, kBtnPlein);
    btnAnnuler = new QPushButton("Annuler", f);
    btnAnnuler->setMinimumHeight(32);
    styliserBouton(btnAnnuler, kBtnContour);
    connect(btnEnregistrer, &QPushButton::clicked, this, &MainWindow::onSave);
    connect(btnAnnuler,     &QPushButton::clicked, this, &MainWindow::onCancel);

    // --- champs : grille 2 colonnes qui s'étire avec la largeur du panneau
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(4);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);

    const QList<QComboBox *> combos = {ui->cmbArticle, ui->cmbClient, ui->cmdType,
                                       cmbEmploye, ui->cmbStatut};
    for (QComboBox *c : combos) {
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        c->setMinimumContentsLength(8);
    }
    const QList<QWidget *> champs = {ui->cmbArticle, ui->cmbClient, ui->cmdType, cmbEmploye,
                                     ui->dateDebutEdit, ui->dateFin, ui->spinTarif, ui->spinCout,
                                     ui->spinAcompte, ui->cmbStatut};
    for (QWidget *w : champs) {
        w->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        w->setMinimumHeight(26);
    }

    struct Ligne { QWidget *l0, *w0, *l1, *w1; };
    const QList<Ligne> lignes = {
                                  {ui->lblArticle,   ui->cmbArticle,     ui->lblClient,  ui->cmbClient},
                                  {ui->lblType,      ui->cmdType,        lblEmp,         cmbEmploye},
                                  {ui->lblDateDebut, ui->dateDebutEdit,  ui->lblDateFin, ui->dateFin},
                                  {ui->lblTarif,     ui->spinTarif,      ui->lblCout,    ui->spinCout},
                                  {ui->lblAcompte,   ui->spinAcompte,    ui->lblStatut,  ui->cmbStatut},
                                  };
    int r = 0;
    for (const Ligne &l : lignes) {
        for (QWidget *lbl : {l.l0, l.l1}) {
            lbl->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
            lbl->setMinimumHeight(0);
            lbl->setContentsMargins(0, r == 0 ? 0 : 2, 0, 0);
        }
        grid->addWidget(l.l0, r, 0);
        grid->addWidget(l.l1, r, 1);
        grid->addWidget(l.w0, r + 1, 0);
        grid->addWidget(l.w1, r + 1, 1);
        r += 2;
    }

    lblConflit = new QLabel(f);
    lblConflit->setWordWrap(true);
    lblConflit->setStyleSheet("background:#FBEEEF; color:#8B1E2D; border:1px solid #8B1E2D;"
                              "border-radius:10px; padding:6px 10px; font-size:9pt; font-weight:bold;");
    lblConflit->hide();

    // vérification en direct dès que l'article ou les dates changent
    connect(ui->cmbArticle, &QComboBox::currentTextChanged, this, [this]() { verifierConflit(); });
    connect(ui->dateDebutEdit, &QDateEdit::dateChanged, this, [this]() { verifierConflit(); });
    connect(ui->dateFin,       &QDateEdit::dateChanged, this, [this]() { verifierConflit(); });

    auto *root = new QVBoxLayout(f);
    root->setContentsMargins(20, 10, 20, 12);
    root->setSpacing(5);
    ui->frameDetails->setTitle(QString());        // le titre est la ligne « titre + filet » ci-dessous
    ui->dateDebutEdit->setCalendarPopup(true);    // même sélecteur de date que dans les autres modules
    ui->dateFin->setCalendarPopup(true);
    auto *titreFiche = new QLabel("Fiche service");
    titreFiche->setObjectName("titreFicheService");
    root->addLayout(Charte::enteteCarte(titreFiche));
    root->addSpacing(4);
    root->addLayout(grid);
    root->addWidget(lblConflit);

    auto *cards = new QHBoxLayout;
    cards->setSpacing(12);
    cards->addWidget(cardSolde, 1);
    cards->addWidget(cardBenef, 1);
    root->addLayout(cards);

    root->addWidget(recu);
    root->addWidget(ui->frameAlertesEmail, 100);   // absorbe l'espace libre (jusqu'à 180 px)

    auto *btns = new QHBoxLayout;
    btns->setSpacing(12);
    btns->addWidget(btnEnregistrer, 1);
    btns->addWidget(btnAnnuler, 1);
    root->addLayout(btns);
    root->addStretch(1);   // sur très grand écran, le surplus va sous les boutons
}

// ---------- Tableau ----------
void MainWindow::setupTable()
{
    auto *t = ui->tableServices;
    t->setHorizontalHeaderLabels({"Référence", "Article", "Client", "Type", "Employé",
                                  "Fin prévue", "Tarif", "Statut"});
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setAlternatingRowColors(true);
    t->setShowGrid(false);
    t->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    t->verticalHeader()->hide();
    t->verticalHeader()->setDefaultSectionSize(27);

    // colonnes : les textes longs se partagent la largeur disponible,
    // les colonnes courtes (ID, type, date, tarif, statut) s'ajustent à leur contenu
    auto *h = t->horizontalHeader();
    h->setStretchLastSection(false);
    h->setHighlightSections(false);
    h->setSectionsClickable(true);                 // clic sur un en-tete = tri du tableau
    h->setCursor(Qt::PointingHandCursor);
    connect(h, &QHeaderView::sectionClicked, this, [this](int col) {
        const Qt::SortOrder o = (col == m_triCol && m_triOrdre == Qt::AscendingOrder)
                                    ? Qt::DescendingOrder : Qt::AscendingOrder;
        trierServices(col, o);
    });
    h->setMinimumSectionSize(70);
    h->setSectionResizeMode(0, QHeaderView::ResizeToContents);   // ID
    h->setSectionResizeMode(1, QHeaderView::Stretch);            // Article
    h->setSectionResizeMode(2, QHeaderView::Stretch);            // Client
    h->setSectionResizeMode(3, QHeaderView::ResizeToContents);   // Type
    h->setSectionResizeMode(4, QHeaderView::Stretch);            // Employé
    h->setSectionResizeMode(5, QHeaderView::ResizeToContents);   // Fin prévue
    h->setSectionResizeMode(6, QHeaderView::ResizeToContents);   // Tarif
    h->setSectionResizeMode(7, QHeaderView::ResizeToContents);   // Statut

    t->setItemDelegateForColumn(3, new BadgeDelegate(t));
    t->setItemDelegateForColumn(7, new BadgeDelegate(t));
    t->setStyleSheet(
        "QTableWidget{background:white; alternate-background-color:#FBF8F1; color:#1F2933; border:1px solid #DCCFB0;"
        " border-radius:6px; gridline-color:#ECE4D0;}"
        "QHeaderView::section{background:#1F3A4D; color:white; padding:6px; border:none; font-weight:bold;}"
        "QTableWidget::item:selected{background:#F4DFE2; color:#1F3A4D;}");

    lblCount = new QLabel(ui->contenuServices);
    lblCount->setWordWrap(true);
    lblCount->setStyleSheet("color:#5F707D; font-size:9pt; font-weight:bold; background:transparent;");

    connect(t, &QTableWidget::itemSelectionChanged, this, &MainWindow::onRowSelected);
}

void MainWindow::loadDemoData()
{
    m_services = {
                   {"SV001","Tailleur bouclé · Chanel","Ines Mansouri","Location","Mouna Ayari",QDate(2026,9,20),QDate(2026,9,28),120,45,80,"En cours"},
                   {"SV002","Smoking « Le Smoking »","","Authentification","Mouna Ayari",QDate(2026,9,15),QDate(2026,9,24),200,70,100,"En cours"},
                   {"SV003","Robe trapèze · Balenciaga","","Restauration","Sami Guesmi",QDate(2026,8,30),QDate(2026,9,10),350,140,150,"En retard"},
                   {"SV004","Sac matelassé · Chanel","Yassine Trabelsi","Location","Mouna Ayari",QDate(2026,9,18),QDate(2026,9,25),260,90,120,"En cours"},
                   {"SV005","Robe du soir · Givenchy","","Nettoyage","Karim Fekih",QDate(2026,9,10),QDate(2026,9,18),80,25,80,"Terminé"},
                   {"SV006","Manteau ceinturé · Carven","","Restauration","Amine Sassi",QDate(2026,9,20),QDate(2026,9,30),300,120,100,"En attente"},
                   {"SV007","Foulard en soie · Hermès","","Nettoyage","Salma Trabelsi",QDate(2026,9,12),QDate(2026,9,19),70,20,70,"Terminé"},
                   {"SV008","Robe fourreau · Balmain","","Authentification","Mouna Ayari",QDate(2026,8,25),QDate(2026,9,5),180,60,90,"En retard"},
                   {"SV009","Cape en velours · Dior","Nour Gharbi","Location","Mouna Ayari",QDate(2026,9,1),QDate(2026,9,12),150,55,75,"En cours"},
                   };
    auto *t = ui->tableServices;
    t->setRowCount(m_services.size());
    for (int r = 0; r < m_services.size(); ++r) fillRow(r);
}

void MainWindow::fillRow(int r)
{
    const Service &s = m_services[r];
    const QStringList v = { s.reference.isEmpty() ? QString("Nouveau") : s.reference, s.article, s.client.isEmpty() ? "—" : s.client, s.type,
                           s.employe, s.fin.toString("dd/MM/yyyy"),
                           QString::number(s.tarif, 'f', 0), s.statut };
    for (int c = 0; c < v.size(); ++c)
        ui->tableServices->setItem(r, c, new QTableWidgetItem(v[c]));
    applyRowStyle(r);
}

void MainWindow::applyRowStyle(int r)
{
    const bool late = (m_services[r].statut == "En retard");
    for (int c = 0; c < ui->tableServices->columnCount(); ++c)
        if (auto *it = ui->tableServices->item(r, c))
            it->setBackground(late ? QBrush(QColor("#FBEEEF")) : QBrush());
}

// ---------- Tri du tableau (clic sur un en-tete ou liste "Trier par") ----------
// On trie le vecteur m_services lui-meme puis on reconstruit les lignes : ainsi l'index d'une ligne
// reste toujours l'index du service dans m_services (selection, enregistrement, suppression...).
void MainWindow::trierServices(int col, Qt::SortOrder ordre)
{
    if (m_services.size() < 2) return;

    // service actuellement affiche dans la fiche : on le retrouve apres le tri
    const bool avait = m_current >= 0 && m_current < m_services.size();
    const QString idCur  = avait ? m_services[m_current].id : QString();
    const QString refCur = avait ? m_services[m_current].reference : QString();

    auto nonEnregistre = [](const Service &s) { return s.id.isEmpty() && s.reference.isEmpty(); };
    auto cmp = [](auto x, auto y) { return x < y ? -1 : (x > y ? 1 : 0); };
    std::stable_sort(m_services.begin(), m_services.end(),
                     [&](const Service &a, const Service &b) {
        const bool na = nonEnregistre(a), nb = nonEnregistre(b);
        if (na || nb) return !na && nb;              // une ligne "Nouveau" reste toujours en bas
        int c = 0;
        switch (col) {
        case 0: c = QString::localeAwareCompare(a.reference, b.reference); break;
        case 1: c = QString::localeAwareCompare(a.article,   b.article);   break;
        case 2: c = QString::localeAwareCompare(a.client,    b.client);    break;
        case 3: c = QString::localeAwareCompare(a.type,      b.type);      break;
        case 4: c = QString::localeAwareCompare(a.employe,   b.employe);   break;
        case 5: c = cmp(a.fin,   b.fin);   break;
        case 6: c = cmp(a.tarif, b.tarif); break;
        case 7: c = QString::localeAwareCompare(a.statut, b.statut); break;
        case kTriDebut: c = cmp(a.debut, b.debut); break;
        }
        if (c == 0) return false;
        return ordre == Qt::AscendingOrder ? c < 0 : c > 0;
    });

    for (int r = 0; r < m_services.size(); ++r) fillRow(r);

    // meme service selectionne, sans recharger la fiche (les saisies en cours sont conservees)
    int idx = -1;
    for (int r = 0; r < m_services.size() && avait; ++r)
        if (m_services[r].id == idCur && m_services[r].reference == refCur) { idx = r; break; }
    {
        const QSignalBlocker bloc(ui->tableServices);
        if (idx >= 0) {
            ui->tableServices->selectRow(idx);
            ui->tableServices->scrollToItem(ui->tableServices->item(idx, 0));
        }
    }
    if (idx >= 0) m_current = idx;

    // fleche dans l'en-tete de la colonne triee
    m_triCol = col;
    m_triOrdre = ordre;
    QStringList titres = {"Référence", "Article", "Client", "Type", "Employé", "Fin prévue", "Tarif", "Statut"};
    if (col >= 0 && col < titres.size())
        titres[col] += (ordre == Qt::AscendingOrder) ? QString::fromUtf8(" ▲") : QString::fromUtf8(" ▼");
    ui->tableServices->setHorizontalHeaderLabels(titres);

    onSearch(ui->txtRecherche->text());              // reapplique le filtre de recherche aux nouvelles lignes
}

// ---------- Fiche <-> tableau ----------
void MainWindow::onRowSelected()
{
    m_current = ui->tableServices->currentRow();
    fillForm(m_current);
}

void MainWindow::fillForm(int i)
{
    if (i < 0 || i >= m_services.size()) return;
    const Service &s = m_services[i];
    if (auto *titreFiche = ui->frameDetails->findChild<QLabel *>("titreFicheService"))
        titreFiche->setText(s.reference.isEmpty() ? QString("Fiche service") : "Fiche service · " + s.reference);
    setCombo(ui->cmbArticle, s.article);
    const int ic = ui->cmbClient->findData(s.idClient);
    ui->cmbClient->setCurrentIndex(ic >= 0 ? ic : 0);   // 0 = ligne vide
    setCombo(ui->cmdType,    s.type);
    setCombo(cmbEmploye,     s.employe);
    setCombo(ui->cmbStatut,  s.statut);
    ui->dateDebutEdit->setDate(s.debut);
    ui->dateFin->setDate(s.fin);
    ui->spinTarif->setValue(s.tarif);
    ui->spinCout->setValue(s.cout);
    ui->spinAcompte->setValue(s.acompte);
    {
        const QSignalBlocker bloc(spinCaution);
        spinCaution->setValue(s.caution);
    }
    m_cautionManuelle = s.caution > 0 && qAbs(s.caution - Service::cautionParDefaut(s.tarif)) > 0.005;
    recalc();
    verifierConflit();
    rafraichirAlertes(s);
}

void MainWindow::recalc()
{
    lblSoldeVal->setText(dt(ui->spinTarif->value() - ui->spinAcompte->value()));
    lblBenefVal->setText(dt(ui->spinTarif->value() - ui->spinCout->value()));
}

void MainWindow::onSave()
{
    if (m_current < 0) return;
    Service s = m_services[m_current];   // copie : rien n'est modifié tant que tout n'est pas valide
    s.article = ui->cmbArticle->currentText();
    s.client  = ui->cmbClient->currentText();
    s.idClient = ui->cmbClient->currentData().toInt();
    s.type    = ui->cmdType->currentText();
    s.employe = cmbEmploye->currentText();
    s.statut  = ui->cmbStatut->currentText();
    s.debut   = ui->dateDebutEdit->date();
    s.fin     = ui->dateFin->date();
    s.tarif   = ui->spinTarif->value();
    s.cout    = ui->spinCout->value();
    s.acompte = ui->spinAcompte->value();
    s.caution = (s.type == "Location") ? spinCaution->value() : 0.0;

    // Contrôle de saisie AVANT tout enregistrement
    QString erreur;
    if (!s.valider(erreur)) {
        QMessageBox::warning(this, "Contrôle de saisie", erreur);
        return;
    }

    // Métier innovant : un même article ne peut pas être dans deux services qui se chevauchent
    const QVector<int> conflits = trouverConflits(s, m_current);
    if (!conflits.isEmpty()) {
        QStringList lignes;
        QDate libre = s.debut;
        for (int i : conflits) {
            const Service &o = m_services[i];
            lignes << QString("• %1 (%2 → %3, %4)").arg(refService(o), o.debut.toString("dd/MM/yyyy"),
                                                        o.fin.toString("dd/MM/yyyy"), o.type);
            libre = qMax(libre, o.fin.addDays(1));
        }
        QMessageBox::warning(this, "Conflit de dates",
                             QString("L'article « %1 » est déjà engagé dans :\n%2\n\n"
                                     "Prochaine disponibilité : %3.\nChangez les dates ou l'article.")
                                 .arg(s.article, lignes.join("\n"), libre.toString("dd/MM/yyyy")));
        return;
    }

    // 1) Base de données d'abord : INSERT si le service n'a pas encore d'ID, sinon UPDATE
    const bool ok = s.id.isEmpty() ? s.ajouter() : s.modifier();
    if (!ok) {
        QMessageBox::critical(this, "Oracle",
                              "Échec de l'enregistrement dans la base.\nVoir la console pour le détail.");
        return;
    }

    // 2) Puis l'interface (s.id contient maintenant l'ID généré, jamais affiché)
    m_services[m_current] = s;
    fillRow(m_current);
    ui->tableServices->selectRow(m_current);
    updateChart();
    updateBanner();
    updateCount();
    rafraichirAlertes(s);
    statusBar()->showMessage("Service " + s.reference + " enregistré", 3000);
    if (m_triCol >= 0)                               // garde le tri actif apres modification
        trierServices(m_triCol, m_triOrdre);
}

void MainWindow::onCancel() { fillForm(m_current); }

void MainWindow::onSearch(const QString &text)
{
    auto *t = ui->tableServices;
    for (int r = 0; r < t->rowCount(); ++r) {
        bool ok = text.isEmpty();
        for (int c : {0, 1, 2, 6})
            if (t->item(r, c) && t->item(r, c)->text().contains(text, Qt::CaseInsensitive))
                ok = true;
        t->setRowHidden(r, !ok);
    }
    updateCount();
}

void MainWindow::updateCount()
{
    int n = 0;
    for (int r = 0; r < ui->tableServices->rowCount(); ++r)
        if (!ui->tableServices->isRowHidden(r)) ++n;
    lblCount->setText(QString("%1 services affichés · les retards sont détectés à chaque "
                              "ouverture et toutes les heures").arg(n));
}

void MainWindow::updateBanner()
{
    QStringList ids;
    for (const Service &s : std::as_const(m_services))
        if (s.statut == "En retard") ids << refService(s);
    double penalitesEnCours = 0;
    for (const Service &s : std::as_const(m_services))
        if (s.statut != QString::fromUtf8("Terminé"))
            penalitesEnCours += Service::calculerPenalite(s).penalite;
    // carte crème avec un liseré de couleur (bordeaux = retard, vert = tout va bien)
    ui->lblAlerte->setStyleSheet(QString(
        "QLabel#lblAlerte{color:%1; background:#FFFDF9; border:1px solid #EADFD0; border-left:5px solid %1;"
        " border-radius:12px; padding:8px 14px; font-weight:bold; font-size:10pt;}")
            .arg(ids.isEmpty() ? "#4F7857" : "#8B1E2D"));
    ui->lblAlerte->setText(ids.isEmpty()
                               ? "Aucun service en retard"
                               : QString("%1 services dépassent leur date de fin prévue (%2)%3")
                                     .arg(ids.size()).arg(ids.join(" · "),
                                          penalitesEnCours > 0
                                              ? QString(" · pénalités en cours : %1 DT").arg(penalitesEnCours, 0, 'f', 2)
                                              : QString()));
}

// ---------- Caution, penalite de retard & e-mails client (panneau de la fiche) ----------
// Service courant avec les valeurs saisies dans le formulaire (non encore enregistrees)
Service MainWindow::serviceDepuisFormulaire() const
{
    const bool ok = m_current >= 0 && m_current < m_services.size();
    Service t = ok ? m_services[m_current] : Service();
    t.article  = ui->cmbArticle->currentText();
    t.client   = ui->cmbClient->currentText();
    t.idClient = ui->cmbClient->currentData().toInt();
    t.type     = ui->cmdType->currentText();
    t.employe  = cmbEmploye->currentText();
    t.statut   = ui->cmbStatut->currentText();
    t.debut    = ui->dateDebutEdit->date();
    t.fin      = ui->dateFin->date();
    t.tarif    = ui->spinTarif->value();
    t.cout     = ui->spinCout->value();
    t.acompte  = ui->spinAcompte->value();
    t.caution  = (t.type == "Location") ? spinCaution->value() : 0.0;
    return t;
}

void MainWindow::rafraichirAlertes(const Service &s)
{
    auto dt2 = [](double v) { return QString::number(v, 'f', 2) + " DT"; };
    const Service t = serviceDepuisFormulaire();
    const double tarif = t.tarif;
    const bool location = (t.type == "Location");
    spinCaution->setEnabled(location);

    QString html = "<div style='margin-bottom:2px;'><b>Caution & pénalité de retard</b></div>";
    if (!location) {
        html += "<div style='color:#8A8375;'>Caution et pénalité : réservées aux services de type Location.</div>";
    } else if (tarif <= 0) {
        html += "<div style='color:#8A8375;'>Saisissez le tarif : la caution proposée est de 30 % du tarif.</div>";
    } else {
        // une location que l'on vient de passer a "Termine" dans la fiche est simulee comme rendue aujourd'hui
        const bool vientDeTerminer = t.statut == QString::fromUtf8("Terminé")
                                     && s.statut != QString::fromUtf8("Terminé");
        const PenaliteLocation p = Service::calculerPenalite(t, vientDeTerminer ? QDate::currentDate() : QDate());
        html += QString("<div>Caution demandée <b>%1</b> · pénalité <b>%2 %</b> du tarif (%3) par jour de retard</div>")
                    .arg(dt2(p.caution)).arg(Service::TAUX_PENALITE_JOUR * 100.0, 0, 'f', 0).arg(dt2(p.penaliteJour));
        if (p.joursRetard <= 0) {
            html += p.termine
                ? QString("<div style='color:#4F7857;'>Restituée à temps : caution rendue en totalité (%1)</div>").arg(dt2(p.caution))
                : QString("<div style='color:#4F7857;'>Aucun retard · restitution prévue le %1</div>")
                      .arg(t.fin.toString("dd/MM/yyyy"));
        } else {
            html += QString("<div style='color:#8B1E2D;'>Retard de <b>%1 jour(s)</b> → pénalité <b>%2</b>%3%4</div>")
                        .arg(p.joursRetard).arg(dt2(p.penalite))
                        .arg(p.plafonnee ? QString(" (plafond atteint)") : QString())
                        .arg(p.termine ? QString() : QString(" · provisoire, le retard continue"));
            html += QString("<div>Retenue sur la caution <b>%1</b> → caution à rendre <b>%2</b></div>")
                        .arg(dt2(p.retenue), dt2(p.cautionARendre));
            if (p.resteAPayer > 0)
                html += QString("<div style='color:#8B1E2D;'>La pénalité dépasse la caution : le client doit encore <b>%1</b></div>")
                            .arg(dt2(p.resteAPayer));
        }
    }

    // --- controle qualite : anomalies detectees dans les valeurs saisies
    html += "<div style='margin-top:6px;'><b>Contrôle qualité</b></div>";
    const QVector<AlerteService> anomalies = Service::detecterAnomalies(t, m_services);
    if (anomalies.isEmpty()) {
        html += "<div style='color:#4F7857;'>Aucune anomalie détectée.</div>";
    } else {
        static const QString icone[3]   = {"Grave :", "À surveiller :", "Information :"};
        static const QString couleur[3] = {"#8B1E2D", "#7A5E1A", "#1F3A4D"};
        for (const AlerteService &x : anomalies) {
            const int n = qBound(0, x.niveau, 2);
            html += QString("<div style='color:%1;'><b>%2</b> %3</div>").arg(couleur[n], icone[n], x.message.toHtmlEscaped());
        }
    }
    txtAlertes->setHtml(html);
}

void MainWindow::onPreparerMailClient()
{
    const bool ok = m_current >= 0 && m_current < m_services.size();
    if (!ok || m_services[m_current].reference.isEmpty()) {
        QMessageBox::information(this, "E-mail", "Enregistrez d'abord le service : l'e-mail utilise sa référence.");
        return;
    }
    const int idClient = ui->cmbClient->currentData().toInt();
    if (idClient <= 0) {
        QMessageBox::information(this, "E-mail", "Choisissez d'abord un client pour ce service.");
        return;
    }

    const Service t = serviceDepuisFormulaire();
    static const ModeleMail modeles[4] = {ModeleMail::Auto, ModeleMail::Confirmation,
                                          ModeleMail::Rappel, ModeleMail::Retard};
    ModeleMail modele = modeles[qBound(0, cmbModeleMail->currentIndex(), 3)];
    if (modele == ModeleMail::Auto)
        modele = Service::modeleMailAuto(t);
    static const char *noms[4] = {"", "confirmation", "rappel", "retard"};
    const QString nomModele = noms[int(modele)];

    // anti-doublon : meme e-mail deja prepare aujourd'hui ?
    if (Service::dernierMail(t.reference, modele) == QDate::currentDate()) {
        const auto rep = QMessageBox::question(this, "E-mail",
            QString("Un e-mail « %1 » a déjà été préparé aujourd'hui pour %2.\nLe préparer de nouveau ?")
                .arg(nomModele, t.reference));
        if (rep != QMessageBox::Yes) return;
    }

    QString sujet, corps;
    Service::composerMail(t, modele, ui->cmbClient->currentText(), sujet, corps);

    const QString email = Service::emailClient(idClient);
    if (email.isEmpty()) {
        QMessageBox::warning(this, "E-mail", "Ce client n'a pas d'adresse e-mail dans sa fiche : ajoutez-la d'abord.");
        return;
    }

    QString erreur;
    if (!envoyerMailSmtp(email, sujet, corps, erreur)) {
        if (!erreur.isEmpty())
            QMessageBox::warning(this, "E-mail", "L'e-mail n'a pas pu être envoyé.\n\n" + erreur);
        return;
    }
    Service::noterMailPrepare(t.reference, modele);
    txtAlertes->append(QString("E-mail « %1 » envoyé à %2 — %3").arg(nomModele, ui->cmbClient->currentText(), t.reference));
    statusBar()->showMessage(QString("E-mail « %1 » envoyé à %2").arg(nomModele, email), 6000);
}

// Envoi SMTP direct (sans Outlook). Demande les parametres la premiere fois ou apres un echec.
bool MainWindow::envoyerMailSmtp(const QString &dest, const QString &sujet, const QString &corps, QString &erreur)
{
    SmtpConfig cfg = SmtpClient::charger();
    if (!cfg.complete()) {
        if (!SmtpClient::configurer(this)) { erreur.clear(); return false; }
        cfg = SmtpClient::charger();
    }
    while (true) {
        QGuiApplication::setOverrideCursor(Qt::WaitCursor);
        const bool ok = SmtpClient::envoyer(cfg, dest, sujet, corps, erreur);
        QGuiApplication::restoreOverrideCursor();
        if (ok) return true;

        const auto rep = QMessageBox::question(this, "E-mail",
            "L'envoi a échoué :\n" + erreur + "\n\nModifier les paramètres SMTP et réessayer ?");
        if (rep != QMessageBox::Yes) { erreur.clear(); return false; }
        if (!SmtpClient::configurer(this)) { erreur.clear(); return false; }
        cfg = SmtpClient::charger();
    }
}

// ---------- Statistiques : 2 boutons -> fenêtre de courbes ----------
namespace {

// Chiffres de l'année en cours pour un type de statistique (demande ou rentabilité)
struct StatsAnnee {
    int annee = 0;
    QStringList types;
    QVector<QVector<double>> val;      // val[type][mois]
    QVector<double> totaux;            // total par type
    int meilleur = 0;                  // index du type gagnant
    double somme = 0;                  // somme de tous les types
    int nbServices = 0;
};

StatsAnnee calculerStats(const QVector<Service> &services, bool profit)
{
    StatsAnnee st;
    st.annee = QDate::currentDate().year();
    st.types = {"Location", "Restauration", "Nettoyage", "Authentification"};
    st.val = QVector<QVector<double>>(st.types.size(), QVector<double>(12, 0.0));
    st.totaux = QVector<double>(st.types.size(), 0.0);
    for (const Service &sv : services) {
        if (!sv.debut.isValid() || sv.debut.year() != st.annee) continue;
        const int t = st.types.indexOf(sv.type);
        if (t < 0) continue;
        const double v = profit ? (sv.tarif - sv.cout) : 1.0;
        st.val[t][sv.debut.month() - 1] += v;
        st.totaux[t] += v;
        st.somme += v;
        ++st.nbServices;
    }
    for (int t = 1; t < st.types.size(); ++t)
        if (st.totaux[t] > st.totaux[st.meilleur]) st.meilleur = t;
    return st;
}

// Dessine les courbes (une par type de service) dans un QChart existant
void dessinerCourbes(QChart *chart, const StatsAnnee &st, bool profit)
{
    static const QStringList mois = {"Jan", "Fév", "Mar", "Avr", "Mai", "Juin",
                                     "Juil", "Août", "Sep", "Oct", "Nov", "Déc"};
    static const QList<QColor> couleurs = {QColor("#8B1E2D"), QColor("#1F3A4D"),
                                           QColor("#C9A66B"), QColor("#4F7857")};
    const QColor encre("#1F3A4D");

    chart->removeAllSeries();
    const auto anciens = chart->axes();
    for (QAbstractAxis *ax : anciens) { chart->removeAxis(ax); delete ax; }

    double mn = 0, mx = 0;
    for (const auto &ligne : st.val)
        for (double v : ligne) { mn = qMin(mn, v); mx = qMax(mx, v); }

    // axe X : mois
    auto *axeX = new QCategoryAxis;
    axeX->setStartValue(0.5);
    for (int m = 0; m < 12; ++m) axeX->append(mois[m], m + 1);
    axeX->setLabelsPosition(QCategoryAxis::AxisLabelsPositionOnValue);
    axeX->setRange(0.5, 12.5);
    axeX->setGridLineVisible(false);
    axeX->setLabelsColor(encre);
    axeX->setLinePenColor(QColor("#CDBF9F"));
    chart->addAxis(axeX, Qt::AlignBottom);

    // axe Y
    auto *axeY = new QValueAxis;
    const double haut = (mx <= 0) ? (profit ? 100.0 : 3.0) : (profit ? mx * 1.2 : mx + 1);
    const double bas  = (mn < 0) ? mn * 1.2 : 0.0;
    axeY->setRange(bas, haut);
    if (profit) {
        axeY->setLabelFormat("%.0f");
        axeY->setTitleText("Bénéfice (DT)");
    } else {
        axeY->setLabelFormat("%d");
        axeY->setTitleText("Nombre de services");
        axeY->setTickType(QValueAxis::TicksDynamic);
        axeY->setTickAnchor(0);
        axeY->setTickInterval(haut <= 10 ? 1 : qCeil(haut / 6));
    }
    axeY->setLabelsColor(encre);
    axeY->setTitleBrush(QBrush(encre));
    axeY->setGridLineColor(QColor("#ECE4D0"));
    axeY->setLinePenColor(QColor("#CDBF9F"));
    chart->addAxis(axeY, Qt::AlignLeft);

    for (int t = 0; t < st.types.size(); ++t) {
        auto *ser = new QLineSeries;          // segments droits : pas de dépassement entre les points
        ser->setName(st.types[t]);
        QPen pen(couleurs[t]);
        pen.setWidth(t == st.meilleur && st.totaux[t] > 0 ? 4 : 2);
        pen.setCapStyle(Qt::RoundCap);
        pen.setJoinStyle(Qt::RoundJoin);
        ser->setPen(pen);
        ser->setPointsVisible(true);
        for (int m = 0; m < 12; ++m)
            ser->append(m + 1, st.val[t][m]);
        chart->addSeries(ser);
        ser->attachAxis(axeX);
        ser->attachAxis(axeY);

        // infobulle au survol d'un point
        const QString nom = st.types[t];
        QObject::connect(ser, &QLineSeries::hovered, chart, [nom, profit](const QPointF &p, bool entre) {
            if (!entre) { QToolTip::hideText(); return; }
            const int m = qBound(1, qRound(p.x()), 12);
            const QString v = profit ? QString("%1 DT").arg(p.y(), 0, 'f', 0)
                                     : QString("%1 service(s)").arg(qRound(p.y()));
            QToolTip::showText(QCursor::pos(), QString("%1 · %2 : %3").arg(nom, mois[m - 1], v));
        });
    }

    chart->setTitle(QString());
    chart->setBackgroundBrush(Qt::transparent);
    chart->setBackgroundPen(Qt::NoPen);
    chart->setMargins(QMargins(6, 6, 6, 6));
    chart->legend()->setVisible(true);
    chart->legend()->setAlignment(Qt::AlignBottom);
    chart->legend()->setLabelColor(encre);
    chart->setAnimationOptions(QChart::NoAnimation);
}

QString resumeBouton(const StatsAnnee &st, bool profit)
{
    if (st.totaux[st.meilleur] <= 0) return "Aucune donnée cette année";
    return profit ? QString("%1 · %2").arg(st.types[st.meilleur], dt(st.totaux[st.meilleur]))
                  : QString("%1 · %2 service(s)").arg(st.types[st.meilleur]).arg(int(st.totaux[st.meilleur]));
}

// Fenêtre « Statistiques annuelles » : cartes de synthèse + courbes, bascule Demande / Rentabilité
void ouvrirFenetreStatistiques(QWidget *parent, const QVector<Service> &services, bool profitInitial)
{
    const QString bordeaux = "#8B1E2D", marine = "#1F3A4D", gris = "#5F707D", beige = "#F6EDE4";
    const StatsAnnee stDem = calculerStats(services, false);
    const StatsAnnee stRen = calculerStats(services, true);

    QDialog dlg(parent);
    dlg.setWindowTitle("Statistiques annuelles — Atelier Vintage Couture");
    dlg.setStyleSheet("QDialog{background:#F5F1E8;} QLabel{background:transparent; border:none;}");
    dlg.resize(1000, 680);

    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(22, 18, 22, 18);
    lay->setSpacing(14);

    // ---- en-tête ----
    auto *titre = new QLabel(QString("Statistiques annuelles %1").arg(stDem.annee), &dlg);
    titre->setStyleSheet(QString("font-family:'Playfair Display'; font-size:20pt; font-weight:bold; color:%1;").arg(marine));
    auto *sous = new QLabel("Demande et rentabilité de chaque type de service, mois par mois", &dlg);
    sous->setStyleSheet(QString("font-size:9pt; font-weight:bold; color:%1;").arg(gris));
    lay->addWidget(titre);
    lay->addWidget(sous);

    // ---- cartes de synthèse ----
    auto *cartes = new QHBoxLayout;
    cartes->setSpacing(14);
    auto carte = [&](const QString &titreCarte, const QString &valeur, const QString &detail, const QString &couleur) {
        auto *c = new QFrame(&dlg);
        c->setStyleSheet(QString("QFrame#kpi{background:#FFFDF9; border:1px solid #EADFD0; border-top:4px solid %1; border-radius:12px;}")
                             .arg(couleur));
        c->setObjectName("kpi");
        auto *v = new QVBoxLayout(c);
        v->setContentsMargins(16, 10, 16, 10);
        v->setSpacing(2);
        auto *t = new QLabel(titreCarte.toUpper(), c);
        t->setStyleSheet(QString("font-size:9pt; font-weight:bold; color:%1;").arg(gris));
        auto *val = new QLabel(valeur, c);
        val->setStyleSheet(QString("font-size:16pt; font-weight:bold; color:%1;").arg(couleur));
        auto *d = new QLabel(detail, c);
        d->setStyleSheet(QString("font-size:9pt; color:%1;").arg(gris));
        v->addWidget(t); v->addWidget(val); v->addWidget(d);
        cartes->addWidget(c, 1);
    };
    const double totDem = stDem.somme;
    carte("Service le plus demandé",
          stDem.totaux[stDem.meilleur] > 0 ? stDem.types[stDem.meilleur] : "—",
          QString("%1 service(s) · %2 % des demandes").arg(int(stDem.totaux[stDem.meilleur]))
              .arg(totDem > 0 ? qRound(stDem.totaux[stDem.meilleur] * 100 / totDem) : 0),
          bordeaux);
    carte("Service le plus rentable",
          stRen.totaux[stRen.meilleur] > 0 ? stRen.types[stRen.meilleur] : "—",
          QString("Bénéfice : %1").arg(dt(stRen.totaux[stRen.meilleur])),
          marine);
    carte("Bénéfice total de l'année", dt(stRen.somme),
          QString("%1 service(s) enregistré(s) en %2").arg(stRen.nbServices).arg(stRen.annee),
          "#C9A66B");
    lay->addLayout(cartes);

    // ---- bascule Demande / Rentabilité ----
    auto *bascule = new QHBoxLayout;
    bascule->setSpacing(8);
    auto *btnDem = new QPushButton("Demande", &dlg);
    auto *btnRen = new QPushButton("Rentabilité", &dlg);
    for (auto *b : {btnDem, btnRen}) {
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumHeight(34);
        b->setMinimumWidth(150);
    }
    btnDem->setStyleSheet(QString("QPushButton{background:white; color:%1; border:1px solid %1; border-radius:7px; font-weight:bold; padding:7px 16px;}"
                                  "QPushButton:hover{background:#EEF1F4;} QPushButton:checked{background:%1; color:white;}").arg(bordeaux));
    btnRen->setStyleSheet(QString("QPushButton{background:white; color:%1; border:1px solid %1; border-radius:7px; font-weight:bold; padding:7px 16px;}"
                                  "QPushButton:hover{background:#EEF1F4;} QPushButton:checked{background:%1; color:white;}").arg(marine));
    bascule->addWidget(btnDem);
    bascule->addWidget(btnRen);
    bascule->addStretch(1);
    lay->addLayout(bascule);

    // ---- graphique dans une carte blanche ----
    auto *cadre = new QFrame(&dlg);
    cadre->setStyleSheet("QFrame#cadreCourbes{background:#FFFDF9; border:1px solid #EADFD0; border-radius:14px;}");
    cadre->setObjectName("cadreCourbes");
    auto *cl = new QVBoxLayout(cadre);
    cl->setContentsMargins(12, 12, 12, 12);
    auto *titreGraph = new QLabel(cadre);
    titreGraph->setStyleSheet(QString("font-family:'Playfair Display'; font-size:14pt; font-weight:bold; color:%1;").arg(marine));
    auto *vue = new QChartView(new QChart, cadre);
    vue->setRenderHint(QPainter::Antialiasing);
    vue->setStyleSheet("background: transparent; border: none;");
    vue->setMinimumHeight(260);
    cl->addWidget(titreGraph);
    cl->addWidget(vue, 1);
    lay->addWidget(cadre, 1);

    auto afficher = [&](bool profit) {
        btnDem->setChecked(!profit);
        btnRen->setChecked(profit);
        const StatsAnnee &st = profit ? stRen : stDem;
        titreGraph->setText(profit ? QString("Bénéfice mensuel par service (DT) — %1").arg(st.annee)
                                   : QString("Nombre de services demandés par mois — %1").arg(st.annee));
        dessinerCourbes(vue->chart(), st, profit);
    };
    QObject::connect(btnDem, &QPushButton::clicked, &dlg, [&]() { afficher(false); });
    QObject::connect(btnRen, &QPushButton::clicked, &dlg, [&]() { afficher(true); });
    afficher(profitInitial);

    // ---- bas ----
    auto *bas = new QHBoxLayout;
    bas->addStretch(1);
    auto *btnFermer = new QPushButton("Fermer", &dlg);
    btnFermer->setCursor(Qt::PointingHandCursor);
    btnFermer->setStyleSheet(QString::fromUtf8(kBtnContour));
    QObject::connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);
    bas->addWidget(btnFermer);
    lay->addLayout(bas);

    dlg.exec();
}

} // namespace

// Dans la page Services : seulement deux gros boutons ; le clic ouvre la fenêtre des courbes.
void MainWindow::setupChart()
{
    ui->frameStats->setTitle(QString());      // le titre est la ligne « titre + filet » ci-dessous
    for (QWidget *w : {(QWidget *)ui->lblPlusDemande, (QWidget *)ui->lblServiceDemande,
                       (QWidget *)ui->barDemande, (QWidget *)ui->lblPlusRentable,
                       (QWidget *)ui->lblServiceRentable, (QWidget *)ui->barRentabilite})
        w->hide();

    auto *colonne = new QVBoxLayout(ui->frameStats);
    colonne->setContentsMargins(20, 16, 20, 16);
    colonne->setSpacing(10);
    colonne->addLayout(Charte::enteteCarte(new QLabel("Statistiques annuelles : demande et rentabilité")));
    auto *row = new QHBoxLayout;
    row->setSpacing(14);
    colonne->addLayout(row);

    auto makeBtn = [this, row](const QString &nom, const QString &couleur, bool profit) {
        auto *b = new QPushButton(ui->frameStats);
        b->setObjectName(nom);
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumHeight(64);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        b->setStyleSheet(QString(
            "QPushButton{background:#FFFDF9; color:%1; border:1px solid #EADFD0; border-left:6px solid %1;"
            "            border-radius:12px; font-size:10pt; font-weight:bold; text-align:left; padding:8px 18px;}"
            "QPushButton:hover{background:%1; color:white;}").arg(couleur));
        connect(b, &QPushButton::clicked, this, [this, profit]() {
            ouvrirFenetreStatistiques(this, m_services, profit);
        });
        row->addWidget(b, 1);
    };
    makeBtn("stat_btn_dem", "#8B1E2D", false);
    makeBtn("stat_btn_ren", "#1F3A4D", true);
}

// Met à jour le texte des deux boutons (service gagnant) quand les données changent
void MainWindow::updateChart()
{
    const StatsAnnee dem = calculerStats(m_services, false);
    const StatsAnnee ren = calculerStats(m_services, true);
    if (auto *b = ui->frameStats->findChild<QPushButton *>("stat_btn_dem"))
        b->setText("Service le plus demandé  ›  voir les courbes\n" + resumeBouton(dem, false));
    if (auto *b = ui->frameStats->findChild<QPushButton *>("stat_btn_ren"))
        b->setText("Service le plus rentable  ›  voir les courbes\n" + resumeBouton(ren, true));
}

// ---------- Assemblage des layouts ----------
void MainWindow::setupLayout()
{
    // colonne centrale : en-tête, tableau, statistiques
    auto *mid = new QWidget(ui->contenuServices);
    mid->setObjectName("colonneCentraleService");
    mid->setStyleSheet("QWidget#colonneCentraleService{background:transparent;}");
    auto *vm = new QVBoxLayout(mid);
    vm->setContentsMargins(14, 14, 14, 12);
    vm->setSpacing(12);

    // titre + sous-titre : carte crème, comme les autres modules
    const QString styleCarte = "QFrame#%1{background:#FFFDF9; border:1px solid #EADFD0; border-radius:14px;}";
    auto *carteTitre = new QFrame;
    carteTitre->setObjectName("carteTitreService");
    carteTitre->setStyleSheet(styleCarte.arg("carteTitreService"));
    auto *titres = new QVBoxLayout(carteTitre);
    titres->setContentsMargins(18, 8, 18, 8);
    titres->setSpacing(0);
    ui->lblTitle->setMinimumHeight(0);
    titres->addWidget(ui->lblTitle);
    titres->addWidget(lblSousTitre);
    // la carte du titre s'étend sur toute la largeur de la colonne (jusqu'à la fiche), sous-titre sur une ligne
    carteTitre->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *row1 = new QHBoxLayout;
    row1->addWidget(carteTitre, 1, Qt::AlignTop);
    vm->addLayout(row1);

    // barre d'outils : recherche + tri, puis les boutons d'action
    auto *carteBarre = new QFrame;
    carteBarre->setObjectName("carteBarreService");
    carteBarre->setStyleSheet(styleCarte.arg("carteBarreService"));
    auto *barre = new QVBoxLayout(carteBarre);
    barre->setContentsMargins(12, 10, 12, 10);
    barre->setSpacing(8);
    auto *row2 = new QHBoxLayout;
    row2->setSpacing(10);
    row2->addWidget(ui->txtRecherche, 3);
    row2->addWidget(ui->cmbTri, 2);
    barre->addLayout(row2);
    auto *row3 = new QHBoxLayout;
    row3->setSpacing(10);
    for (QPushButton *b : {ui->btnAjouter, ui->btnModifier, ui->btnSupprimer, ui->btnNotifications})
        row3->addWidget(b);
    row3->addStretch(1);
    row3->addWidget(btnExportPDF);
    barre->addLayout(row3);
    vm->addWidget(carteBarre);

    // bannière d'alerte + envoi des rappels
    ui->lblAlerte->setWordWrap(true);
    ui->lblAlerte->setMinimumWidth(0);
    auto *rowAlerte = new QHBoxLayout;
    rowAlerte->setSpacing(10);
    rowAlerte->addWidget(ui->lblAlerte, 1);
    rowAlerte->addWidget(btnRappels, 0, Qt::AlignVCenter);
    vm->addLayout(rowAlerte);

    // tableau : carte avec « titre + filet », prend toute la hauteur restante
    auto *carteTable = new QFrame;
    carteTable->setObjectName("carteTableService");
    carteTable->setStyleSheet(styleCarte.arg("carteTableService"));
    auto *ct = new QVBoxLayout(carteTable);
    ct->setContentsMargins(20, 16, 20, 12);
    ct->setSpacing(10);
    ct->addLayout(Charte::enteteCarte(new QLabel("Liste des services")));
    ui->tableServices->setMinimumHeight(130);
    ct->addWidget(ui->tableServices, 1);
    ct->addWidget(lblCount);
    vm->addWidget(carteTable, 1);

    // statistiques : hauteur naturelle, largeur partagée entre les 2 cartes
    ui->frameStats->setMinimumHeight(130);
    vm->addWidget(ui->frameStats, 0);

    // panneau de droite : la fiche reste en place (ni défilement, ni déplacement vers le haut ou le bas),
    // comme la fiche des autres modules : carte alignée avec la colonne centrale, mêmes marges (14 px)
    colDetails = new ColonneFixe(ui->contenuServices);
    colDetails->setObjectName("colonneDroiteService");
    colDetails->setStyleSheet("QWidget#colonneDroiteService{background:transparent;}");
    auto *vd = new QVBoxLayout(colDetails);
    vd->setContentsMargins(0, 14, 14, 12);
    vd->setSpacing(0);
    vd->addWidget(ui->frameDetails);

    // zone de contenu : horizontale en grand, verticale en très petit (cf. applyResponsive)
    m_content = new QBoxLayout(QBoxLayout::LeftToRight);
    m_content->setSpacing(0);
    m_content->addWidget(mid, 3);
    m_content->addWidget(colDetails, 1);

    auto *main = new QHBoxLayout(ui->contenuServices);
    main->setContentsMargins(0, 0, 0, 0);
    main->setSpacing(0);
    main->addWidget(ui->frameSidebar);
    main->addLayout(m_content, 1);

    // filet de sécurité : si la fenêtre est plus petite que le contenu minimal,
    // des barres de défilement apparaissent au lieu de déformer l'interface
    // (le contenu du module Services est maintenant la page PServices du stackedWidget principal)
    auto *scroll = new QScrollArea(ui->PServices);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setWidget(ui->contenuServices);
    auto *pageServices = new QVBoxLayout(ui->PServices);
    pageServices->setContentsMargins(0, 0, 0, 0);
    pageServices->addWidget(scroll);

    // ---- Image de fond de la page Services ----
    // QScrollArea::setWidget() active l'auto-remplissage du widget : on le désactive,
    // sinon la couleur unie recouvre l'image.
    scroll->setObjectName("scrollFondService");
    scroll->setStyleSheet("QScrollArea#scrollFondService{background:transparent; border:none;}");
    scroll->viewport()->setAutoFillBackground(false);
    scroll->viewport()->setObjectName("vpFondService");
    scroll->viewport()->setStyleSheet("QWidget#vpFondService{background:transparent;}");
    ui->contenuServices->setAutoFillBackground(false);
    // Le .ui donnait à contenuServices "background-color:#F5F1E8;" SANS sélecteur : cette règle
    // s'applique à tous les widgets de la page et cache l'image. On la remplace par des règles ciblées :
    // fond transparent, étiquettes transparentes, champs de saisie gardant leur crème d'origine.
    ui->contenuServices->setStyleSheet(
        "QWidget#contenuServices{background:transparent;}"
        "QLabel{background:transparent;}"
        // champs de saisie : même présentation que dans les autres modules
        "QDateEdit, QAbstractSpinBox{background:#FFFFFF; border:1px solid #CDBF9F; border-radius:7px;"
        "  padding:6px 10px; color:#1F3A4D; font-size:10pt;}"
        "QDateEdit:focus, QAbstractSpinBox:focus{border:1px solid #B39B6A;}"
        "QDateEdit::drop-down{subcontrol-origin:padding; subcontrol-position:center right; width:28px;"
        "  border:none; background:transparent;}"
        "QDateEdit::down-arrow{image:url(:/images/fleche_bas.png); width:12px; height:7px;}"
        "QAbstractSpinBox::up-button, QAbstractSpinBox::down-button{width:0; border:none;}"
        "QCheckBox{color:#1F3A4D;}");

    const QPixmap fond = chargerFondService();
    qDebug() << "Fond Services : image" << (fond.isNull() ? "INTROUVABLE (verifier le .qrc)" : "OK");
    if (!fond.isNull())
        new FondImage(ui->contenuServices, fond, 45, 3, 30);    // voile léger 45 / flou 3 / couleurs adoucies 30 %

    // ---- Style "vitrine" : cartes translucides + boutons en pilule, la photo reste visible autour ----
    // cartes crème (même présentation que les cartes du module Employés)
    ui->frameDetails->setAutoFillBackground(false);
    ui->frameDetails->setStyleSheet("QGroupBox#frameDetails{background:#FFFDF9; border:1px solid #EADFD0;"
                                    " border-radius:14px; margin-top:0; padding-top:0;}");
    ui->frameStats->setFont(QFont("Lato", 10));
    ui->frameStats->setStyleSheet("QGroupBox#frameStats{background:#FFFDF9; border:1px solid #EADFD0;"
                                  " border-radius:14px; margin-top:0; padding-top:0;}");

    applyResponsive();
}

// ---------- Adaptation selon la largeur de la fenêtre ----------
void MainWindow::resizeEvent(QResizeEvent *e)
{
    QMainWindow::resizeEvent(e);
    applyResponsive();
    // fenêtre peu haute : les statistiques annuelles cèdent la place pour que la fiche reste entière,
    // sans défilement de la page
    if (ui && ui->frameStats) ui->frameStats->setVisible(m_layoutState == 2 || height() >= 725);
}

void MainWindow::applyResponsive()
{
    if (!colDetails || !m_content) return;

    // 0 = large (plein écran), 1 = compact, 2 = très étroit (fiche sous le tableau)
    const int w = width();
    const int state = (w < 1150) ? 2 : (w < 1450) ? 1 : 0;
    if (state == m_layoutState) return;
    m_layoutState = state;

    // titre identique à celui des autres modules à toutes les largeurs : Playfair Display gras 20 pt, marine,
    // sous-titre toujours visible (la carte s'étend sur toute la largeur de la colonne)
    lblSousTitre->setVisible(true);
    ui->lblTitle->setStyleSheet("font-family:'Playfair Display'; font-size:20pt; font-weight:bold;"
                                " color:#1F3A4D; background:transparent; border:none;");
    const bool compact = (state >= 1);

    if (state == 2) {
        m_content->setDirection(QBoxLayout::TopToBottom);
        m_content->setStretch(0, 1);
        m_content->setStretch(1, 0);
        colDetails->setMinimumWidth(0);
        colDetails->setMaximumWidth(QWIDGETSIZE_MAX);
        colDetails->setMinimumHeight(ui->frameDetails->minimumSizeHint().height() + 26);
        ui->tableServices->setMinimumHeight(260);
    } else {
        m_content->setDirection(QBoxLayout::LeftToRight);
        m_content->setStretch(0, 3);
        m_content->setStretch(1, 1);
        colDetails->setMinimumHeight(0);
        colDetails->setMinimumWidth(compact ? 400 : 450);
        colDetails->setMaximumWidth(compact ? 470 : 580);
        ui->tableServices->setMinimumHeight(130);
    }
}

// ---------- Détection des conflits de dates ----------
// Un service "Terminé" libère l'article : il n'entre pas en conflit.
QVector<int> MainWindow::trouverConflits(const Service &s, int ignore) const
{
    QVector<int> res;
    if (s.article.trimmed().isEmpty() || !s.debut.isValid() || !s.fin.isValid()) return res;
    for (int i = 0; i < m_services.size(); ++i) {
        if (i == ignore) continue;
        const Service &o = m_services[i];
        if (o.article != s.article || o.statut == "Terminé") continue;
        if (s.debut <= o.fin && o.debut <= s.fin) res << i;
    }
    return res;
}

void MainWindow::verifierConflit()
{
    if (!lblConflit) return;
    if (m_current < 0 || m_current >= m_services.size()) { lblConflit->hide(); return; }

    Service tmp = m_services[m_current];
    tmp.article = ui->cmbArticle->currentText();
    tmp.debut   = ui->dateDebutEdit->date();
    tmp.fin     = ui->dateFin->date();

    const QVector<int> c = trouverConflits(tmp, m_current);
    if (c.isEmpty()) { lblConflit->hide(); return; }

    QStringList ids;
    QDate libre = tmp.debut;
    for (int i : c) { ids << refService(m_services[i]); libre = qMax(libre, m_services[i].fin.addDays(1)); }
    lblConflit->setText(QString("Conflit : article déjà engagé dans %1. Prochaine disponibilité : %2")
                            .arg(ids.join(", "), libre.toString("dd/MM/yyyy")));
    lblConflit->show();
}

// ---------- Planning intelligent : calendrier coloré + conflits ----------
static QColor statutColor(const QString &st)
{
    if (st == "En retard") return QColor("#8B1E2D");
    if (st == "En cours")  return QColor("#1F3A4D");
    if (st == "Terminé")   return QColor("#4F7857");
    return QColor("#8A8375");
}

// Calendrier qui dessine, sous chaque jour, un point coloré par service actif
// et encadre en rouge les jours où un même article est engagé deux fois.
class PlanningCalendar : public QCalendarWidget
{
public:
    using QCalendarWidget::QCalendarWidget;
    QHash<QDate, QVector<QColor>> points;
    QSet<QDate> conflits;

protected:
    void paintCell(QPainter *p, const QRect &r, QDate d) const override
    {
        QCalendarWidget::paintCell(p, r, d);
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        if (conflits.contains(d)) {
            p->setPen(QPen(QColor("#8B1E2D"), 2));
            p->setBrush(QColor(139, 30, 45, 40));
            p->drawRect(r.adjusted(1, 1, -2, -2));
        }
        const auto it = points.constFind(d);
        if (it != points.constEnd()) {
            p->setPen(Qt::NoPen);
            const int n = qMin(int(it->size()), 4);
            for (int i = 0; i < n; ++i) {
                p->setBrush(it->at(i));
                p->drawEllipse(QPoint(r.left() + 10 + i * 10, r.bottom() - 8), 4, 4);
            }
        }
        p->restore();
    }
};

void MainWindow::onPlanning()
{
    QDialog dlg(ui->PServices);   // garde la feuille de style de la page Services
    dlg.setWindowTitle("Planning intelligent des services");
    dlg.setStyleSheet("QDialog{background:#F5F1E8;}");
    dlg.resize(1000, 720);
    dlg.setMinimumSize(660, 560);

    auto *cal = new PlanningCalendar;
    cal->setLocale(QLocale(QLocale::French));
    cal->setFirstDayOfWeek(Qt::Monday);
    cal->setVerticalHeaderFormat(QCalendarWidget::NoVerticalHeader);
    cal->setGridVisible(true);
    cal->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    // couleurs de l'interface (beige / bleu marine / bordeaux) à la place du fond sombre
    cal->setStyleSheet(
        "QCalendarWidget{background:#FBF8F1;}"
        "QCalendarWidget QWidget#qt_calendar_navigationbar{background:#1F3A4D; min-height:38px;}"
        "QCalendarWidget QToolButton{color:white; background:transparent; border:none; border-radius:6px;"
        "                            font-size:15px; font-weight:bold; padding:4px 10px; icon-size:20px;}"
        "QCalendarWidget QToolButton:hover{background:#8B1E2D;}"
        "QCalendarWidget QToolButton::menu-indicator{image:none;}"
        "QCalendarWidget QMenu{background:#FBF8F1; color:#1F3A4D;}"
        "QCalendarWidget QMenu::item:selected{background:#8B1E2D; color:white;}"
        "QCalendarWidget QSpinBox{color:white; background:transparent; font-size:15px; font-weight:bold;"
        "                         selection-background-color:#8B1E2D; selection-color:white;}"
        "QCalendarWidget QAbstractItemView:enabled{background:#FBF8F1; color:#1F3A4D; font-size:14px;"
        "                         selection-background-color:#8B1E2D; selection-color:white;"
        "                         gridline-color:#EADFD0; outline:0;}"
        "QCalendarWidget QAbstractItemView:disabled{color:#BDB5A2;}");
    // flèches de navigation aux couleurs de la charte (les icônes vertes par défaut sont remplacées)
    for (const char *nom : {"qt_calendar_prevmonth", "qt_calendar_nextmonth"})
        if (auto *fl = cal->findChild<QToolButton *>(nom)) {
            fl->setIcon(QIcon());
            fl->setText(QString(nom).contains("prev") ? QString::fromUtf8("‹") : QString::fromUtf8("›"));
            fl->setStyleSheet("QToolButton{font-size:26px; font-weight:bold; padding:0 14px;}");
        }
    {
        QTextCharFormat entete;                         // lun. mar. mer. ...
        entete.setBackground(QColor("#EFE6D6"));
        entete.setForeground(QColor("#1F3A4D"));
        entete.setFontWeight(QFont::Bold);
        cal->setHeaderTextFormat(entete);
        QTextCharFormat semaine;                        // jours de semaine
        semaine.setForeground(QColor("#1F3A4D"));
        for (Qt::DayOfWeek j : {Qt::Monday, Qt::Tuesday, Qt::Wednesday, Qt::Thursday, Qt::Friday})
            cal->setWeekdayTextFormat(j, semaine);
        QTextCharFormat weekend;                        // samedi, dimanche
        weekend.setForeground(QColor("#8B1E2D"));
        cal->setWeekdayTextFormat(Qt::Saturday, weekend);
        cal->setWeekdayTextFormat(Qt::Sunday, weekend);
    }

    // 1) un point coloré par service actif, chaque jour
    for (const Service &sv : std::as_const(m_services)) {
        if (!sv.debut.isValid() || !sv.fin.isValid()) continue;
        int garde = 0;
        for (QDate d = sv.debut; d <= sv.fin && garde < 800; d = d.addDays(1), ++garde)
            cal->points[d].append(statutColor(sv.statut));
    }

    // 2) conflits : même article, deux services non terminés qui se chevauchent
    QStringList resumes;
    QDate premier;
    for (int i = 0; i < m_services.size(); ++i)
        for (int j = i + 1; j < m_services.size(); ++j) {
            const Service &a = m_services[i], &b = m_services[j];
            if (a.article.isEmpty() || a.article != b.article) continue;
            if (a.statut == "Terminé" || b.statut == "Terminé") continue;
            const QDate dbt = qMax(a.debut, b.debut), fin = qMin(a.fin, b.fin);
            if (dbt > fin) continue;
            int garde = 0;
            for (QDate d = dbt; d <= fin && garde < 800; d = d.addDays(1), ++garde)
                cal->conflits.insert(d);
            if (!premier.isValid() || dbt < premier) premier = dbt;
            resumes << QString("• %1 et %2 · %3 · libre le %4")
                           .arg(refService(a), refService(b), a.article,
                                qMax(a.fin, b.fin).addDays(1).toString("dd/MM/yyyy"));
        }

    // panneau de droite
    auto *banner = new QLabel;
    banner->setWordWrap(true);
    if (resumes.isEmpty()) {
        banner->setText("Aucun conflit : le planning est cohérent.");
        banner->setStyleSheet("background:#E1ECE4; color:#4F7857; border:1px solid #4F7857;"
                              "border-radius:10px; padding:8px 12px; font-weight:bold;");
    } else {
        QStringList vus = resumes.mid(0, 3);
        if (resumes.size() > 3) vus << QString("… et %1 autre(s)").arg(resumes.size() - 3);
        banner->setText(QString("%1 conflit(s) détecté(s)\n%2").arg(resumes.size()).arg(vus.join("\n")));
        banner->setStyleSheet("background:#FBEEEF; color:#8B1E2D; border:1px solid #8B1E2D;"
                              "border-radius:10px; padding:8px 12px; font-weight:bold;");
    }

    auto *legend = new QLabel(
        "<span style='color:#1F3A4D'>●</span> En cours &nbsp; "
        "<span style='color:#8B1E2D'>●</span> En retard &nbsp; "
        "<span style='color:#4F7857'>●</span> Terminé &nbsp; "
        "<span style='color:#8A8375'>●</span> En attente &nbsp; "
        "<span style='color:#8B1E2D'>▢</span> Conflit");
    legend->setWordWrap(true);

    auto *titreListe = new QLabel;
    titreListe->setStyleSheet("font-family:'Playfair Display'; font-size:12pt; font-weight:bold; color:#1F3A4D;");
    titreListe->setWordWrap(true);

    auto *liste = new QListWidget;
    auto *btnFermer = new QPushButton("Fermer");
    btnFermer->setMinimumHeight(32);
    btnFermer->setStyleSheet(QString::fromUtf8(kBtnContour));
    btnFermer->setCursor(Qt::PointingHandCursor);
    connect(btnFermer, &QPushButton::clicked, &dlg, &QDialog::accept);

    // liste des services du jour sélectionné
    auto refresh = [this, cal, liste, titreListe]() {
        const QDate d = cal->selectedDate();
        titreListe->setText("Services du " + QLocale(QLocale::French).toString(d, "dddd d MMMM yyyy"));
        liste->clear();
        for (int i = 0; i < m_services.size(); ++i) {
            const Service &sv = m_services[i];
            if (!sv.debut.isValid() || !sv.fin.isValid() || d < sv.debut || d > sv.fin) continue;
            bool conf = false;
            if (sv.statut != "Terminé" && !sv.article.isEmpty())
                for (int j = 0; j < m_services.size() && !conf; ++j) {
                    const Service &o = m_services[j];
                    conf = (j != i && o.article == sv.article && o.statut != "Terminé"
                            && o.debut <= d && d <= o.fin);
                }
            auto *it = new QListWidgetItem(QString("%1%2 · %3 · %4")
                                               .arg(conf ? "Conflit · " : "", refService(sv), sv.article, sv.statut));
            it->setForeground(conf ? QColor("#8B1E2D") : statutColor(sv.statut));
            it->setData(Qt::UserRole, i);
            liste->addItem(it);
        }
        if (liste->count() == 0) {
            auto *vide = new QListWidgetItem("Aucun service ce jour");
            vide->setFlags(Qt::NoItemFlags);
            liste->addItem(vide);
        }
    };
    connect(cal, &QCalendarWidget::selectionChanged, &dlg, refresh);

    // ---- charge des employés : une jauge par employé pour le jour sélectionné ----
    const QStringList employesPlanning = Service::listerEmployes();
    auto *titreCharge = new QLabel;
    titreCharge->setStyleSheet("font-family:'Playfair Display'; font-size:12pt; font-weight:bold; color:#1F3A4D;");
    titreCharge->setWordWrap(true);
    auto *resumeCharge = new QLabel;
    resumeCharge->setWordWrap(true);
    auto *boxCharge = new QWidget;
    auto *lc = new QVBoxLayout(boxCharge);
    lc->setContentsMargins(0, 0, 4, 0);
    lc->setSpacing(4);
    auto *scrollCharge = new QScrollArea;
    scrollCharge->setWidgetResizable(true);
    scrollCharge->setFrameShape(QFrame::NoFrame);
    scrollCharge->setMaximumHeight(150);
    scrollCharge->setWidget(boxCharge);
    scrollCharge->setStyleSheet("QScrollArea{background:transparent;}"
                                "QScrollArea > QWidget > QWidget{background:transparent;}");

    auto majCharge = [this, cal, titreCharge, resumeCharge, lc, employesPlanning]() {
        const QDate d = cal->selectedDate();
        titreCharge->setText("Charge des employés · " + QLocale(QLocale::French).toString(d, "d MMMM yyyy"));
        while (QLayoutItem *it = lc->takeAt(0)) {
            if (it->widget()) it->widget()->deleteLater();
            delete it;
        }
        const int cap = Service::CAPACITE_EMPLOYE;
        const QVector<ChargeEmploye> charges = Service::chargeParEmploye(m_services, d, employesPlanning);
        int surcharges = 0;
        for (const ChargeEmploye &c : charges) {
            const bool plein = c.actifs >= cap;
            if (plein) ++surcharges;
            const QString couleur = plein ? "#8B1E2D" : (c.actifs == cap - 1 ? "#C9A66B" : "#4F7857");

            auto *ligne = new QWidget;
            auto *hl = new QHBoxLayout(ligne);
            hl->setContentsMargins(0, 0, 0, 0);
            hl->setSpacing(8);
            auto *nom = new QLabel(c.nom);
            nom->setMinimumWidth(120);
            nom->setStyleSheet("color:#1F3A4D;");
            auto *barre = new QProgressBar;
            barre->setRange(0, cap);
            barre->setValue(qMin(c.actifs, cap));
            barre->setTextVisible(false);
            barre->setFixedHeight(14);
            barre->setStyleSheet(QString("QProgressBar{border:1px solid #EADFD0; border-radius:6px; background:#FBF8F1;}"
                                         "QProgressBar::chunk{background:%1; border-radius:5px;}").arg(couleur));
            QString txt = QString("%1/%2").arg(c.actifs).arg(cap);
            if (c.enRetard > 0) txt += QString(" · %1 en retard").arg(c.enRetard);
            auto *val = new QLabel(txt);
            val->setMinimumWidth(95);
            val->setStyleSheet(QString("color:%1; font-weight:bold;").arg(couleur));
            hl->addWidget(nom);
            hl->addWidget(barre, 1);
            hl->addWidget(val);
            lc->addWidget(ligne);
        }
        lc->addStretch();

        if (charges.isEmpty()) {
            resumeCharge->setText("Aucun employé enregistré.");
            resumeCharge->setStyleSheet("color:#8A8375;");
        } else if (surcharges > 0) {
            resumeCharge->setText(QString("%1 employé(s) à pleine charge ce jour · plus disponible : %2 (%3/%4)")
                                      .arg(surcharges).arg(charges.last().nom).arg(charges.last().actifs).arg(cap));
            resumeCharge->setStyleSheet("color:#8B1E2D; font-weight:bold;");
        } else {
            resumeCharge->setText(QString("Charge équilibrée · plus disponible : %1 (%2/%3)")
                                      .arg(charges.last().nom).arg(charges.last().actifs).arg(cap));
            resumeCharge->setStyleSheet("color:#4F7857; font-weight:bold;");
        }
    };
    connect(cal, &QCalendarWidget::selectionChanged, &dlg, majCharge);

    // double-clic : ouvrir le service dans le tableau principal
    connect(liste, &QListWidget::itemDoubleClicked, &dlg, [this, &dlg](QListWidgetItem *it) {
        if (!it->data(Qt::UserRole).isValid()) return;
        ui->tableServices->selectRow(it->data(Qt::UserRole).toInt());
        dlg.accept();
    });

    auto *root = new QHBoxLayout(&dlg);
    root->setContentsMargins(14, 14, 14, 14);
    root->setSpacing(14);
    root->addWidget(cal, 3);
    auto *side = new QVBoxLayout;
    side->setSpacing(8);
    side->addWidget(banner);
    side->addWidget(legend);
    side->addWidget(titreListe);
    side->addWidget(liste, 1);
    side->addWidget(titreCharge);
    side->addWidget(resumeCharge);
    side->addWidget(scrollCharge);
    side->addWidget(btnFermer);
    root->addLayout(side, 2);

    // on ouvre directement sur le premier conflit, sinon sur aujourd'hui
    cal->setSelectedDate(premier.isValid() ? premier : QDate::currentDate());
    refresh();
    majCharge();
    dlg.exec();
}

// ---------- Barre d'état ----------
void MainWindow::setupStatusBar()
{
    statusBar()->showMessage("Base Oracle : connectée   ·   Rôle : Responsable des services");
    auto *l = new QLabel(QLocale(QLocale::French).toString(QDate::currentDate(), "dddd d MMMM yyyy")
                         + "   ·   Atelier Vintage Couture");
    statusBar()->addPermanentWidget(l);
}

// ---------- Export PDF, reçu, rappels ----------
// Feuille de style commune (aperçu + PDF) : texte toujours foncé, jamais hérité du thème sombre
static const char *kStyleFacture =
    "body, p, td, th, div { color:#1F3A4D; font-family:'Lato', 'Segoe UI', Arial, sans-serif; font-size:10.5pt; }"
    "h1, h2, h3 { margin:0; }";

// Une facture (une par service). 'saut' = nouvelle page avant la facture.
static QString htmlFacture(const Service &s, bool saut)
{
    const auto esc = [](const QString &t) { return t.isEmpty() ? QString("—") : t.toHtmlEscaped(); };
    const double solde = s.tarif - s.acompte;
    const bool solde0 = solde <= 0.0001;
    const QString beige = "#F6EDE4", papier = "#FFFDF9", bordeaux = "#8B1E2D", marine = "#1F3A4D",
                  trait = "#EADFD0", gris = "#5F707D";

    QString h;
    if (saut) h += "<div style='page-break-before:always;'>&nbsp;</div>";

    // cadre beige autour de la facture
    h += QString("<table width='100%' cellspacing='0' cellpadding='16' bgcolor='%1'><tr><td>").arg(beige);

    // ---- bandeau d'en-tête ----
    h += QString("<table width='100%' cellspacing='0' cellpadding='14' bgcolor='%1'><tr>"
                 "<td valign='middle'><span style='color:white; font-size:18pt; font-weight:bold;'>Atelier Vintage Couture</span><br>"
                 "<span style='color:#DCCFB0; font-size:9pt; letter-spacing:2px;'>ÉLÉGANCE &amp; TRADITION</span></td>"
                 "<td align='right' valign='middle'><span style='color:white; font-size:20pt; font-weight:bold; letter-spacing:3px;'>FACTURE</span><br>"
                 "<span style='color:#DCCFB0;'>N° %2</span></td></tr></table>")
             .arg(bordeaux, esc(refService(s)));

    h += "<br>";

    // ---- informations : client / facture ----
    h += QString("<table width='100%' cellspacing='0' cellpadding='0'><tr>"
                 "<td width='49%' valign='top'>"
                 "<table width='100%' cellspacing='0' cellpadding='10' bgcolor='%1'><tr><td>"
                 "<span style='color:%2; font-size:8.5pt; font-weight:bold; letter-spacing:1px;'>FACTURÉ À</span><br>"
                 "<span style='font-size:13pt; font-weight:bold;'>%3</span></td></tr></table></td>"
                 "<td width='2%'></td>"
                 "<td width='49%' valign='top'>"
                 "<table width='100%' cellspacing='0' cellpadding='10' bgcolor='%1'><tr><td>"
                 "<span style='color:%2; font-size:8.5pt; font-weight:bold; letter-spacing:1px;'>DÉTAILS DE LA FACTURE</span><br>"
                 "Date d'émission : <b>%4</b><br>Statut du service : <b>%5</b><br>Employé assigné : <b>%6</b>"
                 "</td></tr></table></td></tr></table>")
             .arg(papier, bordeaux, esc(s.client), QDate::currentDate().toString("dd/MM/yyyy"),
                  esc(s.statut), esc(s.employe));

    h += "<br>";

    // ---- lignes de la facture ----
    h += QString("<table width='100%' cellspacing='0' cellpadding='9' bgcolor='%1'>"
                 "<tr bgcolor='%2'>"
                 "<th align='left'><span style='color:white;'>Désignation</span></th>"
                 "<th align='left'><span style='color:white;'>Période</span></th>"
                 "<th align='right'><span style='color:white;'>Montant</span></th></tr>")
             .arg(papier, marine);
    h += QString("<tr><td style='border-bottom:1px solid %1;'><b>Service « %2 »</b><br>"
                 "<span style='color:%3;'>Article : %4</span></td>"
                 "<td style='border-bottom:1px solid %1;'>du %5<br>au %6</td>"
                 "<td align='right' style='border-bottom:1px solid %1;'><b>%7</b></td></tr>")
             .arg(trait, esc(s.type), gris, esc(s.article),
                  s.debut.toString("dd/MM/yyyy"), s.fin.toString("dd/MM/yyyy"), dt(s.tarif));
    h += "</table>";

    h += "<br>";

    // ---- totaux (alignés à droite) ----
    h += QString("<table width='100%' cellspacing='0' cellpadding='0'><tr><td width='50%'></td><td width='50%'>"
                 "<table width='100%' cellspacing='0' cellpadding='8' bgcolor='%1'>"
                 "<tr><td>Total</td><td align='right'><b>%2</b></td></tr>"
                 "<tr><td>Acompte versé</td><td align='right'>− %3</td></tr>"
                 "<tr bgcolor='%4'><td><span style='color:white; font-weight:bold;'>SOLDE RESTANT</span></td>"
                 "<td align='right'><span style='color:white; font-weight:bold; font-size:12pt;'>%5</span></td></tr>"
                 "</table></td></tr></table>")
             .arg(papier, dt(s.tarif), dt(s.acompte), solde0 ? "#2E7D32" : bordeaux, dt(solde));

    h += "<br>";

    // ---- état du paiement + pied de page ----
    h += QString("<table width='100%' cellspacing='0' cellpadding='10' bgcolor='%1'><tr>"
                 "<td><b>État du paiement :</b> <span style='color:%2; font-weight:bold;'>%3</span></td>"
                 "<td align='right'><span style='color:%4;'>Merci de votre confiance.</span></td></tr></table>")
             .arg(papier, solde0 ? "#2E7D32" : bordeaux, solde0 ? "Soldé" : "Solde dû", gris);

    h += "</td></tr></table>";
    return h;
}

// Export PDF : affiche d'abord les factures (une par service) dans une fenêtre d'aperçu aux couleurs
// de l'interface ; le bouton "Enregistrer en PDF" crée ensuite le fichier.
void MainWindow::exportPdf()
{
    QVector<int> lignes;                     // services visibles dans le tableau (filtre de recherche respecté)
    for (int r = 0; r < ui->tableServices->rowCount() && r < m_services.size(); ++r)
        if (!ui->tableServices->isRowHidden(r))
            lignes << r;
    if (lignes.isEmpty()) {
        QMessageBox::information(this, "Export PDF", "Aucun service à exporter.");
        return;
    }

    QString html;
    for (int i = 0; i < lignes.size(); ++i)
        html += htmlFacture(m_services[lignes[i]], i > 0);

    // ---- fenêtre d'aperçu (fond beige comme l'interface) ----
    QDialog dlg(this);
    dlg.setWindowTitle("Aperçu — factures des services");
    dlg.setStyleSheet("QDialog{background:#F5F1E8;}");
    dlg.resize(860, 760);
    auto *lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(14, 14, 14, 14);
    lay->setSpacing(10);

    auto *vue = new QTextBrowser(&dlg);
    vue->setFrameShape(QFrame::NoFrame);
    vue->setStyleSheet("QTextBrowser{background:#F6EDE4; color:#1F3A4D; border:1px solid #DCCFB0; border-radius:8px;}");
    vue->document()->setDefaultStyleSheet(kStyleFacture);
    vue->setHtml(html);
    lay->addWidget(vue, 1);

    auto *bas = new QHBoxLayout;
    bas->addStretch(1);
    auto *btnSave  = new QPushButton("Enregistrer en PDF", &dlg);
    auto *btnClose = new QPushButton("Fermer", &dlg);
    btnSave->setCursor(Qt::PointingHandCursor);
    btnClose->setCursor(Qt::PointingHandCursor);
    btnSave->setStyleSheet(QString::fromUtf8(kBtnPlein));
    btnClose->setStyleSheet(QString::fromUtf8(kBtnContour));
    bas->addWidget(btnSave);
    bas->addWidget(btnClose);
    lay->addLayout(bas);

    connect(btnClose, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(btnSave, &QPushButton::clicked, &dlg, [&]() {
        const QString file = QFileDialog::getSaveFileName(&dlg, "Export PDF", "factures_services.pdf", "PDF (*.pdf)");
        if (file.isEmpty()) return;
        QPdfWriter w(file);
        w.setPageSize(QPageSize(QPageSize::A4));
        w.setPageOrientation(QPageLayout::Portrait);
        w.setPageMargins(QMarginsF(12, 12, 12, 12), QPageLayout::Millimeter);
        QTextDocument doc;
        doc.setDefaultStyleSheet(kStyleFacture);
        doc.setHtml(html);
        doc.print(&w);
        statusBar()->showMessage("PDF exporté : " + file, 4000);
        dlg.accept();
    });
    dlg.exec();
}

void MainWindow::genererRecu()
{
    if (m_current < 0) return;
    const Service &s = m_services[m_current];
    QString file = QFileDialog::getSaveFileName(this, "Reçu de service", "recu_" + s.reference + ".pdf", "PDF (*.pdf)");
    if (file.isEmpty()) return;

    QString html = QString("<h2>Atelier Vintage Couture</h2><h3>Reçu de service %1</h3>"
                           "<p>Article : %2<br>Client : %3<br>Type : %4<br>Fin prévue : %5</p>"
                           "<table border='1' cellspacing='0' cellpadding='6'>"
                           "<tr><td>Tarif</td><td>%6</td></tr>"
                           "<tr><td>Acompte versé</td><td>%7</td></tr>"
                           "<tr><td><b>Solde restant</b></td><td><b>%8</b></td></tr></table>")
                       .arg(refService(s), s.article, s.client.isEmpty() ? "—" : s.client, s.type,
                            s.fin.toString("dd/MM/yyyy"), dt(s.tarif), dt(s.acompte), dt(s.tarif - s.acompte));

    const PenaliteLocation pen = Service::calculerPenalite(s);
    if (pen.applicable) {
        html += QString("<p><b>Location : caution et pénalité</b></p>"
                        "<table border='1' cellspacing='0' cellpadding='6'>"
                        "<tr><td>Caution versée</td><td>%1</td></tr>"
                        "<tr><td>Retard</td><td>%2 jour(s) x %3</td></tr>"
                        "<tr><td>Pénalité de retard</td><td>%4</td></tr>"
                        "<tr><td>Retenue sur la caution</td><td>%5</td></tr>"
                        "<tr><td><b>Caution à rendre</b></td><td><b>%6</b></td></tr>")
                    .arg(dt(pen.caution)).arg(pen.joursRetard).arg(dt(pen.penaliteJour), dt(pen.penalite),
                                                                  dt(pen.retenue), dt(pen.cautionARendre));
        if (pen.resteAPayer > 0)
            html += QString("<tr><td><b>Reste à payer (pénalité > caution)</b></td><td><b>%1</b></td></tr>")
                        .arg(dt(pen.resteAPayer));
        html += "</table>";
        if (!pen.termine && pen.joursRetard > 0)
            html += "<p><i>Pénalité provisoire : elle augmente chaque jour jusqu'à la restitution.</i></p>";
    }

    QPdfWriter w(file);
    w.setPageSize(QPageSize(QPageSize::A5));
    QTextDocument doc;
    doc.setHtml(html);
    doc.print(&w);
    txtAlertes->append("Reçu généré pour " + refService(s));
}

void MainWindow::envoyerRappels()
{
    // services en retard ayant un client lie
    QVector<Service> aEnvoyer;
    for (const Service &s : std::as_const(m_services))
        if (s.statut == "En retard" && s.idClient > 0)
            aEnvoyer.append(s);
    if (aEnvoyer.isEmpty()) {
        QMessageBox::information(this, "Rappels", "Aucun service en retard avec un client à prévenir.");
        return;
    }

    SmtpConfig cfg = SmtpClient::charger();
    if (!cfg.complete()) {
        if (!SmtpClient::configurer(this)) return;
        cfg = SmtpClient::charger();
    }

    const ListeChoix clients = Service::listerClients();
    int envoyes = 0;
    QStringList echecs;
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    for (const Service &s : std::as_const(aEnvoyer)) {
        QString nom;
        for (const auto &c : clients) if (c.first == s.idClient) { nom = c.second; break; }
        const QString email = Service::emailClient(s.idClient);
        if (email.isEmpty()) { echecs << refService(s) + " : pas d'adresse e-mail"; continue; }

        QString sujet, corps, erreur;
        Service::composerMail(s, ModeleMail::Retard, nom, sujet, corps);
        if (SmtpClient::envoyer(cfg, email, sujet, corps, erreur)) {
            Service::noterMailPrepare(s.reference, ModeleMail::Retard);
            txtAlertes->append(QString("Rappel envoyé à %1 (%2) — %3 en retard.").arg(nom, email, refService(s)));
            ++envoyes;
        } else {
            echecs << refService(s) + " : " + erreur;
        }
    }
    QGuiApplication::restoreOverrideCursor();

    QString msg = QString("%1 rappel(s) envoyé(s) sur %2.").arg(envoyes).arg(aEnvoyer.size());
    if (!echecs.isEmpty()) msg += "\n\nÉchecs :\n" + echecs.join("\n");
    QMessageBox::information(this, "Rappels", msg);
}

// ---------- Ajouter / Modifier / Supprimer ----------
void MainWindow::onAjouter()
{
    Service s;               // id vide : l'ID Oracle est généré à l'enregistrement
    s.type    = "Location";
    s.employe = cmbEmploye->itemText(0);
    s.debut   = QDate::currentDate();
    s.fin     = QDate::currentDate().addDays(7);
    s.tarif = s.cout = s.acompte = 0;
    s.statut  = "En attente";

    m_services.append(s);
    int row = ui->tableServices->rowCount();
    ui->tableServices->setRowCount(row + 1);
    fillRow(row);
    ui->tableServices->selectRow(row);
    ui->tableServices->scrollToBottom();
    updateChart();
    updateCount();
    ui->cmbArticle->setFocus();
    statusBar()->showMessage("Nouveau service : remplissez la fiche puis cliquez sur Enregistrer", 6000);
}

void MainWindow::onModifier()
{
    if (m_current < 0) {
        QMessageBox::information(this, "Modifier", "Sélectionnez d'abord un service dans le tableau.");
        return;
    }
    ui->cmbArticle->setFocus();
    statusBar()->showMessage("Modifiez la fiche à droite puis cliquez sur Enregistrer", 5000);
}

void MainWindow::onSupprimer()
{
    if (m_current < 0) {
        QMessageBox::information(this, "Supprimer", "Sélectionnez d'abord un service dans le tableau.");
        return;
    }
    // Un service encore rattaché à des employés ou des articles ne peut pas être supprimé (Oracle l'interdit)
    {
        const QString idSvc = m_services[m_current].id;
        int nbEmp = 0, nbArt = 0;
        if (!idSvc.isEmpty() && Service::liensBloquants(idSvc, nbEmp, nbArt) && (nbEmp > 0 || nbArt > 0)) {
            QStringList liens;
            if (nbEmp > 0) liens << QString("%1 employé(s)").arg(nbEmp);
            if (nbArt > 0) liens << QString("%1 article(s)").arg(nbArt);
            QMessageBox::warning(this, "Suppression impossible",
                                 QString("Le service %1 est encore rattaché à %2.\n\n"
                                         "Détachez-les d'abord (modules Employés / Articles), "
                                         "puis supprimez le service.")
                                     .arg(m_services[m_current].reference, liens.join(" et ")));
            return;
        }
    }
    if (QMessageBox::question(this, "Supprimer", "Supprimer ce service ?") != QMessageBox::Yes)
        return;

    // Base d'abord (un service jamais enregistré n'a pas d'ID : rien à supprimer dans Oracle)
    const QString id = m_services[m_current].id;
    if (!id.isEmpty()) {
        Service svc;
        if (!svc.supprimer(id)) {
            QMessageBox::critical(this, "Oracle",
                                  "Échec de la suppression dans la base.\nDes articles ou des employés sont peut-être encore liés à ce service.\nVoir la console pour le détail.");
            return;
        }
    }

    int row = m_current;
    {
        QSignalBlocker blocker(ui->tableServices);
        m_services.remove(row);
        ui->tableServices->removeRow(row);
    }
    m_current = -1;
    if (!m_services.isEmpty())
        ui->tableServices->selectRow(qMin(row, int(m_services.size()) - 1));

    updateChart();
    updateBanner();
    updateCount();
    statusBar()->showMessage("Service supprimé", 4000);
}
// === FIN MODULE SERVICE ===


// ====================================================================================
// === MODULE EMPLOYE ===
// ====================================================================================
// Note : plus aucune requete SQL ni acces direct a la base dans cette classe (Vue) --
// tout est delegue aux classes Modele Employe / PosteTravail, cf. consigne de l'atelier
// CRUD du tuteur ("Aucune requete SQL... en dehors de la classe C++").

void MainWindow::initialiserModuleEmploye()
{
    QPixmap pixmap(":/images/logo.png");
    ui->labelLogoEmpl->setPixmap(pixmap.scaled(
        ui->labelLogoEmpl->size(),
        Qt::KeepAspectRatio,
        Qt::SmoothTransformation
        ));
    connect(ui->btnAjouterEmploye, &QPushButton::clicked, this, &MainWindow::onAjouterEmployeClicked);
    connect(ui->btnModifierEmploye, &QPushButton::clicked, this, &MainWindow::onModifierEmployeClicked);
    connect(ui->btnSupprimerEmploye, &QPushButton::clicked, this, &MainWindow::onSupprimerEmployeClicked);
    connect(ui->btnEnregistrerEmploye, &QPushButton::clicked, this, &MainWindow::onEnregistrerEmployeClicked);
    connect(ui->btnAnnulerEmploye, &QPushButton::clicked, this, &MainWindow::onAnnulerEmployeClicked);
    connect(ui->tableEmployes, &QTableWidget::cellClicked, this, &MainWindow::onLigneEmployeSelectionnee);
    connect(ui->champRecherche, &QLineEdit::textChanged, this, &MainWindow::onRechercheEmployeChanged);
    connect(ui->btnDeconnexionEmpl, &QPushButton::clicked, this, &MainWindow::deconnexionDemandee);

    ui->champMotDePasse->setEchoMode(QLineEdit::Password);

    // 7e colonne : presence (Present / Absent), mise a jour a chaque passage de badge. Creee avant
    // le premier chargement, sinon actualiserTableauEmployes() ecrirait hors du tableau.
    ui->tableEmployes->setColumnCount(7);
    ui->tableEmployes->setHorizontalHeaderItem(6, new QTableWidgetItem("Présence"));

    viderFormulaireEmploye();
    chargerEmployesDepuisBase(); // charge les employes existants depuis Oracle (construit aussi le graphique)

    // Plan de l'atelier : un seul tableau de bord, en lecture seule pour le gerant, avec
    // "Prendre / Liberer mon poste" pour les autres employes.
    m_planPostesGerant = new PlanPostes(false);
    m_planPostesGerant->setDefilementInterne(false); // la page Gerant defile deja en entier
    m_planPostesEmploye = new PlanPostes(true);
    m_planPostesEmploye->setDefilementInterne(false); // pas de defilement : le plan prend la hauteur de ses cartes
    connect(m_planPostesEmploye, &PlanPostes::changerPosteDemande, this, &MainWindow::changerMonPosteTravail);
    adapterMiseEnPageEmploye();
    configurerFormulaireEmploye();
    connect(ui->btnExporterDocument, &QPushButton::clicked, this, &MainWindow::onExporterDocumentRHClicked);

    chargerPostesTravailDepuisBase();
    remplirComboPostesTravail();
    construirePlanDisponibilitePostes();

    // Plusieurs instances de l'application (un employe par poste) partagent la meme base :
    // le plan se met a jour tout seul toutes les 15 s, en plus du rafraichissement fait
    // juste apres chaque ajout/modification/suppression locale. Parente a "this" : le timer
    // est detruit avec la fenetre.
    m_timerPostes = new QTimer(this);
    m_timerPostes->setInterval(15000);
    connect(m_timerPostes, &QTimer::timeout, this, &MainWindow::rafraichirPostesTravail);
    m_timerPostes->start();

    ui->tableEmployes->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    // Statut et Presence ne contiennent qu'un mot : elles gardent leur largeur, les autres colonnes
    // se partagent le reste (sinon "Telephone" est coupe quand la fenetre est etroite).
    ui->tableEmployes->horizontalHeader()->setSectionResizeMode(5, QHeaderView::ResizeToContents);
    ui->tableEmployes->horizontalHeader()->setSectionResizeMode(6, QHeaderView::ResizeToContents);

    appliquerRestrictionsSelonPosteEmploye();
}

void MainWindow::appliquerRestrictionsSelonPosteEmploye()
{
    // 2 pages dans "SMEmpl" :
    //  - index 0 ("pageGestionEmpl") : gestion complete des employes -> reservee au Gerant
    //  - index 1 ("pageEspaceEmpl") : espace personnel generique (Couturier, Vendeur, Styliste)
    const QString poste = m_employeConnecte.poste();

    const bool estGerant = poste.compare("Gérant", Qt::CaseInsensitive) == 0
                            || poste.compare("Gerant", Qt::CaseInsensitive) == 0;

    // Affiche dans la barre laterale, pour tout le monde (remplace le "Mouna Ayari" fige du .ui)
    ui->labelUtilisateurEmpl->setText(m_employeConnecte.prenom() + " " + m_employeConnecte.nom());
    if (m_lblRoleEmpl)
        m_lblRoleEmpl->setText(poste);

    if (estGerant) {
        ui->SMEmpl->setCurrentIndex(0);
        ui->labelTitreEmpl->setText("Gestion des employés");
        if (auto *sous = ui->PEmpl->findChild<QLabel *>("sousTitreEmpl"))
            sous->setText("Personnel de l'atelier, présence, postes de travail et statistiques");
        return;
    }

    // Couturier / Vendeur / Styliste : espace personnel generique.
    // Seul le Gerant peut aller vers les autres modules : on masque ces boutons du menu lateral.
    ui->navArticlesEmpl->hide();
    ui->navServicesEmpl->hide();
    ui->navClientsEmpl->hide();
    ui->navEvenementsEmpl->hide();
    ui->navMatieresEmpl->hide();
    ui->SMEmpl->setCurrentIndex(1);
    ui->labelTitreEmpl->setText("Mon espace — " + poste);
    if (auto *sous = ui->PEmpl->findChild<QLabel *>("sousTitreEmpl"))
        sous->setText("Votre profil, vos documents RH et vos statistiques");

    // "Mon profil" : affichage en lecture seule des infos de l'employe connecte. On
    // s'assure que son poste exact est bien dans la liste du combo avant de le
    // selectionner (la liste pre-remplie dans le .ui peut differer legerement,
    // ex. anciennes donnees "Couturier").
    ui->lineProfilNomEmpl->setText(m_employeConnecte.prenom() + " " + m_employeConnecte.nom());
    ui->lineProfilNomEmpl->setReadOnly(true);
    if (ui->comboProfilPosteEmpl->findText(poste) < 0)
        ui->comboProfilPosteEmpl->addItem(poste);
    ui->comboProfilPosteEmpl->setCurrentText(poste);
    ui->comboProfilPosteEmpl->setEnabled(false);
    ui->lineProfilEmailEmpl->setText(m_employeConnecte.email());
    ui->lineProfilEmailEmpl->setToolTip(m_employeConnecte.email());
    ui->lineProfilEmailEmpl->setReadOnly(true);
    ui->lineProfilTelEmpl->setText(m_employeConnecte.telephone());
    ui->lineProfilTelEmpl->setReadOnly(true);

    // Mes documents RH : conge par defaut du lendemain a +4 jours.
    ui->dateDebutConge->setMinimumDate(QDate::currentDate());
    ui->dateDebutConge->setDate(QDate::currentDate().addDays(1));
    ui->dateFinConge->setMinimumDate(QDate::currentDate());
    ui->dateFinConge->setDate(QDate::currentDate().addDays(5));

    construireRadarStatistiques();
}

void MainWindow::construireGraphiqueStatistiquesEmploye()
{
    // Repartition des employes par poste (role), calculee sur la liste chargee depuis la
    // table EMPLOYE : une part par poste autorise, dans l'ordre des postes de la base.
    if (!m_repartition)
        return;   // la page n'est pas encore construite (constructeur) : adapterMiseEnPageEmploye() le rappelle

    QMap<QString, int> nombreParPoste;
    for (const Employe &e : m_employes)
        nombreParPoste[e.poste()]++;

    QList<QPair<QString, int>> parts;
    for (const QString &poste : Employe::postes())
        parts.append({poste, nombreParPoste.take(poste)});
    for (auto it = nombreParPoste.constBegin(); it != nombreParPoste.constEnd(); ++it)   // ancienne valeur hors liste
        parts.append({it.key().isEmpty() ? QString("Non renseigné") : it.key(), it.value()});
    m_repartition->setDonnees(parts);
}

void MainWindow::chargerEmployesDepuisBase()
{
    QString erreur;
    m_employes = Employe::chargerTous(&erreur);
    if (!erreur.isEmpty()) {
        QMessageBox::warning(this, "Chargement",
                              "Impossible de charger les employés : " + erreur);
    }

    actualiserTableauEmployes();
    construireGraphiqueStatistiquesEmploye();
}

void MainWindow::actualiserTableauEmployes()
{
    ui->tableEmployes->setRowCount(0);
    for (const Employe &e : m_employes) {
        int row = ui->tableEmployes->rowCount();
        ui->tableEmployes->insertRow(row);
        ui->tableEmployes->setItem(row, 0, new QTableWidgetItem(e.nom()));
        ui->tableEmployes->setItem(row, 1, new QTableWidgetItem(e.prenom()));
        ui->tableEmployes->setItem(row, 2, new QTableWidgetItem(e.poste()));
        ui->tableEmployes->setItem(row, 3, new QTableWidgetItem(e.email()));
        ui->tableEmployes->setItem(row, 4, new QTableWidgetItem(e.telephone()));
        ui->tableEmployes->setItem(row, 5, new QTableWidgetItem(e.statut()));

        // presence : vide tant que la base n'a pas les colonnes de badge
        auto *presence = new QTableWidgetItem(e.presence() == "Present" ? "Présent"
                                              : e.presence() == "Absent" ? "Absent" : QString());
        presence->setForeground(e.presence() == "Present" ? QColor("#2E7D32") : QColor("#5F707D"));
        if (e.dernierPointage().isValid())
            presence->setToolTip("Dernier pointage : " + e.dernierPointage().toString("dd/MM/yyyy HH:mm"));
        ui->tableEmployes->setItem(row, 6, presence);
    }
}

void MainWindow::viderFormulaireEmploye()
{
    ui->champNom->clear();
    ui->champPrenom->clear();
    ui->comboPoste->setCurrentIndex(-1);   // "Choisir..." : rien n'est choisi au depart
    ui->comboStatut->setCurrentIndex(-1);
    ui->comboPosteTravail->setCurrentIndex(0); // "Aucun"
    if (m_comboServiceEmploye)
        m_comboServiceEmploye->setCurrentIndex(-1);
    ui->champEmail->clear();
    ui->champTelephone->clear();
    ui->champMotDePasse->clear();
    m_ligneEmployeSelectionnee = -1;
    m_modeModificationEmploye = false;
    ui->tableEmployes->clearSelection();

    // formulaire vierge : pas de message d'erreur affiche, mais Enregistrer reste desactive
    // tant que les champs obligatoires ne sont pas remplis
    if (m_validationEmploye) {
        m_validationEmploye->effacerMessages();
        m_validationEmploye->evaluer();
    }
}

void MainWindow::chargerFormulaireDepuisEmploye(const Employe &e)
{
    ui->champNom->setText(e.nom());
    ui->champPrenom->setText(e.prenom());
    ui->comboPoste->setCurrentIndex(ui->comboPoste->findData(e.poste()));     // -1 si valeur inconnue
    ui->comboStatut->setCurrentIndex(ui->comboStatut->findData(e.statut()));
    const int indexPoste = ui->comboPosteTravail->findData(e.posteTravail());
    ui->comboPosteTravail->setCurrentIndex(indexPoste >= 0 ? indexPoste : 0);
    m_comboServiceEmploye->setCurrentIndex(m_comboServiceEmploye->findData(QString::number(e.idService())));
    ui->champEmail->setText(e.email());
    ui->champTelephone->setText(e.telephone());
    ui->champMotDePasse->clear(); // on ne réaffiche jamais un mot de passe existant
}

void MainWindow::onLigneEmployeSelectionnee(int row, int /*column*/)
{
    m_ligneEmployeSelectionnee = row;
}

void MainWindow::onAjouterEmployeClicked()
{
    viderFormulaireEmploye();
    ui->champNom->setFocus();
}

void MainWindow::onModifierEmployeClicked()
{
    if (m_ligneEmployeSelectionnee < 0 || m_ligneEmployeSelectionnee >= m_employes.size()) {
        QMessageBox::warning(this, "Modifier", "Sélectionne d'abord un employé dans le tableau.");
        return;
    }
    chargerFormulaireDepuisEmploye(m_employes.at(m_ligneEmployeSelectionnee));
    m_modeModificationEmploye = true;   // le mot de passe devient facultatif (vide = on garde l'ancien)
    m_validationEmploye->revalider();   // signale tout de suite une ancienne donnee devenue invalide
}

void MainWindow::onSupprimerEmployeClicked()
{
    if (m_ligneEmployeSelectionnee < 0 || m_ligneEmployeSelectionnee >= m_employes.size()) {
        QMessageBox::warning(this, "Supprimer", "Sélectionne d'abord un employé dans le tableau.");
        return;
    }

    Employe e = m_employes.at(m_ligneEmployeSelectionnee);
    auto reponse = QMessageBox::question(this, "Confirmer",
                                         "Supprimer l'employé « " + e.prenom() + " " + e.nom() + " » ?");
    if (reponse != QMessageBox::Yes)
        return;

    QString erreur;
    if (!e.supprimer(&erreur)) {
        QMessageBox::warning(this, "Supprimer", "Échec de la suppression : " + erreur);
        return;
    }

    chargerEmployesDepuisBase();
    rafraichirPostesTravail(); // un employe supprime libere son poste
    viderFormulaireEmploye();
}

void MainWindow::onEnregistrerEmployeClicked()
{
    // Normalement le bouton est desactive tant que la fiche est invalide ; on revalide quand
    // meme (touche Entree, etat change entre-temps) et on place le curseur sur le premier
    // champ en erreur.
    if (!m_validationEmploye->revalider()) {
        if (QWidget *fautif = m_validationEmploye->premierEnErreur())
            fautif->setFocus();
        return;
    }

    const QString nom = ui->champNom->text().trimmed();
    const QString prenom = ui->champPrenom->text().trimmed();
    const QString poste = ui->comboPoste->currentData().toString();
    const QString statut = ui->comboStatut->currentData().toString();
    const QString email = ui->champEmail->text().trimmed();
    const QString telephone = ui->champTelephone->text().trimmed();
    const QString motDePasse = ui->champMotDePasse->text(); // en clair : Employe se charge du hachage
    const QString posteTravail = ui->comboPosteTravail->currentData().toString(); // "" = "Aucun"
    const int idService = m_comboServiceEmploye->currentData().toString().toInt();       // 0 = rien de choisi

    QString erreur;
    QString champ;   // champ concerne par l'erreur, quand le Modele le sait
    bool succes;

    if (m_modeModificationEmploye && m_ligneEmployeSelectionnee >= 0 && m_ligneEmployeSelectionnee < m_employes.size()) {
        // --- MODIFICATION d'un employe existant (UPDATE) ---
        int id = m_employes.at(m_ligneEmployeSelectionnee).id();
        Employe e(id, nom, prenom, poste, email, telephone, statut, motDePasse, posteTravail, idService);
        succes = e.modifier(&erreur, &champ);
    } else {
        // --- AJOUT d'un nouvel employe (INSERT), l'ID vient de la sequence Oracle ---
        Employe e(-1, nom, prenom, poste, email, telephone, statut, motDePasse, posteTravail, idService);
        succes = e.ajouter(&erreur, &champ);
    }

    if (!succes) {
        afficherErreurModeleEmploye(champ, erreur);
        return;
    }

    chargerEmployesDepuisBase(); // on recharge tout depuis Oracle pour rester synchronise
    rafraichirPostesTravail();   // l'affectation a pu changer le plan
    viderFormulaireEmploye();
}

void MainWindow::afficherErreurModeleEmploye(const QString &champ, const QString &message)
{
    // Le Modele renvoie un message lisible (jamais d'erreur Oracle brute) et, s'il le sait, le
    // champ concerne : on l'affiche sous ce champ plutot que dans une fenetre.
    QWidget *cible = nullptr;
    if (champ == "nom")               cible = ui->champNom;
    else if (champ == "prenom")       cible = ui->champPrenom;
    else if (champ == "poste")        cible = ui->comboPoste;
    else if (champ == "statut")       cible = ui->comboStatut;
    else if (champ == "email")        cible = ui->champEmail;
    else if (champ == "telephone")    cible = ui->champTelephone;
    else if (champ == "posteTravail") cible = ui->comboPosteTravail;
    else if (champ == "service")      cible = m_comboServiceEmploye;
    else if (champ == "motDePasse")   cible = ui->champMotDePasse;

    if (cible) {
        m_validationEmploye->afficherErreur(cible, message);
        cible->setFocus();
    } else {
        QMessageBox::warning(this, "Enregistrer", message);
    }
}

void MainWindow::configurerFormulaireEmploye()
{
    // Longueurs alignees sur les colonnes de la table EMPLOYE
    ui->champNom->setMaxLength(100);
    ui->champPrenom->setMaxLength(100);
    ui->champEmail->setMaxLength(100);
    ui->champTelephone->setMaxLength(8);
    ui->champMotDePasse->setMaxLength(100);

    // Listes : valeurs exactement egales aux contraintes CHECK de la base ; rien n'est
    // choisi au depart ("Choisir...").
    ui->comboPoste->clear();
    for (const QString &poste : Employe::postes())
        ui->comboPoste->addItem(poste, poste);
    ui->comboStatut->clear();
    ui->comboStatut->addItem("Actif", "Actif");
    ui->comboStatut->addItem("Inactif", "Inactif");
    ui->comboStatut->addItem("Congé", "Conge");   // affiche avec accent, enregistre sans (comme le CHECK)
    ui->comboPoste->setPlaceholderText("Choisir...");
    ui->comboStatut->setPlaceholderText("Choisir...");

    m_validationEmploye = new ValidationFormulaire(this);

    // Les regles vivent dans le Modele (Employe::...Valide) : la Vue les branche seulement.
    m_validationEmploye->attacherChamp(ui->champNom, [](const QString &v, QString *e) { return Employe::nomValide(v, e); });
    m_validationEmploye->attacherChamp(ui->champPrenom, [](const QString &v, QString *e) { return Employe::prenomValide(v, e); });

    // chaque liste a sa propre cellule : son message se place juste sous elle
    QLabel *erreurPoste = ValidationFormulaire::creerEtiquette(ui->groupFiche);
    QLabel *erreurStatut = ValidationFormulaire::creerEtiquette(ui->groupFiche);
    ValidationFormulaire::placerSous(ui->comboPoste, erreurPoste);
    ValidationFormulaire::placerSous(ui->comboStatut, erreurStatut);
    m_validationEmploye->attacherCombo(ui->comboPoste, [](const QString &v, QString *e) { return Employe::posteValide(v, e); }, erreurPoste);
    m_validationEmploye->attacherCombo(ui->comboStatut, [](const QString &v, QString *e) { return Employe::statutValide(v, e); }, erreurStatut);

    m_validationEmploye->attacherChamp(ui->champEmail, [](const QString &v, QString *e) { return Employe::emailValide(v, e); });
    m_validationEmploye->attacherChamp(ui->champTelephone, [](const QString &v, QString *e) { return Employe::telephoneValide(v, e); });

    QLabel *erreurService = ValidationFormulaire::creerEtiquette(ui->groupFiche);
    ValidationFormulaire::placerSous(m_comboServiceEmploye, erreurService);
    m_comboServiceEmploye->setPlaceholderText("Choisir...");
    remplirComboServicesEmploye();
    m_validationEmploye->attacherCombo(m_comboServiceEmploye, [](const QString &v, QString *e) { return Employe::serviceValide(v, e); }, erreurService);

    QLabel *erreurPosteTravail = ValidationFormulaire::creerEtiquette(ui->groupFiche);
    ValidationFormulaire::placerSous(ui->comboPosteTravail, erreurPosteTravail);
    m_validationEmploye->attacherCombo(ui->comboPosteTravail, [](const QString &v, QString *e) { return Employe::posteTravailValide(v, e); }, erreurPosteTravail);

    // en modification, un mot de passe vide est accepte (on garde l'ancien)
    m_validationEmploye->attacherChamp(ui->champMotDePasse, [this](const QString &v, QString *e) {
        return Employe::motDePasseValide(v, e, !m_modeModificationEmploye);
    });

    // Enregistrer n'est actif que lorsque tous les champs sont valides
    connect(m_validationEmploye, &ValidationFormulaire::etatChange, ui->btnEnregistrerEmploye, &QPushButton::setEnabled);
    viderFormulaireEmploye();
}

void MainWindow::onAnnulerEmployeClicked()
{
    viderFormulaireEmploye();
}

void MainWindow::onRechercheEmployeChanged(const QString &texte)
{
    QString type = ui->comboTriEmploye->currentText(); // "Nom" ou "Poste"
    int colonne = (type == "Poste") ? 2 : 0;
    for (int row = 0; row < ui->tableEmployes->rowCount(); ++row) {
        auto *item = ui->tableEmployes->item(row, colonne);
        bool correspond = texte.isEmpty() || (item && item->text().contains(texte, Qt::CaseInsensitive));
        ui->tableEmployes->setRowHidden(row, !correspond);
    }
}

// --- Plan de disponibilite des postes de travail ---------------------------------
//
// Nouvelle fonctionnalite : chaque poste de travail (table POSTE_TRAVAIL) est libre
// ou occupe selon qu'un employe a ce moment-la son EMPLOYE.POSTE_TRAVAIL egal a ce poste
// dessus (contrainte UNIQUE cote base : un poste ne peut avoir qu'un seul occupant a
// la fois). Reutilise l'emplacement et le groupBox de l'ancienne "File d'attente
// intelligente" (retiree sur demande de la prof, jugee trop basique).

void MainWindow::chargerPostesTravailDepuisBase()
{
    // Les 6 postes sont une liste fixe (PosteTravail::tous()) ; seule la table EMPLOYE dit
    // qui occupe quoi : un poste absent de ce resultat est libre.
    QString erreur;
    m_occupants = Employe::occupantsParPoste(&erreur);
    if (!erreur.isEmpty() && !m_erreurPostesSignalee) {
        m_erreurPostesSignalee = true; // le timer rappelle cette methode : un seul avertissement
        QMessageBox::warning(this, "Postes de travail",
                              "Impossible de lire les postes de travail : " + erreur);
    }

    // Le poste de l'employe connecte a pu etre change ailleurs (par le gerant, ou depuis
    // une autre instance de l'application) : on le relit pour que les boutons "Prendre /
    // Liberer mon poste" restent justes.
    QString monPoste;
    for (auto it = m_occupants.constBegin(); it != m_occupants.constEnd(); ++it) {
        if (it.value().id() == m_employeConnecte.id()) {
            monPoste = it.key();
            break;
        }
    }
    m_employeConnecte.setPosteTravail(monPoste);
}

void MainWindow::remplirComboServicesEmploye()
{
    // La liste vient de la table SERVICE, via le Modele : "ID - TYPE_SERVICE" s'affiche, l'ID est memorise.
    const QString selection = m_comboServiceEmploye->currentData().toString();
    QString erreur;
    QSqlQueryModel *services = Employe::listerServices(&erreur);
    m_comboServiceEmploye->clear();
    for (int i = 0; i < services->rowCount(); ++i)
    {
        const QString id = services->data(services->index(i, 0)).toString();
        const QString type = services->data(services->index(i, 1)).toString();
        m_comboServiceEmploye->addItem(id + " - " + type, id);   // affiche "1 - Nettoyage", memorise l'ID
    }
    delete services;
    m_comboServiceEmploye->setCurrentIndex(m_comboServiceEmploye->findData(selection));   // -1 = "Choisir..."
    if (!erreur.isEmpty())
        QMessageBox::warning(this, "Services", "Impossible de lire les services : " + erreur);
}

void MainWindow::remplirComboPostesTravail()
{
    // Conserve la selection en cours (le plan se rafraichit pendant qu'on edite le formulaire).
    const QString selection = ui->comboPosteTravail->currentData().toString();

    ui->comboPosteTravail->clear();
    ui->comboPosteTravail->addItem("Aucun", QString());
    for (const QString &poste : PosteTravail::tous()) {
        const bool occupe = m_occupants.contains(poste);
        const Employe occupant = m_occupants.value(poste);
        ui->comboPosteTravail->addItem(
            PosteTravail::libelle(poste)
                + (occupe ? " (occupé : " + occupant.prenom() + " " + occupant.nom() + ")" : QString()),
            poste);
    }

    const int index = ui->comboPosteTravail->findData(selection);
    ui->comboPosteTravail->setCurrentIndex(index >= 0 ? index : 0);
    // le champ garde la meme largeur que les autres ; la liste deroulante, elle, s'elargit pour montrer le libelle en entier
    ui->comboPosteTravail->view()->setMinimumWidth(ui->comboPosteTravail->view()->sizeHintForColumn(0) + 36);
}

void MainWindow::rafraichirPostesTravail()
{
    chargerPostesTravailDepuisBase();
    remplirComboPostesTravail();
    construirePlanDisponibilitePostes();
}

void MainWindow::construirePlanDisponibilitePostes()
{
    // Les deux tableaux de bord (gerant / employe) recoivent les memes donnees ; PlanPostes
    // ne reconstruit ses cartes que si quelque chose a change.
    m_planPostesGerant->setDonnees(PosteTravail::tous(), m_occupants, QString());
    m_planPostesEmploye->setDonnees(PosteTravail::tous(), m_occupants, m_employeConnecte.posteTravail());
}

// Carte de section : fond creme arrondi, titre en Playfair suivi d'un filet dore, puis le contenu.
// Libelle + champ empiles dans une cellule (le message de validation vient se glisser dessous).
static QWidget *creerCellule(QLabel *libelle, QWidget *champ)
{
    auto *cellule = new QWidget();
    auto *v = new QVBoxLayout(cellule);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(4);
    libelle->setSizePolicy(libelle->sizePolicy().horizontalPolicy(), QSizePolicy::Fixed);   // seul le champ s'etire
    v->addWidget(libelle);
    v->addWidget(champ);
    return cellule;
}

// "compact" : marges et titre reduits, pour les cartes qui doivent rester basses.
// "icone" : pictogramme optionnel affiche a gauche du titre.
static QFrame *creerCarteSection(const QString &titre, QWidget *contenu, bool compact = false,
                                 const Icone *icone = nullptr)
{
    auto *carte = new QFrame();
    carte->setObjectName("carteSection");
    carte->setStyleSheet("QFrame#carteSection { background-color: #FFFDF9; border: 1px solid #EADFD0; border-radius: 14px; }");
    auto *colonne = new QVBoxLayout(carte);
    colonne->setContentsMargins(20, compact ? 10 : 16, 20, compact ? 12 : 18);
    colonne->setSpacing(compact ? 6 : 12);

    auto *entete = new QHBoxLayout();
    entete->setSpacing(14);
    auto *libelle = new QLabel(titre);
    libelle->setStyleSheet(QString("font-family: 'Playfair Display'; font-weight: bold; font-size: %1pt; "
                           "color: #1F3A4D; background: transparent; border: none;").arg(compact ? 13 : 14));
    auto *filet = new QFrame();
    filet->setFixedHeight(1);
    filet->setStyleSheet("background-color: #E2D5BF; border: none;");
    if (icone) {
        auto *pastille = new QLabel();
        pastille->setFixedSize(30, 30);
        pastille->setAlignment(Qt::AlignCenter);
        pastille->setPixmap(pixmapIcone(*icone, QColor("#8B1E2D"), 18));
        pastille->setStyleSheet("background-color: #F6EDE4; border: none; border-radius: 15px;");
        entete->setSpacing(10);
        entete->addWidget(pastille);
    }
    entete->addWidget(libelle);
    entete->addWidget(filet, 1, Qt::AlignVCenter);
    colonne->addLayout(entete);
    colonne->addWidget(contenu, 1);
    return carte;
}

void MainWindow::adapterMiseEnPageEmploye()
{
    // Le .ui place tout en positions absolues pour une fenetre de 1499 x 872 : trop grand
    // pour beaucoup d'ecrans (contenu coupe en bas) et avec des vides en plein ecran. On
    // remplace ces positions par des layouts qui suivent la taille de la fenetre.
    // (taille minimale de la fenetre : geree par MainWindow)
    ui->menubar->hide();
    ui->PEmpl->setAutoFillBackground(false);
    ui->PEmpl->setStyleSheet(ui->PEmpl->styleSheet() +
        "QWidget#PEmpl{background:transparent;} QScrollArea{background:transparent;}");
    new FondImage(ui->PEmpl, chargerFondService(), 45, 3, 30);

    QWidget *barreRecherche = ui->champRecherche->parentWidget();
    QWidget *navigation = ui->navArticlesEmpl->parentWidget();
    navigation->hide();
    new QVBoxLayout(ui->sidebarEmpl);
    m_lblRoleEmpl = new QLabel(ui->sidebarEmpl);
    appliquerSidebarAtelier(ui->sidebarEmpl, ui->labelLogoEmpl, ui->labelUtilisateurEmpl, m_lblRoleEmpl,
                            ui->btnDeconnexionEmpl,
                            {{ui->navServicesEmpl, {"Services", "⚙️"}},
                             {ui->navClientsEmpl, {"Clients", "👥"}},
                             {ui->navEmployesEmpl, {"Employés", "👤"}},
                             {ui->navMatieresEmpl, {"Matières premières", "🧵"}},
                             {ui->navArticlesEmpl, {"Articles", "👗"}},
                             {ui->navEvenementsEmpl, {"Événements", "🗓️"}}},
                            ui->navEmployesEmpl,
                            m_employeConnecte.prenom() + " " + m_employeConnecte.nom(),
                            m_employeConnecte.poste());

    // --- fenetre : barre laterale a gauche, titre + pages a droite ---
    auto *principal = new QHBoxLayout(ui->PEmpl);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);
    auto *zoneDroite = new QWidget(ui->PEmpl);
    auto *droite = new QVBoxLayout(zoneDroite);
    droite->setContentsMargins(28, 22, 28, 18);
    droite->setSpacing(10);
    // titre de page : carte crème (titre + sous-titre), comme dans Clients, Événements et Articles
    auto *carteTitre = new QFrame;
    carteTitre->setObjectName("carteTitreEmpl");
    carteTitre->setStyleSheet("QFrame#carteTitreEmpl { background:#FFFDF9; border:1px solid #EADFD0; border-radius:14px; }"
                              "QFrame#carteTitreEmpl QLabel { background:transparent; border:none; }");
    auto *blocTitre = new QVBoxLayout(carteTitre);
    blocTitre->setContentsMargins(18, 8, 18, 8);
    blocTitre->setSpacing(0);
    ui->labelTitreEmpl->setMinimumHeight(0);
    ui->labelTitreEmpl->setStyleSheet("font-family:'Playfair Display'; font-size:20pt; font-weight:bold;"
                                      " color:#1F3A4D; background:transparent; border:none;");
    auto *sousTitre = new QLabel;
    sousTitre->setObjectName("sousTitreEmpl");
    sousTitre->setStyleSheet("color:#5F707D; font-weight:bold; font-size:9pt; background:transparent; border:none;");
    blocTitre->addWidget(ui->labelTitreEmpl);
    blocTitre->addWidget(sousTitre);
    auto *ligneTitre = new QHBoxLayout;
    ligneTitre->setContentsMargins(0, 0, 0, 0);
    ligneTitre->addWidget(carteTitre, 0, Qt::AlignTop);
    ligneTitre->addStretch();
    droite->addLayout(ligneTitre);
    droite->addWidget(ui->SMEmpl, 1);
    principal->addWidget(ui->sidebarEmpl);
    principal->addWidget(zoneDroite, 1);

    // --- page Gerant : cartes "Gestion des employes" / "Statistiques" a gauche, fiche a droite,
    // plan de l'atelier compact en bas ; la page defile verticalement si l'ecran est petit ---
    auto *defilement = new QScrollArea(ui->pageGestionEmpl);
    defilement->setWidgetResizable(true);
    defilement->setFrameShape(QFrame::NoFrame);
    defilement->setStyleSheet("QScrollArea { background: transparent; }");
    auto *contenu = new QWidget();
    contenu->setObjectName("contenuGerant");
    contenu->setStyleSheet("QWidget#contenuGerant { background: transparent; }");
    defilement->setWidget(contenu);
    auto *lPage = new QVBoxLayout(ui->pageGestionEmpl);
    lPage->setContentsMargins(0, 0, 0, 0);
    lPage->addWidget(defilement);

    // loupe dans le champ de recherche
    ui->champRecherche->addAction(QIcon(pixmapIcone(Icone::Loupe, QColor("#5F707D"), 18)), QLineEdit::LeadingPosition);

    // carte 1 : recherche + boutons + tableau
    auto *contenuEmployes = new QWidget();
    auto *lEmployes = new QVBoxLayout(contenuEmployes);
    lEmployes->setContentsMargins(0, 0, 0, 0);
    lEmployes->setSpacing(10);
    lEmployes->addWidget(barreRecherche);
    lEmployes->addWidget(ui->tableEmployes, 1);
    m_pointage = new PointageBadge();
    lEmployes->addWidget(m_pointage);
    connect(m_pointage, &PointageBadge::pointageEffectue, this,
            [this](const Employe &employe, Employe::ResultatPointage resultat, const QString &message) {
                chargerEmployesDepuisBase();
                notifierPointage(employe, resultat, message);
            });
    connect(m_pointage, &PointageBadge::attributionDemandee, this, [this](const QString &badge) {
        if (m_ligneEmployeSelectionnee < 0 || m_ligneEmployeSelectionnee >= m_employes.size()) {
            m_pointage->afficherMessage("Sélectionne d'abord un employé dans le tableau.", true);
            return;
        }
        Employe e = m_employes.at(m_ligneEmployeSelectionnee);
        QString erreur;
        if (!e.attribuerBadge(badge, &erreur)) {
            m_pointage->afficherMessage(erreur, true);
            return;
        }
        chargerEmployesDepuisBase();
        m_pointage->afficherMessage("Badge attribué à " + e.prenom() + " " + e.nom(), false);
    });
    ui->tableEmployes->setMinimumHeight(170);
    ui->tableEmployes->verticalHeader()->setDefaultSectionSize(34);
    QFrame *carteEmployes = creerCarteSection("Liste des employés", contenuEmployes);

    // carte 2 : repartition par poste (a la place de l'ancien histogramme)
    m_repartition = new RepartitionPostes();
    ui->groupStatistiques->hide();
    const Icone iconeStatistiques = Icone::Repartition;
    QFrame *carteStatistiques = creerCarteSection("Statistiques des employés", m_repartition, true, &iconeStatistiques);

    // carte 3 : fiche employe sur deux colonnes. Chaque champ est range avec son libelle dans
    // une cellule ; le message de validation vient se glisser sous le champ, dans la cellule.
    // Le libelle garde sa hauteur (jamais etire) et le champ reste colle en dessous ; l'espace libre de la
    // ligne est en bas de la cellule. Ainsi les champs d'une meme ligne sont toujours alignes, meme quand
    // un message de validation apparait sous l'un d'eux, et l'ecart libelle / champ est le meme partout.
    auto cellule = [](QLabel *libelle, QWidget *champ) {
        auto *c = new QWidget();
        auto *v = new QVBoxLayout(c);
        v->setContentsMargins(0, 0, 0, 0);
        v->setSpacing(4);
        libelle->setSizePolicy(libelle->sizePolicy().horizontalPolicy(), QSizePolicy::Fixed);
        champ->setSizePolicy(champ->sizePolicy().horizontalPolicy(), QSizePolicy::Fixed);
        // La largeur d'une cellule ne depend jamais de son contenu : sinon un libelle long dans une liste
        // (« Poste de couture 1 (occupe : prenom nom) ») elargit toute la colonne et les deux colonnes
        // deviennent inegales. Les deux colonnes se partagent la largeur a parts egales (setColumnStretch).
        c->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        if (auto *liste = qobject_cast<QComboBox *>(champ)) {
            liste->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            liste->setMinimumContentsLength(6);
        }
        v->addWidget(libelle);
        v->addWidget(champ);
        v->addStretch(1);
        return c;
    };
    delete ui->groupFiche->layout();   // l'ancienne pile verticale ; les widgets restent dans le groupe
    ui->groupFiche->setTitle(QString());
    ui->groupFiche->setStyleSheet("QGroupBox { border: none; margin: 0; padding: 0; background: transparent; }");
    auto *fiche = new QGridLayout(ui->groupFiche);
    fiche->setContentsMargins(0, 0, 0, 0);
    fiche->setHorizontalSpacing(14);
    fiche->setVerticalSpacing(12);
    fiche->setColumnStretch(0, 1);
    fiche->setColumnStretch(1, 1);
    fiche->addWidget(cellule(ui->labelNomEmpl, ui->champNom), 0, 0);
    fiche->addWidget(cellule(ui->labelPrenomEmpl, ui->champPrenom), 0, 1);
    fiche->addWidget(cellule(ui->labelPosteEmpl, ui->comboPoste), 1, 0);
    fiche->addWidget(cellule(ui->labelStatutEmpl, ui->comboStatut), 1, 1);
    fiche->addWidget(cellule(ui->labelEmailEmpl, ui->champEmail), 2, 0);
    fiche->addWidget(cellule(ui->labelTelephoneEmpl, ui->champTelephone), 2, 1);
    auto *labelService = new QLabel("Service", ui->groupFiche);
    labelService->setStyleSheet(ui->labelPosteEmpl->styleSheet());
    labelService->setFont(ui->labelPosteEmpl->font());
    m_comboServiceEmploye = new QComboBox(ui->groupFiche);
    fiche->addWidget(cellule(ui->labelPosteTravail, ui->comboPosteTravail), 3, 0);
    fiche->addWidget(cellule(labelService, m_comboServiceEmploye), 3, 1);
    fiche->addWidget(cellule(ui->labelMotDePasseEmpl, ui->champMotDePasse), 4, 0, 1, 2);
    auto *boutons = new QHBoxLayout();
    boutons->setSpacing(14);
    ui->btnEnregistrerEmploye->setMinimumHeight(40);
    ui->btnAnnulerEmploye->setMinimumHeight(40);
    boutons->addWidget(ui->btnEnregistrerEmploye, 1);
    boutons->addWidget(ui->btnAnnulerEmploye, 1);
    // l'espace libre se repartit entre les lignes de champs ; les boutons restent en bas
    for (int ligne = 0; ligne < 5; ++ligne)
        fiche->setRowStretch(ligne, 1);
    fiche->addLayout(boutons, 5, 0, 1, 2);
    for (QWidget *champ : std::initializer_list<QWidget *>{
             ui->champNom, ui->champPrenom, ui->comboPoste, ui->comboStatut, ui->champEmail,
             ui->champTelephone, ui->comboPosteTravail, m_comboServiceEmploye, ui->champMotDePasse})
        champ->setMinimumHeight(38);
    QFrame *carteFiche = creerCarteSection("Fiche employé", ui->groupFiche);

    // plan de l'atelier : version compacte, sur toute la largeur
    m_planPostesGerant->setCompact(true);

    auto *grille = new QGridLayout(contenu);
    grille->setContentsMargins(0, 4, 8, 8);
    grille->setHorizontalSpacing(18);
    grille->setVerticalSpacing(16);
    grille->addWidget(carteEmployes, 0, 0);
    grille->addWidget(carteStatistiques, 1, 0);
    grille->addWidget(carteFiche, 0, 1, 2, 1);
    grille->addWidget(m_planPostesGerant, 2, 0, 1, 2);
    grille->setColumnStretch(0, 3);
    grille->setColumnStretch(1, 2);
    grille->setColumnMinimumWidth(1, 440);
    grille->setRowStretch(0, 1);   // le tableau prend toute la place libre, les statistiques restent basses
    grille->setRowStretch(1, 0);
    construireGraphiqueStatistiquesEmploye();

    // --- page employe : tout tient a l'ecran, sans defilement. Le plan est compact (une seule
    // ligne de cartes) et les trois blocs du bas rangent leurs champs par layouts : ils
    // s'adaptent a la largeur de la fenetre au lieu d'avoir une taille fixe. ---
    ui->groupFileAttenteEmpl->hide();   // ancienne "File d'attente intelligente", remplacee par le plan
    m_planPostesEmploye->setCompact(true);

    auto neutraliser = [](QGroupBox *groupe) {
        groupe->setTitle(QString());   // la carte porte le titre
        groupe->setStyleSheet("QGroupBox { border: none; margin: 0; padding: 0; background: transparent; }");
    };
    auto grilleDe = [](QWidget *parent) {
        auto *g = new QGridLayout(parent);
        g->setContentsMargins(0, 0, 0, 0);
        g->setHorizontalSpacing(12);
        g->setVerticalSpacing(8);
        return g;
    };

    // Mon profil : 2 x 2 champs en lecture seule
    neutraliser(ui->groupProfilEmpl);
    auto *profil = grilleDe(ui->groupProfilEmpl);
    profil->addWidget(creerCellule(ui->labelProfilNomEmpl, ui->lineProfilNomEmpl), 0, 0);
    profil->addWidget(creerCellule(ui->labelProfilPosteEmpl, ui->comboProfilPosteEmpl), 0, 1);
    profil->addWidget(creerCellule(ui->labelProfilEmailEmpl, ui->lineProfilEmailEmpl), 1, 0, 1, 2);
    profil->addWidget(creerCellule(ui->labelProfilTelEmpl, ui->lineProfilTelEmpl), 2, 0, 1, 2);

    // Mes documents RH : liste, dates, motif, bouton
    neutraliser(ui->groupDocumentsRHEmpl);
    ui->labelDocumentRHEmpl->hide();   // "Document pre-rempli..." : la liste se suffit a elle-meme
    auto *documents = grilleDe(ui->groupDocumentsRHEmpl);
    documents->addWidget(ui->comboDocumentRHEmpl, 0, 0, 1, 2);
    documents->addWidget(creerCellule(ui->labelDebutConge, ui->dateDebutConge), 1, 0);
    documents->addWidget(creerCellule(ui->labelFinConge, ui->dateFinConge), 1, 1);
    documents->addWidget(ui->champMotifConge, 2, 0, 1, 2);
    documents->addWidget(ui->btnExporterDocument, 3, 0, 1, 2);

    // Mes statistiques : le diagramme araignee remplit la carte
    neutraliser(ui->groupStatistiquesEmployeEmpl);
    if (ui->groupStatistiquesEmployeEmpl->layout())
        ui->groupStatistiquesEmployeEmpl->layout()->setContentsMargins(0, 0, 0, 0);

    for (QWidget *champ : std::initializer_list<QWidget *>{
             ui->lineProfilNomEmpl, ui->comboProfilPosteEmpl, ui->lineProfilEmailEmpl, ui->lineProfilTelEmpl, ui->comboDocumentRHEmpl,
             ui->dateDebutConge, ui->dateFinConge, ui->champMotifConge})
    {
        champ->setMinimumHeight(38);
        champ->setMaximumHeight(64);
        champ->setSizePolicy(champ->sizePolicy().horizontalPolicy(), QSizePolicy::Expanding);
    }
    ui->btnExporterDocument->setMinimumHeight(40);
    ui->btnExporterDocument->setMaximumHeight(64);
    ui->btnExporterDocument->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    QFrame *carteProfil = creerCarteSection("Mon profil", ui->groupProfilEmpl, true);
    QFrame *carteDocuments = creerCarteSection("Mes documents RH", ui->groupDocumentsRHEmpl, true);
    QFrame *carteStatsEmploye = creerCarteSection("Mes statistiques", ui->groupStatistiquesEmployeEmpl, true);

    auto *lEmploye = new QGridLayout(ui->pageEspaceEmpl);
    lEmploye->setContentsMargins(0, 4, 8, 8);
    lEmploye->setHorizontalSpacing(16);
    lEmploye->setVerticalSpacing(14);
    lEmploye->addWidget(m_planPostesEmploye, 0, 0, 1, 3);
    lEmploye->addWidget(carteProfil, 1, 0);
    lEmploye->addWidget(carteDocuments, 1, 1);
    lEmploye->addWidget(carteStatsEmploye, 1, 2);
    lEmploye->setColumnStretch(0, 3);
    lEmploye->setColumnStretch(1, 3);
    lEmploye->setColumnStretch(2, 4);
    lEmploye->setRowStretch(0, 0);   // le plan prend sa hauteur naturelle
    lEmploye->setRowStretch(1, 1);   // les trois cartes se partagent le reste de la hauteur
}

void MainWindow::changerMonPosteTravail(const QString &poste)
{
    QString erreur;
    if (!m_employeConnecte.changerPosteTravail(poste, &erreur)) {
        QMessageBox::warning(this, "Poste de travail", erreur);
    }
    rafraichirPostesTravail();
}

void MainWindow::construireRadarStatistiques()
{
    QString erreur;
    const QMap<QString, int> parType = Employe::compterServicesParType(m_employeConnecte.id(), &erreur);
    if (!erreur.isEmpty()) {
        QMessageBox::warning(this, "Statistiques", "Impossible de charger les statistiques : " + erreur);
    }

    int total = 0;
    for (int n : parType)
        total += n;

    // Vide l'ancien contenu (au cas ou la methode est rappelee) avant d'ajouter le graphique.
    while (QLayoutItem *item = ui->layoutStatistiquesEmploye->takeAt(0)) {
        delete item->widget();
        delete item;
    }

    auto *vue = new QChartView(creerDiagrammeAraignee(
        total == 0 ? "Aucun service pour l'instant" : "Mes services par type",
        Employe::typesService(), parType));
    vue->setRenderHint(QPainter::Antialiasing);
    vue->setStyleSheet("background: transparent;");
    vue->setMinimumHeight(150);
    ui->layoutStatistiquesEmploye->addWidget(vue);
}

void MainWindow::onExporterDocumentRHClicked()
{
    const QDate debut = ui->dateDebutConge->date();
    const QDate fin = ui->dateFinConge->date();
    if (fin < debut) {
        QMessageBox::warning(this, "Demande de congé",
                              "La date de fin doit être postérieure ou égale à la date de début.");
        ui->dateFinConge->setFocus();
        return;
    }

    const QString nomFichier = "Demande_conge_" + m_employeConnecte.nom() + "_"
                               + debut.toString("yyyyMMdd") + ".pdf";
    const QString chemin = QFileDialog::getSaveFileName(
        this, "Exporter la demande de congé", QDir::home().filePath(nomFichier), "Documents PDF (*.pdf)");
    if (chemin.isEmpty())
        return; // annule par l'utilisateur

    QString erreur;
    if (!DocumentRH::exporterDemandeConge(m_employeConnecte, debut, fin,
                                          ui->champMotifConge->text(), chemin, &erreur)) {
        QMessageBox::warning(this, "Demande de congé", "Échec de l'export : " + erreur);
        return;
    }

    if (QMessageBox::question(this, "Demande de congé",
                              "Document exporté :\n" + chemin + "\n\nVoulez-vous l'ouvrir ?")
        == QMessageBox::Yes) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(chemin));
    }
}
// === FIN MODULE EMPLOYE ===


// ====================================================================================
// === MODULE CLIENT ===
// ====================================================================================

// Item qui se trie selon un nombre (stocké dans Qt::UserRole)
class ItemTri : public QTableWidgetItem
{
public:
    using QTableWidgetItem::QTableWidgetItem;

    bool operator<(const QTableWidgetItem &other) const override
    {
        return data(Qt::UserRole).toInt() < other.data(Qt::UserRole).toInt();
    }
};

static int rangNiveau(const QString &niveau)
{
    const QString n = niveau.trimmed().toLower();
    if (n == "or")     return 3;
    if (n == "argent") return 2;
    return 1;               // bronze
}

static void colorerNiveaux(QTableWidget *t)
{
    for (int r = 0; r < t->rowCount(); ++r) {
        QTableWidgetItem *it = t->item(r, 5);
        if (!it) continue;
        const QString n = it->text().trimmed().toLower();
        QColor fond("#F4D9C2"), texte("#8A4B1F");                   // bronze
        if (n == "or")          { fond = QColor("#F7E3A1"); texte = QColor("#8A6D1F"); }
        else if (n == "argent") { fond = QColor("#E4E7EB"); texte = QColor("#4A5560"); }
        it->setBackground(fond);
        it->setForeground(texte);
        it->setTextAlignment(Qt::AlignCenter);
    }
}

void MainWindow::initialiserModuleClient()
{
    connect(ui->btnDeconnexionClient, &QPushButton::clicked, this, &MainWindow::onDeconnexionClientClicked);

    QTableWidget *t = ui->cli_tableWidget;
    t->verticalHeader()->setVisible(false);                         // enlève les numéros 1, 2, 3
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch); // toutes les colonnes tiennent
    t->horizontalHeader()->setHighlightSections(false);
    t->verticalHeader()->setDefaultSectionSize(26);
    t->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    t->setAlternatingRowColors(true);
    t->setShowGrid(false);
    t->setFrameShape(QFrame::NoFrame);
    t->setStyleSheet(
        "QTableWidget { background:#FFFFFF; alternate-background-color:#FAF6EC;"
        "  color:#1F3A4D; border:none; selection-background-color:#F6D9DC;"
        "  selection-color:#1F3A4D; }"
        "QTableWidget::item { padding-left:6px; border:none; }"
        "QHeaderView::section { background:#1F3A4D; color:#FFFFFF; border:none;"
        "  padding:6px; font-weight:bold; }");

    ui->cli_tableWidget->setColumnCount(7);
    ui->cli_tableWidget->setHorizontalHeaderLabels(
        {"id", "nom", "prénom", "email", "téléphone", "niveau", "statut"});
    ui->cli_tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    connect(ui->cli_comboBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int){ trierClients(); });

    ui->cli_tableWidget->setRowCount(0);

    ui->cli_tableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    connect(ui->cli_lineEditRecherche, &QLineEdit::textChanged,
            this, &MainWindow::rechercherClients);

    QPixmap logo(":/logo_atelier.jpeg");
    ui->cli_label_13->setGeometry(10, 20, 111, 60);
    ui->cli_label_13->setAlignment(Qt::AlignCenter);
    ui->cli_label_13->setPixmap(logo.scaled(ui->cli_label_13->size(),
                                        Qt::KeepAspectRatio,
                                        Qt::SmoothTransformation));
    ui->cli_label_13->raise();

    connect(ui->cli_pushButton_2, &QPushButton::clicked,
            this, &MainWindow::onAjouterClientClicked);

    connect(ui->cli_pushButton_3, &QPushButton::clicked,
            this, &MainWindow::onModifierClientClicked);

    // date et heure automatiques
    ui->cli_dateTimeEdit->setDisplayFormat("dd.MM.yyyy HH:mm");
    ui->cli_dateTimeEdit->setDateTime(QDateTime::currentDateTime());
    ui->cli_dateTimeEdit->setReadOnly(true);                             // l'utilisateur ne la modifie pas
    ui->cli_dateTimeEdit->setButtonSymbols(QAbstractSpinBox::NoButtons); // enlève les flèches ^ v

    m_timerHorlogeClient = new QTimer(this);
    connect(m_timerHorlogeClient, &QTimer::timeout, this, [this]() {
        ui->cli_dateTimeEdit->setDateTime(QDateTime::currentDateTime());
    });
    m_timerHorlogeClient->start(1000);   // mise à jour chaque seconde

    connect(ui->cli_pushButton_5, &QPushButton::clicked,
            this, &MainWindow::exporterListeClientsPdf);

    // m_diagrammeClient dans le cadre "Répartition"
    m_diagrammeClient = new DiagrammeWidget(ui->cli_groupBox_2);
    m_diagrammeClient->setGeometry(8, 22, ui->cli_groupBox_2->width() - 16,
                           ui->cli_groupBox_2->height() - 30);
    m_diagrammeClient->show();

    connect(ui->cli_tableWidget, &QTableWidget::currentCellChanged,
            this, [this](int, int, int, int){ majDiagrammeClient(); });

    // couleurs du menu définies directement ici
    m_styleMenuActifClient =
        "QPushButton { background:#8B1E2D; color:#FFFFFF;"
        " border:1px solid #8B1E2D; border-radius:4px; padding:4px; }";
    m_styleMenuNormalClient =
        "QPushButton { background:#2A4B63; color:#FFFFFF;"
        " border:1px solid #3C5A70; border-radius:4px; padding:4px; }"
        "QPushButton:hover { background:#355F7C; }";

    const QStringList titres = {"service", "client", "employ", "mati", "article", "even"};
    const auto boutons = ui->PClient->findChildren<QPushButton*>();
    for (QPushButton *b : boutons) {
        const QString tx = b->text().trimmed().toLower();
        for (const QString &titre : titres) {
            if (tx.startsWith(titre)) { m_boutonsMenuClient.append(b); break; }
        }
    }

    qDebug() << "boutons du menu trouves :" << m_boutonsMenuClient.size();

    for (QPushButton *b : m_boutonsMenuClient)
        connect(b, &QPushButton::clicked, this, [this, b]() { activerMenuClient(b); });

    for (QPushButton *b : m_boutonsMenuClient)                       // "Client" actif au démarrage
        if (b->text().trimmed().toLower() == "client")
            activerMenuClient(b);

    // (les clients sont charges a chaque affichage de la page : voir connecterNavigation)

    // =====================================================================
    //  NOUVELLE INTERFACE : vrais layouts, occupe toute la fenêtre
    // =====================================================================
    const QString cadreCarte =
        "#carte { background:#FFFFFF; border:1px solid #D9CFB8; border-radius:8px; }";
    auto carte = [cadreCarte]() {
        QFrame *f = new QFrame;
        f->setObjectName("carte");
        f->setStyleSheet(cadreCarte);
        return f;
    };

    const QString styleGroupe =
        "QGroupBox { background:#FFFFFF; border:1px solid #D9CFB8; border-radius:8px;"
        "  margin-top:12px; color:#1F3A4D; }"
        "QGroupBox::title { subcontrol-origin:margin; left:14px; padding:0 6px; }";

    const QString btnPlein =
        "QPushButton { background:#8B1E2D; color:#FFFFFF; border:1px solid #8B1E2D;"
        "  border-radius:6px; padding:8px 16px; font-weight:bold; }"
        "QPushButton:hover { background:#A02437; }";
    const QString btnContour =
        "QPushButton { background:#FFFFFF; color:#1F3A4D; border:1px solid #C9BFA8;"
        "  border-radius:6px; padding:8px 16px; }"
        "QPushButton:hover { background:#F5F1E8; }";
    const QString btnRouge =
        "QPushButton { background:#FFFFFF; color:#8B1E2D; border:1px solid #E3B8BE;"
        "  border-radius:6px; padding:8px 16px; }"
        "QPushButton:hover { background:#FBEFF1; }";
    const QString btnMarine =
        "QPushButton { background:#1F3A4D; color:#FFFFFF; border:1px solid #1F3A4D;"
        "  border-radius:6px; padding:8px 16px; font-weight:bold; }"
        "QPushButton:hover { background:#2A4B63; }";
    const QString styleChamp =
        "QLineEdit { background:#FFFFFF; border:1px solid #D9CFB8; border-radius:6px;"
        "  padding:6px 10px; color:#1F3A4D; }"
        "QLineEdit:focus { border:1px solid #8B1E2D; }";

    // cache les anciens widgets posés à la main dans un conteneur
    auto nettoyer = [](QWidget *conteneur, const QList<QWidget*> &garder) {
        const auto enfants = conteneur->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
        for (QWidget *w : enfants)
            if (!garder.contains(w))
                w->hide();
    };
    nettoyer(ui->cli_groupBox, {ui->cli_lineEditNom, ui->cli_lineEditEmail, ui->cli_lineEditTel,
                            ui->cli_lineEditPrenom, ui->cli_pushButton_6, ui->cli_pushButtonOuvrir,
                            ui->cli_pushButtonEnregistrer, ui->cli_pushButtonAnnuler});
    nettoyer(ui->cli_groupBox_2, {m_diagrammeClient});
    delete ui->cli_groupBox->layout();
    delete ui->cli_groupBox_2->layout();

    // un champ de saisie avec son libellé et son message d'erreur
    auto ajouterChamp = [this, styleChamp](QVBoxLayout *lay, const QString &libelle,
                                           QLineEdit *champ,
                                           std::function<QString(const QString &)> verif) {
        QLabel *lbl = new QLabel(libelle);
        lbl->setStyleSheet("color:#1F3A4D; font-weight:bold; background:transparent;");
        QLabel *err = new QLabel;
        err->setStyleSheet("color:#C0392B; font-size:8pt; background:transparent;");
        err->setWordWrap(true);
        err->hide();
        champ->setStyleSheet(styleChamp);
        champ->setMinimumHeight(34);
        lay->addWidget(lbl);
        lay->addWidget(champ);
        lay->addWidget(err);
        connect(champ, &QLineEdit::textChanged, this, [err, verif](const QString &texte) {
            const QString v = texte.trimmed();
            const QString msg = v.isEmpty() ? QString() : verif(v);
            err->setText(msg);
            err->setVisible(!msg.isEmpty());
        });
    };

    QWidget *racine = new QWidget;
    racine->setObjectName("racine");
    racine->setStyleSheet("#racine { background:transparent; }");
    new FondImage(racine, chargerFondService(), 45, 3, 30);
    QHBoxLayout *principal = new QHBoxLayout(racine);
    principal->setContentsMargins(0, 0, 0, 0);
    principal->setSpacing(0);

    // ---------------- barre latérale ----------------
    QFrame *side = new QFrame;
    side->setObjectName("side");
    auto *userName = new QLabel(side);
    auto *userRole = new QLabel(side);
    appliquerSidebarAtelier(side, ui->cli_label_13, userName, userRole, ui->btnDeconnexionClient,
                            {{ui->navServicesClient, {"Services", "⚙️"}},
                             {ui->navClientsClient, {"Clients", "👥"}},
                             {ui->navEmployesClient, {"Employés", "👤"}},
                             {ui->navMatieresClient, {"Matières premières", "🧵"}},
                             {ui->navArticlesClient, {"Articles", "👗"}},
                             {ui->navEvenementsClient, {"Événements", "🗓️"}}},
                            ui->navClientsClient,
                            m_employeConnecte.prenom() + " " + m_employeConnecte.nom(),
                            m_employeConnecte.poste());
    principal->addWidget(side);

    // styles du menu (texte aligné à gauche)
    m_styleMenuActifClient =
        "QPushButton { background:#8B1E2D; color:#FFFFFF; border:none; border-radius:8px;"
        "  padding:0 14px; text-align:left; font-size:14px; font-weight:bold; }";
    m_styleMenuNormalClient =
        "QPushButton { background:transparent; color:#FFFFFF; border:none; border-radius:8px;"
        "  padding:0 14px; text-align:left; font-size:14px; font-weight:bold; }"
        "QPushButton:hover { background:#2B4F68; }";
    for (QPushButton *bm : m_boutonsMenuClient)
        if (bm->text().trimmed().toLower() == "client")
            activerMenuClient(bm);

    // ---------------- colonne principale ----------------
    QVBoxLayout *colonne = new QVBoxLayout;
    colonne->setContentsMargins(20, 16, 20, 10);
    colonne->setSpacing(12);
    principal->addLayout(colonne, 1);

    // en-tête
    QHBoxLayout *entete = new QHBoxLayout;
    QVBoxLayout *blocTitre = new QVBoxLayout;
    QLabel *lblTitre = new QLabel("Gestion des clients");
    lblTitre->setStyleSheet("font-family:'Georgia','Times New Roman',serif; font-size:22pt;"
                            " font-weight:bold; color:#1F3A4D; background:transparent;");
    QLabel *lblSous = new QLabel("Fichier clientèle, fidélité et recommandations personnalisées");
    lblSous->setStyleSheet("color:#5C6B77; background:transparent;");
    blocTitre->addWidget(lblTitre);
    blocTitre->addWidget(lblSous);
    entete->addLayout(blocTitre);
    entete->addStretch();

    QVBoxLayout *blocDate = new QVBoxLayout;
    ui->cli_dateTimeEdit->setFixedWidth(170);
    ui->cli_dateTimeEdit->setAlignment(Qt::AlignRight);
    ui->cli_dateTimeEdit->setStyleSheet("QDateTimeEdit { border:none; background:transparent;"
                                    " color:#1F3A4D; font-weight:bold; }");
    QLabel *lblSession = new QLabel("Session ouverte - Responsable clientèle");
    lblSession->setAlignment(Qt::AlignRight);
    lblSession->setStyleSheet("color:#5C6B77; background:transparent;");
    blocDate->addWidget(ui->cli_dateTimeEdit, 0, Qt::AlignRight);
    blocDate->addWidget(lblSession);
    entete->addLayout(blocDate);
    colonne->addLayout(entete);

    // corps : colonne gauche + fiche client
    QHBoxLayout *corps = new QHBoxLayout;
    corps->setSpacing(14);
    QVBoxLayout *gauche = new QVBoxLayout;
    gauche->setSpacing(12);

    // barre d'outils
    QFrame *barre = carte();
    QHBoxLayout *lb = new QHBoxLayout(barre);
    lb->setContentsMargins(10, 8, 10, 8);
    lb->setSpacing(8);
    ui->cli_lineEditRecherche->setPlaceholderText("Rechercher par nom, prénom ou email...");
    ui->cli_lineEditRecherche->setStyleSheet(styleChamp);
    ui->cli_lineEditRecherche->setMinimumHeight(34);
    ui->cli_comboBox->setStyleSheet("QComboBox { background:#FFFFFF; border:1px solid #C9BFA8;"
                                " border-radius:6px; padding:6px 10px; color:#1F3A4D; }");
    ui->cli_comboBox->setMinimumHeight(34);
    ui->cli_pushButton_2->setText("+ Ajouter");
    ui->cli_pushButton_3->setText("Modifier");
    ui->cli_pushButton_4->setText("Supprimer");
    ui->cli_pushButton_5->setText("Export PDF");
    ui->cli_pushButton_2->setStyleSheet(btnPlein);
    ui->cli_pushButton_3->setStyleSheet(btnContour);
    ui->cli_pushButton_4->setStyleSheet(btnRouge);
    ui->cli_pushButton_5->setStyleSheet(btnMarine);
    lb->addWidget(ui->cli_lineEditRecherche, 1);
    lb->addWidget(ui->cli_comboBox);
    lb->addWidget(ui->cli_pushButton_2);
    lb->addWidget(ui->cli_pushButton_3);
    lb->addWidget(ui->cli_pushButton_4);
    lb->addWidget(ui->cli_pushButton_5);
    gauche->addWidget(barre);

    // tableau
    QFrame *cTable = carte();
    QVBoxLayout *lt = new QVBoxLayout(cTable);
    lt->setContentsMargins(10, 10, 10, 8);
    ui->cli_tableWidget->setMinimumHeight(150);
    ui->cli_tableWidget->verticalHeader()->setDefaultSectionSize(30);
    ui->cli_lblCount->setStyleSheet("color:#5C6B77; background:transparent;");
    lt->addWidget(ui->cli_tableWidget, 1);
    lt->addWidget(ui->cli_lblCount);
    gauche->addWidget(cTable, 3);

    // répartition + recommandations
    QHBoxLayout *bas = new QHBoxLayout;
    bas->setSpacing(12);

    ui->cli_groupBox_2->setTitle("Répartition par niveau");
    ui->cli_groupBox_2->setStyleSheet(styleGroupe);
    QVBoxLayout *lg2 = new QVBoxLayout(ui->cli_groupBox_2);
    lg2->setContentsMargins(10, 22, 10, 10);
    lg2->addWidget(m_diagrammeClient);
    bas->addWidget(ui->cli_groupBox_2, 1);

    QGroupBox *reco = new QGroupBox("Recommandations : Sarra ben ali");
    reco->setStyleSheet(styleGroupe);
    QGridLayout *lr = new QGridLayout(reco);
    lr->setContentsMargins(14, 24, 14, 12);
    lr->setHorizontalSpacing(10);
    lr->setVerticalSpacing(2);
    lr->setColumnStretch(0, 1);
    struct Reco { QString nom, detail, taux; };
    const Reco recos[] = {
        {"Robe cocktail « New Look »", "Dior 1950 · 3 200 DT", "96 %"},
        {"Robe du soir",               "Givenchy 1950 · 2 600 DT", "91 %"},
        {"Robe corolle",               "Balmain 1950 · 1 950 DT", "84 %"},
        {"Ensemble jupe-veste",        "Dior 1950 · 2 800 DT", "78 %"}
    };
    int ligne = 0;
    for (const Reco &r : recos) {
        QLabel *n = new QLabel(r.nom);
        n->setStyleSheet("color:#1F3A4D; font-weight:bold; background:transparent;");
        QLabel *d = new QLabel(r.detail);
        d->setStyleSheet("color:#7A8791; background:transparent;");
        QPushButton *demo = new QPushButton("Démonstration");
        demo->setStyleSheet(
            "QPushButton { background:#FFFFFF; color:#8B1E2D; border:1px solid #D9B8BD;"
            "  border-radius:5px; padding:5px 12px; }"
            "QPushButton:hover { background:#FBEFF1; }");
        QLabel *p = new QLabel(r.taux);
        p->setStyleSheet("color:#1F3A4D; font-weight:bold; background:transparent;");
        lr->addWidget(n, ligne, 0);
        lr->addWidget(d, ligne + 1, 0);
        lr->addWidget(demo, ligne, 1, 2, 1, Qt::AlignVCenter);
        lr->addWidget(p, ligne, 2, 2, 1, Qt::AlignVCenter);
        ligne += 2;
    }
    QLabel *lblStyle = new QLabel("Style : années 50 · budget : 4 000 DT");
    lblStyle->setStyleSheet("color:#7A8791; font-size:8pt; background:transparent;");
    lr->addWidget(lblStyle, ligne, 0, 1, 3);
    bas->addWidget(reco, 1);

    gauche->addLayout(bas, 2);
    corps->addLayout(gauche, 3);

    // ---------------- fiche client ----------------
    ui->cli_groupBox->setStyleSheet(styleGroupe);
    ui->cli_groupBox->setMinimumWidth(300);
    ui->cli_groupBox->setMaximumWidth(430);
    QVBoxLayout *lf = new QVBoxLayout(ui->cli_groupBox);
    lf->setContentsMargins(16, 26, 16, 16);
    lf->setSpacing(4);

    ajouterChamp(lf, "Nom", ui->cli_lineEditNom, [](const QString &v) {
        static const QRegularExpression re(R"(^[\p{L} '\-]+$)");
        return re.match(v).hasMatch() ? QString()
                                      : QString("Le nom ne doit contenir que des lettres");
    });
    ajouterChamp(lf, "Prénom", ui->cli_lineEditPrenom, [](const QString &v) {
        static const QRegularExpression re(R"(^[\p{L} '\-]+$)");
        return re.match(v).hasMatch() ? QString()
                                      : QString("Le prénom ne doit contenir que des lettres");
    });
    ajouterChamp(lf, "Email", ui->cli_lineEditEmail, [this](const QString &v) {
        return emailClientValide(v) ? QString()
                              : QString("Email invalide (ex : nom@domaine.com)");
    });
    ajouterChamp(lf, "Téléphone", ui->cli_lineEditTel, [](const QString &v) {
        static const QRegularExpression re(R"(^[0-9 ]{8,12}$)");
        return re.match(v).hasMatch() ? QString()
                                      : QString("Le téléphone doit contenir 8 à 12 chiffres");
    });
    // niveau et statut : listes fermees (valeurs acceptees par la base)
    const QString styleListe =
        "QComboBox { background:#FFFFFF; border:1px solid #D9CFB8; border-radius:6px;"
        "  padding:6px 10px; color:#1F3A4D; }";
    auto ajouterListe = [lf, styleListe](const QString &libelle, QComboBox *&combo,
                                         const QStringList &valeurs) {
        QLabel *lbl = new QLabel(libelle);
        lbl->setStyleSheet("color:#1F3A4D; font-weight:bold; background:transparent;");
        combo = new QComboBox;
        combo->addItems(valeurs);
        combo->setStyleSheet(styleListe);
        combo->setMinimumHeight(34);
        lf->addWidget(lbl);
        lf->addWidget(combo);
    };
    ajouterListe("Niveau de fidélité", m_cmbNiveauClient, Client::niveauxAutorises());
    ajouterListe("Statut", m_cmbStatutClient, Client::statutsAutorises());
    lf->addSpacing(6);

    // carte reçu
    QFrame *cRecu = carte();
    QHBoxLayout *lrc = new QHBoxLayout(cRecu);
    lrc->setContentsMargins(12, 10, 12, 10);
    QVBoxLayout *trc = new QVBoxLayout;
    QLabel *a1 = new QLabel("Reçu du paiement");
    a1->setStyleSheet("color:#1F3A4D; font-weight:bold; background:transparent;");
    QLabel *a2 = new QLabel("Ticket : montant et mode");
    a2->setStyleSheet("color:#7A8791; font-size:8pt; background:transparent;");
    trc->addWidget(a1);
    trc->addWidget(a2);
    lrc->addLayout(trc, 1);
    ui->cli_pushButton_6->setText("Générer");
    ui->cli_pushButton_6->setStyleSheet(btnPlein);
    lrc->addWidget(ui->cli_pushButton_6);
    lf->addWidget(cRecu);

    // carte contrat
    QFrame *cContrat = carte();
    QHBoxLayout *lcc = new QHBoxLayout(cContrat);
    lcc->setContentsMargins(12, 10, 12, 10);
    QVBoxLayout *tcc = new QVBoxLayout;
    QLabel *b1 = new QLabel("Contrat en PDF");
    b1->setStyleSheet("color:#1F3A4D; font-weight:bold; background:transparent;");
    QLabel *b2 = new QLabel("Conditions et signature");
    b2->setStyleSheet("color:#7A8791; font-size:8pt; background:transparent;");
    tcc->addWidget(b1);
    tcc->addWidget(b2);
    lcc->addLayout(tcc, 1);
    ui->cli_pushButtonOuvrir->setText("Ouvrir");
    ui->cli_pushButtonOuvrir->setStyleSheet(btnContour);
    lcc->addWidget(ui->cli_pushButtonOuvrir);
    lf->addWidget(cContrat);

    lf->addStretch();
    QHBoxLayout *lbtn = new QHBoxLayout;
    ui->cli_pushButtonEnregistrer->setText("Enregistrer");
    ui->cli_pushButtonAnnuler->setText("Annuler");
    ui->cli_pushButtonEnregistrer->setStyleSheet(btnPlein);
    ui->cli_pushButtonAnnuler->setStyleSheet(btnContour);
    ui->cli_pushButtonEnregistrer->setMinimumHeight(38);
    ui->cli_pushButtonAnnuler->setMinimumHeight(38);
    lbtn->addWidget(ui->cli_pushButtonEnregistrer, 1);
    lbtn->addWidget(ui->cli_pushButtonAnnuler, 1);
    lf->addLayout(lbtn);

    corps->addWidget(ui->cli_groupBox, 1);
    colonne->addLayout(corps, 1);

    // intégration : la nouvelle interface Clients remplit la page "PClient"
    const auto anciens = ui->PClient->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
    for (QWidget *w : anciens)
        w->hide();                                   // anciens widgets posés à la main
    QVBoxLayout *layClients = new QVBoxLayout(ui->PClient);
    layClients->setContentsMargins(0, 0, 0, 0);
    layClients->addWidget(racine);
}   // <-- fin du constructeur

// Nouvelle interface Clients (dossier Clients/) : remplace la colonne principale de l'ancienne page.
// Le menu lateral de la page (objet "side") est conserve : il permet de changer de page.
// Creee au premier affichage de la page, puis relue dans Oracle a chaque affichage.
void MainWindow::ouvrirModuleClients()
{
    if (m_moduleClients) {
        m_moduleClients->rafraichir();
        return;
    }

    QWidget *racine = ui->PClient->findChild<QWidget *>("racine");
    QHBoxLayout *principal = racine ? qobject_cast<QHBoxLayout *>(racine->layout()) : nullptr;
    if (!principal || principal->count() < 2)
        return;                                   // structure inattendue : on garde l'ancienne page

    // masque tout sauf le menu lateral, puis retire l'ancienne colonne de la mise en page
    const QList<QWidget *> anciens = racine->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly);
    for (QWidget *w : anciens)
        if (w->objectName() != "side")
            w->hide();
    delete principal->takeAt(1);

    m_moduleClients = new Cli::ModuleClients(racine, true);
    principal->addWidget(m_moduleClients, 1);
    m_moduleClients->show();
}

bool MainWindow::emailClientValide(const QString &email) const
{
    static const QRegularExpression re(
        R"(^[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}$)");
    return re.match(email).hasMatch();
}

void MainWindow::on_cli_pushButtonEnregistrer_clicked()
{
    const bool modification = (m_modeModifClient && m_idModifClient > 0);
    const int id = modification ? m_idModifClient : 0;

    Client c(id, ui->cli_lineEditNom->text(), ui->cli_lineEditPrenom->text(),
             ui->cli_lineEditEmail->text(), ui->cli_lineEditTel->text(),
             m_cmbNiveauClient->currentText(), m_cmbStatutClient->currentText());

    // controle de saisie : fait par la classe Client (memes regles que les contraintes Oracle)
    QString message;
    if (!c.valider(&message)) {
        QMessageBox::warning(this, "Saisie invalide", message);
        return;
    }

    const bool ok = modification ? c.modifier() : c.ajouter();

    if (!ok) {
        const QString err = c.derniereErreur();
        if (err.contains("ORA-00001")) {
            QMessageBox::warning(this, "Doublon", "Cet email est déjà utilisé par un autre client.");
        } else if (err.contains("ORA-02290")) {
            QMessageBox::warning(this, "Données invalides",
                                 "Une valeur ne respecte pas les règles de la base (nom, prénom, email, téléphone, niveau...).");
        } else {
            QMessageBox::critical(this, "Erreur", err);
        }
        return;
    }

    chargerClients();
    QMessageBox::information(this, "Succès",
                             modification ? "Client modifié avec succès." : "Client enregistré avec succès.");
    viderChampsClient();
    m_modeAjoutClient = false;
    m_modeModifClient = false;
    m_ligneModifClient = -1;
    m_idModifClient = -1;
    ui->cli_groupBox->setTitle("Fiche client");
}

void MainWindow::on_cli_pushButtonAnnuler_clicked()
{
    m_modeAjoutClient = false;
    m_modeModifClient = false;
    m_ligneModifClient = -1;
    viderChampsClient();
    ui->cli_groupBox->setTitle("Fiche client");
    m_idModifClient = -1;
}

void MainWindow::viderChampsClient()
{
    ui->cli_lineEditNom->clear();
    ui->cli_lineEditEmail->clear();
    ui->cli_lineEditTel->clear();
    ui->cli_lineEditPrenom->clear();
    if (m_cmbNiveauClient) m_cmbNiveauClient->setCurrentIndex(0);
    if (m_cmbStatutClient) m_cmbStatutClient->setCurrentIndex(0);
    ui->cli_lineEditNom->setFocus();
}

void MainWindow::on_cli_pushButton_4_clicked()
{
    const int row = ui->cli_tableWidget->currentRow();

    if (row < 0) {
        QMessageBox::warning(this, "Aucune sélection",
                             "Veuillez sélectionner un client dans le tableau.");
        return;
    }

    const QString nom = ui->cli_tableWidget->item(row, 1)->text() + " "
                        + ui->cli_tableWidget->item(row, 2)->text();

    QMessageBox::StandardButton rep = QMessageBox::question(
        this, "Confirmation",
        "Voulez-vous vraiment supprimer le client « " + nom + " » ?",
        QMessageBox::Yes | QMessageBox::No);

    if (rep != QMessageBox::Yes)
        return;

    const int id = ui->cli_tableWidget->item(row, 0)->text().mid(1).toInt();

    Client c(id);
    if (!c.supprimer()) {
        const QString err = c.derniereErreur();
        if (err.contains("ORA-02292"))
            QMessageBox::warning(this, "Suppression impossible",
                                 "Ce client est lié à un service (table PASSER).");
        else
            QMessageBox::critical(this, "Erreur", err);
        return;
    }

    chargerClients();                   // recharge aussi le m_diagrammeClient
    QMessageBox::information(this, "Succès", "Client supprimé.");
}

void MainWindow::rechercherClients(const QString &texte)
{
    const QString recherche = texte.trimmed().toLower();
    int visibles = 0;
    for (int r = 0; r < ui->cli_tableWidget->rowCount(); ++r) {
        bool trouve = recherche.isEmpty();   // champ vide : tout afficher

        // colonnes : 1 = nom, 2 = prénom, 3 = email
        const int colonnes[] = {1, 2, 3};
        for (int c : colonnes) {
            QTableWidgetItem *it = ui->cli_tableWidget->item(r, c);
            if (it && it->text().toLower().contains(recherche)) {
                trouve = true;
                break;
            }
        }

        ui->cli_tableWidget->setRowHidden(r, !trouve);
        if (trouve) ++visibles;
    }

    ui->cli_lblCount->setText(QString("%1 clients affichés sur %2")
                              .arg(visibles).arg(ui->cli_tableWidget->rowCount()));
}

void MainWindow::on_cli_pushButtonOuvrir_clicked()
{
    // infos du formulaire, sinon du client sélectionné dans le tableau
    QString nom   = ui->cli_lineEditNom->text().trimmed();
    QString email = ui->cli_lineEditEmail->text().trimmed();
    QString tel   = ui->cli_lineEditTel->text().trimmed();
    QString prenom = ui->cli_lineEditPrenom->text().trimmed();
    QString ref = (m_idModifClient > 0)                         // numero de client (ex. C005)
                      ? QString("C%1").arg(m_idModifClient, 3, 10, QChar('0'))
                      : QString("à attribuer");

    const int row = ui->cli_tableWidget->currentRow();
    if (nom.isEmpty() && row >= 0) {
        auto texte = [&](int c) {
            QTableWidgetItem *it = ui->cli_tableWidget->item(row, c);
            return it ? it->text() : QString();
        };
        nom    = texte(1);
        prenom = texte(2);
        email  = texte(3);
        tel    = texte(4);
        ref    = texte(0);
    }
    nom = (nom + " " + prenom).trimmed();

    if (nom.isEmpty()) {
        QMessageBox::warning(this, "Contrat",
                             "Remplissez le formulaire ou sélectionnez un client dans le tableau.");
        return;
    }

    const QString fichier = QFileDialog::getSaveFileName(
        this, "Enregistrer le contrat",
        "contrat_" + (ref.startsWith('C') ? ref : QString("nouveau")) + ".pdf", "Fichiers PDF (*.pdf)");
    if (fichier.isEmpty())
        return;

    const QString html = QString(R"HTML(
<body style="font-family:'Segoe UI','Arial',sans-serif; color:#1F3A4D; font-size:10pt;">

<table width="100%" cellpadding="18" cellspacing="0" bgcolor="#1F3A4D">
<tr>
  <td width="68%" bgcolor="#1F3A4D">
    <span style="font-size:22pt; font-weight:bold; color:#F5F1E8;">ATELIER VINTAGE COUTURE</span><br>
    <span style="font-size:9pt; color:#B39B6A;">ÉLÉGANCE &amp; TRADITION — GESTION DES SERVICES</span>
  </td>
  <td width="32%" align="right" bgcolor="#1F3A4D">
    <table cellpadding="9" cellspacing="0"><tr>
      <td bgcolor="#8B1E2D" align="center">
        <span style="font-size:11pt; font-weight:bold; color:#F5F1E8;">CONTRAT DE SERVICE</span>
      </td></tr></table>
  </td>
</tr>
</table>
<table width="100%" cellpadding="0" cellspacing="0"><tr><td bgcolor="#B39B6A" height="4"></td></tr></table>

<table width="100%" cellpadding="14" cellspacing="0" bgcolor="#F5F1E8"><tr><td>

<table width="58%" cellpadding="14" cellspacing="0" bgcolor="#FFFFFF" style="border:1px solid #D9CFB8;">
<tr><td>
  <table width="100%" cellpadding="0" cellspacing="0"><tr>
    <td><span style="font-size:13pt; font-weight:bold; color:#6B1424;">INFORMATIONS CLIENT</span></td>
    <td align="right"><span style="background-color:#F5F1E8; color:#1F3A4D; font-size:9pt;">&nbsp;Client Vérifié&nbsp;</span></td>
  </tr></table>
  <table width="100%" cellpadding="0" cellspacing="0"><tr><td bgcolor="#D9CFB8" height="1"></td></tr></table>
  <p style="margin-top:10px; line-height:170%;">
    Nom &amp; Prénom : <b>%2</b><br>
    Email : <b>%3</b><br>
    Téléphone : <b>%4</b><br>
    N° client : <b>%5</b>
  </p>
  <span style="font-size:8pt; color:#B39B6A;">Date du contrat : %1</span>
</td></tr>
</table>

<br>

<table width="100%" cellpadding="14" cellspacing="0" bgcolor="#FFFFFF" style="border:1px solid #D9CFB8;">
<tr><td>
  <span style="font-size:13pt; font-weight:bold; color:#6B1424;">CONDITIONS GÉNÉRALES D'EXÉCUTION</span>
  <table width="100%" cellpadding="0" cellspacing="0"><tr><td bgcolor="#D9CFB8" height="1"></td></tr></table>
  <p style="margin-top:10px; line-height:170%;">
    1. <b>Exactitude des informations :</b> Le client garantit la véracité des coordonnées transmises lors de la commande.<br>
    2. <b>Délais et Livraison :</b> L'atelier s'engage à respecter les délais de livraison spécifiés ci-dessus, sauf cas de force majeure.<br>
    3. <b>Politique d'acompte :</b> Tout acompte versé lors de la signature reste définitivement acquis à l'atelier en cas d'annulation.<br>
    4. <b>Garantie Qualité :</b> L'atelier garantit un travail d'artisanat conforme aux standards de la haute couture vintage.<br>
    5. <b>Programme de fidélité :</b> Le niveau de fidélité (Bronze, Argent, Or) est strictement personnel et non cessible à un tiers.
  </p>
</td></tr>
</table>

<br>

<table width="100%" cellpadding="0" cellspacing="12">
<tr>
  <td width="50%" bgcolor="#FFFFFF" style="border:1px solid #D9CFB8;">
    <table width="100%" cellpadding="14" cellspacing="0"><tr><td align="center">
      <b>Signature &amp; Bon pour accord Client</b>
      <br><br>
      <span style="color:#B39B6A;">- - - - - - - - - - - - - - - - - - - - - - - -</span><br>
      <span style="font-size:8pt;">Nom : %2</span>
      <br><br><br>
    </td></tr></table>
  </td>
  <td width="50%" bgcolor="#FFFFFF" style="border:1px solid #D9CFB8;">
    <table width="100%" cellpadding="14" cellspacing="0"><tr><td align="center">
      <b>Pour l'Atelier Vintage Couture</b>
      <br><br>
      <span style="color:#B39B6A;">- - - - - - - - - - - - - - - - - - - - - - - -</span><br>
      <span style="font-size:8pt;">Cachet et signature autorisée</span>
      <br><br><br>
    </td></tr></table>
  </td>
</tr>
</table>

</td></tr></table>
</body>
)HTML")
                             .arg(QDate::currentDate().toString("dd/MM/yyyy"),
                                  nom.toHtmlEscaped(), email.toHtmlEscaped(),
                                  tel.toHtmlEscaped(), ref.toHtmlEscaped());

    QPdfWriter pdf(fichier);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
    pdf.setResolution(96);

    QTextDocument doc;
    doc.setHtml(html);
    doc.setPageSize(QSizeF(pdf.width(), pdf.height()));

    // fond crème sur toute la page
    QTextFrameFormat ff = doc.rootFrame()->frameFormat();
    ff.setBackground(QColor("#F5F1E8"));
    ff.setMargin(0);
    doc.rootFrame()->setFrameFormat(ff);

    // échelle : si le contenu dépasse la page, on le réduit pour tenir sur 1 page
    const qreal hauteurDoc  = doc.size().height();
    const qreal hauteurPage = pdf.height();
    qreal echelle = 1.0;
    if (hauteurDoc > hauteurPage)
        echelle = hauteurPage / hauteurDoc;

    QPainter painter(&pdf);
    painter.fillRect(QRectF(0, 0, pdf.width(), pdf.height()), QColor("#F5F1E8"));
    painter.scale(echelle, echelle);
    doc.drawContents(&painter);
    painter.end();

    QDesktopServices::openUrl(QUrl::fromLocalFile(fichier));
}

void MainWindow::on_cli_pushButton_6_clicked()
{
    // infos du formulaire, sinon du client sélectionné dans le tableau
    QString nom = ui->cli_lineEditNom->text().trimmed();
    QString prenom = ui->cli_lineEditPrenom->text().trimmed();
    QString ref = (m_idModifClient > 0)                         // numero de client (ex. C005)
                      ? QString("C%1").arg(m_idModifClient, 3, 10, QChar('0'))
                      : QString("à attribuer");

    const int row = ui->cli_tableWidget->currentRow();
    if (nom.isEmpty() && row >= 0) {
        QTableWidgetItem *n = ui->cli_tableWidget->item(row, 1);
        QTableWidgetItem *p = ui->cli_tableWidget->item(row, 2);
        QTableWidgetItem *r = ui->cli_tableWidget->item(row, 0);
        nom    = n ? n->text() : QString();
        prenom = p ? p->text() : QString();
        ref    = r ? r->text() : ref;
    }
    nom = (nom + " " + prenom).trimmed();

    if (nom.isEmpty()) {
        QMessageBox::warning(this, "Reçu",
                             "Remplissez le formulaire ou sélectionnez un client dans le tableau.");
        return;
    }

    // montant
    bool ok = false;
    const double montant = QInputDialog::getDouble(
        this, "Reçu de paiement", "Montant payé (DT) :",
        0.0, 0.0, 1000000.0, 3, &ok);
    if (!ok || montant <= 0) {
        if (ok)
            QMessageBox::warning(this, "Reçu", "Le montant doit être supérieur à 0.");
        return;
    }

    // mode de paiement
    const QStringList modes = {"Espèces", "Carte bancaire", "Chèque", "Virement"};
    const QString mode = QInputDialog::getItem(
        this, "Reçu de paiement", "Mode de paiement :", modes, 0, false, &ok);
    if (!ok)
        return;

    const QString fichier = QFileDialog::getSaveFileName(
        this, "Enregistrer le reçu",
        "recu_" + (ref.startsWith('C') ? ref : QString("nouveau")) + ".pdf", "Fichiers PDF (*.pdf)");
    if (fichier.isEmpty())
        return;

    const QString numero = "RC-" + QDate::currentDate().toString("yyyyMMdd")
                           + "-" + (ref.startsWith('C') ? ref : QString("000"));

    const QString html = QString(R"HTML(
<body style="font-family:'Segoe UI','Arial',sans-serif; color:#1F3A4D; font-size:10pt;">

<table width="100%" cellpadding="18" cellspacing="0" bgcolor="#1F3A4D">
<tr>
  <td width="68%" bgcolor="#1F3A4D">
    <span style="font-size:22pt; font-weight:bold; color:#F5F1E8;">ATELIER VINTAGE COUTURE</span><br>
    <span style="font-size:9pt; color:#B39B6A;">ÉLÉGANCE &amp; TRADITION — GESTION DES SERVICES</span>
  </td>
  <td width="32%" align="right" bgcolor="#1F3A4D">
    <table cellpadding="9" cellspacing="0"><tr>
      <td bgcolor="#8B1E2D" align="center">
        <span style="font-size:11pt; font-weight:bold; color:#F5F1E8;">REÇU DE PAIEMENT</span>
      </td></tr></table>
  </td>
</tr>
</table>
<table width="100%" cellpadding="0" cellspacing="0"><tr><td bgcolor="#B39B6A" height="4"></td></tr></table>

<table width="100%" cellpadding="14" cellspacing="0" bgcolor="#F5F1E8"><tr><td>

<table width="100%" cellpadding="14" cellspacing="0" bgcolor="#FFFFFF" style="border:1px solid #D9CFB8;">
<tr><td>
  <table width="100%" cellpadding="0" cellspacing="0"><tr>
    <td><span style="font-size:13pt; font-weight:bold; color:#6B1424;">DÉTAILS DU REÇU</span></td>
    <td align="right"><span style="font-size:9pt; color:#1F3A4D;">N° %2</span></td>
  </tr></table>
  <table width="100%" cellpadding="0" cellspacing="0"><tr><td bgcolor="#D9CFB8" height="1"></td></tr></table>
  <p style="margin-top:10px; line-height:170%;">
    Date : <b>%1</b><br>
    Reçu de : <b>%3</b><br>
    N° client : <b>%4</b>
  </p>
</td></tr>
</table>

<br>

<table width="100%" cellpadding="14" cellspacing="0" bgcolor="#FFFFFF" style="border:1px solid #D9CFB8;">
<tr><td>
  <span style="font-size:13pt; font-weight:bold; color:#6B1424;">PAIEMENT</span>
  <table width="100%" cellpadding="0" cellspacing="0"><tr><td bgcolor="#D9CFB8" height="1"></td></tr></table>
  <br>
  <table width="100%" cellpadding="10" cellspacing="0">
    <tr>
      <td width="40%" bgcolor="#F5F1E8"><b>Mode de paiement</b></td>
      <td bgcolor="#F5F1E8">%6</td>
    </tr>
    <tr>
      <td bgcolor="#1F3A4D"><span style="color:#F5F1E8;"><b>MONTANT PAYÉ</b></span></td>
      <td bgcolor="#1F3A4D" align="right"><span style="font-size:16pt; font-weight:bold; color:#B39B6A;">%5</span></td>
    </tr>
  </table>
</td></tr>
</table>

<br>

<table width="100%" cellpadding="0" cellspacing="12">
<tr>
  <td width="50%">&nbsp;</td>
  <td width="50%" bgcolor="#FFFFFF" style="border:1px solid #D9CFB8;">
    <table width="100%" cellpadding="14" cellspacing="0"><tr><td align="center">
      <b>Pour l'Atelier Vintage Couture</b>
      <br><br>
      <span style="color:#B39B6A;">- - - - - - - - - - - - - - - - - - - - - - - -</span><br>
      <span style="font-size:8pt;">Cachet et signature autorisée</span>
    </td></tr></table>
  </td>
</tr>
</table>

<p align="center" style="font-size:8pt; color:#B39B6A;">Merci de votre confiance. Ce reçu fait foi de paiement.</p>

</td></tr></table>
</body>
)HTML")
                             .arg(QDate::currentDate().toString("dd/MM/yyyy"),
                                  numero,
                                  nom.toHtmlEscaped(),
                                  ref.toHtmlEscaped(),
                                  QString::number(montant, 'f', 3) + " DT",
                                  mode.toHtmlEscaped());

    QPdfWriter pdf(fichier);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
    pdf.setResolution(96);

    QTextDocument doc;
    doc.setHtml(html);
    doc.setPageSize(QSizeF(pdf.width(), pdf.height()));

    QTextFrameFormat ff = doc.rootFrame()->frameFormat();
    ff.setBackground(QColor("#F5F1E8"));
    ff.setMargin(0);
    doc.rootFrame()->setFrameFormat(ff);

    const qreal hauteurDoc  = doc.size().height();
    const qreal hauteurPage = pdf.height();
    qreal echelle = 1.0;
    if (hauteurDoc > hauteurPage)
        echelle = hauteurPage / hauteurDoc;

    QPainter painter(&pdf);
    painter.fillRect(QRectF(0, 0, pdf.width(), pdf.height()), QColor("#F5F1E8"));
    painter.scale(echelle, echelle);
    doc.drawContents(&painter);
    painter.end();

    QDesktopServices::openUrl(QUrl::fromLocalFile(fichier));
}

void MainWindow::onDeconnexionClientClicked()
{
    QMessageBox::StandardButton rep = QMessageBox::question(
        this, "Déconnexion",
        "Voulez-vous vraiment vous déconnecter ?",
        QMessageBox::Yes | QMessageBox::No);

    if (rep == QMessageBox::Yes)
        emit deconnexionDemandee();      // main.cpp ferme la fenêtre et rouvre l'écran de connexion
}

void MainWindow::onAjouterClientClicked()
{
    m_modeModifClient = false;
    m_ligneModifClient = -1;
    m_modeAjoutClient = true;
    viderChampsClient();                       // vide les champs + focus sur "nom et prenom"
    ui->cli_tableWidget->clearSelection();   // désélectionne la ligne du tableau

    ui->cli_groupBox->setTitle("Fiche client  (nouveau)");
    m_idModifClient = -1;
}

void MainWindow::onModifierClientClicked()
{
    const int row = ui->cli_tableWidget->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "Aucune sélection",
                             "Veuillez sélectionner un client dans le tableau.");
        return;
    }

    auto texte = [&](int c) {
        QTableWidgetItem *it = ui->cli_tableWidget->item(row, c);
        return it ? it->text() : QString();
    };

    // remplir la fiche avec les coordonnées du client
    ui->cli_lineEditNom->setText(texte(1));
    ui->cli_lineEditPrenom->setText(texte(2));
    ui->cli_lineEditEmail->setText(texte(3));
    ui->cli_lineEditTel->setText(texte(4));
    const int iNiveau = m_cmbNiveauClient->findText(texte(5), Qt::MatchFixedString);
    const int iStatut = m_cmbStatutClient->findText(texte(6), Qt::MatchFixedString);
    m_cmbNiveauClient->setCurrentIndex(iNiveau >= 0 ? iNiveau : 0);
    m_cmbStatutClient->setCurrentIndex(iStatut >= 0 ? iStatut : 0);

    m_modeAjoutClient = false;
    m_modeModifClient = true;
    m_ligneModifClient = row;
    m_idModifClient = texte(0).mid(1).toInt();   // l'id du client, ex. "C005" -> 5

    ui->cli_groupBox->setTitle("Fiche client  " + texte(0) + "  (modification)");
    ui->cli_lineEditNom->setFocus();
}

void MainWindow::majDiagrammeClient()
{
    const QStringList niveaux = Client::niveauxAutorises();      // Bronze, Argent, Or
    QVector<int> comptes(niveaux.size(), 0);
    for (int r = 0; r < ui->cli_tableWidget->rowCount(); ++r) {
        QTableWidgetItem *it = ui->cli_tableWidget->item(r, 5);
        if (it)
            comptes[rangNiveau(it->text()) - 1]++;
    }

    int sel = -1;
    const int row = ui->cli_tableWidget->currentRow();
    if (row >= 0 && ui->cli_tableWidget->item(row, 5))
        sel = rangNiveau(ui->cli_tableWidget->item(row, 5)->text()) - 1;

    m_diagrammeClient->setDonnees(comptes, sel, niveaux);
}

void DiagrammeWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    QStringList etiquettes = noms;                      // noms des barres (ex. Bronze, Argent, Or)
    while (etiquettes.size() < comptes.size())
        etiquettes << QString::number(etiquettes.size() + 1);
    int maxVal = 4;
    for (int v : comptes) maxVal = qMax(maxVal, v);

    const int margeG = 30, margeB = 25, margeH = 10, margeD = 10;
    const QRect zone(margeG, margeH, width() - margeG - margeD,
                     height() - margeH - margeB);

    // lignes de repère
    p.setPen(ThemeGlobal::trait("#D9CFB8"));
    for (int i = 0; i <= 4; ++i) {
        const int y = zone.bottom() - i * zone.height() / 4;
        p.drawLine(zone.left(), y, zone.right(), y);
        p.setPen(ThemeGlobal::texte("#1F3A4D"));
        p.drawText(0, y - 8, margeG - 5, 16, Qt::AlignRight | Qt::AlignVCenter,
                   QString::number(i * maxVal / 4));
        p.setPen(ThemeGlobal::trait("#D9CFB8"));
    }

    // barres
    const int n = comptes.size();
    const int largeurCase = zone.width() / n;
    const int largeurBarre = largeurCase * 6 / 10;

    for (int i = 0; i < n; ++i) {
        const int h = comptes[i] * zone.height() / maxVal;
        const QRect barre(zone.left() + i * largeurCase + (largeurCase - largeurBarre) / 2,
                          zone.bottom() - h, largeurBarre, h);
        p.setPen(Qt::NoPen);
        p.setBrush(ThemeGlobal::texte(i == trancheSel ? "#8B1E2D" : "#1F3A4D"));
        p.drawRoundedRect(barre, 3, 3);

        p.setPen(ThemeGlobal::texte("#1F3A4D"));
        p.drawText(barre.left() - 10, barre.top() - 16, largeurBarre + 20, 14,
                   Qt::AlignCenter, QString::number(comptes[i]));
        p.drawText(zone.left() + i * largeurCase, zone.bottom() + 4, largeurCase, 16,
                   Qt::AlignCenter, etiquettes[i]);
    }
}

void MainWindow::trierClients()
{
    for (int r = 0; r < ui->cli_tableWidget->rowCount(); ++r) {
        QTableWidgetItem *in = ui->cli_tableWidget->item(r, 5);
        if (!in) continue;

        ItemTri *n = new ItemTri(in->text());
        n->setData(Qt::UserRole, rangNiveau(in->text()));
        ui->cli_tableWidget->setItem(r, 5, n);
    }

    const bool parNiveau = ui->cli_comboBox->currentText().toLower().contains("niveau");
    if (parNiveau)
        ui->cli_tableWidget->sortItems(5, Qt::DescendingOrder);   // Or, Argent, Bronze
    else
        ui->cli_tableWidget->sortItems(1, Qt::AscendingOrder);    // par nom
    ui->cli_tableWidget->scrollToTop();
    colorerNiveaux(ui->cli_tableWidget);
}

void MainWindow::chargerClients()
{
    ui->cli_tableWidget->setRowCount(0);

    QSqlQuery q;
    if (!Client::afficher(q))  {
        QMessageBox::critical(this, "Base de données", q.lastError().text());
        return;
    }

    while (q.next()) {
        const int r = ui->cli_tableWidget->rowCount();
        ui->cli_tableWidget->insertRow(r);

        ui->cli_tableWidget->setItem(r, 0, new QTableWidgetItem(
                                           QString("C%1").arg(q.value(0).toInt(), 3, 10, QChar('0'))));
        ui->cli_tableWidget->setItem(r, 1, new QTableWidgetItem(q.value(1).toString()));
        ui->cli_tableWidget->setItem(r, 2, new QTableWidgetItem(q.value(2).toString()));
        ui->cli_tableWidget->setItem(r, 3, new QTableWidgetItem(q.value(3).toString()));
        ui->cli_tableWidget->setItem(r, 4, new QTableWidgetItem(q.value(4).toString()));

        const QString niv = q.value(5).toString();
        auto *in = new ItemTri(niv);
        in->setData(Qt::UserRole, rangNiveau(niv));
        ui->cli_tableWidget->setItem(r, 5, in);

        const QString statut = q.value(6).toString();
        auto *is = new QTableWidgetItem(statut);
        is->setForeground(QColor(statut.compare("Actif", Qt::CaseInsensitive) == 0 ? "#2E7D4F" : "#7A8791"));
        ui->cli_tableWidget->setItem(r, 6, is);
    }
    colorerNiveaux(ui->cli_tableWidget);
    const int total = ui->cli_tableWidget->rowCount();
    ui->cli_lblCount->setText(QString("%1 clients affichés sur %2").arg(total).arg(total));
    //trierClients();                                           // réapplique le tri choisi
    //rechercherClients(ui->cli_lineEditRecherche->text());         // réapplique le filtre
    majDiagrammeClient();
}

void MainWindow::exporterListeClientsPdf()
{
    // lignes visibles du tableau (respecte la recherche et le tri)
    QString lignes;
    int nb = 0;
    for (int r = 0; r < ui->cli_tableWidget->rowCount(); ++r) {
        if (ui->cli_tableWidget->isRowHidden(r))
            continue;

        auto txt = [&](int c) {
            QTableWidgetItem *it = ui->cli_tableWidget->item(r, c);
            return it ? it->text().toHtmlEscaped() : QString();
        };

        const QString niv = txt(5).toLower();
        QString fond = "#F4D9C2", couleur = "#8A4B1F";            // bronze
        if (niv == "or")          { fond = "#F7E3A1"; couleur = "#8A6D1F"; }
        else if (niv == "argent") { fond = "#E4E7EB"; couleur = "#4A5560"; }

        const QString fondLigne = (nb % 2 == 0) ? "#FFFFFF" : "#FAF6EC";

        lignes += "<tr bgcolor=\"" + fondLigne + "\">";
        for (int c = 0; c < 5; ++c)
            lignes += "<td>" + txt(c) + "</td>";
        lignes += "<td align=\"center\" bgcolor=\"" + fond + "\">"
                  "<span style=\"color:" + couleur + ";\"><b>" + txt(5) + "</b></span></td>";
        lignes += "<td>" + txt(6) + "</td></tr>";
        ++nb;
    }

    if (nb == 0) {
        QMessageBox::warning(this, "Export PDF", "Aucun client à exporter.");
        return;
    }

    const QString fichier = QFileDialog::getSaveFileName(
        this, "Enregistrer la liste des clients",
        "liste_clients_" + QDate::currentDate().toString("yyyyMMdd") + ".pdf",
        "Fichiers PDF (*.pdf)");
    if (fichier.isEmpty())
        return;

    QString html = R"HTML(
<body style="font-family:'Segoe UI','Arial',sans-serif; color:#1F3A4D; font-size:10pt;">

<table width="100%" cellpadding="18" cellspacing="0" bgcolor="#1F3A4D">
<tr>
  <td width="68%" bgcolor="#1F3A4D">
    <span style="font-size:22pt; font-weight:bold; color:#F5F1E8;">ATELIER VINTAGE COUTURE</span><br>
    <span style="font-size:9pt; color:#B39B6A;">ÉLÉGANCE &amp; TRADITION — GESTION DES SERVICES</span>
  </td>
  <td width="32%" align="right" bgcolor="#1F3A4D">
    <table cellpadding="9" cellspacing="0"><tr>
      <td bgcolor="#8B1E2D" align="center">
        <span style="font-size:11pt; font-weight:bold; color:#F5F1E8;">LISTE DES CLIENTS</span>
      </td></tr></table>
  </td>
</tr>
</table>
<table width="100%" cellpadding="0" cellspacing="0"><tr><td bgcolor="#B39B6A" height="4"></td></tr></table>

<table width="100%" cellpadding="14" cellspacing="0" bgcolor="#F5F1E8"><tr><td>

<table width="100%" cellpadding="14" cellspacing="0" bgcolor="#FFFFFF" style="border:1px solid #D9CFB8;">
<tr><td>
  <table width="100%" cellpadding="0" cellspacing="0"><tr>
    <td><span style="font-size:13pt; font-weight:bold; color:#6B1424;">FICHIER CLIENTÈLE</span></td>
    <td align="right"><span style="font-size:9pt; color:#1F3A4D;">)HTML";

    html += QDate::currentDate().toString("dd/MM/yyyy")
            + " — " + QString::number(nb) + " client(s)</span></td>";

    html += R"HTML(
  </tr></table>
  <table width="100%" cellpadding="0" cellspacing="0"><tr><td bgcolor="#D9CFB8" height="1"></td></tr></table>
  <br>
  <table width="100%" cellpadding="6" cellspacing="0">
    <tr bgcolor="#1F3A4D">
      <td><span style="color:#F5F1E8;"><b>ID</b></span></td>
      <td><span style="color:#F5F1E8;"><b>Nom</b></span></td>
      <td><span style="color:#F5F1E8;"><b>Prénom</b></span></td>
      <td><span style="color:#F5F1E8;"><b>Email</b></span></td>
      <td><span style="color:#F5F1E8;"><b>Téléphone</b></span></td>
      <td align="center"><span style="color:#F5F1E8;"><b>Niveau</b></span></td>
      <td><span style="color:#F5F1E8;"><b>Statut</b></span></td>
    </tr>
)HTML";

    html += lignes;

    html += R"HTML(
  </table>
</td></tr>
</table>

<p align="center" style="font-size:8pt; color:#B39B6A;">Atelier Vintage Couture — Document généré automatiquement.</p>

</td></tr></table>
</body>
)HTML";

    QPdfWriter pdf(fichier);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
    pdf.setResolution(96);

    QTextDocument doc;
    doc.setHtml(html);

    QTextFrameFormat ff = doc.rootFrame()->frameFormat();
    ff.setBackground(QColor("#F5F1E8"));
    ff.setMargin(0);
    doc.rootFrame()->setFrameFormat(ff);

    doc.print(&pdf);        // gère aussi plusieurs pages si la liste est longue

    QDesktopServices::openUrl(QUrl::fromLocalFile(fichier));
}

void MainWindow::activerMenuClient(QPushButton *)
{
    // Le menu latéral est le menu commun à tous les modules (appliquerSidebarAtelier) : le bouton actif est
    // fixé à la construction. On ne le restylise plus ici, sinon la surbrillance restait sur le dernier
    // bouton cliqué au lieu de « Clients » quand on revenait sur la page.
}

void MainWindow::collecterGeometriesClient(QWidget *parent)
{
    for (QObject *o : parent->children()) {
        QWidget *w = qobject_cast<QWidget*>(o);
        if (!w || w->isWindow())
            continue;

        m_geomOrigClient.insert(w, w->geometry());

        // on descend seulement dans les simples conteneurs
        const QString classe = w->metaObject()->className();
        if (classe == "QWidget" || classe == "QFrame" || classe == "QGroupBox")
            collecterGeometriesClient(w);
    }
}

// UNE SEULE version de appliquerEchelleClient (géométrie + polices)
void MainWindow::appliquerEchelleClient()
{
    static QHash<QWidget*, qreal> fontOrig;
    if (m_baseSizeClient.isEmpty() || m_geomOrigClient.isEmpty())
        return;

    const QSize s = ui->PClient->size();
    const qreal sx = qreal(s.width())  / m_baseSizeClient.width();
    const qreal sy = qreal(s.height()) / m_baseSizeClient.height();
    const qreal sf = qMin(sx, sy);                       // échelle des polices

    for (auto it = m_geomOrigClient.cbegin(); it != m_geomOrigClient.cend(); ++it) {
        QWidget *w = it.key();
        const QRect &g = it.value();
        w->setGeometry(qRound(g.x() * sx), qRound(g.y() * sy),
                       qRound(g.width() * sx), qRound(g.height() * sy));

        if (!fontOrig.contains(w))
            fontOrig.insert(w, w->font().pointSizeF());
        if (fontOrig[w] > 0) {
            QFont f = w->font();
            f.setPointSizeF(fontOrig[w] * sf);
            w->setFont(f);
        }
    }
}
// === FIN MODULE CLIENT ===


// ====================================================================================
// === MODULE ARTICLE ===   (Aziz)
// ====================================================================================
// Donnees : table Oracle ARTICLE, via la classe entite Article (Articles/article.h/.cpp).
// Cette zone ne contient AUCUNE requete SQL. L'interface (onglets Catalogue / Statistiques /
// Estimation et certificat) est le widget Art::ModuleArticles du dossier Articles/ : il est
// place dans la page PArticle, a cote du menu lateral dessine dans Qt Designer.
void MainWindow::initialiserModuleArticle()
{
    ui->PArticle->setAutoFillBackground(false);
    ui->PArticle->setStyleSheet(ui->PArticle->styleSheet() +
        "QWidget#PArticle{background:transparent;} QFrame#contentFrameArt{background:transparent;}");
    new FondImage(ui->PArticle, chargerFondService(), 45, 3, 30);
    const QString name = m_employeConnecte.prenom() + " " + m_employeConnecte.nom();
    const QString role = m_employeConnecte.poste();
    appliquerSidebarAtelier(ui->sidebarArt, ui->lblLogoArt, ui->lblUserNameArt, ui->lblUserRoleArt,
                            ui->btnNavDeconnexionArt,
                            {{ui->btnNavServicesArt, {"Services", "⚙️"}},
                             {ui->btnNavClientsArt, {"Clients", "👥"}},
                             {ui->btnNavEmployesArt, {"Employés", "👤"}},
                             {ui->btnNavMatieresArt, {"Matières premières", "🧵"}},
                             {ui->btnNavArticlesArt, {"Articles", "👗"}},
                             {ui->btnNavEvenementsArt, {"Événements", "🗓️"}}},
                            ui->btnNavArticlesArt, name, role);
    // le widget du module est cree au premier affichage de la page (voir ouvrirModuleArticle)
}

void MainWindow::ouvrirModuleArticle()
{
    if (!m_moduleArticles) {
        m_moduleArticles = new Art::ModuleArticles(ui->contentFrameArt);
        m_moduleArticles->setStyleSheet(m_moduleArticles->styleSheet() +
            "QWidget#artRoot,QWidget#artPage,QWidget#artScrollInner{background:transparent;}"
            "QScrollArea#artScroll{background:transparent;}");
        ui->contentLayoutArt->addWidget(m_moduleArticles);
        m_moduleArticles->charger();      // premiere lecture de la table Oracle
        return;
    }
    m_moduleArticles->rafraichir();       // relit la table (modifications faites depuis un autre poste)
}

// Deconnexion (bouton du menu lateral) : confirmation puis retour a l'ecran de connexion
void MainWindow::onDeconnexionArticleClicked()
{
    QMessageBox::StandardButton rep = QMessageBox::question(
        this, "Déconnexion",
        "Voulez-vous vraiment vous déconnecter ?",
        QMessageBox::Yes | QMessageBox::No);

    if (rep == QMessageBox::Yes)
        emit deconnexionDemandee();      // main.cpp ferme la fenêtre et rouvre l'écran de connexion
}
// === FIN MODULE ARTICLE ===


// ====================================================================================
// === MODULE MATIERE PREMIERE ===   (Ahmed)
// ====================================================================================
// Donnees : table Oracle MATIERE_PREMIERE, via la classe entite Matiere (Matieres/matiere.h/.cpp).
// Cette zone ne contient AUCUNE requete SQL. L'interface (onglets Tableau de bord / Matieres
// premieres / Mouvements de stock) est le widget Mat::ModuleMatieres du dossier Matieres/ : il est
// place dans la page PMatiere, a cote du menu lateral dessine dans Qt Designer.
void MainWindow::initialiserModuleMatiere()
{
    const QString name = m_employeConnecte.prenom() + " " + m_employeConnecte.nom();
    const QString role = m_employeConnecte.poste();
    appliquerSidebarAtelier(ui->sidebarMat, ui->lblLogoMat, ui->lblUserNameMat, ui->lblUserRoleMat,
                            ui->btnNavDeconnexionMat,
                            {{ui->btnNavServicesMat, {"Services", "⚙️"}},
                             {ui->btnNavClientsMat, {"Clients", "👥"}},
                             {ui->btnNavEmployesMat, {"Employés", "👤"}},
                             {ui->btnNavMatieresMat, {"Matières premières", "🧵"}},
                             {ui->btnNavArticlesMat, {"Articles", "👗"}},
                             {ui->btnNavEvenementsMat, {"Événements", "🗓️"}}},
                            ui->btnNavMatieresMat, name, role);
}
void MainWindow::ouvrirModuleMatiere()
{
    if (!m_materialsStandaloneWindow) {
        m_materialsStandaloneWindow = new MaterialsStandaloneWindow(QString(), this, true);
        // même photo de fond que les autres modules (la fenêtre du module ne dessine plus la sienne)
        QWidget *vueMatiere = m_materialsStandaloneWindow->embeddedView();
        vueMatiere->setProperty("fondExterne", true);
        new FondImage(vueMatiere, chargerFondService(), 45, 3, 30);
        ui->contentLayoutMat->addWidget(vueMatiere);
        connect(m_materialsStandaloneWindow, &MaterialsStandaloneWindow::notificationActivated, this, [this] {
            ui->SWSmartStitch->setCurrentIndex(PageMatiere);
            QTimer::singleShot(0, this, [this] {
                if (m_materialsStandaloneWindow)
                    m_materialsStandaloneWindow->showNotifications();
            });
        });
    }
    m_materialsStandaloneWindow->showPage(1); // relit/affiche la page MatiÃ¨res premiÃ¨res dans la coque partagÃ©e
}

// Deconnexion (bouton du menu lateral) : confirmation puis retour a l'ecran de connexion
void MainWindow::onDeconnexionMatiereClicked()
{
    QMessageBox::StandardButton rep = QMessageBox::question(
        this, "Déconnexion",
        "Voulez-vous vraiment vous déconnecter ?",
        QMessageBox::Yes | QMessageBox::No);

    if (rep == QMessageBox::Yes)
        emit deconnexionDemandee();      // main.cpp ferme la fenêtre et rouvre l'écran de connexion
}
// === FIN MODULE MATIERE PREMIERE ===


// ====================================================================================
// === MODULE EVENEMENT ===   (Melek : ex-projet GEvents, version "fond Atelier")
// ====================================================================================
// Donnees : tables Oracle EVENEMENT et CLIENT, via la classe Evenement (Evenements/evenement.h/.cpp)
// et la classe Client du module Clients (ajout / modification / suppression d'un client).
// Cette zone ne contient AUCUNE requete SQL : elle affiche et saisit, les classes font le reste.
// Fichiers du module : Evenements/ (evenement, posterservice = affiche IA, appdialogs = fenetres,
// themeswitch = interrupteur clair / sombre, fond_atelier.jpg = photo de fond).
namespace {

const QStringList kTypesEvenement = Evenement::typesAutorises();
const char *kFormatDateEvenement = "yyyy-MM-dd";   // affichage de la date dans le tableau

// Nom de l'evenement : uniquement des lettres (accents compris), espaces, apostrophe et tiret
const QString kRegexNomEvenement = QStringLiteral("^[\\p{L}\\s'’\\-]*$");
bool nomEvenementValide(const QString &t)
{
    return QRegularExpression(kRegexNomEvenement).match(t).hasMatch();
}

// clé utilisée par le QSS : QLabel[badge="programme"] { ... }
QString cleBadgeEvenement(const QString &statut)
{
    static const QHash<QString, QString> map = {
        { "Planifié", "planifie" }, { "Programmé", "programme" },
        { "Terminé", "termine" },   { "Annulé", "annule" }
    };
    return map.value(statut, "termine");
}

// ----------------------------------------------------------------------
//  Thème sombre : la feuille de style claire de la page est convertie couleur
//  par couleur (selon la propriété : fond, texte, bordure, sélection).
// ----------------------------------------------------------------------
QString remplacerHexEvenement(const QString &value, const QHash<QString, QString> &map)
{
    static const QRegularExpression hex(QStringLiteral("#[0-9a-fA-F]{6}"));
    QString out;
    int last = 0;
    for (auto it = hex.globalMatch(value); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        out += value.mid(last, m.capturedStart() - last);
        out += map.value(m.captured().toLower(), m.captured());
        last = m.capturedEnd();
    }
    return out + value.mid(last);
}

QString styleSombreEvenement(const QString &clair)
{
    static const QHash<QString, QString> bg = {
        { "#f5f1e8", "#111823" }, { "#ffffff", "#1a2433" }, { "#fffdf9", "#1a2433" }, { "#fbf8f1", "#1e2a3a" },
        { "#efe6d6", "#263447" }, { "#eef1f4", "#243349" }, { "#dde3e9", "#2b4468" },
        { "#f4dfe2", "#2b4468" }, { "#fbeeef", "#3a2226" }, { "#c9bfa8", "#44546a" },
        { "#e6dfcc", "#263447" },
        { "#dcebdd", "#1f4d33" }, { "#dde5ec", "#1f3f66" }, { "#f3e8cf", "#5a4a14" },
        { "#f6dfcb", "#5e3a22" }, { "#e9e5da", "#3a4452" }, { "#f8e0dd", "#4a2326" } };
    static const QHash<QString, QString> selBg = {
        { "#f4dfe2", "#2b4468" }, { "#1f3a4d", "#2f5f9a" } };
    static const QHash<QString, QString> text = {
        { "#1f3a4d", "#8fb8e8" }, { "#1f2933", "#e3e9f0" }, { "#5f707d", "#8a97a6" },
        { "#2e7d32", "#7fd9a0" }, { "#7a5f1e", "#f0cf6a" }, { "#a5521a", "#f5b184" },
        { "#8a8375", "#5b6776" }, { "#c0392b", "#ff7a6b" }, { "#8b1e2d", "#ff7a6b" } };
    static const QHash<QString, QString> selText = {
        { "#1f3a4d", "#e3e9f0" }, { "#1f2933", "#e3e9f0" } };
    static const QHash<QString, QString> border = {
        { "#1f3a4d", "#5f8fc9" }, { "#cdbf9f", "#344258" }, { "#eadfd0", "#2a3647" },
        { "#dccfb0", "#2a3647" }, { "#ece4d0", "#243041" }, { "#e6dfcc", "#2a3647" } };

    static const QRegularExpression decl(QStringLiteral("(?<![\\w-])([a-z-]+)(\\s*:\\s*)([^;{}]*)"));
    QString out;
    int last = 0;
    for (auto it = decl.globalMatch(clair); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const QString prop = m.captured(1);
        const QHash<QString, QString> *map = nullptr;
        if (prop == "background" || prop == "background-color" || prop == "alternate-background-color")
            map = &bg;
        else if (prop == "selection-background-color") map = &selBg;
        else if (prop == "color")                      map = &text;
        else if (prop == "selection-color")            map = &selText;
        else if (prop.startsWith("border"))            map = &border;
        if (!map)
            continue;
        out += clair.mid(last, m.capturedStart(3) - last);
        out += remplacerHexEvenement(m.captured(3), *map);
        last = m.capturedEnd(3);
    }
    out += clair.mid(last);

    // boîtes de dialogue du module, info-bulles, barres du graphique
    out += QStringLiteral(
        "\nQDialog, QMessageBox { background: #1a2433; }"
        "\nQCalendarWidget QAbstractItemView { alternate-background-color: #1e2a3a; }"
        "\nQScrollArea#scrollRightEvt, QScrollArea#scrollRightEvt > QWidget, QWidget#scrollContentsEvt { background: transparent; }"
        "\nQToolTip { background: #1a2433; color: #e3e9f0; border: 1px solid #344258; }"
        "\nQProgressBar::chunk { background: #4f8fd6; border-radius: 4px; }"
        "\nQPushButton#btnSupprimerEvt, QPushButton#btnSupprimerClientEvt { border: 1px solid #e0584a; }"
        "\nQPushButton#btnSupprimerEvt:hover, QPushButton#btnSupprimerClientEvt:hover { background: #3a2226; }"
        "\nQFrame#cardAVenirEvt { border-left: 4px solid #d0495b; }"
        "\nQFrame#cardProgrammeEvt { border-left: 4px solid #6fb184; }"
        "\nQFrame#cardPlanifieEvt { border-left: 4px solid #d9b36b; }\n");
    return out;
}

// nom de fichier sûr : lettres / chiffres, le reste devient « _ »
QString nomFichierSurEvenement(const QString &s)
{
    QString r = s.simplified();
    r.replace(QRegularExpression(QStringLiteral("[^\\p{L}\\p{N}]+")), QStringLiteral("_"));
    while (r.startsWith('_')) r.remove(0, 1);
    while (r.endsWith('_'))   r.chop(1);
    return r.isEmpty() ? QStringLiteral("Client") : r;
}

// dossier « Téléchargements » du PC, sans écraser un fichier existant
QString cheminTelechargementEvenement(const QString &nomBase)
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (dir.isEmpty())
        dir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    QDir().mkpath(dir);
    QString path = QDir(dir).filePath(nomBase + ".pdf");
    for (int i = 1; QFileInfo::exists(path); ++i)
        path = QDir(dir).filePath(QString("%1_(%2).pdf").arg(nomBase).arg(i));
    return path;
}

// ----------------------------------------------------------------------
//  Fond « Atelier » : la photo est peinte derrière toute la page Événements (barre latérale
//  comprise), en « cover » (recadrage centré, sans déformation), avec un voile léger sur la
//  zone de contenu. Les conteneurs de la page sont transparents (voir styleFondEvenement).
// ----------------------------------------------------------------------
class FondEvenement : public QObject
{
public:
    FondEvenement(QWidget *cible, QWidget *contenu, std::function<bool()> sombre)
        : QObject(cible), m_contenu(contenu), m_sombre(std::move(sombre))
    {
        m_src.load(QStringLiteral(":/evenements/fond_atelier.jpg"));
        if (m_src.isNull())
            qWarning("Evenements : image de fond introuvable (:/evenements/fond_atelier.jpg) : "
                     "verifiez Evenements/ressources_evenements.qrc et le plugin JPEG de Qt.");
        cible->installEventFilter(this);
    }
    bool valide() const { return !m_src.isNull(); }

protected:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() == QEvent::Paint && !m_src.isNull()) {
            QWidget *w = static_cast<QWidget *>(o);
            const QSize cible = w->size();
            const QSize voulu = m_src.size().scaled(cible, Qt::KeepAspectRatioByExpanding);
            if (m_cache.isNull() || m_cache.size() != voulu)    // recalcul seulement si la taille change
                m_cache = m_src.scaled(cible, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            QPainter p(w);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawPixmap((cible.width() - m_cache.width()) / 2, (cible.height() - m_cache.height()) / 2, m_cache);
            // voile sur la zone de contenu (0 = photo pure, 255 = fond uni)
            constexpr int kVoileClair = 35, kVoileSombre = 190;
            const bool sombre = m_sombre && m_sombre();
            if (m_contenu)
                p.fillRect(m_contenu->geometry(),
                           sombre ? QColor(17, 24, 35, kVoileSombre) : QColor(250, 246, 240, kVoileClair));
        }
        return false;   // le widget et ses enfants se dessinent ensuite normalement
    }

private:
    QPixmap m_src, m_cache;
    QPointer<QWidget> m_contenu;
    std::function<bool()> m_sombre;
};

} // namespace

// ------------------------------------------------------------------------------------
// Initialisation du module (ex-constructeur de la fenetre GEvents de Melek)
// ------------------------------------------------------------------------------------
void MainWindow::initialiserModuleEvenement()
{
    // Feuille de style claire d'origine (page PEvenement du .ui) : base du theme clair / sombre
    m_qssClairEvenement = ThemeGlobal::feuilleOriginale(ui->PEvenement);
    ui->PEvenement->setProperty("themeGeree", true);   // cette page fait sa propre conversion clair / sombre

    // Fond atelier : photo derriere le contenu, avec le voile gere par le theme clair/sombre.
    ui->scrollEvenement->viewport()->setAutoFillBackground(false);
    ui->contenuEvenement->setAutoFillBackground(false);
    ui->scrollRightEvt->viewport()->setAutoFillBackground(false);
    ui->scrollContentsEvt->setAutoFillBackground(false);
    new FondEvenement(ui->contenuEvenement, ui->contentFrameEvt, [this]() { return m_themeSombreEvenement; });

    // Conserver le placement demande : Calendrier sur la ligne d'actions, apres Supprimer.
    auto *actionsEvenement = ui->pageEvenementsEvt->findChild<QHBoxLayout *>("layout7Evt");
    auto *ligneOutilsEvenement = ui->pageEvenementsEvt->findChild<QHBoxLayout *>("layoutCalendrierEvt");
    if (actionsEvenement && ligneOutilsEvenement) {
        ligneOutilsEvenement->removeWidget(ui->btnCalendrierEvt);
        ui->lineSearchEvt->setMinimumWidth(220);
        ui->lineSearchEvt->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        actionsEvenement->addWidget(ui->btnCalendrierEvt);
    }

    // Présentation commune à tous les modules (modèle : Employés) : titre de page dans une carte crème,
    // panneaux avec « titre + filet », tableaux dans une carte. Le style vient de styleFondEvenement().
    for (const char *nomLayout : {"layout4Evt", "layout36Evt", "parTypeLayoutTitlesEvt",
                                  "parLieuLayoutTitlesEvt", "clientsTitlesEvt"})
        if (auto *l = ui->PEvenement->findChild<QBoxLayout *>(nomLayout))
            Charte::regrouperEnCarte(l, "carteTitreEvt");
    for (QLabel *titre : {ui->lblFicheTitleEvt, ui->lblCalTitleEvt, ui->lblJourTitleEvt,
                          ui->lblChartTypeTitleEvt, ui->lblLieuxTitleEvt})
        Charte::ajouterFilet(titre, false, "filetEvt");
    Charte::envelopperDansCarte(ui->tableEventsEvt, "Liste des événements", false, "filetEvt");
    Charte::envelopperDansCarte(ui->tableClientsEvt, "Liste des clients", false, "filetEvt");

    const QString name = m_employeConnecte.prenom() + " " + m_employeConnecte.nom();
    const QString role = m_employeConnecte.poste();
    appliquerSidebarAtelier(ui->sidebarEvt, ui->lblLogoEvt, ui->lblUserNameEvt, ui->lblUserRoleEvt,
                            ui->btnNavDeconnexionEvt,
                            {{ui->btnNavServicesEvt, {"Services", "⚙️"}},
                             {ui->btnNavClientsEvt, {"Clients", "👥"}},
                             {ui->btnNavEmployesEvt, {"Employés", "👤"}},
                             {ui->btnNavMatieresEvt, {"Matières premières", "🧵"}},
                             {ui->btnNavArticlesEvt, {"Articles", "👗"}},
                             {ui->btnNavEvenementsEvt, {"Événements", "🗓️"}}},
                            ui->btnNavEvenementsEvt, name, role);

    const QLocale fr(QLocale::French, QLocale::France);
    ui->calendarEvt->setLocale(fr);
    ui->dateEditEvt->setLocale(fr);

    // Statuts : ceux autorises par la base (contrainte CHECK CK_EVENEMENT_STATUT)
    {
        const QStringList statuts = Evenement::statutsAutorises();
        const QString tous = ui->comboStatutEvt->count() ? ui->comboStatutEvt->itemText(0) : QStringLiteral("Tous");
        const QSignalBlocker b1(ui->comboStatutEvt), b2(ui->comboStatutFormEvt);
        ui->comboStatutEvt->clear();
        ui->comboStatutEvt->addItem(tous);
        ui->comboStatutEvt->addItems(statuts);
        ui->comboStatutFormEvt->clear();
        ui->comboStatutFormEvt->addItems(statuts);
    }

    // Fiche : « Nom » n'accepte que des lettres (la saisie de chiffres est bloquee)
    ui->lineNomEvt->setValidator(new QRegularExpressionValidator(QRegularExpression(kRegexNomEvenement), this));

    ui->tableEventsEvt->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    connect(ui->tableEventsEvt->horizontalHeader(), &QHeaderView::sectionResized, this,
            [this](int col, int, int) { if (col == 7) ajusterLignesEvenements(); });

    // Connexions vers les slots de MainWindow (celles entre widgets restent dans le .ui)
    connect(ui->btnEnregistrerEvt,  &QPushButton::clicked, this, &MainWindow::enregistrerEvenement);
    connect(ui->btnSupprimerEvt,    &QPushButton::clicked, this, &MainWindow::supprimerEvenement);
    connect(ui->btnModifierEvt,     &QPushButton::clicked, this, &MainWindow::modifierEvenement);
    connect(ui->btnChoisirImageEvt, &QPushButton::clicked, this, &MainWindow::choisirImageEvenement);
    connect(ui->lineSearchEvt, &QLineEdit::textChanged, this, &MainWindow::rechercherEvenements);
    connect(ui->comboTriEvt, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::trierEvenements);
    for (QComboBox *c : { ui->comboStatutEvt, ui->comboTypeEvt, ui->comboLieuEvt, ui->comboClientEvt })
        connect(c, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::filtrerEvenements);

    connect(ui->btnAjouterEvt,       &QPushButton::clicked, this, &MainWindow::onAjouterEvenementClicked);
    connect(ui->btnAnnulerEvt,       &QPushButton::clicked, this, &MainWindow::onAnnulerEvenementClicked);
    connect(ui->btnReinitialiserEvt, &QPushButton::clicked, this, &MainWindow::onReinitialiserEvenementClicked);
    connect(ui->tableEventsEvt,      &QTableWidget::itemSelectionChanged, this, &MainWindow::onSelectionEvenementChanged);
    connect(ui->calendarEvt,         &QCalendarWidget::clicked,           this, &MainWindow::onCalendrierEvenementClicked);
    connect(ui->calendarEvt,         &QCalendarWidget::selectionChanged,  this, &MainWindow::majListeJourEvenement);

    // Navigation interne : menu lateral "Evenements" (tableau de bord) / boutons sous la recherche
    connect(ui->btnNavEvenementsEvt,     &QPushButton::clicked, this, &MainWindow::afficherListeEvenements);
    connect(ui->btnCalendrierEvt,        &QPushButton::clicked, this, &MainWindow::afficherCalendrierEvenements);
    connect(ui->btnParTypeEvt,           &QPushButton::clicked, this, &MainWindow::afficherEvenementsParType);
    connect(ui->btnParLieuEvt,           &QPushButton::clicked, this, &MainWindow::afficherEvenementsParLieu);
    connect(ui->btnClientsInvitesEvt,    &QPushButton::clicked, this, &MainWindow::afficherClientsEvenement);
    // Page "Calendrier" : ouvrir un evenement du jour dans la fiche
    connect(ui->listJourEvt,             &QListWidget::itemDoubleClicked, this, &MainWindow::onJourEvenementActivated);
    connect(ui->btnOuvrirFicheEvt,       &QPushButton::clicked,           this, &MainWindow::ouvrirEvenementDuJour);

    // Exports PDF : bon de reservation (evenement selectionne / client selectionne) et liste des clients
    connect(ui->btnExportPdfEventsEvt, &QPushButton::clicked, this, &MainWindow::exporterInvitationEvenement);
    connect(ui->btnExportPdfEvt,       &QPushButton::clicked, this, &MainWindow::exporterInvitationClient);
    connect(ui->btnTousClientsEvt,     &QPushButton::clicked, this, &MainWindow::onTousLesClientsEvenement);
    ui->tableClientsEvt->horizontalHeader()->setStretchLastSection(true);
    connect(ui->lineSearchClientsEvt, &QLineEdit::textChanged, this, [this]() { remplirClientsEvenement(); });

    // Clients partages avec le module Clients (table CLIENT)
    connect(ui->btnAjouterClientEvt,   &QPushButton::clicked, this, &MainWindow::ajouterClientEvenement);
    connect(ui->btnModifierClientEvt,  &QPushButton::clicked, this, &MainWindow::modifierClientEvenement);
    connect(ui->btnSupprimerClientEvt, &QPushButton::clicked, this, &MainWindow::supprimerClientEvenement);
    connect(ui->btnNouveauClientEvt,   &QPushButton::clicked, this, &MainWindow::nouveauClientDepuisFicheEvenement);
    connect(ui->tableClientsEvt, &QTableWidget::cellDoubleClicked, this, [this]() { modifierClientEvenement(); });

    // Affiche generee par IA
    m_afficheService = new PosterService(this);
    connect(m_afficheService, &PosterService::finished, this, &MainWindow::onAfficheEvenementTerminee);
    connect(ui->btnGenererAfficheEvt, &QPushButton::clicked, this, &MainWindow::genererAfficheEvenement);
    connect(ui->btnVoirAfficheEvt,    &QPushButton::clicked, this, &MainWindow::voirAfficheEvenement);
    connect(ui->btnParamIAEvt,        &QPushButton::clicked, this, &MainWindow::parametresIAEvenement);

    // Le theme jour / nuit est desormais commun a toute l'application : l'interrupteur est dans le menu lateral
    // de chaque module (ThemeGlobal) ; celui de la barre d'outils est masque et la page suit le theme global.
    ui->btnThemeEvt->hide();
    connect(&ThemeGlobal::instance(), &ThemeGlobal::changed, this, [this](bool sombre) {
        appliquerThemeEvenement(sombre);
    });

    // Le modele relationnel valide n'a pas de relation Evenement - Client (pas de colonne EVENEMENT.ID_CLIENT) :
    // un evenement a plusieurs invites, un seul client dans la fiche n'a pas de sens. Le choix d'un client,
    // sa colonne et son filtre ne sont donc jamais proposes, meme si une ancienne base a encore la colonne ;
    // les clients sont invites par « Invitation PDF » (coordonnees + evenement + code d'acces).
    ui->lblFClientEvt->hide();
    ui->comboClientFormEvt->hide();
    ui->btnNouveauClientEvt->hide();
    ui->comboClientEvt->hide();
    ui->tableEventsEvt->setColumnHidden(5, true);

    // A chaque retour sur cette page : menu lateral sur "Evenements", tableau de bord, et donnees
    // relues (un client a pu etre ajoute ou renomme dans le module Clients)
    connect(ui->SWSmartStitch, &QStackedWidget::currentChanged, this, [this](int index) {
        if (index == PageEvenement) {
            ui->btnNavEvenementsEvt->setChecked(true);
            ui->stackPagesEvt->setCurrentWidget(ui->pageEvenementsEvt);
            chargerClientsEvenement();
            chargerEvenements();
            rafraichirEvenements(m_idEvenementCourant);
        }
    });

    // Borne Arduino : avant viderFicheEvenement(), qui met deja a jour le bandeau
    initialiserBorneEvenement();

    chargerClientsEvenement();
    chargerEvenements();
    ui->calendarEvt->setSelectedDate(dateInitialeCalendrierEvenement());
    viderFicheEvenement();
    rafraichirEvenements();
    if (ui->tableEventsEvt->rowCount() > 0)
        ui->tableEventsEvt->selectRow(0);

    // theme enregistre (clair par defaut) : applique aussi la feuille de style du fond
    appliquerThemeEvenement(ThemeGlobal::sombre());
}

// ======================================================================
//  Données : tables Oracle EVENEMENT et CLIENT (via les classes Evenement et Client)
// ======================================================================
// Dossier de l'application : copies locales des images, des affiches et des photos des clients.
QString MainWindow::dossierDonneesEvenement() const
{
    QString d = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    d = d.isEmpty() ? QDir::homePath() + "/.smartstitch_evenements" : d + "/evenements";
    QDir().mkpath(d);
    return d;
}

void MainWindow::chargerEvenements()
{
    m_evenements = Evenement::afficher();
    if (m_evenements.isEmpty() && !Evenement::derniereErreur().isEmpty()) {
        qWarning() << "Evenements : lecture impossible :" << Evenement::derniereErreur();
        QMessageBox::warning(ui->PEvenement, "Événements",
                             "Impossible de lire les événements dans la base de données.\n"
                             "Vérifiez que le script Oracle v5 a bien été exécuté (table EVENEMENT).");
    }
}

void MainWindow::chargerClientsEvenement()
{
    Cli::Client::preparerBase();                       // le module Clients donne un code d'acces a ceux qui n'en ont pas
    m_clientsEvenement = Evenement::listerClients();
    if (m_clientsEvenement.isEmpty() && !Evenement::derniereErreur().isEmpty())
        qWarning() << "Evenements : lecture des clients impossible :" << Evenement::derniereErreur();
}

const Evenement *MainWindow::trouverEvenementParId(int id) const
{
    for (const Evenement &e : m_evenements)
        if (e.id() == id)
            return &e;
    return nullptr;
}

const ClientEvenement *MainWindow::trouverClientEvenement(int id) const
{
    if (id <= 0)
        return nullptr;
    for (const ClientEvenement &c : m_clientsEvenement)
        if (c.id == id)
            return &c;
    return nullptr;
}

// ======================================================================
//  Rafraîchissement de l'affichage
// ======================================================================
void MainWindow::rafraichirEvenements(int selectId)
{
    majComboClientsEvenement();
    majCombosFiltreEvenement();
    remplirTableEvenements(selectId >= 0 ? selectId : m_idEvenementCourant);
    majCartesEvenement();
    majBarresEvenement();
    majLieuxEvenement();
    majMarquesCalendrierEvenement();
    majListeJourEvenement();
    remplirClientsEvenement();
    majAfficheEvenementUi();
}

QVector<Evenement> MainWindow::evenementsFiltresTries() const
{
    const QString q = ui->lineSearchEvt->text().trimmed();
    QVector<Evenement> res;
    for (const Evenement &e : m_evenements) {
        if (!q.isEmpty()) {
            const QString hay = e.nom() + " " + e.type() + " " + e.lieu() + " " + e.nomClient() + " " + e.statut();
            if (!hay.contains(q, Qt::CaseInsensitive))
                continue;
        }
        if (ui->comboStatutEvt->currentIndex() > 0 && e.statut()    != ui->comboStatutEvt->currentText()) continue;
        if (ui->comboTypeEvt->currentIndex() > 0   && e.type()      != ui->comboTypeEvt->currentText())   continue;
        if (ui->comboLieuEvt->currentIndex() > 0   && e.lieu()      != ui->comboLieuEvt->currentText())   continue;
        if (ui->comboClientEvt->currentIndex() > 0 && e.nomClient() != ui->comboClientEvt->currentText()) continue;
        res.push_back(e);
    }

    // ----- tri -----
    const int mode = ui->comboTriEvt->currentIndex();
    const QDate today = QDate::currentDate();
    QHash<QString, int> perLieu;                       // = page « Événements par lieu »
    for (const Evenement &e : m_evenements)
        ++perLieu[e.lieu()];
    QCollator col{ QLocale(QLocale::French) };         // départage les lieux ex æquo (é = e)
    col.setCaseSensitivity(Qt::CaseInsensitive);

    auto dist = [&](const Evenement &e) {
        const QDate d = e.date();
        return d.isValid() ? int(qAbs(today.daysTo(d))) : INT_MAX / 2;
    };
    auto less = [&](const Evenement &a, const Evenement &b) -> bool {
        switch (mode) {
        case 0:                                         // Ordre d'ajout : chaque nouvel événement à la fin
            return a.id() < b.id();
        case 3:                                         // Lieu : le plus d'événements d'abord
            if (perLieu[a.lieu()] != perLieu[b.lieu()]) return perLieu[a.lieu()] > perLieu[b.lieu()];
            if (a.lieu() != b.lieu()) return col.compare(a.lieu(), b.lieu()) < 0;
            return a.date() < b.date();
        default:                                        // Date (1 : proche → lointaine, 2 : inverse)
            if (dist(a) != dist(b)) return dist(a) < dist(b);
            if (a.date() != b.date()) return a.date() < b.date();
            return a.heure() < b.heure();
        }
    };
    const bool reverse = (mode == 2);                   // Date : la plus lointaine → la plus proche
    std::stable_sort(res.begin(), res.end(), [&](const Evenement &a, const Evenement &b) {
        return reverse ? less(b, a) : less(a, b);
    });
    return res;
}

int MainWindow::largeurBadgeEvenement(const QString &statut)
{
    QFont f;                                           // même police que le badge (QSS : 12px, gras)
    f.setPixelSize(12);
    f.setBold(true);
    return QFontMetrics(f).horizontalAdvance(statut) + 24 /* padding 2×12 */ + 16 /* marge de sécurité */;
}

QWidget *MainWindow::creerBadgeEvenement(const QString &statut)
{
    auto *lbl = new QLabel(statut);
    lbl->setAlignment(Qt::AlignCenter);
    lbl->setProperty("badge", cleBadgeEvenement(statut));       // stylé par le QSS de la page
    lbl->setMinimumWidth(largeurBadgeEvenement(statut));        // le mot s'affiche toujours en entier
    auto *wrap = new QWidget;
    wrap->setObjectName("badgeWrapEvt");
    wrap->setStyleSheet("QWidget#badgeWrapEvt { background: transparent; }");
    auto *lay = new QHBoxLayout(wrap);
    lay->setContentsMargins(4, 8, 4, 8);
    lay->addWidget(lbl);
    return wrap;
}

void MainWindow::remplirTableEvenements(int selectId)
{
    // Colonnes : 0 Nom | 1 Type | 2 Date | 3 Heure | 4 Lieu | 5 Client (+ photo) | 6 Statut | 7 Description
    QTableWidget *t = ui->tableEventsEvt;
    m_evenementsVisibles = evenementsFiltresTries();

    const bool old = t->blockSignals(true);
    t->clearSelection();
    t->setRowCount(0);
    t->setRowCount(m_evenementsVisibles.size());
    int target = -1;
    for (int r = 0; r < m_evenementsVisibles.size(); ++r) {
        const Evenement &e = m_evenementsVisibles[r];
        const QStringList cells = { e.nom(), e.type(), e.date().toString(kFormatDateEvenement), e.heure(),
                                    e.lieu(), e.nomClient(), QString(), e.description() };
        for (int c = 0; c < cells.size(); ++c) {
            if (c == 6) continue;                          // Statut : badge (widget)
            auto *it = new QTableWidgetItem(cells[c]);
            it->setToolTip(cells[c]);                      // texte complet au survol
            it->setTextAlignment((c == 2 || c == 3 ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignVCenter);
            if (c == 0) {                                  // le nom ressort
                QFont f = it->font();
                f.setBold(true);
                it->setFont(f);
            }
            if (c == 5 && !e.nomClient().isEmpty()) {
                // photo du client (sinon image de l'événement), affichée avec son nom
                QString photo = photoClientEvenement(e.idClient());
                if (photo.isEmpty() && !e.imageAffiche().isEmpty() && QFileInfo::exists(e.imageAffiche()))
                    photo = e.imageAffiche();
                if (!photo.isEmpty())
                    it->setIcon(QIcon(QPixmap(photo).scaled(34, 34, Qt::KeepAspectRatioByExpanding,
                                                            Qt::SmoothTransformation)));
            }
            t->setItem(r, c, it);
        }
        t->setCellWidget(r, 6, creerBadgeEvenement(e.statut()));
        if (e.id() == selectId)
            target = r;
    }

    // largeurs : tout est visible (défilement horizontal si la fenêtre est étroite)
    QHeaderView *h = t->horizontalHeader();
    for (int c = 0; c < 6; ++c)
        h->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    int badgeW = 0;                                        // Statut : largeur du plus long mot
    for (const QString &s : Evenement::statutsAutorises())
        badgeW = std::max(badgeW, largeurBadgeEvenement(s));
    h->setSectionResizeMode(6, QHeaderView::Interactive);
    h->resizeSection(6, std::max(badgeW + 8 /* marges du widget */ + 28 /* padding cellule */, 120));
    h->setSectionResizeMode(7, QHeaderView::Interactive);  // Description : large, avec retour à la ligne
    h->resizeSection(7, std::max(h->sectionSize(7), 380));
    ajusterLignesEvenements();

    if (target >= 0) {
        t->selectRow(target);
        t->scrollToItem(t->item(target, 0));
    }
    t->blockSignals(old);
}

void MainWindow::ajusterLignesEvenements()
{
    // hauteur des lignes : s'adapte à la description complète (min 44 px)
    QTableWidget *t = ui->tableEventsEvt;
    t->resizeRowsToContents();
    for (int r = 0; r < t->rowCount(); ++r)
        t->setRowHeight(r, std::max(44, t->rowHeight(r)));
}

void MainWindow::majCombosFiltreEvenement()
{
    // listes des lieux et des clients : valeurs distinctes des événements (premier item = « Tous… »)
    struct Spec { QComboBox *combo; QString (Evenement::*champ)() const; };
    const Spec specs[] = { { ui->comboLieuEvt, &Evenement::lieu }, { ui->comboClientEvt, &Evenement::nomClient } };
    for (const Spec &s : specs) {
        const QString first = s.combo->count() ? s.combo->itemText(0) : QString();
        const QString cur = s.combo->currentText();
        QStringList values;
        for (const Evenement &e : m_evenements) {
            const QString v = (e.*s.champ)();
            if (!v.isEmpty() && !values.contains(v))
                values << v;
        }
        values.sort(Qt::CaseInsensitive);

        const bool old = s.combo->blockSignals(true);
        s.combo->clear();
        s.combo->addItem(first);
        s.combo->addItems(values);
        s.combo->setCurrentIndex(qMax(0, s.combo->findText(cur)));
        s.combo->blockSignals(old);
    }
}

void MainWindow::majCartesEvenement()
{
    // "A venir" = date a partir d'aujourd'hui, hors evenements termines ou annules
    int aVenir = 0, programme = 0, planifie = 0;
    const QDate today = QDate::currentDate();
    for (const Evenement &e : m_evenements) {
        if (e.statut() == "Programmé") ++programme;
        else if (e.statut() == "Planifié") ++planifie;
        if (e.date() >= today && e.statut() != "Terminé" && e.statut() != "Annulé") ++aVenir;
    }
    ui->lblTotalValueEvt->setText(QString::number(m_evenements.size()));
    ui->lblAVenirValueEvt->setText(QString::number(aVenir));
    ui->lblProgrammeValueEvt->setText(QString::number(programme));
    ui->lblPlanifieValueEvt->setText(QString::number(planifie));
}

void MainWindow::majBarresEvenement()
{
    // --- événements par type ---
    QHash<QString, int> byType;
    int maxT = 1;
    for (const Evenement &e : m_evenements)
        maxT = std::max(maxT, ++byType[e.type()]);
    for (int i = 0; i < kTypesEvenement.size(); ++i) {
        auto *bar = ui->PEvenement->findChild<QProgressBar *>(QString("barT%1Evt").arg(i));
        auto *val = ui->PEvenement->findChild<QLabel *>(QString("lblValT%1Evt").arg(i));
        const int n = byType.value(kTypesEvenement[i], 0);
        if (bar) { bar->setMaximum(maxT + 1); bar->setValue(n); }
        if (val) val->setText(QString::number(n));
    }
}

void MainWindow::majLieuxEvenement()
{
    QStringList order;
    QHash<QString, int> n;
    for (const Evenement &e : m_evenements) {
        if (e.lieu().isEmpty()) continue;
        if (!n.contains(e.lieu())) order << e.lieu();
        ++n[e.lieu()];
    }
    std::stable_sort(order.begin(), order.end(), [&](const QString &a, const QString &b) { return n[a] > n[b]; });
    ui->listLieuxEvt->clear();
    for (const QString &l : order)
        ui->listLieuxEvt->addItem(QString("%1   ·   %2 événement%3").arg(l).arg(n[l]).arg(n[l] > 1 ? "s" : ""));
}

QDate MainWindow::dateInitialeCalendrierEvenement() const
{
    QList<QDate> dates;
    for (const Evenement &e : m_evenements) {
        const QDate d = e.date();
        if (d.isValid()) dates << d;
    }
    if (dates.isEmpty()) return QDate::currentDate();
    std::sort(dates.begin(), dates.end());
    for (const QDate &d : std::as_const(dates))
        if (d >= QDate::currentDate()) return d;
    return dates.last();
}

void MainWindow::majMarquesCalendrierEvenement()
{
    ui->calendarEvt->setDateTextFormat(QDate(), QTextCharFormat());   // efface tout
    QTextCharFormat fmt;
    fmt.setBackground(QColor(m_themeSombreEvenement ? "#2b4468" : "#F4DFE2"));
    fmt.setForeground(QColor(m_themeSombreEvenement ? "#cfe3fa" : "#1F3A4D"));
    fmt.setFontWeight(QFont::Bold);
    for (const Evenement &e : m_evenements) {
        const QDate d = e.date();
        if (d.isValid())
            ui->calendarEvt->setDateTextFormat(d, fmt);
    }
}

// ======================================================================
//  Fond « Atelier » et thème clair / sombre (page Événements uniquement)
// ======================================================================
QString MainWindow::styleFondEvenement() const
{
    // Rendu « photo d'atelier » : la photo couvre toute la page ; la barre latérale devient une
    // vitre bleu marine translucide, les panneaux vides sont transparents, les cartes / champs / lignes
    // du tableau restent des surfaces crème légèrement translucides.
    QString qss = QStringLiteral(
        "\nQWidget#PEvenement, QWidget#contenuEvenement, QScrollArea#scrollEvenement, QFrame#contentFrameEvt,"
        " QStackedWidget#stackPagesEvt { background: transparent; }"
        "\nQScrollArea#scrollEvenement > QWidget { background: transparent; }"
        "\nQScrollArea#scrollRightEvt, QScrollArea#scrollRightEvt > QWidget, QScrollArea#scrollRightEvt > QWidget > QWidget,"
        " QWidget#scrollContentsEvt { background: transparent; }");
    // titres de page : posés dans une carte (carteTitreEvt, voir initialiserModuleEvenement)
    const QString titresPage = QStringLiteral(
        "QLabel#lblTitleEvt, QLabel#lblClientsPageTitleEvt, QLabel#lblCalPageTitleEvt, QLabel#lblTypePageTitleEvt,"
        " QLabel#lblLieuPageTitleEvt");
    const QString sousTitresPage = QStringLiteral(
        "QLabel#lblSubtitleEvt, QLabel#lblCalPageSubtitleEvt, QLabel#lblTypePageSubtitleEvt, QLabel#lblLieuPageSubtitleEvt,"
        " QLabel#lblClientsPageSubtitleEvt");
    // petites étiquettes posées directement sur la photo (« Trier par », nombre de clients)
    const QString puces = QStringLiteral("QLabel#lblTriEvt, QLabel#lblNbClientsEvt");
    // titre de page : identique à celui de tous les autres modules (carte crème, Playfair Display gras 20 pt marine,
    // sous-titre Lato gras 9 pt gris-bleu), quel que soit le thème clair / sombre de la page
    const QString styleTitreCharte =
        QString(m_themeSombreEvenement
                    ? "\nQFrame#carteTitreEvt { background: rgba(26,36,51,226); border: 1px solid #2A3647; border-radius: 14px; }\n"
                    : "\nQFrame#carteTitreEvt { background: rgba(255,253,249,226); border: 1px solid #EADFD0; border-radius: 14px; }\n")
        + titresPage + QString(" { background: transparent; color: %1; font-family: \"Playfair Display\";"
                               " font-size: 20pt; font-weight: 700; }\n").arg(m_themeSombreEvenement ? "#8FB8E8" : "#1F3A4D")
        + sousTitresPage + QString(" { background: transparent; color: %1; font-family: \"Lato\";"
                                   " font-size: 9pt; font-weight: 700; }").arg(m_themeSombreEvenement ? "#9AA8B8" : "#5F707D");
    if (m_themeSombreEvenement) {
        qss += "\nQFrame#sidebarEvt { background: rgba(17, 24, 35, 175); }"
               "\nQFrame#filetEvt { background: #3A4A5E; border: none; min-height: 1px; max-height: 1px; }"
             + styleTitreCharte + "\n"
             + puces + " { background: rgba(17, 24, 35, 190); color: #e3e9f0; border-radius: 8px; padding: 2px 10px; }";
        return qss + QLatin1Char('\n');
    }
    qss += "\nQFrame#sidebarEvt { background: rgba(23, 55, 94, 185); }"
           // titre + sous-titre de la page : carte crème (comme les cartes du module Employés)
           + styleTitreCharte +
           // filet qui suit le titre d'une carte
           "\nQFrame#filetEvt { background: #E2D5BF; border: none; min-height: 1px; max-height: 1px; }"
           // petites étiquettes posées sur la photo : pastille crème pour rester lisibles
           "\n" + puces + " { background: rgba(255, 252, 247, 215); border-radius: 8px; padding: 2px 10px;"
           " color: #1F2933; font-weight: 700; }"
           // cartes : crème plein, comme les cartes d'Employés
           "\nQFrame[cssClass=\"card\"] { background: rgba(255,253,249,226); }"
           // fiche (panneau de droite)
           "\nQFrame#frameFicheEvt { background: rgba(255,253,249,226); border: 1px solid #EADFD0; }"
           "\nQLabel#lblFNomEvt, QLabel#lblFTypeEvt, QLabel#lblFStatutEvt, QLabel#lblFDateEvt,"
           " QLabel#lblFHeureEvt, QLabel#lblFLieuEvt, QLabel#lblFCapaciteEvt, QLabel#lblFClientEvt, QLabel#lblFDescEvt,"
           " QLabel#lblFImageEvt, QLabel#lblFAfficheEvt { color: #5F707D; font-weight: 700; }"
           // champs : crème
           "\nQLineEdit, QComboBox, QDateEdit, QTimeEdit, QSpinBox#spinCapaciteEvt, QPlainTextEdit { background: rgba(253, 249, 243, 240); }"
           // tableaux : corps transparent (la photo se voit sous les lignes), lignes crème
           "\nQTableWidget { background: transparent; alternate-background-color: rgba(250, 244, 236, 235); }"
           "\nQTableWidget::item { background: rgba(255, 252, 247, 235); }"
           "\nQTableWidget::item:alternate { background: rgba(250, 244, 236, 235); }"
           "\nQTableWidget::item:selected { background: #F4DFE2; color: #1F2933; }";
    return qss + QLatin1Char('\n');
}

void MainWindow::appliquerThemeEvenement(bool sombre)
{
    m_themeSombreEvenement = sombre;

    // palette de la page seulement (flèches des listes, boutons des champs…) : les autres modules
    // gardent la leur
    QPalette pal = style()->standardPalette();
    if (sombre) {
        pal.setColor(QPalette::Window,          QColor("#111823"));
        pal.setColor(QPalette::WindowText,      QColor("#e3e9f0"));
        pal.setColor(QPalette::Base,            QColor("#1a2433"));
        pal.setColor(QPalette::AlternateBase,   QColor("#1e2a3a"));
        pal.setColor(QPalette::Text,            QColor("#e3e9f0"));
        pal.setColor(QPalette::Button,          QColor("#1a2433"));
        pal.setColor(QPalette::ButtonText,      QColor("#e3e9f0"));
        pal.setColor(QPalette::ToolTipBase,     QColor("#1a2433"));
        pal.setColor(QPalette::ToolTipText,     QColor("#e3e9f0"));
        pal.setColor(QPalette::PlaceholderText, QColor("#7d8a99"));
        pal.setColor(QPalette::Highlight,       QColor("#2f5f9a"));
        pal.setColor(QPalette::HighlightedText, QColor("#ffffff"));
        pal.setColor(QPalette::Disabled, QPalette::Text,       QColor("#5b6776"));
        pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#5b6776"));
    }
    ui->PEvenement->setPalette(pal);

    ui->PEvenement->setStyleSheet(QString());                  // force le recalcul du style
    ui->PEvenement->setStyleSheet((sombre ? styleSombreEvenement(m_qssClairEvenement) : m_qssClairEvenement)
                                  + styleFondEvenement());
    ui->contenuEvenement->update();

    {
        const QSignalBlocker bloque(ui->btnThemeEvt);          // pas de boucle toggled -> appliquerTheme
        ui->btnThemeEvt->setDark(sombre, m_themeEvenementPret); // sans animation au démarrage
    }
    m_themeEvenementPret = true;
    majMarquesCalendrierEvenement();
}

// ======================================================================
//  Fiche événement
// ======================================================================
int MainWindow::idEvenementSelectionne() const
{
    const int row = ui->tableEventsEvt->currentRow();
    if (row >= 0 && row < m_evenementsVisibles.size() && !ui->tableEventsEvt->selectedItems().isEmpty())
        return m_evenementsVisibles[row].id();
    return -1;
}

void MainWindow::viderFicheEvenement()
{
    m_idEvenementCourant = -1;
    m_imageEvenementCourante.clear();
    ui->lineNomEvt->clear();
    ui->comboTypeFormEvt->setCurrentIndex(0);
    ui->comboStatutFormEvt->setCurrentIndex(0);
    ui->dateEditEvt->setDate(QDate::currentDate());
    ui->timeEditEvt->setTime(QTime(18, 0));
    ui->lineLieuEvt->clear();
    ui->spinCapaciteEvt->setValue(50);
    ui->comboClientFormEvt->setCurrentIndex(0);
    ui->textDescriptionEvt->clear();
    definirApercuEvenement(QString());
    ui->lblFicheTitleEvt->setText("Fiche événement");
    majAfficheEvenementUi();
    actualiserComptageEvenement();                     // plus d'événement actif sur la borne
}

void MainWindow::remplirFicheEvenement(const Evenement &e)
{
    ui->lineNomEvt->setText(e.nom());
    ui->comboTypeFormEvt->setCurrentText(e.type());
    ui->comboStatutFormEvt->setCurrentText(e.statut());
    const QDate d = e.date();
    ui->dateEditEvt->setDate(d.isValid() ? d : QDate::currentDate());
    const QTime t = QTime::fromString(e.heure(), "HH:mm");
    ui->timeEditEvt->setTime(t.isValid() ? t : QTime(18, 0));
    ui->lineLieuEvt->setText(e.lieu());
    ui->spinCapaciteEvt->setValue(e.capacite() > 0 ? e.capacite() : 50);
    selectionnerClientFicheEvenement(e.idClient());
    ui->textDescriptionEvt->setPlainText(e.description());
    m_imageEvenementCourante = e.imageAffiche();
    definirApercuEvenement(m_imageEvenementCourante);
    ui->lblFicheTitleEvt->setText(QString("Fiche événement  #%1").arg(e.id()));
    if (d.isValid())
        ui->calendarEvt->setSelectedDate(d);
    majAfficheEvenementUi();
    actualiserComptageEvenement();                     // la borne affiche le compteur de cet événement
}

Evenement MainWindow::donneesFicheEvenement()
{
    Evenement e;
    e.setNom(ui->lineNomEvt->text().trimmed());
    e.setType(ui->comboTypeFormEvt->currentText());
    e.setStatut(ui->comboStatutFormEvt->currentText());
    e.setDate(ui->dateEditEvt->date());
    e.setHeure(ui->timeEditEvt->time().toString("HH:mm"));
    e.setLieu(ui->lineLieuEvt->text().trimmed());
    e.setCapacite(ui->spinCapaciteEvt->value());
    const ClientEvenement *cl = trouverClientEvenement(ui->comboClientFormEvt->currentData().toInt());
    e.setIdClient(cl ? cl->id : 0);                    // le nom vient toujours de la table CLIENT
    e.setNomClient(cl ? cl->nomComplet() : QString());
    e.setDescription(ui->textDescriptionEvt->toPlainText().trimmed());
    e.setImageAffiche(copierImageEvenement(m_imageEvenementCourante));
    return e;
}

void MainWindow::definirApercuEvenement(const QString &path)
{
    if (!path.isEmpty() && QFileInfo::exists(path)) {
        ui->lblImagePreviewEvt->setPixmap(
            QPixmap(path).scaled(56, 56, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
        ui->btnChoisirImageEvt->setText(QFileInfo(path).fileName());
    } else {
        ui->lblImagePreviewEvt->setPixmap(QPixmap());
        ui->lblImagePreviewEvt->setText("Photo");
        ui->btnChoisirImageEvt->setText("Choisir une image…");
    }
}

QString MainWindow::copierImageEvenement(const QString &path) const
{
    // copie l'image dans le dossier de données pour que le chemin reste valide
    if (path.isEmpty() || !QFileInfo::exists(path))
        return QString();
    const QString dir = dossierDonneesEvenement() + "/images";
    QDir().mkpath(dir);
    const QString dest = dir + "/" + QFileInfo(path).fileName();
    if (QFileInfo(path).absoluteFilePath() != QFileInfo(dest).absoluteFilePath()) {
        QFile::remove(dest);
        QFile::copy(path, dest);
    }
    return dest;
}

// ======================================================================
//  Slots : boutons et widgets
// ======================================================================
void MainWindow::onSelectionEvenementChanged()
{
    const int id = idEvenementSelectionne();
    if (id < 0) return;
    if (const Evenement *e = trouverEvenementParId(id)) {
        m_idEvenementCourant = id;
        remplirFicheEvenement(*e);
    }
}

void MainWindow::onCalendrierEvenementClicked(const QDate &date)
{
    // (le .ui met déjà à jour le champ Date) – sélectionne l'événement de ce jour s'il existe
    for (int r = 0; r < m_evenementsVisibles.size(); ++r) {
        if (m_evenementsVisibles[r].date() == date) {
            ui->tableEventsEvt->selectRow(r);
            return;
        }
    }
}

// ======================================================================
//  Navigation : tableau de bord, Calendrier, par type, par lieu, clients invités
// ======================================================================
void MainWindow::afficherListeEvenements()
{
    ui->stackPagesEvt->setCurrentWidget(ui->pageEvenementsEvt);
}

void MainWindow::afficherCalendrierEvenements()
{
    ui->stackPagesEvt->setCurrentWidget(ui->pageCalendrierEvt);
    majListeJourEvenement();
}

void MainWindow::afficherEvenementsParType()
{
    majBarresEvenement();
    ui->stackPagesEvt->setCurrentWidget(ui->pageParTypeEvt);
}

void MainWindow::afficherEvenementsParLieu()
{
    majLieuxEvenement();
    ui->stackPagesEvt->setCurrentWidget(ui->pageParLieuEvt);
}

void MainWindow::afficherClientsEvenement()
{
    remplirClientsEvenement();
    ui->stackPagesEvt->setCurrentWidget(ui->pageClientsEvt);
}

void MainWindow::majListeJourEvenement()
{
    const QDate d = ui->calendarEvt->selectedDate();
    ui->lblJourDateEvt->setText(QLocale(QLocale::French, QLocale::France).toString(d, "dddd d MMMM yyyy"));

    QVector<Evenement> day;
    for (const Evenement &e : m_evenements)
        if (e.date() == d)
            day.push_back(e);
    std::sort(day.begin(), day.end(), [](const Evenement &a, const Evenement &b) { return a.heure() < b.heure(); });

    ui->listJourEvt->clear();
    for (const Evenement &e : day) {
        auto *it = new QListWidgetItem(QString("%1  ·  %2\n%3   —   %4").arg(e.heure(), e.nom(), e.lieu(), e.statut()));
        it->setData(Qt::UserRole, e.id());
        ui->listJourEvt->addItem(it);
    }
    if (day.isEmpty()) {
        auto *it = new QListWidgetItem("Aucun événement à cette date.");
        it->setFlags(Qt::NoItemFlags);
        ui->listJourEvt->addItem(it);
    } else {
        ui->listJourEvt->setCurrentRow(0);
    }
    ui->btnOuvrirFicheEvt->setEnabled(!day.isEmpty());
}

void MainWindow::ouvrirEvenementDuJour()
{
    if (QListWidgetItem *it = ui->listJourEvt->currentItem())
        onJourEvenementActivated(it);
}

void MainWindow::onJourEvenementActivated(QListWidgetItem *item)
{
    if (!item || !item->data(Qt::UserRole).isValid())
        return;
    ouvrirEvenementDansFiche(item->data(Qt::UserRole).toInt());
}

void MainWindow::ouvrirEvenementDansFiche(int id)
{
    const Evenement *e = trouverEvenementParId(id);
    if (!e)
        return;
    bool visible = false;
    for (const Evenement &v : std::as_const(m_evenementsVisibles))
        if (v.id() == id) { visible = true; break; }
    if (!visible)
        onReinitialiserEvenementClicked();                   // un filtre ou une recherche masque l'événement

    ui->btnNavEvenementsEvt->setChecked(true);               // retour au tableau de bord
    ui->stackPagesEvt->setCurrentWidget(ui->pageEvenementsEvt);
    for (int r = 0; r < m_evenementsVisibles.size(); ++r) {
        if (m_evenementsVisibles[r].id() == id) {
            ui->tableEventsEvt->selectRow(r);
            break;
        }
    }
    m_idEvenementCourant = id;
    remplirFicheEvenement(*e);                               // la fiche affiche l'événement choisi
}

void MainWindow::onAjouterEvenementClicked()
{
    ui->tableEventsEvt->clearSelection();
    viderFicheEvenement();
    ui->lblFicheTitleEvt->setText("Nouvel événement");
    ui->lineNomEvt->setFocus();
}

void MainWindow::onAnnulerEvenementClicked()
{
    // le .ui vide d'abord les champs ; on restaure ensuite l'événement courant
    if (const Evenement *e = trouverEvenementParId(m_idEvenementCourant))
        remplirFicheEvenement(*e);
    else
        viderFicheEvenement();
}

void MainWindow::onReinitialiserEvenementClicked()
{
    for (QComboBox *c : { ui->comboStatutEvt, ui->comboTypeEvt, ui->comboLieuEvt, ui->comboClientEvt, ui->comboTriEvt }) {
        const bool old = c->blockSignals(true);
        c->setCurrentIndex(0);
        c->blockSignals(old);
    }
    ui->lineSearchEvt->clear();
    remplirTableEvenements(m_idEvenementCourant);
}

void MainWindow::modifierEvenement()
{
    if (idEvenementSelectionne() < 0 && m_idEvenementCourant < 0) {
        QMessageBox::information(ui->PEvenement, "Modifier", "Sélectionnez d'abord un événement dans le tableau.");
        return;
    }
    ui->lblFicheTitleEvt->setText(QString("Modification  #%1").arg(m_idEvenementCourant));
}

void MainWindow::supprimerEvenement()
{
    const int id = idEvenementSelectionne();
    const Evenement *e = trouverEvenementParId(id);
    if (!e) {
        QMessageBox::information(ui->PEvenement, "Supprimer", "Sélectionnez d'abord un événement dans le tableau.");
        return;
    }
    QMessageBox box(QMessageBox::Question, "Supprimer",
                    QString("Voulez-vous vraiment supprimer « %1 » ?").arg(e->nom()),
                    QMessageBox::Yes | QMessageBox::No, ui->PEvenement);
    box.button(QMessageBox::Yes)->setText("Oui");
    box.button(QMessageBox::No)->setText("Non");
    if (box.exec() != QMessageBox::Yes)
        return;

    if (!Evenement::supprimer(id)) {
        qWarning() << "Evenements : suppression impossible :" << Evenement::derniereErreur();
        QMessageBox::critical(ui->PEvenement, "Supprimer", "La suppression a échoué.\n" + Evenement::derniereErreur());
        return;
    }
    // l'affiche générée disparaît avec l'événement
    if (m_afficheService && m_afficheService->isRunning() && m_afficheService->runningEventId() == id)
        m_afficheService->cancel();
    QFile::remove(cheminAfficheEvenement(id));
    QSettings().remove(QString("evenements/affiches/%1").arg(id));
    QSettings().remove(QString("evenements/entres/%1").arg(id));

    chargerEvenements();
    viderFicheEvenement();
    rafraichirEvenements(-1);
}

void MainWindow::enregistrerEvenement()
{
    sauvegarderFicheEvenement(false);
}

// Enregistre la fiche (création ou modification). silencieux = true : pas de message « Enregistré »
// et pas de génération automatique (utilisé par « Générer l'affiche »). Renvoie false si la fiche est invalide.
bool MainWindow::sauvegarderFicheEvenement(bool silencieux)
{
    Evenement e = donneesFicheEvenement();

    // controle de saisie (memes regles que les contraintes de la table, cf. Evenement::valider)
    if (e.nom().isEmpty()) {
        QMessageBox::warning(ui->PEvenement, "Champ obligatoire", "Le nom de l'événement est obligatoire.");
        ui->lineNomEvt->setFocus();
        return false;
    }
    if (!nomEvenementValide(e.nom())) {
        QMessageBox::warning(ui->PEvenement, "Nom invalide", "Le nom de l'événement ne doit contenir que des lettres.");
        ui->lineNomEvt->setFocus();
        return false;
    }
    if (e.lieu().isEmpty()) {
        QMessageBox::warning(ui->PEvenement, "Champ obligatoire", "Le lieu est obligatoire.");
        ui->lineLieuEvt->setFocus();
        return false;
    }
    QString erreur;
    if (!e.valider(&erreur)) {
        QMessageBox::warning(ui->PEvenement, "Saisie invalide", erreur);
        return false;
    }

    const bool nouveau = (m_idEvenementCourant < 0);
    bool ok;
    if (nouveau) {
        ok = e.ajouter();                       // INSERT : renseigne e.id()
    } else {
        e.setId(m_idEvenementCourant);
        ok = e.modifier();                      // UPDATE (l'affiche déjà générée est conservée)
    }
    if (!ok) {
        qWarning() << "Evenements : enregistrement impossible :" << Evenement::derniereErreur();
        QMessageBox::critical(ui->PEvenement, "Enregistrer", "L'enregistrement a échoué.\n" + Evenement::derniereErreur());
        return false;
    }

    m_idEvenementCourant = e.id();
    chargerEvenements();
    rafraichirEvenements(e.id());
    ui->lblFicheTitleEvt->setText(QString("Fiche événement  #%1").arg(e.id()));
    actualiserComptageEvenement();                     // la capacité a pu changer : mise à jour de la borne
    if (silencieux)
        return true;
    QMessageBox::information(ui->PEvenement, "Enregistré", "L'événement a été enregistré avec succès.");

    // Création d'un événement : l'affiche est générée automatiquement (si l'IA est configurée)
    const PosterSettings reglagesIA = PosterSettings::load();
    if (nouveau && reglagesIA.configured() && reglagesIA.autoGenerate && !m_afficheService->isRunning()) {
        if (const Evenement *enregistre = trouverEvenementParId(e.id()))
            lancerAfficheEvenement(*enregistre, false);
    }
    return true;
}

void MainWindow::choisirImageEvenement()
{
    const QString path = QFileDialog::getOpenFileName(this, "Choisir une image", QString(),
                                                      "Images (*.png *.jpg *.jpeg *.bmp *.webp)");
    if (path.isEmpty()) return;
    m_imageEvenementCourante = path;
    definirApercuEvenement(path);
}

void MainWindow::rechercherEvenements(const QString &)   { remplirTableEvenements(m_idEvenementCourant); }
void MainWindow::trierEvenements(int)                    { remplirTableEvenements(m_idEvenementCourant); }
void MainWindow::filtrerEvenements(int)                  { remplirTableEvenements(m_idEvenementCourant); }

// ======================================================================
//  Clients invités : table CLIENT partagée avec le module Clients
// ======================================================================
QString MainWindow::photoClientEvenement(int idClient) const
{
    if (idClient <= 0)
        return QString();
    const QString p = QSettings().value(QString("evenements/photosClients/%1").arg(idClient)).toString();
    return (!p.isEmpty() && QFileInfo::exists(p)) ? p : QString();
}

void MainWindow::definirPhotoClientEvenement(int idClient, const QString &photo)
{
    if (idClient <= 0)
        return;
    QSettings reglages;
    const QString cle = QString("evenements/photosClients/%1").arg(idClient);
    const QString ancienne = reglages.value(cle).toString();
    const QString dir = dossierDonneesEvenement() + "/clients";
    if (photo.isEmpty()) {
        if (ancienne.startsWith(dir))
            QFile::remove(ancienne);
        reglages.remove(cle);
        return;
    }
    if (photo == ancienne)
        return;
    // copie dans le dossier de données (le chemin reste valide si l'original est déplacé)
    QDir().mkpath(dir);
    const QString dest = QString("%1/%2_%3").arg(dir).arg(QDateTime::currentMSecsSinceEpoch()).arg(QFileInfo(photo).fileName());
    const QString garde = QFile::copy(photo, dest) ? dest : photo;
    if (ancienne.startsWith(dir) && ancienne != garde)
        QFile::remove(ancienne);
    reglages.setValue(cle, garde);
}

QVector<ClientInviteEvenement> MainWindow::construireClientsEvenement() const
{
    // Un client = une ligne de la table CLIENT : coordonnees et code d'acces (genere par le module Clients)
    QVector<ClientInviteEvenement> res;
    for (const ClientEvenement &cl : m_clientsEvenement) {
        ClientInviteEvenement ci;
        ci.id = cl.id;
        ci.nom = cl.nomComplet();
        ci.image = photoClientEvenement(cl.id);
        ci.email = cl.email;
        ci.telephone = cl.telephone;
        ci.niveau = cl.niveau;
        ci.statut = cl.statut;
        ci.codeAcces = cl.codeAcces;
        res.push_back(ci);
    }
    QCollator col{ QLocale(QLocale::French) };
    std::sort(res.begin(), res.end(), [&col](const ClientInviteEvenement &a, const ClientInviteEvenement &b) {
        return col.compare(a.nom, b.nom) < 0;
    });
    return res;
}

void MainWindow::remplirClientsEvenement()
{
    const QString q = ui->lineSearchClientsEvt->text().trimmed();
    m_clientsInvitesAffiches.clear();
    for (const ClientInviteEvenement &ci : construireClientsEvenement()) {
        if (q.isEmpty()
            || ci.nom.contains(q, Qt::CaseInsensitive)
            || ci.email.contains(q, Qt::CaseInsensitive)
            || ci.telephone.contains(q, Qt::CaseInsensitive)
            || ci.codeAcces.contains(q, Qt::CaseInsensitive))
            m_clientsInvitesAffiches.push_back(ci);
    }

    // Colonnes : 0 Client (photo + nom) | 1 E-mail | 2 Téléphone | 3 Niveau | 4 Code d'accès | 5 Statut
    QTableWidget *t = ui->tableClientsEvt;
    t->setRowCount(0);
    t->setRowCount(m_clientsInvitesAffiches.size());
    for (int r = 0; r < m_clientsInvitesAffiches.size(); ++r) {
        const ClientInviteEvenement &ci = m_clientsInvitesAffiches[r];
        const QStringList cells = { ci.nom, ci.email, ci.telephone, ci.niveau,
                                    ci.codeAcces.isEmpty() ? QStringLiteral("—") : ci.codeAcces, ci.statut };
        for (int k = 0; k < cells.size(); ++k) {
            auto *it = new QTableWidgetItem(cells[k]);
            it->setToolTip(cells[k]);
            it->setTextAlignment((k >= 3 ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignVCenter);
            if (k == 0) {
                QFont f = it->font();
                f.setBold(true);
                it->setFont(f);
                if (!ci.image.isEmpty())
                    it->setIcon(QIcon(QPixmap(ci.image).scaled(34, 34, Qt::KeepAspectRatioByExpanding,
                                                               Qt::SmoothTransformation)));
            }
            t->setItem(r, k, it);
        }
    }
    QHeaderView *h = t->horizontalHeader();
    for (int k = 0; k < 5; ++k)
        h->setSectionResizeMode(k, QHeaderView::ResizeToContents);
    h->setSectionResizeMode(5, QHeaderView::Interactive);
    h->resizeSection(5, std::max(h->sectionSize(5), 160));
    t->resizeRowsToContents();
    for (int r = 0; r < t->rowCount(); ++r)
        t->setRowHeight(r, std::max(44, t->rowHeight(r)));

    const int n = m_clientsInvitesAffiches.size();
    ui->lblNbClientsEvt->setText(QString("%1 client%2").arg(n).arg(n > 1 ? "s" : ""));
}

void MainWindow::majComboClientsEvenement()
{
    QComboBox *cb = ui->comboClientFormEvt;
    const int cur = cb->currentData().toInt();
    QVector<ClientEvenement> tries = m_clientsEvenement;
    QCollator col{ QLocale(QLocale::French) };
    std::sort(tries.begin(), tries.end(), [&col](const ClientEvenement &a, const ClientEvenement &b) {
        return col.compare(a.nomComplet(), b.nomComplet()) < 0;
    });
    const bool old = cb->blockSignals(true);
    cb->clear();
    cb->addItem(tries.isEmpty() ? QStringLiteral("— Aucun client enregistré —") : QStringLiteral("— Aucun client —"), 0);
    for (const ClientEvenement &c : std::as_const(tries))
        cb->addItem(c.nomComplet(), c.id);
    const int idx = cb->findData(cur);
    cb->setCurrentIndex(idx >= 0 ? idx : 0);
    cb->blockSignals(old);
}

void MainWindow::selectionnerClientFicheEvenement(int idClient)
{
    const int idx = ui->comboClientFormEvt->findData(idClient);
    ui->comboClientFormEvt->setCurrentIndex(idx >= 0 ? idx : 0);
}

void MainWindow::selectionnerLigneClientEvenement(int idClient)
{
    for (int r = 0; r < m_clientsInvitesAffiches.size(); ++r) {
        if (m_clientsInvitesAffiches[r].id == idClient) {
            ui->tableClientsEvt->selectRow(r);
            ui->tableClientsEvt->scrollToItem(ui->tableClientsEvt->item(r, 0));
            return;
        }
    }
}

// Fenêtre « Nouveau client » / « Modifier le client » : mêmes contrôles que le module Clients
bool MainWindow::dialogueClientEvenement(ClientEvenement &c, QString &photo, bool nouveau)
{
    ClientDialog dlg(nouveau ? "Nouveau client" : "Modifier le client", ui->PEvenement);
    dlg.setClient(c.nom, c.prenom, c.email, c.telephone, photo);
    const int idPropre = c.id;
    const QString niveau = c.niveau.isEmpty() ? QStringLiteral("Bronze") : c.niveau;
    const QString statut = c.statut.isEmpty() ? QStringLiteral("Actif") : c.statut;
    dlg.setCheckFunction([this, idPropre, niveau, statut](const ClientDialog &d) -> QString {
        Client essai(idPropre, d.nom(), d.prenom(), d.email(), d.telephone(), niveau, statut);
        QString message;
        if (!essai.valider(&message))
            return message;
        for (const ClientEvenement &autre : std::as_const(m_clientsEvenement))
            if (autre.id != idPropre && autre.email.compare(d.email(), Qt::CaseInsensitive) == 0)
                return QStringLiteral("Un client avec cet email existe déjà : %1.").arg(autre.nomComplet());
        return QString();
    });
    if (dlg.exec() != QDialog::Accepted)
        return false;
    c.nom = dlg.nom();
    c.prenom = dlg.prenom();
    c.email = dlg.email();
    c.telephone = dlg.telephone();
    c.niveau = niveau;
    c.statut = statut;
    photo = dlg.imagePath();
    return true;
}

// INSERT / UPDATE dans la table CLIENT (classe Client du module Clients) ; renseigne c.id
bool MainWindow::enregistrerClientEvenement(ClientEvenement &c, bool nouveau)
{
    Client cl(nouveau ? 0 : c.id, c.nom, c.prenom, c.email, c.telephone, c.niveau, c.statut);
    const bool ok = nouveau ? cl.ajouter() : cl.modifier();
    if (!ok) {
        qWarning() << "Evenements : enregistrement du client impossible :" << cl.derniereErreur();
        QMessageBox::critical(ui->PEvenement, "Client", "L'enregistrement du client a échoué.\n" + cl.derniereErreur());
        return false;
    }
    chargerClientsEvenement();
    if (nouveau) {                                   // l'ID vient de CLIENT_SEQ : on le retrouve par l'email (unique)
        for (const ClientEvenement &x : std::as_const(m_clientsEvenement))
            if (x.email.compare(c.email, Qt::CaseInsensitive) == 0) { c.id = x.id; break; }
        if (c.id > 0) {                              // le module Clients lui genere aussitot son code d'acces
            Cli::Client::codePourClient(c.id);
            chargerClientsEvenement();
        }
    }
    return true;
}

void MainWindow::ajouterClientEvenement()
{
    ClientEvenement c;
    QString photo;
    if (!dialogueClientEvenement(c, photo, true) || !enregistrerClientEvenement(c, true))
        return;
    definirPhotoClientEvenement(c.id, photo);
    ui->lineSearchClientsEvt->clear();
    rafraichirEvenements();                          // le client est aussitôt disponible dans la fiche événement
    selectionnerLigneClientEvenement(c.id);
}

void MainWindow::modifierClientEvenement()
{
    const int row = ui->tableClientsEvt->currentRow();
    if (row < 0 || row >= m_clientsInvitesAffiches.size() || ui->tableClientsEvt->selectedItems().isEmpty()) {
        QMessageBox::information(ui->PEvenement, "Modifier le client", "Sélectionnez d'abord un client dans le tableau.");
        return;
    }
    const int id = m_clientsInvitesAffiches[row].id;
    const ClientEvenement *cur = trouverClientEvenement(id);
    if (!cur)
        return;
    ClientEvenement modifie = *cur;
    QString photo = photoClientEvenement(id);
    if (!dialogueClientEvenement(modifie, photo, false) || !enregistrerClientEvenement(modifie, false))
        return;
    definirPhotoClientEvenement(id, photo);
    chargerEvenements();                             // le nouveau nom apparaît dans tous les événements du client
    rafraichirEvenements();
    selectionnerLigneClientEvenement(id);
}

void MainWindow::supprimerClientEvenement()
{
    const int row = ui->tableClientsEvt->currentRow();
    if (row < 0 || row >= m_clientsInvitesAffiches.size() || ui->tableClientsEvt->selectedItems().isEmpty()) {
        QMessageBox::information(ui->PEvenement, "Supprimer le client", "Sélectionnez d'abord un client dans le tableau.");
        return;
    }
    const ClientInviteEvenement info = m_clientsInvitesAffiches[row];
    QMessageBox box(QMessageBox::Question, "Supprimer le client",
                    QString("Voulez-vous vraiment supprimer le client « %1 » ?").arg(info.nom),
                    QMessageBox::Yes | QMessageBox::No, ui->PEvenement);
    box.button(QMessageBox::Yes)->setText("Oui");
    box.button(QMessageBox::No)->setText("Non");
    if (box.exec() != QMessageBox::Yes)
        return;
    Client cl(info.id);
    if (!cl.supprimer()) {
        QMessageBox::critical(ui->PEvenement, "Supprimer le client",
                              "La suppression a échoué (le client est peut-être utilisé par un autre module).\n"
                                  + cl.derniereErreur());
        return;
    }
    definirPhotoClientEvenement(info.id, QString());
    chargerClientsEvenement();
    rafraichirEvenements();
}

void MainWindow::nouveauClientDepuisFicheEvenement()
{
    ClientEvenement c;
    QString photo;
    if (!dialogueClientEvenement(c, photo, true) || !enregistrerClientEvenement(c, true))
        return;
    definirPhotoClientEvenement(c.id, photo);
    rafraichirEvenements();                          // met à jour la liste des clients (fiche, filtres, page Clients)
    selectionnerClientFicheEvenement(c.id);          // et sélectionne le nouveau client dans la fiche
}

// ======================================================================
//  Page « Clients invités » : « Tous les clients » et exports PDF
// ======================================================================
void MainWindow::onTousLesClientsEvenement()
{
    // 1) affiche tous les clients (efface la recherche en cours)
    ui->lineSearchClientsEvt->clear();
    remplirClientsEvenement();
    ui->stackPagesEvt->setCurrentWidget(ui->pageClientsEvt);
    // 2) génère Tous_Les_Clients.pdf : toutes les lignes et toutes les colonnes du tableau
    telechargerPdfClientsEvenement(m_clientsInvitesAffiches, "Tous_Les_Clients", QString());
}

void MainWindow::telechargerPdfClientsEvenement(const QVector<ClientInviteEvenement> &lignes, const QString &nomBase,
                                                const QString &filtre)
{
    if (lignes.isEmpty()) {
        QMessageBox::information(ui->PEvenement, "Exporter PDF", "Il n'y a aucun client à exporter.");
        return;
    }
    const QString path = cheminTelechargementEvenement(nomBase);
    if (!ecrirePdfClientsEvenement(path, lignes, filtre)) {
        QMessageBox::warning(ui->PEvenement, "Exporter PDF",
                             "Le fichier PDF n'a pas pu être créé :\n" + QDir::toNativeSeparators(path));
        return;
    }
    QMessageBox box(QMessageBox::Information, "Exporter PDF",
                    QString("Le fichier PDF a été téléchargé dans votre dossier Téléchargements :\n%1\n\n%2 client%3 exporté%3.")
                        .arg(QDir::toNativeSeparators(path)).arg(lignes.size()).arg(lignes.size() > 1 ? "s" : ""),
                    QMessageBox::NoButton, ui->PEvenement);
    QPushButton *ouvrirPdf     = box.addButton("Ouvrir le PDF", QMessageBox::AcceptRole);
    QPushButton *ouvrirDossier = box.addButton("Ouvrir le dossier", QMessageBox::ActionRole);
    box.addButton("Fermer", QMessageBox::RejectRole);
    box.exec();
    if (box.clickedButton() == ouvrirPdf)
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    else if (box.clickedButton() == ouvrirDossier)
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
}

bool MainWindow::ecrirePdfClientsEvenement(const QString &path, const QVector<ClientInviteEvenement> &rows,
                                           const QString &filter) const
{
    QPdfWriter pdf(path);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageOrientation(QPageLayout::Landscape);
    pdf.setResolution(150);
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
    pdf.setTitle("Liste de tous les clients");
    pdf.setCreator("SmartStitch");

    QPainter p;
    if (!p.begin(&pdf))
        return false;
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    const qreal dpmm = 150.0 / 25.4;                          // pixels par millimètre
    auto mm = [dpmm](qreal v) { return v * dpmm; };
    const qreal pageW = pdf.width(), pageH = pdf.height();
    const qreal margin = mm(12);
    const qreal tableW = pageW - 2 * margin;

    QFont base; base.setPointSizeF(9.5);
    QFont bold = base; bold.setBold(true);
    const QFontMetricsF fm(base, &pdf);                       // métriques liées au PDF (150 dpi)

    const QStringList heads = { "Client", "E-mail", "Téléphone", "Niveau", "Code d'accès", "Statut" };
    const qreal wr[] = { 0.22, 0.28, 0.14, 0.10, 0.14, 0.12 };
    qreal cw[6];
    for (int i = 0; i < 6; ++i) cw[i] = tableW * wr[i];
    const qreal padX = mm(2.5), padY = mm(2.2), photo = mm(9);
    const qreal headH = mm(12);

    auto cellText = [](const ClientInviteEvenement &c, int k) {
        switch (k) {
        case 1: return c.email;
        case 2: return c.telephone;
        case 3: return c.niveau;
        case 4: return c.codeAcces.isEmpty() ? QStringLiteral("—") : c.codeAcces;
        default: return c.statut;
        }
    };
    QVector<qreal> rowH(rows.size());
    for (int r = 0; r < rows.size(); ++r) {
        qreal hmax = photo;
        for (int k = 1; k < 6; ++k)
            hmax = std::max(hmax, fm.boundingRect(QRectF(0, 0, cw[k] - 2 * padX, 10000),
                                                  Qt::TextWordWrap, cellText(rows[r], k)).height());
        hmax = std::max(hmax, fm.boundingRect(QRectF(0, 0, cw[0] - 2 * padX - photo - mm(3), 10000),
                                              Qt::TextWordWrap, rows[r].nom).height());
        rowH[r] = hmax + 2 * padY;
    }

    // pagination : l'en-tête de page occupe 30 mm, le pied 12 mm
    const qreal top = mm(30), bottom = pageH - mm(14);
    QVector<QPair<int, int>> pages;                           // [début, fin[ de chaque page
    for (int r = 0; r < rows.size();) {
        qreal y = top + headH;
        int start = r;
        while (r < rows.size() && (r == start || y + rowH[r] <= bottom)) { y += rowH[r]; ++r; }
        pages.push_back({ start, r });
    }

    const QColor navy("#1F3A4D"), ink("#1F2933"), grey("#5F707D"), line("#EADFD0"), alt("#FBF8F1");
    const QString stamp = QDateTime::currentDateTime().toString("dd/MM/yyyy 'à' HH:mm");

    for (int pg = 0; pg < pages.size(); ++pg) {
        if (pg > 0)
            pdf.newPage();

        p.setPen(Qt::NoPen);                                  // --- bandeau de titre ---
        p.setBrush(navy);
        p.drawRect(QRectF(0, 0, pageW, mm(22)));
        p.setBrush(QColor("#8B1E2D"));
        p.drawRect(QRectF(0, mm(22), pageW, mm(1.2)));
        QFont tf = base; tf.setPointSizeF(20); tf.setBold(true);
        p.setFont(tf);
        p.setPen(Qt::white);
        p.drawText(QRectF(margin, 0, tableW * 0.7, mm(22)), Qt::AlignVCenter | Qt::AlignLeft,
                   "Liste de tous les clients");
        QFont sf = base; sf.setPointSizeF(10);
        p.setFont(sf);
        p.setPen(QColor("#D9CFB8"));
        p.drawText(QRectF(margin, 0, tableW, mm(22)), Qt::AlignVCenter | Qt::AlignRight,
                   "SmartStitch — Gestion des événements");

        QString sub = QString("Généré le %1  ·  %2 client%3").arg(stamp).arg(rows.size()).arg(rows.size() > 1 ? "s" : "");
        if (!filter.isEmpty())
            sub += QString("  ·  Recherche : « %1 »").arg(filter);
        p.setFont(base);
        p.setPen(grey);
        p.drawText(QRectF(margin, mm(25), tableW, mm(6)), Qt::AlignVCenter | Qt::AlignLeft, sub);

        qreal y = top;                                        // --- en-tête du tableau (chaque page) ---
        p.setPen(Qt::NoPen);
        p.setBrush(navy);
        p.drawRoundedRect(QRectF(margin, y, tableW, headH), mm(1.5), mm(1.5));
        p.setFont(bold);
        p.setPen(Qt::white);
        qreal x = margin;
        for (int k = 0; k < 6; ++k) {
            const Qt::Alignment al = (k >= 3) ? Qt::AlignHCenter : Qt::AlignLeft;
            p.drawText(QRectF(x + padX, y, cw[k] - 2 * padX, headH), Qt::AlignVCenter | al | Qt::TextWordWrap, heads[k]);
            x += cw[k];
        }
        y += headH;

        for (int r = pages[pg].first; r < pages[pg].second; ++r) {   // --- lignes ---
            const ClientInviteEvenement &c = rows[r];
            const qreal rh = rowH[r];
            p.setPen(Qt::NoPen);
            p.setBrush((r % 2) ? alt : QColor(Qt::white));
            p.drawRect(QRectF(margin, y, tableW, rh));
            p.setPen(QPen(line, 1));
            p.drawLine(QPointF(margin, y + rh), QPointF(margin + tableW, y + rh));

            const QRectF ph(margin + padX, y + (rh - photo) / 2, photo, photo);   // photo (ou initiales) + nom
            QPainterPath circle;
            circle.addEllipse(ph);
            QPixmap px;
            if (!c.image.isEmpty())
                px.load(c.image);
            p.save();
            if (!px.isNull()) {
                p.setClipPath(circle);
                px = px.scaled(ph.size().toSize(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
                p.drawPixmap(ph.topLeft() - QPointF((px.width() - ph.width()) / 2, (px.height() - ph.height()) / 2), px);
            } else {
                p.setPen(Qt::NoPen);
                p.setBrush(QColor("#F4DFE2"));
                p.drawPath(circle);
                QString ini;
                for (const QString &w : c.nom.split(' ', Qt::SkipEmptyParts))
                    if (ini.size() < 2) ini += w.at(0).toUpper();
                p.setFont(bold);
                p.setPen(navy);
                p.drawText(ph, Qt::AlignCenter, ini);
            }
            p.restore();
            p.setFont(bold);
            p.setPen(ink);
            p.drawText(QRectF(margin + padX + photo + mm(3), y, cw[0] - 2 * padX - photo - mm(3), rh),
                       Qt::AlignVCenter | Qt::AlignLeft | Qt::TextWordWrap, c.nom);

            p.setFont(base);
            x = margin + cw[0];
            for (int k = 1; k < 6; ++k) {
                const Qt::Alignment al = (k >= 3) ? Qt::AlignHCenter : Qt::AlignLeft;
                p.setPen(ink);
                p.drawText(QRectF(x + padX, y, cw[k] - 2 * padX, rh), Qt::AlignVCenter | al | Qt::TextWordWrap,
                           cellText(c, k));
                x += cw[k];
            }
            y += rh;
        }

        p.setPen(QPen(line, 1));                              // --- pied de page ---
        p.drawLine(QPointF(margin, pageH - mm(11)), QPointF(margin + tableW, pageH - mm(11)));
        p.setFont(sf);
        p.setPen(grey);
        p.drawText(QRectF(margin, pageH - mm(10), tableW / 2, mm(7)), Qt::AlignVCenter | Qt::AlignLeft, "SmartStitch");
        p.drawText(QRectF(margin, pageH - mm(10), tableW, mm(7)), Qt::AlignVCenter | Qt::AlignRight,
                   QString("Page %1 / %2").arg(pg + 1).arg(pages.size()));
    }
    p.end();
    return QFileInfo::exists(path);
}

// ======================================================================
//  Invitation (export PDF) : coordonnées du client + événement + code d'accès personnel
//
//  Aucune table de plus : l'invitation est composée à la demande avec la table CLIENT (coordonnées et
//  CODE_ACCES, généré par le module Clients et vérifié par le clavier de contrôle d'accès) et la table
//  EVENEMENT. Le modèle relationnel valide n'a pas de relation Client - Événement : la liste des invités
//  n'est donc pas conservée, le PDF est simplement regénéré quand on en a besoin.
// ======================================================================
void MainWindow::exporterInvitationClient()
{
    // page « Clients » : client sélectionné, événement au choix
    const int row = ui->tableClientsEvt->currentRow();
    if (row < 0 || row >= m_clientsInvitesAffiches.size() || ui->tableClientsEvt->selectedItems().isEmpty()) {
        QMessageBox::information(ui->PEvenement, "Invitation",
                                 "Sélectionnez d'abord un client dans le tableau, puis cliquez sur « Invitation PDF » "
                                 "pour générer son invitation.");
        return;
    }
    const ClientEvenement *cl = trouverClientEvenement(m_clientsInvitesAffiches[row].id);
    if (!cl)
        return;
    if (m_evenements.isEmpty()) {
        QMessageBox::information(ui->PEvenement, "Invitation", "Aucun événement n'est enregistré : créez d'abord un événement.");
        return;
    }

    // événements à venir d'abord (du plus proche au plus lointain), puis les passés (du plus récent au plus ancien)
    QVector<const Evenement *> liste;
    for (const Evenement &e : std::as_const(m_evenements))
        liste.push_back(&e);
    const QDate aujourdhui = QDate::currentDate();
    std::sort(liste.begin(), liste.end(), [aujourdhui](const Evenement *a, const Evenement *b) {
        const bool aVenir = a->date() >= aujourdhui, bVenir = b->date() >= aujourdhui;
        if (aVenir != bVenir)
            return aVenir;
        return aVenir ? a->date() < b->date() : a->date() > b->date();
    });
    QStringList libelles;
    int choisi = 0;
    for (int i = 0; i < liste.size(); ++i) {
        const Evenement *e = liste[i];
        libelles << QString("%1 — %2 (%3)").arg(e->date().toString(kFormatDateEvenement), e->nom(), e->lieu());
        if (e->id() == m_idEvenementCourant)
            choisi = i;
    }
    bool ok = false;
    const QString texte = QInputDialog::getItem(ui->PEvenement, "Invitation",
                                                QString("Événement auquel inviter %1 :").arg(cl->nomComplet()),
                                                libelles, choisi, false, &ok);
    const int idx = libelles.indexOf(texte);
    if (!ok || idx < 0)
        return;
    const Evenement evenement = *liste[idx];           // copies : la liste des clients peut être relue pendant l'export
    const ClientEvenement client = *cl;
    telechargerInvitation(evenement, client);
}

void MainWindow::exporterInvitationEvenement()
{
    // page « Événements » : événement sélectionné, client au choix
    const int id = idEvenementSelectionne();
    const Evenement *e = id >= 0 ? trouverEvenementParId(id) : nullptr;
    if (!e) {
        QMessageBox::information(ui->PEvenement, "Invitation",
                                 "Sélectionnez d'abord un événement dans le tableau, puis cliquez sur « Invitation PDF » "
                                 "pour générer l'invitation d'un client.");
        return;
    }
    if (m_clientsEvenement.isEmpty()) {
        QMessageBox::information(ui->PEvenement, "Invitation",
                                 "Aucun client n'est enregistré : ajoutez d'abord un client (module Clients).");
        return;
    }
    QStringList libelles;
    for (const ClientEvenement &c : std::as_const(m_clientsEvenement))
        libelles << (c.email.isEmpty() ? c.nomComplet() : c.nomComplet() + " — " + c.email);
    bool ok = false;
    const QString texte = QInputDialog::getItem(ui->PEvenement, "Invitation",
                                                QString("Client à inviter à « %1 » :").arg(e->nom()),
                                                libelles, 0, false, &ok);
    const int idx = libelles.indexOf(texte);
    if (!ok || idx < 0)
        return;
    const Evenement evenement = *e;
    const ClientEvenement client = m_clientsEvenement[idx];
    telechargerInvitation(evenement, client);
}

void MainWindow::telechargerInvitation(const Evenement &e, const ClientEvenement &c)
{
    // Le code vient de la table CLIENT ; s'il manque, le module Clients le génère et l'enregistre.
    QString code = c.codeAcces;
    if (code.isEmpty()) {
        code = Cli::Client::codePourClient(c.id);
        if (code.isEmpty()) {
            QMessageBox::warning(ui->PEvenement, "Invitation",
                                 "Le code d'accès de ce client n'a pas pu être lu ni généré.\n"
                                 "Vérifiez que la colonne CLIENT.CODE_ACCES existe (script SQL de l'équipe).");
            return;
        }
        chargerClientsEvenement();                     // le tableau de la page Clients affiche le nouveau code
        remplirClientsEvenement();
    }

    const QString path = cheminTelechargementEvenement("Invitation_" + nomFichierSurEvenement(c.nomComplet()) + "_"
                                                       + nomFichierSurEvenement(e.nom()));
    if (!ecrireInvitationPdf(path, e, c, code)) {
        QMessageBox::warning(ui->PEvenement, "Invitation",
                             "Le fichier PDF n'a pas pu être créé :\n" + QDir::toNativeSeparators(path));
        return;
    }
    QMessageBox box(QMessageBox::Information, "Invitation",
                    QString("L'invitation de %1 a été téléchargée dans votre dossier Téléchargements :\n%2")
                        .arg(c.nomComplet(), QDir::toNativeSeparators(path)),
                    QMessageBox::NoButton, ui->PEvenement);
    QPushButton *ouvrirPdf     = box.addButton("Ouvrir le PDF", QMessageBox::AcceptRole);
    QPushButton *ouvrirDossier = box.addButton("Ouvrir le dossier", QMessageBox::ActionRole);
    box.addButton("Fermer", QMessageBox::RejectRole);
    box.exec();
    if (box.clickedButton() == ouvrirPdf)
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    else if (box.clickedButton() == ouvrirDossier)
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
}

bool MainWindow::ecrireInvitationPdf(const QString &path, const Evenement &e, const ClientEvenement &c,
                                     const QString &codeAcces) const
{
    QPdfWriter pdf(path);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageOrientation(QPageLayout::Portrait);
    pdf.setResolution(150);
    pdf.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
    pdf.setTitle("Invitation");
    pdf.setCreator("SmartStitch");

    QPainter p;
    if (!p.begin(&pdf))
        return false;
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    const qreal dpmm = 150.0 / 25.4;                          // pixels par millimètre
    auto mm = [dpmm](qreal v) { return v * dpmm; };
    const qreal W = pdf.width(), H = pdf.height();
    const qreal margin = mm(15), cw = W - 2 * margin;

    auto font = [](qreal pt, bool bold = false) {
        QFont f;
        f.setPointSizeF(pt);
        f.setBold(bold);
        return f;
    };

    const QColor navy("#1F3A4D"), red("#8B1E2D"), ink("#1F2933"), grey("#5F707D"),
                 line("#EADFD0"), cream("#FBF8F1");
    const QLocale fr(QLocale::French, QLocale::France);
    const QPixmap logo(QStringLiteral(":/matieres/images/logo_atelier.png"));
    const QString issued = QDateTime::currentDateTime().toString("dd/MM/yyyy");

    // texte à la ligne, tronqué par « … » s'il dépasse la hauteur disponible (rien ne déborde sur le bloc suivant)
    auto fitWrapped = [](const QFontMetricsF &fm, QString txt, qreal w, qreal maxH, qreal *usedH) {
        auto hOf = [&](const QString &s) {
            return fm.boundingRect(QRectF(0, 0, w, 100000), Qt::TextWordWrap, s).height();
        };
        if (hOf(txt) > maxH + 0.5) {
            while (txt.size() > 1 && hOf(txt + QChar(0x2026)) > maxH + 0.5)
                txt.chop(1);
            txt = txt.trimmed() + QChar(0x2026);
        }
        *usedH = hOf(txt);
        return txt;
    };

    const QDate d = e.date();
    QString dateLong = d.isValid() ? fr.toString(d, "dddd d MMMM yyyy") : QString();
    if (!dateLong.isEmpty())
        dateLong[0] = dateLong.at(0).toUpper();
    const int year = d.isValid() ? d.year() : QDate::currentDate().year();
    const QString ref = QString("INV-%1-%2-%3").arg(year).arg(e.id(), 4, 10, QChar('0')).arg(c.id, 4, 10, QChar('0'));
    const QString client = c.nomComplet();

    // ---------- bandeau d'en-tête ----------
    p.setPen(Qt::NoPen);
    p.setBrush(navy);
    p.drawRect(QRectF(0, 0, W, mm(40)));
    p.setBrush(red);
    p.drawRect(QRectF(0, mm(40), W, mm(1.2)));
    if (!logo.isNull()) {
        const qreal lh = mm(24), lw = lh * logo.width() / logo.height();
        p.drawPixmap(QRectF(margin, mm(8), lw, lh), logo, QRectF(logo.rect()));
    }
    p.setFont(font(21, true));
    p.setPen(Qt::white);
    p.drawText(QRectF(margin, mm(9), cw, mm(14)), Qt::AlignVCenter | Qt::AlignRight, "INVITATION");
    p.setFont(font(11));
    p.setPen(QColor("#D9CFB8"));
    p.drawText(QRectF(margin, mm(24), cw, mm(8)), Qt::AlignVCenter | Qt::AlignRight, "N° " + ref);

    // ---------- sous-en-tête ----------
    p.setFont(font(9.5));
    p.setPen(grey);
    p.drawText(QRectF(margin, mm(46), cw * 0.65, mm(7)), Qt::AlignVCenter | Qt::AlignLeft,
               "Atelier Vintage Couture — Gestion des événements");
    p.drawText(QRectF(margin, mm(46), cw, mm(7)), Qt::AlignVCenter | Qt::AlignRight, "Émise le " + issued);

    // ---------- carte « Invité(e) » : coordonnées du client ----------
    qreal y = mm(58);
    const qreal cardH1 = mm(40);
    p.setPen(QPen(line, mm(0.3)));
    p.setBrush(cream);
    p.drawRoundedRect(QRectF(margin, y, cw, cardH1), mm(2.5), mm(2.5));
    p.setFont(font(8.5, true));
    p.setPen(red);
    p.drawText(QRectF(margin + mm(6), y + mm(3.5), cw, mm(6)), Qt::AlignVCenter | Qt::AlignLeft, "INVITÉ(E)");

    const QRectF ph(margin + mm(6), y + mm(12), mm(20), mm(20));
    QPainterPath circle;
    circle.addEllipse(ph);
    const QString photo = photoClientEvenement(c.id);
    QPixmap px;
    if (!photo.isEmpty())
        px.load(photo);
    p.save();
    if (!px.isNull()) {
        p.setClipPath(circle);
        px = px.scaled(ph.size().toSize(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        p.drawPixmap(ph.topLeft() - QPointF((px.width() - ph.width()) / 2, (px.height() - ph.height()) / 2), px);
    } else {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#F4DFE2"));
        p.drawPath(circle);
        QString ini;
        for (const QString &w : client.split(' ', Qt::SkipEmptyParts))
            if (ini.size() < 2) ini += w.at(0).toUpper();
        p.setFont(font(15, true));
        p.setPen(navy);
        p.drawText(ph, Qt::AlignCenter, ini);
    }
    p.restore();
    const qreal tx = margin + mm(32), tw = cw - mm(38);
    const QFont clientF = font(17, true);
    p.setFont(clientF);
    p.setPen(ink);
    p.drawText(QRectF(tx, y + mm(10), tw, mm(11)), Qt::AlignVCenter | Qt::AlignLeft,
               QFontMetricsF(clientF, &pdf).elidedText(client, Qt::ElideRight, tw));
    const QFont coordF = font(10.5);
    const QFontMetricsF coordFm(coordF, &pdf);
    p.setFont(coordF);
    p.setPen(grey);
    const QString ligneMail = c.email.isEmpty() ? QString() : "E-mail : " + c.email;
    QStringList tel;
    if (!c.telephone.isEmpty()) tel << "Téléphone : " + c.telephone;
    if (!c.niveau.isEmpty())    tel << "Niveau : " + c.niveau;
    p.drawText(QRectF(tx, y + mm(21.5), tw, mm(7)), Qt::AlignVCenter | Qt::AlignLeft,
               coordFm.elidedText(ligneMail, Qt::ElideRight, tw));
    p.drawText(QRectF(tx, y + mm(28.5), tw, mm(7)), Qt::AlignVCenter | Qt::AlignLeft,
               coordFm.elidedText(tel.join("     ·     "), Qt::ElideRight, tw));

    // ---------- bloc « Code d'accès » ----------
    const qreal codeH = mm(34);

    // ---------- conditions ----------
    const QStringList conditions = {
        "Cette invitation est strictement personnelle et nominative.",
        "Le code d'accès est à saisir sur le clavier de contrôle d'accès à l'entrée ; il ne doit pas être communiqué.",
        "En cas d'empêchement, merci de prévenir l'Atelier Vintage Couture dans les meilleurs délais."
    };
    const QFont condF = font(9);
    const QFontMetricsF condFm(condF, &pdf);              // métriques liées au PDF (150 dpi), pas à l'écran
    const qreal condTextW = cw - mm(4);
    QVector<qreal> condH;                                 // hauteur de chaque condition (retour à la ligne compris)
    qreal condBlockH = mm(7);                             // titre « CONDITIONS » + lignes
    for (const QString &s : conditions) {
        const qreal ch = condFm.boundingRect(QRectF(0, 0, condTextW, 100000), Qt::TextWordWrap, s).height();
        condH.push_back(ch);
        condBlockH += ch + mm(1.8);
    }

    // ---------- carte « Événement » (hauteur calculée) ----------
    y += cardH1 + mm(8);
    const QFont nameF = font(16, true), valF = font(11.5, true), descF = font(10);
    const QFontMetricsF nameFm(nameF, &pdf), valFm(valF, &pdf), descFm(descF, &pdf);
    const qreal innerW = cw - mm(12);
    qreal nameH = 0;
    const QString nameTxt = fitWrapped(nameFm, e.nom().trimmed(), innerW, 2 * nameFm.lineSpacing(), &nameH);  // 2 lignes max
    const qreal rowH = mm(9.5);
    const QStringList labels = { "Type", "Date", "Heure", "Lieu" };
    const QString descRaw = e.description().trimmed();
    const bool hasDesc = !descRaw.isEmpty();
    const qreal fixedH = mm(11) + nameH + mm(4) + labels.size() * rowH + mm(4) + (hasDesc ? mm(9) : 0);
    // espace restant entre la carte, le code d'accès et les conditions : la description s'y adapte
    const qreal descAvail = (H - mm(16)) - (y + fixedH + mm(8) + codeH + mm(8) + condBlockH);
    QString descTxt;
    qreal descH = 0;
    if (hasDesc)
        descTxt = fitWrapped(descFm, descRaw, innerW,
                             std::min(mm(30), std::max(descAvail, descFm.lineSpacing())), &descH);
    const qreal cardH2 = fixedH + descH;
    p.setPen(QPen(line, mm(0.3)));
    p.setBrush(Qt::white);
    p.drawRoundedRect(QRectF(margin, y, cw, cardH2), mm(2.5), mm(2.5));
    p.setPen(Qt::NoPen);                                         // liseré rouge à gauche
    p.setBrush(red);
    p.drawRoundedRect(QRectF(margin, y, mm(2.2), cardH2), mm(1.1), mm(1.1));

    const qreal x0 = margin + mm(6);
    p.setFont(font(8.5, true));
    p.setPen(red);
    p.drawText(QRectF(x0, y + mm(3.5), cw, mm(6)), Qt::AlignVCenter | Qt::AlignLeft, "ÉVÉNEMENT");
    p.setFont(nameF);
    p.setPen(ink);
    qreal yy = y + mm(10);
    p.drawText(QRectF(x0, yy, innerW, nameH), Qt::AlignTop | Qt::AlignLeft | Qt::TextWordWrap, nameTxt);
    yy += nameH + mm(4);

    const qreal labelW = mm(34);
    for (int k = 0; k < labels.size(); ++k) {
        p.setPen(QPen(line, mm(0.25)));
        p.drawLine(QPointF(x0, yy), QPointF(x0 + innerW, yy));
        p.setFont(font(10));
        p.setPen(grey);
        p.drawText(QRectF(x0, yy, labelW, rowH), Qt::AlignVCenter | Qt::AlignLeft, labels[k]);
        const QRectF vr(x0 + labelW, yy, innerW - labelW, rowH);
        const QString v = k == 0 ? e.type() : k == 1 ? dateLong : k == 2 ? e.heure() : e.lieu();
        p.setFont(valF);
        p.setPen(ink);
        p.drawText(vr, Qt::AlignVCenter | Qt::AlignLeft,
                   valFm.elidedText(v.isEmpty() ? QStringLiteral("—") : v, Qt::ElideRight, vr.width()));
        yy += rowH;
    }
    if (hasDesc) {
        p.setPen(QPen(line, mm(0.25)));
        p.drawLine(QPointF(x0, yy), QPointF(x0 + innerW, yy));
        p.setFont(font(10));
        p.setPen(grey);
        p.drawText(QRectF(x0, yy + mm(2), labelW, mm(6)), Qt::AlignVCenter | Qt::AlignLeft, "Description");
        p.setFont(descF);
        p.setPen(ink);
        p.save();
        const QRectF dr(x0, yy + mm(8), innerW, descH);
        p.setClipRect(dr);
        p.drawText(dr, Qt::AlignTop | Qt::AlignLeft | Qt::TextWordWrap, descTxt);
        p.restore();
    }
    y += cardH2 + mm(8);

    // ---------- code d'accès personnel ----------
    p.setPen(QPen(navy, mm(0.5)));
    p.setBrush(Qt::white);
    p.drawRoundedRect(QRectF(margin, y, cw, codeH), mm(2.5), mm(2.5));
    p.setPen(Qt::NoPen);                                         // liseré bordeaux à gauche
    p.setBrush(red);
    p.drawRoundedRect(QRectF(margin, y, mm(2.2), codeH), mm(1.1), mm(1.1));
    p.setFont(font(8.5, true));
    p.setPen(red);
    p.drawText(QRectF(x0, y + mm(3.5), cw, mm(6)), Qt::AlignVCenter | Qt::AlignLeft, "CODE D'ACCÈS PERSONNEL");
    QFont codeF = font(30, true);
    codeF.setLetterSpacing(QFont::AbsoluteSpacing, mm(1.4));
    p.setFont(codeF);
    p.setPen(navy);
    p.drawText(QRectF(x0, y + mm(11), cw * 0.45, mm(18)), Qt::AlignVCenter | Qt::AlignLeft, codeAcces);
    p.setFont(font(9.5));
    p.setPen(grey);
    p.drawText(QRectF(margin + cw * 0.50, y + mm(6), cw * 0.50 - mm(6), codeH - mm(10)),
               Qt::AlignVCenter | Qt::AlignLeft | Qt::TextWordWrap,
               "À saisir sur le clavier de contrôle d'accès à l'entrée de l'atelier. "
               "Ce code est généré par le module Clients et reste le même d'une invitation à l'autre.");
    y += codeH + mm(8);

    // ---------- conditions ----------
    p.setFont(font(8.5, true));
    p.setPen(red);
    p.drawText(QRectF(margin, y, cw, mm(6)), Qt::AlignVCenter | Qt::AlignLeft, "CONDITIONS");
    y += mm(7);
    p.setFont(condF);
    p.setPen(grey);
    for (int k = 0; k < conditions.size(); ++k) {
        const qreal ch = condH[k];
        p.drawText(QRectF(margin, y, mm(4), ch), Qt::AlignTop | Qt::AlignLeft, "•");
        p.drawText(QRectF(margin + mm(4), y, condTextW, ch), Qt::AlignTop | Qt::AlignLeft | Qt::TextWordWrap,
                   conditions[k]);
        y += ch + mm(1.8);
    }

    // ---------- pied de page ----------
    p.setPen(QPen(line, mm(0.3)));
    p.drawLine(QPointF(margin, H - mm(11)), QPointF(margin + cw, H - mm(11)));
    p.setFont(font(10));
    p.setPen(grey);
    p.drawText(QRectF(margin, H - mm(10), cw, mm(7)), Qt::AlignVCenter | Qt::AlignLeft,
               "SmartStitch — Invitation " + ref);
    p.end();
    return QFileInfo::exists(path);
}

// ======================================================================
//  Affiche générée par IA (fichier affiches/affiche_<id>.png ; empreinte et mode dans les réglages)
// ======================================================================
QString MainWindow::dossierAffichesEvenement() const
{
    const QString d = dossierDonneesEvenement() + "/affiches";
    QDir().mkpath(d);
    return d;
}

QString MainWindow::cheminAfficheEvenement(int id) const
{
    return dossierAffichesEvenement() + QString("/affiche_%1.png").arg(id);
}

QString MainWindow::signatureAfficheEvenement(const Evenement &e) const
{
    QString img;
    const QFileInfo fi(e.imageAffiche());
    if (!e.imageAffiche().isEmpty() && fi.exists())
        img = QString("%1|%2|%3").arg(e.imageAffiche()).arg(fi.size()).arg(fi.lastModified().toSecsSinceEpoch());
    const QString all = QStringList{ e.nom(), e.type(), e.date().toString(kFormatDateEvenement), e.heure(),
                                     e.lieu(), e.description(), img }.join(QChar(0x1f));
    return QString::fromLatin1(QCryptographicHash::hash(all.toUtf8(), QCryptographicHash::Sha1).toHex());
}

void MainWindow::lancerAfficheEvenement(const Evenement &e, bool forcerLocal)
{
    if (m_afficheService->isRunning())
        return;
    PosterInput in;
    in.eventId = e.id();
    in.nom = e.nom();
    in.type = e.type();
    in.date = e.date().toString(kFormatDateEvenement);
    in.heure = e.heure();
    in.lieu = e.lieu();
    in.description = e.description();
    in.imagePath = e.imageAffiche();
    m_signatureAfficheEnCours = signatureAfficheEvenement(e);
    if (forcerLocal)
        m_afficheService->startLocal(in);
    else
        m_afficheService->start(in, PosterSettings::load());
    majAfficheEvenementUi();
}

void MainWindow::genererAfficheEvenement()
{
    if (m_afficheService->isRunning()) {               // le bouton sert d'« Annuler » pendant la génération
        m_afficheService->cancel();
        return;
    }
    // L'affiche est créée à partir des données de la fiche : on l'enregistre d'abord (création ou
    // modification), puis on génère. Aucune étape manuelle à refaire.
    if (!sauvegarderFicheEvenement(true))
        return;                                        // champ obligatoire manquant : message déjà affiché
    const Evenement *e = trouverEvenementParId(m_idEvenementCourant);
    if (!e)
        return;

    const PosterSettings s = PosterSettings::load();
    bool local = false;
    if (!s.configured()) {
        QMessageBox box(QMessageBox::Question, "Affiche par IA",
                        "Aucune clé API d'IA n'est configurée.\n\n"
                        "Sans clé, l'application peut seulement composer une affiche locale (sans IA) à partir de "
                        "l'image et des informations de l'événement.",
                        QMessageBox::NoButton, ui->PEvenement);
        QPushButton *cfg = box.addButton("Configurer l'IA", QMessageBox::AcceptRole);
        QPushButton *loc = box.addButton("Version locale (sans IA)", QMessageBox::ActionRole);
        box.addButton("Annuler", QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() == cfg) {
            parametresIAEvenement();
            if (!PosterSettings::load().configured())
                return;
        } else if (box.clickedButton() == loc) {
            local = true;
        } else {
            return;
        }
    }

    if (!local) {
        // première utilisation : les données de l'événement partent vers un service externe
        QSettings st("AtelierVintage", "GEvents");
        if (!st.value("ai/consent", false).toBool()) {
            QMessageBox box(QMessageBox::Question, "Affiche par IA",
                            QString("Pour créer l'affiche, le titre, le type, la description et le lieu de l'événement, "
                                    "ainsi que son image (si elle existe), seront envoyés au service d'IA configuré :\n%1\n\n"
                                    "Ce message ne s'affiche qu'une seule fois. Continuer ?")
                                .arg(PosterSettings::load().baseUrl),
                            QMessageBox::Yes | QMessageBox::No, ui->PEvenement);
            box.button(QMessageBox::Yes)->setText("Oui, continuer");
            box.button(QMessageBox::No)->setText("Non");
            if (box.exec() != QMessageBox::Yes)
                return;
            st.setValue("ai/consent", true);
        }
    }
    lancerAfficheEvenement(*e, local);
}

void MainWindow::onAfficheEvenementTerminee(int idEvenement, const QImage &affiche, const QString &mode,
                                            const QString &message)
{
    if (mode == QLatin1String("annule") || affiche.isNull() || !trouverEvenementParId(idEvenement)) {
        majAfficheEvenementUi();                         // annulée, ou événement supprimé entre-temps
        return;
    }
    const QString path = cheminAfficheEvenement(idEvenement);
    if (!affiche.save(path, "PNG")) {
        QMessageBox::warning(ui->PEvenement, "Affiche",
                             "L'affiche n'a pas pu être enregistrée :\n" + QDir::toNativeSeparators(path));
        majAfficheEvenementUi();
        return;
    }
    QSettings reglages;
    reglages.setValue(QString("evenements/affiches/%1/signature").arg(idEvenement), m_signatureAfficheEnCours);
    reglages.setValue(QString("evenements/affiches/%1/mode").arg(idEvenement), mode);
    majAfficheEvenementUi();

    if (mode == QLatin1String("local") && !message.isEmpty()) {
        QMessageBox::warning(ui->PEvenement, "Affiche par IA",
                             QString("L'IA n'a pas pu générer le visuel :\n%1\n\n"
                                     "Une version locale (sans IA) a été créée à la place. "
                                     "Vérifiez les paramètres de l'IA (bouton « Réglages IA ») puis cliquez sur « Régénérer ».")
                                 .arg(message));
    }
    if (const Evenement *e = trouverEvenementParId(idEvenement))
        montrerAfficheEvenement(*e);
}

void MainWindow::montrerAfficheEvenement(const Evenement &e)
{
    const QString path = cheminAfficheEvenement(e.id());
    const QImage img(path);
    if (img.isNull())
        return;
    const bool ia = QSettings().value(QString("evenements/affiches/%1/mode").arg(e.id())).toString() == QLatin1String("ia");
    const QString modeText = ia
        ? "Affiche générée par l'IA à partir des informations de l'événement."
        : "Version locale (sans IA). Configurez la clé API (bouton « Réglages IA ») pour utiliser l'IA.";
    PosterViewerDialog dlg(img, e.nom(), modeText, ui->PEvenement);
    const int id = e.id();
    connect(&dlg, &PosterViewerDialog::regenerateRequested, this, [this, id]() {
        if (const Evenement *x = trouverEvenementParId(id))
            lancerAfficheEvenement(*x, false);
    });
    dlg.exec();
}

void MainWindow::voirAfficheEvenement()
{
    const Evenement *e = trouverEvenementParId(m_idEvenementCourant);
    if (!e || !QFileInfo::exists(cheminAfficheEvenement(e->id()))) {
        QMessageBox::information(ui->PEvenement, "Affiche",
                                 "Aucune affiche n'a encore été générée pour cet événement. "
                                 "Cliquez sur « Générer l'affiche ».");
        return;
    }
    montrerAfficheEvenement(*e);
}

void MainWindow::parametresIAEvenement()
{
    AiSettingsDialog dlg(ui->PEvenement);
    dlg.exec();
    majAfficheEvenementUi();
}

void MainWindow::majAfficheEvenementUi()
{
    if (!m_afficheService)                               // appelé avant la fin de l'initialisation
        return;
    const Evenement *e = trouverEvenementParId(m_idEvenementCourant);
    const bool enCours = m_afficheService->isRunning();
    const QString path = e ? cheminAfficheEvenement(e->id()) : QString();
    const bool existe = e && QFileInfo::exists(path);

    if (existe) {
        ui->lblAffichePreviewEvt->setPixmap(
            QPixmap(path).scaled(56, 84, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
    } else {
        ui->lblAffichePreviewEvt->setPixmap(QPixmap());
        ui->lblAffichePreviewEvt->setText("Affiche");
    }
    ui->btnGenererAfficheEvt->setText(enCours ? "Annuler la génération"
                                              : (existe ? "Régénérer l'affiche" : "Générer l'affiche"));
    ui->btnVoirAfficheEvt->setEnabled(existe);

    QString status;
    if (enCours) {
        const Evenement *r = trouverEvenementParId(m_afficheService->runningEventId());
        status = QString("⏳ Génération en cours%1… (jusqu'à 1 à 2 minutes)")
                     .arg(r ? QString(" pour « %1 »").arg(r->nom()) : QString());
    } else if (!e) {
        status = "« Générer l'affiche » enregistre automatiquement l'événement.";
    } else if (!existe) {
        status = "Aucune affiche générée pour cet événement.";
    } else {
        QSettings reglages;
        const QString cle = QString("evenements/affiches/%1/").arg(e->id());
        const QString how = (reglages.value(cle + "mode").toString() == QLatin1String("ia"))
                                ? "générée par IA" : "version locale, sans IA";
        status = (reglages.value(cle + "signature").toString() == signatureAfficheEvenement(*e))
            ? QString("Affiche à jour (%1).").arg(how)
            : QString("Informations modifiées depuis la génération : régénérez l'affiche (%1).").arg(how);
    }
    ui->lblAfficheStatusEvt->setText(status);
}

// ------------------------------------------------------------------------------------
// Deconnexion (bouton du menu lateral) : confirmation puis retour a l'ecran de connexion
// ------------------------------------------------------------------------------------
void MainWindow::onDeconnexionEvenementClicked()
{
    QMessageBox::StandardButton rep = QMessageBox::question(
        this, "Déconnexion",
        "Voulez-vous vraiment vous déconnecter ?",
        QMessageBox::Yes | QMessageBox::No);

    if (rep == QMessageBox::Yes)
        emit deconnexionDemandee();      // main.cpp ferme la fenêtre et rouvre l'écran de connexion
}
// ------------------------------------------------------------------------------------
//  Borne Arduino : comptage des entrees (capteur + LCD), repris du projet GEvents
//
//  Protocole serie (une ligne par message) :
//      Arduino -> PC : READY            la carte vient de demarrer
//                      PASSAGE          une personne est passee devant le capteur
//      PC -> Arduino : EVENT:Nom        evenement selectionne (sans accents)
//                      COUNT:12/40      clients entres / capacite (0/0 = aucun evenement)
//                      RES:OK           client compte
//                      RES:MAX          client compte, la capacite vient d'etre atteinte
//                      RES:FULL         refuse : l'evenement est deja complet
//                      RES:NOEVENT      aucun evenement selectionne
//
//  Le maximum est la CAPACITE de l'evenement (table EVENEMENT). Le nombre d'entrees n'a pas de colonne
//  dans la base : il est conserve dans les reglages de ce PC (cle evenements/entres/<id>).
// ------------------------------------------------------------------------------------
void MainWindow::initialiserBorneEvenement()
{
    m_borne = new Arduino(this);
    m_timerNotifBorne = new QTimer(this);
    m_timerNotifBorne->setSingleShot(true);
    connect(m_timerNotifBorne, &QTimer::timeout, this, &MainWindow::afficherCompteurEvenement);

#ifdef SMARTSTITCH_WITH_SERIALPORT
    connect(ui->btnBorneEvt, &QPushButton::clicked, this, &MainWindow::onBoutonBorneEvenement);
    connect(m_borne, &Arduino::ligneRecue, this, &MainWindow::traiterMessageBorne);
    connect(m_borne, &Arduino::etatChange, this, [this](bool connecte) {
        ui->btnBorneEvt->setText(connecte ? "Déconnecter la borne (" + m_borne->portUtilise() + ")"
                                          : QString("Connecter la borne…"));
        if (connecte)
            afficherCompteurEvenement();         // la carte redemarre : l'etat part a la reception de READY
        else if (m_portBorne.isEmpty())
            afficherCompteurEvenement();         // deconnexion demandee
        else
            notifierBorne("Borne Arduino débranchée : reconnexion automatique dès qu'elle revient", "refus");
    });
    // en file d'attente : le port du lecteur ne doit pas etre ferme pendant qu'il est lu
    if (m_pointage)
        connect(m_pointage, &PointageBadge::borneDetectee, this, &MainWindow::onBorneDetectee, Qt::QueuedConnection);

    // Port memorise : reserve tout de suite, avant la recherche automatique du lecteur et de la porte
    m_portBorne = QSettings().value("evenements/portBorne").toString();
    Arduino::reserverPort(m_portBorne);
    m_timerBorne = new QTimer(this);
    m_timerBorne->setInterval(2500);
    connect(m_timerBorne, &QTimer::timeout, this, &MainWindow::reconnecterBorneEvenement);
    m_timerBorne->start();
    reconnecterBorneEvenement();
#else
    ui->btnBorneEvt->setEnabled(false);
    ui->btnBorneEvt->setToolTip("Module Qt Serial Port absent : voir BUILDING.md");
#endif
}

void MainWindow::reconnecterBorneEvenement()
{
    if (m_portBorne.isEmpty() || m_borne->estConnecte())
        return;
    const QStringList ports = Arduino::tousLesPorts().keys();
    for (const QString &port : ports)
        if (Arduino::memePort(port, m_portBorne)) {
            m_borne->connecter(port);
            return;
        }
}

void MainWindow::attribuerPortBorne(const QString &port)
{
    m_borneArretee = false;
    m_portBorne = port;
    QSettings().setValue("evenements/portBorne", port);
    Arduino::reserverPort(port);
    if (m_pointage)
        m_pointage->libererPort(port);
    m_borne->connecter(port);
}

void MainWindow::onBoutonBorneEvenement()
{
    if (m_borne->estConnecte()) {
        m_borneArretee = true;
        m_portBorne.clear();                     // la carte n'est plus reservee : le pointage peut la reprendre
        QSettings().remove("evenements/portBorne");
        m_borne->deconnecter();
        Arduino::reserverPort(QString());
        return;
    }
    const QMap<QString, QString> ports = Arduino::tousLesPorts();
    if (ports.isEmpty()) {
        QMessageBox::warning(ui->PEvenement, "Borne Arduino",
                             "Aucun port série détecté.\nBranchez la borne (pilote CH340 installé ?) puis réessayez.");
        return;
    }
    QStringList libelles;
    int choix = 0;
    for (auto it = ports.constBegin(); it != ports.constEnd(); ++it) {
        if (Arduino::memePort(it.key(), m_portBorne))
            choix = libelles.size();
        libelles << (it.value().isEmpty() ? it.key() : it.key() + " — " + it.value());
    }
    bool ok = false;
    const QString libelle = QInputDialog::getItem(ui->PEvenement, "Borne Arduino",
                                                  "Port de la borne de comptage :", libelles, choix, false, &ok);
    if (!ok)
        return;
    attribuerPortBorne(ports.keys().value(libelles.indexOf(libelle)));
    if (!m_borne->estConnecte())
        QMessageBox::warning(ui->PEvenement, "Borne Arduino",
                             "Le port n'a pas pu être ouvert.\nFermez le moniteur série de l'IDE Arduino : "
                             "la connexion se fera ensuite automatiquement.");
}

// Le pointage avait pris la borne pour le lecteur de badges : elle est reprise, et ce passage est compte.
void MainWindow::onBorneDetectee(const QString &port)
{
    if (port.isEmpty() || m_borneArretee || m_borne->estConnecte())
        return;
    attribuerPortBorne(port);
    onPassageBorne();
}

int MainWindow::clientsEntresEvenement(int id) const
{
    return QSettings().value(QString("evenements/entres/%1").arg(id), 0).toInt();
}

// Bandeau colore : "ok" (vert), "max" (orange), "refus" (rouge) ou "info" (bleu)
void MainWindow::notifierBorne(const QString &texte, const QString &type)
{
    static const QHash<QString, QString> styles = {
        { "ok",    "background: #d4f0dc; color: #1e7e3e; border: 1px solid #1e7e3e;" },
        { "max",   "background: #fdf0c4; color: #7d5f00; border: 1px solid #a07a00;" },
        { "refus", "background: #fdecea; color: #c0392b; border: 1px solid #c0392b;" },
        { "info",  "background: #eef3f9; color: #17375e; border: 1px solid #c9c4bb;" } };
    ui->lblBorneEvt->setStyleSheet("QLabel#lblBorneEvt { " + styles.value(type, styles.value("info"))
                                   + " border-radius: 6px; padding: 6px 10px; font-weight: 600; }");
    ui->lblBorneEvt->setText(texte);
    if (type == "info")
        m_timerNotifBorne->stop();
    else
        m_timerNotifBorne->start(5000);
}

void MainWindow::afficherCompteurEvenement()
{
    const Evenement *e = trouverEvenementParId(m_idEvenementCourant);
    if (!e) {
        notifierBorne("Borne : aucun événement sélectionné", "info");
        return;
    }
    const int entres = clientsEntresEvenement(e->id());
    notifierBorne(QString(entres >= e->capacite() ? "Borne : COMPLET  %1 / %2"
                                                  : "Borne : %1 / %2 clients entrés")
                      .arg(entres).arg(e->capacite()), "info");
}

void MainWindow::envoyerEtatBorne()
{
    if (!m_borne->estConnecte())
        return;
    const Evenement *e = trouverEvenementParId(m_idEvenementCourant);
    m_borne->envoyer("EVENT:" + (e ? e->nom() : QString("Aucun evenement")));     // envoyer() retire les accents
    m_borne->envoyer(e ? QString("COUNT:%1/%2").arg(clientsEntresEvenement(e->id())).arg(e->capacite())
                       : QString("COUNT:0/0"));
}

void MainWindow::actualiserComptageEvenement()
{
    afficherCompteurEvenement();
    envoyerEtatBorne();
}

void MainWindow::traiterMessageBorne(const QString &ligne)
{
    if (ligne == "READY")                        // la carte a (re)demarre : elle ne connait plus rien
        envoyerEtatBorne();
    else if (ligne == "PASSAGE")
        onPassageBorne();
    else
        qDebug() << "Borne : message non traite :" << ligne;
}

void MainWindow::onPassageBorne()
{
    const Evenement *e = trouverEvenementParId(m_idEvenementCourant);
    if (!e) {
        m_borne->envoyer("RES:NOEVENT");
        notifierBorne("Passage ignoré : sélectionnez d'abord un événement", "refus");
        return;
    }
    int entres = clientsEntresEvenement(e->id());
    if (entres >= e->capacite()) {               // deja complet : refuse, pas compte
        envoyerEtatBorne();
        m_borne->envoyer("RES:FULL");
        notifierBorne(QString("Refusé : « %1 » est complet (%2 / %3)")
                          .arg(e->nom()).arg(entres).arg(e->capacite()), "refus");
        return;
    }
    QSettings().setValue(QString("evenements/entres/%1").arg(e->id()), ++entres);
    envoyerEtatBorne();                          // le LCD affiche 12/40
    const bool complet = (entres == e->capacite());
    m_borne->envoyer(complet ? "RES:MAX" : "RES:OK");
    notifierBorne(QString(complet ? "Capacité maximale atteinte : %1 / %2" : "Client entré : %1 / %2")
                      .arg(entres).arg(e->capacite()), complet ? "max" : "ok");
}
// === FIN MODULE EVENEMENT ===

// ==========================================================================
// === MODULE POINTAGE : badge RFID -> Oracle -> notification ===
// ==========================================================================
void MainWindow::notifierPointage(const Employe &employe, Employe::ResultatPointage resultat,
                                  const QString &message)
{
    using Resultat = Employe::ResultatPointage;
    if (resultat != Resultat::Entree && resultat != Resultat::Sortie) {
        afficherNotification(resultat == Resultat::ErreurBase ? QString::fromUtf8("Erreur base de données")
                                                               : message,
                             "#c0392b");
        return;
    }
    const bool entree = (resultat == Resultat::Entree);
    QString texte = QString::fromUtf8("%1 %2 a pointé son %3 à %4")
            .arg(employe.prenom(), employe.nom(),
                 entree ? QString::fromUtf8("entrée") : QString("sortie"),
                 QDateTime::currentDateTime().toString("HH:mm"));
    const int i = m_comboServiceEmploye ? m_comboServiceEmploye->findData(QString::number(employe.idService())) : -1;
    if (i >= 0)
        texte += "   |   Service : " + m_comboServiceEmploye->itemText(i);
    afficherNotification(texte, entree ? "#2e9e5b" : "#d9822b");
}

// Bandeau en haut a droite, visible depuis n'importe quelle page
void MainWindow::afficherNotification(const QString &texte, const QString &couleur)
{
    QLabel *n = new QLabel(texte, this);
    n->setStyleSheet(QString("background:%1; color:white; padding:14px 22px;"
                             "border-radius:10px; font-size:15px; font-weight:bold;").arg(couleur));
    n->adjustSize();
    n->move(width() - n->width() - 24, 24);
    n->raise();
    n->show();
    QTimer::singleShot(5000, n, &QLabel::deleteLater);
}
