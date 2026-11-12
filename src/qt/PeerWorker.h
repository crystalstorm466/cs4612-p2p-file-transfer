    #ifndef PEERWORKER_H
#define PEERWORKER_H

#include <QObject>
#include <QString>
#include <QStringList>

#ifndef P2P_ANDROID_UI_PREVIEW
#include <atomic>
#include <memory>


class Peer;
#endif


// Lives in a worker QThread. All blocking Peer calls run here so the GUI
// event loop stays responsive.
class PeerWorker : public QObject {
    Q_OBJECT

public:
    explicit PeerWorker(QObject* parent = nullptr);
    ~PeerWorker() override;

    // Thread-safe: may be called directly from the GUI thread while a
    // download is blocking this worker.
    void requestCancel();

public slots:
    void start(const QString& trackerIp, int trackerPort, int localPort, const QString& announceIp);
    void share(const QString& path);
    void refresh();
    void download(const QString& name, const QString& savePath);
    void stop();

signals:
    void status(const QString& msg);
    void fileList(const QStringList& files);
    void progress(qint64 done, qint64 total);
    void busyChanged(bool busy);
    void downloadActive(bool active);
    void started(bool ok, const QString& message);
    void error(const QString& msg);

private:
#ifndef P2P_ANDROID_UI_PREVIEW
    bool ensureRunning(const QString& action);

    std::unique_ptr<Peer> m_peer;
    std::atomic<Peer*> m_peerAlive{nullptr};
    bool m_running = false;
#endif
};

#endif
