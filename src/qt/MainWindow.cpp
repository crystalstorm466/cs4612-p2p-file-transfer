#include "MainWindow.h"
#include "PeerWorker.h"

#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMetaObject>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QSpinBox>
#include <QStatusBar>
#include <QThread>
#include <QTime>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    buildUi();

    m_thread = new QThread(this);
    m_worker = new PeerWorker();
    m_worker->moveToThread(m_thread);

    connect(m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &PeerWorker::started, this, &MainWindow::onStarted);
    connect(m_worker, &PeerWorker::status, this, &MainWindow::onStatus);
    connect(m_worker, &PeerWorker::fileList, this, &MainWindow::onFileList);
    connect(m_worker, &PeerWorker::progress, this, &MainWindow::onProgress);
    connect(m_worker, &PeerWorker::busyChanged, this, &MainWindow::onBusyChanged);
    connect(m_worker, &PeerWorker::downloadActive, this, &MainWindow::onDownloadActive);
    connect(m_worker, &PeerWorker::error, this, &MainWindow::onError);

    m_thread->start();
    setConnected(false);
}

MainWindow::~MainWindow() = default;

void MainWindow::buildUi() {
    setWindowTitle("P2P File Transfer Client");
    resize(760, 640);

    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);

    auto* connectionBox = new QGroupBox("Connection", central);
    auto* connectionForm = new QFormLayout(connectionBox);

    m_trackerIp = new QLineEdit("127.0.0.1", connectionBox);
    m_trackerPort = new QSpinBox(connectionBox);
    m_trackerPort->setRange(1, 65535);
    m_trackerPort->setValue(8080);
    m_localPort = new QSpinBox(connectionBox);
    m_localPort->setRange(1, 65535);
    m_localPort->setValue(9000);
    m_announceIp = new QLineEdit(connectionBox);
    m_announceIp->setPlaceholderText("Optional; auto-detected by tracker if empty");

    auto* connectionButtons = new QWidget(connectionBox);
    auto* connectionButtonLayout = new QHBoxLayout(connectionButtons);
    connectionButtonLayout->setContentsMargins(0, 0, 0, 0);
    m_startButton = new QPushButton("Start", connectionButtons);
    m_stopButton = new QPushButton("Stop", connectionButtons);
    connectionButtonLayout->addWidget(m_startButton);
    connectionButtonLayout->addWidget(m_stopButton);
    connectionButtonLayout->addStretch();

    connectionForm->addRow("Tracker IP:", m_trackerIp);
    connectionForm->addRow("Tracker port:", m_trackerPort);
    connectionForm->addRow("Local seeder port:", m_localPort);
    connectionForm->addRow("Announce IP:", m_announceIp);
    connectionForm->addRow(connectionButtons);

    auto* filesBox = new QGroupBox("Files", central);
    auto* filesLayout = new QVBoxLayout(filesBox);

    auto* shareRow = new QHBoxLayout();
    m_sharePath = new QLineEdit(filesBox);
    m_sharePath->setPlaceholderText("File to share");
    m_browseButton = new QPushButton("Browse...");
    m_shareButton = new QPushButton("Share", filesBox);
    shareRow->addWidget(m_sharePath, 1);
    //shareRow->addWidget(m_browseButton);
    shareRow->addWidget(m_shareButton);

    filesLayout->addWidget(new QLabel("Available files on tracker:", filesBox));
    m_fileList = new QListWidget(filesBox);
    filesLayout->addWidget(m_fileList, 1);
    filesLayout->addWidget(m_browseButton);
    auto* fileButtons = new QHBoxLayout();
    m_refreshButton = new QPushButton("Refresh", filesBox);
    m_downloadButton = new QPushButton("Download selected", filesBox);
    m_cancelButton = new QPushButton("Cancel download", filesBox);
    fileButtons->addWidget(m_refreshButton);
    fileButtons->addWidget(m_downloadButton);
    fileButtons->addWidget(m_cancelButton);
    fileButtons->addStretch();
    filesLayout->addLayout(fileButtons);

    auto* progressRow = new QHBoxLayout();
    m_progress = new QProgressBar(central);
    m_progress->setRange(0, 100);
    m_progress->setValue(0);
    m_progressLabel = new QLabel("Idle", central);
    progressRow->addWidget(m_progress, 1);
    progressRow->addWidget(m_progressLabel);

    auto* logBox = new QGroupBox("Log", central);
    auto* logLayout = new QVBoxLayout(logBox);
    m_log = new QPlainTextEdit(logBox);
    m_log->setReadOnly(true);
    logLayout->addWidget(m_log);

    root->addWidget(connectionBox);
    root->addWidget(filesBox, 1);
    root->addLayout(progressRow);
    root->addWidget(logBox, 1);

    setCentralWidget(central);

    connect(m_startButton, &QPushButton::clicked, this, &MainWindow::onStartClicked);
    connect(m_stopButton, &QPushButton::clicked, this, &MainWindow::onStopClicked);
    connect(m_browseButton, &QPushButton::clicked, this, &MainWindow::onBrowseShare);
    connect(m_shareButton, &QPushButton::clicked, this, &MainWindow::onShareClicked);
    connect(m_refreshButton, &QPushButton::clicked, this, &MainWindow::onRefreshClicked);
    connect(m_downloadButton, &QPushButton::clicked, this, &MainWindow::onDownloadClicked);
    connect(m_cancelButton, &QPushButton::clicked, this, &MainWindow::onCancelClicked);
    connect(m_fileList, &QListWidget::itemDoubleClicked, this,
            [this](QListWidgetItem*) { onDownloadClicked(); });
    connect(m_fileList, &QListWidget::itemSelectionChanged, this, &MainWindow::updateActions);
}

