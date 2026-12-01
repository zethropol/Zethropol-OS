#include "ZepicaModel.h"

#include <QFile>
#include <QVariantMap>

namespace zethropol::zepica {

ZepicaModel::ZepicaModel(const QString &baseDataDir, QObject *parent)
    : QAbstractListModel(parent)
    , m_engine(baseDataDir)
{
    reload();
}

int ZepicaModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) return 0;
    return m_visibleIndices.size();
}

QVariant ZepicaModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visibleIndices.size()) {
        return {};
    }
    const int idx = m_visibleIndices.at(index.row());
    if (idx < 0 || idx >= m_records.size()) {
        return {};
    }
    const GenerationRecord &r = m_records.at(idx);
    switch (role) {
    case IdRole: return r.id;
    case CreatedAtRole: return r.createdAt;
    case PromptRole: return r.prompt;
    case NegativePromptRole: return r.negativePrompt;
    case ModeRole: return styleModeToString(r.mode);
    case ModeLabelRole: return styleModeLabelTr(r.mode);
    case ProfileIdRole: return r.profileId;
    case ProfileNameRole: return r.profileName;
    case WidthRole: return r.width;
    case HeightRole: return r.height;
    case StepsRole: return r.steps;
    case CfgScaleRole: return r.cfgScale;
    case SeedRole: return r.seed;
    case BackendRole: return backendKindToString(r.backend);
    case ImagePathRole: return r.imagePath;
    case MetadataPathRole: return r.metadataPath;
    case StatusRole: return r.status;
    default: return {};
    }
}

QHash<int, QByteArray> ZepicaModel::roleNames() const
{
    return {
        {IdRole, "recordId"},
        {CreatedAtRole, "createdAt"},
        {PromptRole, "prompt"},
        {NegativePromptRole, "negativePrompt"},
        {ModeRole, "mode"},
        {ModeLabelRole, "modeLabel"},
        {ProfileIdRole, "profileId"},
        {ProfileNameRole, "profileName"},
        {WidthRole, "imgWidth"},
        {HeightRole, "imgHeight"},
        {StepsRole, "steps"},
        {CfgScaleRole, "cfgScale"},
        {SeedRole, "seed"},
        {BackendRole, "backend"},
        {ImagePathRole, "imagePath"},
        {MetadataPathRole, "metadataPath"},
        {StatusRole, "status"}
    };
}

QString ZepicaModel::dataDir() const
{
    return m_engine.store().baseDataDir();
}

void ZepicaModel::setDataDir(const QString &dir)
{
    const QString prev = m_engine.store().baseDataDir();
    m_engine.store().setBaseDataDir(dir);
    if (m_engine.store().baseDataDir() == prev) {
        return;
    }
    emit dataDirChanged();
    reload();
}

QString ZepicaModel::activeMode() const
{
    return m_activeMode;
}

void ZepicaModel::setActiveMode(const QString &mode)
{
    const QString normalized = (mode.trimmed().toLower() == QStringLiteral("photorealistic"))
        ? QStringLiteral("photorealistic")
        : QStringLiteral("anime");
    if (m_activeMode == normalized) return;
    m_activeMode = normalized;
    emit activeModeChanged();
}

QString ZepicaModel::filterMode() const
{
    return m_filterMode;
}

void ZepicaModel::setFilterMode(const QString &mode)
{
    const QString m = mode.trimmed().toLower();
    const QString normalized = (m == QStringLiteral("anime") || m == QStringLiteral("photorealistic"))
        ? m
        : QStringLiteral("all");
    if (m_filterMode == normalized) return;
    m_filterMode = normalized;
    rebuildVisibleIndices();
    emit filterModeChanged();
    emit countsChanged();
}

int ZepicaModel::totalCount() const
{
    return m_records.size();
}

int ZepicaModel::filteredCount() const
{
    return m_visibleIndices.size();
}

QString ZepicaModel::lastError() const
{
    return m_lastError;
}

QString ZepicaModel::lastGeneratedImagePath() const
{
    return m_lastGeneratedImagePath;
}

