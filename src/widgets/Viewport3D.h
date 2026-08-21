#pragma once
// Viewport3D：QOpenGLWidget 三维视图 —— 界面、井轨迹、检波器、炮点
#include <QOpenGLWidget>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QVector3D>
#include <QMatrix4x4>
#include <QVector>
#include "core/Project.h"

namespace vsp {

class Viewport3D : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core {
    Q_OBJECT
public:
    explicit Viewport3D(Project *proj, QWidget *parent = nullptr);
    ~Viewport3D() override;

    void setPickShots(bool on);
    bool pickShots() const { return m_pickShots; }
    void setWireframe(bool on) { m_wireframe = on; update(); }

signals:
    void shotPicked(double x, double y);
    void hoverInfo(const QString &text);

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;

private:
    struct Mesh {
        GLuint vao = 0, vbo = 0, ebo = 0;
        int idxCount = 0;
        GLenum mode = GL_TRIANGLES;
        QColor color;
        float alpha = 1.f;
        bool unlit = false;
    };

    Project *m_proj;
    QOpenGLShaderProgram *m_prog = nullptr;

    // 相机
    double m_az = 45, m_el = 28, m_dist = 10000;
    QVector3D m_target{2000, 2000, -1500};
    QPoint m_lastPos;
    bool m_rotating = false, m_panning = false;

    bool m_pickShots = false;
    bool m_wireframe = false;
    bool m_dirtyModel = true, m_dirtyGeom = true;

    QVector<Mesh> m_surfaces;
    Mesh m_well, m_geos, m_shots, m_gridLines, m_boxLines;

    void rebuildModelMeshes();
    void rebuildGeometryMeshes();
    Mesh createMesh(const QVector<float> &verts, const QVector<GLuint> &idx,
                    GLenum mode, const QColor &color, float alpha, bool unlit);
    void destroyMesh(Mesh &m);
    void drawMesh(const Mesh &m);
    bool rayToGround(const QPoint &px, double &x, double &y) const;
    QMatrix4x4 viewMatrix() const;
    QMatrix4x4 projMatrix() const;
};

} // namespace vsp
