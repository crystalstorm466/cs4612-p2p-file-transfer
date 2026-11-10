#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QStringList>

class QLineEdit;
class QSpinBox;
class QPushButton;
class QListWidget;
class QProgressBar;
class QLabel;
class QPlainTextEdit;
class QThread;
class PeerWorker;
class QCloseEvent;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void onStartClicked();
    void onStopClicked();
    void onBrowseShare();
    void onShareClicked();
    void onRefreshClicked();
    void onDownloadClicked();
    void onCancelClicked();

    void onStarted(bool ok, const QString& message);
    void onStatus(const QString& message);
    void onFileList(const QStringList& files);
    void onProgress(qint64 done, qint64 total);
    void onBusyChanged(bool busy);
    void onDownloadActive(bool active);
    void onError(const QString& message);

private:
    void buildUi();
    void appendLog(const QString& message);
    void setConnected(bool connected);
    void updateActions();

    QLineEdit* m_trackerIp = nullptr;
    QSpinBox* m_trackerPort = nullptr;
    QSpinBox* m_localPort = nullptr;
    QLineEdit* m_announceIp = nullptr;
    QPushButton* m_startButton = nullptr;
    QPushButton* m_stopButton = nullptr;

    QLineEdit* m_sharePath = nullptr;
    QPushButton* m_browseButton = nullptr;
    QPushButton* m_shareButton = nullptr;

    QListWidget* m_fileList = nullptr;
    QPushButton* m_refreshButton = nullptr;
    QPushButton* m_downloadButton = nullptr;
    QPushButton* m_cancelButton = nullptr;

    QProgressBar* m_progress = nullptr;
    QLabel* m_progressLabel = nullptr;
    QPlainTextEdit* m_log = nullptr;

    QThread* m_thread = nullptr;
    PeerWorker* m_worker = nullptr;

    bool m_connected = false;
    bool m_busy = false;
    bool m_downloading = false;
};

#endif
