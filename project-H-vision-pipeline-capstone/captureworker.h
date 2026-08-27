#pragma once
#include <QObject>
#include "framebuffer.h"
#include "pipelinestate.h"

// Persistent worker (Module 1's pattern: moveToThread, never a QThread
// subclass) that simulates a camera: generates synthetic frames at regular
// intervals and inserts them into the shared buffer. It stops when the
// cancellation flag is raised, or when produce() returns false (buffer
// closed by someone else in the meantime).
class CaptureWorker : public QObject {
    Q_OBJECT

public:
    explicit CaptureWorker(FrameBuffer *buffer, CancellationFlag *flag,
                            int width, int height, int intervalMs,
                            int targetFrameCount, QObject *parent = nullptr);

public slots:
    void start();

signals:
    void frameCaptured(int frameNumber);
    void captureFinished(int totalFramesProduced);

private:
    QImage generateSyntheticFrame(int frameNumber) const;

    FrameBuffer *m_buffer;
    CancellationFlag *m_flag;
    int m_width;
    int m_height;
    int m_intervalMs;
    int m_targetFrameCount;
};
