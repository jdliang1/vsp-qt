#include "MainWindow.h"
#include "core/Project.h"
#include "widgets/Viewport3D.h"
#include "widgets/InterfaceMapWidget.h"
#include "widgets/GatherWidget.h"
#include "widgets/SnapshotWidget.h"
#include "panels/ModelPanel.h"
#include "panels/VspPanel.h"
#include "panels/GridPanel.h"
#include "panels/SimPanel.h"
#include <QMenuBar>
#include <QStatusBar>
#include <QAction>
#include <QApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>

namespace vsp {

MainWindow::MainWindow() {
    setWindowTitle(QStringLiteral("VSP Studio — 三维速度模型编辑与 VSP 波场正演"));
    resize(1560, 980);

    m_proj = new Project(this);

    // 中央：3D 视口
    m_viewport = new Viewport3D(m_proj);
    setCentralWidget(m_viewport);

    // 左侧：功能面板
    auto *leftTabs = new QTabWidget;
    auto *modelPanel = new ModelPanel(m_proj);
    auto *vspPanel = new VspPanel(m_proj);
    auto *gridPanel = new GridPanel(m_proj);
    auto *simPanel = new SimPanel(m_proj);
    leftTabs->addTab(modelPanel, QStringLiteral("模型"));
    leftTabs->addTab(vspPanel, QStringLiteral("VSP 观测"));
    leftTabs->addTab(gridPanel, QStringLiteral("网格/SEGY"));
    leftTabs->addTab(simPanel, QStringLiteral("正演"));
    auto *leftDock = new QDockWidget(QStringLiteral("功能面板"), this);
    leftDock->setWidget(leftTabs);
    leftDock->setFeatures(QDockWidget::DockWidgetMovable);
    addDockWidget(Qt::LeftDockWidgetArea, leftDock);
    leftDock->setMinimumWidth(340);
    leftDock->setMaximumWidth(460);

    // 底部：2D 编辑 / 道集 / 快照
    m_mapEditor = new InterfaceMapWidget(m_proj);
    m_gather = new GatherWidget;
    m_snap = new SnapshotWidget;
    m_bottomTabs = new QTabWidget;
    m_bottomTabs->addTab(m_mapEditor, QStringLiteral("界面 2D 编辑"));
    m_bottomTabs->addTab(m_gather, QStringLiteral("VSP 道集"));
    m_bottomTabs->addTab(m_snap, QStringLiteral("波场快照"));
    auto *bottomDock = new QDockWidget(QStringLiteral("二维视图"), this);
    bottomDock->setWidget(m_bottomTabs);
    bottomDock->setFeatures(QDockWidget::DockWidgetMovable);
    addDockWidget(Qt::BottomDockWidgetArea, bottomDock);
    bottomDock->setMinimumHeight(320);

    simPanel->setDisplay(m_gather, m_snap);

    // 状态栏
    m_status = new QLabel(QStringLiteral("就绪"));
    statusBar()->addWidget(m_status, 1);

    // 菜单
    QMenu *mFile = menuBar()->addMenu(QStringLiteral("文件(&F)"));
    auto updateTitle = [this] {
        QString t = QStringLiteral("VSP Studio — 三维速度模型编辑与 VSP 波场正演");
        if (!m_filePath.isEmpty())
            t += QStringLiteral("  [%1]").arg(QFileInfo(m_filePath).fileName());
        setWindowTitle(t);
    };
    auto doSave = [this, updateTitle](const QString &path) {
        QString err;
        if (!m_proj->saveToJson(path, &err)) {
            QMessageBox::warning(this, QStringLiteral("保存失败"), err);
            return false;
        }
        m_filePath = path;
        updateTitle();
        m_status->setText(QStringLiteral("已保存 %1").arg(path));
        return true;
    };
    connect(mFile->addAction(QStringLiteral("新建工程")), &QAction::triggered, this,
            [this, updateTitle, vspPanel] {
        m_proj->makeDefault();
        m_filePath.clear();
        vspPanel->syncWellUi();
        updateTitle();
        m_status->setText(QStringLiteral("已新建默认工程"));
    });
    connect(mFile->addAction(QStringLiteral("打开工程…")), &QAction::triggered, this,
            [this, updateTitle, vspPanel] {
        QString path = QFileDialog::getOpenFileName(this, QStringLiteral("打开工程"), QString(),
                                                    QStringLiteral("VSP 工程 (*.vsp.json *.json)"));
        if (path.isEmpty()) return;
        QString err;
        if (!m_proj->loadFromJson(path, &err)) {
            QMessageBox::warning(this, QStringLiteral("打开失败"), err);
            return;
        }
        m_filePath = path;
        vspPanel->syncWellUi();
        updateTitle();
        m_status->setText(QStringLiteral("已打开 %1").arg(path));
    });
    connect(mFile->addAction(QStringLiteral("保存工程")), &QAction::triggered, this, [this, doSave] {
        QString path = m_filePath;
        if (path.isEmpty()) {
            path = QFileDialog::getSaveFileName(this, QStringLiteral("保存工程"),
                                                QStringLiteral("project.vsp.json"),
                                                QStringLiteral("VSP 工程 (*.vsp.json)"));
            if (path.isEmpty()) return;
        }
        doSave(path);
    });
    connect(mFile->addAction(QStringLiteral("工程另存为…")), &QAction::triggered, this, [this, doSave] {
        QString path = QFileDialog::getSaveFileName(this, QStringLiteral("工程另存为"), m_filePath,
                                                    QStringLiteral("VSP 工程 (*.vsp.json)"));
        if (!path.isEmpty()) doSave(path);
    });
    QMenu *mView = menuBar()->addMenu(QStringLiteral("视图(&V)"));
    QAction *actWire = mView->addAction(QStringLiteral("界面线框模式"));
    actWire->setCheckable(true);
    connect(actWire, &QAction::toggled, m_viewport, &Viewport3D::setWireframe);
    QMenu *mHelp = menuBar()->addMenu(QStringLiteral("帮助(&H)"));
    connect(mHelp->addAction(QStringLiteral("关于")), &QAction::triggered, this, [this] {
        m_status->setText(QStringLiteral(
            "界面式三维速度建模 → SEG-Y 速度体输出 → 2D 声波 FD 正演 VSP 道集（Qt6 / C++）"));
    });

    // ---- 面板间联动 ----
    connect(modelPanel, &ModelPanel::interfaceSelected,
            m_mapEditor, &InterfaceMapWidget::setInterfaceIndex);
    connect(modelPanel, &ModelPanel::brushParamsChanged,
            m_mapEditor, &InterfaceMapWidget::setBrush);
    connect(vspPanel, &VspPanel::pickShotsToggled,
            m_viewport, &Viewport3D::setPickShots);
    connect(m_viewport, &Viewport3D::shotPicked,
            vspPanel, &VspPanel::onShotPicked);
    connect(m_viewport, &Viewport3D::hoverInfo, m_status, &QLabel::setText);
    for (QObject *p : QVector<QObject *>{modelPanel, vspPanel, gridPanel, simPanel}) {
        connect(p, SIGNAL(statusMessage(QString)), m_status, SLOT(setText(QString)));
    }
    connect(simPanel, &SimPanel::resultsReady, this, [this] {
        m_bottomTabs->setCurrentWidget(m_gather);
    });

    // 初始：编辑界面 1
    m_mapEditor->setInterfaceIndex(1);
}

} // namespace vsp
