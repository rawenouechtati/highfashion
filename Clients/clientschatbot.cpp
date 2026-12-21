#include "clientschatbot.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTextBrowser>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QLabel>
#include <QFrame>
#include <QScrollBar>
#include <QTimer>
#include <QSettings>
#include <QRegularExpression>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QTextStream>
#include <QStandardPaths>
#include <QDateTime>

namespace Cli {


// =====================================================================
//  INFORMATIONS DE L'ATELIER  (à adapter : l'assistant répond avec ça)
// =====================================================================
namespace {

const QString HORAIRES       = QStringLiteral("du lundi au samedi, de 9h à 18h (fermé le dimanche)");
const QString ADRESSE        = QStringLiteral("Atelier Vintage Couture, Tunis, Tunisie");
const QString TELEPHONE      = QStringLiteral("+216 70 000 000");
const QString EMAIL_ATELIER  = QStringLiteral("contact@atelier-vintage-couture.tn");
const QString PROMO_EN_COURS = QStringLiteral("Black Friday : -20 % sur toutes les créations jusqu'au 01/12/2026");

const int SEUIL_ARGENT  = 200;    // points pour atteindre le niveau Argent
const int SEUIL_OR      = 500;    // points pour atteindre le niveau Or
const int ANNIV_BRONZE  = 10;     // réduction d'anniversaire (%) par niveau
const int ANNIV_ARGENT  = 15;
const int ANNIV_OR      = 20;

struct Modele { QString nom; QString maison; int prix; };
const Modele CATALOGUE[] = {
    { QStringLiteral("Robe cocktail « New Look »"), QStringLiteral("Dior 1950"),     3200 },
    { QStringLiteral("Robe du soir"),               QStringLiteral("Givenchy 1950"), 2600 },
    { QStringLiteral("Robe corolle"),               QStringLiteral("Balmain 1950"),  1950 },
    { QStringLiteral("Ensemble jupe-veste"),        QStringLiteral("Dior 1950"),     2800 }
};

QString formatPrix(int p)
{
    QString s = QString::number(p);
    if (s.length() > 3)
        s.insert(s.length() - 3, ' ');
    return s + " DT";
}

// minuscules + sans accents, pour comparer les mots
QString normaliser(const QString &s)
{
    const QString d = s.toLower().normalized(QString::NormalizationForm_D);
    QString r;
    for (const QChar ch : d)
        if (ch.category() != QChar::Mark_NonSpacing)
            r += ch;
    r.replace(QChar(0x2019), QChar('\''));
    return r;
}

bool contient(const QString &t, const QStringList &mots)
{
    for (const QString &m : mots)
        if (t.contains(m))
            return true;
    return false;
}

QDate prochainAnniversaire(const QDate &naiss, const QDate &auj)
{
    auto faire = [&](int an) {
        const int maxJour = QDate(an, naiss.month(), 1).daysInMonth();
        return QDate(an, naiss.month(), qMin(naiss.day(), maxJour));
    };
    QDate d = faire(auj.year());
    if (d < auj)
        d = faire(auj.year() + 1);
    return d;
}

QString enregistrerReclamation(const QString &texte, const ClientInfo &c)
{
    const QString ref = "REC-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
    QFile f(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
            + "/AtelierVintageCouture_reclamations.log");
    if (f.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&f);
        out.setEncoding(QStringConverter::Utf8);
        QString t = texte;
        t.replace('\n', ' ');
        out << ref << " | " << (c.connu ? c.nom + " (" + c.cin + ")" : QString("client non identifié"))
            << " | " << t << "\n";
    }
    return ref;
}

} // namespace

// =====================================================================
//  ASSISTANT : réponses
// =====================================================================
int AssistantIA::reductionAnniversaire(const QString &niveau)
{
    const QString n = niveau.trimmed().toLower();
    if (n == "or")     return ANNIV_OR;
    if (n == "argent") return ANNIV_ARGENT;
    return ANNIV_BRONZE;
}

QString AssistantIA::codeAnniversaire(const ClientInfo &c)
{
    return QString("ANNIV-%1-%2").arg(c.id).arg(QDate::currentDate().year());
}

