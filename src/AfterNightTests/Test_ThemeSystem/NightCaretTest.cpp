// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The caret of a text field under Night. Qt draws a caret as the inverse of the pixels under it, which on Night's dark
/// red is a cyan no token reaches; under Night the style has Qt draw it in the field's text colour instead. A focused
/// line edit, spin box, plain text edit and text edit then hold no hue at any ratio the render cases paint at; their
/// caret stands where Qt's stands by day, blinks as it does, and is as bright as their text; and the engine a field
/// paints with can invert again once it has painted.
///
/// The suites' `minimal` platform draws every glyph as a box whose left edge stands at the glyph's origin, where a
/// caret before it stands, in the text's colour; so each caret here stands at the end of its text, past the last box.

#include "fixtures/ObservatoryLook.h"
#include "theme/AnDesignTokens.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QPaintEngine>
#include <QPainter>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QStyleHints>
#include <QTextCursor>
#include <QTextEdit>
#include <QThread>
#include <QWidget>
#include <QWindow>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

namespace
{

using an::ui::testing::kRenderRatios;
using an::ui::testing::observatoryLooks;
using an::ui::testing::ObservatoryStyleScope;
using an::ui::testing::RenderedPicture;

/// Makes a window the active one; under the suites' `minimal` platform a window of its own, shown and gone, delivers
/// the activation that platform queues.
bool activate(QWidget& window)
{
    if (QGuiApplication::platformName() == QLatin1String("minimal"))
    {
        QWindow delivers;
        delivers.create();
        window.activateWindow();
        delivers.setVisible(true);
        delivers.setVisible(false);
    }
    else
    {
        window.activateWindow();
    }
    QElapsedTimer timer;
    timer.start();
    while (!window.isActiveWindow() && timer.elapsed() < 2000)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
        QThread::msleep(2);
    }
    return window.isActiveWindow();
}

/// Runs the event loop until `done` holds or the bound has passed; answers whether it held.
bool processEventsUntil(const std::function<bool()>& done, const int bound)
{
    QElapsedTimer timer;
    timer.start();
    while (!done() && timer.elapsed() < bound)
    {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(2);
    }
    return done();
}

/// The platform's caret flash time set for a scope, and put back when it goes. A field reads it as it takes the focus.
class FlashTimeScope final
{
public:
    explicit FlashTimeScope(const int milliseconds) : m_previous(QGuiApplication::styleHints()->cursorFlashTime())
    {
        QGuiApplication::styleHints()->setCursorFlashTime(milliseconds);
    }

    ~FlashTimeScope()
    {
        QGuiApplication::styleHints()->setCursorFlashTime(m_previous);
    }

    FlashTimeScope(const FlashTimeScope&) = delete;
    FlashTimeScope& operator=(const FlashTimeScope&) = delete;
    FlashTimeScope(FlashTimeScope&&) = delete;
    FlashTimeScope& operator=(FlashTimeScope&&) = delete;

private:
    int m_previous;
};

/// Where one picture of a field differs from another in a vertical bar: a caret one shows and the other does not. Its
/// first and last device columns, and its first and last rows.
struct CaretSpan
{
    int left = 0;
    int right = 0;
    int top = 0;
    int bottom = 0;

    /// Twice the bar's centre, in device pixels: a whole number however many columns it covers.
    [[nodiscard]] int doubleCentre() const
    {
        return left + right;
    }
};

std::string describe(const std::vector<CaretSpan>& spans)
{
    std::string text;
    for (const CaretSpan& span : spans)
    {
        text += "[x " + std::to_string(span.left) + ".." + std::to_string(span.right) + ", y " +
                std::to_string(span.top) + ".." + std::to_string(span.bottom) + "] ";
    }
    return text.empty() ? std::string("none") : text;
}

