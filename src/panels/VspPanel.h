#pragma once
// VspPanel：井轨迹、检波器排列、炮点设计
#include <QWidget>
#include <QTableWidget>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QCheckBox>
#include <QPushButton>
#include "core/Project.h"

namespace vsp {

class VspPanel : public QWidget {
    Q_OBJECT
public:
    explicit VspPanel(Project *proj, QWidget *parent = nullptr);

signals:
    void pickShotsToggled(bool on);
    void statusMessage(const QString &msg);

public slots:
    void onShotPicked(double x, double y);
    void refreshShots();
    /** 工程加载/新建后，把井口等 UI 控件同步为 Project 当前值 */
    void syncWellUi();

private:
    Project *m_proj;
    QDoubleSpinBox *m_whX = nullptr, *m_whY = nullptr;
    QCheckBox *m_deviated = nullptr;
    QDoubleSpinBox *m_devAz = nullptr, *m_devOffset = nullptr, *m_kop = nullptr;
    QDoubleSpinBox *m_geoTop = nullptr, *m_geoBottom = nullptr;
    QSpinBox *m_geoCount = nullptr;
    QTableWidget *m_shotTable = nullptr;
    QPushButton *m_pickBtn = nullptr;
    QDoubleSpinBox *m_lineX1 = nullptr, *m_lineY1 = nullptr,
                   *m_lineX2 = nullptr, *m_lineY2 = nullptr;
    QSpinBox *m_lineN = nullptr;
};

} // namespace vsp
