#include "PeerController.h"

#include "PeerWorker.h"
#include <QDebug>
#include <QCoreApplication>
#include <QPermission>
#include <QMetaObject>
#include <QtGlobal>
#include <QtCore/private/qandroidextras_p.h>
#if defined(Q_OS_ANDROID)
// #include <QtCore/private/qandroidextras_p.h> // For Qt 6 Android APIs
#include <QPermission>
#endif


//PeerController is pretty much what our QML is using
PeerController::PeerController(QObject* parent) : QObject(parent), m_worker(new PeerWorker) {
    m_worker->moveToThread(&m_thread);

    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &PeerWorker::status, this, &PeerController::status);
    connect(m_worker, &PeerWorker::fileList, this, &PeerController::fileList);
    connect(m_worker, &PeerWorker::progress, this, &PeerController::progress);
    connect(m_worker, &PeerWorker::busyChanged, this, &PeerController::busyChanged);
    connect(m_worker, &PeerWorker::downloadActive, this, &PeerController::downloadActive);
    connect(m_worker, &PeerWorker::started, this, &PeerController::started);
    connect(m_worker, &PeerWorker::error, this, &PeerController::error);

    m_thread.start();
    PeerController::checkRequestPerms();
    qDebug() << "Started Peer Thread";
}

PeerController::~PeerController() {
    if (m_thread.isRunning()) {
        // Ensure Peer closes its listener and unregisters before the worker
        // thread exits. This is intentionally blocking only during shutdown.
        m_worker->requestCancel();
        QMetaObject::invokeMethod(m_worker, "stop", Qt::BlockingQueuedConnection);
        m_thread.quit();
        m_thread.wait();
    }
}




// void PeerController::checkRequestPerms() {
// #if defined(Q_OS_ANDROID)
//
//     // QPermission permission = QWifiPermission{};
//     //QLocationPermission permission;
//     const QString permission =
//     QStringLiteral("android.permission.ACCESS_LOCAL_NETWORK");
//
//
//     Qt::PermissionStatus status = qApp->checkPermission(permissionString);
//     switch (status) {
//         case Qt::PermissionStatus::Granted:
//             qDebug() << "Wi-Fi / Nearby permission already granted";
//             break;
//         case Qt::PermissionStatus::Denied:
//             qDebug() << "Wi-Fi / Nearby permission denied.";
//             break;
//         case Qt::PermissionStatus::Undetermined:
//             qApp->requestPermission(permissionString, [](const QPermission &result) {
//                 if (result.status() == Qt::PermissionStatus::Granted) {
//                     qDebug() << "User granted perms";
//                 } else {
//                     qDebug() << "User rejected perms";
//                 }
//             });
//             break;
//
//     }
//
// #endif
// }


void PeerController::checkRequestPerms()
{
    #if defined(Q_OS_ANDROID)
    const QString permission =
    QStringLiteral("android.permission.ACCESS_LOCAL_NETWORK");

    QtAndroidPrivate::checkPermission(permission).then(
        this, [this, permission](QtAndroidPrivate::PermissionResult status) {
            if (status == QtAndroidPrivate::PermissionResult::Authorized) {
                qDebug() << "Local network permission granted";
                // Continue with the tracker connection here.
                return;
            }

            QtAndroidPrivate::requestPermission(permission).then(
                this, [this](QtAndroidPrivate::PermissionResult result) {
                    qDebug() << "Local network permission result:" << int(result);
                    if (result == QtAndroidPrivate::PermissionResult::Authorized) {
                        // Continue with the tracker connection here.
                    }
                });
        });
    #endif
}
void PeerController::start(const QString& trackerIp, int trackerPort, int localPort,
                           const QString& announceIp) {
    qDebug() << "Hit start.";
    PeerController::checkRequestPerms();
    QMetaObject::invokeMethod(
        m_worker, "start", Qt::QueuedConnection,
        Q_ARG(QString, trackerIp), Q_ARG(int, trackerPort), Q_ARG(int, localPort),
        Q_ARG(QString, announceIp));
}

void PeerController::share(const QString& path) {
    QMetaObject::invokeMethod(m_worker, "share", Qt::QueuedConnection,
                              Q_ARG(QString, path));
}

void PeerController::refresh() {
    qDebug() << "Hit Refresh.";

    QMetaObject::invokeMethod(m_worker, "refresh", Qt::QueuedConnection);
}

void PeerController::download(const QString& name, const QString& savePath) {
    QMetaObject::invokeMethod(m_worker, "download", Qt::QueuedConnection,
                              Q_ARG(QString, name), Q_ARG(QString, savePath));
}

void PeerController::stop() {
    qDebug() << "Hit Stop.";

    QMetaObject::invokeMethod(m_worker, "stop", Qt::QueuedConnection);
}

void PeerController::requestCancel() {
    // PeerWorker's cancellation method only touches its atomic download state,
    // so it is specifically safe to call while the worker thread is busy.
    m_worker->requestCancel();
}
