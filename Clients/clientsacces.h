#ifndef CLIENTSACCES_H
#define CLIENTSACCES_H

#include <QDialog>
#include <QString>
#include <functional>

class Arduino;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace Cli {

constexpr int POINTS_ACCES = 10;

class AccesDialog : public QDialog
{
public:
    explicit AccesDialog(QWidget *parent = nullptr, std::function<void()> apresAjout = nullptr);

    static QString verifier(const QString &code);

private:
    void ligneRecue(const QString &ligne);
    void toucheRecue(QChar touche);
    void traiterCode(const QString &code, bool depuisArduino);
    void journaliser(const QString &texte, const QString &couleur);

    Arduino *m_arduino = nullptr;
    QPushButton *m_btnConnexion = nullptr;
    QLabel *m_etat = nullptr;
    QLabel *m_resultat = nullptr;
    QListWidget *m_journal = nullptr;
    QLineEdit *m_codeTest = nullptr;
    std::function<void()> m_apresAjout;
};

}

#endif
