#include "SnapshotWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPainter>
#include <algorithm>
#include <cmath>

namespace vsp {

// 内嵌画布
class SnapCanvas : public QWidget {
public:
    SnapshotWidget *owner = nullptr;
    explicit SnapCanvas(SnapshotWidget *o, QWidget *p = nullptr) : QWidget(p), owner(o) {}
    void paintEvent(QPaintEvent *) override;
};

SnapshotWidget::SnapshotWidget(QWidget *parent) : QWidget(parent) {
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    m_canvas = new SnapCanvas(this, this);
    m_canvas->setMinimumSize(300, 240);
    lay->addWidget(m_canvas, 1);
    auto *bar = new QHBoxLayout;
    m_playBtn = new QPushButton(QStringLiteral("▶ 播放"));
    m_slider = new QSlider(Qt::Horizontal);
    m_label = new QLabel(QStringLiteral("—"));
    bar->addWidget(m_playBtn);
    bar->addWidget(m_slider, 1);
    bar->addWidget(m_label);
    lay->addLayout(bar);

    connect(m_slider, &QSlider::valueChanged, this, [this](int) { updateLabel(); m_canvas->update(); });
    connect(m_playBtn, &QPushButton::clicked, this, [this] {
        if (m_timer.isActive()) { m_timer.stop(); m_playBtn->setText(QStringLiteral("▶ 播放")); }
        else if (m_frames > 1) { m_timer.start(80); m_playBtn->setText(QStringLiteral("⏸ 暂停")); }
    });
    connect(&m_timer, &QTimer::timeout, this, [this] {
        int v = m_slider->value() + 1;
        if (v >= m_frames) v = 0;
        m_slider->setValue(v);
    });
}

void SnapshotWidget::setSnapshots(const FdResult &r) {
    m_timer.stop(); m_playBtn->setText(QStringLiteral("▶ 播放"));
    m_snaps = r.snaps; m_nx = r.nx2; m_nz = r.nz;
    m_frames = r.nFrames; m_snapEvery = r.snapEvery; m_dt = r.dt; m_dz = r.dz;
    m_title = r.shotName;
    // 检波器位置（样点坐标）
    m_geoS.clear(); m_geoZ.clear();
    // sec 中 geoS/geoZ 已保存于 Section2D；这里由 result 恢复不出精确值，用 offsets/tvd 近似
    for (int i = 0; i < r.geoTvd.size(); ++i) {
        m_geoS << (r.offsets[i] - r.sMin) / r.dx2;
        m_geoZ << r.geoTvd[i] / r.dz;
    }
    m_slider->setRange(0, std::max(0, m_frames - 1));
    m_slider->setValue(0);
    updateLabel();
    m_canvas->update();
}

void SnapshotWidget::clearAll() {
    m_timer.stop();
    m_snaps.clear(); m_frames = 0;
    m_slider->setRange(0, 0);
    m_label->setText(QStringLiteral("—"));
    m_canvas->update();
}

void SnapshotWidget::updateLabel() {
    if (m_frames <= 0) { m_label->setText(QStringLiteral("—")); return; }
    double t = m_slider->value() * m_snapEvery * m_dt;
    m_label->setText(QStringLiteral("%1  t=%2 s / %3 帧")
                         .arg(m_title).arg(t, 0, 'f', 3).arg(m_frames));
}

void SnapCanvas::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), QColor(24, 27, 34));
    SnapshotWidget *o = owner;
    if (!o || o->m_frames <= 0 || o->m_snaps.isEmpty()) {
        p.setPen(QColor(180, 185, 195));
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("正演后在此查看波场快照"));
        return;
    }
    int fi = o->m_slider->value();
    const size_t N = size_t(o->m_nx) * o->m_nz;
    const float *frame = o->m_snaps.constData() + size_t(fi) * N;

    float amax = 1e-12f;
    for (size_t i = 0; i < N; ++i) amax = std::max(amax, std::fabs(frame[i]));

    QImage img(o->m_nx, o->m_nz, QImage::Format_RGB32);
    for (int iz = 0; iz < o->m_nz; ++iz)
        for (int ix = 0; ix < o->m_nx; ++ix) {
            double v = frame[size_t(iz) * o->m_nx + ix] / amax;
            v = std::max(-1.0, std::min(1.0, v));
            int r = v > 0 ? int(255 * v) : 0;
            int b = v < 0 ? int(-255 * v) : 0;
            img.setPixelColor(ix, iz, QColor::fromRgb(r, 40, b));
        }
    QRectF plot(40, 8, width() - 48, height() - 34);
    // 保持纵横比
    double ar = double(o->m_nx) / o->m_nz;
    if (plot.width() / plot.height() > ar) plot.setWidth(plot.height() * ar);
    else plot.setHeight(plot.width() / ar);
    p.drawImage(plot, img);
    p.setPen(QColor(190, 195, 205));
    p.drawRect(plot);

    // 检波器标记
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 214, 64));
    for (int i = 0; i < o->m_geoS.size(); ++i) {
        double px = plot.left() + o->m_geoS[i] / o->m_nx * plot.width();
        double py = plot.top() + o->m_geoZ[i] / o->m_nz * plot.height();
        p.drawEllipse(QPointF(px, py), 2.5, 2.5);
    }
    // 深度轴
    p.setPen(QColor(170, 175, 185));
    p.drawText(QPointF(6, plot.top() + 10), QStringLiteral("0"));
    p.drawText(QPointF(4, plot.bottom()),
               QStringLiteral("%1m").arg(int(o->m_nz * o->m_dz)));
}

} // namespace vsp
