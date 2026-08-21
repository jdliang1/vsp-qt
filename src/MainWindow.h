#pragma once
// MainWindow：三维视口 + 左侧功能面板 + 底部 2D 编辑/道集/快照
#include <QMainWindow>
#include <QTabWidget>
#include <QDockWidget>
#include <QLabel>
#include <QString>

namespace vsp {

class Project;
class Viewport3D;
class InterfaceMapWidget;
class GatherWidget;
class SnapshotWidget;
class ModelPanel;
class VspPanel;
class GridPanel;
class SimPanel;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();

private:
    Project *m_proj;
    Viewport3D *m_viewport;
    InterfaceMapWidget *m_mapEditor;
    GatherWidget *m_gather;
    SnapshotWidget *m_snap;
    QTabWidget *m_bottomTabs;
    QLabel *m_status;
    QString m_filePath; // 当前工程文件路径（空 = 未保存过）
};

} // namespace vsp
