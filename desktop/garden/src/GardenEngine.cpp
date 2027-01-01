#include "GardenEngine.h"

#include <QDate>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>
#include <algorithm>

GardenEngine::GardenEngine(QObject *parent)
    : QObject(parent)
{
    loadFromDisk();
    if (m_catalog.isEmpty()) {
        seedCatalog();
    }
    if (m_allPlants.isEmpty()) {
        seedSamplePlants();
    }
}

void GardenEngine::setStatus(const QString &msg)
{
    m_statusMessage = msg;
    emit statusMessageChanged();
}

QString GardenEngine::storageFilePath() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return QDir(dir).filePath(QStringLiteral("garden.json"));
}

void GardenEngine::seedCatalog()
{
    auto add = [&](const QString &sp, const QString &leaf, const QString &flower, const QString &form,
                   const QString &trait, int days, const QString &light, const QString &tip) {
        QVariantMap m;
        m.insert(QStringLiteral("species"), sp);
        m.insert(QStringLiteral("leafShape"), leaf);
        m.insert(QStringLiteral("flowerColor"), flower);
        m.insert(QStringLiteral("form"), form);
        m.insert(QStringLiteral("specialTrait"), trait);
        m.insert(QStringLiteral("wateringDays"), days);
        m.insert(QStringLiteral("lightNeed"), light);
        m.insert(QStringLiteral("careTip"), tip);
        m_catalog.append(m);
    };

    add(QStringLiteral("Monstera Deliciosa"), QStringLiteral("Delikli / Parçalı"), QStringLiteral("Çiçeksiz"),
        QStringLiteral("Dik / Gövdeli"), QStringLiteral("Yok"), 7, QStringLiteral("Yarı Gölge"),
        QStringLiteral("Toprak üst yüzeyi kuruyunca sulayın; yaprakları nemli bezle silin."));
    add(QStringLiteral("Paşa Kılıcı (Sansevieria)"), QStringLiteral("İnce Uzun / Kılıç"), QStringLiteral("Çiçeksiz"),
        QStringLiteral("Dik / Gövdeli"), QStringLiteral("Alacalı / Benekli"), 14, QStringLiteral("Az Işık"),
        QStringLiteral("Fazla sudan kaçının; az ışıkta bile dayanıklıdır."));
    add(QStringLiteral("Barış Çiçeği (Spathiphyllum)"), QStringLiteral("Büyük Oval"), QStringLiteral("Beyaz"),
        QStringLiteral("Rozet / Bodur"), QStringLiteral("Yok"), 5, QStringLiteral("Yarı Gölge"),
        QStringLiteral("Yapraklar hafif sarkınca sulama zamanı gelmiştir."));
    add(QStringLiteral("Orkide (Phalaenopsis)"), QStringLiteral("Etli / Kalın"), QStringLiteral("Pembe / Mor"),
        QStringLiteral("Dik / Gövdeli"), QStringLiteral("Yok"), 8, QStringLiteral("Aydınlık Dolaylı"),
        QStringLiteral("Kökler gümüş rengine dönünce daldırma yöntemiyle sulayın."));
    add(QStringLiteral("Aloe Vera"), QStringLiteral("Etli / Kalın"), QStringLiteral("Çiçeksiz"),
        QStringLiteral("Rozet / Bodur"), QStringLiteral("Dikenli"), 12, QStringLiteral("Direkt Güneş"),
        QStringLiteral("İyi drenajlı toprak sever; kışın daha seyrek sulayın."));
    add(QStringLiteral("Salon Sarmaşığı (Pothos)"), QStringLiteral("Kalp Şeklinde"), QStringLiteral("Çiçeksiz"),
        QStringLiteral("Sarmaşık / Sarkıcı"), QStringLiteral("Alacalı / Benekli"), 6, QStringLiteral("Yarı Gölge"),
        QStringLiteral("Hızlı uzar; budanan dallar suda kolayca köklenir."));
    add(QStringLiteral("Fesleğen"), QStringLiteral("Küçük Oval"), QStringLiteral("Beyaz"),
        QStringLiteral("Rozet / Bodur"), QStringLiteral("Kokulu / Aromatik"), 2, QStringLiteral("Direkt Güneş"),
        QStringLiteral("Bol güneş ve düzenli nem ister; çiçek uçlarını budayın."));
    add(QStringLiteral("Lavanta"), QStringLiteral("İnce Uzun / Kılıç"), QStringLiteral("Pembe / Mor"),
        QStringLiteral("Rozet / Bodur"), QStringLiteral("Kokulu / Aromatik"), 7, QStringLiteral("Direkt Güneş"),
        QStringLiteral("Güneşli ve havadar ortamları sever."));
    add(QStringLiteral("Kaktüs"), QStringLiteral("Dikenli / Gövde"), QStringLiteral("Sarı / Turuncu"),
        QStringLiteral("Rozet / Bodur"), QStringLiteral("Dikenli"), 18, QStringLiteral("Direkt Güneş"),
        QStringLiteral("Toprak tamamen kuruduğunda az miktarda sulayın."));
    add(QStringLiteral("Atatürk Çiçeği / Kırmızı Gül"), QStringLiteral("Büyük Oval"), QStringLiteral("Kırmızı"),
        QStringLiteral("Dik / Gövdeli"), QStringLiteral("Yok"), 4, QStringLiteral("Aydınlık Dolaylı"),
        QStringLiteral("Rüzgarsız aydınlık ortamda düzenli nem ister."));
}

