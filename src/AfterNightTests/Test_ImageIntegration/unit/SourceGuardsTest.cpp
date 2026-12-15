// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

// The rules of the source tree no case of behaviour can hold, each read from the sources themselves: no bare
// std::min or std::max, which the Windows SDK's macros would expand; no stylesheet, since the look is painted from the
// design tokens; no QSettings but the product's own settings file, since any other is the native store, which no
// test storage root redirects; no shell reached from below it or from another shell; in the shells and the reusable
// components, no colour or font size written as a literal and no design token read in a constructor, where it would be
// kept past a change of theme; and no build name of the filter interpreter the product no longer runs. A guard fails
// naming the file and the line, and says what to write instead.

#include <gtest/gtest.h>

#include <algorithm>
#include <optional>
#include <utility>

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QRegularExpression>
#include <QString>
#include <QSet>
#include <QStringList>

namespace
{

// The repository the suite was built from: the first folder at or above the working directory, the suite's own folder
// or this source file that holds both `src` and `build`. Empty when there is none.
QString repositoryRoot()
{
    QStringList seeds = {QDir::currentPath()};
    if (QCoreApplication::instance() != nullptr)
    {
        seeds.append(QCoreApplication::applicationDirPath());
    }
    seeds.append(QFileInfo(QString::fromUtf8(__FILE__)).absolutePath());
    for (const QString& seed : seeds)
    {
        QDir folder(seed);
        do
        {
            if (QFileInfo::exists(folder.filePath(QStringLiteral("src"))) &&
                QFileInfo::exists(folder.filePath(QStringLiteral("build"))))
            {
                return folder.absolutePath();
            }
        } while (folder.cdUp());
    }
    return {};
}

// The test tree, from the repository's root: its cases read what a guard forbids the product to write - a widget's
// stylesheet, to prove it empty; a settings file of their own in a temporary folder.
constexpr const char* kTestTree = "src/AfterNightTests/";

// The source text with every comment blanked, its line breaks kept so a position still names its line. String and
// character literals stay as they are - a name inside one is not a comment - unless `blankLiterals` asks for what is
// inside them blanked too, their quotes kept, so that a brace in a string is not counted as code.
QString withoutComments(const QString& source, const bool blankLiterals = false)
{
    enum class In
    {
        Code,
        LineComment,
        BlockComment,
        String,
        Character,
        RawString
    };
    QString text = source;
    In state = In::Code;
    QString rawEnd;
    const qsizetype size = text.size();
    for (qsizetype index = 0; index < size; ++index)
    {
        const QChar character = text[index];
        const QChar next = index + 1 < size ? text[index + 1] : QChar();
        switch (state)
        {
        case In::Code:
            if (character == QLatin1Char('/') && next == QLatin1Char('/'))
            {
                state = In::LineComment;
                text[index] = QLatin1Char(' ');
            }
            else if (character == QLatin1Char('/') && next == QLatin1Char('*'))
            {
                state = In::BlockComment;
                text[index] = QLatin1Char(' ');
                text[index + 1] = QLatin1Char(' ');
                ++index;
            }
            else if (character == QLatin1Char('"'))
            {
                // R"delimiter( opens a raw string, which ends at )delimiter" and holds no escape.
                if (index > 0 && text[index - 1] == QLatin1Char('R'))
                {
                    const qsizetype open = text.indexOf(QLatin1Char('('), index);
                    if (open > index && open - index <= 17)
                    {
                        rawEnd = QLatin1Char(')') + text.mid(index + 1, open - index - 1) + QLatin1Char('"');
                        state = In::RawString;
                        index = open;
                        break;
                    }
                }
                state = In::String;
            }
            else if (character == QLatin1Char('\''))
            {
                // A quote between two digits separates them; any other opens a character literal.
                const bool separator = index > 0 && text[index - 1].isLetterOrNumber() && next.isLetterOrNumber() &&
                                       index + 2 < size && text[index + 2] != QLatin1Char('\'');
                if (!separator)
                {
                    state = In::Character;
                }
            }
            break;
        case In::LineComment:
            if (character == QLatin1Char('\n'))
            {
                state = In::Code;
            }
            else if (character != QLatin1Char('\r'))
            {
                text[index] = QLatin1Char(' ');
            }
            break;
        case In::BlockComment:
            if (character == QLatin1Char('*') && next == QLatin1Char('/'))
            {
                text[index] = QLatin1Char(' ');
                text[index + 1] = QLatin1Char(' ');
                ++index;
                state = In::Code;
            }
            else if (character != QLatin1Char('\n') && character != QLatin1Char('\r'))
            {
                text[index] = QLatin1Char(' ');
            }
            break;
        case In::String:
        case In::Character:
            if (character == QLatin1Char('\\'))
            {
                if (blankLiterals)
                {
                    text[index] = QLatin1Char(' ');
                    if (index + 1 < size && text[index + 1] != QLatin1Char('\n'))
                    {
                        text[index + 1] = QLatin1Char(' ');
                    }
                }
                ++index;
            }
            else if (character == (state == In::String ? QLatin1Char('"') : QLatin1Char('\'')) ||
                     character == QLatin1Char('\n'))
            {
                state = In::Code;
            }
            else if (blankLiterals && character != QLatin1Char('\r'))
            {
                text[index] = QLatin1Char(' ');
            }
            break;
        case In::RawString:
            if (text.mid(index, rawEnd.size()) == rawEnd)
            {
                index += rawEnd.size() - 1;
                state = In::Code;
            }
            else if (blankLiterals && character != QLatin1Char('\n') && character != QLatin1Char('\r'))
            {
                text[index] = QLatin1Char(' ');
            }
            break;
        }
    }
    return text;
}

// What a guard found: the file from the repository's root, the line, and the line's text.
struct Finding
{
    QString file;
    int line = 0;
    QString text;

