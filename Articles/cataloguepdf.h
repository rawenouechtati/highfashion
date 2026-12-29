#pragma once
#include "article.h"
#include <QImage>
#include <QString>
#include <QVector>

namespace Art {

class CataloguePdf
{
public:
    enum { LONGUEUR_MAX_DESCRIPTION = 600 };

    static QString dossierDonnees();
    static void definirDossier(const QString &dossier);

    static QString cheminPhoto(int idArticle);
    static bool aUnePhoto(int idArticle);
    static QImage photo(int idArticle);
    static QImage miniature(int idArticle, int cote);
    static bool enregistrerPhoto(int idArticle, const QString &source, QString *erreur = nullptr);
    static void retirerPhoto(int idArticle);

    static QString descriptionAuto(const Article &a);
    static QString descriptionPersonnalisee(int idArticle);
    static QString description(const Article &a);
    static bool enregistrerDescription(int idArticle, const QString &texte);

    static bool ecrire(const QVector<Article> &articles, const QString &chemin, QString *erreur = nullptr);
    static int articlesParPage() { return 2; }
};

}
