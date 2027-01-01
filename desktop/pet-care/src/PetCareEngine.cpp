#include "PetCareEngine.h"

#include <QClipboard>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>
#include <algorithm>

PetCareEngine::PetCareEngine(QObject *parent)
    : QObject(parent)
{
    loadFromDisk();
    if (m_breedCatalog.isEmpty()) {
        seedBreedCatalog();
    }
    if (m_allPets.isEmpty()) {
        seedSamplePets();
    }
}

void PetCareEngine::setStatus(const QString &msg)
{
    m_statusMessage = msg;
    emit statusMessageChanged();
}

QString PetCareEngine::storageFilePath() const
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return QDir(dir).filePath(QStringLiteral("petcare.json"));
}

void PetCareEngine::seedBreedCatalog()
{
    auto add = [&](const QString &grp, const QString &name, const QString &coat,
                   const QString &color, const QString &ear, const QString &size, const QString &tip) {
        m_breedCatalog.append(QVariantMap{
            {QStringLiteral("speciesGroup"), grp},
            {QStringLiteral("breed"), name},
            {QStringLiteral("coatLength"), coat},
            {QStringLiteral("colorPattern"), color},
            {QStringLiteral("earFaceShape"), ear},
            {QStringLiteral("sizeClass"), size},
            {QStringLiteral("careTip"), tip},
        });
    };

    add(QStringLiteral("Kedi"), QStringLiteral("Tekir (Anadolu Kedisi)"), QStringLiteral("Kısa"),
        QStringLiteral("Tekir / Çizgili"), QStringLiteral("Dik Kulak"), QStringLiteral("Orta"),
        QStringLiteral("Dayanıklı ve enerjiktir; düzenli iç/dış parazit ve karma aşı önemlidir."));
    add(QStringLiteral("Kedi"), QStringLiteral("British Shorthair"), QStringLiteral("Kısa"),
        QStringLiteral("Gri / Mavi"), QStringLiteral("Dik Kulak"), QStringLiteral("Orta"),
        QStringLiteral("Kilo almaya yatkındır; porsiyon kontrollü mama ve kalp kontrolleri önerilir."));
    add(QStringLiteral("Kedi"), QStringLiteral("Scottish Fold"), QStringLiteral("Kısa"),
        QStringLiteral("Gri / Mavi"), QStringLiteral("Kıvrık / Düşük Kulak"), QStringLiteral("Orta"),
        QStringLiteral("Eklem ve kulak temizliği takibi önemlidir."));
    add(QStringLiteral("Kedi"), QStringLiteral("Van Kedisi"), QStringLiteral("Uzun"),
        QStringLiteral("Beyaz"), QStringLiteral("Dik Kulak"), QStringLiteral("Orta"),
        QStringLiteral("Tüy bakımı için haftada 2–3 kez tarama önerilir."));
    add(QStringLiteral("Köpek"), QStringLiteral("Golden Retriever"), QStringLiteral("Uzun"),
        QStringLiteral("Sarman / Altın"), QStringLiteral("Kıvrık / Düşük Kulak"), QStringLiteral("Büyük"),
        QStringLiteral("Günlük yürüyüş, tüy tarama ve düzenli kuduz/karma/parazit takibi gerekir."));
    add(QStringLiteral("Köpek"), QStringLiteral("Poodle (Kaniş)"), QStringLiteral("Orta"),
        QStringLiteral("Beyaz"), QStringLiteral("Kıvrık / Düşük Kulak"), QStringLiteral("Küçük"),
        QStringLiteral("Kıvırcık tüyleri düzenli tıraş ve kulak bakımı ister."));
    add(QStringLiteral("Kuş"), QStringLiteral("Muhabbet Kuşu"), QStringLiteral("Kısa"),
        QStringLiteral("Renkli / Yeşil-Mavi"), QStringLiteral("Kıvrık Gaga"), QStringLiteral("Küçük"),
        QStringLiteral("Cereyandan koruyun; gaga ve ayak çevresinde kabuklanma/mantar belirtilerine dikkat edin."));
    add(QStringLiteral("Kuş"), QStringLiteral("Maskeli Aşk Kuşu (Agapornis)"), QStringLiteral("Kısa"),
        QStringLiteral("Renkli / Siyah Maskeli"), QStringLiteral("Kıvrık Gaga"), QStringLiteral("Küçük"),
        QStringLiteral("Sosyal ve kemirgendir; taze su, geniş kafes ve stres/travma sonrası sakin ortam gerekir."));
    add(QStringLiteral("Kuş"), QStringLiteral("Sultan Papağanı"), QStringLiteral("Kısa"),
        QStringLiteral("Gri / Sarı Yanak"), QStringLiteral("Kıvrık Gaga"), QStringLiteral("Orta"),
        QStringLiteral("İbikli ve sosyal bir türdür; dengeli tohum + sebze beslenmesi önerilir."));
    add(QStringLiteral("Tavşan"), QStringLiteral("Hollanda Lop Tavşanı"), QStringLiteral("Orta"),
        QStringLiteral("Benekli / Alacalı"), QStringLiteral("Kıvrık / Düşük Kulak"), QStringLiteral("Küçük"),
        QStringLiteral("Sınırsız kuru ot (timothy) ve taze su temel besinidir."));
}

