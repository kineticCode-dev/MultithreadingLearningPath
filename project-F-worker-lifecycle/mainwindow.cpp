#include "mainwindow.h"

#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QMetaObject>
#include <QDateTime>
#include <QFont>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle("Project F - Worker lifecycle: start, pause, resume, stop");
    resize(560, 620);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);

    m_stateLabel = new QLabel("State: Idle", central);
    QFont stateFont = m_stateLabel->font();
    stateFont.setBold(true);
    stateFont.setPointSize(stateFont.pointSize() + 2);
    m_stateLabel->setFont(stateFont);
    layout->addWidget(m_stateLabel);

    m_progressBar = new QProgressBar(central);
    m_progressBar->setRange(0, 100);
    layout->addWidget(m_progressBar);

    auto *buttonRow = new QHBoxLayout();
    m_startButton = new QPushButton("Start", central);
    m_pauseButton = new QPushButton("Pause", central);
    m_resumeButton = new QPushButton("Resume", central);
    m_stopButton = new QPushButton("Stop", central);
    buttonRow->addWidget(m_startButton);
    buttonRow->addWidget(m_pauseButton);
    buttonRow->addWidget(m_resumeButton);
    buttonRow->addWidget(m_stopButton);
    layout->addLayout(buttonRow);

    m_pauseButton->setEnabled(false);
    m_resumeButton->setEnabled(false);
    m_stopButton->setEnabled(false);

    // --- Panel dedicated to QMetaObject::invokeMethod -------------------
    auto *invokeGroup = new QGroupBox("QMetaObject::invokeMethod (no dedicated connect)", central);
    auto *invokeLayout = new QVBoxLayout(invokeGroup);

    auto *speedRow = new QHBoxLayout();
    speedRow->addWidget(new QLabel("Interval between steps (ms):", invokeGroup));
    m_speedSpinBox = new QSpinBox(invokeGroup);
    m_speedSpinBox->setRange(0, 2000);
    m_speedSpinBox->setValue(40);
    m_speedSpinBox->setSingleStep(10);
    speedRow->addWidget(m_speedSpinBox);
    m_applySpeedButton = new QPushButton("Apply (invokeMethod Queued)", invokeGroup);
    speedRow->addWidget(m_applySpeedButton);
    invokeLayout->addLayout(speedRow);

    auto *queryRow = new QHBoxLayout();
    m_queryButton = new QPushButton("Query step (invokeMethod BlockingQueued)", invokeGroup);
    queryRow->addWidget(m_queryButton);
    m_queryResultLabel = new QLabel("(never queried)", invokeGroup);
    queryRow->addWidget(m_queryResultLabel);
    invokeLayout->addLayout(queryRow);

    layout->addWidget(invokeGroup);

    layout->addWidget(new QLabel("Log:", central));
    m_log = new QListWidget(central);
    layout->addWidget(m_log);

    setCentralWidget(central);

    // --- Setting up the persistent worker thread ---------------------
    m_thread = new QThread(this);
    m_worker = new CyclicWorker();   // NO parent: moveToThread() requires it
    m_worker->moveToThread(m_thread);

    // Note: unlike Modules 1 and 2, here we do NOT connect QThread::started
    // directly to start(): the worker must stay idle (its event loop is
    // already running and ready to receive commands) until the user really
    // presses "Start".
    connect(this, &MainWindow::requestStart, m_worker, &CyclicWorker::start);

    connect(m_worker, &CyclicWorker::progress, this, &MainWindow::updateProgress);
    connect(m_worker, &CyclicWorker::stateChanged, this, &MainWindow::updateState);
    connect(m_worker, &CyclicWorker::finished, this, &MainWindow::onFinished);

    connect(m_startButton, &QPushButton::clicked, this, &MainWindow::onStartClicked);
    connect(m_pauseButton, &QPushButton::clicked, this, &MainWindow::onPauseClicked);
    connect(m_resumeButton, &QPushButton::clicked, this, &MainWindow::onResumeClicked);
    connect(m_stopButton, &QPushButton::clicked, this, &MainWindow::onStopClicked);
    connect(m_applySpeedButton, &QPushButton::clicked, this, &MainWindow::onApplySpeedClicked);
    connect(m_queryButton, &QPushButton::clicked, this, &MainWindow::onQueryProgressClicked);

    m_thread->start();
}

