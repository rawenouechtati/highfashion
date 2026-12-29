#ifndef CLIENTSDEMO3D_H
#define CLIENTSDEMO3D_H

#include <QDialog>

namespace Cli {
class Demo3DDialog : public QDialog
{
public:
    Demo3DDialog(int article, int correspondance, QWidget *parent = nullptr,
                 const QString &client = QString(), const QString &profil = QString());
};

}

#endif