bool AssistantIA::estAnniversaire(const ClientInfo &c, const QDate &jour)
{
    return c.naissance.isValid() && prochainAnniversaire(c.naissance, jour) == jour;
}

QString AssistantIA::texteAnniversaire(const ClientInfo &c)
{
    return QString::fromUtf8("Joyeux anniversaire %1 !\nPour fêter ça, l'atelier vous offre -%2 % sur votre "
                             "prochain achat avec le code %3 (valable 7 jours).")
        .arg(c.nom).arg(reductionAnniversaire(c.niveau)).arg(codeAnniversaire(c));
}

QString AssistantIA::connaissances()
{
    QString t;
    t += "Atelier Vintage Couture : atelier de couture et de créations inspirées de la mode des années 1950.\n";
    t += "Horaires : " + HORAIRES + ".\n";
    t += "Adresse : " + ADRESSE + ". Téléphone : " + TELEPHONE + ". Email : " + EMAIL_ATELIER + ".\n";
    t += "Promotion en cours : " + PROMO_EN_COURS + ".\n";
    t += "Collection actuelle :\n";
    for (const Modele &m : CATALOGUE)
        t += "- " + m.nom + " (" + m.maison + ") : " + formatPrix(m.prix) + "\n";
    t += QString("Programme de fidélité : niveaux Bronze, Argent (dès %1 points) et Or (dès %2 points). "
                 "Les points s'accumulent à chaque achat.\n").arg(SEUIL_ARGENT).arg(SEUIL_OR);
    t += QString("Cadeau d'anniversaire : réduction de %1 % (Bronze), %2 % (Argent), %3 % (Or) sur le prochain "
                 "achat, valable 7 jours, avec le code ANNIV-<numéro client>-<année>.\n")
             .arg(ANNIV_BRONZE).arg(ANNIV_ARGENT).arg(ANNIV_OR);
    t += "Un contrat de service en PDF et un reçu de paiement sont établis par l'atelier lors d'une commande.\n";
    return t;
}