void GardenEngine::seedSamplePlants()
{
    addPlant(QStringLiteral("Salon Monstera"), QStringLiteral("Monstera Deliciosa"),
             QStringLiteral("Salon"), QStringLiteral("Yarı Gölge"), 7,
             QStringLiteral("Toprak üst yüzeyi kuruyunca sulayın."));
    addPlant(QStringLiteral("Balkon Fesleğen"), QStringLiteral("Fesleğen"),
             QStringLiteral("Balkon"), QStringLiteral("Direkt Güneş"), 2,
             QStringLiteral("Bol güneş ve düzenli su ister."));
}

void GardenEngine::loadFromDisk()
{
    QFile f(storageFilePath());
    if (!f.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) {
        return;
    }
    const QJsonObject root = doc.object();
    m_catalog = root.value(QStringLiteral("catalog")).toArray().toVariantList();
    m_allPlants = root.value(QStringLiteral("plants")).toArray().toVariantList();
}

void GardenEngine::saveToDisk() const
{
    QJsonObject root;
    root.insert(QStringLiteral("catalog"), QJsonArray::fromVariantList(m_catalog));
    root.insert(QStringLiteral("plants"), QJsonArray::fromVariantList(m_allPlants));
    QFile f(storageFilePath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
        f.close();
    }
}

int GardenEngine::computeDaysUntilWatering(const QString &lastWateredIso, int wateringDays)
{
    const QDate last = QDate::fromString(lastWateredIso, Qt::ISODate);
    if (!last.isValid()) {
        return 0;
    }
    const QDate next = last.addDays(qMax(1, wateringDays));
    return QDate::currentDate().daysTo(next);
}

QVariantList GardenEngine::plants() const
{
    QVariantList out;
    for (const QVariant &v : m_allPlants) {
        QVariantMap p = v.toMap();
        const int daysLeft = computeDaysUntilWatering(
            p.value(QStringLiteral("lastWatered")).toString(),
            p.value(QStringLiteral("wateringDays"), 5).toInt());
        p.insert(QStringLiteral("daysLeft"), daysLeft);
        QString badge;
        if (daysLeft < 0) {
            badge = QStringLiteral("%1 gün gecikti").arg(-daysLeft);
        } else if (daysLeft == 0) {
            badge = QStringLiteral("Bugün sulanmalı");
        } else {
            badge = QStringLiteral("%1 gün kaldı").arg(daysLeft);
        }
        p.insert(QStringLiteral("wateringBadge"), badge);
        p.insert(QStringLiteral("due"), daysLeft <= 0);

        const int fertDays = qBound(7, p.value(QStringLiteral("fertilizeDays"), 30).toInt(), 180);
        const QString lastFert = p.value(QStringLiteral("lastFertilized")).toString();
        const int fertLeft = lastFert.isEmpty() ? 0 : computeDaysUntilWatering(lastFert, fertDays);
        QString fertBadge;
        if (lastFert.isEmpty()) {
            fertBadge = QStringLiteral("Gübre kaydı yok");
        } else if (fertLeft < 0) {
            fertBadge = QStringLiteral("Gübre %1g gecikti").arg(-fertLeft);
        } else if (fertLeft == 0) {
            fertBadge = QStringLiteral("Bugün gübrelenmeli");
        } else {
            fertBadge = QStringLiteral("Gübre: %1g").arg(fertLeft);
        }
        p.insert(QStringLiteral("fertilizeDays"), fertDays);
        p.insert(QStringLiteral("fertilizeBadge"), fertBadge);
        p.insert(QStringLiteral("fertilizeDue"), !lastFert.isEmpty() && fertLeft <= 0);
        p.insert(QStringLiteral("photoUrl"), p.value(QStringLiteral("photoUrl")).toString());

        if (m_onlyDueWatering && daysLeft > 0) {
            continue;
        }
        if (!m_searchQuery.trimmed().isEmpty()) {
            const QString q = m_searchQuery.trimmed();
            const bool hit = p.value(QStringLiteral("name")).toString().contains(q, Qt::CaseInsensitive)
                || p.value(QStringLiteral("species")).toString().contains(q, Qt::CaseInsensitive)
                || p.value(QStringLiteral("location")).toString().contains(q, Qt::CaseInsensitive);
            if (!hit) continue;
        }
        out.append(p);
    }
    return out;
}

