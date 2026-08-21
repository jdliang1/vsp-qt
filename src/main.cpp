#include <QApplication>
#include <QSurfaceFormat>
#include <QTimer>
#include "MainWindow.h"

int main(int argc, char *argv[]) {
    QSurfaceFormat fmt;
    fmt.setVersion(3, 3);
    fmt.setProfile(QSurfaceFormat::CoreProfile);
    fmt.setSamples(4);
    QSurfaceFormat::setDefaultFormat(fmt);

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("VSP Studio"));

    vsp::MainWindow w;
    w.show();

    // 冒烟测试模式：窗口显示后自动退出
    if (qEnvironmentVariableIsSet("VSP_SMOKE_TEST"))
        QTimer::singleShot(2500, &app, &QApplication::quit);

    return QApplication::exec();
}