QVariantList PetCareEngine::defaultVaccinesForSpecies(const QString &speciesGroup)
{
    const QString today = QDate::currentDate().toString(Qt::ISODate);
    if (speciesGroup == QStringLiteral("Kedi")) {
        return {
            QVariantMap{{QStringLiteral("name"), QStringLiteral("Karma Aşı")}, {QStringLiteral("intervalDays"), 365}, {QStringLiteral("lastDone"), today}},
            QVariantMap{{QStringLiteral("name"), QStringLiteral("Kuduz Aşısı")}, {QStringLiteral("intervalDays"), 365}, {QStringLiteral("lastDone"), today}},
            QVariantMap{{QStringLiteral("name"), QStringLiteral("İç Parazit")}, {QStringLiteral("intervalDays"), 60}, {QStringLiteral("lastDone"), today}},
            QVariantMap{{QStringLiteral("name"), QStringLiteral("Dış Parazit")}, {QStringLiteral("intervalDays"), 30}, {QStringLiteral("lastDone"), today}},
        };
    }
    if (speciesGroup == QStringLiteral("Köpek")) {
        return {
            QVariantMap{{QStringLiteral("name"), QStringLiteral("Karma Aşı")}, {QStringLiteral("intervalDays"), 365}, {QStringLiteral("lastDone"), today}},
            QVariantMap{{QStringLiteral("name"), QStringLiteral("Kuduz Aşısı")}, {QStringLiteral("intervalDays"), 365}, {QStringLiteral("lastDone"), today}},
            QVariantMap{{QStringLiteral("name"), QStringLiteral("Bronşin Aşısı")}, {QStringLiteral("intervalDays"), 365}, {QStringLiteral("lastDone"), today}},
            QVariantMap{{QStringLiteral("name"), QStringLiteral("İç / Dış Parazit")}, {QStringLiteral("intervalDays"), 30}, {QStringLiteral("lastDone"), today}},
        };
    }
    return {
        QVariantMap{{QStringLiteral("name"), QStringLiteral("Genel Veteriner Kontrolü")}, {QStringLiteral("intervalDays"), 180}, {QStringLiteral("lastDone"), today}},
        QVariantMap{{QStringLiteral("name"), QStringLiteral("Gaga / Tırnak & Parazit Kontrolü")}, {QStringLiteral("intervalDays"), 90}, {QStringLiteral("lastDone"), today}},
    };
}