QString ZepicaModel::lastGeneratedSummary() const
{
    return m_lastGeneratedSummary;
}

QVariantList ZepicaModel::profilesForMode(const QString &mode) const
{
    const StyleMode targetMode = styleModeFromString(mode);
    QVariantList out;
    for (const StyleProfile &p : builtinStyleProfiles()) {
        if (p.mode == targetMode) {
            out.append(QVariantMap{
                {QStringLiteral("id"), p.id},
                {QStringLiteral("displayName"), p.displayName},
                {QStringLiteral("description"), p.description},
                {QStringLiteral("recommendedSteps"), p.recommendedSteps},
                {QStringLiteral("recommendedCfg"), p.recommendedCfg},
                {QStringLiteral("defaultWidth"), p.defaultWidth},
                {QStringLiteral("defaultHeight"), p.defaultHeight}
            });
        }
    }
    return out;
}

bool ZepicaModel::generateImage(const QString &prompt,
                                const QString &negativePrompt,
                                const QString &mode,
                                const QString &profileId,
                                int width,
                                int height,
                                int steps,
                                double cfgScale,
                                qint64 seed,
                                const QString &backend,
                                const QString &anchaEndpoint)
{
    GenerationRequest req;
    req.prompt = prompt;
    req.negativePrompt = negativePrompt;
    req.mode = styleModeFromString(mode);
    req.profileId = profileId;
    req.width = width;
    req.height = height;
    req.steps = steps;
    req.cfgScale = cfgScale;
    req.seed = seed;
    req.backend = backendKindFromString(backend);
    req.anchaEndpoint = anchaEndpoint;

    GenerationRecord rec;
    QString err;
    if (!m_engine.generate(req, rec, &err)) {
        setLastError(err);
        return false;
    }

    setLastError(QString());
    m_lastGeneratedImagePath = rec.imagePath;
    m_lastGeneratedSummary = QStringLiteral("%1 • %2x%3 • Adım %4 • Seed %5")
                                 .arg(rec.profileName)
                                 .arg(rec.width)
                                 .arg(rec.height)
                                 .arg(rec.steps)
                                 .arg(rec.seed);
    emit lastGeneratedChanged();

    reload();
    return true;
}

bool ZepicaModel::deleteRecord(const QString &id)
{
    int idx = -1;
    for (int i = 0; i < m_records.size(); ++i) {
        if (m_records.at(i).id == id) {
            idx = i;
            break;
        }
    }
    if (idx < 0) return false;

    const GenerationRecord removed = m_records.at(idx);
    m_records.removeAt(idx);
    QString err;
    if (!m_engine.store().saveHistory(m_records, &err)) {
        m_records.insert(idx, removed);
        setLastError(err);
        return false;
    }

    if (!removed.imagePath.isEmpty()) QFile::remove(removed.imagePath);
    if (!removed.metadataPath.isEmpty()) QFile::remove(removed.metadataPath);

    setLastError(QString());
    rebuildVisibleIndices();
    emit countsChanged();
    return true;
}

bool ZepicaModel::reload()
{
    QVector<GenerationRecord> loaded;
    QString err;
    const bool ok = m_engine.store().loadHistory(loaded, &err);
    setLastError(err);
    if (!ok) {
        return false;
    }
    m_records = std::move(loaded);
    rebuildVisibleIndices();
    emit countsChanged();
    return true;
}

void ZepicaModel::rebuildVisibleIndices()
{
    beginResetModel();
    m_visibleIndices.clear();
    for (int i = 0; i < m_records.size(); ++i) {
        const QString m = styleModeToString(m_records.at(i).mode);
        if (m_filterMode == QStringLiteral("all") || m == m_filterMode) {
            m_visibleIndices.push_back(i);
        }
    }
    endResetModel();
}

void ZepicaModel::setLastError(const QString &err)
{
    if (m_lastError == err) return;
    m_lastError = err;
    emit lastErrorChanged();
}

} // namespace zethropol::zepica
