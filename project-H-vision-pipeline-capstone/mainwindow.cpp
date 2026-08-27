#include "mainwindow.h"

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QtConcurrent/QtConcurrent>
#include <QDateTime>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle("Project H - Near-real-time frame processing pipeline");
    resize(760, 560);

    auto *central = new QWidget(this);
    auto *mainLayout = new QVBoxLayout(central);

    // --- Control panel ---
    auto *controlsGroup = new QGroupBox("Pipeline controls", central);
    auto *controlsLayout = new QFormLayout(controlsGroup);

    m_targetFrameSpinBox = new QSpinBox(controlsGroup);
    m_targetFrameSpinBox->setRange(1, 500);
    m_targetFrameSpinBox->setValue(24);
    controlsLayout->addRow("Frames to capture:", m_targetFrameSpinBox);

    m_workerCountSpinBox = new QSpinBox(controlsGroup);
    m_workerCountSpinBox->setRange(1, 8);
    m_workerCountSpinBox->setValue(2);
    controlsLayout->addRow("Parallel workers (QThreadPool):", m_workerCountSpinBox);

    auto *buttonsLayout = new QHBoxLayout();
    m_startButton = new QPushButton("Start", controlsGroup);
    m_stopButton = new QPushButton("Stop", controlsGroup);
    m_stopButton->setEnabled(false);
    buttonsLayout->addWidget(m_startButton);
    buttonsLayout->addWidget(m_stopButton);
    controlsLayout->addRow(buttonsLayout);

    mainLayout->addWidget(controlsGroup);

    // --- Real-time state ---
    auto *stateGroup = new QGroupBox("Pipeline state", central);
    auto *stateLayout = new QVBoxLayout(stateGroup);

    stateLayout->addWidget(new QLabel("Shared buffer occupancy (backpressure):", stateGroup));
    m_bufferOccupancyBar = new QProgressBar(stateGroup);
    m_bufferOccupancyBar->setRange(0, BUFFER_CAPACITY);
    stateLayout->addWidget(m_bufferOccupancyBar);

    stateLayout->addWidget(new QLabel("Processing progress:", stateGroup));
    m_progressBar = new QProgressBar(stateGroup);
    stateLayout->addWidget(m_progressBar);

    m_countersLabel = new QLabel(stateGroup);
    stateLayout->addWidget(m_countersLabel);

    mainLayout->addWidget(stateGroup);

    // --- Log ---
    mainLayout->addWidget(new QLabel("Event and error log:", central));
    m_log = new QListWidget(central);
    mainLayout->addWidget(m_log, /*stretch=*/1);

    setCentralWidget(central);

    m_pool = new QThreadPool(this);

    connect(m_startButton, &QPushButton::clicked, this, &MainWindow::onStartClicked);
    connect(m_stopButton, &QPushButton::clicked, this, &MainWindow::onStopClicked);

    updateCounters();
}

MainWindow::~MainWindow() {
    // If the window is closed while the pipeline is still active, we apply
    // the same shutdown discipline used by the Stop button, but here
    // synchronously and blocking: we're in the destructor, there's no GUI
    // event loop left to give control back to, so there's nothing left to
    // "not block". This is the only point in the program where it's correct
    // to call waitForDone() directly on the calling thread.
    if (m_running) {
        m_flag.requestStop();
        if (m_buffer) m_buffer->close();
        if (m_captureThread) {
            m_captureThread->quit();
            m_captureThread->wait();
        }
        m_pool->waitForDone();
    }
}

void MainWindow::onStartClicked() {
    if (m_running) return;

    m_captured = 0;
    m_processed = 0;
    m_errorCount = 0;
    m_target = m_targetFrameSpinBox->value();
    m_flag.reset();
    m_stopInProgress = false;

    m_bufferOccupancyBar->setValue(0);
    m_progressBar->setRange(0, m_target);
    m_progressBar->setValue(0);
    m_log->clear();

    m_buffer = new FrameBuffer(BUFFER_CAPACITY, this);
    connect(m_buffer, &FrameBuffer::occupancyChanged, this, &MainWindow::updateBufferOccupancy);

    // --- Stage 3: persistent worker pool (Module 5) ---
    const int workerCount = m_workerCountSpinBox->value();
    m_pool->setMaxThreadCount(workerCount); // must be set BEFORE start(): see the pool sizing pitfall
    for (int i = 0; i < workerCount; ++i) {
        auto *task = new FrameWorkerTask(i, m_buffer, &m_flag);
        connect(task, &FrameWorkerTask::frameProcessed, this, &MainWindow::onFrameProcessed);
        connect(task, &FrameWorkerTask::frameError, this, &MainWindow::onFrameError);
        m_pool->start(task);
    }

    // --- Stage 1: persistent capture thread (Module 1) ---
    m_captureThread = new QThread(this);
    m_capture = new CaptureWorker(m_buffer, &m_flag, FRAME_WIDTH, FRAME_HEIGHT,
                                   CAPTURE_INTERVAL_MS, m_target);
    m_capture->moveToThread(m_captureThread);
    connect(m_captureThread, &QThread::started, m_capture, &CaptureWorker::start);
    connect(m_capture, &CaptureWorker::frameCaptured, this, &MainWindow::onFrameCaptured);
    connect(m_capture, &CaptureWorker::captureFinished, this, &MainWindow::onCaptureFinished);
    m_captureThread->start();

    m_running = true;
    setControlsRunning(true);
    logStatus(QString("Pipeline started: target %1 frames, %2 workers, buffer capacity %3.")
                  .arg(m_target).arg(workerCount).arg(BUFFER_CAPACITY));
}