    [[nodiscard]] QString described() const
    {
        return QStringLiteral("%1:%2: %3").arg(file).arg(line).arg(text);
    }
};

// Every match of a pattern in the C and C++ sources under `src`, comments left out, the test tree read only when
// asked: the file, the line and the line's text of each.
QList<Finding> findingsInSources(const QString& root, const QRegularExpression& pattern, bool withTestTree,
                                 int* read = nullptr)
{
    QList<Finding> findings;
    if (read != nullptr)
    {
        *read = 0;
    }
    const QDir rootFolder(root);
    QDirIterator sources(rootFolder.filePath(QStringLiteral("src")),
                         {QStringLiteral("*.cpp"), QStringLiteral("*.h"), QStringLiteral("*.hpp"),
                          QStringLiteral("*.inl"), QStringLiteral("*.cxx"), QStringLiteral("*.cc")},
                         QDir::Files, QDirIterator::Subdirectories);
    while (sources.hasNext())
    {
        const QString path = sources.next();
        const QString relative = rootFolder.relativeFilePath(path);
        if (!withTestTree && relative.startsWith(QLatin1String(kTestTree)))
        {
            continue;
        }
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
        {
            continue;
        }
        QString source = QString::fromUtf8(file.readAll());
        source.remove(QLatin1Char('\r'));
        if (read != nullptr)
        {
            ++*read;
        }
        const QString code = withoutComments(source);
        QRegularExpressionMatchIterator matches = pattern.globalMatch(code);
        if (!matches.hasNext())
        {
            continue;
        }
        const QStringList lines = source.split(QLatin1Char('\n'));
        while (matches.hasNext())
        {
            const QRegularExpressionMatch match = matches.next();
            const int line = static_cast<int>(code.left(match.capturedStart()).count(QLatin1Char('\n'))) + 1;
            findings.append(Finding{relative, line, lines.value(line - 1).trimmed()});
        }
    }
    return findings;
}

QString described(const QList<Finding>& findings)
{
    QStringList lines;
    for (const Finding& finding : findings)
    {
        lines.append(finding.described());
    }
    return lines.join(QLatin1Char('\n'));
}

// The trees whose look is held to the design tokens: the shell core, which every shell is built on, the Observatory
// shell and the reusable components, and the rest of the interface - Controls' controls, services, widgets and dialogs,
// the processes, the application and the full extension host - so that a part added anywhere in it is held from its
// first line. The theme's own tree is where the look is decided, and is not among them.
const QStringList& lookTrees()
{
    static const QStringList trees{QStringLiteral("src/AfterNightShellCore/"),
                                   QStringLiteral("src/AfterNightShellObservatory/"),
                                   QStringLiteral("src/AfterNightControls/components/"),
                                   QStringLiteral("src/AfterNightControls/controls/"),
                                   QStringLiteral("src/AfterNightControls/app/"),
                                   QStringLiteral("src/AfterNightControls/widgets/"),
                                   QStringLiteral("src/AfterNightControls/dialogs/"),
                                   QStringLiteral("src/AfterNightProcesses/"),
                                   QStringLiteral("src/AfterNightApp/"),
                                   QStringLiteral("src/AfterNightExtensionHost/")};
    return trees;
}

// The sources of those trees that still paint as AfterNight 1.1 painted them - a colour or a size of their own, taken
// where they are made - which the guards name rather than read, until each is redrawn from the tokens. A source added
// to the interface is never one of them.
const QSet<QString>& keptLookSources()
{
    static const QSet<QString> sources{
        QStringLiteral("src/AfterNightControls/controls/ImagePointSelectionController.cpp"),
        QStringLiteral("src/AfterNightControls/controls/ImageSampleSelectionController.cpp"),
        QStringLiteral("src/AfterNightControls/controls/ImageStarSelectionController.cpp"),
        QStringLiteral("src/AfterNightControls/controls/ImageViewThemeColors.cpp"),
        QStringLiteral("src/AfterNightControls/controls/LogViewerControl.cpp"),
        QStringLiteral("src/AfterNightControls/controls/LogViewerSettingsControl.cpp"),
        QStringLiteral("src/AfterNightControls/controls/ProcessButtonIcons.cpp"),
        QStringLiteral("src/AfterNightControls/controls/annotation/AnnotationPicture.cpp"),
        QStringLiteral("src/AfterNightControls/controls/drawing/DrawingCanvasController.cpp"),
        QStringLiteral("src/AfterNightControls/controls/drawing/ShapeEngine.cpp"),
        QStringLiteral("src/AfterNightControls/widgets/CurvesWidget.cpp"),
        QStringLiteral("src/AfterNightControls/widgets/FeaturedFileCard.cpp"),
        QStringLiteral("src/AfterNightControls/widgets/HistogramWidget.cpp"),
        QStringLiteral("src/AfterNightControls/widgets/ImageViewWidget.cpp"),
        QStringLiteral("src/AfterNightControls/widgets/SubStageIndicatorWidget.cpp"),
        QStringLiteral("src/AfterNightControls/widgets/TableWidget.cpp"),
        QStringLiteral("src/AfterNightProcesses/processes/ImageIntegration/tabs/RegistrationTabHelpers.cpp"),
        QStringLiteral("src/AfterNightProcesses/processes/ImageIntegration/tabs/WorkflowHistoryDelegate.cpp"),
        QStringLiteral("src/AfterNightProcesses/processes/ImageIntegration/ui_models/GroupTreeModel.cpp"),
        QStringLiteral("src/AfterNightProcesses/processes/ImageIntegration/widgets/FrameQualityDashboard.cpp"),
        QStringLiteral("src/AfterNightProcesses/processes/ImageIntegration/workflow/WorkflowArchiver.cpp"),
        QStringLiteral(
            "src/AfterNightProcesses/processes/PhotometricColorCalibration/PhotometricColorCalibrationProcess.cpp"),
    };
    return sources;
}

// The constructors of those trees, by their source, that read the design tokens as AfterNight 1.1's parts did, named
// as `keptLookSources()` names its sources.
const QSet<QString>& keptConstructorSources()
{
    static const QSet<QString> sources{
        QStringLiteral("src/AfterNightControls/controls/AutostretchSettingsControl.cpp"),
        QStringLiteral("src/AfterNightControls/controls/ExtensionNativeProcessWindow.cpp"),
        QStringLiteral("src/AfterNightControls/controls/ImageAstrometryInfoControl.cpp"),
        QStringLiteral("src/AfterNightControls/controls/NewSequenceControl.cpp"),
        QStringLiteral("src/AfterNightControls/controls/PixelMathEditControl.cpp"),
        QStringLiteral("src/AfterNightControls/controls/PlateSolveControl.cpp"),
        QStringLiteral("src/AfterNightControls/controls/annotation/AnnotateImageControl.cpp"),
        QStringLiteral("src/AfterNightControls/controls/drawing/DrawingToolbar.cpp"),
        QStringLiteral("src/AfterNightControls/controls/settings/ExtensionSettingsSection.cpp"),
        QStringLiteral("src/AfterNightControls/dialogs/CatalogDownloadDialog.cpp"),
        QStringLiteral("src/AfterNightControls/dialogs/CatalogSearchDialog.cpp"),
        QStringLiteral("src/AfterNightControls/widgets/ImagePreviewWidget.cpp"),
        QStringLiteral("src/AfterNightProcesses/processes/GHTransformationProcess.cpp"),
        QStringLiteral("src/AfterNightProcesses/processes/ImageIntegration/ImageIntegrationProcess.cpp"),
        QStringLiteral("src/AfterNightProcesses/processes/ImageIntegration/dialogs/BlinkComparatorDialog.cpp"),
        QStringLiteral("src/AfterNightProcesses/processes/ImageIntegration/dialogs/CometTrackingDialog.h"),
        QStringLiteral("src/AfterNightProcesses/processes/ImageIntegration/dialogs/ManualRegistrationDialog.cpp"),
        QStringLiteral("src/AfterNightProcesses/processes/ImageIntegration/tabs/RegistrationTab.cpp"),
        QStringLiteral("src/AfterNightProcesses/processes/ImageIntegration/tabs/WorkflowProgressPipelineWidget.cpp"),
        QStringLiteral("src/AfterNightProcesses/processes/ImageIntegration/widgets/FrameQualityDashboard.cpp"),
        QStringLiteral("src/AfterNightProcesses/processes/PixelMathProcess.cpp"),
        QStringLiteral(
            "src/AfterNightProcesses/processes/SpectrophotometricColorCalibration/SpccProcessReadinessPanel.cpp"),
    };
    return sources;
}

// A C or C++ source of a guarded tree: its path from the repository's root, its text, and its text without comments.
struct GuardedSource
{
    QString file;
    QString source;
    QString code;
};

// Every C and C++ source under the trees, its line breaks made `\n`.
QList<GuardedSource> sourcesUnder(const QString& root, const QStringList& trees)
{
    QList<GuardedSource> sources;
    const QDir rootFolder(root);
    for (const QString& tree : trees)
    {
        QDirIterator files(
            rootFolder.filePath(tree),
            {QStringLiteral("*.cpp"), QStringLiteral("*.h"), QStringLiteral("*.hpp"), QStringLiteral("*.inl")},
            QDir::Files, QDirIterator::Subdirectories);
        while (files.hasNext())
        {
            const QString path = files.next();
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly))
            {
                continue;
            }
            QString source = QString::fromUtf8(file.readAll());
            source.remove(QLatin1Char('\r'));
            sources.append(GuardedSource{rootFolder.relativeFilePath(path), source, withoutComments(source)});
        }
    }
    return sources;
}

