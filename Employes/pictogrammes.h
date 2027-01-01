#ifndef PICTOGRAMMES_H
#define PICTOGRAMMES_H

#include <QColor>
#include <QPixmap>
#include <QRectF>
#include <QString>

class QPainter;

void dessinerPictogrammePoste(QPainter &p, const QString &type, const QColor &couleur);

QPixmap pixmapPictogrammePoste(const QString &type, const QColor &couleur, int taille);

enum class Icone { Personne, Groupe, Mallette, Enveloppe, Telephone, Calendrier, Horloge, Document, Loupe, Repartition };

void dessinerIcone(QPainter &p, Icone icone, const QRectF &zone, const QColor &couleur);
QPixmap pixmapIcone(Icone icone, const QColor &couleur, int taille);

#endif
