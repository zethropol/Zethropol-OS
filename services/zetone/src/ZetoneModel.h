#pragma once

#include "ZetoneEngine.h"

#include <QAbstractListModel>
#include <QString>
#include <QVariantList>
#include <QVector>

namespace zethropol::zetone {

class ZetoneModel : public QAbstractListModel {
    Q_OBJECT

    Q_PROPERTY(QString dataDir READ dataDir WRITE setDataDir NOTIFY dataDirChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QString lastLyrics READ lastLyrics NOTIFY lastComposedChanged)
    Q_PROPERTY(QString lastSummary READ lastSummary NOTIFY lastComposedChanged)
    Q_PROPERTY(QString lastAudioPath READ lastAudioPath NOTIFY lastComposedChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        CreatedAtRole,
        TitleRole,
        GenreNameRole,
        VocalNameRole,
        TempoBpmRole,
        DurationRole,
        SeedRole,
        TotalSyllablesRole,
        HarmonyRatioRole,
        AudioPathRole,
        StatusRole
    };

    explicit ZetoneModel(const QString &baseDataDir = QString(), QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString dataDir() const;
    void setDataDir(const QString &dir);

    int totalCount() const;
    QString lastError() const;
    QString lastLyrics() const;
    QString lastSummary() const;
    QString lastAudioPath() const;

    Q_INVOKABLE QVariantList musicProfiles() const;
    Q_INVOKABLE QVariantList vocalProfiles() const;
    Q_INVOKABLE bool composeTrack(const QString &topic,
                                  const QString &sampleVerse,
                                  const QString &genreId,
                                  const QString &vocalProfileId,
                                  const QString &mood,
                                  int tempoBpm,
                                  int durationSeconds,
                                  qint64 seed,
                                  const QString &backend = QStringLiteral("local-dev"),
                                  const QString &anchaEndpoint = QString());
    Q_INVOKABLE bool deleteRecord(const QString &id);
    Q_INVOKABLE bool reload();

signals:
    void dataDirChanged();
    void countsChanged();
    void lastErrorChanged();
    void lastComposedChanged();

private:
    void setLastError(const QString &err);

    ZetoneEngine m_engine;
    QVector<CompositionRecord> m_records;
    QString m_lastError;
    QString m_lastLyrics;
    QString m_lastSummary;
    QString m_lastAudioPath;
};

} // namespace zethropol::zetone
