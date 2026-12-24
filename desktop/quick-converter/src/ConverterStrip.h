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

    ConversionEngine *m_engine = nullptr;
    QLabel *m_badgeLabel = nullptr;
    QLineEdit *m_inputEdit = nullptr;
    QLabel *m_resultLabel = nullptr;
    QPushButton *m_copyBtn = nullptr;

    QWidget *m_footerWidget = nullptr;
    QHBoxLayout *m_altLayout = nullptr;
    QLabel *m_sourceLabel = nullptr;

    ConversionResult m_lastResult;
    int m_activeIndex = 0;
    bool m_closing = false;
};

} // namespace zethropol::converter
