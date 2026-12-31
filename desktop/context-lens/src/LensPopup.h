#pragma once

#include "ContextTypes.h"
#include <QComboBox>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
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
    void popupClosed();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void changeEvent(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;

private:
    void applyTheme(bool amberMode);

    QFrame *m_card = nullptr;
    QGraphicsDropShadowEffect *m_shadow = nullptr;
    QComboBox *m_themeCombo = nullptr;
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
    bool m_amberMode = false;
};

} // namespace zethropol::lens
