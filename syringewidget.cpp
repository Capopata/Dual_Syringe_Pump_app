#include "syringewidget.h"
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>

SyringeWidget::SyringeWidget(int channel, QWidget *parent)
    : QWidget(parent), m_ch(channel)
{
    setMinimumHeight(72);
    setMaximumHeight(90);
}

void SyringeWidget::setProgress(double infused, double target,
                                double flow, int state)
{
    m_infused = infused;
    m_target  = (target > 0) ? target : 1.0;
    m_flow    = flow;
    m_state   = state;
    update();
}

void SyringeWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const int W      = width();
    const int H      = height();
    const int padY   = 10;
    const int labelW = 90;   // khu vực chữ bên trái
    const int needleW= 36;   // chiều rộng đầu kim
    const int badgeW = 80;   // khu vực badge bên phải
    const int barrelX= labelW;
    const int barrelW= W - labelW - needleW - badgeW - 8;
    const int barrelH= H - padY * 2;
    const int barrelY= padY;

    double ratio = qBound(0.0, m_infused / m_target, 1.0);
    int liquidW = static_cast<int>(barrelW * ratio);

    // ── Barrel ──
    QRect barrel(barrelX, barrelY, barrelW, barrelH);
    p.setPen(QPen(QColor("#888"), 1.5));
    p.setBrush(QColor(palette().color(QPalette::Window).lighter(105)));
    p.drawRoundedRect(barrel, 4, 4);

    // ── Liquid ──
    if (liquidW > 0) {
        QColor liquid = (ratio >= 0.8) ? QColor("#ff6b6b") : QColor("#4da6ff");
        p.setBrush(liquid);
        p.setPen(Qt::NoPen);
        // clip to barrel shape
        QPainterPath clip;
        clip.addRoundedRect(barrel, 4, 4);
        p.setClipPath(clip);
        p.drawRect(barrelX, barrelY, liquidW, barrelH);
        p.setClipping(false);
    }

    // ── Tick marks ──
    p.setPen(QPen(QColor("#aaa"), 0.8));
    int ticks = 10;
    for (int i = 1; i < ticks; ++i) {
        int tx = barrelX + barrelW * i / ticks;
        int th = (i % 5 == 0) ? barrelH / 2 : barrelH / 4;
        p.drawLine(tx, barrelY, tx, barrelY + th);
    }

    // ── Piston ──
    int pistonX = barrelX + liquidW;
    p.setPen(QPen(QColor("#555"), 1));
    p.setBrush(QColor("#bbb"));
    p.drawRoundedRect(pistonX - 4, barrelY - 5, 8, barrelH + 10, 2, 2);

    // ── Needle (tam giác) ──
    int nX   = barrelX + barrelW;
    int nMid = barrelY + barrelH / 2;
    QPainterPath needle;
    needle.moveTo(nX, barrelY + barrelH * 0.2);
    needle.lineTo(nX, barrelY + barrelH * 0.8);
    needle.lineTo(nX + needleW, nMid);
    needle.closeSubpath();
    p.setPen(QPen(QColor("#888"), 1));
    p.setBrush(QColor("#ddd"));
    p.drawPath(needle);

    // ── Label trái ──
    p.setPen(QColor("#222"));
    QFont f = p.font();
    f.setPointSize(8); f.setBold(true);
    p.setFont(f);
    p.drawText(0, barrelY, labelW - 4, barrelH / 2,
               Qt::AlignRight | Qt::AlignVCenter,
               QString("CH%1").arg(m_ch + 1));

    f.setBold(false); f.setPointSize(7);
    p.setFont(f);
    p.setPen(QColor("#555"));
    p.drawText(0, barrelY + barrelH / 2, labelW - 4, barrelH / 2,
               Qt::AlignRight | Qt::AlignVCenter,
               QString("%1/%2 mL")
                   .arg(m_infused, 0, 'f', 4)
                   .arg(m_target,  0, 'f', 3));

    // ── % ở giữa barrel ──
    f.setPointSize(8); f.setBold(true);
    p.setFont(f);
    p.setPen(QColor("#111"));
    p.drawText(barrel, Qt::AlignCenter,
               QString("%1%").arg(ratio * 100, 0, 'f', 1));

    // ── Badge phải: state + flow ──
    int bx = W - badgeW + 4;
    QColor stateColor = (m_state == 1) ? QColor("#28a745") : QColor("#dc3545");
    p.setBrush(stateColor.lighter(160));
    p.setPen(stateColor);
    p.drawRoundedRect(bx, barrelY, badgeW - 6, barrelH / 2 - 2, 4, 4);
    f.setPointSize(7); f.setBold(true);
    p.setFont(f);
    p.setPen(stateColor.darker(150));
    p.drawText(bx, barrelY, badgeW - 6, barrelH / 2 - 2,
               Qt::AlignCenter,
               m_state == 1 ? "RUN" : "STOP");

    f.setBold(false); f.setPointSize(7);
    p.setFont(f);
    p.setPen(QColor("#555"));
    p.drawText(bx - 2, barrelY + barrelH / 2 + 1, badgeW, barrelH / 2,
               Qt::AlignCenter,
               QString("%1\nmL/h").arg(m_flow, 0, 'f', 3));
    stopBadgeRect = QRect(bx, barrelY, badgeW - 6, barrelH / 2 - 2);
}
void SyringeWidget::mousePressEvent(QMouseEvent *e) {
    // kiểm tra e->pos() có nằm trong vùng badge STOP không
    if (stopBadgeRect.contains(e->pos()))
        emit stopRequested(m_ch);
}