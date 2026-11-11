#include "PeerWorker.h"

#include <exception>

PeerWorker::PeerWorker(QObject* parent) : QObject(parent) {}

PeerWorker::~PeerWorker() = default;

void PeerWorker::requestCancel() {}

void PeerWorker::start(const QString& trackerIp, int trackerPort, int localPort,
                       const QString& announceIp) {
   emit status ("Android preview: networking disabled");
   emit started( false, "Preview build");
}

void PeerWorker::share(const QString& path) {
  emit error ("sharing disabled in preview");
}

void PeerWorker::refresh() {

    emit fileList(QStringList{});
    emit status("refresh is disabled in preview");
}

void PeerWorker::download(const QString&, const QString&) {
        emit error("Downloads are disabled in the preview build.");
}

void PeerWorker::stop() {
    // if (!m_running) {
    //     return;
    // }
    //
    // m_peer->set_status_callback({});
    // m_peer->stop();
    // m_peerAlive = nullptr;
    // m_peer.reset();
    // m_running = false;
     emit fileList(QStringList{});
    emit started(false, "Stopped.");
}

