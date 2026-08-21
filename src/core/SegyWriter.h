#pragma once
// SegyWriter：SEG-Y rev1 写出（IEEE float32，格式码 5）
#include <QString>
#include <QVector>
#include <QFile>

namespace vsp {

struct GatherTraceInfo {
    int shotId = 0;
    QVector<double> recTvd;    // 检波器垂深 m
    QVector<double> recX, recY;
    QVector<double> offset;    // m
    double shotX = 0, shotY = 0;
};

class SegyWriter {
public:
    /** 速度体：道 = 垂向一列；inline=ix, crossline=iy；采样间隔字段写入 dz（m，见文本头说明） */
    static bool writeVolume(const QString &path,
                            const float *vol, int nx, int ny, int nz,
                            double dx, double dy, double dz,
                            double x0, double y0, QString *err = nullptr);

    /** VSP 道集：nr 道 × nt 样点，行优先；dt 单位秒 */
    static bool writeGather(const QString &path,
                            const float *data, int nr, int nt, double dt,
                            const GatherTraceInfo &info, QString *err = nullptr);

private:
    static QByteArray makeTextualHeader(const QStringList &lines);
    static void writeBinaryHeader(class QFile &f, int ns, int dtMicros);
    static void writeTraceHeader(class QFile &f, int tracl, int fldr, int tracf,
                                 double offset, double sx, double sy,
                                 double rx, double ry, double recElev,
                                 int inlineNo, int crosslineNo,
                                 int ns, int dtMicros);
    static bool writeSamples(class QFile &f, const float *p, int n, QString *err);
};

} // namespace vsp
