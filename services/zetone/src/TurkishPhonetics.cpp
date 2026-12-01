#include "TurkishPhonetics.h"

#include <QRegularExpression>

namespace zethropol::zetone {

QString toLowerTurkish(const QString &input)
{
    QString out;
    out.reserve(input.size());
    for (const QChar ch : input) {
        if (ch == QChar(0x0130)) { // İ
            out.append(QLatin1Char('i'));
        } else if (ch == QLatin1Char('I')) {
            out.append(QChar(0x0131)); // ı
        } else {
            out.append(ch.toLower());
        }
    }
    return out;
}

bool isBackVowel(QChar ch)
{
    const QChar c = toLowerTurkish(QString(ch)).at(0);
    return c == QLatin1Char('a')
        || c == QChar(0x0131) // ı
        || c == QLatin1Char('o')
        || c == QLatin1Char('u');
}

bool isFrontVowel(QChar ch)
{
    const QChar c = toLowerTurkish(QString(ch)).at(0);
    return c == QLatin1Char('e')
        || c == QLatin1Char('i')
        || c == QChar(0x00F6) // ö
        || c == QChar(0x00FC); // ü
}

bool isTurkishVowel(QChar ch)
{
    return isBackVowel(ch) || isFrontVowel(ch);
}

bool checkVowelHarmony(const QString &word)
{
    bool hasBack = false;
    bool hasFront = false;
    const QString lower = toLowerTurkish(word);
    for (const QChar ch : lower) {
        if (isBackVowel(ch)) hasBack = true;
        else if (isFrontVowel(ch)) hasFront = true;
    }
    return !(hasBack && hasFront);
}

QStringList syllabifyTurkishWord(const QString &word)
{
    const QString clean = toLowerTurkish(word).trimmed();
    QString letters;
    letters.reserve(clean.size());
    for (const QChar ch : clean) {
        if (ch.isLetter()) {
            letters.append(ch);
        }
    }
    if (letters.isEmpty()) {
        return {};
    }

    QVector<int> vowelPos;
    for (int i = 0; i < letters.size(); ++i) {
        if (isTurkishVowel(letters.at(i))) {
            vowelPos.push_back(i);
        }
    }
    if (vowelPos.size() <= 1) {
        return {letters};
    }

    // Standard Turkish syllabification:
    // Between two vowels, a single consonant attaches to the following syllable;
    // two or more consonants split so the last consonant starts the next syllable.
    QStringList syllables;
    int start = 0;
    for (int v = 0; v + 1 < vowelPos.size(); ++v) {
        const int v1 = vowelPos.at(v);
        const int v2 = vowelPos.at(v + 1);
        const int consonantsBetween = v2 - v1 - 1;
        int splitAt = v2;
        if (consonantsBetween == 0) {
            splitAt = v2;
        } else if (consonantsBetween == 1) {
            splitAt = v1 + 1;
        } else {
            splitAt = v2 - 1;
        }
        syllables.push_back(letters.mid(start, splitAt - start));
        start = splitAt;
    }
    if (start < letters.size()) {
        syllables.push_back(letters.mid(start));
    }
    return syllables;
}

QString phoneticTranscribeWord(const QString &word)
{
    const QStringList syllables = syllabifyTurkishWord(word);
    if (syllables.isEmpty()) {
        return {};
    }

    auto transcribeSyllable = [](const QString &syl) -> QString {
        QString out;
        for (const QChar ch : syl) {
            if (ch == QChar(0x00E7)) { // ç
                out.append(QStringLiteral("tʃ"));
            } else if (ch == QChar(0x015F)) { // ş
                out.append(QStringLiteral("ʃ"));
            } else if (ch == QChar(0x011F)) { // ğ -> lengthens preceding vowel
                out.append(QStringLiteral("ː"));
            } else if (ch == QChar(0x0131)) { // ı
                out.append(QStringLiteral("ɯ"));
            } else if (ch == QChar(0x00F6)) { // ö
                out.append(QStringLiteral("ø"));
            } else if (ch == QChar(0x00FC)) { // ü
                out.append(QStringLiteral("y"));
            } else if (ch == QLatin1Char('c')) {
                out.append(QStringLiteral("dʒ"));
            } else if (ch == QLatin1Char('j')) {
                out.append(QStringLiteral("ʒ"));
            } else if (ch == QLatin1Char('y')) {
                out.append(QLatin1Char('j'));
            } else {
                out.append(ch);
            }
        }
        return out;
    };

    QStringList ipaSyllables;
    ipaSyllables.reserve(syllables.size());
    for (int i = 0; i < syllables.size(); ++i) {
        QString ipa = transcribeSyllable(syllables.at(i));
        // Natural Turkish primary stress on final syllable for polysyllabic words
        if (syllables.size() > 1 && i == syllables.size() - 1) {
            ipa.prepend(QStringLiteral("ˈ"));
        }
        ipaSyllables.push_back(ipa);
    }
    return ipaSyllables.join(QStringLiteral("."));
}

LineProsody analyzeTurkishLine(const QString &line)
{
    LineProsody res;
    res.originalLine = line.trimmed();
    if (res.originalLine.isEmpty() || res.originalLine.startsWith(QLatin1Char('['))) {
        return res;
    }

    static const QRegularExpression wordRe(QStringLiteral("[\\p{L}]+"));
    auto it = wordRe.globalMatch(res.originalLine);
    QStringList syllabifiedWords;
    QStringList phoneticWords;

    while (it.hasNext()) {
        const QString w = it.next().captured(0);
        const QStringList syls = syllabifyTurkishWord(w);
        if (syls.isEmpty()) continue;

        res.totalWordCount++;
        res.syllableCount += syls.size();
        if (checkVowelHarmony(w)) {
            res.harmonyWordCount++;
        }
        syllabifiedWords.push_back(syls.join(QLatin1Char('-')));
        phoneticWords.push_back(phoneticTranscribeWord(w));
    }

    res.syllabifiedLine = syllabifiedWords.join(QLatin1Char(' '));
    res.phoneticLine = phoneticWords.join(QLatin1Char(' '));
    return res;
}

LyricsProsodyReport analyzeLyricsProsody(const QString &lyrics)
{
    LyricsProsodyReport report;
    const QStringList rawLines = lyrics.split(QLatin1Char('\n'));

    int lyricLineCount = 0;
    int harmonyWords = 0;
    int totalWords = 0;

    for (const QString &raw : rawLines) {
        const LineProsody lp = analyzeTurkishLine(raw);
        if (lp.syllableCount > 0) {
            report.lines.push_back(lp);
            report.totalSyllables += lp.syllableCount;
            harmonyWords += lp.harmonyWordCount;
            totalWords += lp.totalWordCount;
            lyricLineCount++;
        }
    }

    if (lyricLineCount > 0) {
        report.averageSyllablesPerLine = static_cast<double>(report.totalSyllables) / lyricLineCount;
    }
    if (totalWords > 0) {
        report.vowelHarmonyRatio = static_cast<double>(harmonyWords) / totalWords;
    }
    return report;
}

} // namespace zethropol::zetone