void PetCareEngine::seedSamplePets()
{
    addPet(QStringLiteral("Pamuk"), QStringLiteral("Kedi"), QStringLiteral("Tekir (Anadolu Kedisi)"),
           QStringLiteral("2024-05-10"), QStringLiteral("TR-900112233445"),
           QStringLiteral("Bilinen alerji yok"), QStringLiteral("Zethropol Veteriner Kliniği"),
           QStringLiteral("0555 000 00 00"), QStringLiteral("Günde 2 öğün kısırlaştırılmış kedi maması"));
    addPet(QStringLiteral("Maviş"), QStringLiteral("Kuş"), QStringLiteral("Muhabbet Kuşu"),
           QStringLiteral("2025-02-01"), QStringLiteral("-"),
           QStringLiteral("Cereyana hassas"), QStringLiteral("Egzotik Kuş Veterineri"),
           QStringLiteral("0555 111 22 33"), QStringLiteral("Kaliteli karışık yem + haftada 2 gün taze yeşillik"));
}

void PetCareEngine::loadFromDisk()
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
    m_breedCatalog = root.value(QStringLiteral("breedCatalog")).toArray().toVariantList();
    m_allPets = root.value(QStringLiteral("pets")).toArray().toVariantList();
}

void PetCareEngine::saveToDisk() const
{
    QJsonObject root;
    root.insert(QStringLiteral("schema_version"), 1);
    root.insert(QStringLiteral("breedCatalog"), QJsonArray::fromVariantList(m_breedCatalog));
    root.insert(QStringLiteral("pets"), QJsonArray::fromVariantList(m_allPets));
    QFile f(storageFilePath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
        f.close();
    }
}

int PetCareEngine::computeDaysUntilDue(const QString &lastDoneIso, int intervalDays)
{
    const QDate last = QDate::fromString(lastDoneIso, Qt::ISODate);
    if (!last.isValid()) {
        return 0;
    }
    return QDate::currentDate().daysTo(last.addDays(qMax(1, intervalDays)));
}

QVariantList PetCareEngine::pets() const
{
    QVariantList out;
    for (const QVariant &v : m_allPets) {
        QVariantMap p = v.toMap();
        QVariantList enrichedVax;
        int dueSoonCount = 0;
        for (const QVariant &vv : p.value(QStringLiteral("vaccines")).toList()) {
            QVariantMap vm = vv.toMap();
            const int days = computeDaysUntilDue(vm.value(QStringLiteral("lastDone")).toString(),
                                                 vm.value(QStringLiteral("intervalDays"), 365).toInt());
            vm.insert(QStringLiteral("daysLeft"), days);
            QString statusText;
            if (days < 0) {
                statusText = QStringLiteral("%1 gün gecikti").arg(-days);
                dueSoonCount++;
            } else if (days <= 7) {
                statusText = QStringLiteral("%1 gün içinde").arg(days);
                dueSoonCount++;
            } else {
                statusText = QStringLiteral("%1 gün kaldı").arg(days);
            }
            vm.insert(QStringLiteral("statusText"), statusText);
            vm.insert(QStringLiteral("urgent"), days <= 7);
            enrichedVax.append(vm);
        }
        p.insert(QStringLiteral("vaccines"), enrichedVax);
        p.insert(QStringLiteral("dueCount"), dueSoonCount);
        p.insert(QStringLiteral("photoUrl"), p.value(QStringLiteral("photoUrl")).toString());
        if (!m_searchQuery.trimmed().isEmpty()) {
            const QString q = m_searchQuery.trimmed();
            const bool hit = p.value(QStringLiteral("name")).toString().contains(q, Qt::CaseInsensitive)
                || p.value(QStringLiteral("breed")).toString().contains(q, Qt::CaseInsensitive)
                || p.value(QStringLiteral("speciesGroup")).toString().contains(q, Qt::CaseInsensitive);
            if (!hit) continue;
        }
        out.append(p);
    }
    return out;
}

QVariantMap PetCareEngine::selectedPet() const
{
    const QVariantList list = pets();
    if (m_selectedIndex < 0 || m_selectedIndex >= list.size()) {
        return {};
    }
    return list.at(m_selectedIndex).toMap();
}

