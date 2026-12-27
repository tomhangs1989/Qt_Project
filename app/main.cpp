#include <QApplication>
#include <QFont>
#include <QTimer>
#include "mainwindow.h"

// 全局宠物主题样式：奶油色底、白色圆角卡片、暖橙色点缀、柔和滚动条
static const char kAppStyle[] = R"(
QMainWindow, QDialog { background: #FDF6EC; }
QLabel { font-size: 16px; color: #4E342E; }
QGroupBox {
    background: #FFFFFF; border: 1px solid #F0DFC8; border-radius: 10px;
    margin-top: 14px; padding: 10px 8px 8px 8px; font-weight: bold;
}
QGroupBox::title {
    subcontrol-origin: margin; left: 12px; padding: 0 8px;
    color: #E67E22; font-size: 16px;
}
QTableView {
    background: #FFFEFB; alternate-background-color: #FFF7EA;
    gridline-color: #F0E4D4; border: 1px solid #F0DFC8; border-radius: 6px;
    selection-background-color: #F8C471; selection-color: #4E342E;
    font-size: 15px;
}
QHeaderView::section {
    background: #FBE3C0; color: #6D4C41; font-weight: bold; font-size: 15px;
    border: none; border-right: 1px solid #F3E3CB; border-bottom: 2px solid #E67E22;
    padding: 8px 10px;
}
QPushButton {
    background: #FFFFFF; color: #6D4C41; border: 1px solid #E8C9A0;
    border-radius: 8px; padding: 9px 18px; font-size: 16px;
}
QPushButton:hover { background: #FFF3E0; border-color: #E67E22; }
QPushButton:pressed { background: #FFE0B2; }
QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QTimeEdit {
    background: #FFFFFF; border: 1px solid #E8C9A0; border-radius: 8px;
    padding: 7px 10px; font-size: 16px; color: #4E342E;
    selection-background-color: #F8C471;
}
QComboBox QAbstractItemView {
    background: #FFFFFF; color: #4E342E;
    selection-background-color: #F8C471; selection-color: #4E342E;
}
QListWidget {
    background: #FFFEFB; alternate-background-color: #FFF7EA;
    border: 1px solid #F0DFC8; border-radius: 6px; font-size: 15px; color: #4E342E;
}
QListWidget::item { padding: 7px; }
QListWidget::item:selected { background: #F8C471; color: #4E342E; }
QStatusBar { background: #F7E8D5; color: #6D4C41; font-size: 14px; }
QToolTip { background: #6D4C41; color: #FFF8F0; border: none; padding: 4px; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px 2px 2px 0; }
QScrollBar::handle:vertical { background: #D7B899; border-radius: 5px; min-height: 30px; }
QScrollBar::handle:vertical:hover { background: #C19A6B; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 0 2px 2px 2px; }
QScrollBar::handle:horizontal { background: #D7B899; border-radius: 5px; min-width: 30px; }
QScrollBar::handle:horizontal:hover { background: #C19A6B; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0px; }
)";

int main(int argc, char *argv[])
{
    // 对话框不显示 Windows 风格的"?"上下文帮助按钮（项目无帮助主题，点击无意义）
    QCoreApplication::setAttribute(Qt::AA_DisableWindowContextHelpButton);

    QApplication a(argc, argv);
    a.setApplicationName("PetFeederApp");
    a.setOrganizationName("DGUT");

    // 全局基础字体放大
    QFont baseFont(QStringLiteral("Microsoft YaHei UI"), 12);
    a.setFont(baseFont);
    a.setStyleSheet(QString::fromUtf8(kAppStyle));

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
