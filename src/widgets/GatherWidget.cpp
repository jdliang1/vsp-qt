#include "GatherWidget.h"
#include <QPainter>
#include <algorithm>
#include <cmath>

namespace vsp {

GatherWidget::GatherWidget(QWidget *parent) : QWidget(parent) {}

void GatherWidget::setGather(const FdResult &r) {
    m_data = r.gather; m_nr = r.nr; m_nt = r.nt; m_dt = r.dt;
    m_tvd = r.geoTvd; m_offsets = r.offsets;
    m_title = QStringLiteral("炮 %1 — %2 道 × %3 样点 (dt=%4 ms)")
                  .arg(r.shotName).arg(r.nr).arg(r.nt).arg(r.dt * 1000, 0, 'f', 2);
    update();
}

void GatherWidget::clearGather() { m_nr = m_nt = 0; m_data.clear(); update(); }

void GatherWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), QColor(24, 27, 34));
    if (m_nr <= 0 || m_nt <= 0) {
        p.setPen(QColor(180, 185, 195));
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("运行正演后在此显示 VSP 道集"));
        return;
    }
    const double ml = 58, mr = 10, mt = 28, mb = 34;
    QRectF plot(ml, mt, width() - ml - mr, height() - mt - mb);

    // 归一化
    float amax = 1e-12f;
    for (float v : m_data) amax = std::max(amax, std::fabs(v));

    // 变密度图（整道集归一 + 增益）；图像 x=道号, y=时间样点
    QImage img(m_nr, m_nt, QImage::Format_RGB32);
    for (int r = 0; r < m_nr; ++r) {
        for (int it = 0; it < m_nt; ++it) {
            double v = m_data[size_t(r) * m_nt + it] / amax * m_gain;
            v = std::max(-1.0, std::min(1.0, v));
            int c = int(127 + 127 * v);
            img.setPixelColor(r, it, QColor::fromRgb(c, c, c));
        }
    }
    p.drawImage(plot, img);

    // 波形叠加
    p.setPen(QPen(QColor(80, 160, 255, 200), 1));
    double traceW = plot.width() / m_nr;
    for (int r = 0; r < m_nr; ++r) {
        double cx = plot.left() + (r + 0.5) * traceW;
        QPolygonF poly;
        for (int it = 0; it < m_nt; ++it) {
            double v = m_data[size_t(r) * m_nt + it] / amax * m_gain;
            v = std::max(-1.0, std::min(1.0, v));
            poly << QPointF(cx + v * traceW * 0.45,
                            plot.top() + double(it) / (m_nt - 1) * plot.height());
        }
        p.drawPolyline(poly);
    }

    // 坐标轴
    p.setPen(QColor(190, 195, 205));
    p.drawRect(plot);
    QFont f = p.font(); f.setPixelSize(11); p.setFont(f);
    for (int i = 0; i <= 5; ++i) {
        double t = m_dt * (m_nt - 1) * i / 5;
        double y = plot.top() + plot.height() * i / 5;
        p.drawText(QPointF(6, y + 4), QStringLiteral("%1 s").arg(t, 0, 'f', 2));
        p.drawLine(QPointF(plot.left() - 4, y), QPointF(plot.left(), y));
    }
    for (int r = 0; r < m_nr; r += std::max(1, m_nr / 8)) {
        double x = plot.left() + (r + 0.5) * traceW;
        QString lab = r < m_tvd.size() ? QStringLiteral("%1m").arg(int(m_tvd[r])) : QString::number(r + 1);
        p.save();
        p.translate(x + 3, plot.bottom() + 30); p.rotate(-60);
        p.drawText(0, 0, lab);
        p.restore();
    }
    p.setPen(QColor(220, 224, 232));
    p.drawText(QPointF(ml, 18), m_title);
}

} // namespace vsp