void PetCareEngine::setSelectedIndex(int idx)
{
    const QVariantList list = pets();
    if (idx < 0 || idx >= list.size()) {
        return;
    }
    m_selectedIndex = idx;
    emit selectionChanged();
}

void PetCareEngine::setSearchQuery(const QString &q)
{
    if (m_searchQuery == q) return;
    m_searchQuery = q;
    m_selectedIndex = 0;
    emit petsChanged();
    emit selectionChanged();
}

void PetCareEngine::deleteSelectedPet()
{
    const QVariantMap sel = selectedPet();
    if (sel.isEmpty()) return;
    const QString id = sel.value(QStringLiteral("id")).toString();
    for (int i = 0; i < m_allPets.size(); ++i) {
        if (m_allPets.at(i).toMap().value(QStringLiteral("id")).toString() == id) {
            m_allPets.removeAt(i);
            break;
        }
    }
    m_selectedIndex = 0;
    saveToDisk();
    emit petsChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Evcil hayvan kaydı silindi."));
}

void PetCareEngine::setSelectedPetPhoto(const QString &photoPathOrUrl)
{
    const QVariantMap sel = selectedPet();
    if (sel.isEmpty()) return;
    QString urlStr = photoPathOrUrl.trimmed();
    if (!urlStr.isEmpty() && !urlStr.startsWith(QStringLiteral("file://"))) {
        urlStr = QUrl::fromLocalFile(urlStr).toString();
    }
    const QString id = sel.value(QStringLiteral("id")).toString();
    for (int i = 0; i < m_allPets.size(); ++i) {
        QVariantMap p = m_allPets.at(i).toMap();
        if (p.value(QStringLiteral("id")).toString() == id) {
            p.insert(QStringLiteral("photoUrl"), urlStr);
            m_allPets[i] = p;
            break;
        }
    }
    saveToDisk();
    emit petsChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Evcil hayvan fotoğrafı güncellendi."));
}

bool PetCareEngine::addPet(const QString &name,
                           const QString &speciesGroup,
                           const QString &breed,
                           const QString &birthDateIso,
                           const QString &microchip,
                           const QString &allergies,
                           const QString &vetClinic,
                           const QString &vetPhone,
                           const QString &foodNote)
{
    if (name.trimmed().isEmpty()) {
        setStatus(QStringLiteral("Evcil hayvan adı boş olamaz."));
        return false;
    }
    QVariantMap p;
    p.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
    p.insert(QStringLiteral("name"), name.trimmed());
    p.insert(QStringLiteral("speciesGroup"), speciesGroup.trimmed().isEmpty() ? QStringLiteral("Kedi") : speciesGroup.trimmed());
    p.insert(QStringLiteral("breed"), breed.trimmed().isEmpty() ? QStringLiteral("Bilinmiyor") : breed.trimmed());
    p.insert(QStringLiteral("birthDate"), birthDateIso.trimmed());
    p.insert(QStringLiteral("microchip"), microchip.trimmed());
    p.insert(QStringLiteral("allergies"), allergies.trimmed());
    p.insert(QStringLiteral("vetClinic"), vetClinic.trimmed());
    p.insert(QStringLiteral("vetPhone"), vetPhone.trimmed());
    p.insert(QStringLiteral("foodNote"), foodNote.trimmed());
    p.insert(QStringLiteral("photoUrl"), QString());
    p.insert(QStringLiteral("vaccines"), defaultVaccinesForSpecies(speciesGroup));
    p.insert(QStringLiteral("appointments"), QVariantList());
    p.insert(QStringLiteral("healthLogs"), QVariantList());

    m_allPets.prepend(p);
    m_selectedIndex = 0;
    saveToDisk();
    emit petsChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Eklendi: %1").arg(name.trimmed()));
    return true;
}

