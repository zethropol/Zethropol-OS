#include "ZetoneEngine.h"

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

using namespace zethropol::zetone;

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Zethropol"));
    QCoreApplication::setApplicationName(QStringLiteral("zethropol-zetone-cli"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Zethropol OS ZETONE Türkçe Ses ve Müzik Üretim Alt Sistemi CLI"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption listProfilesOpt(QStringLiteral("list-profiles"), QStringLiteral("Müzik türlerini ve Türkçe vokal profillerini listele"));
    QCommandLineOption analyzeTrOpt(QStringLiteral("analyze-tr"), QStringLiteral("Verilen Türkçe dizeyi hecele ve fonetik/IPA olarak çözümle"), QStringLiteral("text"));
    QCommandLineOption historyOpt(QStringLiteral("history"), QStringLiteral("Üretim geçmişini listele"));
    QCommandLineOption jsonOpt(QStringLiteral("json"), QStringLiteral("Çıktıyı JSON biçiminde yazdır"));
    QCommandLineOption topicOpt(QStringLiteral("topic"), QStringLiteral("Şarkı konusu"), QStringLiteral("text"));
    QCommandLineOption verseOpt(QStringLiteral("verse"), QStringLiteral("Örnek kıta veya cümle"), QStringLiteral("text"));
    QCommandLineOption genreOpt(QStringLiteral("genre"), QStringLiteral("Müzik türü kimliği"), QStringLiteral("id"), QStringLiteral("anatolian-synth"));
    QCommandLineOption vocalOpt(QStringLiteral("vocal"), QStringLiteral("Vokal/telaffuz profili kimliği"), QStringLiteral("id"), QStringLiteral("tr-female-clear"));
    QCommandLineOption moodOpt(QStringLiteral("mood"), QStringLiteral("Duygu durumu (neon-night, melancholic, energetic, epic, calm)"), QStringLiteral("mood"), QStringLiteral("neon-night"));
    QCommandLineOption tempoOpt(QStringLiteral("tempo"), QStringLiteral("Tempo (60..200 BPM)"), QStringLiteral("bpm"), QStringLiteral("112"));
    QCommandLineOption durationOpt(QStringLiteral("duration"), QStringLiteral("Süre (4..240 saniye)"), QStringLiteral("sec"), QStringLiteral("10"));
    QCommandLineOption seedOpt(QStringLiteral("seed"), QStringLiteral("Seed (-1 otomatik)"), QStringLiteral("n"), QStringLiteral("-1"));
    QCommandLineOption outputDirOpt(QStringLiteral("output-dir"), QStringLiteral("Veri/çıktı kök dizini"), QStringLiteral("dir"));
    QCommandLineOption backendOpt(QStringLiteral("backend"), QStringLiteral("Arka uç: local-dev | ancha-remote"), QStringLiteral("kind"), QStringLiteral("local-dev"));
    QCommandLineOption anchaOpt(QStringLiteral("ancha-endpoint"), QStringLiteral("ANCHA uzak orkestrasyon URL'si"), QStringLiteral("url"));
    QCommandLineOption anchaJobOpt(QStringLiteral("ancha-job"), QStringLiteral("ANCHA JSON iş paketi dosyasını doğrudan yürüt"), QStringLiteral("path"));

    parser.addOptions({
        listProfilesOpt, analyzeTrOpt, historyOpt, jsonOpt, topicOpt, verseOpt,
        genreOpt, vocalOpt, moodOpt, tempoOpt, durationOpt, seedOpt,
        outputDirOpt, backendOpt, anchaOpt, anchaJobOpt
    });
    parser.process(app);

    QTextStream out(stdout);
    QTextStream err(stderr);

    if (parser.isSet(analyzeTrOpt)) {
        const LineProsody lp = analyzeTurkishLine(parser.value(analyzeTrOpt));
        if (parser.isSet(jsonOpt)) {
            QJsonObject o;
            o.insert(QStringLiteral("original"), lp.originalLine);
            o.insert(QStringLiteral("syllabified"), lp.syllabifiedLine);
            o.insert(QStringLiteral("phonetic"), lp.phoneticLine);
            o.insert(QStringLiteral("syllableCount"), lp.syllableCount);
            o.insert(QStringLiteral("harmonyWordCount"), lp.harmonyWordCount);
            o.insert(QStringLiteral("totalWordCount"), lp.totalWordCount);
            out << QJsonDocument(o).toJson(QJsonDocument::Indented);
        } else {
            out << "Dize  : " << lp.originalLine << "\n"
                << "Hece  : " << lp.syllabifiedLine << " (" << lp.syllableCount << " hece)\n"
                << "IPA   : " << lp.phoneticLine << "\n";
        }
        return 0;
    }

    if (parser.isSet(listProfilesOpt)) {
        if (parser.isSet(jsonOpt)) {
            QJsonArray genres;
            for (const MusicProfile &m : builtinMusicProfiles()) {
                QJsonObject o;
                o.insert(QStringLiteral("id"), m.id);
                o.insert(QStringLiteral("displayName"), m.displayName);
                o.insert(QStringLiteral("defaultBpm"), m.defaultBpm);
                o.insert(QStringLiteral("musicalKey"), m.musicalKey);
                genres.append(o);
            }
            QJsonArray vocals;
            for (const VocalProfile &v : builtinVocalProfiles()) {
                QJsonObject o;
                o.insert(QStringLiteral("id"), v.id);
                o.insert(QStringLiteral("displayName"), v.displayName);
                o.insert(QStringLiteral("language"), v.languageCode);
                vocals.append(o);
            }
            QJsonObject root;
            root.insert(QStringLiteral("genres"), genres);
            root.insert(QStringLiteral("vocals"), vocals);
            out << QJsonDocument(root).toJson(QJsonDocument::Indented);
        } else {
            out << "=== Müzik Türleri ===\n";
            for (const MusicProfile &m : builtinMusicProfiles()) {
                out << m.id << " — " << m.displayName << " (" << m.musicalKey << ", " << m.defaultBpm << " BPM)\n";
            }
            out << "\n=== Vokal / Telaffuz Profilleri ===\n";
            for (const VocalProfile &v : builtinVocalProfiles()) {
                out << v.id << " — " << v.displayName << "\n";
            }
        }
        return 0;
    }

    ZetoneEngine engine(parser.value(outputDirOpt));

    if (parser.isSet(anchaJobOpt)) {
        QFile f(parser.value(anchaJobOpt));
        if (!f.open(QIODevice::ReadOnly)) {
            err << "Hata: ANCHA iş dosyası açılamadı: " << f.errorString() << "\n";
            return 1;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (!doc.isObject()) {
            err << "Hata: Geçersiz ANCHA JSON iş paketi.\n";
            return 1;
        }
        CompositionRecord rec;
        QJsonObject anchaRes;
        QString anchaErr;
        if (!engine.executeAnchaEnvelope(doc.object(), rec, &anchaRes, &anchaErr)) {
            err << "Hata: " << anchaErr << "\n";
            return 1;
        }
        out << QJsonDocument(anchaRes).toJson(QJsonDocument::Indented);
        return 0;
    }

    if (parser.isSet(historyOpt)) {
        QVector<CompositionRecord> history;
        QString loadErr;
        if (!engine.store().loadHistory(history, &loadErr)) {
            err << "Hata: " << loadErr << "\n";
            return 1;
        }
        for (const CompositionRecord &r : history) {
            out << r.createdAt << " | " << r.genreId << " | " << r.tempoBpm << " BPM | "
                << r.status << " | " << r.audioPath << "\n";
        }
        return 0;
    }

    bool backendOk = false;
    const BackendKind backend = backendKindFromString(parser.value(backendOpt), &backendOk);
    if (!backendOk) {
        err << "Hata: Geçersiz arka uç (local-dev veya ancha-remote kullanın).\n";
        return 2;
    }

    CompositionRequest req;
    req.topic = parser.value(topicOpt);
    req.sampleVerse = parser.value(verseOpt);
    req.genreId = parser.value(genreOpt);
    req.vocalProfileId = parser.value(vocalOpt);
    req.mood = parser.value(moodOpt);
    req.tempoBpm = parser.value(tempoOpt).toInt();
    req.durationSeconds = parser.value(durationOpt).toInt();
    req.seed = parser.value(seedOpt).toLongLong();
    req.backend = backend;
    req.anchaEndpoint = parser.value(anchaOpt);

    CompositionRecord rec;
    QString compErr;
    if (!engine.compose(req, rec, &compErr)) {
        err << "Hata: " << compErr << "\n";
        return 1;
    }

    if (parser.isSet(jsonOpt)) {
        QJsonObject o;
        o.insert(QStringLiteral("id"), rec.id);
        o.insert(QStringLiteral("title"), rec.title);
        o.insert(QStringLiteral("genreId"), rec.genreId);
        o.insert(QStringLiteral("vocalProfileId"), rec.vocalProfileId);
        o.insert(QStringLiteral("tempoBpm"), rec.tempoBpm);
        o.insert(QStringLiteral("seed"), rec.seed);
        o.insert(QStringLiteral("totalSyllables"), rec.totalSyllables);
        o.insert(QStringLiteral("vowelHarmonyRatio"), rec.vowelHarmonyRatio);
        o.insert(QStringLiteral("status"), rec.status);
        o.insert(QStringLiteral("audioPath"), rec.audioPath);
        o.insert(QStringLiteral("lyricsPath"), rec.lyricsPath);
        o.insert(QStringLiteral("metadataPath"), rec.metadataPath);
        o.insert(QStringLiteral("sha256"), rec.sha256);
        out << QJsonDocument(o).toJson(QJsonDocument::Indented);
    } else {
        out << "ZETONE üretim tamamlandı (" << rec.status << ")\n"
            << "Tür: " << rec.genreName << " | Vokal: " << rec.vocalProfileName << "\n"
            << "Ses: " << rec.audioPath << "\n"
            << "Sözler: " << rec.lyricsPath << "\n"
            << "Meta veri: " << rec.metadataPath << "\n";
    }
    return 0;
}
