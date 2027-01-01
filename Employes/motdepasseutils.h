#ifndef MOTDEPASSEUTILS_H
#define MOTDEPASSEUTILS_H

#include <QString>
#include <QCryptographicHash>

inline QString hacherMotDePasse(const QString &motDePasseClair)
{
    const QByteArray donnees = motDePasseClair.toUtf8();
    const QByteArray empreinte = QCryptographicHash::hash(donnees, QCryptographicHash::Sha256);
    return QString::fromLatin1(empreinte.toHex());
}

#endif