void MainWindow::onStopClicked() {
    startShutdownSequence("user request (Stop button)", /*earlyCancellation=*/true);
}

void MainWindow::startShutdownSequence(const QString &reason, bool earlyCancellation) {
    if (m_stopInProgress || !m_running) return;
    m_stopInProgress = true;

    logStatus(QString("Starting shutdown sequence (%1).").arg(reason));

    // Shutdown order (see this module's cancellation article). close() is
    // ALWAYS the step that really matters: it's the one that WAKES up
    // anyone blocked in a QWaitCondition -- the producer on a full buffer,
    // the consumers on an empty one -- making produce()/consume() return
    // false instead of leaving them asleep forever.
    //
    // The cooperative flag, on the other hand, is only raised on early
    // cancellation by the user: it tells the workers "you no longer need to
    // finish draining everything left in the queue, exit as soon as you're
    // done with the frame you're holding". On a NATURAL termination (target
    // frame count reached) we don't raise it at all: the workers keep
    // calling consume() until the buffer is really empty, so every frame
    // already captured still gets processed -- stopping early here would
    // throw away work already scheduled with no real urgency behind it.
    if (earlyCancellation) {
        m_flag.requestStop();
    }
    m_buffer->close();

    m_stopButton->setEnabled(false);
    m_startButton->setEnabled(false);

    // Wait for the capture thread and the pool to REALLY finish -- but not
    // on the GUI thread: waitForDone()/wait() are blocking, and blocking
    // here would freeze the window exactly like Module 0 taught us never to
    // do, even at the end of the pipeline. We use QtConcurrent::run
    // (Module 3) to move the wait off the GUI thread, and a QFutureWatcher
    // to get called back when it's done.
    auto *watcher = new QFutureWatcher<void>(this);
    m_stopWatcher = watcher;
    connect(watcher, &QFutureWatcher<void>::finished, this, &MainWindow::onPipelineFullyStopped);
    connect(watcher, &QFutureWatcher<void>::finished, watcher, &QObject::deleteLater);

    QThread *captureThread = m_captureThread;
    QThreadPool *pool = m_pool;
    QFuture<void> future = QtConcurrent::run([captureThread, pool]() {
        captureThread->quit();
        captureThread->wait();
        pool->waitForDone();
    });
    watcher->setFuture(future);
}

void MainWindow::onPipelineFullyStopped() {
    // At this point we're certain the capture thread is stopped and no pool
    // task is still running: it's safe to destroy the pipeline objects
    // without running into concurrent access.
    delete m_capture;
    m_capture = nullptr;
    delete m_captureThread;
    m_captureThread = nullptr;
    delete m_buffer;
    m_buffer = nullptr;
    m_stopWatcher = nullptr;

    m_running = false;
    m_stopInProgress = false;
    setControlsRunning(false);

    logStatus(QString("Pipeline fully stopped. Captured: %1, processed: %2, errors: %3.")
                  .arg(m_captured).arg(m_processed).arg(m_errorCount));
}

void MainWindow::updateBufferOccupancy(int occupancy, int capacity) {
    m_bufferOccupancyBar->setRange(0, capacity);
    m_bufferOccupancyBar->setValue(occupancy);
}

void MainWindow::onFrameCaptured(int frameNumber) {
    ++m_captured;
    updateCounters();
    Q_UNUSED(frameNumber);
}

void MainWindow::onCaptureFinished(int totalProduced) {
    logStatus(QString("Capture finished: %1 frames produced.").arg(totalProduced));
    // Capture can finish on its own (target reached) without the user ever
    // pressing Stop: even then the pipeline must be shut down with the
    // exact same sequence, so the workers finish draining the buffer and
    // the GUI gets notified exactly once.
    startShutdownSequence("target frame count reached", /*earlyCancellation=*/false);
}

void MainWindow::onFrameProcessed(int workerId, int frameNumber, qint64 msElapsed) {
    ++m_processed;
    updateCounters();
    m_progressBar->setValue(m_processed);
    m_log->addItem(QString("[worker %1] frame #%2 processed in %3 ms")
                        .arg(workerId).arg(frameNumber).arg(msElapsed));
    m_log->scrollToBottom();
}

void MainWindow::onFrameError(int workerId, int frameNumber, QString message) {
    ++m_errorCount;
    updateCounters();
    logError(QString("[worker %1] frame #%2 FAILED: %3").arg(workerId).arg(frameNumber).arg(message));
}

void MainWindow::logStatus(const QString &text) {
    m_log->addItem(QString("[%1] %2").arg(QDateTime::currentDateTime().toString("HH:mm:ss.zzz"), text));
    m_log->scrollToBottom();
}

void MainWindow::logError(const QString &text) {
    auto *entry = new QListWidgetItem(
        QString("[%1] %2").arg(QDateTime::currentDateTime().toString("HH:mm:ss.zzz"), text));
    entry->setForeground(Qt::red);
    m_log->addItem(entry);
    m_log->scrollToBottom();
}

void MainWindow::updateCounters() {
    m_countersLabel->setText(
        QString("Captured: %1 / %2    Processed: %3    Errors: %4")
            .arg(m_captured).arg(m_target).arg(m_processed).arg(m_errorCount));
}

void MainWindow::setControlsRunning(bool running) {
    m_startButton->setEnabled(!running);
    m_stopButton->setEnabled(running);
    m_targetFrameSpinBox->setEnabled(!running);
    m_workerCountSpinBox->setEnabled(!running);
}
