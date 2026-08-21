// 独立自测：不依赖 GUI，验证 FD 正演数值、SEG-Y 输出与工程 JSON 回环
#include "core/FdSolver2D.h"
#include "core/SegyWriter.h"
#include "core/Project.h"
#include <QFileInfo>
#include <cstdio>
#include <cmath>

using namespace vsp;

int main() {
    // 构造 2D 双层模型：0~800m 2500 m/s，以下 3500 m/s
    Section2D sec;
    sec.nx2 = 260; sec.nz = 180; sec.dx2 = 10; sec.dz = 10;
    sec.vel.resize(size_t(sec.nz) * sec.nx2);
    for (int iz = 0; iz < sec.nz; ++iz)
        for (int ix = 0; ix < sec.nx2; ++ix)
            sec.vel[size_t(iz) * sec.nx2 + ix] = (iz + 0.5) * 10 < 800 ? 2500.f : 3500.f;
    sec.sMin = -400;
    for (int i = 0; i < 10; ++i) {
        double tvd = 200 + i * 100;
        sec.geoS << (1200.0 - sec.sMin) / 10.0;
        sec.geoZ << tvd / 10.0;
        sec.geoTvd << tvd;
        sec.offsets << 1200.0;
    }

    FdJob job;
    job.shotId = 1; job.shotName = QStringLiteral("S1");
    job.sec = sec;
    job.fdom = 25; job.tmax = 1.2; job.sponge = 25; job.maxFrames = 8;

    FdResult r = solveOneShot(job);
    printf("FD: nt=%d dt=%.4f ms nr=%d frames=%d elapsed=%lld ms\n",
           r.nt, r.dt * 1000, r.nr, r.nFrames, (long long)r.elapsedMs);

    float amax = 0;
    for (float v : r.gather) amax = std::max(amax, std::fabs(v));
    printf("gather max amplitude: %.6g\n", amax);
    if (amax <= 0) { printf("FAIL: zero gather\n"); return 1; }

    // 初至粗检：最近检波器(200m深, 1200m偏移) 直达波 t ≈ sqrt(1200²+200²)/2500 ≈ 0.487s
    int it0 = -1;
    for (int it = 0; it < r.nt; ++it)
        if (std::fabs(r.gather[it]) > amax * 0.05) { it0 = it; break; }
    printf("first break on shallow trace: %.3f s (expected ~0.49 s)\n", it0 * r.dt);
    if (it0 * r.dt < 0.3 || it0 * r.dt > 0.7) { printf("FAIL: first break implausible\n"); return 1; }

    // SEG-Y 道集写出
    GatherTraceInfo info;
    info.shotId = 1; info.shotX = 0; info.shotY = 0;
    for (int i = 0; i < r.nr; ++i) {
        info.recTvd << r.geoTvd[i]; info.recX << 1200.0; info.recY << 0.0;
        info.offset << r.offsets[i];
    }
    QString err;
    bool ok = SegyWriter::writeGather(QStringLiteral("selftest_gather.sgy"),
                                      r.gather.constData(), r.nr, r.nt, r.dt, info, &err);
    qint64 expect = 3600 + qint64(r.nr) * (240 + qint64(r.nt) * 4);
    qint64 actual = QFileInfo(QStringLiteral("selftest_gather.sgy")).size();
    printf("gather segy: ok=%d size=%lld expect=%lld\n", ok, (long long)actual, (long long)expect);
    if (!ok || actual != expect) { printf("FAIL: gather segy (%s)\n", err.toUtf8().data()); return 1; }

    // 速度体写出
    QVector<float> vol(20 * 15 * 30, 2500.f);
    ok = SegyWriter::writeVolume(QStringLiteral("selftest_volume.sgy"), vol.constData(),
                                 20, 15, 30, 25, 25, 10, 0, 0, &err);
    expect = 3600 + qint64(20 * 15) * (240 + 30 * 4);
    actual = QFileInfo(QStringLiteral("selftest_volume.sgy")).size();
    printf("volume segy: ok=%d size=%lld expect=%lld\n", ok, (long long)actual, (long long)expect);
    if (!ok || actual != expect) { printf("FAIL: volume segy (%s)\n", err.toUtf8().data()); return 1; }

    // 工程 JSON 保存/加载回环
    {
        Project p1;
        p1.brushInterface(2, 2000, 2000, 400, 30);
        p1.addShot(1500, 2500);
        QString err;
        bool ok = p1.saveToJson(QStringLiteral("selftest_project.vsp.json"), &err);
        Project p2;
        ok = ok && p2.loadFromJson(QStringLiteral("selftest_project.vsp.json"), &err);
        printf("project json round-trip: ok=%d\n", int(ok));
        if (!ok) { printf("FAIL: project io (%s)\n", err.toUtf8().data()); return 1; }
        if (p2.layers.size() != p1.layers.size() ||
            p2.interfaces.size() != p1.interfaces.size() ||
            p2.shots.size() != p1.shots.size() ||
            p2.geophones.size() != p1.geophones.size()) {
            printf("FAIL: counts mismatch\n"); return 1;
        }
        const auto &a = p1.interfaces[2], &b = p2.interfaces[2];
        float maxd = 0;
        for (int k = 0; k < a.depth.size(); ++k)
            maxd = std::max(maxd, std::fabs(a.depth[k] - b.depth[k]));
        printf("interface depth max diff: %g\n", maxd);
        if (maxd > 1e-3f) { printf("FAIL: depth mismatch\n"); return 1; }
        if (std::fabs(p2.well.wellheadX - p1.well.wellheadX) > 1e-9 ||
            p2.nextShotId != p1.nextShotId) { printf("FAIL: well/nextShotId mismatch\n"); return 1; }
    }

    printf("SELFTEST PASS\n");
    return 0;
}
