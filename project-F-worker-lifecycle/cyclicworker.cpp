#include "cyclicworker.h"

#include <QThread>
#include <QCoreApplication>
#include <algorithm>

CyclicWorker::CyclicWorker(QObject *parent) : QObject(parent) {}

void CyclicWorker::start() {
    emit stateChanged("Running");

    for (int step = 1; step <= TOTAL_STEPS; ++step) {
        if (m_stop.load()) break;

        // Pause checkpoint: if we're paused, we go to sleep here, releasing
        // the mutex, until resume() (wakeOne) or stop() (wakeAll) wakes us
        // up. The while, not an if, re-checks the condition on wake-up --
        // the same discipline seen with QWaitCondition in Module 2.
        {
            QMutexLocker locker(&m_mutex);
            while (m_paused && !m_stop.load()) {
                m_pauseCondition.wait(&m_mutex);
            }
        }
        if (m_stop.load()) break;

        // The actual "work" of this step: a small CPU-bound computation, so
        // that every step has a real, measurable cost -- not just a counter
        // advancing for nothing, consistent with the "step-by-step
        // processing" thread running through the whole course.
        volatile long long accumulator = 0;
        for (int i = 0; i < 200000; ++i) {
            accumulator += i % 7;
        }

        int waitMs;
        {
            QMutexLocker locker(&m_mutex);
            m_currentStep = step;
            waitMs = m_intervalMs;
        }

        emit progress(step, TOTAL_STEPS);
        QThread::msleep(static_cast<unsigned long>(waitMs));

        // This call is what makes the QMetaObject::invokeMethod demo in the
        // window possible: start() is a single, long slot that occupies the
        // thread for the whole duration of the loop -- until it returns,
        // THIS thread's event loop processes no queued event at all,
        // including a queued invokeMethod, and a BlockingQueuedConnection
        // would hang until the loop finishes. processEvents() here manually
        // "pumps" the queue, giving setInterval() and currentStep() a
        // chance to run between one step and the next. Note well: this
        // trick does NOT help at all during the pause below -- wait() is an
        // OS-level block, not a turn of the event loop, and no
        // processEvents() can "unblock" it from the inside. This is exactly
        // why pause()/resume()/stop() are direct calls and do not go
        // through here.
        QCoreApplication::processEvents();
    }

    emit stateChanged(m_stop.load() ? "Stopped" : "Completed");
    emit finished();
}

void CyclicWorker::pause() {
    {
        QMutexLocker locker(&m_mutex);
        m_paused = true;
    }
    emit stateChanged("Paused");
}

void CyclicWorker::resume() {
    {
        QMutexLocker locker(&m_mutex);
        m_paused = false;
    }
    // Wakes the worker up ONLY if it was really asleep in wait(): if it
    // wasn't (for example it hadn't reached the checkpoint yet), wakeOne()
    // is simply harmless -- there's nobody to wake up.
    m_pauseCondition.wakeOne();
    emit stateChanged("Running");
}

void CyclicWorker::stop() {
    // Cooperative cancellation: we write the atomic flag, which the worker
    // will see at its next loop checkpoint.
    m_stop.store(true);

    // But if the worker is asleep RIGHT NOW inside wait() because it's
    // paused, writing m_stop alone is not enough: its start() will never
    // re-check the flag until someone wakes it up. Same trap as the shared
    // buffer's close() in Module 2 -- and the same fix: always wake up
    // whoever might be waiting, before the caller proceeds to stop the
    // QThread with quit()+wait().
    {
        QMutexLocker locker(&m_mutex);
        m_paused = false;
    }
    m_pauseCondition.wakeAll();
}

void CyclicWorker::setInterval(int milliseconds) {
    QMutexLocker locker(&m_mutex);
    m_intervalMs = std::clamp(milliseconds, 0, 2000);
}

int CyclicWorker::currentStep() const {
    QMutexLocker locker(&m_mutex);
    return m_currentStep;
}