// The line of a position in a text, counted from one.
int lineAt(const QString& text, const qsizetype position)
{
    return static_cast<int>(text.left(position).count(QLatin1Char('\n'))) + 1;
}

// The position of the bracket that closes the one at `open` - a parenthesis, a brace or an angle bracket - or -1.
qsizetype closingBracket(const QString& code, const qsizetype open)
{
    const QChar opening = code[open];
    const QChar closing = opening == QLatin1Char('(')   ? QLatin1Char(')')
                          : opening == QLatin1Char('{') ? QLatin1Char('}')
                          : opening == QLatin1Char('[') ? QLatin1Char(']')
                                                        : QLatin1Char('>');
    int depth = 0;
    for (qsizetype index = open; index < code.size(); ++index)
    {
        if (code[index] == opening)
        {
            ++depth;
        }
        else if (code[index] == closing && --depth == 0)
        {
            return index;
        }
    }
    return -1;
}

// The first position at or after `from` that is not a space.
qsizetype skipSpaces(const QString& code, qsizetype from)
{
    while (from < code.size() && code[from].isSpace())
    {
        ++from;
    }
    return from;
}

// Where a constructor whose parameters open at `open` is defined: from the parameters' end to the end of its body,
// the initializers included. Empty when the text there declares the constructor but does not define it, or is no
// constructor at all.
std::optional<std::pair<qsizetype, qsizetype>> constructorDefinition(const QString& code, const qsizetype open)
{
    const qsizetype parametersEnd = closingBracket(code, open);
    if (parametersEnd < 0)
    {
        return std::nullopt;
    }
    qsizetype at = skipSpaces(code, parametersEnd + 1);
    if (code.mid(at, 8) == QLatin1String("noexcept"))
    {
        at = skipSpaces(code, at + 8);
        if (at < code.size() && code[at] == QLatin1Char('('))
        {
            at = skipSpaces(code, closingBracket(code, at) + 1);
        }
    }
    if (at < code.size() && code[at] == QLatin1Char(':') && code.mid(at, 2) != QLatin1String("::"))
    {
        // The initializers: each a name, perhaps qualified or with template arguments, and its value in parentheses or
        // braces, separated by commas, up to the brace that opens the body.
        at = skipSpaces(code, at + 1);
        while (at < code.size())
        {
            while (at < code.size() &&
                   (code[at].isLetterOrNumber() || code[at] == QLatin1Char('_') || code[at] == QLatin1Char(':')))
            {
                ++at;
            }
            at = skipSpaces(code, at);
            if (at < code.size() && code[at] == QLatin1Char('<'))
            {
                at = skipSpaces(code, closingBracket(code, at) + 1);
            }
            if (at >= code.size() || (code[at] != QLatin1Char('(') && code[at] != QLatin1Char('{')))
            {
                return std::nullopt;
            }
            const qsizetype valueEnd = closingBracket(code, at);
            if (valueEnd < 0)
            {
                return std::nullopt;
            }
            at = skipSpaces(code, valueEnd + 1);
            if (at < code.size() && code[at] == QLatin1Char(','))
            {
                at = skipSpaces(code, at + 1);
                continue;
            }
            break;
        }
    }
    if (at >= code.size() || code[at] != QLatin1Char('{'))
    {
        return std::nullopt; // a declaration, `= default`, `= delete`, or no constructor
    }
    const qsizetype bodyEnd = closingBracket(code, at);
    if (bodyEnd < 0)
    {
        return std::nullopt;
    }
    return std::make_pair(parametersEnd, bodyEnd);
}

// Whether the text before a name at `position` lets it begin a declaration: the start of the file, the end of a
// statement or a block, an access specifier's colon, or `explicit`, `inline` or `constexpr`.
bool beginsADeclaration(const QString& code, const qsizetype position)
{
    qsizetype before = position - 1;
    while (before >= 0 && code[before].isSpace())
    {
        --before;
    }
    if (before < 0)
    {
        return true;
    }
    const QChar last = code[before];
    if (last == QLatin1Char(';') || last == QLatin1Char('{') || last == QLatin1Char('}'))
    {
        return true;
    }
    if (last == QLatin1Char(':'))
    {
        return before == 0 || code[before - 1] != QLatin1Char(':');
    }
    qsizetype wordStart = before;
    while (wordStart > 0 && (code[wordStart - 1].isLetterOrNumber() || code[wordStart - 1] == QLatin1Char('_')))
    {
        --wordStart;
    }
    const QString word = code.mid(wordStart, before - wordStart + 1);
    return word == QLatin1String("explicit") || word == QLatin1String("inline") || word == QLatin1String("constexpr");
}

} // namespace

// No source calls std::min or std::max by its bare name: <windows.h> defines both as macros, which would expand the
// call. The name goes in parentheses - (std::max)(a, b).
TEST(SourceGuards, NoRawStdMinMaxCallsInSrc)
{
    const QString repoRoot = repositoryRoot();
    ASSERT_FALSE(repoRoot.isEmpty());

    const QRegularExpression rawMinMax(QStringLiteral(R"(std::(?:max|min)(?:<[^>\r\n]+>)?\()"));
    QStringList violations;

    QDirIterator it(QDir(repoRoot).filePath(QStringLiteral("src")),
                    {QStringLiteral("*.cpp"), QStringLiteral("*.h"), QStringLiteral("*.hpp"), QStringLiteral("*.inl"),
                     QStringLiteral("*.cxx"), QStringLiteral("*.cc")},
                    QDir::Files, QDirIterator::Subdirectories);
    int read = 0;
    while (it.hasNext())
    {
        const QString path = it.next();
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        {
            continue;
        }
        ++read;

        const QString content = QString::fromUtf8(file.readAll());
        const QRegularExpressionMatchIterator matches = rawMinMax.globalMatch(content);
        if (matches.hasNext())
        {
            violations.append(QDir(repoRoot).relativeFilePath(path));
            if (violations.size() >= 20)
            {
                break;
            }
        }
    }

    EXPECT_GT(read, 1000) << "the guard read too few sources to have read the tree";
    EXPECT_TRUE(violations.isEmpty()) << violations.join(QStringLiteral("\n")).toStdString();
}

