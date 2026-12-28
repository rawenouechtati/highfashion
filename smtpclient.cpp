#include "smtpclient.h"

#include <QSslSocket>
#include <QSettings>
#include <QDateTime>
#include <QLocale>
#include <QUuid>
#include <QDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QSpinBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QRegularExpression>

// ---------------------------------------------------------------- parametres
SmtpConfig SmtpClient::charger()
{
    QSettings st("AtelierVintageCouture", "Smtp");
    SmtpConfig c;
    c.hote        = st.value("hote", c.hote).toString();
    c.port        = st.value("port", c.port).toInt();
    c.utilisateur = st.value("utilisateur").toString();
    c.expediteur  = st.value("expediteur").toString();
    // simple encodage (pas du chiffrement) pour ne pas stocker le mot de passe en clair
    c.motDePasse  = QString::fromUtf8(QByteArray::fromBase64(st.value("mdp").toByteArray()));
    return c;
}

void SmtpClient::enregistrer(const SmtpConfig &c)
{
    QSettings st("AtelierVintageCouture", "Smtp");
    st.setValue("hote", c.hote);
    st.setValue("port", c.port);
    st.setValue("utilisateur", c.utilisateur);
    st.setValue("expediteur", c.expediteur);
    st.setValue("mdp", c.motDePasse.toUtf8().toBase64());
}

bool SmtpClient::configurer(QWidget *parent)
{
    const SmtpConfig c = charger();
    QDialog d(parent);
    d.setWindowTitle("Paramètres e-mail (SMTP)");
    auto *form = new QFormLayout(&d);

    auto *hote = new QLineEdit(c.hote, &d);
    auto *port = new QSpinBox(&d);
    port->setRange(1, 65535);
    port->setValue(c.port);
    auto *user = new QLineEdit(c.utilisateur, &d);
    auto *mdp  = new QLineEdit(c.motDePasse, &d);
    mdp->setEchoMode(QLineEdit::Password);
    auto *exp  = new QLineEdit(c.expediteur, &d);
    exp->setPlaceholderText("(identique à l'utilisateur)");

    form->addRow("Serveur SMTP :", hote);
    form->addRow("Port :", port);
    form->addRow("Utilisateur :", user);
    form->addRow("Mot de passe :", mdp);
    form->addRow("Expéditeur :", exp);
    auto *aide = new QLabel("Port 587 = STARTTLS, port 465 = SSL.\n"
                            "Gmail : smtp.gmail.com et « mot de passe d'application ».", &d);
    form->addRow(aide);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
    form->addRow(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);

    if (d.exec() != QDialog::Accepted) return false;

    SmtpConfig n;
    n.hote        = hote->text().trimmed();
    n.port        = port->value();
    n.utilisateur = user->text().trimmed();
    n.motDePasse  = mdp->text();
    n.expediteur  = exp->text().trimmed();
    enregistrer(n);
    return true;
}

// ---------------------------------------------------------------- protocole
namespace {

// Echange ligne par ligne avec le serveur (reponses SMTP, y compris multi-lignes)
struct Session {
    QSslSocket sock;
    QString erreur;

    bool lire(int attendu, QString *texte = nullptr)
    {
        QString tout;
        int code = 0;
        while (true) {
            while (!sock.canReadLine()) {
                if (!sock.waitForReadyRead(20000)) {
                    erreur = "Le serveur ne répond pas (délai dépassé).";
                    return false;
                }
            }
            const QString ligne = QString::fromUtf8(sock.readLine()).trimmed();
            tout += ligne + "\n";
            code = ligne.left(3).toInt();
            if (ligne.size() < 4 || ligne.at(3) != '-') break;   // derniere ligne de la reponse
        }
        if (texte) *texte = tout;
        if (code != attendu) {
            erreur = QString("Réponse inattendue du serveur (%1 attendu) : %2").arg(attendu).arg(tout.trimmed());
            return false;
        }
        return true;
    }

