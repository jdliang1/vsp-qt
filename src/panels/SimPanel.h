#pragma once
// SimPanel：VSP 波场正演 —— 参数、线程运行、结果显示
#include <QWidget>
#include <QThread>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QComboBox>
#include <QPushButton>
#include <QProgressBar>
#include <QLabel>
#include <QSlider>
#include "core/Project.h"
#include "core/FdSolver2D.h"

namespace vsp {

class GatherWidget;
class SnapshotWidget;

class SimPanel : public QWidget {
    Q_OBJECT
public:
    explicit SimPanel(Project *proj, QWidget *parent = nullptr);
    ~SimPanel() override;
    void setDisplay(GatherWidget *g, SnapshotWidget *s);

signals:
    void statusMessage(const QString &msg);
    void resultsReady();

private slots:
    void onRun();
    void onCancel();
    void onProgress(int shotIndex, int pct, const QString &msg);
    void onShotDone(vsp::FdResult r);
    void onAllDone();
    void showResult(int idx);

private:
    Project *m_proj;
    GatherWidget *m_gather = nullptr;
    SnapshotWidget *m_snap = nullptr;

    QDoubleSpinBox *m_fdom = nullptr, *m_tmax = nullptr, *m_dt = nullptr;
    QSpinBox *m_sponge = nullptr, *m_frames = nullptr;
    QComboBox *m_shotScope = nullptr;
    QPushButton *m_runBtn = nullptr, *m_cancelBtn = nullptr, *m_exportBtn = nullptr;
    QProgressBar *m_progress = nullptr;
    QLabel *m_status = nullptr;
    QComboBox *m_resultCombo = nullptr;
    QSlider *m_gain = nullptr;

    QThread m_thread;
    FdRunner *m_runner = nullptr;
    bool m_running = false;
    QVector<FdResult> m_results;
};

} // namespace vsp
