#include "SegyWriter.h"
#include <QFile>
#include <QtEndian>
#include <cmath>
#include <cstring>

namespace vsp {

/* ASCII -> EBCDIC (CP037) 简化映射 */
static unsigned char asciiToEbcdic(unsigned char c) {
    static const unsigned char t[128] = {
        0x00,0x01,0x02,0x03,0x37,0x2D,0x2E,0x2F,0x16,0x05,0x25,0x0B,0x0C,0x0D,0x0E,0x0F,
        0x10,0x11,0x12,0x13,0x3C,0x3D,0x32,0x26,0x18,0x19,0x3F,0x27,0x1C,0x1D,0x1E,0x1F,
        0x40,0x5A,0x7F,0x7B,0x5B,0x6C,0x50,0x7D,0x4D,0x5D,0x5C,0x4E,0x6B,0x60,0x4B,0x61,
        0xF0,0xF1,0xF2,0xF3,0xF4,0xF5,0xF6,0xF7,0xF8,0xF9,0x7A,0x5E,0x4C,0x7E,0x6E,0x6F,
        0x7C,0xC1,0xC2,0xC3,0xC4,0xC5,0xC6,0xC7,0xC8,0xC9,0xD1,0xD2,0xD3,0xD4,0xD5,0xD6,
        0xD7,0xD8,0xD9,0xE2,0xE3,0xE4,0xE5,0xE6,0xE7,0xE8,0xE9,0xAD,0xE0,0xBD,0x5F,0x6D,
        0x79,0x81,0x82,0x83,0x84,0x85,0x86,0x87,0x88,0x89,0x91,0x92,0x93,0x94,0x95,0x96,
        0x97,0x98,0x99,0xA2,0xA3,0xA4,0xA5,0xA6,0xA7,0xA8,0xA9,0xC0,0x4F,0xD0,0xA1,0x07,
    };
    return c < 128 ? t[c] : 0x40;
}

QByteArray SegyWriter::makeTextualHeader(const QStringList &lines) {
    QByteArray out(3200, '\0');
    for (int i = 0; i < 40; ++i) {
        QString line = QStringLiteral("C%1 %2").arg(i + 1, 2, 10, QChar('0'))
                           .arg(i < lines.size() ? lines[i] : QString());
        line = line.left(80).leftJustified(80, ' ');
        for (int j = 0; j < 80; ++j)
            out[i * 80 + j] = char(asciiToEbcdic(uchar(line[j].toLatin1() ? line[j].toLatin1() : ' ')));
    }
    return out;
}

void SegyWriter::writeBinaryHeader(QFile &f, int ns, int dtMicros) {
    QByteArray h(400, '\0');
    auto put32 = [&](int off, qint32 v) { qToBigEndian(v, reinterpret_cast<uchar*>(h.data() + off)); };
    auto put16 = [&](int off, qint16 v) { qToBigEndian(v, reinterpret_cast<uchar*>(h.data() + off)); };
    put32(0, 1);                    // job id
    put32(4, 1);                    // line number
    // int16 字段钳位到 [1, 32767]，防止大 dz / 长记录在道头溢出为负值
    put16(16, qint16(std::max(1, std::min(32767, dtMicros))));    // sample interval (us)
    put16(20, qint16(std::max(1, std::min(32767, ns))));          // samples per trace
    put16(24, 5);                   // data format: 4-byte IEEE float
    put16(28, 1);                   // trace sorting: as recorded
    put16(54, 1);                   // measurement system: meters
    h[300] = 1; h[301] = 0;         // SEG-Y rev 1.0
    f.write(h);
}

void SegyWriter::writeTraceHeader(QFile &f, int tracl, int fldr, int tracf,
                                  double offset, double sx, double sy,
                                  double rx, double ry, double recElev,
                                  int inlineNo, int crosslineNo,
                                  int ns, int dtMicros) {
    QByteArray h(240, '\0');
    auto put32 = [&](int off, qint32 v) { qToBigEndian(v, reinterpret_cast<uchar*>(h.data() + off)); };
    auto put16 = [&](int off, qint16 v) { qToBigEndian(v, reinterpret_cast<uchar*>(h.data() + off)); };
    put32(0, tracl);            // trace sequence in file
    put32(4, tracl);            // trace sequence in reel
    put32(8, fldr);             // field record / shot
    put32(12, tracf);           // trace within field record
    put32(36, qint32(std::lround(offset)));   // offset m
    put32(40, qint32(std::lround(recElev)));  // group elevation (VSP: -depth)
    put16(68, 1);               // coordinate scalar = x1
    put32(72, qint32(std::lround(sx)));       // source X
    put32(76, qint32(std::lround(sy)));       // source Y
    put32(80, qint32(std::lround(rx)));       // group X
    put32(84, qint32(std::lround(ry)));       // group Y
    put16(114, qint16(std::max(1, std::min(32767, ns))));         // samples
    put16(116, qint16(std::max(1, std::min(32767, dtMicros))));   // interval us
    put32(180, qint32(std::lround(rx)));      // CDP X
    put32(184, qint32(std::lround(ry)));      // CDP Y
    put32(188, inlineNo);                     // inline
    put32(192, crosslineNo);                  // crossline
    f.write(h);
}

bool SegyWriter::writeSamples(QFile &f, const float *p, int n, QString *err) {
    QByteArray buf(n * 4, '\0');
    for (int i = 0; i < n; ++i) {
        quint32 bits;
        std::memcpy(&bits, p + i, 4);
        qToBigEndian(bits, reinterpret_cast<uchar*>(buf.data() + i * 4));
    }
    if (f.write(buf) != buf.size()) {
        if (err) *err = f.errorString();
        return false;
    }
    return true;
}

bool SegyWriter::writeVolume(const QString &path,
                             const float *vol, int nx, int ny, int nz,
                             double dx, double dy, double dz,
                             double x0, double y0, QString *err) {
    if (nz > 32767) { if (err) *err = QStringLiteral("nz 超过 32767"); return false; }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) { if (err) *err = f.errorString(); return false; }

