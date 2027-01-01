#include "LensPopup.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QColor>
#include <QDesktopServices>
#include <QEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QScreen>
#include <QScrollArea>
#include <QSettings>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace zethropol::lens {

LensPopup::LensPopup(QWidget *parent)
    : QWidget(parent) {
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setFixedWidth(388);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(14, 10, 14, 16);

    m_card = new QFrame(this);
    m_card->setObjectName(QStringLiteral("lensCard"));

    m_shadow = new QGraphicsDropShadowEffect(m_card);
    m_shadow->setBlurRadius(24);
    m_shadow->setOffset(0, 4);
    m_card->setGraphicsEffect(m_shadow);

    auto *layout = new QVBoxLayout(m_card);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(8);

    // Header row: Badge + Source + Theme Selector
    auto *header = new QHBoxLayout();
    header->setSpacing(6);
    m_badgeLabel = new QLabel(QStringLiteral("MERCEK"), m_card);
    m_sourceLabel = new QLabel(QStringLiteral("Yerel"), m_card);

    m_themeCombo = new QComboBox(m_card);
    m_themeCombo->addItems({QStringLiteral("Neon Navy"), QStringLiteral("Amber Night"), QStringLiteral("Slate Mist")});
    m_themeCombo->setFixedHeight(22);

    QSettings settings(QStringLiteral("Zethropol"), QStringLiteral("zethropol-context-lens"));
    m_themeMode = qBound(0, settings.value(QStringLiteral("Appearance/themeMode"), 0).toInt(), 2);
    m_themeCombo->setCurrentIndex(m_themeMode);

    connect(m_themeCombo, qOverload<int>(&QComboBox::activated), this, [this](int idx) {
        m_themeMode = qBound(0, idx, 2);
        QSettings st(QStringLiteral("Zethropol"), QStringLiteral("zethropol-context-lens"));
        st.setValue(QStringLiteral("Appearance/themeMode"), m_themeMode);
        applyTheme(m_themeMode);
    });

    header->addWidget(m_badgeLabel);
    header->addStretch();
    header->addWidget(m_sourceLabel);
    header->addWidget(m_themeCombo);
    layout->addLayout(header);

    // Input preview
    m_inputLabel = new QLabel(m_card);
    m_inputLabel->setWordWrap(true);
    layout->addWidget(m_inputLabel);

    // Title
    m_titleLabel = new QLabel(m_card);
    m_titleLabel->setWordWrap(true);
    layout->addWidget(m_titleLabel);

    // Scrollable Body (prevents overflow on long OCR outputs)
    auto *bodyScroll = new QScrollArea(m_card);
    bodyScroll->setFrameShape(QFrame::NoFrame);
    bodyScroll->setWidgetResizable(true);
    bodyScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    bodyScroll->setMaximumHeight(240);
    bodyScroll->setStyleSheet(QStringLiteral("QScrollArea { background: transparent; } QScrollArea > QWidget > QWidget { background: transparent; }"));

    m_bodyLabel = new QLabel(bodyScroll);
    m_bodyLabel->setWordWrap(true);
    m_bodyLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_bodyLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    bodyScroll->setWidget(m_bodyLabel);
    layout->addWidget(bodyScroll);

    // Action buttons
    auto *actions = new QHBoxLayout();
    actions->setSpacing(6);

    m_copyBtn = new QPushButton(QStringLiteral("Kopyala"), m_card);
    m_openUrlBtn = new QPushButton(QStringLiteral("Aç"), m_card);
    m_openUrlBtn->setVisible(false);
    m_regionBtn = new QPushButton(QStringLiteral("Bölge Seç"), m_card);
    m_closeBtn = new QPushButton(QStringLiteral("Esc"), m_card);

    connect(m_copyBtn, &QPushButton::clicked, this, [this]() {
        if (!m_copyText.isEmpty()) {
            QApplication::clipboard()->setText(m_copyText);
            m_copyBtn->setText(QStringLiteral("Kopyalandı ✓"));
            QTimer::singleShot(1800, this, [this]() {
                if (m_copyBtn) {
                    m_copyBtn->setText(QStringLiteral("Kopyala"));
                }
            });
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

    outer->addWidget(m_card);
    applyTheme(m_themeMode);
}

void LensPopup::applyTheme(int themeMode) {
    const bool amberMode = (themeMode == 1);
    const bool slateMode = (themeMode == 2);
    const QString bgCard = slateMode ? QStringLiteral("rgba(54, 64, 78, 240)")
                                     : (amberMode ? QStringLiteral("rgba(20, 15, 13, 245)") : QStringLiteral("rgba(14, 23, 42, 245)"));
    const QString border = slateMode ? QStringLiteral("rgba(72, 84, 102, 220)")
                                     : (amberMode ? QStringLiteral("rgba(217, 119, 6, 120)") : QStringLiteral("rgba(56, 189, 248, 115)"));
    const QString accent = slateMode ? QStringLiteral("#5BA8B8")
                                     : (amberMode ? QStringLiteral("#F59E0B") : QStringLiteral("#38BDF8"));
    const QString badgeBg = slateMode ? QStringLiteral("rgba(91, 168, 184, 48)")
                                      : (amberMode ? QStringLiteral("rgba(245, 158, 11, 45)") : QStringLiteral("rgba(56, 189, 248, 45)"));
    const QString hoverBg = slateMode ? QStringLiteral("rgba(111, 184, 199, 60)")
                                      : (amberMode ? QStringLiteral("rgba(245, 158, 11, 60)") : QStringLiteral("rgba(56, 189, 248, 55)"));
    const QString textMain = slateMode ? QStringLiteral("#E2E7EE")
                                       : (amberMode ? QStringLiteral("#E7D5C9") : QStringLiteral("#F8FAFC"));
    const QString textBody = slateMode ? QStringLiteral("#E2E7EE")
                                       : (amberMode ? QStringLiteral("#DCC7B8") : QStringLiteral("#E2E8F0"));
    const QString textMuted = slateMode ? QStringLiteral("#A5B2C4")
                                        : (amberMode ? QStringLiteral("#9C8577") : QStringLiteral("#94A3B8"));
    const QString comboBg = slateMode ? QStringLiteral("#252C36")
                                      : (amberMode ? QStringLiteral("#1E1613") : QStringLiteral("#101D38"));

    m_shadow->setColor(slateMode ? QColor(20, 26, 34, 72)
                                 : (amberMode ? QColor(217, 119, 6, 85) : QColor(56, 189, 248, 75)));

    m_card->setStyleSheet(QStringLiteral(
        "#lensCard {"
        "  background-color: %1;"
        "  border: 1px solid %2;"
        "  border-radius: 12px;"
        "}"
        "QLabel { color: %3; background: transparent; }"
        "QPushButton {"
        "  background-color: rgba(255, 255, 255, 16);"
        "  color: %3;"
        "  border: 1px solid %2;"
        "  border-radius: 6px;"
        "  padding: 5px 10px;"
        "  font-size: 12px;"
        "}"
        "QPushButton:hover { background-color: %4; }"
        "QComboBox {"
        "  background-color: %5;"
        "  color: %3;"
        "  border: 1px solid %2;"
        "  border-radius: 5px;"
        "  padding: 1px 6px;"
        "  font-size: 10px;"
        "}"
        "QComboBox QAbstractItemView {"
        "  background-color: %5;"
        "  color: %3;"
        "  selection-background-color: %4;"
        "}"
    ).arg(bgCard, border, textMain, hoverBg, comboBg));

    m_badgeLabel->setStyleSheet(QStringLiteral(
        "background-color: %1;"
        "color: %2;"
        "border-radius: 5px;"
        "padding: 2px 8px;"
        "font-weight: 700;"
        "font-size: 11px;"
    ).arg(badgeBg, accent));

    m_sourceLabel->setStyleSheet(QStringLiteral("color: %1; font-size: 11px;").arg(textMuted));
    m_inputLabel->setStyleSheet(QStringLiteral("color: %1; font-size: 11px; font-style: italic;").arg(textMuted));
    m_titleLabel->setStyleSheet(QStringLiteral("color: %1; font-size: 14px; font-weight: 600;").arg(textMain));
    m_bodyLabel->setStyleSheet(QStringLiteral("color: %1; font-size: 13px; line-height: 1.35;").arg(textBody));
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
        if (!m_themeCombo || !m_themeCombo->view()->isVisible()) {
            close();
        }
    }
    QWidget::changeEvent(event);
}

void LensPopup::closeEvent(QCloseEvent *event) {
    QWidget::closeEvent(event);
    if (m_allowAutoDismiss) {
        emit popupClosed();
    }
}

} // namespace zethropol::lens
