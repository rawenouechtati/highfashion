// clientsacces.h — controle d'acces par code avec l'Arduino (clavier 4x4, sans ecran LCD).
//
// Chaque touche appuyee sur le clavier est envoyee par l'Arduino ("KEY:5") et s'ecrit dans le
// champ « Tester » de la fenetre. La touche # valide le code : l'application le cherche dans
// Oracle (CLIENT.CODE_ACCES). S'il existe, le client gagne 10 points (CLIENT.POINTS) et son
// niveau est mis a jour ; le tableau des clients est rafraichi (voir controle_acces.ino).
#ifndef CLIENTSACCES_H
#define CLIENTSACCES_H

#include <QDialog>
#include <QString>
#include <functional>

class Arduino;          // classe de communication serie du projet (arduino.h, a la racine)
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace Cli {

constexpr int POINTS_ACCES = 10;          // points ajoutes a chaque code correct

class AccesDialog : public QDialog
{
public:
    // apresAjout : appelee apres chaque ajout de points (sert a rafraichir le tableau des clients)
    explicit AccesDialog(QWidget *parent = nullptr, std::function<void()> apresAjout = nullptr);

    // Verifie un code (sans ajouter de points) :
    //   "OK:<prenom>"  si un client porte ce code,  "KO:INCONNU"  sinon.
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

}  // namespace Cli

#endif
