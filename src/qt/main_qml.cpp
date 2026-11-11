#include "PeerWorker.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);

    PeerWorker worker;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("peerWorker", &worker);

    engine.loadFromModule("net.cardinalsystem.p2pfiletransfer", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();


}
