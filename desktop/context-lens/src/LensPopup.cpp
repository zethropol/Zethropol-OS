#include "LensPopup.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QScreen>
#include <QUrl>
#include <QVBoxLayout>

namespace zethropol::lens {

LensPopup::LensPopup(QWidget *parent)
    : QWidget(parent) {
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setFixedWidth(360);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(6, 6, 6, 6);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("lensCard"));
    card->setStyleSheet(QStringLiteral(
        "#lensCard {"
        "  background-color: rgba(20, 24, 34, 242);"
        "  border: 1px solid rgba(120, 162, 255, 110);"
        "  border-radius: 12px;"
        "}"
        "QLabel { color: #E8EEF9; background: transparent; }"
        "QPushButton {"
        "  background-color: rgba(255, 255, 255, 18);"
        "  color: #E8EEF9;"
        "  border: 1px solid rgba(255, 255, 255, 30);"
        "  border-radius: 6px;"
        "  padding: 5px 10px;"
        "  font-size: 12px;"
        "}"
        "QPushButton:hover { background-color: rgba(120, 162, 255, 55); }"
    ));

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(8);

    // Header row: Badge + Source
    auto *header = new QHBoxLayout();
    m_badgeLabel = new QLabel(QStringLiteral("MERCEK"), card);
    m_badgeLabel->setStyleSheet(QStringLiteral(
        "background-color: rgba(96, 165, 250, 50);"
        "color: #93C5FD;"
        "border-radius: 5px;"
        "padding: 2px 8px;"
        "font-weight: 700;"
        "font-size: 11px;"
    ));
    m_sourceLabel = new QLabel(QStringLiteral("Yerel"), card);
    m_sourceLabel->setStyleSheet(QStringLiteral("color: #94A3B8; font-size: 11px;"));

    header->addWidget(m_badgeLabel);
    header->addStretch();
    header->addWidget(m_sourceLabel);
    layout->addLayout(header);

    // Input preview
    m_inputLabel = new QLabel(card);
    m_inputLabel->setWordWrap(true);
    m_inputLabel->setStyleSheet(QStringLiteral("color: #94A3B8; font-size: 11px; font-style: italic;"));
    layout->addWidget(m_inputLabel);

    // Title
    m_titleLabel = new QLabel(card);
    m_titleLabel->setWordWrap(true);
    m_titleLabel->setStyleSheet(QStringLiteral("color: #F8FAFC; font-size: 14px; font-weight: 600;"));
    layout->addWidget(m_titleLabel);

    // Body
    m_bodyLabel = new QLabel(card);
    m_bodyLabel->setWordWrap(true);
    m_bodyLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_bodyLabel->setStyleSheet(QStringLiteral("color: #E2E8F0; font-size: 13px; line-height: 1.35;"));
    layout->addWidget(m_bodyLabel);

    // Action buttons
    auto *actions = new QHBoxLayout();
    actions->setSpacing(6);

    m_copyBtn = new QPushButton(QStringLiteral("Kopyala"), card);
    m_openUrlBtn = new QPushButton(QStringLiteral("Aç"), card);
    m_openUrlBtn->setVisible(false);
    m_regionBtn = new QPushButton(QStringLiteral("Bölge Seç"), card);
    m_closeBtn = new QPushButton(QStringLiteral("Esc"), card);

    connect(m_copyBtn, &QPushButton::clicked, this, [this]() {
        if (!m_copyText.isEmpty()) {
            QApplication::clipboard()->setText(m_copyText);
            m_copyBtn->setText(QStringLiteral("Kopyalandı"));
        }
    });

    connect(m_openUrlBtn, &QPushButton::clicked, this, [this]() {
        if (!m_actionUrl.isEmpty()) {
            QDesktopServices::openUrl(QUrl(m_actionUrl));
            close();
        }
    });

    connect(m_regionBtn, &QPushButton::clicked, this, [this]() {
        m_allowAutoDismiss = false;
        hide();
        emit regionCaptureRequested();
    });

    connect(m_closeBtn, &QPushButton::clicked, this, &QWidget::close);

    actions->addWidget(m_copyBtn);
    actions->addWidget(m_openUrlBtn);
    actions->addWidget(m_regionBtn);
    actions->addStretch();
    actions->addWidget(m_closeBtn);
    layout->addLayout(actions);

    outer->addWidget(card);
}

void LensPopup::setResult(const LensResult &result) {
    m_badgeLabel->setText(result.badge.isEmpty() ? QStringLiteral("MERCEK") : result.badge);
    m_sourceLabel->setText(result.sourceLabel);

    m_inputLabel->setVisible(!result.inputPreview.isEmpty());
    m_inputLabel->setText(result.inputPreview);

    m_titleLabel->setText(result.title);
    m_bodyLabel->setText(result.body);

    m_copyText = result.copyText;
    m_copyBtn->setText(QStringLiteral("Kopyala"));
    m_copyBtn->setEnabled(!m_copyText.isEmpty());

    m_actionUrl = result.actionUrl;
    m_openUrlBtn->setVisible(!m_actionUrl.isEmpty());

    m_allowAutoDismiss = true;
    adjustSize();
}

QPoint LensPopup::computeClampedPosition(const QPoint &cursorPos,
                                         const QSize &popupSize,
                                         const QRect &screenBounds) {
    constexpr int kOffset = 14;
    int x = cursorPos.x() + kOffset;
    int y = cursorPos.y() + kOffset;

    if (x + popupSize.width() > screenBounds.right()) {
        x = cursorPos.x() - popupSize.width() - kOffset;
    }
    if (y + popupSize.height() > screenBounds.bottom()) {
        y = cursorPos.y() - popupSize.height() - kOffset;
    }

    x = qBound(screenBounds.left() + 8, x, qMax(screenBounds.left() + 8, screenBounds.right() - popupSize.width() - 8));
    y = qBound(screenBounds.top() + 8, y, qMax(screenBounds.top() + 8, screenBounds.bottom() - popupSize.height() - 8));
    return QPoint(x, y);
}

void LensPopup::showNearCursor(const QPoint &cursorPos) {
    adjustSize();
    QScreen *screen = QGuiApplication::screenAt(cursorPos);
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    if (screen) {
        const QPoint target = computeClampedPosition(cursorPos, sizeHint(), screen->availableGeometry());
        move(target);
    }
    show();
    raise();
    activateWindow();
}

void LensPopup::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Escape) {
        close();
        return;
    }
    QWidget::keyPressEvent(event);
}

void LensPopup::changeEvent(QEvent *event) {
    if (event->type() == QEvent::ActivationChange && !isActiveWindow() && m_allowAutoDismiss && isVisible()) {
        close();
    }
    QWidget::changeEvent(event);
}

} // namespace zethropol::lens