/// The vertical bars in which two pictures differ: in each device column the rows that differ, when there are at
/// least `run` of them one after another, and the columns side by side whose rows overlap taken as one bar - Qt lays a
/// caret that stands between two device pixels over both.
std::vector<CaretSpan> caretSpans(const QImage& one, const QImage& other, const int run)
{
    std::vector<CaretSpan> columns;
    const QImage a = one.convertToFormat(QImage::Format_ARGB32);
    const QImage b = other.convertToFormat(QImage::Format_ARGB32);
    if (a.size() != b.size())
    {
        return columns;
    }
    for (int x = 0; x < a.width(); ++x)
    {
        int start = -1;
        for (int y = 0; y <= a.height(); ++y)
        {
            const bool differs = y < a.height() && a.pixel(x, y) != b.pixel(x, y);
            if (differs && start < 0)
            {
                start = y;
            }
            else if (!differs && start >= 0)
            {
                if (y - start >= run)
                {
                    columns.push_back(CaretSpan{x, x, start, y - 1});
                }
                start = -1;
            }
        }
    }
    std::vector<CaretSpan> bars;
    for (const CaretSpan& column : columns)
    {
        if (!bars.empty() && bars.back().right + 1 == column.left && column.top <= bars.back().bottom &&
            column.bottom >= bars.back().top)
        {
            CaretSpan& bar = bars.back();
            bar.right = column.right;
            bar.top = (std::min)(bar.top, column.top);
            bar.bottom = (std::max)(bar.bottom, column.bottom);
            continue;
        }
        bars.push_back(column);
    }
    return bars;
}

/// The pixels of a picture that hold any green or blue, which Night never shows.
int colouredPixels(const QImage& picture)
{
    const QImage pixels = picture.convertToFormat(QImage::Format_ARGB32);
    int found = 0;
    for (int y = 0; y < pixels.height(); ++y)
    {
        for (int x = 0; x < pixels.width(); ++x)
        {
            const QRgb pixel = pixels.pixel(x, y);
            found += (qGreen(pixel) != 0 || qBlue(pixel) != 0) ? 1 : 0;
        }
    }
    return found;
}

/// A text field, and how it is given each of its two texts with its caret at the text's end.
struct Field
{
    std::string name;
    QWidget* widget = nullptr;
    std::function<void(int)> show;
};

/// What a field shows as its caret blinks: the bars where its two pictures differ, and the picture with the caret.
struct Blink
{
    std::vector<CaretSpan> spans;
    QImage shown;
};

/// A row of text fields in an active window, and the proxy style in the dark look.
class NightCaret : public ::testing::Test
{
protected:
    void SetUp() override
    {
        auto* const row = new QHBoxLayout(&m_window);
        m_neutral = new QLabel(QStringLiteral("Neutral"), &m_window);
        m_neutral->setFocusPolicy(Qt::StrongFocus);
        row->addWidget(m_neutral);

        const std::array<QString, 2u> texts{QStringLiteral("M31"), QStringLiteral("M31 M33 M42")};
        auto* const line = new QLineEdit(&m_window);
        line->setMinimumWidth(220);
        m_fields.push_back(Field{"line edit", line, [line, texts](const int which) {
                                     line->setText(texts.at(static_cast<std::size_t>(which)));
                                     line->end(false);
                                 }});

        auto* const spin = new QSpinBox(&m_window);
        spin->setRange(0, 9999999);
        spin->setPrefix(QStringLiteral("M "));
        spin->setMinimumWidth(160);
        QLineEdit* const spinLine = spin->findChild<QLineEdit*>();
        m_fields.push_back(Field{"spin box", spin, [spin, spinLine](const int which) {
                                     spin->setValue(which == 0 ? 42 : 4242424);
                                     spinLine->end(false);
                                 }});

        auto* const plain = new QPlainTextEdit(&m_window);
        plain->setFixedSize(220, 70);
        m_fields.push_back(Field{"plain text edit", plain, [plain, texts](const int which) {
                                     plain->setPlainText(texts.at(static_cast<std::size_t>(which)));
                                     plain->moveCursor(QTextCursor::End);
                                 }});

        auto* const rich = new QTextEdit(&m_window);
        rich->setFixedSize(220, 70);
        m_fields.push_back(Field{"text edit", rich, [rich, texts](const int which) {
                                     rich->setPlainText(texts.at(static_cast<std::size_t>(which)));
                                     rich->moveCursor(QTextCursor::End);
                                 }});

        // A long text in a narrow field, scrolled to its end.
        auto* const scrolled = new QLineEdit(&m_window);
        scrolled->setFixedWidth(120);
        m_fields.push_back(Field{"scrolled line edit", scrolled, [scrolled](const int which) {
                                     scrolled->setText(which == 0 ? QStringLiteral("NGC 7000 NGC 6960 NGC 6992")
                                                                  : QStringLiteral("IC 1396 IC 5070 IC 5146 IC 434"));
                                     scrolled->end(false);
                                 }});

        for (const Field& field : m_fields)
        {
            row->addWidget(field.widget);
        }
        m_window.resize(1200, 90);
        m_window.show();
        m_active = activate(m_window);
    }