void PetCareEngine::markVaccineDone(int vaccineIndex)
{
    if (m_selectedIndex < 0 || m_selectedIndex >= m_allPets.size()) {
        return;
    }
    QVariantMap pet = m_allPets.at(m_selectedIndex).toMap();
    QVariantList vax = pet.value(QStringLiteral("vaccines")).toList();
    if (vaccineIndex < 0 || vaccineIndex >= vax.size()) {
        return;
    }
    QVariantMap item = vax.at(vaccineIndex).toMap();
    item.insert(QStringLiteral("lastDone"), QDate::currentDate().toString(Qt::ISODate));
    vax[vaccineIndex] = item;
    pet.insert(QStringLiteral("vaccines"), vax);
    m_allPets[m_selectedIndex] = pet;
    saveToDisk();
    emit petsChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Aşı / bakım yapıldı olarak güncellendi: %1").arg(item.value(QStringLiteral("name")).toString()));
}

void PetCareEngine::addAppointment(const QString &dateText, const QString &clinic, const QString &reason)
{
    if (m_selectedIndex < 0 || m_selectedIndex >= m_allPets.size() || dateText.trimmed().isEmpty()) {
        return;
    }
    QVariantMap pet = m_allPets.at(m_selectedIndex).toMap();
    QVariantList apps = pet.value(QStringLiteral("appointments")).toList();
    apps.prepend(QVariantMap{
        {QStringLiteral("date"), dateText.trimmed()},
        {QStringLiteral("clinic"), clinic.trimmed()},
        {QStringLiteral("reason"), reason.trimmed()},
    });
    pet.insert(QStringLiteral("appointments"), apps);
    m_allPets[m_selectedIndex] = pet;
    saveToDisk();
    emit petsChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Veteriner randevusu kaydedildi."));
}

void PetCareEngine::addHealthLog(double weightKg, const QString &note)
{
    if (m_selectedIndex < 0 || m_selectedIndex >= m_allPets.size() || note.trimmed().isEmpty()) {
        return;
    }
    QVariantMap pet = m_allPets.at(m_selectedIndex).toMap();
    QVariantList logs = pet.value(QStringLiteral("healthLogs")).toList();
    logs.prepend(QVariantMap{
        {QStringLiteral("date"), QDate::currentDate().toString(Qt::ISODate)},
        {QStringLiteral("weightKg"), weightKg},
        {QStringLiteral("note"), note.trimmed()},
    });
    pet.insert(QStringLiteral("healthLogs"), logs);
    m_allPets[m_selectedIndex] = pet;
    saveToDisk();
    emit petsChanged();
    emit selectionChanged();
    setStatus(QStringLiteral("Sağlık / kilo kaydı eklendi."));
}

QVariantList PetCareEngine::identifyBreed(const QString &speciesGroup,
                                          const QString &coatLength,
                                          const QString &colorPattern,
                                          const QString &earFaceShape,
                                          const QString &sizeClass)
{
    QList<QPair<int, QVariantMap>> scored;
    for (const QVariant &v : m_breedCatalog) {
        QVariantMap item = v.toMap();
        if (item.value(QStringLiteral("speciesGroup")).toString() != speciesGroup) {
            continue;
        }
        int score = 20;
        if (item.value(QStringLiteral("coatLength")).toString() == coatLength) score += 20;
        if (item.value(QStringLiteral("colorPattern")).toString() == colorPattern) score += 25;
        if (item.value(QStringLiteral("earFaceShape")).toString() == earFaceShape) score += 20;
        if (item.value(QStringLiteral("sizeClass")).toString() == sizeClass) score += 15;
        item.insert(QStringLiteral("matchScore"), qMin(100, score));
        scored.append({score, item});
    }
    std::sort(scored.begin(), scored.end(), [](const auto &a, const auto &b) { return a.first > b.first; });

    m_breedResults.clear();
    for (int i = 0; i < qMin(4, static_cast<int>(scored.size())); ++i) {
        m_breedResults.append(scored.at(i).second);
    }
    emit breedChanged();
    setStatus(QStringLiteral("%1 olası ırk/tür bulundu.").arg(m_breedResults.size()));
    return m_breedResults;
}