void MainWindow::onStartClicked() {
    const QString ip = m_trackerIp->text().trimmed();
    if (ip.isEmpty()) {
        QMessageBox::warning(this, "Missing tracker IP", "Enter the tracker IP address.");
        return;
    }

    m_startButton->setEnabled(false);
    m_stopButton->setEnabled(false);
    appendLog(QString("Connecting to tracker %1:%2...").arg(ip).arg(m_trackerPort->value()));

    QMetaObject::invokeMethod(
        m_worker, "start", Qt::QueuedConnection,
        Q_ARG(QString, ip), Q_ARG(int, m_trackerPort->value()),
        Q_ARG(int, m_localPort->value()), Q_ARG(QString, m_announceIp->text().trimmed()));
}

void MainWindow::onStopClicked() {
    m_stopButton->setEnabled(false);
    QMetaObject::invokeMethod(m_worker, "stop", Qt::QueuedConnection);
}

void MainWindow::onBrowseShare() {
   // const QString path = QFileDialog::getOpenFileName(this, "Select a file to share");
    QString filePath = QFileDialog::getOpenFileName(
        this,
        "Select a file",
        "",
        "All Files (*)"
    );
    // onRefreshClicked();

    if (!filePath.isEmpty()) {
        m_sharePath->setText(filePath);
        QMetaObject::invokeMethod(m_worker, "share", Qt::QueuedConnection, Q_ARG(QString, filePath));
        onRefreshClicked();
        updateActions();
    }
}

void MainWindow::onShareClicked() {
    const QString path = m_sharePath->text().trimmed();
    if (path.isEmpty()) {
        QMessageBox::warning(this, "No file selected", "Choose a file to share.");
        return;
    }
    QMetaObject::invokeMethod(m_worker, "share", Qt::QueuedConnection, Q_ARG(QString, path));
}

void MainWindow::onRefreshClicked() {
    QMetaObject::invokeMethod(m_worker, "refresh", Qt::QueuedConnection);
}

void MainWindow::onDownloadClicked() {
    QListWidgetItem* item = m_fileList->currentItem();
    if (!item) {
        QMessageBox::information(this, "No selection", "Select a file from the list first.");
        return;
    }

    const QString name = item->text(); //dispaly name (file path)
    const QString suggested = QDir::home().filePath(QFileInfo(name).fileName());
    const QString savePath =
        QFileDialog::getSaveFileName(this, "Save file as", suggested);
    if (savePath.isEmpty()) {
        return;
    }
    qDebug() << "file name passed is: " << name;
    QMetaObject::invokeMethod(m_worker, "download", Qt::QueuedConnection,
                              Q_ARG(QString, name), Q_ARG(QString, savePath));
}

void MainWindow::onCancelClicked() {
    appendLog("Requesting cancellation...");
    m_worker->requestCancel();
}

void MainWindow::onStarted(bool ok, const QString& message) {
    appendLog(message);
    statusBar()->showMessage(message, 5000);
    setConnected(ok);
}

void MainWindow::onStatus(const QString& message) {
    appendLog(message);
}

void MainWindow::onFileList(const QStringList& files) {
    m_fileList->clear();
    m_fileList->addItems(files);
    if (files.isEmpty()) {
        appendLog("No files available on tracker.");
    } else {
        appendLog(QString("%1 file(s) available.").arg(files.size()));
    }
    updateActions();
}

void MainWindow::onProgress(qint64 done, qint64 total) {
    if (total > 0) {
        int percent = static_cast<int>((done * 100) / total);
        if (percent > 100) percent = 100;
        m_progress->setRange(0, 100);
        m_progress->setValue(percent);
        m_progressLabel->setText(
            QString("%1 / %2 bytes (%3%)").arg(done).arg(total).arg(percent));
    } else {
        m_progress->setRange(0, 0);
        m_progressLabel->setText(QString("%1 bytes").arg(done));
    }
}

void MainWindow::onBusyChanged(bool busy) {
    m_busy = busy;
    updateActions();
}

void MainWindow::onDownloadActive(bool active) {
    m_downloading = active;
    if (active) {
        m_progress->setRange(0, 100);
        m_progress->setValue(0);
        m_progressLabel->setText("Starting download...");
    } else {
        m_progress->setRange(0, 100);
    }
    updateActions();
}

void MainWindow::onError(const QString& message) {
    appendLog("Error: " + message);
    statusBar()->showMessage(message, 7000);
}

void MainWindow::setConnected(bool connected) {
    m_connected = connected;
    updateActions();
}

void MainWindow::updateActions() {
    const bool idle = !m_busy;
    m_startButton->setEnabled(!m_connected && idle);
    m_stopButton->setEnabled(m_connected && idle);

    const bool ready = m_connected && idle;
    m_browseButton->setEnabled(ready);
    m_shareButton->setEnabled(ready);
    m_refreshButton->setEnabled(ready);
    m_downloadButton->setEnabled(ready && m_fileList->currentItem() != nullptr);
    m_cancelButton->setEnabled(m_downloading);
}

void MainWindow::appendLog(const QString& message) {
    const QString stamp = QTime::currentTime().toString("HH:mm:ss");
    m_log->appendPlainText(QString("[%1] %2").arg(stamp, message));
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (m_worker) {
        m_worker->requestCancel();
    }

    if (m_thread && m_thread->isRunning()) {

        QMetaObject::invokeMethod(m_worker, "stop", Qt::BlockingQueuedConnection);
        m_thread->quit();
        m_thread->wait(5000);
    }

    QMainWindow::closeEvent(event);
}
