// Zethropol OS KWin 6 Geometry Bridge Script
// Sends active window geometry and fullscreen/minimized state over session D-Bus
// to zethropol-window-glow-daemon (org.zethropol.WindowGlow /WindowGlow).

let currentWindow = null;

function isExcluded(win) {
    if (!win) return true;
    if (win.desktopWindow || win.dock || win.splash || win.popupWindow || win.tooltip) {
        return true;
    }
    const cls = String(win.resourceClass || "").toLowerCase();
    if (cls.indexOf("zethropol-window-glow-daemon") !== -1) {
        return true;
    }
    return false;
}

function sendGeometry(win) {
    try {
        if (!win) {
            callDBus("org.zethropol.WindowGlow", "/WindowGlow", "org.zethropol.WindowGlow", "clearActiveWindow");
            return;
        }
        const g = win.frameGeometry;
        const x = Math.round(g ? g.x : win.x);
        const y = Math.round(g ? g.y : win.y);
        const w = Math.round(g ? g.width : win.width);
        const h = Math.round(g ? g.height : win.height);
        callDBus(
            "org.zethropol.WindowGlow",
            "/WindowGlow",
            "org.zethropol.WindowGlow",
            "updateActiveWindow",
            x, y, w, h,
            Boolean(win.fullScreen),
            Boolean(win.minimized),
            isExcluded(win)
        );
    } catch (e) {}
}

function onGeometryChanged() {
    if (currentWindow) {
        sendGeometry(currentWindow);
    }
}

function disconnectCurrent() {
    if (!currentWindow) return;
    try { currentWindow.frameGeometryChanged.disconnect(onGeometryChanged); } catch (e) {}
    try { currentWindow.fullScreenChanged.disconnect(onGeometryChanged); } catch (e) {}
    try { currentWindow.minimizedChanged.disconnect(onGeometryChanged); } catch (e) {}
    try { currentWindow.closed.disconnect(onClosed); } catch (e) {}
    currentWindow = null;
}

function onClosed() {
    disconnectCurrent();
    sendGeometry(null);
}

function attachWindow(win) {
    disconnectCurrent();
    currentWindow = win;
    if (!win) {
        sendGeometry(null);
        return;
    }
    try { win.frameGeometryChanged.connect(onGeometryChanged); } catch (e) {}
    try { win.fullScreenChanged.connect(onGeometryChanged); } catch (e) {}
    try { win.minimizedChanged.connect(onGeometryChanged); } catch (e) {}
    try { win.closed.connect(onClosed); } catch (e) {}
    sendGeometry(win);
}

workspace.windowActivated.connect(attachWindow);
if (workspace.activeWindow) {
    attachWindow(workspace.activeWindow);
}