bool PetCareEngine::addBreedToCatalog(const QString &speciesGroup,
                                      const QString &breedName,
                                      const QString &coatLength,
                                      const QString &colorPattern,
                                      const QString &earFaceShape,
                                      const QString &sizeClass,
                                      const QString &careTip)
{
    if (breedName.trimmed().isEmpty()) {
        return false;
    }
    m_breedCatalog.prepend(QVariantMap{
        {QStringLiteral("speciesGroup"), speciesGroup},
        {QStringLiteral("breed"), breedName.trimmed()},
        {QStringLiteral("coatLength"), coatLength},
        {QStringLiteral("colorPattern"), colorPattern},
        {QStringLiteral("earFaceShape"), earFaceShape},
        {QStringLiteral("sizeClass"), sizeClass},
        {QStringLiteral("careTip"), careTip.trimmed()},
    });
    saveToDisk();
    setStatus(QStringLiteral("Yeni ırk kataloğa eklendi: %1").arg(breedName.trimmed()));
    return true;
}

QVariantList PetCareEngine::symptomsForSpecies(const QString &speciesGroup) const
{
    if (speciesGroup == QStringLiteral("Kuş")) {
        return {
            QVariantMap{{QStringLiteral("id"), QStringLiteral("bird_crusty_beak")}, {QStringLiteral("label"), QStringLiteral("Gaga veya ayak kenarında beyaz/süngerimsi kabuklanma (mantar/uyuz şüphesi)")}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("bird_fluffed_lethargy")}, {QStringLiteral("label"), QStringLiteral("Tüy kabartma, halsizlik, kafes tabanında durma")}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("bird_breathing_tail_bob")}, {QStringLiteral("label"), QStringLiteral("Nefes darlığı, hırıltı veya kuyruk sekmesi")}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("bird_trauma_bleeding")}, {QStringLiteral("label"), QStringLiteral("Saldırı / çarpma yarası veya kanama")}},
            QVariantMap{{QStringLiteral("id"), QStringLiteral("bird_diarrhea")}, {QStringLiteral("label"), QStringLiteral("Sulu dışkı / ishal veya iştahsızlık")}},
        };
    }
    return {
        QVariantMap{{QStringLiteral("id"), QStringLiteral("mammal_circular_hairloss")}, {QStringLiteral("label"), QStringLiteral("Dairesel tüy dökülmesi, pullanma veya kabuklanma (mantar / ringworm şüphesi)")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("mammal_ear_discharge")}, {QStringLiteral("label"), QStringLiteral("Kulak kaşıntısı, kafa sallama veya koyu akıntı")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("mammal_eye_nose_discharge")}, {QStringLiteral("label"), QStringLiteral("Göz / burun akıntısı ve sık hapşırma")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("mammal_vomit_diarrhea")}, {QStringLiteral("label"), QStringLiteral("Tekrarlayan kusma veya ishal")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("mammal_trauma_bleeding")}, {QStringLiteral("label"), QStringLiteral("Açık yara, kanama, topallama veya travma")}},
        QVariantMap{{QStringLiteral("id"), QStringLiteral("mammal_parasite")}, {QStringLiteral("label"), QStringLiteral("Pire / kene veya yoğun kaşıntı")}},
    };
}

