// Zethropol OS KWin 6 Geometry Bridge Script
// Sends active window geometry and fullscreen/minimized state over session D-Bus
// to zethropol-window-glow-daemon (org.zethropol.WindowGlow /WindowGlow).

var currentWindow = null;
var lastPayloadKey = "";

function isExcluded(win) {
    if (!win) return true;
    if (win.desktopWindow || win.dock || win.splash || win.popupWindow || win.tooltip
        || win.notification || win.onScreenDisplay || win.criticalNotification) {
        return true;
    }
    var cls = String(win.resourceClass || "").toLowerCase();
    if (cls.indexOf("zethropol-window-glow-daemon") !== -1) {
        return true;
    }
    return false;
}

function sendGeometry(win) {
    try {
        if (!win) {
            if (lastPayloadKey === "CLEAR") return;
            lastPayloadKey = "CLEAR";
            callDBus("org.zethropol.WindowGlow", "/WindowGlow", "org.zethropol.WindowGlow", "clearActiveWindow");
            return;
        }
        var g = win.frameGeometry;
        var x = Math.round(g ? g.x : win.x);
        var y = Math.round(g ? g.y : win.y);
        var w = Math.round(g ? g.width : win.width);
        var h = Math.round(g ? g.height : win.height);
        var fs = Boolean(win.fullScreen);
        var min = Boolean(win.minimized);
        var excl = isExcluded(win);
        var key = x + "," + y + "," + w + "," + h + "," + fs + "," + min + "," + excl;
        if (key === lastPayloadKey) return;
        lastPayloadKey = key;
        callDBus(
            "org.zethropol.WindowGlow",
            "/WindowGlow",
            "org.zethropol.WindowGlow",
            "updateActiveWindow",
            x, y, w, h,
            fs,
            min,
            excl
        );
    } catch (e) {
        console.warn("zethropol_window_glow: sendGeometry failed:", e);
    }
}

function onGeometryChanged() {
    if (currentWindow) {
        sendGeometry(currentWindow);
    }
}

function disconnectCurrent() {
    if (!currentWindow) return;
    try { currentWindow.frameGeometryChanged.disconnect(onGeometryChanged); } catch (e) { console.warn("zethropol_window_glow: disconnect frameGeometryChanged:", e); }
    try { currentWindow.fullScreenChanged.disconnect(onGeometryChanged); } catch (e) { console.warn("zethropol_window_glow: disconnect fullScreenChanged:", e); }
    try { currentWindow.minimizedChanged.disconnect(onGeometryChanged); } catch (e) { console.warn("zethropol_window_glow: disconnect minimizedChanged:", e); }
    try { currentWindow.closed.disconnect(onClosed); } catch (e) { console.warn("zethropol_window_glow: disconnect closed:", e); }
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
    try { win.frameGeometryChanged.connect(onGeometryChanged); } catch (e) { console.warn("zethropol_window_glow: connect frameGeometryChanged:", e); }
    try { win.fullScreenChanged.connect(onGeometryChanged); } catch (e) { console.warn("zethropol_window_glow: connect fullScreenChanged:", e); }
    try { win.minimizedChanged.connect(onGeometryChanged); } catch (e) { console.warn("zethropol_window_glow: connect minimizedChanged:", e); }
    try { win.closed.connect(onClosed); } catch (e) { console.warn("zethropol_window_glow: connect closed:", e); }
    sendGeometry(win);
}

workspace.windowActivated.connect(attachWindow);
if (workspace.activeWindow) {
    attachWindow(workspace.activeWindow);
}