// A Clang loop hint reaches every Clang, clang-cl included. clang-cl defines _MSC_VER beside __clang__, so a hint
// guarded on `defined(__clang__) && !defined(_MSC_VER)` reaches the Linux build only, and the Windows build - which
// clang-cl makes - compiles the loop without it: neither the Clang pragma nor Microsoft's `#pragma loop`, which
// clang-cl does not take. A Clang pragma is guarded on __clang__ alone.
TEST(SourceGuards, ClangLoopHintsReachClangCl)
{
    const QString root = repositoryRoot();
    ASSERT_FALSE(root.isEmpty());

    const QRegularExpression hiddenHint(QStringLiteral(
        R"(defined\s*\(\s*__clang__\s*\)\s*&&\s*!\s*defined\s*\(\s*_MSC_VER\s*\)[^\n]*\n\s*#\s*pragma\s+clang\s+loop)"));
    int read = 0;
    const QList<Finding> findings = findingsInSources(root, hiddenHint, true, &read);
    EXPECT_GT(read, 1000) << "the guard read too few sources to have read the tree";
    EXPECT_TRUE(findings.isEmpty()) << "a Clang loop hint that clang-cl never sees; guard it on defined(__clang__) "
                                       "alone:\n"
                                    << described(findings).toStdString();
}

