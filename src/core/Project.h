#pragma once
// Project：界面式速度模型 + VSP 观测系统的中央数据对象
#include <QObject>
#include <QVector>
#include <QString>
#include <QColor>

namespace vsp {

struct ModelExtent {
    double x0 = 0, y0 = 0, xSize = 4000, ySize = 4000;
};

/** 界面：规则 XY 网格上的深度场（米，向下为正），行优先 iy*nx+ix */
struct InterfaceSurface {
    QString name;
    int nx = 0, ny = 0;
    QVector<float> depth;
    float at(int ix, int iy) const { return depth[iy * nx + ix]; }
};

struct Layer {
    QString name;
    float vp = 2200;   // m/s
    float rho = 2100;  // kg/m3
    QColor color;
};

struct WellPoint { double tvd = 0, x = 0, y = 0; };
struct WellPath {
    double wellheadX = 0, wellheadY = 0;
    QVector<WellPoint> points; // 按 TVD 升序
};
struct Geophone { int id = 0; double tvd = 0, x = 0, y = 0; };
struct Shot     { int id = 0; double x = 0, y = 0; QString name; };

enum class SurfGenKind { Flat = 0, Dip, Dome, Syncline, Wave };
struct SurfGenParams {
    SurfGenKind kind = SurfGenKind::Flat;
    double depth = 1000;       // flat/dip/dome/... 基准深度
    double dipDeg = 0;         // dip 倾角
    double azimuthDeg = 90;    // dip/wave 方位
    double amplitude = 200;    // dome/syncline/wave 幅度
    double cx = 2000, cy = 2000, radius = 1200; // dome/syncline
    double wavelength = 2000;  // wave
};

class Project : public QObject {
    Q_OBJECT
public:
    explicit Project(QObject *parent = nullptr);

    // ---- 模型 ----
    ModelExtent extent;
    QVector<InterfaceSurface> interfaces; // 长度 = layers.size()+1
    QVector<Layer> layers;

    void makeDefault();
    void applyGenerator(int idx, const SurfGenParams &p);
    void brushInterface(int idx, double cx, double cy, double radius, double dz);
    void addLayer();
    void removeLayer(int i);
    void touchModel() { emit modelChanged(); }
    double maxDepth() const;

    // ---- 观测系统 ----
    WellPath well;
    QVector<Geophone> geophones;
    QVector<Shot> shots;
    int nextShotId = 1;

    void rebuildWell(bool deviated, double azimuthDeg, double targetOffset, double kop);
    void rebuildGeophones(double topTvd, double bottomTvd, int count);
    int  addShot(double x, double y);
    void removeShot(int id);
    void clearShots();

    static WellPoint pointOnWell(const WellPath &w, double tvd);

    // ---- 持久化（JSON 工程文件） ----
    bool saveToJson(const QString &path, QString *err = nullptr) const;
    bool loadFromJson(const QString &path, QString *err = nullptr);

signals:
    void modelChanged();
    void geometryChanged();

private:
    void enforceOrdering(double minGap = 5.0);
};

} // namespace vsp
