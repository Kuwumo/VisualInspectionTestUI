#include "MainWindow.h"

#include <QApplication>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("VisualInspectionTestUI"));
    QApplication::setOrganizationName(QStringLiteral("VisualInspection"));

    MainWindow window;
    window.show();
    return app.exec();
}
