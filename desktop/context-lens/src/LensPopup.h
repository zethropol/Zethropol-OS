#pragma once

#include "ContextTypes.h"
#include <QLabel>
#include <QPoint>
#include <QPushButton>
#include <QWidget>

namespace zethropol::lens {

class LensPopup : public QWidget {
    Q_OBJECT
public:
    explicit LensPopup(QWidget *parent = nullptr);

    void setResult(const LensResult &result);
    void showNearCursor(const QPoint &cursorPos);

    static QPoint computeClampedPosition(const QPoint &cursorPos,
                                         const QSize &popupSize,
                                         const QRect &screenBounds);

signals:
    void regionCaptureRequested();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    QLabel *m_badgeLabel = nullptr;
    QLabel *m_sourceLabel = nullptr;
    QLabel *m_inputLabel = nullptr;
    QLabel *m_titleLabel = nullptr;
    QLabel *m_bodyLabel = nullptr;
    QPushButton *m_copyBtn = nullptr;
    QPushButton *m_openUrlBtn = nullptr;
    QPushButton *m_regionBtn = nullptr;
    QPushButton *m_closeBtn = nullptr;

    QString m_copyText;
    QString m_actionUrl;
    bool m_allowAutoDismiss = true;
};

} // namespace zethropol::lens
