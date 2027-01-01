#pragma once

#include "ConversionEngine.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPoint>
#include <QPushButton>
#include <QWidget>

namespace zethropol::converter {

class ConverterStrip : public QWidget {
    Q_OBJECT
public:
    explicit ConverterStrip(ConversionEngine *engine, QWidget *parent = nullptr);

    void setInitialQuery(const QString &query);
    void showCentered();
    void refreshCurrentQuery();

    static QPoint computeCenteredPosition(const QSize &windowSize, const QRect &screenBounds);

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void changeEvent(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void onTextChanged(const QString &text);
    void updateAlternativesUi();
    void copyActiveAndClose();
    void cycleSelection(int delta);
    void applyTheme(const QString &themeName);
    void cycleTheme();
    void navigateHistory(int delta);

    ConversionEngine *m_engine = nullptr;
    QLabel *m_badgeLabel = nullptr;
    QLineEdit *m_inputEdit = nullptr;
    QLabel *m_resultLabel = nullptr;
    QPushButton *m_copyBtn = nullptr;
    QPushButton *m_themeBtn = nullptr;

    QWidget *m_footerWidget = nullptr;
    QHBoxLayout *m_altLayout = nullptr;
    QLabel *m_sourceLabel = nullptr;

    QString m_themeName = QStringLiteral("Neon Navy");
    QColor m_bgColor = QColor(14, 23, 42, 234);
    QColor m_borderColor = QColor(56, 189, 248, 95);
    QString m_accentHex = QStringLiteral("#38bdf8");
    QString m_textHex = QStringLiteral("#f8fafc");
    QStringList m_history;
    int m_historyIndex = -1;

    ConversionResult m_lastResult;
    int m_activeIndex = 0;
    bool m_closing = false;
};

} // namespace zethropol::converter
