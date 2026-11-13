#include "PeerController.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QUrl>


int main(int argc, char* argv[]) {

    QGuiApplication app(argc, argv);

    PeerController peerController;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("peerController", &peerController);


    engine.load(QUrl(QStringLiteral(
        "qrc:/qt/qml/net/cardinalsystem/p2pfiletransfer/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();


}
