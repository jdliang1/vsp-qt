#include "SimPanel.h"
#include "widgets/GatherWidget.h"
#include "widgets/SnapshotWidget.h"
#include "core/Section2D.h"
#include "core/SegyWriter.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QFileDialog>
#include <QMessageBox>
#include <algorithm>

namespace vsp {

SimPanel::SimPanel(Project *proj, QWidget *parent) : QWidget(parent), m_proj(proj) {
    qRegisterMetaType<vsp::FdResult>("vsp::FdResult");
    qRegisterMetaType<vsp::FdJob>("vsp::FdJob");
    qRegisterMetaType<QVector<vsp::FdJob>>("QVector<vsp::FdJob>");

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);

    auto *gb = new QGroupBox(QStringLiteral("正演参数（2D 声波有限差分，炮→井剖面）"));
    auto *f = new QFormLayout(gb);
    m_fdom = new QDoubleSpinBox; m_fdom->setRange(1, 200); m_fdom->setValue(25);
    m_fdom->setSuffix(QStringLiteral(" Hz"));
    m_tmax = new QDoubleSpinBox; m_tmax->setRange(0.1, 20); m_tmax->setValue(2.0);
    m_tmax->setSuffix(QStringLiteral(" s")); m_tmax->setSingleStep(0.5);
    m_dt = new QDoubleSpinBox; m_dt->setRange(0, 100); m_dt->setValue(0);
    m_dt->setSuffix(QStringLiteral(" ms")); m_dt->setSpecialValueText(QStringLiteral("自动"));
    m_sponge = new QSpinBox; m_sponge->setRange(10, 100); m_sponge->setValue(30);
    m_frames = new QSpinBox; m_frames->setRange(0, 100); m_frames->setValue(30);
    m_frames->setSpecialValueText(QStringLiteral("不保存"));
    f->addRow(QStringLiteral("主频"), m_fdom);
    f->addRow(QStringLiteral("记录长度"), m_tmax);
    f->addRow(QStringLiteral("时间采样"), m_dt);
    f->addRow(QStringLiteral("吸收边界层"), m_sponge);
    f->addRow(QStringLiteral("波场快照"), m_frames);
    m_shotScope = new QComboBox;
    f->addRow(QStringLiteral("正演炮点"), m_shotScope);
    root->addWidget(gb);

    auto *hr = new QHBoxLayout;
    m_runBtn = new QPushButton(QStringLiteral("▶ 运行正演"));
    m_cancelBtn = new QPushButton(QStringLiteral("■ 取消"));
    m_cancelBtn->setEnabled(false);
    hr->addWidget(m_runBtn); hr->addWidget(m_cancelBtn);
    root->addLayout(hr);

    m_progress = new QProgressBar;
    m_status = new QLabel(QStringLiteral("就绪"));
    m_status->setWordWrap(true);
    m_status->setStyleSheet("color:#aab0bc");
    root->addWidget(m_progress);
    root->addWidget(m_status);

    auto *gbRes = new QGroupBox(QStringLiteral("结果"));
    auto *fr = new QFormLayout(gbRes);
    m_resultCombo = new QComboBox;
    m_gain = new QSlider(Qt::Horizontal); m_gain->setRange(1, 100); m_gain->setValue(20);
    m_exportBtn = new QPushButton(QStringLiteral("💾 导出当前道集 SEG-Y"));
    m_exportBtn->setEnabled(false);
    fr->addRow(QStringLiteral("道集"), m_resultCombo);
    fr->addRow(QStringLiteral("显示增益"), m_gain);
    fr->addRow(m_exportBtn);
    root->addWidget(gbRes);
    root->addStretch();

    // 线程
    m_runner = new FdRunner;
    m_runner->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_runner, &QObject::deleteLater);
    connect(m_runner, &FdRunner::progress, this, &SimPanel::onProgress);
    connect(m_runner, &FdRunner::shotDone, this, &SimPanel::onShotDone);
    connect(m_runner, &FdRunner::allDone, this, &SimPanel::onAllDone);
    m_thread.start();

    connect(m_runBtn, &QPushButton::clicked, this, &SimPanel::onRun);
    connect(m_cancelBtn, &QPushButton::clicked, this, &SimPanel::onCancel);
    connect(m_resultCombo, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &SimPanel::showResult);
    connect(m_gain, &QSlider::valueChanged, this, [this](int v) {
        if (m_gather) m_gather->setGain(v / 10.0);
    });
    connect(m_proj, &Project::geometryChanged, this, [this] {
        if (m_running) return;
        int cur = m_shotScope->currentData().toInt();
        m_shotScope->blockSignals(true);
        m_shotScope->clear();
        m_shotScope->addItem(QStringLiteral("全部炮点"), -1);
        for (const auto &s : m_proj->shots)
            m_shotScope->addItem(s.name, s.id);
        int idx = m_shotScope->findData(cur);
        m_shotScope->setCurrentIndex(idx >= 0 ? idx : 0);
        m_shotScope->blockSignals(false);
    });
    emit m_proj->geometryChanged();

    connect(m_exportBtn, &QPushButton::clicked, this, [this] {
        int idx = m_resultCombo->currentIndex();
        if (idx < 0 || idx >= m_results.size()) return;
        const FdResult &r = m_results[idx];
        QString path = QFileDialog::getSaveFileName(
            this, QStringLiteral("导出道集 SEG-Y"),
            QStringLiteral("vsp_gather_%1.sgy").arg(r.shotName),
            QStringLiteral("SEG-Y (*.sgy *.segy)"));
        if (path.isEmpty()) return;
        GatherTraceInfo info;
        info.shotId = r.shotId;
        const Shot *sh = nullptr;
        for (const auto &s : m_proj->shots) if (s.id == r.shotId) sh = &s;
        if (sh) { info.shotX = sh->x; info.shotY = sh->y; }
        for (int i = 0; i < r.nr && i < m_proj->geophones.size(); ++i) {
            info.recTvd << r.geoTvd[i];
            info.recX << m_proj->geophones[i].x;
            info.recY << m_proj->geophones[i].y;
            info.offset << r.offsets[i];
        }
        QString err;
        if (SegyWriter::writeGather(path, r.gather.constData(), r.nr, r.nt, r.dt, info, &err))
            emit statusMessage(QStringLiteral("已导出 %1").arg(path));
        else
            QMessageBox::warning(this, QStringLiteral("导出失败"), err);
    });
}