int GardenEngine::dueCount() const
{
    int count = 0;
    for (const QVariant &v : m_allPlants) {
        const QVariantMap p = v.toMap();
        const int daysLeft = computeDaysUntilWatering(
            p.value(QStringLiteral("lastWatered")).toString(),
            p.value(QStringLiteral("wateringDays"), 5).toInt());
        if (daysLeft <= 0) ++count;
    }
    return count;
}

QString GardenEngine::seasonalTip() const
{
    const int m = QDate::currentDate().month();
    if (m >= 3 && m <= 5) {
        return QStringLiteral("İlkbahar İpucu: Büyüme dönemi başladı — sulamayı kademeli artırın ve ayda 1 dengeli sıvı gübre verin.");
    }
    if (m >= 6 && m <= 8) {
        return QStringLiteral("Yaz İpucu: Sıcak günlerde toprağı sık kontrol edin; öğle güneşinden koruyup yaprakları akşam nemlendirin.");
    }
    if (m >= 9 && m <= 11) {
        return QStringLiteral("Sonbahar İpucu: Günler kısalıyor — sulama aralığını uzatmaya ve gübrelemeyi azaltmaya başlayın.");
    }
    return QStringLiteral("Kış İpucu: Bitkiler dinlenme döneminde — toprağın üstü iyice kurumadan sulamayın, kaloriferden uzak tutun.");
}

void GardenEngine::setSearchQuery(const QString &q)
{
    if (m_searchQuery == q) return;
    m_searchQuery = q;
    m_selectedIndex = 0;
    emit plantsChanged();
    emit selectionChanged();
}

QVariantMap GardenEngine::selectedPlant() const
{
    const QVariantList list = plants();
    if (m_selectedIndex < 0 || m_selectedIndex >= list.size()) {
        return {};
    }
    return list.at(m_selectedIndex).toMap();
}

void GardenEngine::setSelectedIndex(int idx)
{
    const QVariantList list = plants();
    if (idx < 0 || idx >= list.size()) {
        return;
    }
    m_selectedIndex = idx;
    emit selectionChanged();
}

void GardenEngine::setOnlyDueWatering(bool v)
{
    if (m_onlyDueWatering == v) {
        return;
    }
    m_onlyDueWatering = v;
    m_selectedIndex = 0;
    emit plantsChanged();
    emit selectionChanged();
}

bool GardenEngine::addPlant(const QString &name,
                            const QString &species,
                            const QString &location,
                            const QString &lightNeed,
                            int wateringDays,
                            const QString &careTip,
                            int fertilizeDays)
{
    if (name.trimmed().isEmpty()) {
        setStatus(QStringLiteral("Bitki adı boş olamaz."));
        return false;
    }
    QVariantMap p;
    p.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
    p.insert(QStringLiteral("name"), name.trimmed());
    p.insert(QStringLiteral("species"), species.trimmed().isEmpty() ? name.trimmed() : species.trimmed());
    p.insert(QStringLiteral("location"), location.trimmed().isEmpty() ? QStringLiteral("Salon") : location.trimmed());
    p.insert(QStringLiteral("lightNeed"), lightNeed.trimmed().isEmpty() ? QStringLiteral("Yarı Gölge") : lightNeed.trimmed());
    p.insert(QStringLiteral("wateringDays"), qBound(1, wateringDays, 60));
    p.insert(QStringLiteral("fertilizeDays"), qBound(7, fertilizeDays, 180));
    p.insert(QStringLiteral("careTip"), careTip.trimmed());
    p.insert(QStringLiteral("lastWatered"), QDate::currentDate().toString(Qt::ISODate));
    p.insert(QStringLiteral("lastFertilized"), QString());
    p.insert(QStringLiteral("photoUrl"), QString());
    p.insert(QStringLiteral("logs"), QVariantList());

    m_allPlants.prepend(p);
    m_selectedIndex = 0;
    saveToDisk();
    emit plantsChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Bahçeye eklendi: %1").arg(name.trimmed()));
    return true;
}

