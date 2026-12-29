#pragma once

#include <QHash>
#include <QColor>
#include <QObject>
#include <QPalette>
#include <QString>

class QApplication;
class QEvent;
class QWidget;
class ThemeSwitch;

class ThemeGlobal : public QObject
{
    Q_OBJECT

public:
    static ThemeGlobal &instance();
    static bool sombre() { return instance().m_sombre; }

    static void installer(QApplication &application);

    void definirSombre(bool sombre);

    void forcerClair(bool force);

    void lier(ThemeSwitch *interrupteur);

    static QString feuilleOriginale(const QWidget *w);

    static constexpr int kAlphaCarte = 226;

    static QColor choisir(const QColor &jour, const QColor &nuit) { return sombre() ? nuit : jour; }

    static QColor texte(const QString &hexClair);
    static QColor fond(const QString &hexClair);
    static QColor trait(const QString &hexClair);
    static QColor adapter(const QColor &couleurClaire);

    static QPalette paletteClaire();
    static QPalette paletteSombre();

signals:
    void changed(bool sombre);

protected:
    bool eventFilter(QObject *objet, QEvent *evenement) override;

private:
    ThemeGlobal() = default;

    QString transformer(const QString &qss, const QWidget *w) const;
    void inspecter(QWidget *w);
    void appliquer();
    void actualiser();

    bool m_sombre = false;
    bool m_preference = false;
    bool m_forceClair = false;
    bool m_installe = false;
    bool m_enCours = false;
    QString m_appOriginale;
    QHash<QString, QString> m_memoire;
};