// No source reads or spells a floating number through the C library's locale - the string-to-number calls of the C
// and C++ libraries, a printf or scanf conversion of a floating number. Qt sets that locale from the environment on
// Unix, and under a decimal comma "120.5" read as 120 and 0.8 was spelled "0,8": a card's exposure, a decimal EXIF
// value, a lineage record. A card's number is read through parseNumericCard, any other through std::from_chars, and a
// number is spelled through std::to_chars. The cases are not read: they set a locale to prove the rest holds under it.
// Nor is the bench: its programs make no Qt application and never take the environment's locale.
TEST(SourceGuards, NoNumberGoesThroughTheCLibrarysLocaleInSrc)
{
    const QString repoRoot = repositoryRoot();
    ASSERT_FALSE(repoRoot.isEmpty());

    const QRegularExpression conversion(
        QStringLiteral(R"(\bstd::sto(?:d|f|ld)\s*\(|\b(?:std::)?(?:strto(?:d|f|ld)|atof)\s*\(|)"
                       R"(\b(?:std::)?v?(?:s|sn|f)?printf\s*\([^;]*"[^"]*%[-+ #0-9.*hlLjzt]*[fFeEgGaA]|)"
                       R"(\b(?:std::)?v?(?:s|f)?scanf\s*\([^;]*"[^"]*%[-+ #0-9.*hlLjzt]*[fFeEgGaA])"));
    const QDir root(repoRoot);
    QStringList violations;
    QDirIterator it(root.filePath(QStringLiteral("src")),
                    {QStringLiteral("*.cpp"), QStringLiteral("*.h"), QStringLiteral("*.hpp"), QStringLiteral("*.inl"),
                     QStringLiteral("*.cxx"), QStringLiteral("*.cc")},
                    QDir::Files, QDirIterator::Subdirectories);
    int read = 0;
    while (it.hasNext())
    {
        const QString path = it.next();
        const QString relative = root.relativeFilePath(path);
        if (relative.startsWith(QStringLiteral("src/AfterNightTests/")) ||
            relative.startsWith(QStringLiteral("src/AfterNightBench/")))
        {
            continue;
        }
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        {
            continue;
        }
        ++read;
        const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
        for (qsizetype index = 0; index < lines.size(); ++index)
        {
            const QString line = lines.at(index).trimmed();
            if (line.startsWith(QStringLiteral("//")) || line.startsWith(QLatin1Char('*')))
            {
                continue;
            }
            if (conversion.match(line).hasMatch())
            {
                violations.append(QStringLiteral("%1:%2: %3").arg(relative).arg(index + 1).arg(line));
            }
        }
    }

    EXPECT_GT(read, 1000) << "the guard read too few sources to have read the tree";
    EXPECT_TRUE(violations.isEmpty()) << violations.join(QStringLiteral("\n")).toStdString();
}

// The product has no stylesheet: no source sets or reads one, none names the stylesheet style, none names a .qss file
// and the tree holds none. A widget's look is painted from the design tokens - by the proxy style, by the dock
// decorations or by its own paintEvent - so that a theme change repaints it; a stylesheet replaces that style for the
// widget and everything under it. A comment may name a stylesheet. The test tree is not read: its cases read a
// widget's stylesheet to prove it empty.
// Under Night the screen shows no hue but red. A colour no token holds - a fixed colour of a plot, a selection's
// line - is drawn through colorAsShown(), and the dark theme's tokens, which Night does not map, are read only where
// the line maps them or chooses Night's tokens under Night. The guard finds a pen or a brush given one of Qt's hues
// as it is, and every other read of darkTokens(); the theme's own sources, which define them, are not read.
TEST(SourceGuards, NoLiteralHueEscapesNight)
{
    const QString root = repositoryRoot();
    ASSERT_FALSE(root.isEmpty());
    const QRegularExpression hue(QStringLiteral(
        R"(\b(?:setColor|setPen|setBrush|QPen|QBrush)\s*\(\s*Qt::(?:white|yellow|magenta|cyan|green|blue|darkYellow|)"
        R"(darkMagenta|darkCyan|darkGreen|darkBlue|gray|darkGray|lightGray)\b|\bdarkTokens\s*\(\s*\))"));
    QList<Finding> unexpected;
    int read = 0;
    for (const Finding& finding : findingsInSources(root, hue, false, &read))
    {
        if (finding.file.startsWith(QLatin1String("src/AfterNightControls/theme/AnDesignTokens.")))
        {
            continue;
        }
        if (finding.text.contains(QLatin1String("darkTokens")) &&
            (finding.text.contains(QLatin1String("colorAsShown(")) ||
             finding.text.contains(QLatin1String("isNightMode()"))))
        {
            continue;
        }
        unexpected.append(finding);
    }
    EXPECT_GT(read, 1000) << "the guard read too few sources to have read the tree";
    EXPECT_TRUE(unexpected.isEmpty()) << "a colour that escapes Night's mapping; draw it through "
                                         "an::ui::colorAsShown(), or read the tokens in force:\n"
                                      << described(unexpected).toStdString();
}

TEST(SourceGuards, NoStyleSheetsInSrc)
{
    const QString root = repositoryRoot();
    ASSERT_FALSE(root.isEmpty());

    const QRegularExpression styleSheet(
        QStringLiteral(R"(\bsetStyleSheet\b|\bstyleSheet\s*\(|\bQStyleSheetStyle\b|\.qss\b)"));
    int read = 0;
    const QList<Finding> findings = findingsInSources(root, styleSheet, false, &read);
    EXPECT_GT(read, 1000) << "the guard read too few sources to have read the tree";
    EXPECT_TRUE(findings.isEmpty())
        << "a stylesheet in the product's sources; paint the widget from an::ui::tokens() instead, or give it a "
           "property the proxy style reads:\n"
        << described(findings).toStdString();

    QStringList files;
    QDirIterator sheets(QDir(root).filePath(QStringLiteral("src")), {QStringLiteral("*.qss")}, QDir::Files,
                        QDirIterator::Subdirectories);
    while (sheets.hasNext())
    {
        files.append(QDir(root).relativeFilePath(sheets.next()));
    }
    EXPECT_TRUE(files.isEmpty()) << "a stylesheet file under src:\n" << files.join(QLatin1Char('\n')).toStdString();
}

// The product makes no QSettings of its own: every one is what an::ui::applicationSettings() returns, the settings
// file under the application's local data. A QSettings made by default, or from an organization and an application,
// is the platform's native store - the registry on Windows - which no test storage root redirects. The guard finds
// every QSettings object a source makes - declared with arguments or with none, made as a temporary, allocated - and
// every function that returns one by value, and allows the two functions named here. A QSettings a source receives
// by reference, or copies from one of the two functions, is neither. The test tree is not read: a case makes a
// settings file of its own in a temporary folder.
TEST(SourceGuards, NoDefaultQSettingsInSrc)
{
    const QString root = repositoryRoot();
    ASSERT_FALSE(root.isEmpty());

    // The product's settings file, and the one wrapper of it.
    const QStringList allowed = {
        QStringLiteral("src/AfterNightControls/app/ApplicationStorage.h: [[nodiscard]] inline QSettings "
                       "applicationSettings()"),
        QStringLiteral("src/AfterNightControls/app/ApplicationStorage.h: return "
                       "QSettings(applicationSettingsFilePath(), QSettings::IniFormat);"),
        QStringLiteral("src/AfterNightProcesses/processes/ImageIntegration/dialogs/BlinkComparatorDialog.cpp: "
                       "[[nodiscard]] QSettings windowSettings()"),
    };

    // `QSettings name;`, `QSettings name(...)`, `QSettings name{...}` and a function `QSettings name()`; a temporary
    // `QSettings(...)` or `QSettings{...}`; `new QSettings`; and `make_unique<QSettings>(...)` and its kin.
    const QRegularExpression made(QStringLiteral(
        R"(\bQSettings\s+[A-Za-z_]\w*\s*[;({]|\bQSettings\s*[({]|\bnew\s+QSettings\b|<\s*QSettings\s*>\s*\()"));
    QList<Finding> unexpected;
    QStringList met;
    int read = 0;
    for (const Finding& finding : findingsInSources(root, made, false, &read))
    {
        const QString entry = finding.file + QStringLiteral(": ") + finding.text;
        if (allowed.contains(entry))
        {
            met.append(entry);
        }
        else
        {
            unexpected.append(finding);
        }
    }
    EXPECT_GT(read, 1000) << "the guard read too few sources to have read the tree";
    EXPECT_TRUE(unexpected.isEmpty())
        << "a QSettings the product makes itself; read and write the interface's settings through "
           "an::ui::applicationSettings() (app/ApplicationStorage.h) instead:\n"
        << described(unexpected).toStdString();
    for (const QString& entry : allowed)
    {
        EXPECT_TRUE(met.contains(entry)) << "the guard allows a line the sources no longer hold: "
                                         << entry.toStdString();
    }
}

// A shell is reached only by the application that composes it and by the suites that drive it. No unit of Controls,
// the processes library or the shell core includes a header of a shell - the shell core is what every shell is built
// on, and the libraries below it know no window - no suite below them includes one, and no shell includes another's:
// two shells are two ways to show the same application, and one that reached into the other would carry it into every
// run of its own. An include is a shell's when it names a file of the shell's tree and nothing beside the including
// file; the shell's own tree, the application and the shell's suites are left out.
TEST(SourceGuards, ShellsDoNotReachEachOther)
{
    const QString root = repositoryRoot();
    ASSERT_FALSE(root.isEmpty());
    const QDir rootFolder(root);

    struct Shell
    {
        QString tree;
        QStringList reachers;
    };
    // Each shell's tree, and the trees that may include it: the application and the suites that drive it.
    const QList<Shell> shells = {
        {QStringLiteral("src/AfterNightShellObservatory/"),
         {QStringLiteral("src/AfterNightApp/"), QStringLiteral("src/AfterNightTests/Test_ShellObservatory/"),
          QStringLiteral("src/AfterNightTests/Test_ShellParity/"),
          QStringLiteral("src/AfterNightTests/Test_AfterNightApp/")}},
    };

    const QRegularExpression include(QStringLiteral(R"(^[ \t]*#[ \t]*include[ \t]*[<"]([^>"]+)[>"])"),
                                     QRegularExpression::MultilineOption);
    QList<Finding> findings;
    int read = 0;
    for (const Shell& shell : shells)
    {
        // The names a source includes the shell's headers by: their paths inside the tree.
        QSet<QString> headers;
        QDirIterator files(rootFolder.filePath(shell.tree), {QStringLiteral("*.h"), QStringLiteral("*.hpp")},
                           QDir::Files, QDirIterator::Subdirectories);
        while (files.hasNext())
        {
            headers.insert(QDir(rootFolder.filePath(shell.tree)).relativeFilePath(files.next()));
        }
        // Every library precompiles a header of that name of its own, which its sources reach in its own root.
        headers.remove(QStringLiteral("stdafx.hpp"));
        ASSERT_FALSE(headers.isEmpty()) << shell.tree.toStdString() << " holds no header";

        QDirIterator sources(
            rootFolder.filePath(QStringLiteral("src")),
            {QStringLiteral("*.cpp"), QStringLiteral("*.h"), QStringLiteral("*.hpp"), QStringLiteral("*.inl")},
            QDir::Files, QDirIterator::Subdirectories);
        while (sources.hasNext())
        {
            const QString path = sources.next();
            const QString relative = rootFolder.relativeFilePath(path);
            const bool reaches = relative.startsWith(shell.tree) ||
                                 std::any_of(shell.reachers.cbegin(), shell.reachers.cend(),
                                             [&relative](const QString& tree) { return relative.startsWith(tree); });
            if (reaches)
            {
                continue;
            }
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly))
            {
                continue;
            }
            ++read;
            QString source = QString::fromUtf8(file.readAll());
            source.remove(QLatin1Char('\r'));
            const QString code = withoutComments(source);
            QRegularExpressionMatchIterator matches = include.globalMatch(code);
            while (matches.hasNext())
            {
                const QRegularExpressionMatch match = matches.next();
                QString name = match.captured(1);
                const QString prefix = shell.tree.mid(QStringLiteral("src/").size());
                if (name.startsWith(prefix))
                {
                    name = name.mid(prefix.size());
                }
                else if (QFileInfo::exists(QFileInfo(path).dir().filePath(name)))
                {
                    continue; // a file beside the includer, of the same name
                }
                if (!headers.contains(name))
                {
                    continue;
                }
                const int line = static_cast<int>(code.left(match.capturedStart()).count(QLatin1Char('\n'))) + 1;
                findings.append(Finding{relative, line, source.split(QLatin1Char('\n')).value(line - 1).trimmed()});
            }
        }
    }

    EXPECT_GT(read, 1000) << "the guard read too few sources to have read the tree";
    EXPECT_TRUE(findings.isEmpty())
        << "a shell's header included from below it or from another shell; reach the application through the shell "
           "core's units and contract (core/IShell.h) instead:\n"
        << described(findings).toStdString();
}