bool GardenEngine::updateSelectedPlant(const QString &name,
                                       const QString &species,
                                       const QString &location,
                                       const QString &lightNeed,
                                       int wateringDays,
                                       int fertilizeDays,
                                       const QString &careTip)
{
    const QVariantMap sel = selectedPlant();
    if (sel.isEmpty() || name.trimmed().isEmpty()) {
        return false;
    }
    const QString id = sel.value(QStringLiteral("id")).toString();
    for (int i = 0; i < m_allPlants.size(); ++i) {
        QVariantMap p = m_allPlants.at(i).toMap();
        if (p.value(QStringLiteral("id")).toString() == id) {
            p.insert(QStringLiteral("name"), name.trimmed());
            p.insert(QStringLiteral("species"), species.trimmed().isEmpty() ? name.trimmed() : species.trimmed());
            p.insert(QStringLiteral("location"), location.trimmed().isEmpty() ? QStringLiteral("Salon") : location.trimmed());
            p.insert(QStringLiteral("lightNeed"), lightNeed.trimmed().isEmpty() ? QStringLiteral("Yarı Gölge") : lightNeed.trimmed());
            p.insert(QStringLiteral("wateringDays"), qBound(1, wateringDays, 60));
            p.insert(QStringLiteral("fertilizeDays"), qBound(7, fertilizeDays, 180));
            p.insert(QStringLiteral("careTip"), careTip.trimmed());
            m_allPlants[i] = p;
            saveToDisk();
            emit plantsChanged();
            emit selectionChanged();
            setStatus(QStringLiteral("Bitki güncellendi: %1").arg(name.trimmed()));
            return true;
        }
    }
    return false;
}

void GardenEngine::waterAllDuePlants()
{
    int watered = 0;
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    for (int i = 0; i < m_allPlants.size(); ++i) {
        QVariantMap p = m_allPlants.at(i).toMap();
        const int daysLeft = computeDaysUntilWatering(
            p.value(QStringLiteral("lastWatered")).toString(),
            p.value(QStringLiteral("wateringDays"), 5).toInt());
        if (daysLeft <= 0) {
            p.insert(QStringLiteral("lastWatered"), today);
            QVariantList logs = p.value(QStringLiteral("logs")).toList();
            logs.prepend(QVariantMap{
                {QStringLiteral("date"), today},
                {QStringLiteral("note"), QStringLiteral("Toplu sulama yapıldı.")},
                {QStringLiteral("heightCm"), 0},
            });
            p.insert(QStringLiteral("logs"), logs);
            m_allPlants[i] = p;
            ++watered;
        }
    }
    if (watered > 0) {
        saveToDisk();
        emit plantsChanged();
        emit selectionChanged();
        setStatus(QStringLiteral("%1 bitki sulandı.").arg(watered));
    }
}

void GardenEngine::fertilizeSelectedPlant()
{
    const QVariantMap sel = selectedPlant();
    if (sel.isEmpty()) return;
    const QString id = sel.value(QStringLiteral("id")).toString();
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    for (int i = 0; i < m_allPlants.size(); ++i) {
        QVariantMap p = m_allPlants.at(i).toMap();
        if (p.value(QStringLiteral("id")).toString() == id) {
            p.insert(QStringLiteral("lastFertilized"), today);
            QVariantList logs = p.value(QStringLiteral("logs")).toList();
            logs.prepend(QVariantMap{
                {QStringLiteral("date"), today},
                {QStringLiteral("note"), QStringLiteral("Gübreleme yapıldı.")},
                {QStringLiteral("heightCm"), 0},
            });
            p.insert(QStringLiteral("logs"), logs);
            m_allPlants[i] = p;
            break;
        }
    }
    saveToDisk();
    emit plantsChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Gübreleme kaydedildi: %1").arg(sel.value(QStringLiteral("name")).toString()));
}

