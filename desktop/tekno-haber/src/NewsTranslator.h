#pragma once

#include <QHash>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>

#include <functional>

namespace zethropol::teknohaber {

class NewsTranslator : public QObject {
    Q_OBJECT
public:
    explicit NewsTranslator(QNetworkAccessManager *nam, QObject *parent = nullptr);

    void translate(const QString &text,
                   const QString &targetLang,
                   std::function<void(const QString &translated, bool ok)> callback);

private:
    QNetworkAccessManager *m_nam = nullptr;
    QHash<QString, QString> m_cache;
};

} // namespace zethropol::teknohaber
