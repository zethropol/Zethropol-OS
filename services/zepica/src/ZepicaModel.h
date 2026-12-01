#pragma once

#include "ZepicaEngine.h"

#include <QAbstractListModel>
#include <QString>
#include <QVariantList>
#include <QVector>

namespace zethropol::zepica {

class ZepicaModel : public QAbstractListModel {
    Q_OBJECT

    Q_PROPERTY(QString dataDir READ dataDir WRITE setDataDir NOTIFY dataDirChanged)
    Q_PROPERTY(QString activeMode READ activeMode WRITE setActiveMode NOTIFY activeModeChanged)
    Q_PROPERTY(QString filterMode READ filterMode WRITE setFilterMode NOTIFY filterModeChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(int filteredCount READ filteredCount NOTIFY countsChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(QString lastGeneratedImagePath READ lastGeneratedImagePath NOTIFY lastGeneratedChanged)
    Q_PROPERTY(QString lastGeneratedSummary READ lastGeneratedSummary NOTIFY lastGeneratedChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        CreatedAtRole,
        PromptRole,
        NegativePromptRole,
        ModeRole,
        ModeLabelRole,
        ProfileIdRole,
        ProfileNameRole,
        WidthRole,
        HeightRole,
        StepsRole,
        CfgScaleRole,
        SeedRole,
        BackendRole,
        ImagePathRole,
        MetadataPathRole,
        StatusRole
    };

    explicit ZepicaModel(const QString &baseDataDir = QString(), QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString dataDir() const;
    void setDataDir(const QString &dir);

    QString activeMode() const;
    void setActiveMode(const QString &mode);

    QString filterMode() const;
    void setFilterMode(const QString &mode);

    int totalCount() const;
    int filteredCount() const;
    QString lastError() const;
    QString lastGeneratedImagePath() const;
    QString lastGeneratedSummary() const;

    Q_INVOKABLE QVariantList profilesForMode(const QString &mode) const;
    Q_INVOKABLE bool generateImage(const QString &prompt,
                                   const QString &negativePrompt,
                                   const QString &mode,
                                   const QString &profileId,
                                   int width,
                                   int height,
                                   int steps,
                                   double cfgScale,
                                   qint64 seed,
                                   const QString &backend = QStringLiteral("local-dev"),
                                   const QString &anchaEndpoint = QString());
    Q_INVOKABLE bool deleteRecord(const QString &id);
    Q_INVOKABLE bool reload();

signals:
    void dataDirChanged();
    void activeModeChanged();
    void filterModeChanged();
    void countsChanged();
    void lastErrorChanged();
    void lastGeneratedChanged();

private:
    void rebuildVisibleIndices();
    void setLastError(const QString &err);

    ZepicaEngine m_engine;
    QVector<GenerationRecord> m_records;
    QVector<int> m_visibleIndices;
    QString m_activeMode = QStringLiteral("anime");
    QString m_filterMode = QStringLiteral("all");
    QString m_lastError;
    QString m_lastGeneratedImagePath;
    QString m_lastGeneratedSummary;
};

} // namespace zethropol::zepica
