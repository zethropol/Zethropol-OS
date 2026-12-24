#include "ConversionEngine.h"

#include <QDateTime>
#include <QHash>
#include <QLocale>
#include <QRegularExpression>
#include <QtMath>

#include <cmath>
#include <numeric>

namespace zethropol::converter {

namespace {

QString normalizeDecimalString(QString s) {
    s = s.trimmed();
    // Handle Turkish decimal comma like "2,5" when there is no dot
    if (s.contains(QLatin1Char(',')) && !s.contains(QLatin1Char('.'))) {
        s.replace(QLatin1Char(','), QLatin1Char('.'));
    }
    return s;
}

bool parseNumber(const QString &raw, double &out) {
    bool ok = false;
    const double val = normalizeDecimalString(raw).toDouble(&ok);
    if (!ok || !std::isfinite(val)) {
        return false;
    }
    out = val;
    return true;
}

// Recursive descent math parser supporting +, -, *, /, ^, %, (), unary +/-, functions, pi/e
class MathParser {
public:
    explicit MathParser(const QString &expr) : m_src(expr) {}

    bool parse(double &result) {
        skipSpaces();
        if (m_pos >= m_src.size()) {
            return false;
        }
        bool ok = false;
        result = parseExpression(ok);
        if (!ok) {
            return false;
        }
        skipSpaces();
        return m_pos == m_src.size() && std::isfinite(result);
    }

private:
    void skipSpaces() {
        while (m_pos < m_src.size() && m_src.at(m_pos).isSpace()) {
            ++m_pos;
        }
    }

    QChar peek() const {
        return m_pos < m_src.size() ? m_src.at(m_pos) : QChar();
    }

    double parseExpression(bool &ok) {
        double left = parseTerm(ok);
        if (!ok) return 0.0;
        while (true) {
            skipSpaces();
            const QChar c = peek();
            if (c == QLatin1Char('+') || c == QLatin1Char('-')) {
                ++m_pos;
                double right = parseTerm(ok);
                if (!ok) return 0.0;
                left = (c == QLatin1Char('+')) ? (left + right) : (left - right);
            } else {
                break;
            }
        }
        return left;
    }

    double parseTerm(bool &ok) {
        double left = parsePower(ok);
        if (!ok) return 0.0;
        while (true) {
            skipSpaces();
            const QChar c = peek();
            if (c == QLatin1Char('*') || c == QLatin1Char('/') || c == QLatin1Char('%')) {
                ++m_pos;
                double right = parsePower(ok);
                if (!ok) return 0.0;
                if (c == QLatin1Char('*')) {
                    left *= right;
                } else if (c == QLatin1Char('/')) {
                    if (std::abs(right) < 1e-15) {
                        ok = false;
                        return 0.0;
                    }
                    left /= right;
                } else {
                    if (std::abs(right) < 1e-15) {
                        ok = false;
                        return 0.0;
                    }
                    left = std::fmod(left, right);
                }
            } else {
                break;
            }
        }
        return left;
    }

    double parsePower(bool &ok) {
        double base = parseUnary(ok);
        if (!ok) return 0.0;
        skipSpaces();
        if (peek() == QLatin1Char('^')) {
            ++m_pos;
            double exp = parsePower(ok);
            if (!ok) return 0.0;
            return std::pow(base, exp);
        }
        return base;
    }

    double parseUnary(bool &ok) {
        skipSpaces();
        if (peek() == QLatin1Char('+')) {
            ++m_pos;
            return parseUnary(ok);
        }
        if (peek() == QLatin1Char('-')) {
            ++m_pos;
            return -parseUnary(ok);
        }
        return parsePrimary(ok);
    }

    double parsePrimary(bool &ok) {
        skipSpaces();
        if (peek() == QLatin1Char('(')) {
            ++m_pos;
            double val = parseExpression(ok);
            if (!ok) return 0.0;
            skipSpaces();
            if (peek() != QLatin1Char(')')) {
                ok = false;
                return 0.0;
            }
            ++m_pos;
            return val;
        }

        // Identifier (function or constant)
        if (peek().isLetter()) {
            const int start = m_pos;
            while (m_pos < m_src.size() && (m_src.at(m_pos).isLetterOrNumber() || m_src.at(m_pos) == QLatin1Char('_'))) {
                ++m_pos;
            }
            const QString ident = m_src.mid(start, m_pos - start).toLower();
            if (ident == QStringLiteral("pi")) {
                ok = true;
                return M_PI;
            }
            if (ident == QStringLiteral("e")) {
                ok = true;
                return M_E;
            }
            skipSpaces();
            if (peek() != QLatin1Char('(')) {
                ok = false;
                return 0.0;
            }
            ++m_pos;
            double arg = parseExpression(ok);
            if (!ok) return 0.0;
            skipSpaces();
            if (peek() != QLatin1Char(')')) {
                ok = false;
                return 0.0;
            }
            ++m_pos;
            if (ident == QStringLiteral("sqrt")) {
                if (arg < 0.0) { ok = false; return 0.0; }
                return std::sqrt(arg);
            }
            if (ident == QStringLiteral("abs")) return std::abs(arg);
            if (ident == QStringLiteral("sin")) return std::sin(arg);
            if (ident == QStringLiteral("cos")) return std::cos(arg);
            if (ident == QStringLiteral("tan")) return std::tan(arg);
            if (ident == QStringLiteral("log") || ident == QStringLiteral("log10")) {
                if (arg <= 0.0) { ok = false; return 0.0; }
                return std::log10(arg);
            }
            if (ident == QStringLiteral("ln")) {
                if (arg <= 0.0) { ok = false; return 0.0; }
                return std::log(arg);
            }
            if (ident == QStringLiteral("round")) return std::round(arg);
            if (ident == QStringLiteral("floor")) return std::floor(arg);
            if (ident == QStringLiteral("ceil")) return std::ceil(arg);
            ok = false;
            return 0.0;
        }

        // Number literal
        const int start = m_pos;
        bool hasDigit = false;
        bool hasDot = false;
        while (m_pos < m_src.size()) {
            const QChar c = m_src.at(m_pos);
            if (c.isDigit()) {
                hasDigit = true;
                ++m_pos;
            } else if ((c == QLatin1Char('.') || c == QLatin1Char(',')) && !hasDot) {
                hasDot = true;
                ++m_pos;
            } else {
                break;
            }
        }
        if (!hasDigit) {
            ok = false;
            return 0.0;
        }
        double val = 0.0;
        ok = parseNumber(m_src.mid(start, m_pos - start), val);
        return val;
    }