void GardenEngine::setSelectedPlantPhoto(const QString &photoPathOrUrl)
{
    const QVariantMap sel = selectedPlant();
    if (sel.isEmpty()) return;
    QString urlStr = photoPathOrUrl.trimmed();
    if (!urlStr.isEmpty() && !urlStr.startsWith(QStringLiteral("file://"))) {
        urlStr = QUrl::fromLocalFile(urlStr).toString();
    }
    const QString id = sel.value(QStringLiteral("id")).toString();
    for (int i = 0; i < m_allPlants.size(); ++i) {
        QVariantMap p = m_allPlants.at(i).toMap();
        if (p.value(QStringLiteral("id")).toString() == id) {
            p.insert(QStringLiteral("photoUrl"), urlStr);
            m_allPlants[i] = p;
            break;
        }
    }
    saveToDisk();
    emit plantsChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Bitki fotoğrafı güncellendi."));
}

void GardenEngine::waterSelectedPlant()
{
    const QVariantMap sel = selectedPlant();
    if (sel.isEmpty()) {
        return;
    }
    const QString id = sel.value(QStringLiteral("id")).toString();
    for (int i = 0; i < m_allPlants.size(); ++i) {
        QVariantMap p = m_allPlants.at(i).toMap();
        if (p.value(QStringLiteral("id")).toString() == id) {
            p.insert(QStringLiteral("lastWatered"), QDate::currentDate().toString(Qt::ISODate));
            QVariantList logs = p.value(QStringLiteral("logs")).toList();
            logs.prepend(QVariantMap{
                {QStringLiteral("date"), QDate::currentDate().toString(Qt::ISODate)},
                {QStringLiteral("note"), QStringLiteral("Sulama yapıldı.")},
                {QStringLiteral("heightCm"), 0},
            });
            p.insert(QStringLiteral("logs"), logs);
            m_allPlants[i] = p;
            break;
        }
    }
    saveToDisk();
    emit plantsChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Sulama kaydedildi: %1").arg(sel.value(QStringLiteral("name")).toString()));
}

void GardenEngine::addGrowthLog(const QString &note, int heightCm)
{
    const QVariantMap sel = selectedPlant();
    if (sel.isEmpty() || note.trimmed().isEmpty()) {
        return;
    }
    const QString id = sel.value(QStringLiteral("id")).toString();
    for (int i = 0; i < m_allPlants.size(); ++i) {
        QVariantMap p = m_allPlants.at(i).toMap();
        if (p.value(QStringLiteral("id")).toString() == id) {
            QVariantList logs = p.value(QStringLiteral("logs")).toList();
            logs.prepend(QVariantMap{
                {QStringLiteral("date"), QDate::currentDate().toString(Qt::ISODate)},
                {QStringLiteral("note"), note.trimmed()},
                {QStringLiteral("heightCm"), qMax(0, heightCm)},
            });
            p.insert(QStringLiteral("logs"), logs);
            m_allPlants[i] = p;
            break;
        }
    }
    saveToDisk();
    emit plantsChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Gelişim notu eklendi."));
}

void GardenEngine::deleteSelectedPlant()
{
    const QVariantMap sel = selectedPlant();
    if (sel.isEmpty()) {
        return;
    }
    const QString id = sel.value(QStringLiteral("id")).toString();
    for (int i = 0; i < m_allPlants.size(); ++i) {
        if (m_allPlants.at(i).toMap().value(QStringLiteral("id")).toString() == id) {
            m_allPlants.removeAt(i);
            break;
        }
    }
    m_selectedIndex = 0;
    saveToDisk();
    emit plantsChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Bitki kaldırıldı."));
}

QVariantList GardenEngine::identifyByTraits(const QString &leafShape,
                                            const QString &flowerColor,
                                            const QString &form,
                                            const QString &specialTrait)
{
    QList<QPair<int, QVariantMap>> scored;
    for (const QVariant &v : m_catalog) {
        QVariantMap item = v.toMap();
        int score = 0;
        if (item.value(QStringLiteral("leafShape")).toString() == leafShape) {
            score += 40;
        }
        if (item.value(QStringLiteral("flowerColor")).toString() == flowerColor) {
            score += 30;
        }
        if (item.value(QStringLiteral("form")).toString() == form) {
            score += 20;
        }
        if (specialTrait != QStringLiteral("Yok")
            && item.value(QStringLiteral("specialTrait")).toString() == specialTrait) {
            score += 10;
        }
        if (score > 0) {
            item.insert(QStringLiteral("matchScore"), qMin(100, score));
            scored.append({score, item});
        }
    }

    std::sort(scored.begin(), scored.end(),
              [](const auto &a, const auto &b) { return a.first > b.first; });

    m_identifyResults.clear();
    for (int i = 0; i < qMin(4, static_cast<int>(scored.size())); ++i) {
        m_identifyResults.append(scored.at(i).second);
    }
    emit identifyChanged();
    setStatus(QStringLiteral("%1 olası bitki türü eşleşti.").arg(m_identifyResults.size()));
    return m_identifyResults;
}

