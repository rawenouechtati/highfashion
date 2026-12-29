#ifndef CONNEXION_H
#define CONNEXION_H

#include <QDialog>
#include <QPixmap>
#include "employe.h"

class QLineEdit;
class QLabel;
class QCheckBox;
class QToolButton;
class QPushButton;
class ValidationFormulaire;

class Connexion : public QDialog
{
    Q_OBJECT

public:
    explicit Connexion(QWidget *parent = nullptr);

    Employe employeConnecte() const { return m_employeConnecte; }

protected:
    void paintEvent(QPaintEvent *event) override;

private slots:
    void onSeConnecterClicked();
    void onBasculerAffichageMotDePasse();
    void onMotDePasseOublieClicked();

private:
    void construireInterface();
    void chargerIdentifiantMemorise();

    QLineEdit *m_champIdentifiant = nullptr;
    QLineEdit *m_champMotDePasse = nullptr;
    QCheckBox *m_caseSouvenir = nullptr;
    QLabel *m_labelErreur = nullptr;
    QToolButton *m_boutonOeil = nullptr;
    QPushButton *m_boutonConnexion = nullptr;
    ValidationFormulaire *m_validation = nullptr;
    bool m_motDePasseVisible = false;
    QPixmap m_imageFond;
    Employe m_employeConnecte;
};

#endif
