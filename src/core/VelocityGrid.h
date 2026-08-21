#pragma once
// VelocityGrid：把界面式模型采样为规则三维速度体
#include <QVector>
#include "Project.h"

namespace vsp {

struct VelocityVolume {
    int nx = 0, ny = 0, nz = 0;
    double dx = 0, dy = 0, dz = 0;   // m
    double x0 = 0, y0 = 0;           // 原点
    QVector<float> data;             // (iy*nx+ix)*nz+iz
    float vmin = 0, vmax = 0;
};

/** 网格化：dx/dy 由模型范围与 nx/ny 决定，dz 显式给定 */
VelocityVolume sampleVelocityGrid(const Project &proj, int nx, int ny, int nz, double dz);

} // namespace vsp
