#include "Project.h"
#include <cmath>
#include <algorithm>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QSaveFile>

namespace vsp {

static const QColor kLayerColors[] = {
    QColor("#4da3ff"), QColor("#f5a623"), QColor("#3ecf8e"), QColor("#f26d6d"),
    QColor("#a78bfa"), QColor("#f472b6"), QColor("#22d3ee"), QColor("#a3e635"),
    QColor("#fb923c"), QColor("#e879f9"),
};

Project::Project(QObject *parent) : QObject(parent) { makeDefault(); }

static float genDepth(const SurfGenParams &g, double x, double y, const ModelExtent &e) {
    const double cxm = e.x0 + e.xSize / 2, cym = e.y0 + e.ySize / 2;
    switch (g.kind) {
    case SurfGenKind::Flat:
        return float(g.depth);
    case SurfGenKind::Dip: {
        double az = g.azimuthDeg * M_PI / 180.0;
        double t = std::tan(g.dipDeg * M_PI / 180.0);
        return float(g.depth + ((x - cxm) * std::sin(az) + (y - cym) * std::cos(az)) * t);
    }
    case SurfGenKind::Dome:
    case SurfGenKind::Syncline: {
        double dx = x - g.cx, dy = y - g.cy;
        double r = std::sqrt(dx * dx + dy * dy) / std::max(1.0, g.radius);
        double bump = r >= 1.0 ? 0.0 : std::pow(std::cos(r * M_PI / 2), 2.0);
        double sign = g.kind == SurfGenKind::Dome ? -1.0 : 1.0;
        return float(g.depth + sign * g.amplitude * bump);
    }
    case SurfGenKind::Wave: {
        double az = g.azimuthDeg * M_PI / 180.0;
        double s = (x - e.x0) * std::sin(az) + (y - e.y0) * std::cos(az);
        return float(g.depth + g.amplitude * std::sin(2 * M_PI * s / std::max(1.0, g.wavelength)));
    }
    }
    return float(g.depth);
}

void Project::applyGenerator(int idx, const SurfGenParams &p) {
    if (idx < 0 || idx >= interfaces.size()) return;
    InterfaceSurface &s = interfaces[idx];
    for (int iy = 0; iy < s.ny; ++iy) {
        double y = extent.y0 + (s.ny > 1 ? double(iy) / (s.ny - 1) : 0.0) * extent.ySize;
        for (int ix = 0; ix < s.nx; ++ix) {
            double x = extent.x0 + (s.nx > 1 ? double(ix) / (s.nx - 1) : 0.0) * extent.xSize;
            s.depth[iy * s.nx + ix] = genDepth(p, x, y, extent);
        }
    }
    enforceOrdering();
    emit modelChanged();
}

void Project::brushInterface(int idx, double cx, double cy, double radius, double dz) {
    if (idx < 0 || idx >= interfaces.size() || radius <= 0) return;
    InterfaceSurface &s = interfaces[idx];
    double r2 = radius * radius;
    for (int iy = 0; iy < s.ny; ++iy) {
        double y = extent.y0 + (s.ny > 1 ? double(iy) / (s.ny - 1) : 0.0) * extent.ySize;
        double qy = y - cy;
        if (qy * qy > r2 * 4) continue;
        for (int ix = 0; ix < s.nx; ++ix) {
            double x = extent.x0 + (s.nx > 1 ? double(ix) / (s.nx - 1) : 0.0) * extent.xSize;
            double qx = x - cx;
            double d2 = qx * qx + qy * qy;
            if (d2 > r2 * 4) continue;
            s.depth[iy * s.nx + ix] += float(dz * std::exp(-d2 / r2));
        }
    }
    enforceOrdering();
    emit modelChanged();
}

void Project::enforceOrdering(double minGap) {
    for (int i = 1; i < interfaces.size(); ++i) {
        auto &a = interfaces[i - 1], &b = interfaces[i];
        for (int k = 0; k < b.depth.size(); ++k)
            if (b.depth[k] < a.depth[k] + float(minGap)) b.depth[k] = a.depth[k] + float(minGap);
    }
}

void Project::makeDefault() {
    extent = {0, 0, 4000, 4000};
    const int nx = 41, ny = 41;
    interfaces.clear(); layers.clear();
    auto mk = [&](const QString &name) {
        InterfaceSurface s; s.name = name; s.nx = nx; s.ny = ny;
        s.depth.fill(0.f, nx * ny);
        interfaces.push_back(s);
        return interfaces.size() - 1;
    };
    mk(QStringLiteral("地表"));
    mk(QStringLiteral("界面 1"));
    mk(QStringLiteral("界面 2（穹窿）"));
    mk(QStringLiteral("界面 3（起伏）"));

    layers.push_back({QStringLiteral("第一层（低速）"), 2200, 2100, kLayerColors[0]});
    layers.push_back({QStringLiteral("第二层"),        3000, 2300, kLayerColors[1]});
    layers.push_back({QStringLiteral("第三层（高速）"), 3800, 2500, kLayerColors[2]});

    SurfGenParams p;
    p.kind = SurfGenKind::Flat; p.depth = 0;
    applyGenerator(0, p);
    p = SurfGenParams(); p.kind = SurfGenKind::Dip; p.depth = 800; p.dipDeg = 6; p.azimuthDeg = 90;
    applyGenerator(1, p);
    p = SurfGenParams(); p.kind = SurfGenKind::Dome; p.depth = 1800; p.amplitude = 350;
    p.cx = 2000; p.cy = 2000; p.radius = 1600;
    applyGenerator(2, p);
    p = SurfGenParams(); p.kind = SurfGenKind::Wave; p.depth = 3000; p.amplitude = 150;
    p.wavelength = 2600; p.azimuthDeg = 30;
    applyGenerator(3, p);

    rebuildWell(false, 90, 600, 300);
    rebuildGeophones(1200, 2800, 34);
    shots.clear(); nextShotId = 1;
    addShot(800, 2000);
    emit modelChanged();
}

double Project::maxDepth() const {
    double m = 500;
    if (!interfaces.isEmpty())
        for (float d : interfaces.last().depth) m = std::max(m, double(d));
    return m;
}

void Project::addLayer() {
    if (interfaces.isEmpty()) return;
    InterfaceSurface s = interfaces.last();
    s.name = QStringLiteral("界面 %1").arg(interfaces.size());
    for (int k = 0; k < s.depth.size(); ++k)
        s.depth[k] = interfaces.last().depth[k] + 500.0f;
    interfaces.push_back(s);
    int n = layers.size();
    layers.push_back({QStringLiteral("第 %1 层").arg(n + 1),
                      layers.last().vp + 400, layers.last().rho + 100,
                      kLayerColors[n % 10]});
    emit modelChanged();
}

void Project::removeLayer(int i) {
    if (layers.size() <= 1 || i < 0 || i >= layers.size()) return;
    layers.remove(i);
    interfaces.remove(i + 1); // 删除该层底界面
    emit modelChanged();
}

/* ---------------- 井轨迹 / 检波器 / 炮点 ---------------- */

void Project::rebuildWell(bool deviated, double azimuthDeg, double targetOffset, double kop) {
    double maxTvd = maxDepth() + 200;
    well.points.clear();
    const int n = 100;
    double az = azimuthDeg * M_PI / 180.0;
    for (int i = 0; i <= n; ++i) {
        double tvd = double(i) / n * maxTvd;
        double off = 0;
        if (deviated && tvd > kop) {
            double t = std::min(1.0, (tvd - kop) / std::max(1.0, maxTvd - kop));
            off = targetOffset * (t * t * (3 - 2 * t)); // smoothstep 造斜
        }
        well.points.push_back({tvd,
                               well.wellheadX + off * std::sin(az),
                               well.wellheadY + off * std::cos(az)});
    }
    // 井口变化时刷新检波器坐标
    for (auto &g : geophones) {
        WellPoint p = pointOnWell(well, g.tvd);
        g.x = p.x; g.y = p.y;
    }
    emit geometryChanged();
}

WellPoint Project::pointOnWell(const WellPath &w, double tvd) {
    if (w.points.isEmpty()) return {tvd, w.wellheadX, w.wellheadY};
    const auto &p = w.points;
    if (tvd <= p.first().tvd) return p.first();
    if (tvd >= p.last().tvd) return p.last();
    for (int i = 1; i < p.size(); ++i) {
        if (tvd <= p[i].tvd) {
            double t = (tvd - p[i - 1].tvd) / (p[i].tvd - p[i - 1].tvd);
            return {tvd, p[i - 1].x + t * (p[i].x - p[i - 1].x),
                         p[i - 1].y + t * (p[i].y - p[i - 1].y)};
        }
    }
    return p.last();
}

void Project::rebuildGeophones(double topTvd, double bottomTvd, int count) {
    geophones.clear();
    count = std::max(1, count);
    for (int i = 0; i < count; ++i) {
        double tvd = count > 1 ? topTvd + double(i) / (count - 1) * (bottomTvd - topTvd) : topTvd;
        WellPoint p = pointOnWell(well, tvd);
        geophones.push_back({i + 1, tvd, p.x, p.y});
    }
    emit geometryChanged();
}

int Project::addShot(double x, double y) {
    int id = nextShotId++;
    shots.push_back({id, x, y, QStringLiteral("S%1").arg(id)});
    emit geometryChanged();
    return id;
}

void Project::removeShot(int id) {
    for (int i = 0; i < shots.size(); ++i)
        if (shots[i].id == id) { shots.remove(i); break; }
    emit geometryChanged();
}

void Project::clearShots() {
    shots.clear();
    emit geometryChanged();
}

/* ---------------- 持久化（JSON 工程文件） ---------------- */

bool Project::saveToJson(const QString &path, QString *err) const {
    QJsonObject root;
    root[QStringLiteral("app")] = QStringLiteral("vsp-studio");
    root[QStringLiteral("version")] = 1;

    QJsonObject je;
    je[QStringLiteral("x0")] = extent.x0; je[QStringLiteral("y0")] = extent.y0;
    je[QStringLiteral("xSize")] = extent.xSize; je[QStringLiteral("ySize")] = extent.ySize;
    root[QStringLiteral("extent")] = je;

    QJsonArray ifs;
    for (const auto &s : interfaces) {
        QJsonObject jo;
        jo[QStringLiteral("name")] = s.name;
        jo[QStringLiteral("nx")] = s.nx; jo[QStringLiteral("ny")] = s.ny;
        QJsonArray d;
        for (float v : s.depth) d.append(double(v));
        jo[QStringLiteral("depth")] = d;
        ifs.append(jo);
    }
    root[QStringLiteral("interfaces")] = ifs;

    QJsonArray lys;
    for (const auto &L : layers) {
        QJsonObject jo;
        jo[QStringLiteral("name")] = L.name;
        jo[QStringLiteral("vp")] = L.vp; jo[QStringLiteral("rho")] = L.rho;
        jo[QStringLiteral("color")] = L.color.name();
        lys.append(jo);
    }
    root[QStringLiteral("layers")] = lys;

    QJsonObject jw;
    jw[QStringLiteral("wellheadX")] = well.wellheadX;
    jw[QStringLiteral("wellheadY")] = well.wellheadY;
    QJsonArray pts;
    for (const auto &p : well.points) {
        QJsonObject jp;
        jp[QStringLiteral("tvd")] = p.tvd; jp[QStringLiteral("x")] = p.x; jp[QStringLiteral("y")] = p.y;
        pts.append(jp);
    }
    jw[QStringLiteral("points")] = pts;
    root[QStringLiteral("well")] = jw;

    QJsonArray gs;
    for (const auto &g : geophones) {
        QJsonObject jg;
        jg[QStringLiteral("id")] = g.id; jg[QStringLiteral("tvd")] = g.tvd;
        jg[QStringLiteral("x")] = g.x; jg[QStringLiteral("y")] = g.y;
        gs.append(jg);
    }
    root[QStringLiteral("geophones")] = gs;

    QJsonArray ss;
    for (const auto &s : shots) {
        QJsonObject js;
        js[QStringLiteral("id")] = s.id; js[QStringLiteral("x")] = s.x;
        js[QStringLiteral("y")] = s.y; js[QStringLiteral("name")] = s.name;
        ss.append(js);
    }
    root[QStringLiteral("shots")] = ss;
    root[QStringLiteral("nextShotId")] = nextShotId;

    QSaveFile f(path); // 写临时文件再原子替换，避免中断产生半个工程文件
    if (!f.open(QIODevice::WriteOnly)) { if (err) *err = f.errorString(); return false; }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!f.commit()) { if (err) *err = f.errorString(); return false; }
    return true;
}

