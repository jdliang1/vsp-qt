#include "InterfaceMapWidget.h"
#include <QPainter>
#include <QMouseEvent>
#include <algorithm>
#include <cmath>

namespace vsp {

InterfaceMapWidget::InterfaceMapWidget(Project *proj, QWidget *parent)
    : QWidget(parent), m_proj(proj) {
    setMouseTracking(true);
    connect(m_proj, &Project::modelChanged, this, qOverload<>(&QWidget::update));
    connect(m_proj, &Project::geometryChanged, this, qOverload<>(&QWidget::update));
}

void InterfaceMapWidget::setInterfaceIndex(int idx) { m_idx = idx; update(); }
void InterfaceMapWidget::setBrush(double radius, double strength) {
    m_radius = radius; m_strength = strength;
}

QRectF InterfaceMapWidget::mapRect() const {
    const double m = 44; // 留给坐标轴
    QRectF r(m, 8, width() - m - 12, height() - m + 20);
    const auto &e = m_proj->extent;
    double ar = e.xSize / std::max(1.0, e.ySize);
    if (r.width() / r.height() > ar) r.setWidth(r.height() * ar);
    else r.setHeight(r.width() / ar);
    return r;
}

bool InterfaceMapWidget::toModel(const QPoint &px, double &x, double &y) const {
    QRectF r = mapRect();
    const auto &e = m_proj->extent;
    x = e.x0 + (px.x() - r.left()) / r.width() * e.xSize;
    y = e.y0 + (px.y() - r.top()) / r.height() * e.ySize;
    return r.contains(px);
}

static QColor depthColor(double t) { // t: 0..1 蓝→青→绿→黄→红
    t = std::max(0.0, std::min(1.0, t));
    struct Stop { double t; int r, g, b; };
    static const Stop stops[] = {
        {0.0, 49, 54, 149}, {0.25, 69, 117, 180}, {0.5, 116, 173, 89},
        {0.75, 254, 224, 144}, {1.0, 215, 48, 39},
    };
    for (int i = 1; i < 5; ++i)
        if (t <= stops[i].t) {
            double f = (t - stops[i - 1].t) / (stops[i].t - stops[i - 1].t);
            return QColor(int(stops[i - 1].r + f * (stops[i].r - stops[i - 1].r)),
                          int(stops[i - 1].g + f * (stops[i].g - stops[i - 1].g)),
                          int(stops[i - 1].b + f * (stops[i].b - stops[i - 1].b)));
        }
    return QColor(215, 48, 39);
}

void InterfaceMapWidget::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), QColor(24, 27, 34));

    if (m_idx < 0 || m_idx >= m_proj->interfaces.size()) {
        p.setPen(QColor(180, 185, 195));
        p.drawText(rect(), Qt::AlignCenter,
                   QStringLiteral("在「模型」选项卡中选择一个界面进行编辑"));
        return;
    }
    const auto &s = m_proj->interfaces[m_idx];
    const auto &e = m_proj->extent;
    QRectF r = mapRect();

    float dmin = 1e9f, dmax = -1e9f;
    for (float d : s.depth) { dmin = std::min(dmin, d); dmax = std::max(dmax, d); }
    if (dmax - dmin < 1e-3f) dmax = dmin + 1;

    // 深度场热图
    QImage img(s.nx, s.ny, QImage::Format_RGB32);
    for (int iy = 0; iy < s.ny; ++iy)
        for (int ix = 0; ix < s.nx; ++ix) {
            double t = double(s.at(ix, iy) - dmin) / (dmax - dmin);
            img.setPixelColor(ix, iy, depthColor(t));
        }
    p.drawImage(r, img.flipped(Qt::Vertical)); // y 向下增大 ↔ 屏幕向下

    p.setPen(QPen(QColor(200, 205, 215), 1));
    p.drawRect(r);

    // 坐标轴标注
    p.setPen(QColor(170, 175, 185));
    QFont f = p.font(); f.setPixelSize(11); p.setFont(f);
    for (int i = 0; i <= 4; ++i) {
        double xv = e.x0 + e.xSize * i / 4, yv = e.y0 + e.ySize * i / 4;
        double sx = r.left() + r.width() * i / 4, sy = r.top() + r.height() * i / 4;
        p.drawText(QPointF(sx - 12, r.bottom() + 16), QString::number(int(xv)));
        p.drawText(QPointF(4, sy + 4), QString::number(int(yv)));
    }
    p.drawText(QPointF(r.left(), height() - 6),
               QStringLiteral("%1   深度 %2 ~ %3 m（左键加深 / 右键抬浅，笔刷半径 %4 m）")
                   .arg(s.name).arg(int(dmin)).arg(int(dmax)).arg(int(m_radius)));

    // 观测系统标记
    auto toPx = [&](double x, double y) {
        return QPointF(r.left() + (x - e.x0) / e.xSize * r.width(),
                       r.top() + (y - e.y0) / e.ySize * r.height());
    };
    // 井口
    QPointF w = toPx(m_proj->well.wellheadX, m_proj->well.wellheadY);
    p.setPen(QPen(Qt::white, 2));
    p.setBrush(QColor(255, 214, 64));
    p.drawEllipse(w, 5, 5);
    p.drawText(w + QPointF(8, 4), QStringLiteral("井口"));
    // 炮点
    p.setBrush(QColor(235, 64, 52));
    for (const auto &sh : m_proj->shots) {
        QPointF sp = toPx(sh.x, sh.y);
        p.drawEllipse(sp, 4, 4);
        p.drawText(sp + QPointF(7, 4), sh.name);
    }
    // 笔刷范围圈
    if (underMouse()) {
        double mx, my;
        if (toModel(mapFromGlobal(QCursor::pos()), mx, my)) {
            p.setPen(QPen(QColor(255, 255, 255, 160), 1, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            double pr = m_radius / e.xSize * r.width();
            p.drawEllipse(toPx(mx, my), pr, pr);
        }
    }
}

void InterfaceMapWidget::applyBrush(const QPoint &px, Qt::MouseButton btn) {
    double x, y;
    if (!toModel(px, x, y) || m_idx < 0) return;
    double dz = btn == Qt::RightButton ? -m_strength : m_strength;
    m_proj->brushInterface(m_idx, x, y, m_radius, dz);
}

void InterfaceMapWidget::mousePressEvent(QMouseEvent *e) {
    if (e->button() == Qt::LeftButton || e->button() == Qt::RightButton) {
        m_painting = true; m_btn = e->button();
        applyBrush(e->pos(), m_btn);
    }
}
void InterfaceMapWidget::mouseMoveEvent(QMouseEvent *e) {
    if (m_painting) applyBrush(e->pos(), m_btn);
    else update(); // 笔刷圈跟随
}
void InterfaceMapWidget::mouseReleaseEvent(QMouseEvent *) { m_painting = false; }

} // namespace vsp