QString AssistantIA::repondreLocal(const QString &question, const ClientInfo &c)
{
    const QString q = normaliser(question);
    const QDate auj = QDate::currentDate();
    const QString demandeId = "Pour vous répondre précisément, indiquez-moi votre numéro de CIN (8 chiffres).";

    // ---- réclamation / problème ----
    if (contient(q, {"probleme", "reclamation", "plainte", "pas content", "mecontent", "retard",
                     "erreur", "insatisf", "deception", "decu", "abime", "defaut"})) {
        const QString ref = enregistrerReclamation(question, c);
        return "Je suis désolé pour ce désagrément" + (c.connu ? ", " + c.nom : QString()) + ".\n"
                                                                                             "J'ai enregistré votre demande sous la référence " + ref + " ; elle sera traitée en priorité.\n"
                       "Pour accélérer le traitement, décrivez-moi en une phrase ce qui s'est passé (modèle concerné, date).";
    }

    // ---- anniversaire ----
    if (contient(q, {"anniversaire", "birthday", "fete", "cadeau"})) {
        if (!c.connu)
            return demandeId;
        if (!c.naissance.isValid())
            return "Je n'ai pas encore votre date de naissance dans votre fiche. Dès qu'elle sera renseignée, "
                   "vous recevrez votre cadeau d'anniversaire (-" + QString::number(ANNIV_BRONZE) + " % à -" +
                   QString::number(ANNIV_OR) + " % selon votre niveau).";
        if (estAnniversaire(c))
            return texteAnniversaire(c);
        const QDate prochain = prochainAnniversaire(c.naissance, auj);
        return QString("Votre anniversaire est le %1 (dans %2 jour(s)).\nCe jour-là, vous profiterez de -%3 % sur votre "
                       "prochain achat avec le code %4.")
            .arg(prochain.toString("dd/MM")).arg(auj.daysTo(prochain))
            .arg(reductionAnniversaire(c.niveau)).arg(codeAnniversaire(c));
    }

    // ---- points ----
    if (contient(q, {"point", "fidelite", "mon solde", "cumul"})) {
        if (!c.connu)
            return demandeId;
        QString s = QString("%1, vous avez %2 point(s) et vous êtes au niveau %3.\n").arg(c.nom).arg(c.points).arg(c.niveau);
        const QString n = c.niveau.trimmed().toLower();
        if (n == "or")
            s += "Vous êtes au niveau le plus élevé : merci pour votre fidélité !";
        else if (n == "argent")
            s += QString("Il vous manque %1 point(s) pour atteindre le niveau Or.").arg(qMax(0, SEUIL_OR - c.points));
        else
            s += QString("Il vous manque %1 point(s) pour atteindre le niveau Argent.").arg(qMax(0, SEUIL_ARGENT - c.points));
        return s;
    }

    // ---- niveaux ----
    if (contient(q, {"niveau", "bronze", "argent", "avantage", "carte"})) {
        QString s = QString("Programme de fidélité :\n- Bronze : dès l'inscription\n- Argent : dès %1 points\n- Or : dès %2 points\n"
                            "Cadeau d'anniversaire : -%3 % (Bronze), -%4 % (Argent), -%5 % (Or).")
                        .arg(SEUIL_ARGENT).arg(SEUIL_OR).arg(ANNIV_BRONZE).arg(ANNIV_ARGENT).arg(ANNIV_OR);
        if (c.connu)
            s += QString("\nVous êtes actuellement au niveau %1 avec %2 point(s).").arg(c.niveau).arg(c.points);
        return s;
    }

    // ---- promotions ----
    if (contient(q, {"promo", "remise", "reduction", "soldes", "black friday", "vente flash", "offre", "code"})) {
        QString s = "Offre du moment : " + PROMO_EN_COURS + ".\nVos achats vous font aussi gagner des points de fidélité.";
        if (c.connu && estAnniversaire(c))
            s += "\n\n" + texteAnniversaire(c);
        return s;
    }

    // ---- horaires / contact ----
    if (contient(q, {"horaire", "ouvert", "ferme", "heure", "adresse", "ou etes", "localisation",
                     "telephone", "contact", "joindre", "appeler", "email", "mail"})) {
        return "Nous sommes ouverts " + HORAIRES + ".\nAdresse : " + ADRESSE + ".\nTéléphone : " + TELEPHONE +
               "\nEmail : " + EMAIL_ATELIER;
    }

    // ---- créations / prix / budget ----
    if (contient(q, {"robe", "creation", "collection", "modele", "sur mesure", "couture", "tarif", "prix",
                     "combien", "budget", "style", "tenue", "ensemble", "jupe", "acheter", "achat",
                     "commander", "commande", "article", "recommand", "conseil", "suggere", "choisir"})) {
        int budget = 0;
        static const QRegularExpression reBudget(R"((\d[\d ]{2,6}))");
        const QRegularExpressionMatch m = reBudget.match(question);
        if (m.hasMatch()) {
            QString nb = m.captured(1);
            nb.remove(' ');
            budget = nb.toInt();
        }
        QString s = budget >= 100
                        ? QString("Voici nos créations dans un budget de %1 DT :\n").arg(budget)
                        : QString("Voici notre collection inspirée des années 50 :\n");
        int n = 0;
        for (const Modele &mo : CATALOGUE) {
            if (budget >= 100 && mo.prix > budget)
                continue;
            s += "- " + mo.nom + " (" + mo.maison + ") : " + formatPrix(mo.prix) + "\n";
            ++n;
        }
        if (n == 0)
            return QString("Aucun modèle de la collection n'est à moins de %1 DT. Notre modèle le plus accessible est la "
                           "robe corolle à %2. Pour une création sur mesure, décrivez-moi l'occasion et le style souhaité.")
                .arg(budget).arg(formatPrix(1950));
        s += "Pour acheter ou commander, passez à l'atelier (" + HORAIRES + ") ; indiquez-moi l'occasion, le style et "
                                                                            "votre budget et je vous orienterai vers le modèle idéal.";
        return s;
    }

    // ---- contrat / reçu ----
    if (contient(q, {"contrat", "recu", "facture", "document", "pdf", "signature", "paiement"})) {
        return "Un contrat de service (PDF, avec conditions et signature) et un reçu de paiement sont établis par l'atelier "
               "lors de votre commande. Pour en obtenir une copie, présentez-vous à l'atelier " + HORAIRES + ".";
    }

    // ---- politesse ----
    if (contient(q, {"merci", "thanks"}))
        return "Avec plaisir ! N'hésitez pas si vous avez d'autres questions.";
    if (contient(q, {"au revoir", "bonne journee", "bonne soiree", "a bientot", "salut a"}))
        return "Au revoir et à très bientôt à l'Atelier Vintage Couture !";
    if (contient(q, {"bonjour", "bonsoir", "salut", "hello", "coucou", "salam", "ahla"})) {
        QString s = c.connu ? "Bonjour " + c.nom + " ! " : QString("Bonjour ! ");
        s += "Comment puis-je vous aider ? Je peux vous parler de vos points, des promotions, de nos créations, "
             "des horaires ou de votre anniversaire.";
        return s;
    }

    return "Je n'ai pas bien compris votre question. Je peux vous renseigner sur : vos points et votre niveau, les promotions, "
           "votre anniversaire, nos créations et leurs prix (achat, commande), les horaires et le contact, le contrat et le reçu. "
           "Pouvez-vous reformuler en quelques mots ?";
}

