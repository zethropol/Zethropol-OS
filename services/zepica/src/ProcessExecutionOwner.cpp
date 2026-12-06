#include "ProcessExecutionOwner.h"
#include <QThread>

namespace zethropol::zepica {

ProcessExecutionOwner::ProcessExecutionOwner(const QString &workingDirectory,
                                             const QProcessEnvironment &environment,
                                             QObject *parent)
    : QObject(parent)
    , m_workingDirectory(workingDirectory)
    , m_environment(environment)
{
    qRegisterMetaType<ProcessOwnerState>();
}

ProcessExecutionOwner::~ProcessExecutionOwner()
{
    // Runs on the owner's affinity thread. Safety net only: the normal path destroys the
    // QProcess in teardownOnOwnerThread(). Never waits on any QThread (deadlock regression guard).
    if (m_process) {
        m_process->disconnect(this);
        if (m_process->state() != QProcess::NotRunning) {
            m_process->kill();
            m_process->waitForFinished();
        }
        delete m_process;
        m_process = nullptr;
    }
}

void ProcessExecutionOwner::start(const QString &program, const QStringList &arguments)
{
    QMetaObject::invokeMethod(this, [this, program, arguments]() {
        startOnOwnerThread(program, arguments);
    }, Qt::QueuedConnection);
}

void ProcessExecutionOwner::terminateProcess()
{
    QMetaObject::invokeMethod(this, &ProcessExecutionOwner::terminateOnOwnerThread, Qt::QueuedConnection);
}

void ProcessExecutionOwner::killProcess()
{
    QMetaObject::invokeMethod(this, &ProcessExecutionOwner::killOnOwnerThread, Qt::QueuedConnection);
}

void ProcessExecutionOwner::markQuarantined()
{
    QMetaObject::invokeMethod(this, &ProcessExecutionOwner::quarantineOnOwnerThread, Qt::QueuedConnection);
}

void ProcessExecutionOwner::setState(ProcessOwnerState state)
{
    emit stateChanged(state);
}

void ProcessExecutionOwner::startOnOwnerThread(const QString &program, const QStringList &arguments)
{
    Q_ASSERT(QThread::currentThread() == thread());
    if (m_process || m_teardownDone) return;
    setState(ProcessOwnerState::Starting);
    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::SeparateChannels);
    m_process->setWorkingDirectory(m_workingDirectory);
    m_process->setProcessEnvironment(m_environment);
    connect(m_process, &QProcess::started, this, [this]() {
        setState(ProcessOwnerState::Running);
        emit started(m_process->processId());
    });
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this]() {
        emit stdoutReady(m_process->readAllStandardOutput());
    });
    connect(m_process, &QProcess::readyReadStandardError, this, [this]() {
        emit stderrReady(m_process->readAllStandardError());
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            emit failed(m_process->errorString());
            QMetaObject::invokeMethod(this, &ProcessExecutionOwner::teardownOnOwnerThread, Qt::QueuedConnection);
        }
    });
    connect(m_process, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus status) {
        emit stdoutReady(m_process->readAllStandardOutput());
        emit stderrReady(m_process->readAllStandardError());
        setState(ProcessOwnerState::Exited);
        emit finished(exitCode, status);
        setState(ProcessOwnerState::Reaped);
        emit reaped();
        setState(ProcessOwnerState::CleanedUp);
        emit cleanedUp();
        QMetaObject::invokeMethod(this, &ProcessExecutionOwner::teardownOnOwnerThread, Qt::QueuedConnection);
    });
    m_process->start(program, arguments, QIODevice::ReadOnly);
}

void ProcessExecutionOwner::teardownOnOwnerThread()
{
    // Idempotent: duplicate callbacks are harmless.
    if (m_teardownDone) return;
    m_teardownDone = true;
    if (m_process) {
        QProcess *proc = m_process;
        m_process = nullptr;
        proc->disconnect(this);
        if (proc->state() != QProcess::NotRunning) {
            proc->kill();
            proc->waitForFinished();
        }
        // Child is gone: destroy QProcess explicitly on the owner thread and observe it.
        connect(proc, &QObject::destroyed, this, [this]() { emit processDestroyed(); }, Qt::DirectConnection);
        delete proc;
    }
    // Owner destroyed -> (supervisor's direct connection) QThread::quit().
    deleteLater();
}

void ProcessExecutionOwner::terminateOnOwnerThread()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        setState(ProcessOwnerState::Terminating);
        m_process->terminate();
    }
}

void ProcessExecutionOwner::killOnOwnerThread()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        setState(ProcessOwnerState::Killing);
        m_process->kill();
    }
}

void ProcessExecutionOwner::quarantineOnOwnerThread()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        setState(ProcessOwnerState::Quarantined);
    }
}

} // namespace zethropol::zepica