    QStringList txt = {
        QStringLiteral("VSP-STUDIO VELOCITY MODEL (INTERFACE-BASED)"),
        QStringLiteral("DEPTH DOMAIN CUBE: SAMPLE INTERVAL FIELD = dz*1000 (numeric)"),
        QStringLiteral("NX=%1 NY=%2 NZ=%3").arg(nx).arg(ny).arg(nz),
        QStringLiteral("DX=%1m DY=%2m DZ=%3m ORIGIN=(%4,%5)").arg(dx).arg(dy).arg(dz).arg(x0).arg(y0),
        QStringLiteral("DATA FORMAT: 4-BYTE IEEE FLOAT (CODE 5), BIG ENDIAN"),
        QStringLiteral("TRACE HEADER: INLINE@189-192 CROSSLINE@193-196 CDPX@181-184 CDPY@185-188"),
    };
    f.write(makeTextualHeader(txt));
    writeBinaryHeader(f, nz, int(std::lround(dz * 1000)));

    int tracl = 0;
    for (int iy = 0; iy < ny; ++iy) {
        for (int ix = 0; ix < nx; ++ix) {
            ++tracl;
            double x = x0 + ix * dx, y = y0 + iy * dy;
            writeTraceHeader(f, tracl, ix + 1, iy + 1, 0, x, y, x, y, 0,
                             ix + 1, iy + 1, nz, int(std::lround(dz * 1000)));
            const float *col = vol + (size_t(iy) * nx + ix) * nz;
            if (!writeSamples(f, col, nz, err)) return false;
        }
    }
    return true;
}

bool SegyWriter::writeGather(const QString &path,
                             const float *data, int nr, int nt, double dt,
                             const GatherTraceInfo &info, QString *err) {
    if (nt > 32767) { if (err) *err = QStringLiteral("nt 超过 32767"); return false; }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) { if (err) *err = f.errorString(); return false; }

    QStringList txt = {
        QStringLiteral("VSP-STUDIO SYNTHETIC VSP GATHER (ACOUSTIC FD 2D SECTION)"),
        QStringLiteral("SHOT S%1 AT (%2, %3)").arg(info.shotId).arg(info.shotX).arg(info.shotY),
        QStringLiteral("TRACES=%1 NT=%2 DT=%3 us").arg(nr).arg(nt).arg(qint64(std::llround(dt * 1e6))),
        QStringLiteral("RECEIVER DEPTH IN BYTES 41-44 (NEGATIVE ELEVATION, m)"),
        QStringLiteral("DATA FORMAT: 4-BYTE IEEE FLOAT (CODE 5), BIG ENDIAN"),
    };
    f.write(makeTextualHeader(txt));
    int dtMicros = int(std::lround(dt * 1e6));
    writeBinaryHeader(f, nt, dtMicros);

    for (int r = 0; r < nr; ++r) {
        double rx = r < info.recX.size() ? info.recX[r] : 0;
        double ry = r < info.recY.size() ? info.recY[r] : 0;
        double off = r < info.offset.size() ? info.offset[r] : 0;
        double tvd = r < info.recTvd.size() ? info.recTvd[r] : 0;
        writeTraceHeader(f, r + 1, info.shotId, r + 1, off,
                         info.shotX, info.shotY, rx, ry, -tvd,
                         1, r + 1, nt, dtMicros);
        if (!writeSamples(f, data + size_t(r) * nt, nt, err)) return false;
    }
    return true;
}

} // namespace vsp