// The classic shell is gone, and the Classic style profile with it: no source names the profile, the classic shell's
// tree and its suite's are not in the repository, and no source - of the product or of the test tree - includes a
// header that went with them: the classic shell's, its suite's and those of the parts only it showed. A comment may
// name one.
TEST(SourceGuards, NoClassicProfileIsLeft)
{
    const QString root = repositoryRoot();
    ASSERT_FALSE(root.isEmpty());
    const QDir rootFolder(root);

    for (const QString& tree :
         {QStringLiteral("src/AfterNightShellClassic"), QStringLiteral("src/AfterNightTests/Test_ShellClassic")})
    {
        EXPECT_FALSE(rootFolder.exists(tree)) << tree.toStdString() << " is still in the repository";
    }

    int read = 0;
    const QList<Finding> named =
        findingsInSources(root, QRegularExpression(QStringLiteral(R"(\bStyleProfile\s*::\s*Classic\b)")), true, &read);
    EXPECT_GT(read, 1000) << "the guard read too few sources to have read the tree";
    EXPECT_TRUE(named.isEmpty()) << "a source names the Classic style profile, which is gone; the Observatory profile "
                                    "is the only one:\n"
                                 << described(named).toStdString();

    // The headers that went: an include names one by its file name, from whichever folder it is reached - the classic
    // shell's, its suite's and its driver's, the profile's test scope, the dashboard and the parts only it used, Image
    // Integration's window of a run's progress, and the switches that chose a path of AfterNight 1.x.
    static const QStringList removed{
        QStringLiteral("AfterNightApp.h"),
        QStringLiteral("AfterNightAppUiBuilder.h"),
        QStringLiteral("AfterNightShellClassicExport.h"),
        QStringLiteral("ClassicShell.h"),
        QStringLiteral("ClassicUiBootstrap.h"),
        QStringLiteral("ClassicWindowLayout.h"),
        QStringLiteral("MenuActionManager.h"),
        QStringLiteral("ViewControlCoordinator.h"),
        QStringLiteral("ApplicationDriving.h"),
        QStringLiteral("ClassicDriver.h"),
        QStringLiteral("ScopedStyleProfile.h"),
        QStringLiteral("MainDashboard.h"),
        QStringLiteral("DashboardToolbar.h"),
        QStringLiteral("DashboardIdentityBar.h"),
        QStringLiteral("RecentFilesGrid.h"),
        QStringLiteral("ActionCardEventFilter.h"),
        QStringLiteral("WorkflowProgressDialogV2.h"),
        QStringLiteral("ModernizationFeatureFlags.h"),
    };
    const QRegularExpression include(QStringLiteral(R"(^[ \t]*#[ \t]*include[ \t]*[<"]([^>"]+)[>"])"),
                                     QRegularExpression::MultilineOption);
    QList<Finding> included;
    for (const Finding& finding : findingsInSources(root, include, true))
    {
        const QString name = include.match(finding.text).captured(1);
        if (removed.contains(QFileInfo(name).fileName()) || name.contains(QLatin1String("AfterNightShellClassic/")) ||
            name.contains(QLatin1String("Test_ShellClassic/")))
        {
            included.append(finding);
        }
    }
    EXPECT_TRUE(included.isEmpty()) << "a source includes a header that went with the classic shell:\n"
                                    << described(included).toStdString();
}

