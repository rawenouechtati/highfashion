#ifndef CLIENTSDEMO3D_H
#define CLIENTSDEMO3D_H

#include <QDialog>

namespace Cli {

// Démonstration 3D d'un article : modèle qui tourne, tissu au choix.
// article : 0 = Robe cocktail « New Look », 1 = Robe du soir, 2 = Robe corolle, 3 = Ensemble jupe-veste
// client / profil : client pour lequel la démonstration est faite (nom) et son profil (niveau, points, âge,
// budget) ; la barre « correspondance » est celle calculée pour ce client dans le bloc Recommandations.
class Demo3DDialog : public QDialog
{
public:
    Demo3DDialog(int article, int correspondance, QWidget *parent = nullptr,
                 const QString &client = QString(), const QString &profil = QString());
};

}  // namespace Cli

#endif // CLIENTSDEMO3D_H