QVariantMap PetCareEngine::evaluateSymptoms(const QString &speciesGroup, const QStringList &symptomIds)
{
    QString urgency = QStringLiteral("GÖZLEM");
    bool zoonosisRisk = false;
    QString zoonosisMessage;
    QStringList findings;
    QStringList symptomLabels;

    const QVariantList catalog = symptomsForSpecies(speciesGroup);
    for (const QVariant &v : catalog) {
        const QVariantMap m = v.toMap();
        if (symptomIds.contains(m.value(QStringLiteral("id")).toString())) {
            symptomLabels << m.value(QStringLiteral("label")).toString();
        }
    }

    if (symptomIds.contains(QStringLiteral("bird_trauma_bleeding"))
        || symptomIds.contains(QStringLiteral("bird_breathing_tail_bob"))
        || symptomIds.contains(QStringLiteral("mammal_trauma_bleeding"))) {
        urgency = QStringLiteral("ACİL VETERİNER");
        findings << QStringLiteral("Solunum sıkıntısı veya travma/kanama acil veteriner müdahalesi gerektirir.");
    }

    if (symptomIds.contains(QStringLiteral("bird_crusty_beak"))) {
        if (urgency != QStringLiteral("ACİL VETERİNER")) urgency = QStringLiteral("EN KISA SÜREDE VETERİNER");
        zoonosisRisk = true;
        zoonosisMessage = QStringLiteral("UYARI (Bulaşma / Hijyen): Gaga/ayak mantarı veya uyuz şüphesi vardır. Çıplak elle dokunmayın, tek kullanımlık eldiven kullanın, temas sonrası elleri sabunla yıkayın ve kuşu diğer kuşlardan ayırın.");
        findings << QStringLiteral("Gaga/ayak kenarında mantar (dermatofitoz) veya Knemidocoptes uyuzu şüphesi.");
    }

    if (symptomIds.contains(QStringLiteral("mammal_circular_hairloss"))) {
        if (urgency != QStringLiteral("ACİL VETERİNER")) urgency = QStringLiteral("EN KISA SÜREDE VETERİNER");
        zoonosisRisk = true;
        zoonosisMessage = QStringLiteral("YÜKSEK ZOONOZ UYARISI (İnsana Bulaşabilir): Mantar (ringworm) şüphesi vardır. Çıplak elle temas etmeyin, eldiven kullanın, temas edilen tekstilleri sıcak suda yıkayın ve diğer hayvanlardan izole edin.");
        findings << QStringLiteral("Dairesel tüy dökülmesi ve pullanma — mantar (dermatofitoz / ringworm) şüphesi.");
    }

    if (symptomIds.contains(QStringLiteral("bird_fluffed_lethargy")) || symptomIds.contains(QStringLiteral("bird_diarrhea"))) {
        if (urgency == QStringLiteral("GÖZLEM")) urgency = QStringLiteral("EN KISA SÜREDE VETERİNER");
        findings << QStringLiteral("Kuşlarda tüy kabartma ve halsizlik enfeksiyon veya stres belirtisi olabilir; sıcak ve sakin ortamda tutup kanatlı veterinerine gösterin.");
    }

    if (symptomIds.contains(QStringLiteral("mammal_eye_nose_discharge"))
        || symptomIds.contains(QStringLiteral("mammal_ear_discharge"))
        || symptomIds.contains(QStringLiteral("mammal_vomit_diarrhea"))
        || symptomIds.contains(QStringLiteral("mammal_parasite"))) {
        if (urgency == QStringLiteral("GÖZLEM")) urgency = QStringLiteral("EN KISA SÜREDE VETERİNER");
        findings << QStringLiteral("Enfeksiyon, kulak paraziti veya sindirim hassasiyeti için veteriner muayenesi önerilir.");
    }

    if (findings.isEmpty()) {
        findings << QStringLiteral("Belirti seçilmedi. Gözlemlediğiniz belirtileri işaretleyip ön değerlendirme oluşturun.");
    }

    const QVariantMap pet = selectedPet();
    QString vetSummary;
    vetSummary += QStringLiteral("VETERİNER ÖN BİLGİ ÖZETİ\n");
    vetSummary += QStringLiteral("- Hayvan: %1 (%2 / %3)\n")
                      .arg(pet.value(QStringLiteral("name"), QStringLiteral("Belirtilmedi")).toString(),
                           speciesGroup,
                           pet.value(QStringLiteral("breed"), QStringLiteral("-")).toString());
    vetSummary += QStringLiteral("- Aciliyet: %1\n").arg(urgency);
    vetSummary += QStringLiteral("- Gözlemlenen Belirtiler: %1\n").arg(symptomLabels.isEmpty() ? QStringLiteral("Yok") : symptomLabels.join(QStringLiteral("; ")));
    vetSummary += QStringLiteral("- Ön Değerlendirme: %1\n").arg(findings.join(QStringLiteral(" ")));
    if (zoonosisRisk) {
        vetSummary += QStringLiteral("- Korunma Notu: %1\n").arg(zoonosisMessage);
    }
    vetSummary += QStringLiteral("*Not: Bu çıktı ön değerlendirmedir; kesin tanı ve ilaç tedavisi için veteriner hekim muayenesi esastır.");

    m_triageResult = QVariantMap{
        {QStringLiteral("urgency"), urgency},
        {QStringLiteral("zoonosisRisk"), zoonosisRisk},
        {QStringLiteral("zoonosisMessage"), zoonosisMessage},
        {QStringLiteral("findings"), findings.join(QStringLiteral("\n"))},
        {QStringLiteral("vetSummary"), vetSummary},
    };
    emit triageChanged();
    setStatus(QStringLiteral("Ön değerlendirme tamamlandı (%1).").arg(urgency));
    return m_triageResult;
}

