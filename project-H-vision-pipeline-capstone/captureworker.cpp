#include "captureworker.h"
#include <QThread>
#include <QRandomGenerator>
#include <algorithm>
#include <cmath>

CaptureWorker::CaptureWorker(FrameBuffer *buffer, CancellationFlag *flag,
                              int width, int height, int intervalMs,
                              int targetFrameCount, QObject *parent)
    : QObject(parent), m_buffer(buffer), m_flag(flag),
      m_width(width), m_height(height), m_intervalMs(intervalMs),
      m_targetFrameCount(targetFrameCount) {}

// Generates a grayscale frame with a moving diagonal band (simulates a
// target crossing the field of view) plus random sensor noise -- structured
// enough to give the Sobel filter real edges to find, not just uniform
// noise.
QImage CaptureWorker::generateSyntheticFrame(int frameNumber) const {
    QImage img(m_width, m_height, QImage::Format_Grayscale8);
    auto *rng = QRandomGenerator::global();
    const int phase = (frameNumber * 4) % (m_width + m_height);

    for (int y = 0; y < m_height; ++y) {
        uchar *row = img.scanLine(y);
        for (int x = 0; x < m_width; ++x) {
            int base = 40;
            // Lighter diagonal band that shifts frame after frame.
            int bandDistance = std::abs((x + y) - phase);
            if (bandDistance < 12) base += (12 - bandDistance) * 12;
            int noise = static_cast<int>(rng->bounded(30)) - 15;
            int value = base + noise;
            row[x] = static_cast<uchar>(std::clamp(value, 0, 255));
        }
    }
    return img;
}

void CaptureWorker::start() {
    int frameNumber = 0;

    while (!m_flag->requested() && frameNumber < m_targetFrameCount) {
        QThread::msleep(m_intervalMs);

        // Re-check the flag even after the sleep: avoids producing one
        // frame too many if the stop request arrived during the wait.
        if (m_flag->requested()) break;

        QImage frame = generateSyntheticFrame(frameNumber);

        if (!m_buffer->produce(frame, frameNumber)) {
            // The buffer was closed by someone else (e.g. the user pressed
            // Stop while we were blocked here, waiting for free space): we
            // exit, there's nothing else to do.
            break;
        }

        emit frameCaptured(frameNumber);
        ++frameNumber;
    }

    emit captureFinished(frameNumber);
}
