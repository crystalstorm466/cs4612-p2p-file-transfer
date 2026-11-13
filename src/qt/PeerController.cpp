#include "PeerController.h"

#include "PeerWorker.h"
#include <QDebug>
#include <QCoreApplication>
#include <QPermission>
#include <QMetaObject>
#include <QtGlobal>
#include <QtCore/private/qandroidextras_p.h>
#include <QJniObject>
#include <QJniEnvironment>
#include <QCoreApplication>
#include <QtCore/qnativeinterface.h>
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

    connect(m_worker, &PeerWorker::download, this, &PeerController::browse);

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


void PeerController::selectFile(const QString& name) {

    // QJniObject context = QNativeInterface::QAndroidApplication::context();
    // if (!context.isValid()) {
    //     return;
    // }
    //
    //     // QJniObject action = QJniObject::fromString("android.intent.action.OPEN_DOCUMENT_TREE");
    //     // QJniObject intent("android/content/Intent", "(Ljava/lang/String;)V", action.object());
    //
    //
    //     QJniObject downloadServerStr = QJniObject::getStaticObjectField<jstring>(
    //         "android/content/Context", "DOWNLOAD_SERVICE");
    //
    //     QJniObject manager = context.callObjectMethod(
    //         "getSystemService",
    //         "(Ljava/lang/String;)Ljava/lang/Object;",
    //         downloadServerStr.object());
    //
    //     if (!manager.isValid()) {
    //         return;
    //     }
    //     // QMetaObject::invokeMethod(m_worker, "download", Qt::QueuedConnection,
    //     //                           Q_ARG(QString, uriString));
    //
    //     QJniObject dirDownloads = QJniObject::getStaticObjectField<jstring>(
    //         "android/os/Environment", "DIRECTORY_DOWNLOADS");
    //
    //     QJniObject fileObj = QJniObject::callStaticObjectMethod(
    //         "android/os/Environment",
    //         "getExternalStoragePublicDirectory",
    //         "(Ljava/lang/String;)Ljava/io/File;",
    //         dirDownloads.object());
    //     QString defaultDownloadPath;
    //     if (fileObj.isValid()) {
    //
    //         QJniObject pathStringObj = fileObj.callObjectMethod(
    //             "toString",
    //             "()Ljava/lang/String;"
    //         );
    //         if (pathStringObj.isValid()) {
    //             defaultDownloadPath = pathStringObj.toString();
    //         }
    //     }
    //     QJniObject request(
    //         "android/app/DownloadManager$Request",
    //         "(Landroid/net/Uri;)V",
    //         uri.object());
    //
    //     qDebug() << "line 96: " << defaultDownloadPath;
    //     qDebug() << "line 97: " << name;
    //     QString fullDestPath = defaultDownloadPath + "/" + name;
    //     QJniObject destFile("java/io/File", "(Ljava/lang/String;)V", QJniObject::fromString(fullDestPath).object());
    //     QJniObject destUri = QJniObject::callStaticObjectMethod(
    //         "android/net/Uri",
    //         "fromFile",
    //         "(Ljava/io/File;)Landroid/net/Uri;",
    //         destFile.object());
    //     if (destUri.isValid()) {
    //         request.callMethod<jobject>(
    //             "setDestinationUri",
    //             "(Landroid/net/Uri;)Landroid/app/DownloadManager$Request;",
    //             destUri.object()
    //         );
    //     }

        QMetaObject::invokeMethod(m_worker, "download", Qt::QueuedConnection,
                                  Q_ARG(QString, name), Q_ARG(QString, nullptr));

        // request.callMethod<jobject>(
        //     "setNotificationVisibility",
        //     "(I)Landroid/app/DownloadManager$Request;",
        //     1);
        //
        // jlong reference = manager.callMethod<jlong>(
        //     "enqueue",
        //     "(Landroid/app/DownloadManager$Request;)J",
        //     request.object());
        //
        //
        //
        // QJniObject fileUri = manager.callObjectMethod(
        //     "getUriForDownloadedFile",
        //     "(J)Landroid/net/Uri;",
        //     reference
        // );
        //
        // if (fileUri.isValid()) {
        //
        //     QJniObject uriStringObj = fileUri.callObjectMethod(
        //         "toString",
        //         "()Ljava/lang/String;"
        //     );
        //
        //     if (uriStringObj.isValid()) {
        //         QString uriString = uriStringObj.toString();
        //         qDebug() << "Downloaded file: " << uriString;
        //     }
        //
        // }

}

void PeerController::browse() {
    QJniObject activity(QNativeInterface::QAndroidApplication::context());
    if (!activity.isValid()) {
        qDebug() << "error: activity invalid failed to open picker";
    }





        QJniObject action = QJniObject::fromString("android.intent.action.OPEN_DOCUMENT");
        QJniObject intent("android/content/Intent", "(Ljava/lang/String;)V", action.object());

        if (!intent.isValid()) return;


        QJniObject mimeType = QJniObject::fromString("*/*");
        intent.callMethod<jobject>("setType", "(Ljava/lang/String;)Landroid/content/Intent;", mimeType.object());
        // 3. Add persistable flags
       // jint flags = 0x00000001 | 0x00000002; // (FLAG_GRANT_READ_URI_PERMISSION | FLAG_GRANT_WRITE_URI_PERMISSION)
      //  intent.callMethod<jobject>("addFlags", "(I)Landroid/intent/Intent;", flags);

        QtAndroidPrivate::startActivity(intent, 42, [this](int requestCode, int resultCode, const QJniObject &data) {
            qDebug() << "Picker callback: " << requestCode << resultCode;
            if (requestCode == 42 && resultCode == -1) {
                if (!data.isValid()) return;
                QJniObject uri = data.callObjectMethod("getData", "()Landroid/net/Uri;");
                if (!uri.isValid()) return;

                //keep provider's read grant so the peer can reopen the URI for later requests '
                const jint grantFlags = data.callMethod<jint>("getFlags", "()I");
                const jint persistableRead = grantFlags & 0x41; //READ + PERSISTABLE

                if ((persistableRead & 0x41) == 0x41) {
                    QJniObject context(QNativeInterface::QAndroidApplication::context());
                    QJniObject resolver = context.callObjectMethod(
                        "getContentResolver", "()Landroid/content/ContentResolver;");
                    if (resolver.isValid()) {
                        resolver.callMethod<void>(
                            "takePersistableUriPermission",
                            "(Landroid/net/Uri;I)V", uri.object(), 0x01);

                    } else {
                        qDebug() << "Picker did not provide a persistable read grnat";
                    }

                }
                QString uriString = uri.callObjectMethod("toString", "()Ljava/lang/String;").toString(); //apparently this only exposes a document reference not a filepath


                qDebug() << "Selected File URI:" << uriString;
                QMetaObject::invokeMethod(m_worker, "share", Qt::QueuedConnection,
                                          Q_ARG(QString, uriString));
            }


        });
}

// void PeerController::handleActivityResult(int requestCode, int resultCode, const QJniObject &data) {
//
//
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
