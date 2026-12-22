// SPDX-License-Identifier: GPL-3.0-or-later
#include "pieces/svg_check.h"

#include "pieces/drawing_effort.h"

#include <QHash>
#include <QList>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QSvgRenderer>
#include <QXmlStreamReader>

#include <algorithm>

namespace {

constexpr int kMaxDepth = 100;
// Characters that Qt Svg has to process, including copies. An element counts like a hundred.
constexpr qint64 kMaxCharacters = 300'000;
constexpr int kElement = 100;
// Rules of a style sheet are compared with every element.
constexpr int kStyleShare = 100;
constexpr double kMaxDrawingEffort = 400'000;

// Everything that loads other files, moves, repeats its content or is expensive to calculate
const QSet<QString> &forbiddenElements()
{
    static const QSet<QString> names{
        QStringLiteral("image"), QStringLiteral("script"), QStringLiteral("foreignObject"), QStringLiteral("filter"),
        QStringLiteral("mask"), QStringLiteral("pattern"), QStringLiteral("video"), QStringLiteral("audio"),
        QStringLiteral("animate"), QStringLiteral("animateColor"), QStringLiteral("animateMotion"),
        QStringLiteral("animateTransform"), QStringLiteral("set"), QStringLiteral("font"), QStringLiteral("glyph"),
        QStringLiteral("missing-glyph"), QStringLiteral("font-face"), QStringLiteral("font-face-uri")};
    return names;
}

// Name without the prefix of its namespace
QStringView localName(QStringView name)
{
    return name.sliced(name.lastIndexOf(u':') + 1);
}

// An element with an id, including everything inside
struct Part
{
    qint64 characters = 0;
    QStringList references;
    qint64 total = -1; // characters including copies, once known
    bool open = false; // is being counted right now
};

class Checker
{
public:
    explicit Checker(const QByteArray &data) : reader_(data)
    {
        // As in Qt Svg
        reader_.setNamespaceProcessing(false);
    }

    bool isHarmless()
    {
        while (!reader_.atEnd()) {
            if (!checkNext())
                return false;
        }
        return !reader_.hasError() && styleCharacters_ * elements_ / kStyleShare + total(QString()) <= kMaxCharacters;
    }

private:
    bool checkNext()
    {
        switch (reader_.readNext()) {
        case QXmlStreamReader::ProcessingInstruction:
            // Qt would load this file.
            return reader_.processingInstructionTarget() != QLatin1String("xml-stylesheet");
        case QXmlStreamReader::StartElement: return checkElement();
        case QXmlStreamReader::EndElement: open_.removeLast(); names_.removeLast(); return true;
        case QXmlStreamReader::Characters:
        case QXmlStreamReader::EntityReference:
            add(reader_.text().size());
            if (names_.isEmpty() || names_.constLast() != QLatin1String("style"))
                return true;
            style_ += reader_.text();
            styleCharacters_ += reader_.text().size();
            // Together, because comments can split the text.
            return checkStyle(style_);
        default: return true;
        }
    }

    bool checkElement()
    {
        const QXmlStreamAttributes attributes = reader_.attributes();
        const QString name = localName(reader_.name()).toString();
        if (forbiddenElements().contains(name) || open_.size() >= kMaxDepth)
            return false;
        ++elements_;
        // Qt falls back to xml:id. The empty name stands for the whole drawing.
        QString id = attributes.value(QLatin1String("id")).toString();
        if (id.isEmpty())
            id = attributes.value(QLatin1String("xml:id")).toString();
        open_ << (open_.isEmpty() ? QString() : id);
        names_ << name;
        add(kElement);
        return std::ranges::all_of(attributes, [this](const QXmlStreamAttribute &attribute) { return checkAttribute(attribute); });
    }

    bool checkAttribute(const QXmlStreamAttribute &attribute)
    {
        const QStringView name = attribute.qualifiedName();
        const QString value = attribute.value().toString().trimmed();
        if (localName(name) == QLatin1String("href"))
            return addReference(value);
        // Notes that drawing programs keep for themselves, such as the path of the file
        if (name.contains(u':'))
            return true;
        add(value.size());
        if (name == QLatin1String("style"))
            return checkStyle(value);
        // Dashes multiply the lines, markers are repeated at every point of a path.
        if ((name == QLatin1String("stroke-dasharray") || name.startsWith(QLatin1String("marker-"))) && value != QLatin1String("none"))
            return false;
        return addUrls(value);
    }

    bool checkStyle(const QString &text)
    {
        // A backslash can hide any of the other words.
        static const QRegularExpression dangerous(
            QStringLiteral(R"rx(@import|\\|(stroke-dasharray|marker(-start|-mid|-end)?)(?!\s*:\s*none)(?![\w-]))rx"),
            QRegularExpression::CaseInsensitiveOption);
        return !dangerous.match(text).hasMatch() && addUrls(text);
    }

    bool addUrls(const QString &text)
    {
        static const QRegularExpression url(QStringLiteral(R"rx(url\s*\(\s*["']?([^"')]*))rx"), QRegularExpression::CaseInsensitiveOption);
        for (const QRegularExpressionMatch &match : url.globalMatch(text)) {
            if (!addReference(match.captured(1).trimmed()))
                return false;
        }
        return true;
    }

    // Only parts of the same drawing are allowed.
    bool addReference(const QString &target)
    {
        if (!target.startsWith(u'#') || target.size() == 1)
            return false;
        for (const QString &part : std::as_const(open_))
            parts_[part].references << target.sliced(1);
        return true;
    }

    void add(qint64 characters)
    {
        for (const QString &part : std::as_const(open_))
            parts_[part].characters += characters;
    }

    qint64 total(const QString &id)
    {
        const auto found = parts_.find(id);
        // Unknown target, or it contains itself
        if (found == parts_.end() || found->open)
            return kMaxCharacters + 1;
        if (found->total >= 0)
            return found->total;
        found->open = true;
        qint64 sum = found->characters;
        const QStringList references = found->references;
        for (const QString &reference : references) {
            if (sum > kMaxCharacters)
                break;
            sum += total(reference);
        }
        Part &part = parts_[id];
        part.open = false;
        part.total = sum;
        return sum;
    }

    QXmlStreamReader reader_;
    QStringList open_; // ids of the elements around the current one
    QStringList names_; // and their names
    QHash<QString, Part> parts_;
    QString style_;
    qint64 styleCharacters_ = 0;
    qint64 elements_ = 0;
};

} // namespace

bool isHarmlessSvg(const QByteArray &data)
{
    if (!Checker(data).isHarmless())
        return false;
    // Only now it is safe to let Qt read the drawing.
    QSvgRenderer svg(data);
    return !svg.isValid() || drawingEffort(svg) <= kMaxDrawingEffort;
}
