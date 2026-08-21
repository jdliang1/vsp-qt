#pragma once
// GatherWidget：VSP 道集显示（变密度 + 波形）
#include <QWidget>
#include "core/FdSolver2D.h"

namespace vsp {

class GatherWidget : public QWidget {
    Q_OBJECT
public:
    explicit GatherWidget(QWidget *parent = nullptr);
    void setGather(const FdResult &r);
    void clearGather();
    void setGain(double g) { m_gain = g; update(); }
    double gain() const { return m_gain; }
    QSize minimumSizeHint() const override { return {420, 300}; }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QVector<float> m_data; // nr × nt
    QVector<double> m_tvd, m_offsets;
    int m_nr = 0, m_nt = 0;
    double m_dt = 0, m_gain = 1.0;
    QString m_title;
};

} // namespace vsp
