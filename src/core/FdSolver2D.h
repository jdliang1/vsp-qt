#pragma once
// FdSolver2D：2D 常密度声波方程有限差分正演
//  - 时间二阶 / 空间四阶显式格式
//  - 顶部自由表面，其余三边海绵吸收边界
//  - Ricker 子波，炮点位于地表
#include <QObject>
#include <QVector>
#include <QString>
#include <atomic>
#include <functional>
#include "Section2D.h"

namespace vsp {

struct FdJob {
    int shotIndex = 0;
    int shotId = 0;
    QString shotName;
    double shotX = 0, shotY = 0;
    Section2D sec;      // 已抽取的 2D 速度剖面
    double fdom = 25;   // 主频 Hz
    double tmax = 2.0;  // 记录长度 s
    double dtUser = 0;  // <=0 自动
    int sponge = 30;    // 海绵边界层数
    int maxFrames = 40; // 波场快照上限（0 = 不保存）
};

struct FdResult {
    int shotIndex = 0;
    int shotId = 0;
    QString shotName;
    QVector<float> gather; // nr × nt 行优先
    int nr = 0, nt = 0;
    double dt = 0;
    QVector<double> geoTvd;
    QVector<double> offsets;
    // 波场快照
    QVector<float> snaps;  // nFrames × nz × nx2
    int nFrames = 0, snapEvery = 0;
    int nx2 = 0, nz = 0;
    double dx2 = 0, dz = 0, sMin = 0;
    qint64 elapsedMs = 0;
};

class FdRunner : public QObject {
    Q_OBJECT
public:
    explicit FdRunner(QObject *parent = nullptr) : QObject(parent) {}
    void cancel() { m_cancel.store(true); }

public slots:
    void runJobs(QVector<FdJob> jobs);

signals:
    void progress(int shotIndex, int percent, const QString &msg);
    void shotDone(vsp::FdResult result);
    void allDone();

private:
    std::atomic<bool> m_cancel{false};
};

/** 单炮正演（可被独立调用；cancel 可为空） */
FdResult solveOneShot(const FdJob &job, std::atomic<bool> *cancel = nullptr,
                      const std::function<void(int)> &progressCb = {});

} // namespace vsp

Q_DECLARE_METATYPE(vsp::FdResult)
Q_DECLARE_METATYPE(vsp::FdJob)
Q_DECLARE_METATYPE(QVector<vsp::FdJob>)