// The filter interpreter the product no longer runs left whole: its library, the adapter that put it behind the
// engine's vocabulary, their suite, the third-party workspace that built the library and the switch that left it out.
// No file under `src`, `build` or `installer` holds a name a build of it needed - the library's target, an identifier
// of its C or C++ interface, its include folder, a class or the export macro of the adapter, the switch or the macro
// the adapter was compiled with - and nothing the build, the checkers, the registers or the installers read names the
// library at all. Its name in prose, with its apostrophe, credits the filter Local Contrast Enhancement derives from,
// in that process's sources and the About dialog, and is not one of the names. Not read: the table of retired targets
// and its test, which name the library, the adapter and the suite so that a host that built them removes what they
// left; a generated project tree, which the definitions write; the folder the Linux packager stages the AppImage in,
// which holds the product as built and its guide, whose pages give the credit; and this file, which holds the
// patterns.
TEST(SourceGuards, NoBuildNameOfTheRetiredInterpreterIsLeft)
{
    const QString root = repositoryRoot();
    ASSERT_FALSE(root.isEmpty());
    const QDir rootFolder(root);

    for (const QString& gone :
         {QStringLiteral("src/AfterNightEngineGmicAdapter"),
          QStringLiteral("src/AfterNightTests/Test_EngineGmicAdapter"), QStringLiteral("3rdparty/src/gmic"),
          QStringLiteral("scripts/arto_huotari.gmic"), QStringLiteral("build/premake/afternight-3rdparty-pm5.lua")})
    {
        EXPECT_FALSE(rootFolder.exists(gone)) << gone.toStdString() << " is still in the repository";
    }

    // A name a build of the library needed, wherever it is read; and, where no credit is due, the library's own name.
    const QRegularExpression buildName(
        QStringLiteral(R"(cgmic|gmic_|gmic/|Gmic[A-Z]|GMIC[A-Z_]|AFTERNIGHT_(?:HAS_)?GMIC\b)"));
    const QRegularExpression libraryName(QStringLiteral(R"(\bg'?mic\b)"), QRegularExpression::CaseInsensitiveOption);
    static const QStringList notRead{
        QStringLiteral("build/scripts/tools/active_targets.py"),
        QStringLiteral("build/scripts/tools/active_targets_test.py"),
        QStringLiteral("src/AfterNightTests/Test_ImageIntegration/unit/SourceGuardsTest.cpp"),
    };
    // Where `installer/linux_packager.sh` stages the AppImage, which the repository ignores.
    static const QString staged = QStringLiteral("installer/AppDir/");
    static const QStringList textSuffixes{
        QStringLiteral("bat"),          QStringLiteral("c"),        QStringLiteral("cc"),
        QStringLiteral("cjs"),          QStringLiteral("cmake"),    QStringLiteral("cmd"),
        QStringLiteral("cpp"),          QStringLiteral("csv"),      QStringLiteral("cxx"),
        QStringLiteral("desktop"),      QStringLiteral("diff"),     QStringLiteral("doxyfile"),
        QStringLiteral("expectations"), QStringLiteral("gn"),       QStringLiteral("h"),
        QStringLiteral("hpp"),          QStringLiteral("in"),       QStringLiteral("inl"),
        QStringLiteral("iss"),          QStringLiteral("js"),       QStringLiteral("json"),
        QStringLiteral("lua"),          QStringLiteral("manifest"), QStringLiteral("md"),
        QStringLiteral("patch"),        QStringLiteral("ps1"),      QStringLiteral("py"),
        QStringLiteral("qrc"),          QStringLiteral("rc"),       QStringLiteral("sh"),
        QStringLiteral("tsv"),          QStringLiteral("txt"),      QStringLiteral("xml"),
        QStringLiteral("yml"),
    };

    // The project trees a generation wrote, each marked by the stamp the configure scripts leave in it, and the CMake
    // build's trees, one per preset under build/cmake.
    QStringList generated{QStringLiteral("build/cmake/")};
    for (const QString& folder :
         QDir(rootFolder.filePath(QStringLiteral("build"))).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
    {
        if (QFileInfo::exists(rootFolder.filePath(QStringLiteral("build/%1/.premake-generated").arg(folder))))
        {
            generated.append(QStringLiteral("build/%1/").arg(folder));
        }
    }

    int read = 0;
    QStringList findings;
    for (const QString& tree : {QStringLiteral("src"), QStringLiteral("build"), QStringLiteral("installer")})
    {
        const bool creditsNothing = tree != QLatin1String("src");
        QDirIterator files(rootFolder.filePath(tree), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (files.hasNext())
        {
            const QString path = files.next();
            const QString relative = rootFolder.relativeFilePath(path);
            if (notRead.contains(relative) || relative.contains(QLatin1String("/__pycache__/")) ||
                std::any_of(generated.cbegin(), generated.cend(),
                            [&relative](const QString& folder) { return relative.startsWith(folder); }) ||
                relative.startsWith(staged) || !textSuffixes.contains(QFileInfo(path).suffix().toLower()))
            {
                continue;
            }
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly))
            {
                continue;
            }
            ++read;
            const QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
            for (qsizetype index = 0; index < lines.size(); ++index)
            {
                const QString& line = lines.at(index);
                if (buildName.match(line).hasMatch() || (creditsNothing && libraryName.match(line).hasMatch()))
                {
                    findings.append(QStringLiteral("%1:%2: %3").arg(relative).arg(index + 1).arg(line.trimmed()));
                }
            }
        }
    }

    EXPECT_GT(read, 1000) << "the guard read too few files to have read the tree";
    EXPECT_TRUE(findings.isEmpty()) << "a file still names the filter interpreter the product no longer builds:\n"
                                    << findings.join(QLatin1Char('\n')).toStdString();
}

