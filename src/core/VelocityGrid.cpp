#include "VelocityGrid.h"
#include <algorithm>

namespace vsp {

VelocityVolume sampleVelocityGrid(const Project &proj, int nx, int ny, int nz, double dz) {
    VelocityVolume v;
    v.nx = nx; v.ny = ny; v.nz = nz; v.dz = dz;
    v.dx = proj.extent.xSize / std::max(1, nx - 1);
    v.dy = proj.extent.ySize / std::max(1, ny - 1);
    v.x0 = proj.extent.x0; v.y0 = proj.extent.y0;
    v.data.resize(size_t(nx) * ny * nz);

    const auto &si = proj.interfaces;
    const int snx = si[0].nx, sny = si[0].ny;
    QVector<double> colZ(si.size());

    for (int iy = 0; iy < ny; ++iy) {
        // 界面深度双线性插值（与 Section2D 一致，替代原先的最近邻取样），
        // 保证速度体与正演剖面在同一位置取到相同层位
        double fy = (ny > 1 ? double(iy) / (ny - 1) : 0.0) * (sny - 1);
        int y0i = std::max(0, std::min(sny - 2, int(fy)));
        double ty = std::max(0.0, std::min(1.0, fy - y0i));
        for (int ix = 0; ix < nx; ++ix) {
            double fx = (nx > 1 ? double(ix) / (nx - 1) : 0.0) * (snx - 1);
            int x0i = std::max(0, std::min(snx - 2, int(fx)));
            double tx = std::max(0.0, std::min(1.0, fx - x0i));
            for (int i = 0; i < si.size(); ++i) {
                const auto &d = si[i].depth;
                colZ[i] = d[y0i * snx + x0i] * (1 - tx) * (1 - ty)
                        + d[y0i * snx + x0i + 1] * tx * (1 - ty)
                        + d[(y0i + 1) * snx + x0i] * (1 - tx) * ty
                        + d[(y0i + 1) * snx + x0i + 1] * tx * ty;
            }
            size_t base = (size_t(iy) * nx + ix) * nz;
            for (int iz = 0; iz < nz; ++iz) {
                double z = iz * dz + dz / 2;
                int li = proj.layers.size() - 1;
                for (int i = 0; i < si.size() - 1; ++i)
                    if (z >= colZ[i] && z < colZ[i + 1]) { li = i; break; }
                if (z < colZ[0]) li = 0;
                v.data[base + iz] = proj.layers[li].vp;
            }
        }
    }
    v.vmin = *std::min_element(v.data.begin(), v.data.end());
    v.vmax = *std::max_element(v.data.begin(), v.data.end());
    return v;
}

} // namespace vsp