MainWindow::~MainWindow() {
    // Same discipline as Module 2: before quit()+wait(), we must be SURE
    // the worker never stays asleep inside its own QWaitCondition. stop()
    // is a direct call (see cyclicworker.h) precisely because it only
    // touches internally protected state (atomic m_stop, m_mutex +
    // m_pauseCondition) -- and that's what makes it safe to invoke here
    // even if the worker is right now stuck inside wait(): a queued signal
    // to the worker, at that same instant, would never be delivered,
    // because its event loop isn't running at all while it's blocked there.
    m_worker->stop();

    m_thread->quit();
    m_thread->wait();

    delete m_worker;
}

void MainWindow::onStartClicked() {
    m_startButton->setEnabled(false);
    m_pauseButton->setEnabled(true);
    m_stopButton->setEnabled(true);
    m_progressBar->setValue(0);
    log("Start requested from the GUI (Queued signal/slot: start() must run on the worker thread).");
    emit requestStart();
}

void MainWindow::onPauseClicked() {
    m_pauseButton->setEnabled(false);
    m_resumeButton->setEnabled(true);
    log("Pause requested from the GUI (direct call to pause()).");
    m_worker->pause();
}

void MainWindow::onResumeClicked() {
    m_resumeButton->setEnabled(false);
    m_pauseButton->setEnabled(true);
    log("Resume requested from the GUI (direct call to resume(): wakes the wait condition).");
    m_worker->resume();
}

void MainWindow::onStopClicked() {
    m_pauseButton->setEnabled(false);
    m_resumeButton->setEnabled(false);
    m_stopButton->setEnabled(false);
    log("Stop requested from the GUI (direct call to stop(): works even if the worker is paused).");
    m_worker->stop();
}

void MainWindow::onApplySpeedClicked() {
    // Demonstration of QMetaObject::invokeMethod in Queued mode: no
    // dedicated connect() exists for setInterval(), yet the call safely
    // reaches the worker thread, marshalled through its event queue -- it's
    // fire-and-forget, we don't wait for confirmation.
    int value = m_speedSpinBox->value();
    QMetaObject::invokeMethod(m_worker, "setInterval", Qt::QueuedConnection,
                               Q_ARG(int, value));
    log(QString("invokeMethod QUEUED: setInterval(%1) sent to the worker.").arg(value));
}

void MainWindow::onQueryProgressClicked() {
    // Demonstration of the BlockingQueuedConnection variant with
    // Q_RETURN_ARG: here the GUI thread WAITS for the worker to execute
    // currentStep() and actually return a value, before proceeding. Safe
    // because the caller (GUI) and the receiver (worker) are certainly two
    // different threads in this program -- the same call towards its own
    // thread would block forever.
    int value = -1;
    QMetaObject::invokeMethod(m_worker, "currentStep", Qt::BlockingQueuedConnection,
                               Q_RETURN_ARG(int, value));
    m_queryResultLabel->setText(QString("current step: %1 / %2").arg(value).arg(m_worker->totalSteps()));
    log(QString("invokeMethod BLOCKING: currentStep() replied %1.").arg(value));
}

void MainWindow::updateProgress(int step, int totalSteps) {
    int percentage = static_cast<int>((step * 100LL) / totalSteps);
    m_progressBar->setValue(percentage);
}

void MainWindow::updateState(const QString &state) {
    m_stateLabel->setText("State: " + state);
    log("New state: " + state);
}

void MainWindow::onFinished() {
    m_pauseButton->setEnabled(false);
    m_resumeButton->setEnabled(false);
    m_stopButton->setEnabled(false);
    log("Worker finished: the loop exited its cycle cleanly.");
}

void MainWindow::log(const QString &message) {
    QString stamp = QDateTime::currentDateTime().toString("HH:mm:ss.zzz");
    m_log->addItem(QString("[%1] %2").arg(stamp, message));
    m_log->scrollToBottom();
}
