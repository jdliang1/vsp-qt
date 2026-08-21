#include "Viewport3D.h"
#include <QMouseEvent>
#include <QWheelEvent>
#include <cmath>

namespace vsp {

static const char *kVert = R"(#version 330 core
layout(location=0) in vec3 pos;
layout(location=1) in vec3 nrm;
uniform mat4 mvp;
out vec3 vN;
void main() {
    vN = nrm;
    gl_Position = mvp * vec4(pos, 1.0);
})";

static const char *kFrag = R"(#version 330 core
in vec3 vN;
uniform vec3 color;
uniform float alpha;
uniform float unlit;
uniform vec3 lightDir;
out vec4 frag;
void main() {
    vec3 n = normalize(vN);
    float d = abs(dot(n, normalize(lightDir)));
    float l = unlit > 0.5 ? 1.0 : 0.38 + 0.62 * d;
    frag = vec4(color * l, alpha);
})";

/* ---------------- 网格生成工具 ---------------- */

static void appendSphere(QVector<float> &v, QVector<GLuint> &idx,
                         const QVector3D &c, float r, int lat = 6, int lon = 8) {
    GLuint base = GLuint(v.size() / 6);
    for (int i = 0; i <= lat; ++i) {
        double th = M_PI * i / lat;
        for (int j = 0; j <= lon; ++j) {
            double ph = 2 * M_PI * j / lon;
            QVector3D n(float(std::sin(th) * std::cos(ph)),
                        float(std::sin(th) * std::sin(ph)),
                        float(std::cos(th)));
            v << c.x() + n.x() * r << c.y() + n.y() * r << c.z() + n.z() * r
              << n.x() << n.y() << n.z();
        }
    }
    for (int i = 0; i < lat; ++i)
        for (int j = 0; j < lon; ++j) {
            GLuint a = base + i * (lon + 1) + j, b = a + lon + 1;
            idx << a << b << a + 1 << b << b + 1 << a + 1;
        }
}

static void appendCone(QVector<float> &v, QVector<GLuint> &idx,
                       const QVector3D &base, float r, float h, int seg = 12) {
    GLuint b0 = GLuint(v.size() / 6);
    QVector3D apex = base + QVector3D(0, 0, h);
    for (int j = 0; j <= seg; ++j) {
        double ph = 2 * M_PI * j / seg;
        QVector3D edge(float(std::cos(ph)), float(std::sin(ph)), 0);
        QVector3D n = (edge + QVector3D(0, 0, r / h)).normalized();
        v << base.x() + edge.x() * r << base.y() + edge.y() * r << base.z()
          << n.x() << n.y() << n.z();
        v << apex.x() << apex.y() << apex.z() << n.x() << n.y() << n.z();
    }
    for (int j = 0; j < seg; ++j) {
        GLuint a = b0 + j * 2;
        idx << a << a + 1 << a + 2;
    }
}

/* ---------------- Viewport3D ---------------- */

Viewport3D::Viewport3D(Project *proj, QWidget *parent)
    : QOpenGLWidget(parent), m_proj(proj) {
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    connect(m_proj, &Project::modelChanged, this, [this] { m_dirtyModel = true; m_dirtyGeom = true; update(); });
    connect(m_proj, &Project::geometryChanged, this, [this] { m_dirtyGeom = true; update(); });
}

Viewport3D::~Viewport3D() {
    makeCurrent();
    for (auto &m : m_surfaces) destroyMesh(m);
    destroyMesh(m_well); destroyMesh(m_geos); destroyMesh(m_shots);
    destroyMesh(m_gridLines); destroyMesh(m_boxLines);
    delete m_prog;
    doneCurrent();
}

void Viewport3D::initializeGL() {
    initializeOpenGLFunctions();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);
    m_prog = new QOpenGLShaderProgram;
    m_prog->addShaderFromSourceCode(QOpenGLShader::Vertex, kVert);
    m_prog->addShaderFromSourceCode(QOpenGLShader::Fragment, kFrag);
    m_prog->link();
}

void Viewport3D::resizeGL(int, int) {}

QMatrix4x4 Viewport3D::viewMatrix() const {
    double az = m_az * M_PI / 180, el = m_el * M_PI / 180;
    QVector3D eye = m_target + QVector3D(float(m_dist * std::cos(el) * std::cos(az)),
                                         float(m_dist * std::cos(el) * std::sin(az)),
                                         float(m_dist * std::sin(el)));
    QMatrix4x4 v;
    v.lookAt(eye, m_target, QVector3D(0, 0, 1));
    return v;
}

