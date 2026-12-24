#include "ConverterStrip.h"

#include <QApplication>
#include <QClipboard>
#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QTimer>
#include <QVBoxLayout>

namespace zethropol::converter {

ConverterStrip::ConverterStrip(ConversionEngine *engine, QWidget *parent)
    : QWidget(parent), m_engine(engine) {
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, false);
    setFixedWidth(640);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(16, 12, 16, 12);
    rootLayout->setSpacing(8);

    // Main single-line strip
    auto *topRow = new QHBoxLayout();
    topRow->setContentsMargins(0, 0, 0, 0);
    topRow->setSpacing(10);

    m_badgeLabel = new QLabel(QStringLiteral("HIZLI"), this);
    m_badgeLabel->setAlignment(Qt::AlignCenter);
    m_badgeLabel->setMinimumWidth(66);
    m_badgeLabel->setStyleSheet(
        QStringLiteral("QLabel {"
                       "  background: rgba(56, 189, 248, 0.18);"
                       "  color: #7dd3fc;"
                       "  border: 1px solid rgba(56, 189, 248, 0.35);"
                       "  border-radius: 7px;"
                       "  padding: 4px 8px;"
                       "  font-size: 11px;"
                       "  font-weight: 700;"
                       "  letter-spacing: 0.6px;"
                       "}"));

    m_inputEdit = new QLineEdit(this);
    m_inputEdit->setPlaceholderText(QStringLiteral("15 usd · 2.5 gb · 1800 utc · 14.5 inch · 2400 + 18%"));
    m_inputEdit->setFrame(false);
    m_inputEdit->setClearButtonEnabled(false);
    m_inputEdit->installEventFilter(this);
    m_inputEdit->setStyleSheet(
        QStringLiteral("QLineEdit {"
                       "  background: transparent;"
                       "  color: #f8fafc;"
                       "  selection-background-color: rgba(56, 189, 248, 0.35);"
                       "  font-size: 17px;"
                       "  font-weight: 500;"
                       "  padding: 4px 2px;"
                       "}"));

    m_resultLabel = new QLabel(this);
    m_resultLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_resultLabel->setStyleSheet(
        QStringLiteral("QLabel {"
                       "  color: #38bdf8;"
                       "  font-size: 18px;"
                       "  font-weight: 700;"
                       "  padding-left: 8px;"
                       "}"));
    m_resultLabel->hide();

    m_copyBtn = new QPushButton(QStringLiteral("↵"), this);
    m_copyBtn->setToolTip(QStringLiteral("Panoya kopyala ve kapat (Enter)"));
    m_copyBtn->setCursor(Qt::PointingHandCursor);
    m_copyBtn->setFixedSize(30, 30);
    m_copyBtn->setStyleSheet(
        QStringLiteral("QPushButton {"
                       "  background: rgba(148, 163, 184, 0.16);"
                       "  color: #e2e8f0;"
                       "  border: 1px solid rgba(148, 163, 184, 0.25);"
                       "  border-radius: 8px;"
                       "  font-size: 14px;"
                       "  font-weight: 700;"
                       "}"
                       "QPushButton:hover {"
                       "  background: rgba(56, 189, 248, 0.28);"
                       "  border-color: rgba(56, 189, 248, 0.55);"
                       "}"));
    m_copyBtn->hide();

    topRow->addWidget(m_badgeLabel);
    topRow->addWidget(m_inputEdit, 1);
    topRow->addWidget(m_resultLabel);
    topRow->addWidget(m_copyBtn);
    rootLayout->addLayout(topRow);

    // Compact footer for alternatives & provenance (hidden until needed)
    m_footerWidget = new QWidget(this);
    auto *footerRow = new QHBoxLayout(m_footerWidget);
    footerRow->setContentsMargins(2, 4, 2, 0);
    footerRow->setSpacing(6);

    m_altLayout = new QHBoxLayout();
    m_altLayout->setContentsMargins(0, 0, 0, 0);
    m_altLayout->setSpacing(6);

    m_sourceLabel = new QLabel(m_footerWidget);
    m_sourceLabel->setStyleSheet(
        QStringLiteral("QLabel {"
                       "  color: rgba(148, 163, 184, 0.85);"
                       "  font-size: 11px;"
                       "}"));

    footerRow->addLayout(m_altLayout);
    footerRow->addStretch(1);
    footerRow->addWidget(m_sourceLabel);
    m_footerWidget->hide();
    rootLayout->addWidget(m_footerWidget);

    connect(m_inputEdit, &QLineEdit::textChanged, this, &ConverterStrip::onTextChanged);
    connect(m_copyBtn, &QPushButton::clicked, this, &ConverterStrip::copyActiveAndClose);

    adjustSize();
}

void ConverterStrip::setInitialQuery(const QString &query) {
    m_inputEdit->setText(query);
    m_inputEdit->selectAll();
}

QPoint ConverterStrip::computeCenteredPosition(const QSize &windowSize, const QRect &screenBounds) {
    const int x = screenBounds.x() + (screenBounds.width() - windowSize.width()) / 2;
    const int y = screenBounds.y() + static_cast<int>(screenBounds.height() * 0.24);
    return QPoint(x, y);
}