// =====================================================================
//  FENÊTRE DE DISCUSSION
// =====================================================================
void ChatDialog::integrer()
{
    m_integre = true;
    setAttribute(Qt::WA_DeleteOnClose, false);
    setWindowFlags(Qt::Widget);
    setMinimumSize(0, 0);
}

void ChatDialog::reject()
{
    if (!m_integre)
        QDialog::reject();
}

ChatDialog::ChatDialog(const QList<ClientInfo> &clients, int indexSelection, QWidget *parent)
    : QDialog(parent), m_clients(clients)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle("Atelier Vintage Couture - Assistant virtuel");
    setMinimumSize(500, 600);
    resize(580, 780);
    setStyleSheet(
        "QDialog { background:#F5F1E8; }"
        "QLabel { background:transparent; color:#1F3A4D; font-weight:normal; font-size:10pt; }"
        "QLineEdit, QComboBox { background:#FFFFFF; border:1px solid #CDBF9F; border-radius:7px;"
        "  padding:6px 10px; color:#1F3A4D; }"
        "QLineEdit:focus { border:1px solid #B39B6A; }");

    if (indexSelection >= 0 && indexSelection < m_clients.size())
        m_courant = m_clients.at(indexSelection);

    QVBoxLayout *main = new QVBoxLayout(this);
    main->setContentsMargins(16, 14, 16, 12);
    main->setSpacing(10);

    // en-tête
    QFrame *entete = new QFrame;
    entete->setObjectName("entete");
    entete->setStyleSheet("#entete { background:#1F3A4D; border-radius:14px; }");
    QVBoxLayout *le = new QVBoxLayout(entete);
    le->setContentsMargins(16, 12, 16, 12);
    le->setSpacing(2);
    QLabel *titre = new QLabel("Assistant virtuel");
    titre->setStyleSheet("color:#F5F1E8; font-family:'Playfair Display'; font-size:14pt; font-weight:bold;");
    QLabel *sous = new QLabel(QString::fromUtf8("● En ligne — réponses automatiques 24h/24"));
    sous->setStyleSheet("color:#B39B6A;");
    le->addWidget(titre);
    le->addWidget(sous);
    main->addWidget(entete);

    // conversation
    m_chat = new QTextBrowser;
    m_chat->setOpenLinks(false);
    m_chat->setStyleSheet("QTextBrowser { background:#F5F1E8; border:1px solid #DCCFB0; border-radius:10px; padding:6px; }");
    main->addWidget(m_chat, 1);

    m_etat = new QLabel("L'assistant écrit…");
    m_etat->setStyleSheet("color:#8A8375; font-style:italic;");
    m_etat->hide();
    main->addWidget(m_etat);

    // suggestions rapides
    QHBoxLayout *puces = new QHBoxLayout;
    puces->setSpacing(6);
    const QStringList suggestions = {"Mes points", "Promotions", "Mon anniversaire", "Nos créations", "Horaires"};
    for (const QString &s : suggestions) {
        QPushButton *b = new QPushButton(s);
        b->setCursor(Qt::PointingHandCursor);
        b->setStyleSheet("QPushButton { background:#F6EDE4; color:#1F3A4D; border:1px solid #EADFD0;"
                         "  border-radius:12px; padding:5px 10px; font-weight:normal; }"
                         "QPushButton:hover { background:#EFE6D6; }");
        connect(b, &QPushButton::clicked, this, [this, s]() { envoyer(s); });
        puces->addWidget(b);
    }
    puces->addStretch();
    main->addLayout(puces);

    // saisie
    QHBoxLayout *ls = new QHBoxLayout;
    m_saisie = new QLineEdit;
    m_saisie->setPlaceholderText("Écrivez votre message…");
    m_saisie->setMinimumHeight(38);
    m_envoyer = new QPushButton("Envoyer");
    m_envoyer->setMinimumHeight(38);
    m_envoyer->setStyleSheet(
        "QPushButton { background:#8B1E2D; color:#FFFFFF; border:1px solid #8B1E2D; border-radius:7px;"
        "  padding:7px 18px; font-weight:bold; }"
        "QPushButton:hover { background:#711824; border-color:#711824; }");
    ls->addWidget(m_saisie, 1);
    ls->addWidget(m_envoyer);
    main->addLayout(ls);
    connect(m_saisie, &QLineEdit::returnPressed, this, [this]() { envoyer(m_saisie->text()); });
    connect(m_envoyer, &QPushButton::clicked, this, [this]() { envoyer(m_saisie->text()); });

    // réglages du moteur : assistant intégré ou IA locale (Ollama)
    QSettings reglages("AtelierVintageCouture", "gestion-clients");
    QHBoxLayout *lr = new QHBoxLayout;
    m_mode = new QComboBox;
    m_mode->addItems({"Assistant intégré (hors ligne)", "IA locale Ollama (gratuit, sans clé)"});
    m_mode->setCurrentIndex(qBound(0, reglages.value("ia/moteur", 1).toInt(), 1));
    m_modele = new QLineEdit;
    m_modele->setPlaceholderText("Modèle Ollama (ex : llama3.2)");
    m_modele->setText(reglages.value("ia/modele", "llama3.2").toString());
    m_modele->setVisible(m_mode->currentIndex() == 1);
    lr->addWidget(m_mode);
    lr->addWidget(m_modele, 1);
    main->addLayout(lr);
    connect(m_mode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int i) {
        m_modele->setVisible(i == 1);
        QSettings("AtelierVintageCouture", "gestion-clients").setValue("ia/moteur", i);
    });
    connect(m_modele, &QLineEdit::editingFinished, this, [this]() {
        QSettings("AtelierVintageCouture", "gestion-clients").setValue("ia/modele", m_modele->text().trimmed());
    });

    ajouterMessage(true, salutation());
    m_saisie->setFocus();
}