bool Project::loadFromJson(const QString &path, QString *err) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) { if (err) *err = f.errorString(); return false; }
    QJsonParseError pe;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (err) *err = QStringLiteral("JSON 解析失败：%1").arg(pe.errorString());
        return false;
    }
    const QJsonObject root = doc.object();

    // 先解析到局部变量，全部校验通过后再提交；失败时当前工程保持不变
    ModelExtent e;
    const QJsonObject je = root[QStringLiteral("extent")].toObject();
    e.x0 = je[QStringLiteral("x0")].toDouble();
    e.y0 = je[QStringLiteral("y0")].toDouble();
    e.xSize = je[QStringLiteral("xSize")].toDouble(4000);
    e.ySize = je[QStringLiteral("ySize")].toDouble(4000);

    QVector<InterfaceSurface> ifs;
    for (const auto &v : root[QStringLiteral("interfaces")].toArray()) {
        const QJsonObject jo = v.toObject();
        InterfaceSurface s;
        s.name = jo[QStringLiteral("name")].toString();
        s.nx = jo[QStringLiteral("nx")].toInt();
        s.ny = jo[QStringLiteral("ny")].toInt();
        for (const auto &dv : jo[QStringLiteral("depth")].toArray())
            s.depth.push_back(float(dv.toDouble()));
        if (s.nx < 2 || s.ny < 2 || s.depth.size() != s.nx * s.ny) {
            if (err) *err = QStringLiteral("界面「%1」深度数组大小与 nx×ny 不符").arg(s.name);
            return false;
        }
        ifs.push_back(s);
    }

    QVector<Layer> lys;
    for (const auto &v : root[QStringLiteral("layers")].toArray()) {
        const QJsonObject jo = v.toObject();
        Layer L;
        L.name = jo[QStringLiteral("name")].toString();
        L.vp = float(jo[QStringLiteral("vp")].toDouble(2200));
        L.rho = float(jo[QStringLiteral("rho")].toDouble(2100));
        L.color = QColor(jo[QStringLiteral("color")].toString(QStringLiteral("#4da3ff")));
        lys.push_back(L);
    }
    if (lys.isEmpty() || ifs.size() != lys.size() + 1) {
        if (err) *err = QStringLiteral("界面数必须等于地层数 + 1（%1 个界面 / %2 层）")
                            .arg(ifs.size()).arg(lys.size());
        return false;
    }

    // 校验通过，提交
    extent = e; interfaces = ifs; layers = lys;

    const QJsonObject jw = root[QStringLiteral("well")].toObject();
    well.wellheadX = jw[QStringLiteral("wellheadX")].toDouble();
    well.wellheadY = jw[QStringLiteral("wellheadY")].toDouble();
    well.points.clear();
    for (const auto &v : jw[QStringLiteral("points")].toArray()) {
        const QJsonObject jp = v.toObject();
        well.points.push_back({jp[QStringLiteral("tvd")].toDouble(),
                               jp[QStringLiteral("x")].toDouble(),
                               jp[QStringLiteral("y")].toDouble()});
    }
    if (well.points.isEmpty()) rebuildWell(false, 90, 0, 0); // 兜底：直井

    geophones.clear();
    for (const auto &v : root[QStringLiteral("geophones")].toArray()) {
        const QJsonObject jg = v.toObject();
        geophones.push_back({jg[QStringLiteral("id")].toInt(),
                             jg[QStringLiteral("tvd")].toDouble(),
                             jg[QStringLiteral("x")].toDouble(),
                             jg[QStringLiteral("y")].toDouble()});
    }

    shots.clear();
    for (const auto &v : root[QStringLiteral("shots")].toArray()) {
        const QJsonObject js = v.toObject();
        shots.push_back({js[QStringLiteral("id")].toInt(),
                         js[QStringLiteral("x")].toDouble(),
                         js[QStringLiteral("y")].toDouble(),
                         js[QStringLiteral("name")].toString()});
    }
    nextShotId = root[QStringLiteral("nextShotId")].toInt(1);
    for (const auto &s : shots) nextShotId = std::max(nextShotId, s.id + 1);

    emit modelChanged();
    emit geometryChanged();
    return true;
}

} // namespace vsp