void PetCareEngine::copyVetSummaryToClipboard()
{
    const QString text = m_triageResult.value(QStringLiteral("vetSummary")).toString();
    if (text.isEmpty()) {
        return;
    }
    if (auto *cb = QGuiApplication::clipboard()) {
        cb->setText(text);
        setStatus(QStringLiteral("Veteriner özeti panoya kopyalandı."));
    }
}

bool PetCareEngine::exportPassport(const QString &format, const QString &outputPathOrUrl)
{
    QString outPath = outputPathOrUrl.trimmed();
    if (outPath.startsWith(QStringLiteral("file://"))) {
        outPath = QUrl(outPath).toLocalFile();
    }
    const QVariantMap pet = selectedPet();
    if (outPath.isEmpty() || pet.isEmpty()) {
        return false;
    }

    QByteArray data;
    if (format.trimmed().toLower() == QStringLiteral("json")) {
        data = QJsonDocument(QJsonObject::fromVariantMap(pet)).toJson(QJsonDocument::Indented);
    } else {
        QString md;
        md += QStringLiteral("# Zethropol PetCare — Sağlık Pasaportu\n\n");
        md += QStringLiteral("- **Adı:** %1 (%2 / %3)\n")
                  .arg(pet.value(QStringLiteral("name")).toString(),
                       pet.value(QStringLiteral("speciesGroup")).toString(),
                       pet.value(QStringLiteral("breed")).toString());
        md += QStringLiteral("- **Mikroçip:** %1\n").arg(pet.value(QStringLiteral("microchip")).toString());
        md += QStringLiteral("- **Alerji / Hassasiyet:** %1\n").arg(pet.value(QStringLiteral("allergies")).toString());
        md += QStringLiteral("- **Veteriner:** %1 (%2)\n\n")
                  .arg(pet.value(QStringLiteral("vetClinic")).toString(),
                       pet.value(QStringLiteral("vetPhone")).toString());
        md += QStringLiteral("## Aşı & Parazit Takvimi\n");
        for (const QVariant &v : pet.value(QStringLiteral("vaccines")).toList()) {
            const QVariantMap vm = v.toMap();
            md += QStringLiteral("- **%1:** Son %2 (%3)\n")
                      .arg(vm.value(QStringLiteral("name")).toString(),
                           vm.value(QStringLiteral("lastDone")).toString(),
                           vm.value(QStringLiteral("statusText")).toString());
        }
        data = md.toUtf8();
    }

    QFile f(outPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setStatus(QStringLiteral("Pasaport yazılamadı: %1").arg(outPath));
        return false;
    }
    f.write(data);
    f.close();
    setStatus(QStringLiteral("Sağlık pasaportu kaydedildi: %1").arg(outPath));
    return true;
}