QString ChatDialog::salutation() const
{
    QString s;
    if (m_courant.connu) {
        s = "Bonjour " + m_courant.nom + " ! Je suis l'assistant virtuel de l'Atelier Vintage Couture. "
                                         "Je réponds à vos questions à tout moment : points, promotions, créations, horaires…\n"
                                         "Que puis-je faire pour vous ?";
        if (AssistantIA::estAnniversaire(m_courant))
            s += "\n\n" + AssistantIA::texteAnniversaire(m_courant);
    } else {
        s = "Bonjour ! Je suis l'assistant virtuel de l'Atelier Vintage Couture. "
            "Je réponds à vos questions à tout moment : points, promotions, créations, horaires…\n"
            "Pour des réponses personnalisées, indiquez-moi votre numéro de CIN (8 chiffres).";
    }
    return s;
}

void ChatDialog::ajouterMessage(bool bot, const QString &texte)
{
    QString html = texte.toHtmlEscaped();
    html.replace("\n", "<br>");
    static const QRegularExpression gras(R"(\*\*(.+?)\*\*)");
    html.replace(gras, "<b>\\1</b>");

    QString bulle;
    if (bot) {
        bulle = QString("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr>"
                        "<td width=\"84%\"><table cellpadding=\"10\" cellspacing=\"0\" bgcolor=\"#FFFDF9\" "
                        "style=\"border:1px solid #EADFD0;\"><tr><td><span style=\"color:#1F3A4D;\">%1</span></td></tr></table></td>"
                        "<td></td></tr></table><br>").arg(html);
    } else {
        bulle = QString("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\"><tr>"
                        "<td width=\"16%\"></td><td align=\"right\">"
                        "<table cellpadding=\"10\" cellspacing=\"0\" bgcolor=\"#8B1E2D\"><tr><td>"
                        "<span style=\"color:#FFFFFF;\">%1</span></td></tr></table></td></tr></table><br>").arg(html);
    }
    m_chat->append(bulle);
    m_chat->verticalScrollBar()->setValue(m_chat->verticalScrollBar()->maximum());
}