// In the shell core and the reusable components no colour and no font size is written as a literal: a colour comes
// from the design tokens in force and a size from their metrics, so that a theme, a preset, Night or a density reaches
// every part. The guard finds a QColor made from numbers, a name or a string, in any of the forms a source makes one -
// a temporary, a variable, QColor::from..., qRgb - a Qt colour constant but Qt::transparent, a "#RRGGBB" string, and a
// point or pixel size set from a number. A comment may name one. The theme's tree, where the look is decided, and the
// test tree are not read.
TEST(SourceGuards, NoLookLiteralsInShellsAndComponents)
{
    const QString root = repositoryRoot();
    ASSERT_FALSE(root.isEmpty());

    const QString literal = QStringLiteral(R"re((?:[-+]?[0-9.]|"|Qt::|QStringLiteral|QLatin1String|u"))re");
    const QRegularExpression look(
        QStringLiteral(R"(\bQColor\s*[({]\s*)") + literal + QStringLiteral(R"(|\bQColor\s+[A-Za-z_]\w*\s*[({]\s*)") +
        literal + QStringLiteral(R"(|\bQColor::from\w+\s*\(\s*)") + literal +
        QStringLiteral(R"(|\bqRgba?\s*\(\s*[0-9])") +
        QStringLiteral(R"(|\bQt::(?:color0|color1|black|white|darkGray|gray|lightGray|red|green|blue|cyan|magenta|)"
                       R"(yellow|darkRed|darkGreen|darkBlue|darkCyan|darkMagenta|darkYellow)\b)") +
        QStringLiteral(R"re(|"#(?:[0-9A-Fa-f]{8}|[0-9A-Fa-f]{6}|[0-9A-Fa-f]{3,4})")re") +
        QStringLiteral(R"(|\bset(?:PointSize|PointSizeF|PixelSize)\s*\(\s*[-+]?[0-9.])"));
    ASSERT_TRUE(look.isValid()) << look.errorString().toStdString();

    QList<Finding> findings;
    const QList<GuardedSource> sources = sourcesUnder(root, lookTrees());
    QSet<QString> keptAndClean = keptLookSources();
    for (const GuardedSource& source : sources)
    {
        if (keptLookSources().contains(source.file))
        {
            if (look.match(source.code).hasMatch())
            {
                keptAndClean.remove(source.file);
            }
            continue;
        }
        QRegularExpressionMatchIterator matches = look.globalMatch(source.code);
        while (matches.hasNext())
        {
            const int line = lineAt(source.code, matches.next().capturedStart());
            findings.append(
                Finding{source.file, line, source.source.split(QLatin1Char('\n')).value(line - 1).trimmed()});
        }
    }

    EXPECT_GT(sources.size(), 600) << "the guard read too few sources to have read its trees";
    EXPECT_TRUE(findings.isEmpty())
        << "a colour or a font size written as a literal in the interface; read it from an::ui::tokens() - "
           "its colours, its metrics and its type scale - where the part paints or sizes itself:\n"
        << described(findings).toStdString();
    EXPECT_TRUE(keptAndClean.isEmpty())
        << "named as keeping 1.1's look and holding no literal - take it off the list: "
        << QStringList(keptAndClean.cbegin(), keptAndClean.cend()).join(QStringLiteral(", ")).toStdString();
}

// In the shell core and the reusable components no constructor reads the design tokens: a colour, a size or a font
// taken there would be kept past a change of theme, preset, Night or density. A part reads them where it paints, in
// sizeHint(), or where it is polished and told of a change of style. The guard finds a call of tokens() - or of the
// dark or light set - in a constructor's initializers or body, a lambda made there included, in every constructor a
// source of the trees defines, in a class or out of one.
TEST(SourceGuards, TokensAreNotCachedInConstructors)
{
    const QString root = repositoryRoot();
    ASSERT_FALSE(root.isEmpty());

    const QRegularExpression className(
        QStringLiteral(R"(\b(?:class|struct)\s+(?:[A-Z][A-Z0-9_]*_API\s+)?([A-Za-z_]\w*)\s*(?:final\s*)?[:{])"));
    const QRegularExpression outOfClass(QStringLiteral(R"(\b([A-Za-z_]\w*)\s*::\s*\1\s*\()"));
    const QRegularExpression tokensCall(
        QStringLiteral(R"(\b(?:tokens|darkTokens|lightTokens|resolvedDarkTokens|resolvedLightTokens)\s*\(\s*\))"));

    QList<Finding> findings;
    int constructors = 0;
    const QList<GuardedSource> sources = sourcesUnder(root, lookTrees());
    QSet<QString> keptAndClean = keptConstructorSources();
    for (const GuardedSource& source : sources)
    {
        const bool kept = keptConstructorSources().contains(source.file);
        // Braces and parentheses inside a string are not code.
        const QString code = withoutComments(source.source, true);
        // Where each constructor's parameters open: Name::Name( anywhere, and Name( where a declaration may begin, for
        // every class the file declares.
        QList<qsizetype> openings;
        QRegularExpressionMatchIterator defined = outOfClass.globalMatch(code);
        while (defined.hasNext())
        {
            const QRegularExpressionMatch match = defined.next();
            openings.append(match.capturedEnd() - 1);
        }
        QRegularExpressionMatchIterator classes = className.globalMatch(code);
        while (classes.hasNext())
        {
            const QString name = classes.next().captured(1);
            const QRegularExpression inClass(QStringLiteral(R"((?<![\w:~.>])%1\s*\()").arg(name));
            QRegularExpressionMatchIterator named = inClass.globalMatch(code);
            while (named.hasNext())
            {
                const QRegularExpressionMatch match = named.next();
                if (beginsADeclaration(code, match.capturedStart()))
                {
                    openings.append(match.capturedEnd() - 1);
                }
            }
        }
        std::sort(openings.begin(), openings.end());
        openings.erase(std::unique(openings.begin(), openings.end()), openings.end());
        for (const qsizetype open : openings)
        {
            const std::optional<std::pair<qsizetype, qsizetype>> definition = constructorDefinition(code, open);
            if (!definition)
            {
                continue;
            }
            ++constructors;
            const QString inside = code.mid(definition->first, definition->second - definition->first);
            QRegularExpressionMatchIterator calls = tokensCall.globalMatch(inside);
            if (kept)
            {
                if (calls.hasNext())
                {
                    keptAndClean.remove(source.file);
                }
                continue;
            }
            while (calls.hasNext())
            {
                const int line = lineAt(code, definition->first + calls.next().capturedStart());
                findings.append(
                    Finding{source.file, line, source.source.split(QLatin1Char('\n')).value(line - 1).trimmed()});
            }
        }
    }

    EXPECT_GT(constructors, 600) << "the guard found too few constructors to have read its trees";
    EXPECT_TRUE(keptAndClean.isEmpty())
        << "named as reading the tokens in a constructor and reading none - take it off "
           "the list: "
        << QStringList(keptAndClean.cbegin(), keptAndClean.cend()).join(QStringLiteral(", ")).toStdString();
    EXPECT_TRUE(findings.isEmpty())
        << "the design tokens read in a constructor of the interface; read them in paintEvent(), in "
           "sizeHint(), or where the widget is polished or told of a change of style (QEvent::Polish, "
           "QEvent::StyleChange):\n"
        << described(findings).toStdString();
}

// An action on an image acts on the view the context names for it (`IViewRegistry::getActionSubjectView`,
// `process_utils::currentSubjectViewControl`), which is the active view unless a shell showing a task's page names the
// task's target. An action's enabled state follows that view, so a handler that read the active view instead acted on
// another image than the one shown whenever the two parted - an image a run made under the page, a view clicked in a
// window of its own. The active view is read only by the units named here, each for what it is: a source that reads it
// anywhere else either means the subject or belongs on this list with its reason.
TEST(SourceGuards, OnlyTheNamedUnitsReadTheActiveView)
{
    const QString root = repositoryRoot();
    ASSERT_FALSE(root.isEmpty());

    const QStringList allowed = {
        // The interface and the manager behind it.
        QStringLiteral("src/AfterNightControls/controls/IAppContext.h"),
        QStringLiteral("src/AfterNightControls/controls/ImageViewControlManager.h"),
        QStringLiteral("src/AfterNightControls/controls/ImageViewControlManager.cpp"),
        // The service that answers both views, and the context that shows the active view's state.
        QStringLiteral("src/AfterNightShellCore/views/ViewService.h"),
        QStringLiteral("src/AfterNightShellCore/views/ViewService.cpp"),
        QStringLiteral("src/AfterNightShellCore/core/ApplicationContext.cpp"),
        // What follows the active view as such: the readout, the layout operations, the views an extension is told
        // of, the astrometry panel, and the window's own selector, breadcrumb and focus.
        QStringLiteral("src/AfterNightShellCore/readout/ReadoutController.cpp"),
        QStringLiteral("src/AfterNightShellCore/views/DockLayoutOperations.cpp"),
        QStringLiteral("src/AfterNightShellCore/services/ExtensionService.cpp"),
        QStringLiteral("src/AfterNightControls/controls/ImageAstrometryInfoControl.cpp"),
        QStringLiteral("src/AfterNightShellObservatory/ObservatoryWindow.cpp"),
        // The mask actions, where no subject is stated to them.
        QStringLiteral("src/AfterNightControls/app/MaskOverlayCoordinator.cpp"),
        // The extension host's own context, which has one view.
        QStringLiteral("src/AfterNightExtensionHost/ExtensionAppContext.h"),
        QStringLiteral("src/AfterNightExtensionHost/ExtensionAppContext.cpp"),
    };

    const QRegularExpression activeView(
        QStringLiteral(R"(\bgetActiveImageViewControl\s*\(|\bcurrentActiveViewControl\s*\()"));
    QList<Finding> unexpected;
    QSet<QString> met;
    int read = 0;
    for (const Finding& finding : findingsInSources(root, activeView, false, &read))
    {
        if (allowed.contains(finding.file))
        {
            met.insert(finding.file);
        }
        else
        {
            unexpected.append(finding);
        }
    }
    EXPECT_GT(read, 1000) << "the guard read too few sources to have read the tree";
    EXPECT_TRUE(unexpected.isEmpty())
        << "the active view read where an action's handler means the view the actions act on; read "
           "IViewRegistry::getActionSubjectView() or process_utils::currentSubjectViewControl() instead:\n"
        << described(unexpected).toStdString();
    for (const QString& file : allowed)
    {
        EXPECT_TRUE(met.contains(file)) << "the guard allows a file that no longer reads the active view: "
                                        << file.toStdString();
    }
}
