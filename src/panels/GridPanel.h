#pragma once
// GridPanel：速度体网格化与 SEG-Y 输出
#include <QWidget>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QPushButton>
#include "core/Project.h"
#include "core/VelocityGrid.h"

namespace vsp {

class GridPanel : public QWidget {
    Q_OBJECT
public:
    explicit GridPanel(Project *proj, QWidget *parent = nullptr);

signals:
    void statusMessage(const QString &msg);

private:
    Project *m_proj;
    QSpinBox *m_nx = nullptr, *m_ny = nullptr, *m_nz = nullptr;
    QDoubleSpinBox *m_dz = nullptr;
    QLabel *m_info = nullptr;
    QPushButton *m_exportBtn = nullptr;
    VelocityVolume m_vol;
    bool m_hasVol = false;
};

} // namespace vsp