void ConverterStrip::showCentered() {
    adjustSize();
    QScreen *screen = QGuiApplication::screenAt(QCursor::pos());
    if (!screen) {
        screen = QGuiApplication::primaryScreen();
    }
    if (screen) {
        move(computeCenteredPosition(size(), screen->availableGeometry()));
    }
    show();
    raise();
    activateWindow();
    m_inputEdit->setFocus(Qt::ActiveWindowFocusReason);
}

void ConverterStrip::refreshCurrentQuery() {
    onTextChanged(m_inputEdit->text());
}

void ConverterStrip::paintEvent(QPaintEvent *event) {
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF r = rect().adjusted(1.0, 1.0, -1.0, -1.0);
    QPainterPath path;
    path.addRoundedRect(r, 14.0, 14.0);

    // Translucent dark glass background
    p.fillPath(path, QColor(15, 23, 42, 224));

    QPen borderPen(QColor(148, 163, 184, 72), 1.2);
    p.setPen(borderPen);
    p.drawPath(path);
}

void ConverterStrip::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Escape) {
        close();
        return;
    }
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
        copyActiveAndClose();
        return;
    }
    if (event->key() == Qt::Key_Tab) {
        cycleSelection(1);
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Backtab) {
        cycleSelection(-1);
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

bool ConverterStrip::eventFilter(QObject *watched, QEvent *event) {
    if (watched == m_inputEdit && event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_Tab) {
            cycleSelection(1);
            return true;
        }
        if (ke->key() == Qt::Key_Backtab) {
            cycleSelection(-1);
            return true;
        }
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
            copyActiveAndClose();
            return true;
        }
        if (ke->key() == Qt::Key_Escape) {
            close();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

void ConverterStrip::changeEvent(QEvent *event) {
    if (event->type() == QEvent::ActivationChange && !isActiveWindow() && !m_closing) {
        close();
    }
    QWidget::changeEvent(event);
}

void ConverterStrip::onTextChanged(const QString &text) {
    if (!m_engine) {
        return;
    }
    m_lastResult = m_engine->evaluate(text);
    m_activeIndex = 0;

    if (!m_lastResult.ok) {
        m_badgeLabel->setText(QStringLiteral("HIZLI"));
        m_resultLabel->hide();
        m_copyBtn->hide();
        m_footerWidget->hide();
        adjustSize();
        return;
    }

    m_badgeLabel->setText(m_lastResult.badge);
    m_resultLabel->setText(m_lastResult.primary.displayText);
    m_resultLabel->show();
    m_copyBtn->show();
    updateAlternativesUi();
    adjustSize();
}

void ConverterStrip::updateAlternativesUi() {
    while (QLayoutItem *item = m_altLayout->takeAt(0)) {
        if (QWidget *w = item->widget()) {
            w->deleteLater();
        }
        delete item;
    }

    const QList<ConversionItem> items = m_lastResult.allItems();
    if (m_activeIndex >= 0 && m_activeIndex < items.size()) {
        m_resultLabel->setText(items.at(m_activeIndex).displayText);
    }

    if (items.size() <= 1 && m_lastResult.sourceLabel.isEmpty()) {
        m_footerWidget->hide();
        return;
    }

    for (int i = 0; i < items.size(); ++i) {
        const auto &it = items.at(i);
        auto *chip = new QPushButton(it.displayText, m_footerWidget);
        chip->setCursor(Qt::PointingHandCursor);
        const bool active = (i == m_activeIndex);
        chip->setStyleSheet(
            active
                ? QStringLiteral("QPushButton { background: rgba(56, 189, 248, 0.25); color: #e0f2fe; "
                                 "border: 1px solid rgba(56, 189, 248, 0.6); border-radius: 6px; "
                                 "padding: 2px 8px; font-size: 11px; font-weight: 600; }")
                : QStringLiteral("QPushButton { background: rgba(148, 163, 184, 0.12); color: #cbd5e1; "
                                 "border: 1px solid rgba(148, 163, 184, 0.2); border-radius: 6px; "
                                 "padding: 2px 8px; font-size: 11px; }"
                                 "QPushButton:hover { background: rgba(148, 163, 184, 0.24); }"));
        connect(chip, &QPushButton::clicked, this, [this, i]() {
            m_activeIndex = i;
            copyActiveAndClose();
        });
        m_altLayout->addWidget(chip);
    }

    m_sourceLabel->setText(m_lastResult.sourceLabel);
    m_footerWidget->show();
}

void ConverterStrip::cycleSelection(int delta) {
    const QList<ConversionItem> items = m_lastResult.allItems();
    if (items.size() <= 1) {
        return;
    }
    m_activeIndex = (m_activeIndex + delta + items.size()) % items.size();
    updateAlternativesUi();
}

void ConverterStrip::copyActiveAndClose() {
    const QList<ConversionItem> items = m_lastResult.allItems();
    if (!m_lastResult.ok || items.isEmpty() || m_closing) {
        return;
    }
    const int idx = qBound(0, m_activeIndex, items.size() - 1);
    const QString toCopy = items.at(idx).copyValue;
    if (QClipboard *cb = QApplication::clipboard()) {
        cb->setText(toCopy);
    }
    m_closing = true;
    m_resultLabel->setText(QStringLiteral("Kopyalandı ✓"));
    QTimer::singleShot(160, this, &QWidget::close);
}

} // namespace zethropol::converter
