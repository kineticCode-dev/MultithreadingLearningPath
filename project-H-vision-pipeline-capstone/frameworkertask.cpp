#include "frameworkertask.h"
#include <QElapsedTimer>
#include <QThread>
#include <QRandomGenerator>
#include <stdexcept>
#include <cmath>
#include <algorithm>

FrameWorkerTask::FrameWorkerTask(int workerId, FrameBuffer *buffer, CancellationFlag *flag)
    : m_workerId(workerId), m_buffer(buffer), m_flag(flag) {
    // The QThreadPool owns this task once started with start(): it deletes
    // it automatically when run() returns for the last time.
    setAutoDelete(true);
}

QImage FrameWorkerTask::processFrame(const QImage &source, int frameNumber) const {
    // Simulated "corrupted" frames: one frame every 13 arrives with a
    // deliberate corruption marker, to exercise the error path without ever
    // crashing the pipeline (see this module's cancellation article).
    if (frameNumber > 0 && frameNumber % 13 == 0) {
        throw std::runtime_error(
            QString("frame #%1 payload invalid (simulated)").arg(frameNumber).toStdString());
    }

    const int w = source.width();
    const int h = source.height();
    QImage current = source;

    // Sobel applied FILTER_PASSES times in a row: not "the right way" to do
    // edge detection in practice (a single pass would be enough), but it
    // deterministically inflates the per-frame cost to an empirically
    // measured value that makes the buffer's backpressure visible in the
    // demo.
    for (int pass = 0; pass < FILTER_PASSES; ++pass) {
        QImage output(w, h, QImage::Format_Grayscale8);
        for (int y = 0; y < h; ++y) {
            uchar *rowOut = output.scanLine(y);
            const uchar *rowAbove = current.constScanLine(std::max(y - 1, 0));
            const uchar *rowCenter = current.constScanLine(y);
            const uchar *rowBelow = current.constScanLine(std::min(y + 1, h - 1));
            for (int x = 0; x < w; ++x) {
                int xm = std::max(x - 1, 0);
                int xp = std::min(x + 1, w - 1);

                int gx = (rowAbove[xp] + 2 * rowCenter[xp] + rowBelow[xp])
                       - (rowAbove[xm] + 2 * rowCenter[xm] + rowBelow[xm]);
                int gy = (rowBelow[xm] + 2 * rowBelow[x] + rowBelow[xp])
                       - (rowAbove[xm] + 2 * rowAbove[x] + rowAbove[xp]);

                int magnitude = static_cast<int>(std::sqrt(double(gx * gx + gy * gy)));
                rowOut[x] = static_cast<uchar>(std::clamp(magnitude, 0, 255));
            }
        }
        current = output;
    }

    return current;
}

void FrameWorkerTask::run() {
    QImage frame;
    int frameNumber = -1;

    while (m_buffer->consume(frame, frameNumber)) {
        QElapsedTimer timer;
        timer.start();

        try {
            QImage result = processFrame(frame, frameNumber);
            Q_UNUSED(result);

            // The three-pass Sobel above is the real, measurable CPU-bound
            // work; here we simulate, with an explicit wait (same spirit as
            // the Consumer in Module 2), the later stages a real vision
            // pipeline would have after edge detection (feature extraction,
            // classification) -- not implemented, to stay focused on
            // concurrency.
            int laterStagesCost = QRandomGenerator::global()->bounded(350, 450);
            QThread::msleep(laterStagesCost);

            emit frameProcessed(m_workerId, frameNumber, timer.elapsed());
        } catch (const std::exception &e) {
            // A single failed frame must never bring down this worker or
            // the rest of the pipeline: we report it and move on to the
            // next item in the buffer.
            emit frameError(m_workerId, frameNumber, QString::fromStdString(e.what()));
        }

        if (m_flag->requested()) {
            // We don't interrupt a frame already pulled halfway through (we
            // just finished it above), but we stop pulling new ones as soon
            // as possible: consistent with "drain what's already there,
            // don't queue new work after a stop" -- see this module's
            // cancellation article.
            break;
        }
    }
}
