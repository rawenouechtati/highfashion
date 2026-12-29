#ifndef POINTAGEBADGE_H
#define POINTAGEBADGE_H

#include <QWidget>
#include <QSet>
#include <QString>
#include "employe.h"

class QLineEdit;
class QPushButton;
class QLabel;
class QComboBox;
class QTimer;
class QPlainTextEdit;
class Arduino;

class PointageBadge : public QWidget
{
    Q_OBJECT
public:
    explicit PointageBadge(QWidget *parent = nullptr);
    ~PointageBadge() override;

    void afficherMessage(const QString &texte, bool erreur);

    void libererPort(const QString &port);

public slots:
    Employe::ResultatPointage traiterBadge(const QString &numero);

signals:
    void pointageEffectue(const Employe &employe, Employe::ResultatPointage resultat,
                          const QString &message);
    void attributionDemandee(const QString &badge);
    void borneDetectee(const QString &port);

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void onPasserBadge();
    void onAttribuer();
    void onBasculerPorte();
    void onBasculerLecteur();
    void onLigneLecteur(const QString &ligne);
    void update_label();
    void update_label_porte();
    void scruterCartes();
    void onTesterPorte();

private:
    bool commanderPorte(const QString &commande);
    void sonderPorte(const QString &port);
    static void journaliserConnexion(int ret, Arduino *carte);
    void poserQuestion();
    void conclureSonde(bool estPorte, bool silencieuse = false);
    void echangerEnLecteur(const QByteArray &premiereLigne);
    void traiterLigneLecteur(const QByteArray &data);
    void permuterCartes(bool porteConfirmee);
    void journaliser(const QString &sens, const QString &port, const QByteArray &texte);
    void ecrirePorte(const QByteArray &ligne);
    void afficherEtatPorte(const QString &texte, bool ok);
    void afficherEtatLecteur(const QString &texte, bool ok);
    void majEtat();
    void traiterBadgeLecteur(const QString &brut);
    void remplirPorts(QComboBox *combo);
    static QString connecterCarte(Arduino *carte, const Arduino *autre, const QComboBox *combo,
                                  const QString &nom, bool *ok);
    static QString portChoisi(const QComboBox *combo);

    QLineEdit   *m_champBadge = nullptr;
    QPushButton *m_btnPasser = nullptr;
    QPushButton *m_btnAttribuer = nullptr;
    QLabel      *m_lblMessage = nullptr;
    QWidget     *m_zoneCartes = nullptr;
    QPushButton *m_btnCartes = nullptr;
    QLabel      *m_lblLecteur = nullptr;
    QComboBox   *m_comboLecteur = nullptr;
    QPushButton *m_btnLecteur = nullptr;
    QLabel      *m_lblPorte = nullptr;
    QComboBox   *m_comboPort = nullptr;
    QPushButton *m_btnPorte = nullptr;
    QPushButton *m_btnTesterPorte = nullptr;
    QLabel      *m_lblEtat = nullptr;
    Arduino     *m_lecteur = nullptr;
    Arduino     *m_arduino = nullptr;

    enum class Sonde { Aucune, Attente, Question };
    Sonde        m_sonde = Sonde::Aucune;
    QString      m_portSonde;
    int          m_essaisSonde = 0;
    QString      m_portLecteurAttendu;
    QString      m_dernierBadge;
    QSet<QString> m_portsRefuses;
    QTimer      *m_minuterieCartes = nullptr;
    QTimer      *m_delaiSonde = nullptr;
    bool         m_porteNonConfirmee = false;
    QByteArray   m_dernierRecuPorte;
    QPlainTextEdit *m_journal = nullptr;
    bool         m_automatique = true;
};

#endif