QMatrix4x4 Viewport3D::projMatrix() const {
    QMatrix4x4 p;
    double aspect = height() > 0 ? double(width()) / height() : 1.0;
    p.perspective(40.0, aspect, std::max(1.0, m_dist / 200.0), m_dist * 10.0);
    return p;
}

Viewport3D::Mesh Viewport3D::createMesh(const QVector<float> &verts, const QVector<GLuint> &idx,
                                        GLenum mode, const QColor &color, float alpha, bool unlit) {
    Mesh m;
    m.mode = mode; m.color = color; m.alpha = alpha; m.unlit = unlit;
    m.idxCount = idx.size();
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(1, &m.vbo);
    glGenBuffers(1, &m.ebo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.constData(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * sizeof(GLuint), idx.constData(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                          reinterpret_cast<void *>(3 * sizeof(float)));
    glBindVertexArray(0);
    return m;
}

void Viewport3D::destroyMesh(Mesh &m) {
    if (m.vao) { glDeleteVertexArrays(1, &m.vao); glDeleteBuffers(1, &m.vbo); glDeleteBuffers(1, &m.ebo); }
    m = Mesh();
}

void Viewport3D::drawMesh(const Mesh &m) {
    if (!m.vao || m.idxCount == 0) return;
    m_prog->setUniformValue("color", QVector3D(float(m.color.redF()), float(m.color.greenF()), float(m.color.blueF())));
    m_prog->setUniformValue("alpha", m.alpha);
    m_prog->setUniformValue("unlit", m.unlit ? 1.0f : 0.0f);
    glBindVertexArray(m.vao);
    glDrawElements(m.mode, m.idxCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

/* ---------------- 模型网格重建 ---------------- */

void Viewport3D::rebuildModelMeshes() {
    for (auto &m : m_surfaces) destroyMesh(m);
    m_surfaces.clear();
    destroyMesh(m_gridLines); destroyMesh(m_boxLines);

    const auto &e = m_proj->extent;
    const int nSurf = m_proj->interfaces.size();
    for (int si = 0; si < nSurf; ++si) {
        const auto &s = m_proj->interfaces[si];
        QVector<float> v;
        QVector<GLuint> idx;
        v.reserve(s.nx * s.ny * 6);
        // 顶点 + 法线
        for (int iy = 0; iy < s.ny; ++iy) {
            double y = e.y0 + (s.ny > 1 ? double(iy) / (s.ny - 1) : 0.0) * e.ySize;
            for (int ix = 0; ix < s.nx; ++ix) {
                double x = e.x0 + (s.nx > 1 ? double(ix) / (s.nx - 1) : 0.0) * e.xSize;
                double d = s.at(ix, iy);
                // 法线 = (dd/dx, dd/dy, 1) 归一化（world z = -depth）
                int x1 = std::max(0, ix - 1), x2 = std::min(s.nx - 1, ix + 1);
                int y1 = std::max(0, iy - 1), y2 = std::min(s.ny - 1, iy + 1);
                double ddx = double(s.at(x2, iy) - s.at(x1, iy)) / ((x2 - x1) * e.xSize / std::max(1, s.nx - 1));
                double ddy = double(s.at(ix, y2) - s.at(ix, y1)) / ((y2 - y1) * e.ySize / std::max(1, s.ny - 1));
                QVector3D n = QVector3D(float(ddx), float(ddy), 1.f).normalized();
                v << float(x) << float(y) << float(-d) << n.x() << n.y() << n.z();
            }
        }
        for (int iy = 0; iy < s.ny - 1; ++iy)
            for (int ix = 0; ix < s.nx - 1; ++ix) {
                GLuint a = iy * s.nx + ix, b = a + s.nx;
                idx << a << b << a + 1 << a + 1 << b << b + 1;
            }
        QColor c = si > 0 && si - 1 < m_proj->layers.size()
                       ? m_proj->layers[si - 1].color : QColor(120, 120, 120);
        float alpha = si == 0 ? 0.18f : 0.92f; // 地表半透明
        m_surfaces.push_back(createMesh(v, idx, GL_TRIANGLES, c, alpha, false));
    }

    // 地面网格线
    {
        QVector<float> v; QVector<GLuint> idx;
        const double step = 500, margin = 500;
        double x0 = e.x0 - margin, x1 = e.x0 + e.xSize + margin;
        double y0 = e.y0 - margin, y1 = e.y0 + e.ySize + margin;
        auto addLine = [&](QVector3D a, QVector3D b) {
            GLuint base = GLuint(v.size() / 6);
            v << a.x() << a.y() << a.z() << 0.f << 0.f << 1.f
              << b.x() << b.y() << b.z() << 0.f << 0.f << 1.f;
            idx << base << base + 1;
        };
        for (double x = x0; x <= x1 + 1; x += step)
            addLine({float(x), float(y0), 0}, {float(x), float(y1), 0});
        for (double y = y0; y <= y1 + 1; y += step)
            addLine({float(x0), float(y), 0}, {float(x1), float(y), 0});
        m_gridLines = createMesh(v, idx, GL_LINES, QColor(90, 100, 115), 0.5f, true);
    }
    // 模型边界盒
    {
        QVector<float> v; QVector<GLuint> idx;
        double zd = -m_proj->maxDepth() * 1.05;
        QVector3D c[8] = {
            {float(e.x0), float(e.y0), 0}, {float(e.x0 + e.xSize), float(e.y0), 0},
            {float(e.x0 + e.xSize), float(e.y0 + e.ySize), 0}, {float(e.x0), float(e.y0 + e.ySize), 0},
            {float(e.x0), float(e.y0), float(zd)}, {float(e.x0 + e.xSize), float(e.y0), float(zd)},
            {float(e.x0 + e.xSize), float(e.y0 + e.ySize), float(zd)}, {float(e.x0), float(e.y0 + e.ySize), float(zd)},
        };
        const int edges[12][2] = {{0,1},{1,2},{2,3},{3,0},{4,5},{5,6},{6,7},{7,4},
                                  {0,4},{1,5},{2,6},{3,7}};
        for (auto &ed : edges) {
            GLuint base = GLuint(v.size() / 6);
            for (int k : ed)
                v << c[k].x() << c[k].y() << c[k].z() << 0.f << 0.f << 1.f;
            idx << base << base + 1;
        }
        m_boxLines = createMesh(v, idx, GL_LINES, QColor(150, 160, 175), 0.6f, true);
    }
    m_dirtyModel = false;
}

/* ---------------- 观测系统网格重建 ---------------- */

void Viewport3D::rebuildGeometryMeshes() {
    destroyMesh(m_well); destroyMesh(m_geos); destroyMesh(m_shots);

    // 井轨迹：沿测线的细圆柱链
    {
        QVector<float> v; QVector<GLuint> idx;
        const auto &pts = m_proj->well.points;
        const float r = 14.f;
        const int seg = 8;
        for (int i = 0; i + 1 < pts.size(); ++i) {
            QVector3D a(float(pts[i].x), float(pts[i].y), float(-pts[i].tvd));
            QVector3D b(float(pts[i + 1].x), float(pts[i + 1].y), float(-pts[i + 1].tvd));
            GLuint base = GLuint(v.size() / 6);
            for (int j = 0; j <= seg; ++j) {
                double ph = 2 * M_PI * j / seg;
                QVector3D n(float(std::cos(ph)), float(std::sin(ph)), 0);
                v << a.x() + n.x() * r << a.y() + n.y() * r << a.z() << n.x() << n.y() << n.z();
                v << b.x() + n.x() * r << b.y() + n.y() * r << b.z() << n.x() << n.y() << n.z();
            }
            for (int j = 0; j < seg; ++j) {
                GLuint p0 = base + j * 2;
                idx << p0 << p0 + 1 << p0 + 2 << p0 + 1 << p0 + 3 << p0 + 2;
            }
        }
        if (!idx.isEmpty())
            m_well = createMesh(v, idx, GL_TRIANGLES, QColor(30, 32, 36), 1.f, false);
    }
    // 检波器：黄色小球
    {
        QVector<float> v; QVector<GLuint> idx;
        for (const auto &g : m_proj->geophones)
            appendSphere(v, idx, {float(g.x), float(g.y), float(-g.tvd)}, 26.f);
        if (!idx.isEmpty())
            m_geos = createMesh(v, idx, GL_TRIANGLES, QColor(255, 214, 64), 1.f, false);
    }
    // 炮点：红色锥 + 球
    {
        QVector<float> v; QVector<GLuint> idx;
        for (const auto &s : m_proj->shots) {
            QVector3D base(float(s.x), float(s.y), 0);
            appendCone(v, idx, base, 70.f, 200.f);
            appendSphere(v, idx, base + QVector3D(0, 0, 240.f), 45.f);
        }
        if (!idx.isEmpty())
            m_shots = createMesh(v, idx, GL_TRIANGLES, QColor(235, 64, 52), 1.f, false);
    }
    m_dirtyGeom = false;
}

/* ---------------- 绘制 ---------------- */

void Viewport3D::paintGL() {
    if (m_dirtyModel) rebuildModelMeshes();
    if (m_dirtyGeom) rebuildGeometryMeshes();

    glClearColor(0.06f, 0.08f, 0.11f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    m_prog->bind();
    QMatrix4x4 mvp = projMatrix() * viewMatrix();
    m_prog->setUniformValue("mvp", mvp);
    m_prog->setUniformValue("lightDir", QVector3D(0.4f, -0.5f, 0.75f));

    glDisable(GL_BLEND);
    drawMesh(m_gridLines);
    drawMesh(m_boxLines);
    drawMesh(m_well);
    drawMesh(m_geos);
    drawMesh(m_shots);

    if (m_wireframe) glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    // 先绘制不透明界面（正常写深度）
    for (const auto &m : m_surfaces)
        if (m.alpha >= 1.f) drawMesh(m);
    // 半透明界面（如地表）最后绘制并关闭深度写入，避免错误遮挡下方界面
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    for (const auto &m : m_surfaces)
        if (m.alpha < 1.f) drawMesh(m);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    m_prog->release();
}

/* ---------------- 交互 ---------------- */

void Viewport3D::setPickShots(bool on) {
    m_pickShots = on;
    setCursor(on ? Qt::CrossCursor : Qt::ArrowCursor);
}

bool Viewport3D::rayToGround(const QPoint &px, double &x, double &y) const {
    QMatrix4x4 inv = (projMatrix() * viewMatrix()).inverted();
    float nx = 2.f * px.x() / float(width()) - 1.f;
    float ny = 1.f - 2.f * px.y() / float(height());
    QVector3D p0 = inv.map(QVector3D(nx, ny, -1.f));
    QVector3D p1 = inv.map(QVector3D(nx, ny, 1.f));
    QVector3D d = p1 - p0;
    if (std::abs(d.z()) < 1e-6f) return false;
    float t = -p0.z() / d.z();
    if (t < 0) return false;
    x = p0.x() + d.x() * t;
    y = p0.y() + d.y() * t;
    return true;
}

void Viewport3D::mousePressEvent(QMouseEvent *e) {
    m_lastPos = e->pos();
    if (m_pickShots && e->button() == Qt::LeftButton) {
        double x, y;
        if (rayToGround(e->pos(), x, y)) emit shotPicked(x, y);
        return;
    }
    if (e->button() == Qt::LeftButton) m_rotating = true;
    else if (e->button() == Qt::MiddleButton ||
             (e->button() == Qt::RightButton)) m_panning = true;
}

void Viewport3D::mouseMoveEvent(QMouseEvent *e) {
    QPoint d = e->pos() - m_lastPos;
    m_lastPos = e->pos();
    if (m_rotating) {
        m_az += d.x() * 0.35;
        m_el = std::max(-85.0, std::min(89.0, m_el + d.y() * 0.3));
        update();
    } else if (m_panning) {
        double az = m_az * M_PI / 180;
        QVector3D right(float(-std::sin(az)), float(std::cos(az)), 0);
        QVector3D fwd(float(std::cos(az)), float(std::sin(az)), 0);
        double k = m_dist * 0.0011;
        m_target -= right * float(d.x() * k);
        m_target += fwd * float(d.y() * k);
        update();
    }
    double x, y;
    if (rayToGround(e->pos(), x, y))
        emit hoverInfo(QStringLiteral("地表坐标 X=%1 m  Y=%2 m").arg(int(x)).arg(int(y)));
}

void Viewport3D::mouseReleaseEvent(QMouseEvent *) {
    m_rotating = m_panning = false;
}

void Viewport3D::wheelEvent(QWheelEvent *e) {
    m_dist *= std::exp(-e->angleDelta().y() * 0.0012);
    m_dist = std::max(300.0, std::min(80000.0, m_dist));
    update();
}

} // namespace vsp
