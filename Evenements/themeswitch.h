#ifndef THEMESWITCH_H
#define THEMESWITCH_H

#include <QAbstractButton>

class QVariantAnimation;

// Interrupteur « Light / Dark » animé : un curseur glisse sur une piste qui passe du ciel de jour
// (soleil, nuages) à la nuit (croissant de lune, étoiles). Coché = mode sombre.
class ThemeSwitch : public QAbstractButton
{
    Q_OBJECT

public:
    explicit ThemeSwitch(QWidget *parent = nullptr);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

    bool isDark() const { return isChecked(); }
    void setDark(bool dark, bool animate = true);   // animate = false : change sans animation

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void checkStateSet() override;

private:
    QRectF trackRect() const;

    qreal  m_pos = 0.0;          // 0 = clair, 1 = sombre (position animée du curseur)
    bool   m_instant = false;
    QVariantAnimation *m_anim;
};

#endif // THEMESWITCH_H
