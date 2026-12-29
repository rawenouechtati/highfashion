#ifndef THEMESWITCH_H
#define THEMESWITCH_H

#include <QAbstractButton>

class QVariantAnimation;

class ThemeSwitch : public QAbstractButton
{
    Q_OBJECT

public:
    explicit ThemeSwitch(QWidget *parent = nullptr);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

    bool isDark() const { return isChecked(); }
    void setDark(bool dark, bool animate = true);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void checkStateSet() override;

private:
    QRectF trackRect() const;

    qreal  m_pos = 0.0;
    bool   m_instant = false;
    QVariantAnimation *m_anim;
};

#endif
