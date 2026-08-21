#pragma once
// SnapshotWidget：波场快照浏览 / 播放（叠加检波器位置）
#include <QWidget>
#include <QSlider>
#include <QTimer>
#include <QPushButton>
#include <QLabel>
#include "core/FdSolver2D.h"

namespace vsp {

class SnapCanvas;

class SnapshotWidget : public QWidget {
    Q_OBJECT
    friend class SnapCanvas;
public:
    explicit SnapshotWidget(QWidget *parent = nullptr);
    void setSnapshots(const FdResult &r);
    void clearAll();

private:
    QVector<float> m_snaps;
    QVector<double> m_geoS, m_geoZ; // 样点索引
    int m_nx = 0, m_nz = 0, m_frames = 0, m_snapEvery = 0;
    double m_dt = 0, m_dz = 0;
    QString m_title;
    QSlider *m_slider = nullptr;
    QPushButton *m_playBtn = nullptr;
    QLabel *m_label = nullptr;
    QTimer m_timer;
    QWidget *m_canvas = nullptr;

    void updateLabel();
};

} // namespace vsp
