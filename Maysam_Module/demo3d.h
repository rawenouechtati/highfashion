#ifndef DEMO3D_H
#define DEMO3D_H

#include <QDialog>

// Démonstration 3D d'un article : modèle qui tourne, tissu au choix.
// article : 0 = Robe cocktail « New Look », 1 = Robe du soir, 2 = Robe corolle, 3 = Ensemble jupe-veste
class Demo3DDialog : public QDialog
{
public:
    Demo3DDialog(int article, int correspondance, QWidget *parent = nullptr);
};

#endif // DEMO3D_H