void ChatDialog::memoriser(const QString &role, const QString &texte)
{
    Message m;
    m.role = role;
    m.texte = texte;
    m_hist.append(m);
}

bool ChatDialog::identifier(const QString &texte, bool &cinInconnu)
{
    cinInconnu = false;
    static const QRegularExpression re(R"((?<!\d)\d{8}(?!\d))");
    const QRegularExpressionMatch m = re.match(texte);
    if (!m.hasMatch())
        return false;
    const QString cin = m.captured(0);
    for (const ClientInfo &c : m_clients) {
        if (c.cin == cin) {
            m_courant = c;
            m_courant.connu = true;
            return true;
        }
    }
    cinInconnu = true;
    return false;
}

void ChatDialog::afficherReponse(const QString &reponse)
{
    m_etat->hide();
    m_occupe = false;
    m_envoyer->setEnabled(true);
    ajouterMessage(true, reponse);
    memoriser("assistant", reponse);
    m_saisie->setFocus();
}

void ChatDialog::envoyer(const QString &brut)
{
    const QString texte = brut.trimmed();
    if (texte.isEmpty() || m_occupe)
        return;

    ajouterMessage(false, texte);
    m_saisie->clear();
    memoriser("user", texte);

    bool cinInconnu = false;
    const bool identifie = identifier(texte, cinInconnu);

    m_occupe = true;
    m_envoyer->setEnabled(false);
    m_etat->show();

    if (m_mode->currentIndex() == 1 && !cinInconnu) {
        repondreOllama(texte);
        return;
    }

    // assistant intégré : petite pause pour un échange naturel
    QTimer::singleShot(450, this, [this, texte, identifie, cinInconnu]() {
        QString rep;
        if (cinInconnu) {
            rep = "Je ne trouve aucun client avec ce CIN. Vérifiez les 8 chiffres et réessayez.";
        } else if (identifie) {
            rep = "Merci " + m_courant.nom + ", je vous ai identifié(e).\n"
                                             "Vous avez " + QString::number(m_courant.points) + " point(s), niveau " + m_courant.niveau + ".";
            if (AssistantIA::estAnniversaire(m_courant))
                rep += "\n\n" + AssistantIA::texteAnniversaire(m_courant);
            QString reste = texte;
            reste.remove(QRegularExpression(R"((?<!\d)\d{8}(?!\d))"));
            reste = reste.trimmed();
            if (normaliser(reste).count(QRegularExpression("[a-z]")) >= 3)
                rep += "\n\n" + AssistantIA::repondreLocal(reste, m_courant);
            else
                rep += "\nQue puis-je faire pour vous ?";
        } else {
            rep = AssistantIA::repondreLocal(texte, m_courant);
        }
        afficherReponse(rep);
    });
}

