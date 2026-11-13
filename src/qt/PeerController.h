#ifndef PEERCONTROLLER_H
#define PEERCONTROLLER_H

#pragma once
#include <QObject>
#include <QString>
#include <QStringList>
#include <QThread>
#if defined(Q_OS_ANDROID)

#include<QJniObject>
#endif


class PeerWorker;

// GUI-thread facade for QML. It queues every operation to PeerWorker so
// socket and file operations never run on the QML/UI thread.
class PeerController : public QObject {
    Q_OBJECT

public:
    explicit PeerController(QObject* parent = nullptr);
    ~PeerController() override;
    Q_INVOKABLE void browse();
public slots:
    void start(const QString& trackerIp, int trackerPort, int localPort,
               const QString& announceIp);
    void share(const QString& path);
    void refresh();
    Q_INVOKABLE void download(const QString& name, const QString& savePath);
    void stop();
    void requestCancel();
    // Q_INVOKABLE void selectFile(const QString& name);
  //  void handleActivityResult(int requestCode, int resultCode, const QJniObject &data);

signals:
    void status(const QString& message);
    void fileList(const QStringList& files);
    void progress(qint64 done, qint64 total);
    void busyChanged(bool busy);
    void downloadActive(bool active);
    void started(bool ok, const QString& message);
    void error(const QString& message);

private:
    QThread m_thread;
    PeerWorker* m_worker = nullptr;
    void checkRequestPerms();

};

#endif
