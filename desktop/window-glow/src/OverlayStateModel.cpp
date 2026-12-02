#include "OverlayStateModel.h"

#include <QDir>
#include <QFileInfo>

namespace zethropol::windowglow {

OverlayStateModel::OverlayStateModel(const QString &configDir, QObject *parent)
    : QObject(parent)
    , m_store(configDir)
{
    m_windowState.hasActiveWindow = false;
    m_store.load(&m_config, nullptr);
    ensureWatchPaths();

    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &) {
        reloadConfig();
    });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &) {
        reloadConfig();
    });

    recompute();
}

void OverlayStateModel::ensureWatchPaths()
{
    const QString dirPath = m_store.configDir();
    if (QDir(dirPath).exists() && !m_watcher.directories().contains(dirPath)) {
        m_watcher.addPath(dirPath);
    }
    const QString filePath = m_store.configFilePath();
    if (QFileInfo::exists(filePath) && !m_watcher.files().contains(filePath)) {
        m_watcher.addPath(filePath);
    }
}

void OverlayStateModel::setScreenSize(int width, int height)
{
    if (width > 0 && height > 0) {
        m_windowState.screenWidth = width;
        m_windowState.screenHeight = height;
        recompute();
    }
}

void OverlayStateModel::updateActiveWindow(int x, int y, int width, int height,
                                           bool isFullscreen, bool isMinimized, bool isExcluded)
{
    m_windowX = x;
    m_windowY = y;
    m_windowState.hasActiveWindow = (width > 0 && height > 0);
    m_windowState.windowWidth = width;
    m_windowState.windowHeight = height;
    m_windowState.isFullscreen = isFullscreen;
    m_windowState.isMinimized = isMinimized;
    m_windowState.isDesktopOrDock = isExcluded;
    recompute();
}

void OverlayStateModel::updateActiveWindow(double x, double y, double width, double height,
                                           bool isFullscreen, bool isMinimized, bool isExcluded)
{
    updateActiveWindow(qRound(x), qRound(y), qRound(width), qRound(height),
                       isFullscreen, isMinimized, isExcluded);
}

void OverlayStateModel::clearActiveWindow()
{
    m_windowState.hasActiveWindow = false;
    recompute();
}

void OverlayStateModel::reloadConfig()
{
    WindowGlowConfig loaded;
    if (m_store.load(&loaded, nullptr)) {
        m_config = loaded;
    }
    ensureWatchPaths();
    recompute();
}

void OverlayStateModel::recompute()
{
    m_effective = evaluateWindowGlow(m_config, m_windowState);
    emit stateChanged();
}

} // namespace zethropol::windowglow