    QString m_src;
    int m_pos = 0;
};

struct TimeZoneAlias {
    QByteArray ianaId;
    QString label;
};

bool resolveTimeZoneAlias(const QString &token, QTimeZone &outTz, QString &outLabel) {
    const QString t = token.trimmed().toLower();
    static const QHash<QString, TimeZoneAlias> kMap = {
        {QStringLiteral("utc"), {"UTC", QStringLiteral("UTC")}},
        {QStringLiteral("gmt"), {"UTC", QStringLiteral("GMT")}},
        {QStringLiteral("z"), {"UTC", QStringLiteral("UTC")}},
        {QStringLiteral("trt"), {"Europe/Istanbul", QStringLiteral("TRT")}},
        {QStringLiteral("ist"), {"Europe/Istanbul", QStringLiteral("İstanbul")}},
        {QStringLiteral("istanbul"), {"Europe/Istanbul", QStringLiteral("İstanbul")}},
        {QStringLiteral("tr"), {"Europe/Istanbul", QStringLiteral("TR")}},
        {QStringLiteral("est"), {"America/New_York", QStringLiteral("NY (EST/EDT)")}},
        {QStringLiteral("edt"), {"America/New_York", QStringLiteral("NY (EDT)")}},
        {QStringLiteral("ny"), {"America/New_York", QStringLiteral("New York")}},
        {QStringLiteral("nyc"), {"America/New_York", QStringLiteral("New York")}},
        {QStringLiteral("pst"), {"America/Los_Angeles", QStringLiteral("LA (PST/PDT)")}},
        {QStringLiteral("pdt"), {"America/Los_Angeles", QStringLiteral("LA (PDT)")}},
        {QStringLiteral("la"), {"America/Los_Angeles", QStringLiteral("Los Angeles")}},
        {QStringLiteral("cst"), {"America/Chicago", QStringLiteral("Chicago")}},
        {QStringLiteral("mst"), {"America/Denver", QStringLiteral("Denver")}},
        {QStringLiteral("cet"), {"Europe/Berlin", QStringLiteral("CET (Berlin)")}},
        {QStringLiteral("cest"), {"Europe/Berlin", QStringLiteral("CEST")}},
        {QStringLiteral("berlin"), {"Europe/Berlin", QStringLiteral("Berlin")}},
        {QStringLiteral("paris"), {"Europe/Paris", QStringLiteral("Paris")}},
        {QStringLiteral("bst"), {"Europe/London", QStringLiteral("Londra")}},
        {QStringLiteral("london"), {"Europe/London", QStringLiteral("Londra")}},
        {QStringLiteral("londra"), {"Europe/London", QStringLiteral("Londra")}},
        {QStringLiteral("msk"), {"Europe/Moscow", QStringLiteral("Moskova")}},
        {QStringLiteral("moscow"), {"Europe/Moscow", QStringLiteral("Moskova")}},
        {QStringLiteral("jst"), {"Asia/Tokyo", QStringLiteral("Tokyo")}},
        {QStringLiteral("tokyo"), {"Asia/Tokyo", QStringLiteral("Tokyo")}},
        {QStringLiteral("kst"), {"Asia/Seoul", QStringLiteral("Seul")}},
        {QStringLiteral("seoul"), {"Asia/Seoul", QStringLiteral("Seul")}},
        {QStringLiteral("sgt"), {"Asia/Singapore", QStringLiteral("Singapur")}},
        {QStringLiteral("dubai"), {"Asia/Dubai", QStringLiteral("Dubai")}},
        {QStringLiteral("gst"), {"Asia/Dubai", QStringLiteral("Dubai")}},
        {QStringLiteral("aest"), {"Australia/Sydney", QStringLiteral("Sidney")}},
        {QStringLiteral("sydney"), {"Australia/Sydney", QStringLiteral("Sidney")}},
    };
    const auto it = kMap.constFind(t);
    if (it != kMap.constEnd()) {
        QTimeZone tz(it->ianaId);
        if (tz.isValid()) {
            outTz = tz;
            outLabel = it->label;
            return true;
        }
    }
    return false;
}

struct UnitDef {
    ConversionCategory category;
    QString canonical;
    QString badge;
    double toBase; // Multiply by toBase to convert to category base unit
};

const QHash<QString, UnitDef> &unitTable() {
    static const QHash<QString, UnitDef> kUnits = {
        // Length (base: meter)
        {QStringLiteral("mm"), {ConversionCategory::Length, QStringLiteral("mm"), QStringLiteral("UZUNLUK"), 0.001}},
        {QStringLiteral("cm"), {ConversionCategory::Length, QStringLiteral("cm"), QStringLiteral("UZUNLUK"), 0.01}},
        {QStringLiteral("m"), {ConversionCategory::Length, QStringLiteral("m"), QStringLiteral("UZUNLUK"), 1.0}},
        {QStringLiteral("metre"), {ConversionCategory::Length, QStringLiteral("m"), QStringLiteral("UZUNLUK"), 1.0}},
        {QStringLiteral("meter"), {ConversionCategory::Length, QStringLiteral("m"), QStringLiteral("UZUNLUK"), 1.0}},
        {QStringLiteral("km"), {ConversionCategory::Length, QStringLiteral("km"), QStringLiteral("UZUNLUK"), 1000.0}},
        {QStringLiteral("in"), {ConversionCategory::Length, QStringLiteral("inch"), QStringLiteral("UZUNLUK"), 0.0254}},
        {QStringLiteral("inch"), {ConversionCategory::Length, QStringLiteral("inch"), QStringLiteral("UZUNLUK"), 0.0254}},
        {QStringLiteral("inches"), {ConversionCategory::Length, QStringLiteral("inch"), QStringLiteral("UZUNLUK"), 0.0254}},
        {QStringLiteral("inç"), {ConversionCategory::Length, QStringLiteral("inch"), QStringLiteral("UZUNLUK"), 0.0254}},
        {QStringLiteral("\""), {ConversionCategory::Length, QStringLiteral("inch"), QStringLiteral("UZUNLUK"), 0.0254}},
        {QStringLiteral("ft"), {ConversionCategory::Length, QStringLiteral("ft"), QStringLiteral("UZUNLUK"), 0.3048}},
        {QStringLiteral("foot"), {ConversionCategory::Length, QStringLiteral("ft"), QStringLiteral("UZUNLUK"), 0.3048}},
        {QStringLiteral("feet"), {ConversionCategory::Length, QStringLiteral("ft"), QStringLiteral("UZUNLUK"), 0.3048}},
        {QStringLiteral("yd"), {ConversionCategory::Length, QStringLiteral("yd"), QStringLiteral("UZUNLUK"), 0.9144}},
        {QStringLiteral("mi"), {ConversionCategory::Length, QStringLiteral("mi"), QStringLiteral("UZUNLUK"), 1609.344}},
        {QStringLiteral("mile"), {ConversionCategory::Length, QStringLiteral("mi"), QStringLiteral("UZUNLUK"), 1609.344}},
        {QStringLiteral("miles"), {ConversionCategory::Length, QStringLiteral("mi"), QStringLiteral("UZUNLUK"), 1609.344}},
        {QStringLiteral("mil"), {ConversionCategory::Length, QStringLiteral("mi"), QStringLiteral("UZUNLUK"), 1609.344}},

        // Mass (base: kilogram)
        {QStringLiteral("mg"), {ConversionCategory::Mass, QStringLiteral("mg"), QStringLiteral("AĞIRLIK"), 1e-6}},
        {QStringLiteral("g"), {ConversionCategory::Mass, QStringLiteral("g"), QStringLiteral("AĞIRLIK"), 0.001}},
        {QStringLiteral("gr"), {ConversionCategory::Mass, QStringLiteral("g"), QStringLiteral("AĞIRLIK"), 0.001}},
        {QStringLiteral("gram"), {ConversionCategory::Mass, QStringLiteral("g"), QStringLiteral("AĞIRLIK"), 0.001}},
        {QStringLiteral("kg"), {ConversionCategory::Mass, QStringLiteral("kg"), QStringLiteral("AĞIRLIK"), 1.0}},
        {QStringLiteral("kilo"), {ConversionCategory::Mass, QStringLiteral("kg"), QStringLiteral("AĞIRLIK"), 1.0}},
        {QStringLiteral("ton"), {ConversionCategory::Mass, QStringLiteral("ton"), QStringLiteral("AĞIRLIK"), 1000.0}},
        {QStringLiteral("oz"), {ConversionCategory::Mass, QStringLiteral("oz"), QStringLiteral("AĞIRLIK"), 0.028349523125}},
        {QStringLiteral("lb"), {ConversionCategory::Mass, QStringLiteral("lb"), QStringLiteral("AĞIRLIK"), 0.45359237}},
        {QStringLiteral("lbs"), {ConversionCategory::Mass, QStringLiteral("lb"), QStringLiteral("AĞIRLIK"), 0.45359237}},

        // Volume (base: liter)
        {QStringLiteral("ml"), {ConversionCategory::Volume, QStringLiteral("ml"), QStringLiteral("HACİM"), 0.001}},
        {QStringLiteral("cl"), {ConversionCategory::Volume, QStringLiteral("cl"), QStringLiteral("HACİM"), 0.01}},
        {QStringLiteral("l"), {ConversionCategory::Volume, QStringLiteral("L"), QStringLiteral("HACİM"), 1.0}},
        {QStringLiteral("lt"), {ConversionCategory::Volume, QStringLiteral("L"), QStringLiteral("HACİM"), 1.0}},
        {QStringLiteral("litre"), {ConversionCategory::Volume, QStringLiteral("L"), QStringLiteral("HACİM"), 1.0}},
        {QStringLiteral("liter"), {ConversionCategory::Volume, QStringLiteral("L"), QStringLiteral("HACİM"), 1.0}},
        {QStringLiteral("gal"), {ConversionCategory::Volume, QStringLiteral("gal"), QStringLiteral("HACİM"), 3.785411784}},
        {QStringLiteral("gallon"), {ConversionCategory::Volume, QStringLiteral("gal"), QStringLiteral("HACİM"), 3.785411784}},
        {QStringLiteral("cup"), {ConversionCategory::Volume, QStringLiteral("cup"), QStringLiteral("HACİM"), 0.2365882365}},
        {QStringLiteral("floz"), {ConversionCategory::Volume, QStringLiteral("fl oz"), QStringLiteral("HACİM"), 0.0295735295625}},

        // Speed (base: m/s)
        {QStringLiteral("m/s"), {ConversionCategory::Speed, QStringLiteral("m/s"), QStringLiteral("HIZ"), 1.0}},
        {QStringLiteral("ms"), {ConversionCategory::Speed, QStringLiteral("m/s"), QStringLiteral("HIZ"), 1.0}},
        {QStringLiteral("km/h"), {ConversionCategory::Speed, QStringLiteral("km/h"), QStringLiteral("HIZ"), 1.0 / 3.6}},
        {QStringLiteral("kmh"), {ConversionCategory::Speed, QStringLiteral("km/h"), QStringLiteral("HIZ"), 1.0 / 3.6}},
        {QStringLiteral("kph"), {ConversionCategory::Speed, QStringLiteral("km/h"), QStringLiteral("HIZ"), 1.0 / 3.6}},
        {QStringLiteral("mph"), {ConversionCategory::Speed, QStringLiteral("mph"), QStringLiteral("HIZ"), 0.44704}},
        {QStringLiteral("knot"), {ConversionCategory::Speed, QStringLiteral("knot"), QStringLiteral("HIZ"), 0.514444}},
        {QStringLiteral("knots"), {ConversionCategory::Speed, QStringLiteral("knot"), QStringLiteral("HIZ"), 0.514444}},
    };
    return kUnits;
}

} // namespace

ConversionEngine::ConversionEngine(CurrencyProvider *currencyProvider)
    : m_currency(currencyProvider),
      m_localTz(QTimeZone::systemTimeZone()) {}

void ConversionEngine::setCurrencyProvider(CurrencyProvider *provider) {
    m_currency = provider;
}

void ConversionEngine::setDefaultCurrency(const QString &code) {
    if (!code.trimmed().isEmpty()) {
        m_defaultCurrency = code.trimmed().toUpper();
    }
}

void ConversionEngine::setLocalTimeZone(const QTimeZone &tz) {
    if (tz.isValid()) {
        m_localTz = tz;
    }
}

void ConversionEngine::setReferenceDate(const QDate &date) {
    m_referenceDate = date;
}

QString ConversionEngine::formatNumber(double value, int maxDecimals) {
    if (!std::isfinite(value)) {
        return QStringLiteral("0");
    }
    if (std::abs(value) < 1e-12) {
        return QStringLiteral("0");
    }
    const double rounded = std::round(value);
    if (std::abs(value - rounded) < 1e-9 && std::abs(value) < 1e15) {
        return QString::number(static_cast<qint64>(rounded));
    }
    QString s = QString::number(value, 'f', maxDecimals);
    if (s.contains(QLatin1Char('.'))) {
        while (s.endsWith(QLatin1Char('0'))) {
            s.chop(1);
        }
        if (s.endsWith(QLatin1Char('.'))) {
            s.chop(1);
        }
    }
    return s;
}

ConversionResult ConversionEngine::evaluate(const QString &rawInput) const {
    const QString input = rawInput.trimmed();
    ConversionResult res;
    if (input.isEmpty()) {
        res.category = ConversionCategory::Empty;
        return res;
    }

    if (tryNumberBase(input, res)) return res;
    if (tryScreenResolution(input, res)) return res;
    if (tryTimeZone(input, res)) return res;
    if (tryCurrency(input, res)) return res;
    if (tryDataSize(input, res)) return res;
    if (tryTemperature(input, res)) return res;
    if (tryUnitConversion(input, res)) return res;
    if (tryMath(input, res)) return res;

    res.ok = false;
    res.category = ConversionCategory::Error;
    res.errorMessage = QStringLiteral("Eşleşme yok");
    return res;
}

bool ConversionEngine::tryNumberBase(const QString &input, ConversionResult &out) const {
    static const QRegularExpression reHex(QStringLiteral("^0x([0-9a-fA-F]+)$"));
    static const QRegularExpression reBin(QStringLiteral("^0b([01]+)$"));
    static const QRegularExpression reOct(QStringLiteral("^0o([0-7]+)$"));
    static const QRegularExpression reToBase(QStringLiteral("^(\\d+)\\s+(?:to\\s+|in\\s+)?(hex|bin|oct)$"),
                                             QRegularExpression::CaseInsensitiveOption);

    quint64 value = 0;
    QString primaryMode = QStringLiteral("dec");
    bool matched = false;

    if (const auto m = reHex.match(input); m.hasMatch()) {
        bool ok = false;
        value = m.captured(1).toULongLong(&ok, 16);
        matched = ok;
        primaryMode = QStringLiteral("dec");
    } else if (const auto m = reBin.match(input); m.hasMatch()) {
        bool ok = false;
        value = m.captured(1).toULongLong(&ok, 2);
        matched = ok;
        primaryMode = QStringLiteral("dec");
    } else if (const auto m = reOct.match(input); m.hasMatch()) {
        bool ok = false;
        value = m.captured(1).toULongLong(&ok, 8);
        matched = ok;
        primaryMode = QStringLiteral("dec");
    } else if (const auto m = reToBase.match(input); m.hasMatch()) {
        bool ok = false;
        value = m.captured(1).toULongLong(&ok, 10);
        matched = ok;
        primaryMode = m.captured(2).toLower();
    }

    if (!matched) {
        return false;
    }

    const QString decStr = QString::number(value);
    const QString hexStr = QStringLiteral("0x%1").arg(QString::number(value, 16).toUpper());
    const QString binStr = QStringLiteral("0b%1").arg(QString::number(value, 2));
    const QString octStr = QStringLiteral("0o%1").arg(QString::number(value, 8));

    out.ok = true;
    out.category = ConversionCategory::NumberBase;
    out.badge = QStringLiteral("TABAN");
    out.sourceLabel = QStringLiteral("Yerel");

    if (primaryMode == QStringLiteral("hex")) {
        out.primary = {hexStr, hexStr, QStringLiteral("HEX")};
        out.alternatives = {
            {binStr, binStr, QStringLiteral("BIN")},
            {octStr, octStr, QStringLiteral("OCT")},
        };
    } else if (primaryMode == QStringLiteral("bin")) {
        out.primary = {binStr, binStr, QStringLiteral("BIN")};
        out.alternatives = {
            {hexStr, hexStr, QStringLiteral("HEX")},
            {octStr, octStr, QStringLiteral("OCT")},
        };
    } else if (primaryMode == QStringLiteral("oct")) {
        out.primary = {octStr, octStr, QStringLiteral("OCT")};
        out.alternatives = {
            {hexStr, hexStr, QStringLiteral("HEX")},
            {binStr, binStr, QStringLiteral("BIN")},
        };
    } else {
        out.primary = {decStr, decStr, QStringLiteral("DEC")};
        out.alternatives = {
            {hexStr, hexStr, QStringLiteral("HEX")},
            {binStr, binStr, QStringLiteral("BIN")},
            {octStr, octStr, QStringLiteral("OCT")},
        };
    }
    return true;
}

bool ConversionEngine::tryScreenResolution(const QString &input, ConversionResult &out) const {
    static const QRegularExpression reRes(QStringLiteral("^(\\d{3,5})\\s*[xX×]\\s*(\\d{3,5})$"));
    const auto m = reRes.match(input);
    if (!m.hasMatch()) {
        return false;
    }
    const int w = m.captured(1).toInt();
    const int h = m.captured(2).toInt();
    if (w <= 0 || h <= 0) {
        return false;
    }
    const int g = std::gcd(w, h);
    const QString ratio = QStringLiteral("%1:%2").arg(w / g).arg(h / g);
    const double mp = (static_cast<double>(w) * static_cast<double>(h)) / 1e6;

    QString stdName;
    if (w == 1280 && h == 720) stdName = QStringLiteral("HD");
    else if (w == 1920 && h == 1080) stdName = QStringLiteral("Full HD");
    else if (w == 2560 && h == 1440) stdName = QStringLiteral("QHD");
    else if (w == 3840 && h == 2160) stdName = QStringLiteral("4K UHD");
    else if (w == 3440 && h == 1440) stdName = QStringLiteral("UWQHD");

    out.ok = true;
    out.category = ConversionCategory::Screen;
    out.badge = QStringLiteral("EKRAN");
    out.sourceLabel = QStringLiteral("Yerel");

    const QString primaryDisp = stdName.isEmpty()
        ? QStringLiteral("%1 · %2 MP").arg(ratio, formatNumber(mp, 2))
        : QStringLiteral("%1 · %2 MP (%3)").arg(ratio, formatNumber(mp, 2), stdName);

    out.primary = {ratio, primaryDisp, QStringLiteral("Oran")};
    out.alternatives = {
        {QString::number(static_cast<qint64>(w) * h),
         QStringLiteral("%1 px").arg(QString::number(static_cast<qint64>(w) * h)),
         QStringLiteral("Toplam")},
    };
    return true;
}

bool ConversionEngine::tryTimeZone(const QString &input, ConversionResult &out) const {
    // Patterns:
    // "1800 utc", "18:00 utc", "6pm est", "6:30 pm pst", "now tokyo", "1800 utc to est"
    static const QRegularExpression reTime(
        QStringLiteral("^(now|şimdi|(\\d{1,2})(?::?(\\d{2}))?\\s*(am|pm)?)\\s+([a-zA-ZçğıöşüÇĞİÖŞÜ]+)(?:\\s+(?:to|in|->)\\s+([a-zA-ZçğıöşüÇĞİÖŞÜ]+))?$"),
        QRegularExpression::CaseInsensitiveOption);

    const auto m = reTime.match(input);
    if (!m.hasMatch()) {
        return false;
    }

    const QString srcTzToken = m.captured(5);
    QTimeZone srcTz;
    QString srcLabel;
    if (!resolveTimeZoneAlias(srcTzToken, srcTz, srcLabel)) {
        return false;
    }

    QTimeZone dstTz = m_localTz.isValid() ? m_localTz : QTimeZone::systemTimeZone();
    QString dstLabel = QString::fromUtf8(dstTz.id());
    if (dstLabel.contains(QLatin1Char('/'))) {
        dstLabel = dstLabel.section(QLatin1Char('/'), -1);
    }

    const QString dstTzToken = m.captured(6);
    if (!dstTzToken.isEmpty()) {
        if (!resolveTimeZoneAlias(dstTzToken, dstTz, dstLabel)) {
            return false;
        }
    }

    const QDate refDate = m_referenceDate.isValid() ? m_referenceDate : QDate::currentDate();
    QDateTime srcDt;

    const QString firstToken = m.captured(1).toLower();
    if (firstToken == QStringLiteral("now") || firstToken == QStringLiteral("şimdi")) {
        srcDt = QDateTime::currentDateTimeUtc().toTimeZone(srcTz);
    } else {
        int hour = m.captured(2).toInt();
        int minute = m.captured(3).isEmpty() ? 0 : m.captured(3).toInt();
        const QString ampm = m.captured(4).toLower();

        if (!ampm.isEmpty()) {
            if (hour < 1 || hour > 12 || minute > 59) {
                return false;
            }
            if (ampm == QStringLiteral("pm") && hour != 12) hour += 12;
            if (ampm == QStringLiteral("am") && hour == 12) hour = 0;
        } else {
            if (hour > 23 || minute > 59) {
                return false;
            }
        }
        srcDt = QDateTime(refDate, QTime(hour, minute), srcTz);
    }

    const QDateTime dstDt = srcDt.toTimeZone(dstTz);
    const qint64 dayDiff = srcDt.date().daysTo(dstDt.date());
    QString daySuffix;
    if (dayDiff > 0) daySuffix = QStringLiteral(" (+%1g)").arg(dayDiff);
    else if (dayDiff < 0) daySuffix = QStringLiteral(" (%1g)").arg(dayDiff);

    const QString timeStr = dstDt.toString(QStringLiteral("HH:mm"));

    out.ok = true;
    out.category = ConversionCategory::TimeZone;
    out.badge = QStringLiteral("SAAT");
    out.sourceLabel = QStringLiteral("%1 → %2").arg(srcLabel, dstLabel);
    out.primary = {
        timeStr,
        QStringLiteral("%1 %2%3").arg(timeStr, dstLabel, daySuffix),
        dstLabel
    };

    const QDateTime utcDt = srcDt.toUTC();
    if (dstTz != QTimeZone::utc()) {
        const QString utcStr = utcDt.toString(QStringLiteral("HH:mm"));
        out.alternatives.append({
            QStringLiteral("%1 UTC").arg(utcStr),
            QStringLiteral("%1 UTC").arg(utcStr),
            QStringLiteral("UTC")
        });
    }
    return true;
}

bool ConversionEngine::tryCurrency(const QString &input, ConversionResult &out) const {
    if (!m_currency) {
        return false;
    }

    // Support: "$15", "15 usd", "15$", "100 eur to try", "100 euro kaç tl"
    static const QRegularExpression rePrefixSym(
        QStringLiteral("^([\\$€₺£¥])\\s*([0-9]+(?:[.,][0-9]+)?)(?:\\s+(?:to|in|->|kaç|kac)\\s+([a-zA-Z$€₺£¥]+))?$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reSuffix(
        QStringLiteral("^([0-9]+(?:[.,][0-9]+)?)\\s*([a-zA-Z$€₺£¥çğıöşüÇĞİÖŞÜ]+)(?:\\s+(?:to|in|->|kaç|kac)\\s+([a-zA-Z$€₺£¥çğıöşüÇĞİÖŞÜ]+))?$"),
        QRegularExpression::CaseInsensitiveOption);

    double amount = 0.0;
    QString fromCode;
    QString toCode;

    if (const auto m = rePrefixSym.match(input); m.hasMatch()) {
        if (!parseNumber(m.captured(2), amount)) return false;
        fromCode = m_currency->normalizeCode(m.captured(1));
        if (!m.captured(3).isEmpty()) {
            toCode = m_currency->normalizeCode(m.captured(3));
            if (toCode.isEmpty()) return false;
        }
    } else if (const auto m = reSuffix.match(input); m.hasMatch()) {
        if (!parseNumber(m.captured(1), amount)) return false;
        fromCode = m_currency->normalizeCode(m.captured(2));
        if (fromCode.isEmpty()) return false;
        if (!m.captured(3).isEmpty()) {
            toCode = m_currency->normalizeCode(m.captured(3));
            if (toCode.isEmpty()) return false;
        }
    } else {
        return false;
    }

    if (toCode.isEmpty()) {
        toCode = (fromCode == m_defaultCurrency) ? QStringLiteral("USD") : m_defaultCurrency;
    }

    double converted = 0.0;
    if (!m_currency->convert(amount, fromCode, toCode, converted)) {
        return false;
    }

    const int decimals = (toCode == QStringLiteral("BTC") || toCode == QStringLiteral("ETH")) ? 6 : 2;
    const QString numStr = formatNumber(converted, decimals);
    const QString sym = m_currency->symbolFor(toCode);

    out.ok = true;
    out.category = ConversionCategory::Currency;
    out.badge = QStringLiteral("DÖVİZ");
    out.sourceLabel = m_currency->sourceLabel();
    out.primary = {
        QStringLiteral("%1 %2").arg(numStr, toCode),
        QStringLiteral("%1 %2").arg(numStr, sym),
        toCode
    };

    // Add useful secondary currencies
    const QStringList extras = {QStringLiteral("TRY"), QStringLiteral("USD"), QStringLiteral("EUR"), QStringLiteral("GBP")};
    for (const QString &code : extras) {
        if (code == fromCode || code == toCode) continue;
        double altVal = 0.0;
        if (m_currency->convert(amount, fromCode, code, altVal)) {
            const QString altNum = formatNumber(altVal, 2);
            out.alternatives.append({
                QStringLiteral("%1 %2").arg(altNum, code),
                QStringLiteral("%1 %2").arg(altNum, m_currency->symbolFor(code)),
                code
            });
            if (out.alternatives.size() >= 2) break;
        }
    }
    return true;
}

bool ConversionEngine::tryDataSize(const QString &input, ConversionResult &out) const {
    static const QRegularExpression reData(
        QStringLiteral("^([0-9]+(?:[.,][0-9]+)?)\\s*(bit|bits|b|byte|bytes|kb|mb|gb|tb|pb|kib|mib|gib|tib|mbps|gbps|kbps|mb/s|gb/s)(?:\\s+(?:to|in|->|kaç|kac)\\s+(bit|bits|b|byte|bytes|kb|mb|gb|tb|pb|kib|mib|gib|tib|mbps|gbps|kbps|mb/s|gb/s))?$"),
        QRegularExpression::CaseInsensitiveOption);

    const auto m = reData.match(input);
    if (!m.hasMatch()) {
        return false;
    }

    double value = 0.0;
    if (!parseNumber(m.captured(1), value)) {
        return false;
    }

    const QString rawUnit = m.captured(2);
    const QString u = rawUnit.toLower();
    const QString dstRaw = m.captured(3).toLower();

    // Network bandwidth shortcut: mbps / gbps / kbps / MB/s / GB/s
    if (u == QStringLiteral("kbps") || u == QStringLiteral("mbps") || u == QStringLiteral("gbps") ||
        u == QStringLiteral("mb/s") || u == QStringLiteral("gb/s")) {
        double bitsPerSec = 0.0;
        if (u == QStringLiteral("kbps")) bitsPerSec = value * 1e3;
        else if (u == QStringLiteral("mbps")) bitsPerSec = value * 1e6;
        else if (u == QStringLiteral("gbps")) bitsPerSec = value * 1e9;
        else if (u == QStringLiteral("mb/s")) bitsPerSec = value * 8e6;
        else if (u == QStringLiteral("gb/s")) bitsPerSec = value * 8e9;

        out.ok = true;
        out.category = ConversionCategory::DataSize;
        out.badge = QStringLiteral("BANT");
        out.sourceLabel = QStringLiteral("Yerel");

        if (u == QStringLiteral("mb/s") || u == QStringLiteral("gb/s")) {
            const double mbps = bitsPerSec / 1e6;
            const QString s = formatNumber(mbps, 2);
            out.primary = {QStringLiteral("%1 Mbps").arg(s), QStringLiteral("%1 Mbps").arg(s), QStringLiteral("Mbps")};
            out.alternatives.append({
                QStringLiteral("%1 Gbps").arg(formatNumber(bitsPerSec / 1e9, 3)),
                QStringLiteral("%1 Gbps").arg(formatNumber(bitsPerSec / 1e9, 3)),
                QStringLiteral("Gbps")
            });
        } else {
            const double mbPerSec = bitsPerSec / 8e6;
            const QString s = formatNumber(mbPerSec, 2);
            out.primary = {QStringLiteral("%1 MB/s").arg(s), QStringLiteral("%1 MB/s").arg(s), QStringLiteral("MB/s")};
            out.alternatives.append({
                QStringLiteral("%1 MiB/s").arg(formatNumber(bitsPerSec / (8.0 * 1024.0 * 1024.0), 2)),
                QStringLiteral("%1 MiB/s").arg(formatNumber(bitsPerSec / (8.0 * 1024.0 * 1024.0), 2)),
                QStringLiteral("MiB/s")
            });
        }
        return true;
    }

    auto toBytes = [](double v, const QString &unit) -> double {
        if (unit == QStringLiteral("bit") || unit == QStringLiteral("bits")) return v / 8.0;
        if (unit == QStringLiteral("b") || unit == QStringLiteral("byte") || unit == QStringLiteral("bytes")) return v;
        if (unit == QStringLiteral("kb")) return v * 1e3;
        if (unit == QStringLiteral("mb")) return v * 1e6;
        if (unit == QStringLiteral("gb")) return v * 1e9;
        if (unit == QStringLiteral("tb")) return v * 1e12;
        if (unit == QStringLiteral("pb")) return v * 1e15;
        if (unit == QStringLiteral("kib")) return v * 1024.0;
        if (unit == QStringLiteral("mib")) return v * 1024.0 * 1024.0;
        if (unit == QStringLiteral("gib")) return v * 1024.0 * 1024.0 * 1024.0;
        if (unit == QStringLiteral("tib")) return v * 1024.0 * 1024.0 * 1024.0 * 1024.0;
        return -1.0;
    };

    const double bytes = toBytes(value, u);
    if (bytes < 0.0) {
        return false;
    }

    out.ok = true;
    out.category = ConversionCategory::DataSize;
    out.badge = QStringLiteral("VERİ");
    out.sourceLabel = QStringLiteral("SI / IEC");

    if (!dstRaw.isEmpty()) {
        const double factor = toBytes(1.0, dstRaw);
        if (factor <= 0.0) return false;
        const double converted = bytes / factor;
        const QString s = formatNumber(converted, 4);
        const QString dstLabel = dstRaw.toUpper();
        out.primary = {QStringLiteral("%1 %2").arg(s, dstLabel), QStringLiteral("%1 %2").arg(s, dstLabel), dstLabel};
        return true;
    }

    if (u == QStringLiteral("gb")) {
        const QString mb = formatNumber(bytes / 1e6, 2);
        const QString mib = formatNumber(bytes / (1024.0 * 1024.0), 2);
        const QString gib = formatNumber(bytes / (1024.0 * 1024.0 * 1024.0), 3);
        out.primary = {QStringLiteral("%1 MB").arg(mb), QStringLiteral("%1 MB").arg(mb), QStringLiteral("SI")};
        out.alternatives = {
            {QStringLiteral("%1 MiB").arg(mib), QStringLiteral("%1 MiB").arg(mib), QStringLiteral("IEC")},
            {QStringLiteral("%1 GiB").arg(gib), QStringLiteral("%1 GiB").arg(gib), QStringLiteral("GiB")},
        };
    } else if (u == QStringLiteral("mb")) {
        const QString gb = formatNumber(bytes / 1e9, 4);
        const QString mib = formatNumber(bytes / (1024.0 * 1024.0), 2);
        out.primary = {QStringLiteral("%1 GB").arg(gb), QStringLiteral("%1 GB").arg(gb), QStringLiteral("SI")};
        out.alternatives = {
            {QStringLiteral("%1 MiB").arg(mib), QStringLiteral("%1 MiB").arg(mib), QStringLiteral("IEC")},
            {QStringLiteral("%1 KB").arg(formatNumber(bytes / 1e3, 0)), QStringLiteral("%1 KB").arg(formatNumber(bytes / 1e3, 0)), QStringLiteral("KB")},
        };
    } else if (u == QStringLiteral("tb")) {
        const QString gb = formatNumber(bytes / 1e9, 2);
        const QString tib = formatNumber(bytes / (1024.0 * 1024.0 * 1024.0 * 1024.0), 3);
        out.primary = {QStringLiteral("%1 GB").arg(gb), QStringLiteral("%1 GB").arg(gb), QStringLiteral("SI")};
        out.alternatives = {
            {QStringLiteral("%1 TiB").arg(tib), QStringLiteral("%1 TiB").arg(tib), QStringLiteral("IEC")},
        };
    } else {
        const QString mb = formatNumber(bytes / 1e6, 3);
        const QString mib = formatNumber(bytes / (1024.0 * 1024.0), 3);
        out.primary = {QStringLiteral("%1 MB").arg(mb), QStringLiteral("%1 MB").arg(mb), QStringLiteral("SI")};
        out.alternatives = {
            {QStringLiteral("%1 MiB").arg(mib), QStringLiteral("%1 MiB").arg(mib), QStringLiteral("IEC")},
        };
    }
    return true;
}

bool ConversionEngine::tryTemperature(const QString &input, ConversionResult &out) const {
    static const QRegularExpression reTemp(
        QStringLiteral("^(-?[0-9]+(?:[.,][0-9]+)?)\\s*°?\\s*(c|celsius|f|fahrenheit|k|kelvin)(?:\\s+(?:to|in|->|kaç|kac)\\s+°?(c|celsius|f|fahrenheit|k|kelvin))?$"),
        QRegularExpression::CaseInsensitiveOption);

    const auto m = reTemp.match(input);
    if (!m.hasMatch()) {
        return false;
    }

    double val = 0.0;
    if (!parseNumber(m.captured(1), val)) {
        return false;
    }

    auto normTemp = [](const QString &t) -> QChar {
        const QChar c = t.trimmed().toLower().at(0);
        return c;
    };

    const QChar from = normTemp(m.captured(2));
    double cVal = 0.0;
    if (from == QLatin1Char('c')) cVal = val;
    else if (from == QLatin1Char('f')) cVal = (val - 32.0) * 5.0 / 9.0;
    else if (from == QLatin1Char('k')) cVal = val - 273.15;
    else return false;

    const double fVal = cVal * 9.0 / 5.0 + 32.0;
    const double kVal = cVal + 273.15;

    const QChar dst = m.captured(3).isEmpty()
        ? (from == QLatin1Char('c') ? QLatin1Char('f') : QLatin1Char('c'))
        : normTemp(m.captured(3));

    auto makeItem = [](double v, QChar u) -> ConversionItem {
        const QString s = formatNumber(v, 2);
        if (u == QLatin1Char('c')) return {QStringLiteral("%1 °C").arg(s), QStringLiteral("%1 °C").arg(s), QStringLiteral("°C")};
        if (u == QLatin1Char('f')) return {QStringLiteral("%1 °F").arg(s), QStringLiteral("%1 °F").arg(s), QStringLiteral("°F")};
        return {QStringLiteral("%1 K").arg(s), QStringLiteral("%1 K").arg(s), QStringLiteral("K")};
    };

    out.ok = true;
    out.category = ConversionCategory::Temperature;
    out.badge = QStringLiteral("SICAKLIK");
    out.sourceLabel = QStringLiteral("Yerel");

    if (dst == QLatin1Char('c')) out.primary = makeItem(cVal, QLatin1Char('c'));
    else if (dst == QLatin1Char('f')) out.primary = makeItem(fVal, QLatin1Char('f'));
    else out.primary = makeItem(kVal, QLatin1Char('k'));

    if (from != QLatin1Char('c') && dst != QLatin1Char('c')) out.alternatives.append(makeItem(cVal, QLatin1Char('c')));
    if (from != QLatin1Char('f') && dst != QLatin1Char('f')) out.alternatives.append(makeItem(fVal, QLatin1Char('f')));
    if (from != QLatin1Char('k') && dst != QLatin1Char('k')) out.alternatives.append(makeItem(kVal, QLatin1Char('k')));
    return true;
}

bool ConversionEngine::tryUnitConversion(const QString &input, ConversionResult &out) const {
    static const QRegularExpression reUnit(
        QStringLiteral("^(-?[0-9]+(?:[.,][0-9]+)?)\\s*([a-zA-Z/\"çğıöşüÇĞİÖŞÜ]+)(?:\\s+(?:to|in|->|kaç|kac)\\s+([a-zA-Z/\"çğıöşüÇĞİÖŞÜ]+))?$"),
        QRegularExpression::CaseInsensitiveOption);

    const auto m = reUnit.match(input);
    if (!m.hasMatch()) {
        return false;
    }

    double val = 0.0;
    if (!parseNumber(m.captured(1), val)) {
        return false;
    }

    const auto &table = unitTable();
    const QString fromKey = m.captured(2).toLower();
    if (!table.contains(fromKey)) {
        return false;
    }
    const UnitDef fromDef = table.value(fromKey);
    const double baseVal = val * fromDef.toBase;

    out.ok = true;
    out.category = fromDef.category;
    out.badge = fromDef.badge;
    out.sourceLabel = QStringLiteral("Yerel");

    const QString dstKey = m.captured(3).toLower();
    if (!dstKey.isEmpty()) {
        if (!table.contains(dstKey)) return false;
        const UnitDef dstDef = table.value(dstKey);
        if (dstDef.category != fromDef.category) return false;
        const double resVal = baseVal / dstDef.toBase;
        const QString s = formatNumber(resVal, 4);
        out.primary = {
            QStringLiteral("%1 %2").arg(s, dstDef.canonical),
            QStringLiteral("%1 %2").arg(s, dstDef.canonical),
            dstDef.canonical
        };
        return true;
    }

    auto appendUnit = [&](const QString &targetKey, bool asPrimary) {
        const UnitDef d = table.value(targetKey);
        const QString s = formatNumber(baseVal / d.toBase, 3);
        const ConversionItem item{
            QStringLiteral("%1 %2").arg(s, d.canonical),
            QStringLiteral("%1 %2").arg(s, d.canonical),
            d.canonical
        };
        if (asPrimary) out.primary = item;
        else out.alternatives.append(item);
    };

    if (fromDef.category == ConversionCategory::Length) {
        if (fromDef.canonical == QStringLiteral("inch")) {
            appendUnit(QStringLiteral("cm"), true);
            appendUnit(QStringLiteral("mm"), false);
            appendUnit(QStringLiteral("ft"), false);
        } else if (fromDef.canonical == QStringLiteral("ft")) {
            appendUnit(QStringLiteral("m"), true);
            appendUnit(QStringLiteral("cm"), false);
            appendUnit(QStringLiteral("inch"), false);
        } else if (fromDef.canonical == QStringLiteral("mi")) {
            appendUnit(QStringLiteral("km"), true);
            appendUnit(QStringLiteral("m"), false);
        } else if (fromDef.canonical == QStringLiteral("cm")) {
            appendUnit(QStringLiteral("inch"), true);
            appendUnit(QStringLiteral("m"), false);
            appendUnit(QStringLiteral("ft"), false);
        } else if (fromDef.canonical == QStringLiteral("km")) {
            appendUnit(QStringLiteral("mi"), true);
            appendUnit(QStringLiteral("m"), false);
        } else {
            appendUnit(QStringLiteral("cm"), true);
            appendUnit(QStringLiteral("inch"), false);
            appendUnit(QStringLiteral("ft"), false);
        }
    } else if (fromDef.category == ConversionCategory::Mass) {
        if (fromDef.canonical == QStringLiteral("lb") || fromDef.canonical == QStringLiteral("oz")) {
            appendUnit(QStringLiteral("kg"), true);
            appendUnit(QStringLiteral("g"), false);
        } else if (fromDef.canonical == QStringLiteral("kg")) {
            appendUnit(QStringLiteral("lb"), true);
            appendUnit(QStringLiteral("g"), false);
        } else {
            appendUnit(QStringLiteral("kg"), true);
            appendUnit(QStringLiteral("oz"), false);
        }
    } else if (fromDef.category == ConversionCategory::Volume) {
        if (fromDef.canonical == QStringLiteral("gal") || fromDef.canonical == QStringLiteral("cup") || fromDef.canonical == QStringLiteral("fl oz")) {
            appendUnit(QStringLiteral("l"), true);
            appendUnit(QStringLiteral("ml"), false);
        } else if (fromDef.canonical == QStringLiteral("ml")) {
            appendUnit(QStringLiteral("l"), true);
            appendUnit(QStringLiteral("floz"), false);
        } else {
            appendUnit(QStringLiteral("ml"), true);
            appendUnit(QStringLiteral("gal"), false);
        }
    } else if (fromDef.category == ConversionCategory::Speed) {
        if (fromDef.canonical == QStringLiteral("mph")) {
            appendUnit(QStringLiteral("km/h"), true);
            appendUnit(QStringLiteral("m/s"), false);
        } else if (fromDef.canonical == QStringLiteral("km/h")) {
            appendUnit(QStringLiteral("mph"), true);
            appendUnit(QStringLiteral("m/s"), false);
        } else {
            appendUnit(QStringLiteral("km/h"), true);
            appendUnit(QStringLiteral("mph"), false);
        }
    }
    return true;
}

bool ConversionEngine::tryMath(const QString &input, ConversionResult &out) const {
    // Natural percentage helpers: "15% of 2400", "2400 + 18%", "2400 - 20%"
    static const QRegularExpression rePctOf(
        QStringLiteral("^([0-9]+(?:[.,][0-9]+)?)%\\s*(?:of|x|\\*)\\s*([0-9]+(?:[.,][0-9]+)?)$"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression reAddPct(
        QStringLiteral("^([0-9]+(?:[.,][0-9]+)?)\\s*([+-])\\s*([0-9]+(?:[.,][0-9]+)?)%$"));

    double result = 0.0;
    QString detailTag = QStringLiteral("Sonuç");

    if (const auto m = rePctOf.match(input); m.hasMatch()) {
        double pct = 0.0, base = 0.0;
        if (!parseNumber(m.captured(1), pct) || !parseNumber(m.captured(2), base)) return false;
        result = base * (pct / 100.0);
        detailTag = QStringLiteral("%");
    } else if (const auto m = reAddPct.match(input); m.hasMatch()) {
        double base = 0.0, pct = 0.0;
        if (!parseNumber(m.captured(1), base) || !parseNumber(m.captured(3), pct)) return false;
        const double delta = base * (pct / 100.0);
        result = (m.captured(2) == QStringLiteral("+")) ? (base + delta) : (base - delta);
        detailTag = QStringLiteral("±%");
    } else {
        // Require at least one operator or function/constant so plain numbers don't trigger noise
        static const QRegularExpression reHasOp(QStringLiteral("[+\\-*/^%()]|\\b(sqrt|abs|sin|cos|tan|log|ln|pi|e)\\b"),
                                                QRegularExpression::CaseInsensitiveOption);
        if (!reHasOp.match(input).hasMatch()) {
            return false;
        }
        MathParser parser(input);
        if (!parser.parse(result)) {
            return false;
        }
    }

    const QString s = formatNumber(result, 6);
    out.ok = true;
    out.category = ConversionCategory::Math;
    out.badge = QStringLiteral("HESAP");
    out.sourceLabel = QStringLiteral("Yerel");
    out.primary = {s, s, detailTag};
    return true;
}

} // namespace zethropol::converter
