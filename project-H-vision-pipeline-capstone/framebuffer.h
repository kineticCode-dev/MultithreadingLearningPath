#pragma once
#include <QObject>
#include <QMutex>
#include <QWaitCondition>
#include <QQueue>
#include <QImage>

// Bounded buffer for simulated frames (the shared-buffer pattern from
// Module 2, rewritten here for the pipeline: same QMutex + two
// QWaitCondition discipline, adapted to carry QImage instead of ints).
//
// produce()/consume() are NOT slots: they are ordinary methods meant to be
// called directly from different threads, internally protected by the
// mutex. close() is the only safe way to wake up anyone blocked in wait()
// and let both the producer and the consumers terminate cleanly.
class FrameBuffer : public QObject {
    Q_OBJECT

public:
    explicit FrameBuffer(int capacity, QObject *parent = nullptr);

    // Inserts a frame; blocks the caller if the buffer is full.
    // Returns false if the buffer has been closed (nothing was inserted).
    bool produce(const QImage &frame, int frameNumber);

    // Pulls a frame; blocks the caller if the buffer is empty.
    // Returns false ONLY when the buffer is closed AND empty: if it's
    // closed but still holds frames, it keeps returning them one at a time
    // -- closing the buffer never discards data already produced.
    bool consume(QImage &frameOut, int &frameNumberOut);

    // Signals that no more frames will arrive and wakes up anyone waiting
    // (the producer on a full buffer, the consumers on an empty one).
    void close();

    int capacity() const { return m_capacity; }

signals:
    void occupancyChanged(int occupancy, int capacity);

private:
    mutable QMutex m_mutex;
    QWaitCondition m_notFull;
    QWaitCondition m_notEmpty;

    struct Entry { QImage frame; int number; };
    QQueue<Entry> m_queue;
    int m_capacity;
    bool m_closed = false;
};
