#ifndef VALIDATIONUI_H
#define VALIDATIONUI_H

#include <QList>
#include <QObject>
#include <QString>
#include <functional>

class QComboBox;
class QLabel;
class QLineEdit;
class QWidget;

using Verificateur = std::function<bool(const QString &valeur, QString *erreur)>;

class ValidationFormulaire : public QObject
{
    Q_OBJECT

public:
    explicit ValidationFormulaire(QObject *parent = nullptr);

    void attacherChamp(QLineEdit *champ, Verificateur verificateur, QWidget *cadre = nullptr);

    void attacherCombo(QComboBox *combo, Verificateur verificateur, QLabel *etiquette);

    static QLabel *creerEtiquette(QWidget *parent = nullptr);
    static bool placerSous(QWidget *cible, QLabel *etiquette);

    bool toutValide() const;
    bool revalider();
    QWidget *premierEnErreur() const;

    void afficherErreur(QWidget *champ, const QString &message);
    void effacerMessages();
    void evaluer();

signals:
    void etatChange(bool toutValide);

protected:
    bool eventFilter(QObject *objet, QEvent *evenement) override;

private:
    struct Champ {
        QWidget *widget = nullptr;
        QWidget *cadre = nullptr;
        QLabel *etiquette = nullptr;
        Verificateur verificateur;
        QString styleBase;
    };

    static QString valeurDe(const Champ &champ);
    void controler(const Champ &champ, bool afficherSiVide);
    void montrer(const Champ &champ, const QString &message);
    void cacher(const Champ &champ);
    const Champ *trouver(QObject *widget) const;

    QList<Champ> m_champs;
};

#endif
