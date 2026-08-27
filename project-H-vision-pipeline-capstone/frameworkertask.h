#pragma once
#include <QObject>
#include <QRunnable>
#include "framebuffer.h"
#include "pipelinestate.h"

// Long-lived processing task for the QThreadPool (Module 5's pattern): it
// does NOT process a single frame and finish, it stays running inside run()
// until the buffer is closed AND drained, pulling frames one after another
// with consume(). This is the design difference discussed in the module
// relative to QtConcurrent::mapped from Module 3: here the number of "units
// of work" is not known in advance (it's a continuous stream), so a fixed
// pool of persistent tasks pulling from the buffer makes more sense than a
// mapping over a finite batch.
//
// Inherits from both QObject (to emit signals towards the GUI) and
// QRunnable (to be schedulable by QThreadPool::start()).
class FrameWorkerTask : public QObject, public QRunnable {
    Q_OBJECT

public:
    FrameWorkerTask(int workerId, FrameBuffer *buffer, CancellationFlag *flag);

    void run() override;

signals:
    void frameProcessed(int workerId, int frameNumber, qint64 msElapsed);
    void frameError(int workerId, int frameNumber, QString message);

private:
    // The "real" per-frame algorithm: a Sobel-style edge detector applied
    // multiple times to simulate a realistic computational cost (a single
    // pass on such a small frame would be too fast to make the buffer's
    // backpressure visible in a demo lasting a few seconds -- see the
    // empirical calibration in the project article).
    QImage processFrame(const QImage &source, int frameNumber) const;

    int m_workerId;
    FrameBuffer *m_buffer;
    CancellationFlag *m_flag;
    static constexpr int FILTER_PASSES = 3;
};
