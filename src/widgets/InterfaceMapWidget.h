#pragma once
// InterfaceMapWidget：界面深度场俯视 2D 编辑器（高斯笔刷）
#include <QWidget>
#include "core/Project.h"

namespace vsp {

class InterfaceMapWidget : public QWidget {
    Q_OBJECT
public:
    explicit InterfaceMapWidget(Project *proj, QWidget *parent = nullptr);
    void setInterfaceIndex(int idx);
    int interfaceIndex() const { return m_idx; }
    void setBrush(double radius, double strengthPerTick); // m, m/tick
    QSize minimumSizeHint() const override { return {420, 360}; }

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *) override;

private:
    Project *m_proj;
    int m_idx = -1;
    double m_radius = 250, m_strength = 20;
    bool m_painting = false;
    Qt::MouseButton m_btn = Qt::NoButton;
    QRectF mapRect() const;
    bool toModel(const QPoint &px, double &x, double &y) const;
    void applyBrush(const QPoint &px, Qt::MouseButton btn);
};

} // namespace vsp
