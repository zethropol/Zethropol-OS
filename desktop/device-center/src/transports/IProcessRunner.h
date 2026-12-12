#pragma once

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <functional>

namespace zethropol::devicecenter {

struct ProcessRunResult {
    bool started = false;
    bool timedOut = false;
    bool cancelled = false;
    int exitCode = -1;
    QString stdOut;
    QString stdErr;
    QString errorString;
};

/// Injectable asynchronous process runner so adapters never block the UI thread
/// and can be unit-tested deterministically without invoking live system tools.
class IProcessRunner : public QObject {
    Q_OBJECT

public:
    using Callback = std::function<void(const ProcessRunResult &)>;

    explicit IProcessRunner(QObject *parent = nullptr) : QObject(parent) {}
    ~IProcessRunner() override = default;

    virtual QString findExecutable(const QString &name) const = 0;
    virtual bool isRunning() const = 0;
    virtual void runAsync(const QString &program,
                          const QStringList &arguments,
                          int timeoutMs,
                          Callback callback) = 0;
    virtual void cancel() = 0;
};

class SystemProcessRunner final : public IProcessRunner {
    Q_OBJECT

public:
    explicit SystemProcessRunner(QObject *parent = nullptr);
    ~SystemProcessRunner() override;

    QString findExecutable(const QString &name) const override;
    bool isRunning() const override;
    void runAsync(const QString &program,
                  const QStringList &arguments,
                  int timeoutMs,
                  Callback callback) override;
    void cancel() override;

private:
    void finishCurrent(const ProcessRunResult &result);

    QPointer<QProcess> m_process;
    QTimer *m_timer = nullptr;
    Callback m_callback;
    bool m_timedOut = false;
    bool m_cancelled = false;
};

} // namespace zethropol::devicecenter
