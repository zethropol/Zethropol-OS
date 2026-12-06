#pragma once

#include <QObject>
#include <QProcess>
#include <QProcessEnvironment>

namespace zethropol::zepica {

enum class ProcessOwnerState {
    Starting,
    Running,
    Terminating,
    Killing,
    Quarantined,
    Exited,
    Reaped,
    CleanedUp
};

class ProcessExecutionOwner final : public QObject {
    Q_OBJECT
public:
    explicit ProcessExecutionOwner(const QString &workingDirectory,
                                   const QProcessEnvironment &environment,
                                   QObject *parent = nullptr);
    ~ProcessExecutionOwner() override;

    void start(const QString &program, const QStringList &arguments);
    void terminateProcess();
    void killProcess();
    void markQuarantined();

signals:
    void stateChanged(zethropol::zepica::ProcessOwnerState state);
    void started(qint64 pid);
    void stdoutReady(const QByteArray &data);
    void stderrReady(const QByteArray &data);
    void failed(const QString &error);
    void finished(int exitCode, QProcess::ExitStatus status);
    void reaped();
    void cleanedUp();
    // Emitted on the owner thread right after the QProcess QObject is destroyed.
    void processDestroyed();

private slots:
    void startOnOwnerThread(const QString &program, const QStringList &arguments);
    void terminateOnOwnerThread();
    void killOnOwnerThread();
    void quarantineOnOwnerThread();
    void teardownOnOwnerThread();

private:
    void setState(ProcessOwnerState state);

    // Owner does NOT own a QThread; the supervisor does. Owner is created and destroyed on its
    // affinity thread and never calls QThread::wait().
    bool m_teardownDone = false;
    QProcess *m_process = nullptr;
    QString m_workingDirectory;
    QProcessEnvironment m_environment;
};

} // namespace zethropol::zepica

Q_DECLARE_METATYPE(zethropol::zepica::ProcessOwnerState)
