#pragma once
#include <QMainWindow>
#include <QThread>
#include <QThreadPool>
#include <QProgressBar>
#include <QListWidget>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QFutureWatcher>

#include "framebuffer.h"
#include "captureworker.h"
#include "frameworkertask.h"
#include "pipelinestate.h"

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void onStartClicked();
    void onStopClicked();

    void updateBufferOccupancy(int occupancy, int capacity);
    void onFrameCaptured(int frameNumber);
    void onCaptureFinished(int totalProduced);
    void onFrameProcessed(int workerId, int frameNumber, qint64 msElapsed);
    void onFrameError(int workerId, int frameNumber, QString message);
    void onPipelineFullyStopped();

private:
    void startShutdownSequence(const QString &reason, bool earlyCancellation);
    void logStatus(const QString &text);
    void logError(const QString &text);
    void updateCounters();
    void setControlsRunning(bool running);

    // --- Widgets ---
    QSpinBox *m_targetFrameSpinBox;
    QSpinBox *m_workerCountSpinBox;
    QPushButton *m_startButton;
    QPushButton *m_stopButton;
    QProgressBar *m_bufferOccupancyBar;
    QProgressBar *m_progressBar;
    QLabel *m_countersLabel;
    QListWidget *m_log;

    // --- Pipeline state ---
    FrameBuffer *m_buffer = nullptr;
    CancellationFlag m_flag;

    QThread *m_captureThread = nullptr;
    CaptureWorker *m_capture = nullptr;

    QThreadPool *m_pool;
    QFutureWatcher<void> *m_stopWatcher = nullptr;

    int m_captured = 0;
    int m_processed = 0;
    int m_errorCount = 0;
    int m_target = 0;

    bool m_running = false;
    bool m_stopInProgress = false;

    static constexpr int BUFFER_CAPACITY = 5;
    static constexpr int FRAME_WIDTH = 256;
    static constexpr int FRAME_HEIGHT = 192;
    static constexpr int CAPTURE_INTERVAL_MS = 90;
};
