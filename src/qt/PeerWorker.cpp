#include "PeerWorker.h"
#include "peer.h"
#include <QDebug>
#include <exception>
#if defined (Q_OS_ANDROID) && !defined(P2P_ANDROID_UI_PREVIEW)
#include "AndroidDocumentSource.h"
#endif
#include <QtGlobal>
#include <utility>

PeerWorker::PeerWorker(QObject* parent) : QObject(parent) {}

PeerWorker::~PeerWorker() = default;

void PeerWorker::requestCancel() {
    Peer* peer = m_peerAlive.load();
    if (peer) {
        peer->cancel_download();
    }
}


void PeerWorker::start(const QString& trackerIp, int trackerPort, int localPort,
                       const QString& announceIp) {
    if (m_running) {
        emit started(true, "Client is already running.");
        return;
    }

    try {
        m_peer = std::make_unique<Peer>(trackerIp.toStdString(), trackerPort, localPort,
                                        announceIp.toStdString());
        m_peer->set_status_callback([this](const std::string& msg) {
            emit status(QString::fromStdString(msg));
        });
        m_peerAlive = m_peer.get();
        if (!m_peer->start_seeder()) {
            m_peerAlive = nullptr;
            m_peer.reset();
            m_running = false;
            emit started(false, QString("Could not connect to tracker %1:%2.")
                                    .arg(trackerIp)
                                    .arg(trackerPort));
            return;
        }
        m_running = true;
        emit started(true,
                     QString("Connected. Tracker %1:%2, listening on port %3.")
                         .arg(trackerIp)
                         .arg(trackerPort)
                         .arg(localPort));
    } catch (const std::exception& e) {
        m_peerAlive = nullptr;
        m_peer.reset();
        m_running = false;
        emit started(false, QString::fromStdString(e.what()));
    }
}



void PeerWorker::share(const QString& path) {
    if (!ensureRunning("share")) {
        return;
    }

    emit busyChanged(true);
//    const bool ok = m_peer->share_file(path.toStdString());
    bool ok = false;
#if defined(Q_OS_ANDROID) || defined(P2P_BUILD_ANDROID) || defined(__ANDROID__)
    QString sourceError;
    auto source = createAndroidDocumentSource(path, &sourceError);
    if (source) {
         ok = m_peer->share_file(std::move(source));
    } else {
        emit error("could not share file: " + sourceError);
    }
#else
    ok = m_peer->share_file(path.toStdString());
#endif

    emit busyChanged(false);

    if (!ok) {
#if !defined(Q_OS_ANDROID) || defined(P2P_ANDROID_UI_PREVIEW)
        emit error("Could not share file: " + path);
#endif
        emit error("Could not share file: " + path);
    }
}

void PeerWorker::refresh() {
    if (!ensureRunning("list")) {
        return;
    }

    emit busyChanged(true);
    const auto files = m_peer->list_files();
    emit busyChanged(false);

    QStringList list;
    list.reserve(static_cast<int>(files.size()));
    for (const auto& f : files) {
        list << QString::fromStdString(f);
    }
    emit fileList(list);
}

void PeerWorker::download(const QString& name, const QString& savePath) {
    if (!ensureRunning("download")) {
        return;
    }

    emit busyChanged(true);
    emit downloadActive(true);



    m_peer->download_file(
        name.toStdString(), savePath.toStdString(),
        [this](uint64_t done, uint64_t total) {
            emit progress(static_cast<qint64>(done), static_cast<qint64>(total));
        });

    emit downloadActive(false);
    emit busyChanged(false);
}

void PeerWorker::stop() {
    if (!m_running) {
        return;
    }

    m_peer->set_status_callback({});
    m_peer->stop();
    m_peerAlive = nullptr;
    m_peer.reset();
    m_running = false;
    emit fileList(QStringList{});
    emit started(false, "Stopped.");
}

bool PeerWorker::ensureRunning(const QString& action) {
    if (!m_running || !m_peer) {
        emit error("Not connected. Start the client before trying to " + action + ".");
        return false;
    }
    return true;
}
