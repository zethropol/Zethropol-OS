#include "transports/IProcessRunner.h"

#include <QStandardPaths>

namespace zethropol::devicecenter {

SystemProcessRunner::SystemProcessRunner(QObject *parent)
    : IProcessRunner(parent)
{
    m_timer = new QTimer(this);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, [this]() {
        if (!m_process) {
            return;
        }
        m_timedOut = true;
        m_process->kill();
    });
}

SystemProcessRunner::~SystemProcessRunner()
{
    cancel();
}

QString SystemProcessRunner::findExecutable(const QString &name) const
{
    return QStandardPaths::findExecutable(name);
}

bool SystemProcessRunner::isRunning() const
{
    return m_process && m_process->state() != QProcess::NotRunning;
}

void SystemProcessRunner::runAsync(const QString &program,
                                   const QStringList &arguments,
                                   int timeoutMs,
                                   Callback callback)
{
    cancel();

    m_callback = std::move(callback);
    m_timedOut = false;
    m_cancelled = false;

    auto *proc = new QProcess(this);
    m_process = proc;

    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError err) {
        if (proc != m_process) {
            return;
        }
        if (err == QProcess::FailedToStart) {
            ProcessRunResult res;
            res.started = false;
            res.errorString = proc->errorString();
            finishCurrent(res);
        }
    });

    connect(proc, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this, [this, proc](int exitCode, QProcess::ExitStatus) {
                if (proc != m_process) {
                    return;
                }
                ProcessRunResult res;
                res.started = true;
                res.timedOut = m_timedOut;
                res.cancelled = m_cancelled;
                res.exitCode = exitCode;
                res.stdOut = QString::fromUtf8(proc->readAllStandardOutput());
                res.stdErr = QString::fromUtf8(proc->readAllStandardError());
                if (m_timedOut) {
                    res.errorString = QStringLiteral("İşlem zaman aşımına uğradı.");
                } else if (m_cancelled) {
                    res.errorString = QStringLiteral("İşlem iptal edildi.");
                }
                finishCurrent(res);
            });

    m_timer->start(qMax(50, timeoutMs));
    proc->start(program, arguments);
}

void SystemProcessRunner::cancel()
{
    if (m_timer) {
        m_timer->stop();
    }
    if (m_process) {
        m_cancelled = true;
        QProcess *proc = m_process;
        m_process = nullptr;
        proc->disconnect(this);
        if (proc->state() != QProcess::NotRunning) {
            proc->kill();
            proc->waitForFinished(500);
        }
        proc->deleteLater();
        if (m_callback) {
            Callback cb = std::move(m_callback);
            ProcessRunResult res;
            res.started = true;
            res.cancelled = true;
            res.errorString = QStringLiteral("İşlem iptal edildi.");
            cb(res);
        }
    }
}

void SystemProcessRunner::finishCurrent(const ProcessRunResult &result)
{
    if (m_timer) {
        m_timer->stop();
    }
    if (m_process) {
        QProcess *proc = m_process;
        m_process = nullptr;
        proc->disconnect(this);
        proc->deleteLater();
    }
    if (m_callback) {
        Callback cb = std::move(m_callback);
        cb(result);
    }
}

} // namespace zethropol::devicecenter
