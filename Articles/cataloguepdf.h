// cataloguepdf.h — catalogue illustré des articles : photos, descriptions et export PDF.
//
// Aucune requête SQL ici (la table ARTICLE n'est pas modifiée) :
//   - la photo d'un article est une copie réduite (JPEG) rangée dans un dossier de données, sous le nom article_0007.jpg
//   - la description personnalisée est gardée dans un petit fichier descriptions.ini ; sans elle, une description
//     automatique est construite à partir des champs de l'article.
// Code volontairement limité au C++11 (comme le reste du module).
#pragma once
#include "article.h"
#include <QImage>
#include <QString>
#include <QVector>

namespace Art {

class CataloguePdf
{
public:
    enum { LONGUEUR_MAX_DESCRIPTION = 600 };   // enum : pas de définition séparée à écrire en C++11

    // --- dossier de données (photos + descriptions) ---
    static QString dossierDonnees();                       // créé au besoin
    static void definirDossier(const QString &dossier);    // pour les tests ; chaîne vide = dossier par défaut

    // --- photos ---
    static QString cheminPhoto(int idArticle);             // chemin du fichier (qu'il existe ou non)
    static bool aUnePhoto(int idArticle);
    static QImage photo(int idArticle);                    // image complète (nulle si pas de photo)
    static QImage miniature(int idArticle, int cote);      // lecture rapide d'une version réduite (nulle si pas de photo)
    static bool enregistrerPhoto(int idArticle, const QString &source, QString *erreur = nullptr);
    static void retirerPhoto(int idArticle);

    // --- descriptions ---
    static QString descriptionAuto(const Article &a);
    static QString descriptionPersonnalisee(int idArticle);                 // "" si aucune
    static QString description(const Article &a);                           // personnalisée, sinon automatique
    static bool enregistrerDescription(int idArticle, const QString &texte);   // texte vide = retire la personnalisée

    // --- export ---
    // PDF A4, 3 articles par page : photo, fiche et description. Renvoie false (et un message) en cas d'échec.
    static bool ecrire(const QVector<Article> &articles, const QString &chemin, QString *erreur = nullptr);
    static int articlesParPage() { return 2; }
};

}  // namespace Art
