#ifndef SYRINGEWIDGET_H
#define SYRINGEWIDGET_H

#include <QWidget>

class SyringeWidget : public QWidget {
    Q_OBJECT
public:
    explicit SyringeWidget(int channel, QWidget *parent = nullptr);
    void setProgress(double infused, double target, double flow, int state);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;

private:
    int    m_ch      = 0;
    double m_infused = 0.0;
    double m_target  = 1.0;
    double m_flow    = 0.0;
    int    m_state   = 0;
    QRect stopBadgeRect;
signals:
    void stopRequested(int channel);
};
#endif