#include "MainWindow.h"

#include <QApplication>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("P2P File Transfer Client");

    MainWindow window;
    window.show();

    return app.exec();
}