    bool cmd(const QByteArray &ligne, int attendu, QString *texte = nullptr)
    {
        sock.write(ligne + "\r\n");
        if (!sock.waitForBytesWritten(20000)) {
            erreur = "Envoi impossible vers le serveur.";
            return false;
        }
        return lire(attendu, texte);
    }
};

QString encoderEntete(const QString &s)
{
    return "=?UTF-8?B?" + QString::fromLatin1(s.toUtf8().toBase64()) + "?=";
}

QByteArray base64Lignes(const QByteArray &donnees)
{
    const QByteArray b = donnees.toBase64();
    QByteArray r;
    for (int i = 0; i < b.size(); i += 76)
        r += b.mid(i, 76) + "\r\n";
    return r;
}

} // namespace

bool SmtpClient::envoyer(const SmtpConfig &c, const QString &destinataire,
                         const QString &sujet, const QString &corps, QString &erreur)
{
    if (!c.complete()) { erreur = "Paramètres SMTP incomplets."; return false; }
    if (!QRegularExpression("^[^@\\s]+@[^@\\s]+\\.[^@\\s]+$").match(destinataire).hasMatch()) {
        erreur = "Adresse du destinataire invalide.";
        return false;
    }
    const QString exp = c.expediteur.isEmpty() ? c.utilisateur : c.expediteur;

    Session s;
    const bool ssl = (c.port == 465);
    if (ssl) s.sock.connectToHostEncrypted(c.hote, quint16(c.port));
    else     s.sock.connectToHost(c.hote, quint16(c.port));

    if (!(ssl ? s.sock.waitForEncrypted(20000) : s.sock.waitForConnected(20000))) {
        erreur = "Connexion au serveur impossible : " + s.sock.errorString();
        return false;
    }

    QString rep;
    bool ok = s.lire(220)
              && s.cmd("EHLO atelier-vintage", 250);
    if (ok && !ssl) {
        ok = s.cmd("STARTTLS", 220);
        if (ok) {
            s.sock.startClientEncryption();
            if (!s.sock.waitForEncrypted(20000)) {
                erreur = "Chiffrement TLS impossible : " + s.sock.errorString();
                return false;
            }
            ok = s.cmd("EHLO atelier-vintage", 250);
        }
    }
    if (ok) ok = s.cmd("AUTH LOGIN", 334)
             && s.cmd(c.utilisateur.toUtf8().toBase64(), 334)
             && s.cmd(c.motDePasse.toUtf8().toBase64(), 235);
    if (!ok && s.erreur.contains("535"))
        s.erreur = "Identifiants refusés (utilisateur ou mot de passe incorrect). "
                   "Avec Gmail, utilisez un « mot de passe d'application ».";
    if (ok) ok = s.cmd("MAIL FROM:<" + exp.toUtf8() + ">", 250)
             && s.cmd("RCPT TO:<" + destinataire.toUtf8() + ">", 250)
             && s.cmd("DATA", 354);

    if (ok) {
        QByteArray msg;
        msg += "From: " + exp.toUtf8() + "\r\n";
        msg += "To: " + destinataire.toUtf8() + "\r\n";
        msg += "Subject: " + encoderEntete(sujet).toUtf8() + "\r\n";
        msg += "Date: " + QLocale::c().toString(QDateTime::currentDateTimeUtc(), "ddd, dd MMM yyyy HH:mm:ss").toUtf8() + " +0000\r\n";
        msg += "Message-ID: <" + QUuid::createUuid().toString(QUuid::WithoutBraces).toUtf8() + "@atelier-vintage>\r\n";
        msg += "MIME-Version: 1.0\r\n";
        msg += "Content-Type: text/plain; charset=UTF-8\r\n";
        msg += "Content-Transfer-Encoding: base64\r\n\r\n";
        msg += base64Lignes(corps.toUtf8());     // base64 : aucun risque de ligne commencant par "."
        msg += ".\r\n";
        s.sock.write(msg);
        if (!s.sock.waitForBytesWritten(30000)) { s.erreur = "Envoi du message interrompu."; ok = false; }
        else ok = s.lire(250);
    }

    if (ok) {
        s.sock.write("QUIT\r\n");
        s.sock.waitForBytesWritten(3000);
        s.sock.disconnectFromHost();
        return true;
    }
    erreur = s.erreur;
    s.sock.abort();
    return false;
}