#ifndef DOCUMENTRH_H
#define DOCUMENTRH_H

#include <QDate>
#include <QRectF>
#include <QString>
#include "employe.h"

class QPainter;

class DocumentRH
{
public:
    static bool exporterDemandeConge(const Employe &employe, const QDate &debut, const QDate &fin,
                                     const QString &motif, const QString &chemin,
                                     QString *erreur = nullptr);

    static void dessinerDemandeConge(QPainter &p, const QRectF &page, const Employe &employe,
                                     const QDate &debut, const QDate &fin, const QString &motif,
                                     const QDate &dateDemande);
};

#endif