    /// Gives a field the focus anew, so that it reads the flash time in force.
    void focusAnew(QWidget& widget)
    {
        m_neutral->setFocus(Qt::OtherFocusReason);
        QCoreApplication::processEvents();
        widget.setFocus(Qt::OtherFocusReason);
        QCoreApplication::processEvents();
    }

    static QImage pictureOf(const Field& field, const qreal ratio)
    {
        return RenderedPicture::ofWidget(*field.widget, ratio, an::ui::tokens().layers.surface1).image();
    }

    /// The bars where a field's pictures differ as its caret blinks, and the picture that shows the caret: the one
    /// whose bars are the brighter, Night's caret being brighter than what lies under it.
    static Blink blinkOf(const Field& field, const qreal ratio)
    {
        const int run = static_cast<int>(std::floor(0.6 * QFontMetrics(field.widget->font()).height() * ratio));
        Blink blink;
        const QImage first = pictureOf(field, ratio).convertToFormat(QImage::Format_ARGB32);
        QImage second;
        (void)processEventsUntil(
            [&]() {
                second = pictureOf(field, ratio).convertToFormat(QImage::Format_ARGB32);
                blink.spans = caretSpans(first, second, run);
                return !blink.spans.empty();
            },
            3000);
        const auto brightness = [&blink](const QImage& picture) {
            long long sum = 0;
            for (const CaretSpan& span : blink.spans)
            {
                for (int y = span.top; y <= span.bottom; ++y)
                {
                    for (int x = span.left; x <= span.right; ++x)
                    {
                        sum += qRed(picture.pixel(x, y));
                    }
                }
            }
            return sum;
        };
        blink.shown = brightness(first) >= brightness(second) ? first : second;
        return blink;
    }

    QWidget m_window;
    QLabel* m_neutral = nullptr;
    std::vector<Field> m_fields;
    bool m_active = false;
};

// Focused under Night, a field's picture holds no green or blue at any ratio while its caret is shown: a caret that
// never blinks is shown in every picture.
TEST_F(NightCaret, AFocusedFieldShowsNoHue)
{
    if (!m_active)
    {
        GTEST_SKIP() << "the platform gives the window no activation, so no field of it has the focus";
    }
    const FlashTimeScope steady(0);
    ObservatoryStyleScope scope(observatoryLooks()[0]);
    scope.setNight(true);
    for (const Field& field : m_fields)
    {
        SCOPED_TRACE(field.name);
        focusAnew(*field.widget);
        ASSERT_TRUE(field.widget->hasFocus());
        for (const int which : {0, 1})
        {
            field.show(which);
            QCoreApplication::processEvents();
            for (const qreal ratio : kRenderRatios)
            {
                EXPECT_EQ(colouredPixels(pictureOf(field, ratio)), 0)
                    << "the focused field shows a hue at " << ratio << " with its text " << which;
            }
        }
    }
}