SimPanel::~SimPanel() {
    if (m_runner) m_runner->cancel();
    m_thread.quit();
    m_thread.wait(3000);
}

void SimPanel::setDisplay(GatherWidget *g, SnapshotWidget *s) {
    m_gather = g; m_snap = s;
    if (m_gather) m_gather->setGain(m_gain->value() / 10.0);
}

void SimPanel::onRun() {
    if (m_running) return;
    if (m_proj->shots.isEmpty() || m_proj->geophones.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"),
                                 QStringLiteral("请先设计炮点和检波器排列。"));
        return;
    }
    // 自动网格：满足频散准则 dz <= vmin / (6 * fmax), fmax ≈ 2.5*fdom
    float vmin = 1e9f;
    for (const auto &L : m_proj->layers) vmin = std::min(vmin, L.vp);
    double dz = vmin / (2.5 * m_fdom->value() * 6.0);
    dz = std::max(1.5, std::min(50.0, dz));

    QVector<int> shotIdxs;
    int scope = m_shotScope->currentData().toInt();
    for (int i = 0; i < m_proj->shots.size(); ++i)
        if (scope < 0 || m_proj->shots[i].id == scope) shotIdxs << i;

    QVector<FdJob> jobs;
    for (int si : shotIdxs) {
        const Shot &sh = m_proj->shots[si];
        Section2D sec = extractSection(*m_proj, sh, dz, 400.0);
        // 规模保护
        while (qint64(sec.nx2) * sec.nz > 1200000 && dz < 60) {
            dz *= 1.4;
            sec = extractSection(*m_proj, sh, dz, 400.0);
        }
        if (sec.nx2 < 8) continue;
        FdJob job;
        job.shotIndex = si; job.shotId = sh.id; job.shotName = sh.name;
        job.shotX = sh.x; job.shotY = sh.y;
        job.sec = std::move(sec);
        job.fdom = m_fdom->value();
        job.tmax = m_tmax->value();
        job.dtUser = m_dt->value() / 1000.0;
        job.sponge = m_sponge->value();
        job.maxFrames = m_frames->value();
        jobs.push_back(job);
    }
    if (jobs.isEmpty()) return;

    m_results.clear();
    m_resultCombo->clear();
    m_exportBtn->setEnabled(false);
    if (m_gather) m_gather->clearGather();
    if (m_snap) m_snap->clearAll();

    m_running = true;
    m_runBtn->setEnabled(false);
    m_cancelBtn->setEnabled(true);
    m_progress->setValue(0);
    m_status->setText(QStringLiteral("网格 dz=%1 m，共 %2 炮…").arg(dz, 0, 'f', 1).arg(jobs.size()));

    QMetaObject::invokeMethod(m_runner, "runJobs", Qt::QueuedConnection,
                              Q_ARG(QVector<vsp::FdJob>, jobs));
}

void SimPanel::onCancel() {
    if (m_runner) m_runner->cancel();
    m_status->setText(QStringLiteral("正在取消…"));
}

void SimPanel::onProgress(int, int pct, const QString &msg) {
    m_progress->setValue(pct);
    if (!msg.isEmpty()) m_status->setText(msg);
}

void SimPanel::onShotDone(FdResult r) {
    m_results.push_back(r);
    m_resultCombo->addItem(QStringLiteral("%1  (%2 ms, %3 道)")
                               .arg(r.shotName).arg(r.elapsedMs).arg(r.nr));
    if (m_results.size() == 1) {
        m_resultCombo->setCurrentIndex(0);
        showResult(0);
    }
    emit resultsReady();
}

void SimPanel::onAllDone() {
    m_progress->setValue(100);
    m_running = false;
    m_runBtn->setEnabled(true);
    m_cancelBtn->setEnabled(false);
    m_exportBtn->setEnabled(!m_results.isEmpty());
    m_status->setText(QStringLiteral("完成 %1 炮正演").arg(m_results.size()));
    emit statusMessage(QStringLiteral("正演完成"));
}

void SimPanel::showResult(int idx) {
    if (idx < 0 || idx >= m_results.size()) return;
    const FdResult &r = m_results[idx];
    if (m_gather) m_gather->setGather(r);
    if (m_snap && r.nFrames > 0) m_snap->setSnapshots(r);
}

} // namespace vsp
