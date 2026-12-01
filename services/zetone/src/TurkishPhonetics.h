#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace zethropol::zetone {

struct LineProsody {
    QString originalLine;
    QString syllabifiedLine;
    QString phoneticLine;
    int syllableCount = 0;
    int harmonyWordCount = 0;
    int totalWordCount = 0;
};

struct LyricsProsodyReport {
    QVector<LineProsody> lines;
    int totalSyllables = 0;
    double averageSyllablesPerLine = 0.0;
    double vowelHarmonyRatio = 1.0;
};

bool isTurkishVowel(QChar ch);
bool isBackVowel(QChar ch);
bool isFrontVowel(QChar ch);
QString toLowerTurkish(const QString &input);

bool checkVowelHarmony(const QString &word);
QStringList syllabifyTurkishWord(const QString &word);
QString phoneticTranscribeWord(const QString &word);
LineProsody analyzeTurkishLine(const QString &line);
LyricsProsodyReport analyzeLyricsProsody(const QString &lyrics);

} // namespace zethropol::zetone
