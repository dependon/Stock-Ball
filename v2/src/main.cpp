#include <QApplication>
#include <QFont>
#include "mainwindow.h"
#include "thememanager.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName("findfish");
    QApplication::setApplicationName("StockBall2");

    ThemeManager::instance()->setTheme(ThemeManager::StarNight);
    ThemeManager::instance()->applyToApp();
#ifdef Q_OS_WIN
    app.setFont(QFont("Microsoft YaHei UI", 9));
#endif

    MainWindow w;
    w.show();
    return app.exec();
}
