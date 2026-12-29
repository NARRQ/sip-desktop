#include "gui/MessageWindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Desktop SIP"));
    MessageWindow window;
    window.show();
    return app.exec();
}
