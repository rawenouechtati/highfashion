#pragma once
#include <QByteArray>
#include <QImage>
#include <QVector>

namespace Art {

class CodeQr
{
public:
    enum Correction { L = 0, M = 1 };

    static bool encoder(const QByteArray &octets, CodeQr &resultat, Correction niveau = M);

    int taille() const { return taille_; }
    int version() const { return version_; }
    bool module(int x, int y) const;
    QImage image(int pixelsParModule = 8, int bordure = 4) const;

private:
    int version_ = 0, taille_ = 0;
    QVector<quint8> modules_;
    QVector<quint8> fonction_;

    void tracerMotifs(int niveauFormat);
    void tracerFormat(int niveauFormat, int masque);
    void placerDonnees(const QVector<quint8> &mots);
    void appliquerMasque(int masque);
    long penalite() const;
    void fixer(int x, int y, bool noir) { modules_[y * taille_ + x] = noir; fonction_[y * taille_ + x] = 1; }
};

}