QString GardenEngine::analyzePlantPhoto(const QString &photoPathOrUrl)
{
    QString path = photoPathOrUrl.trimmed();
    if (path.startsWith(QStringLiteral("file://"))) {
        path = QUrl(path).toLocalFile();
    }
    QImage img(path);
    if (img.isNull()) {
        setStatus(QStringLiteral("Fotoğraf okunamadı: %1").arg(path));
        return m_detectedPhotoFlowerColor;
    }

    m_identifyPhotoUrl = QUrl::fromLocalFile(path).toString();
    const QImage small = img.scaled(64, 64, Qt::KeepAspectRatio, Qt::FastTransformation)
                             .convertToFormat(QImage::Format_RGB32);

    int redCount = 0;
    int pinkPurpleCount = 0;
    int yellowCount = 0;
    int whiteCount = 0;
    int total = 0;

    for (int y = 0; y < small.height(); ++y) {
        for (int x = 0; x < small.width(); ++x) {
            const QColor c = small.pixelColor(x, y);
            const int r = c.red();
            const int g = c.green();
            const int b = c.blue();
            total++;
            if (r > 180 && g < 90 && b < 90) {
                redCount++;
            } else if (r > 150 && b > 130 && g < 130) {
                pinkPurpleCount++;
            } else if (r > 190 && g > 160 && b < 90) {
                yellowCount++;
            } else if (r > 220 && g > 220 && b > 220) {
                whiteCount++;
            }
        }
    }

    const int threshold = qMax(10, total / 25);
    if (redCount >= threshold && redCount >= pinkPurpleCount && redCount >= yellowCount) {
        m_detectedPhotoFlowerColor = QStringLiteral("Kırmızı");
    } else if (pinkPurpleCount >= threshold && pinkPurpleCount >= yellowCount) {
        m_detectedPhotoFlowerColor = QStringLiteral("Pembe / Mor");
    } else if (yellowCount >= threshold) {
        m_detectedPhotoFlowerColor = QStringLiteral("Sarı / Turuncu");
    } else if (whiteCount >= total / 8) {
        m_detectedPhotoFlowerColor = QStringLiteral("Beyaz");
    } else {
        m_detectedPhotoFlowerColor = QStringLiteral("Çiçeksiz");
    }

    emit identifyChanged();
    setStatus(QStringLiteral("Fotoğraf analiz edildi — baskın çiçek rengi: %1").arg(m_detectedPhotoFlowerColor));
    return m_detectedPhotoFlowerColor;
}

bool GardenEngine::addSpeciesToCatalog(const QString &species,
                                       const QString &leafShape,
                                       const QString &flowerColor,
                                       const QString &form,
                                       const QString &specialTrait,
                                       int wateringDays,
                                       const QString &lightNeed,
                                       const QString &careTip)
{
    if (species.trimmed().isEmpty()) {
        setStatus(QStringLiteral("Tür adı boş olamaz."));
        return false;
    }
    QVariantMap m;
    m.insert(QStringLiteral("species"), species.trimmed());
    m.insert(QStringLiteral("leafShape"), leafShape);
    m.insert(QStringLiteral("flowerColor"), flowerColor);
    m.insert(QStringLiteral("form"), form);
    m.insert(QStringLiteral("specialTrait"), specialTrait);
    m.insert(QStringLiteral("wateringDays"), qBound(1, wateringDays, 60));
    m.insert(QStringLiteral("lightNeed"), lightNeed);
    m.insert(QStringLiteral("careTip"), careTip.trimmed());

    m_catalog.prepend(m);
    saveToDisk();
    setStatus(QStringLiteral("Yeni tür kataloğa eklendi: %1").arg(species.trimmed()));
    return true;
}
