#pragma once
// ModelPanel：地层参数表 + 界面生成器 + 笔刷参数
#include <QWidget>
#include <QTableWidget>
#include <QComboBox>
#include <QStackedWidget>
#include <QDoubleSpinBox>
#include <QSlider>
#include "core/Project.h"

namespace vsp {

class ModelPanel : public QWidget {
    Q_OBJECT
public:
    explicit ModelPanel(Project *proj, QWidget *parent = nullptr);
    void refresh();

signals:
    void interfaceSelected(int idx);
    void brushParamsChanged(double radius, double strength);
    void statusMessage(const QString &msg);

private:
    Project *m_proj;
    QTableWidget *m_table = nullptr;
    QComboBox *m_ifCombo = nullptr;
    QComboBox *m_genKind = nullptr;
    QStackedWidget *m_genParams = nullptr;
    bool m_updating = false;

    // 生成器参数控件
    QDoubleSpinBox *m_flatDepth = nullptr;
    QDoubleSpinBox *m_dipDepth = nullptr, *m_dipDeg = nullptr, *m_dipAz = nullptr;
    QDoubleSpinBox *m_domeDepth = nullptr, *m_domeAmp = nullptr, *m_domeCx = nullptr,
                   *m_domeCy = nullptr, *m_domeR = nullptr;
    QDoubleSpinBox *m_synDepth = nullptr, *m_synAmp = nullptr, *m_synCx = nullptr,
                   *m_synCy = nullptr, *m_synR = nullptr;
    QDoubleSpinBox *m_waveDepth = nullptr, *m_waveAmp = nullptr, *m_waveLen = nullptr, *m_waveAz = nullptr;

    void buildUi();
    void refreshLayerTable();
    void refreshInterfaceCombo();
    SurfGenParams collectParams() const;
};

} // namespace vsp