QString ChatDialog::promptSysteme() const
{
    QString s;
    s += "Tu es l'assistant virtuel de l'Atelier Vintage Couture. Tu réponds automatiquement aux clients, "
         "sans intervention d'un employé. Réponds à TOUTE question du client, qu'elle concerne l'atelier ou non "
         "(conseils de mode, entretien des vêtements, culture générale…), de façon utile et personnalisée. "
         "Réponds toujours en français, de façon chaleureuse, claire et concise (5 phrases maximum). "
         "Pour tout ce qui concerne l'atelier (prix, horaires, promotions, points, niveaux, anniversaire), utilise "
         "uniquement les informations ci-dessous et n'invente ni prix, ni délais, ni promesses ; si une information "
         "de l'atelier manque, dis-le simplement. N'utilise pas de mise en forme Markdown.\n\n";
    s += "INFORMATIONS DE L'ATELIER :\n" + AssistantIA::connaissances() + "\n";
    s += "DATE DU JOUR : " + QDate::currentDate().toString("dd/MM/yyyy") + "\n\n";
    if (m_courant.connu) {
        s += "CLIENT IDENTIFIÉ : " + m_courant.nom + ", niveau " + m_courant.niveau + ", "
             + QString::number(m_courant.points) + " points";
        if (m_courant.naissance.isValid())
            s += ", date de naissance " + m_courant.naissance.toString("dd/MM");
        s += ".\n";
        if (AssistantIA::estAnniversaire(m_courant))
            s += "C'est son anniversaire aujourd'hui : souhaite-le lui et rappelle sa réduction de "
                 + QString::number(AssistantIA::reductionAnniversaire(m_courant.niveau))
                 + " % avec le code " + AssistantIA::codeAnniversaire(m_courant) + ".\n";
    } else {
        s += "Le client n'est pas encore identifié : pour les questions personnelles (points, niveau, anniversaire), "
             "demande-lui son numéro de CIN (8 chiffres).\n";
    }
    s += "En cas de réclamation, montre de l'empathie et explique que la demande est enregistrée pour être traitée.";
    return s;
}

QJsonArray ChatDialog::historique() const
{
    // 12 derniers messages, en alternant user / assistant
    QJsonArray msgs;
    const int debut = qMax(0, int(m_hist.size()) - 12);
    QString dernierRole;
    for (int i = debut; i < m_hist.size(); ++i) {
        const Message &m = m_hist.at(i);
        if (msgs.isEmpty() && m.role != "user")
            continue;
        if (!msgs.isEmpty() && m.role == dernierRole) {
            QJsonObject o = msgs.at(msgs.size() - 1).toObject();
            o["content"] = o.value("content").toString() + "\n" + m.texte;
            msgs.replace(msgs.size() - 1, o);
        } else {
            QJsonObject o;
            o["role"] = m.role;
            o["content"] = m.texte;
            msgs.append(o);
        }
        dernierRole = m.role;
    }
    return msgs;
}

void ChatDialog::repondreOllama(const QString &texte)
{
    QString modele = m_modele->text().trimmed();
    if (modele.isEmpty())
        modele = "llama3.2";

    QJsonArray msgs;
    QJsonObject sys;
    sys["role"] = "system";
    sys["content"] = promptSysteme();
    msgs.append(sys);
    const QJsonArray h = historique();
    for (const QJsonValue &v : h)
        msgs.append(v);

    QJsonObject corps;
    corps["model"] = modele;
    corps["messages"] = msgs;
    corps["stream"] = false;

    QNetworkRequest req(QUrl("http://localhost:11434/api/chat"));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setTransferTimeout(180000);             // un modèle local peut être lent au premier message

    QNetworkReply *rep = m_net.post(req, QJsonDocument(corps).toJson(QJsonDocument::Compact));
    connect(rep, &QNetworkReply::finished, this, [this, rep, texte]() {
        const QByteArray data = rep->readAll();
        const QNetworkReply::NetworkError err = rep->error();
        const QString erreurReseau = rep->errorString();
        rep->deleteLater();

        const QJsonObject o = QJsonDocument::fromJson(data).object();
        const QString reponse = o.value("message").toObject().value("content").toString().trimmed();
        if (!reponse.isEmpty()) {
            afficherReponse(reponse);
            return;
        }

        QString detail = o.value("error").toString();
        if (err == QNetworkReply::ConnectionRefusedError)
            detail = "Ollama n'est pas lancé sur cet ordinateur";
        else if (detail.isEmpty())
            detail = erreurReseau;
        afficherReponse(AssistantIA::repondreLocal(texte, m_courant) +
                        "\n\n(IA locale indisponible : " + detail + " — réponse de l'assistant intégré.)");
    });
}

}  // namespace Cli