// Under Night the caret stands in the device columns and rows Qt's stands in by day and blinks as it does, at every
// ratio, scrolled or not; and by day Qt's is as it always was.
TEST_F(NightCaret, StandsWhereQtsStandsByDayAndBlinks)
{
    if (!m_active)
    {
        GTEST_SKIP() << "the platform gives the window no activation, so no field of it has the focus";
    }
    const FlashTimeScope blinking(160);
    ObservatoryStyleScope scope(observatoryLooks()[0]);
    for (const Field& field : m_fields)
    {
        SCOPED_TRACE(field.name);
        focusAnew(*field.widget);
        ASSERT_TRUE(field.widget->hasFocus());
        for (const int which : {0, 1})
        {
            SCOPED_TRACE(which);
            field.show(which);
            QCoreApplication::processEvents();
            for (const qreal ratio : kRenderRatios)
            {
                SCOPED_TRACE(ratio);
                scope.setNight(true);
                QCoreApplication::processEvents();
                const Blink night = blinkOf(field, ratio);
                scope.setNight(false);
                QCoreApplication::processEvents();
                const Blink day = blinkOf(field, ratio);
                ASSERT_EQ(day.spans.size(), 1u) << "by day " << describe(day.spans);
                ASSERT_EQ(night.spans.size(), 1u) << "under Night " << describe(night.spans);
                // Within a device pixel of Qt's by day: Qt inverts every pixel a caret between two pixels touches,
                // and fills them in the text's colour as much as the caret covers them.
                EXPECT_NEAR(night.spans[0].doubleCentre(), day.spans[0].doubleCentre(), 2)
                    << "by day " << describe(day.spans) << "; under Night " << describe(night.spans);
                const int rows = static_cast<int>(std::ceil(ratio)) + 1;
                EXPECT_NEAR(night.spans[0].top, day.spans[0].top, rows)
                    << describe(day.spans) << " / " << describe(night.spans);
                EXPECT_NEAR(night.spans[0].bottom, day.spans[0].bottom, rows)
                    << describe(day.spans) << " / " << describe(night.spans);
            }
        }
    }
}

// Under Night the caret is as bright as the field's text, at a ratio of one device pixel a pixel: its brightest pixel
// at least halfway from what lies under it to the text's colour, which a caret between two pixels covers at least half
// of one of them with.
TEST_F(NightCaret, IsAsBrightAsTheText)
{
    if (!m_active)
    {
        GTEST_SKIP() << "the platform gives the window no activation, so no field of it has the focus";
    }
    const FlashTimeScope blinking(160);
    ObservatoryStyleScope scope(observatoryLooks()[0]);
    scope.setNight(true);
    for (const Field& field : m_fields)
    {
        SCOPED_TRACE(field.name);
        focusAnew(*field.widget);
        field.show(1);
        QCoreApplication::processEvents();
        const Blink blink = blinkOf(field, 1.0);
        ASSERT_EQ(blink.spans.size(), 1u) << describe(blink.spans);
        const CaretSpan& span = blink.spans[0];
        const int middle = (span.top + span.bottom) / 2;
        int brightest = 0;
        for (int x = span.left; x <= span.right; ++x)
        {
            brightest = (std::max)(brightest, qRed(blink.shown.pixel(x, middle)));
        }
        const int text = field.widget->palette().color(QPalette::Text).red();
        const int under = qRed(blink.shown.pixel((std::max)(span.left - 2, 0), middle));
        EXPECT_GE(brightest, (text + under) / 2) << "text " << text << ", under the caret " << under;
    }
}

// Once a field has painted itself under Night, the engine it painted with can invert again: a caret drawn by
// anything else afterwards is as Qt draws it.
TEST_F(NightCaret, TheEngineCanInvertAgainAfterwards)
{
    if (!m_active)
    {
        GTEST_SKIP() << "the platform gives the window no activation, so no field of it has the focus";
    }
    const FlashTimeScope steady(0);
    ObservatoryStyleScope scope(observatoryLooks()[0]);
    scope.setNight(true);
    for (const Field& field : m_fields)
    {
        SCOPED_TRACE(field.name);
        focusAnew(*field.widget);
        QImage picture(field.widget->size(), QImage::Format_ARGB32_Premultiplied);
        picture.fill(Qt::black);
        QPainter painter(&picture);
        ASSERT_TRUE(painter.paintEngine()->hasFeature(QPaintEngine::RasterOpModes));
        field.widget->render(&painter, QPoint(), QRegion(), QWidget::DrawChildren);
        EXPECT_TRUE(painter.paintEngine()->hasFeature(QPaintEngine::RasterOpModes));
    }
}

} // namespace
