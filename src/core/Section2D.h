#pragma once
// Section2D：沿"炮点 → 井口"方位从三维界面模型抽取 2D 速度剖面（供 2D 正演）
#include <QVector>
#include "Project.h"

namespace vsp {

struct Section2D {
    QVector<float> vel;   // nz × nx2，行优先
    int nx2 = 0, nz = 0;
    double dx2 = 0, dz = 0;
    double ox = 0, oy = 0;   // 剖面原点（炮点）
    double ux = 1, uy = 0;   // 剖面单位方向
    double sMin = 0;         // 剖面坐标起点（相对炮点，m）
    QVector<double> geoS;    // 检波器横向样点索引（浮点）
    QVector<double> geoZ;    // 检波器深度样点索引（浮点）
    QVector<double> geoTvd;
    QVector<double> offsets; // 相对炮点的水平距离（带符号）
    double zMax = 0;
};

/** dz 目标采样；margin 为剖面两端外扩距离（m） */
Section2D extractSection(const Project &proj, const Shot &shot,
                         double dz, double margin = 400.0);

} // namespace vsp
