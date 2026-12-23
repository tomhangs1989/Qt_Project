#include <QApplication>
#include <QTimer>
#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setApplicationName("PetFeederApp");
    a.setOrganizationName("DGUT");

    MainWindow w;
    w.show();

    // 演示/截图模式：--capture <输出目录>，自动采集各页面截图后退出
    const QStringList args = a.arguments();
    int idx = args.indexOf("--capture");
    if (idx >= 0 && idx + 1 < args.size()) {
        QString dir = args.at(idx + 1);
        QTimer::singleShot(3000, &w, [&w, dir]() {
            w.captureAll(dir);
        });
    }

    return a.exec();
}
