#include "FdSolver2D.h"
#include <QElapsedTimer>
#include <cmath>
#include <algorithm>

namespace vsp {

static inline float ricker(double t, double f) {
    double t0 = 1.2 / f;
    double a = M_PI * f * (t - t0);
    double a2 = a * a;
    return float((1.0 - 2.0 * a2) * std::exp(-a2));
}

FdResult solveOneShot(const FdJob &job, std::atomic<bool> *cancel,
                      const std::function<void(int)> &progressCb) {
    QElapsedTimer timer; timer.start();
    FdResult res;
    res.shotIndex = job.shotIndex; res.shotId = job.shotId; res.shotName = job.shotName;

    const int nx = job.sec.nx2, nz = job.sec.nz;
    const double dx = job.sec.dx2, dz = job.sec.dz;
    if (nx < 8 || nz < 8) return res;

    float vmin = 1e9f, vmax = 0;
    for (float v : job.sec.vel) { vmin = std::min(vmin, v); vmax = std::max(vmax, v); }

    // 稳定性：dt <= 0.5 * dx / (sqrt(2) * vmax)（四阶空间留余量）
    double dt = job.dtUser > 0 ? job.dtUser : 0.5 * dx / (std::sqrt(2.0) * double(vmax));
    double cflMax = vmax * dt / dx;
    if (cflMax > 0.6) dt = 0.6 * dx / double(vmax);
    int nt = std::max(2, int(std::ceil(job.tmax / dt)) + 1);

    const int nr = job.sec.geoS.size();
    res.gather.fill(0.f, size_t(nr) * nt);
    res.nr = nr; res.nt = nt; res.dt = dt;
    res.geoTvd = job.sec.geoTvd; res.offsets = job.sec.offsets;
    res.nx2 = nx; res.nz = nz; res.dx2 = dx; res.dz = dz; res.sMin = job.sec.sMin;

    // 快照：帧数严格不超过 maxFrames，且总内存受 256 MB 上限约束
    const size_t N = size_t(nx) * nz;
    int snapEvery = 0, nFrames = 0;
    if (job.maxFrames > 0) {
        const size_t kMaxSnapBytes = size_t(256) << 20;
        int maxByMem = int(std::max<size_t>(1, kMaxSnapBytes / (N * 4)));
        int mf = std::max(2, std::min(job.maxFrames, maxByMem));
        snapEvery = std::max(1, (nt - 1 + mf - 2) / (mf - 1)); // ceil((nt-1)/(mf-1))
        nFrames = (nt - 1) / snapEvery + 1;
        if ((nt - 1) % snapEvery != 0) ++nFrames; // 末帧（it==nt-1）单独计入
        res.snaps.fill(0.f, size_t(nFrames) * N);
    }
    res.snapEvery = snapEvery; res.nFrames = nFrames;

    // 波场缓冲
    QVector<float> pPrev(N, 0.f), pCur(N, 0.f), pNext(N, 0.f);
    QVector<float> v2(N);
    for (size_t i = 0; i < N; ++i) {
        float v = job.sec.vel[i];
        v2[i] = v * v;
    }

    // 海绵吸收边界衰减系数（顶部 iz<2 为自由表面）
    const int nb = std::max(4, job.sponge);
    QVector<float> damp(N, 1.f);
    for (int iz = 0; iz < nz; ++iz) {
        for (int ix = 0; ix < nx; ++ix) {
            int d = std::min({ix, nx - 1 - ix, nz - 1 - iz});
            if (d < nb) {
                double g = 0.015 * (nb - d);
                damp[size_t(iz) * nx + ix] = float(std::exp(-g * g));
            }
        }
    }

    // 炮点位置（地表以下 2 个样点）
    const int srcIx = std::max(2, std::min(nx - 3, int(std::lround((0.0 - job.sec.sMin) / dx))));
    const int srcIz = 2;

    const float c0 = -30.0f / 12.0f, c1 = 16.0f / 12.0f, c2 = -1.0f / 12.0f;
    const float invDx2 = float(1.0 / (dx * dx));
    const float invDz2 = float(1.0 / (dz * dz));
    const float dtf = float(dt);

    int frameIdx = 0;
    int progressMark = -1;

    for (int it = 0; it < nt; ++it) {
        if (cancel && cancel->load()) break;
        double t = it * dt;

        // 时间步进（内部区域）
        #pragma omp parallel for schedule(static)
        for (int iz = 2; iz < nz - 2; ++iz) {
            const size_t row = size_t(iz) * nx;
            for (int ix = 2; ix < nx - 2; ++ix) {
                size_t i = row + ix;
                float lap =
                    (c2 * pCur[i - 2] + c1 * pCur[i - 1] + c0 * pCur[i] +
                     c1 * pCur[i + 1] + c2 * pCur[i + 2]) * invDx2 +
                    (c2 * pCur[i - 2 * nx] + c1 * pCur[i - nx] + c0 * pCur[i] +
                     c1 * pCur[i + nx] + c2 * pCur[i + 2 * nx]) * invDz2;
                pNext[i] = 2.0f * pCur[i] - pPrev[i] + v2[i] * dtf * dtf * lap;
            }
        }
        // 震源注入
        {
            size_t si = size_t(srcIz) * nx + srcIx;
            pNext[si] += v2[si] * dtf * dtf * ricker(t, job.fdom) / float(dx * dz);
        }
        // 自由表面：p=0（iz<2 恒为 0，无需处理）；海绵边界衰减
        #pragma omp parallel for schedule(static)
        for (int iz = 0; iz < nz; ++iz) {
            const size_t row = size_t(iz) * nx;
            for (int ix = 0; ix < nx; ++ix) {
                size_t i = row + ix;
                float d = damp[i];
                if (d < 1.f) { pNext[i] *= d; pCur[i] *= d; }
            }
        }

        // 记录检波器（双线性插值）
        for (int r = 0; r < nr; ++r) {
            double gx = job.sec.geoS[r], gz = job.sec.geoZ[r];
            int x0 = std::max(0, std::min(nx - 2, int(gx)));
            int z0 = std::max(0, std::min(nz - 2, int(gz)));
            double tx = gx - x0, tz = gz - z0;
            size_t i00 = size_t(z0) * nx + x0;
            float val = float(pCur[i00] * (1 - tx) * (1 - tz) + pCur[i00 + 1] * tx * (1 - tz)
                              + pCur[i00 + nx] * (1 - tx) * tz + pCur[i00 + nx + 1] * tx * tz);
            res.gather[size_t(r) * nt + it] = val;
        }

        // 快照
        if (snapEvery > 0 && (it % snapEvery == 0 || it == nt - 1) && frameIdx < nFrames) {
            std::copy(pCur.begin(), pCur.end(),
                      res.snaps.begin() + size_t(frameIdx) * N);
            ++frameIdx;
        }

        std::swap(pPrev, pCur);
        std::swap(pCur, pNext);

        int pct = int(100.0 * (it + 1) / nt);
        if (progressCb && pct / 5 != progressMark) {
            progressMark = pct / 5;
            progressCb(pct);
        }
    }

    res.nFrames = frameIdx;
    if (frameIdx > 0) res.snaps.resize(size_t(frameIdx) * N);
    else res.snaps.clear();
    res.elapsedMs = timer.elapsed();
    return res;
}

void FdRunner::runJobs(QVector<FdJob> jobs) {
    m_cancel.store(false);
    const int n = jobs.size();
    for (int i = 0; i < n; ++i) {
        if (m_cancel.load()) break;
        const FdJob &job = jobs[i];
        // 进度百分比按全部炮点折算为总体进度
        emit progress(job.shotIndex, int(100.0 * i / n),
                      QStringLiteral("炮 %1（%2/%3）：%4×%5 网格").arg(job.shotName)
                          .arg(i + 1).arg(n).arg(job.sec.nx2).arg(job.sec.nz));
        FdResult r = solveOneShot(job, &m_cancel, [this, i, n, idx = job.shotIndex](int pct) {
            emit progress(idx, int((i * 100.0 + pct) / n), QString());
        });
        if (m_cancel.load()) break;
        emit shotDone(std::move(r));
    }
    emit allDone();
}

} // namespace vsp
