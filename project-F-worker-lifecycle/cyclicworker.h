#pragma once

#include <QObject>
#include <QMutex>
#include <QWaitCondition>
#include <QString>
#include <atomic>

// CyclicWorker simulates an incremental step-by-step processing job (e.g. a
// pipeline that "processes" a stream of data one chunk at a time, like a
// sequence of frames in a vision system). Its full lifecycle is the one
// discussed in Module 4: Idle -> Running -> Paused -> Running -> Stopping -> Stopped.
class CyclicWorker : public QObject {
    Q_OBJECT

public:
    explicit CyclicWorker(QObject *parent = nullptr);

    // Invokable methods (not wired to any dedicated connect()): meant to be
    // called with QMetaObject::invokeMethod from the GUI thread, as
    // explained in the module's second article.
    Q_INVOKABLE void setInterval(int milliseconds);
    Q_INVOKABLE int currentStep() const;

    int totalSteps() const { return TOTAL_STEPS; }

    // NOT slots, on purpose: these are ordinary public methods, meant to be
    // called DIRECTLY from the GUI thread -- exactly like the shared
    // buffer's produce()/consume()/close() in Module 2. The reason is
    // identical: while start() is blocked inside QWaitCondition::wait()
    // (worker paused), THIS thread's event loop is not running at all, so
    // a queued signal or a connect() to one of its slots would NEVER be
    // delivered -- it would sit in the queue forever, exactly like an
    // unprocessed deleteLater(). These are safe to call directly from
    // another thread only because every line they touch is protected by
    // their own QMutex or is atomic: it's the object's own internal
    // synchronization that guarantees safety, not the signal/slot
    // meta-machinery.
    void pause();
    void resume();
    void stop();

public slots:
    // start(), on the other hand, MUST go through Qt's event mechanism (a
    // queued connect() from the GUI): it's the only way to make it really
    // execute on the thread managed by the QThread, not on the caller's.
    void start();

signals:
    void progress(int step, int totalSteps);
    void stateChanged(const QString &state);
    void finished();

private:
    static constexpr int TOTAL_STEPS = 200;

    // Protects m_paused, m_currentStep and m_intervalMs: all read or
    // written both by the worker thread and (via invokeMethod or a direct
    // call) by the GUI thread.
    mutable QMutex m_mutex;
    QWaitCondition m_pauseCondition;

    bool m_paused = false;
    int m_currentStep = 0;
    int m_intervalMs = 40;

    // Cooperative cancellation flag: atomic because it's written by the GUI
    // thread and read in a loop by the worker thread -- it needs the
    // cross-core visibility guarantee discussed in the module, not just the
    // absence of single-bit corruption.
    std::atomic<bool> m_stop{false};
};
