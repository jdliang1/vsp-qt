#include "Section2D.h"
#include <cmath>
#include <algorithm>

namespace vsp {

Section2D extractSection(const Project &proj, const Shot &shot, double dz, double margin) {
    Section2D sec;
    if (proj.interfaces.isEmpty() || proj.layers.isEmpty() || proj.geophones.isEmpty()) return sec;

    double ux = proj.well.wellheadX - shot.x;
    double uy = proj.well.wellheadY - shot.y;
    double len = std::hypot(ux, uy);
    if (len < 1e-6) { ux = 1; uy = 0; } else { ux /= len; uy /= len; }
    sec.ox = shot.x; sec.oy = shot.y; sec.ux = ux; sec.uy = uy;

    auto projS = [&](double x, double y) { return (x - shot.x) * ux + (y - shot.y) * uy; };
    double sMin = 0, sMax = 0;
    for (const auto &g : proj.geophones) {
        double s = projS(g.x, g.y);
        sMin = std::min(sMin, s); sMax = std::max(sMax, s);
    }
    sMin -= margin; sMax += margin;
    sec.sMin = sMin;

    double dx2 = dz; // 各向同性网格
    int nx2 = std::max(16, int(std::ceil((sMax - sMin) / dx2)));
    double zMax = 0;
    for (const auto &g : proj.geophones) zMax = std::max(zMax, g.tvd);
    zMax = zMax * 1.3 + 300;
    int nz = int(std::ceil(zMax / dz));
    sec.nx2 = nx2; sec.nz = nz; sec.dx2 = dx2; sec.dz = dz; sec.zMax = zMax;

    sec.vel.resize(size_t(nz) * nx2);
    const auto &si = proj.interfaces;
    const auto &e = proj.extent;
    const int snx = si[0].nx, sny = si[0].ny;

    for (int ix = 0; ix < nx2; ++ix) {
        double s = sMin + (ix + 0.5) * dx2;
        double x = shot.x + s * ux, y = shot.y + s * uy;
        // 界面深度双线性插值
        double fx = (x - e.x0) / e.xSize * (snx - 1);
        double fy = (y - e.y0) / e.ySize * (sny - 1);
        int x0i = std::max(0, std::min(snx - 2, int(std::floor(fx))));
        int y0i = std::max(0, std::min(sny - 2, int(std::floor(fy))));
        double tx = std::max(0.0, std::min(1.0, fx - x0i));
        double ty = std::max(0.0, std::min(1.0, fy - y0i));
        QVector<double> colZ(si.size());
        for (int i = 0; i < si.size(); ++i) {
            const auto &d = si[i].depth;
            colZ[i] = d[y0i * snx + x0i] * (1 - tx) * (1 - ty)
                    + d[y0i * snx + x0i + 1] * tx * (1 - ty)
                    + d[(y0i + 1) * snx + x0i] * (1 - tx) * ty
                    + d[(y0i + 1) * snx + x0i + 1] * tx * ty;
        }
        for (int iz = 0; iz < nz; ++iz) {
            double z = (iz + 0.5) * dz;
            int li = proj.layers.size() - 1;
            for (int i = 0; i < colZ.size() - 1; ++i)
                if (z >= colZ[i] && z < colZ[i + 1]) { li = i; break; }
            if (z < colZ[0]) li = 0;
            sec.vel[size_t(iz) * nx2 + ix] = proj.layers[li].vp;
        }
    }

    for (const auto &g : proj.geophones) {
        double s = projS(g.x, g.y);
        sec.geoS.push_back((s - sMin) / dx2);
        sec.geoZ.push_back(g.tvd / dz);
        sec.geoTvd.push_back(g.tvd);
        sec.offsets.push_back(s);
    }
    return sec;
}

} // namespace vsp
