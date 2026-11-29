// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

// The Observatory look of the standard widgets: what the proxy style paints, one case per family of primitives, each
// run under dark, light and a tinted preset at both densities and painted at four device pixel ratios. Every expected
// colour is read from the tokens in force, so one case covers every look; a text's colour is read from what the
// painting asked for, never from glyph pixels.

#include "fixtures/ObservatoryLook.h"
#include "fixtures/PaintRecorder.h"
#include "theme/AnDesignTokens.h"
#include "theme/AnProxyStyle.h"
#include "theme/Elevation.h"

#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontMetrics>
#include <QFrame>
#include <QIcon>
#include <QImage>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollBar>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QPixmap>
#include <QStyleOption>
#include <QTabBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QToolBar>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>
#include <QWidget>
#include <QtTest/QTest>

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace
{

using an::ui::ColorTokens;
using an::ui::DesignTokens;
using an::ui::testing::colourName;
using an::ui::testing::kRenderRatios;
using an::ui::testing::layered;
using an::ui::testing::ObservatoryLook;
using an::ui::testing::observatoryLooks;
using an::ui::testing::ObservatoryStyleScope;
using an::ui::testing::PaintRecorder;
using an::ui::testing::RecordedText;
using an::ui::testing::RenderedPicture;
using an::ui::testing::sameColour;

/// A widget whose protected initStyleOption a case calls, to paint the widget's own option in a state of its choice.
template <typename WidgetT> class Probed : public WidgetT
{
public:
    using WidgetT::initStyleOption;
    using WidgetT::WidgetT;
};

/// The opacity a disabled control is painted at.
constexpr qreal kDisabled = 0.38;

/// The state layer's share over a surface when hovered and when pressed.
constexpr qreal kHover = 0.08;
constexpr qreal kPressed = 0.12;

/// Runs a check under every look, the style installed; widgets the check makes are made in the look they are painted
/// in.
void forEachLook(const std::function<void(ObservatoryStyleScope&, const DesignTokens&)>& check)
{
    ObservatoryStyleScope scope(observatoryLooks()[0]);
    for (const ObservatoryLook& look : observatoryLooks())
    {
        SCOPED_TRACE(look.name);
        scope.setLook(look);
        check(scope, an::ui::tokens());
    }
}

/// Expects a colour, saying where it was read and what was there.
void expectColour(const QColor& actual, const QColor& expected, const std::string& where, const int tolerance = 2)
{
    EXPECT_TRUE(sameColour(actual, expected, tolerance))
        << where << ": " << colourName(actual) << ", expected " << colourName(expected);
}

/// The background a case paints over: the panel surface a control usually sits on.
QColor panel(const DesignTokens& t)
{
    return t.layers.surface1;
}

/// What a painting drew as text, painting it again on a recorder.
std::vector<RecordedText> textsOf(const QSize size, const std::function<void(QPainter&)>& paint)
{
    PaintRecorder recorder(size);
    {
        QPainter painter(&recorder);
        paint(painter);
    }
    return recorder.texts();
}

/// The first run of recorded text holding a part, in any case, or a run with no text that fails the case.
RecordedText textHolding(const std::vector<RecordedText>& texts, const QString& part)
{
    for (const RecordedText& text : texts)
    {
        if (text.text.contains(part, Qt::CaseInsensitive))
        {
            return text;
        }
    }
    ADD_FAILURE() << "no text holding '" << part.toStdString() << "' was painted";
    return RecordedText{};
}

/// A font's size in logical pixels: the pixel size it states, or its point size at 96 dots per inch.
int logicalPixels(const QFont& font)
{
    return font.pixelSize() > 0 ? font.pixelSize() : qRound(font.pointSizeF() * 96.0 / 72.0);
}

/// Pumps the event loop until `holds` answers true or a second has passed.
bool eventually(const std::function<bool()>& holds)
{
    const QDeadlineTimer deadline(1000);
    while (!holds())
    {
        if (deadline.hasExpired())
        {
            return false;
        }
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return true;
}

/// The option a push button paints with, read from its public state: its text, its icon, its size.
QStyleOptionButton plainButtonOption(QPushButton& button)
{
    QStyleOptionButton option;
    option.initFrom(&button);
    option.text = button.text();
    option.icon = button.icon();
    option.iconSize = button.iconSize();
    return option;
}

/// A push button's option at a size, in a state the case adds.
QStyleOptionButton buttonOption(Probed<QPushButton>& button, const QStyle::State extra = {})
{
    QStyleOptionButton option;
    button.initStyleOption(&option);
    option.state |= extra;
    return option;
}

} // namespace

// A push button's five roles, each through the variant properties: primary is filled with the accent and written in the
// text on it, tonal with the accent's container and its text, outlined - the default - has the outline and no fill,
// quiet neither, destructive is filled with the error colour. Each is a control high with the controls' radius, its
// text semibold.
TEST(ProxyStyleObservatory, PushButtonRolesTakeTheirColoursFromTheTokens)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = panel(t);
        struct Role
        {
            const char* name;
            const char* property;
            const char* value;
            QColor fill;
            QColor edge;
            QColor text;
        };
        const QColor onError =
            an::ui::bestContrastTextColor(c.statusError, c.textOnAccent, c.textPrimary, c.bgPrimary, 4.5);
        const std::vector<Role> roles{
            {"primary", "anButtonVariant", "primary", c.accentPrimary, c.accentPrimary, c.textOnAccent},
            {"primary, by the dialog role", "anProcessButtonRole", "primary", c.accentPrimary, c.accentPrimary,
             c.textOnAccent},
            {"tonal", "anButtonVariant", "tonal", c.accentContainer, c.accentContainer, c.textOnAccentContainer},
            {"outlined", nullptr, nullptr, bg, an::ui::compositeOver(c.borderPrimary, bg), c.textPrimary},
            {"outlined, by the dialog role", "anProcessButtonRole", "secondary", bg,
             an::ui::compositeOver(c.borderPrimary, bg), c.textPrimary},
            {"quiet", "anButtonVariant", "quiet", bg, bg, c.textAccent},
            {"quiet, by the dialog role", "anProcessButtonRole", "neutral", bg, bg, c.textAccent},
            {"destructive", "anButtonVariant", "destructive", c.statusError, c.statusError, onError},
            {"destructive, by the dialog role", "anProcessButtonRole", "danger", c.statusError, c.statusError, onError},
        };
        for (const Role& role : roles)
        {
            SCOPED_TRACE(role.name);
            Probed<QPushButton> button(QStringLiteral("OK"));
            if (role.property != nullptr)
            {
                button.setProperty(role.property, QString::fromLatin1(role.value));
            }
            button.resize(120, button.sizeHint().height());
            EXPECT_EQ(button.height(), t.metrics.control);
            const QStyleOptionButton option = buttonOption(button);
            const int h = button.height();
            for (const qreal ratio : kRenderRatios)
            {
                const RenderedPicture picture(button.size(), ratio, bg, [&](QPainter& p) {
                    scope.style()->drawControl(QStyle::CE_PushButton, &option, &p, &button);
                });
                expectColour(picture.at(6, h / 2.0), role.fill, "fill at ratio " + std::to_string(ratio));
                expectColour(picture.at(0.2, h / 2.0), role.edge, "edge at ratio " + std::to_string(ratio));
                // The controls' radius: the corner is the background, a few pixels in the shape is the fill.
                expectColour(picture.at(1.0, 1.0), bg, "corner at ratio " + std::to_string(ratio));
                expectColour(picture.at(4.5, 4.5), role.fill, "inside the corner at ratio " + std::to_string(ratio));
            }
            const RecordedText label = textHolding(
                textsOf(button.size(),
                        [&](QPainter& p) { scope.style()->drawControl(QStyle::CE_PushButton, &option, &p, &button); }),
                QStringLiteral("OK"));
            expectColour(label.colour, role.text, "the text", 0);
            EXPECT_EQ(label.font.weight(), QFont::DemiBold);
        }
    });
}

// A push button's states: hovered and pressed lay the state colour over the fill at 8 and 12 %, a checked outlined
// button is tonal, a disabled button is painted whole at 38 % opacity, and a primary one hovers and presses in the
// accent's own tones.
TEST(ProxyStyleObservatory, PushButtonStatesLayerTheStateColour)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = panel(t);
        Probed<QPushButton> outlined(QStringLiteral("Reset"));
        outlined.resize(120, t.metrics.control);
        Probed<QPushButton> primary(QStringLiteral("Apply"));
        primary.setProperty("anButtonVariant", QStringLiteral("primary"));
        primary.resize(120, t.metrics.control);
        const auto fillOf = [&](Probed<QPushButton>& button, const QStyleOptionButton& option) {
            const RenderedPicture picture(button.size(), 1.0, bg, [&](QPainter& p) {
                scope.style()->drawControl(QStyle::CE_PushButton, &option, &p, &button);
            });
            return picture.at(6, button.height() / 2.0);
        };

        expectColour(fillOf(outlined, buttonOption(outlined, QStyle::State_MouseOver)),
                     layered(c.stateLayer, kHover, bg), "hovered");
        expectColour(fillOf(outlined, buttonOption(outlined, QStyle::State_Sunken)),
                     layered(c.stateLayer, kPressed, bg), "pressed");
        expectColour(fillOf(outlined, buttonOption(outlined, QStyle::State_On)), c.accentContainer, "checked");
        expectColour(fillOf(primary, buttonOption(primary, QStyle::State_MouseOver)), c.accentHover, "primary hovered");
        expectColour(fillOf(primary, buttonOption(primary, QStyle::State_Sunken)), c.accentPressed, "primary pressed");

        QStyleOptionButton disabled = buttonOption(primary);
        disabled.state &= ~QStyle::State_Enabled;
        expectColour(fillOf(primary, disabled), layered(c.accentPrimary, kDisabled, bg), "primary disabled");
        const RecordedText label = textHolding(
            textsOf(primary.size(),
                    [&](QPainter& p) { scope.style()->drawControl(QStyle::CE_PushButton, &disabled, &p, &primary); }),
            QStringLiteral("Apply"));
        EXPECT_NEAR(label.opacity, kDisabled, 0.01) << "a disabled button's text is painted at its opacity";
        expectColour(label.colour, c.textOnAccent, "a disabled button keeps its text colour", 0);
    });
}

// The focus ring - two pixels of the focus colour - is drawn only for focus that came from the keyboard: a button
// clicked into focus shows none, one tabbed to shows it. So are a check box's and a tab's.
TEST(ProxyStyleObservatory, FocusRingOnlyForKeyboardFocus)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = panel(t);
        Probed<QPushButton> button(QStringLiteral("Apply"));
        button.resize(120, t.metrics.control);
        for (const qreal ratio : kRenderRatios)
        {
            const auto paint = [&](const QStyle::State state) {
                const QStyleOptionButton option = buttonOption(button, state);
                return RenderedPicture(button.size(), ratio, bg, [&](QPainter& p) {
                    scope.style()->drawControl(QStyle::CE_PushButton, &option, &p, &button);
                });
            };
            const RenderedPicture clicked = paint(QStyle::State_HasFocus);
            expectColour(clicked.at(2.5, button.height() / 2.0), bg, "focus from a click");
            const RenderedPicture tabbed = paint(QStyle::State_HasFocus | QStyle::State_KeyboardFocusChange);
            expectColour(tabbed.at(0.2, button.height() / 2.0), c.borderFocus, "the ring's outer pixel");
            expectColour(tabbed.at(1.5, button.height() / 2.0), c.borderFocus, "the ring's inner pixel");
        }

        // A check box's and a tab's focus frame.
        Probed<QCheckBox> check(QStringLiteral("Linked"));
        check.resize(check.sizeHint());
        QStyleOptionFocusRect frame;
        frame.initFrom(&check);
        frame.rect = QRect(0, 0, 60, 20);
        frame.state |= QStyle::State_HasFocus;
        const RenderedPicture unframed(QSize(60, 20), 1.0, bg, [&](QPainter& p) {
            scope.style()->drawPrimitive(QStyle::PE_FrameFocusRect, &frame, &p, &check);
        });
        expectColour(unframed.at(0.2, 10), bg, "a check box's frame without keyboard focus");
        frame.state |= QStyle::State_KeyboardFocusChange;
        const RenderedPicture framed(QSize(60, 20), 1.0, bg, [&](QPainter& p) {
            scope.style()->drawPrimitive(QStyle::PE_FrameFocusRect, &frame, &p, &check);
        });
        expectColour(framed.at(0.2, 10), c.borderFocus, "a check box's frame with keyboard focus");
        expectColour(framed.at(30, 10), bg, "inside the frame");
    });
}

// A tool button is quiet until hovered: no fill at rest, the state colour hovered and pressed, the accent's container
// when checked, and its text in the container's text then.
TEST(ProxyStyleObservatory, ToolButtonIsQuietUntilHoveredAndTonalWhenChecked)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = panel(t);
        Probed<QToolButton> button;
        button.setText(QStringLiteral("Grid"));
        button.setToolButtonStyle(Qt::ToolButtonTextOnly);
        button.resize(80, t.metrics.control);
        const auto paint = [&](const QStyle::State state) {
            QStyleOptionToolButton option;
            button.initStyleOption(&option);
            option.state |= state;
            if (state & QStyle::State_Sunken)
            {
                // A button held down: its own part is the active one, as the button says when it is down.
                option.activeSubControls = QStyle::SC_ToolButton;
            }
            return RenderedPicture(button.size(), 1.0, bg, [&](QPainter& p) {
                scope.style()->drawComplexControl(QStyle::CC_ToolButton, &option, &p, &button);
            });
        };
        expectColour(paint(QStyle::State_Raised).at(4, 16), bg, "at rest");
        expectColour(paint(QStyle::State_Raised | QStyle::State_MouseOver).at(4, 16), layered(c.stateLayer, kHover, bg),
                     "hovered");
        expectColour(paint(QStyle::State_Sunken).at(4, 16), layered(c.stateLayer, kPressed, bg), "pressed");
        expectColour(paint(QStyle::State_On).at(4, 16), c.accentContainer, "checked");

        QStyleOptionToolButton checked;
        button.initStyleOption(&checked);
        checked.state |= QStyle::State_On;
        const RecordedText label =
            textHolding(textsOf(button.size(),
                                [&](QPainter& p) {
                                    scope.style()->drawComplexControl(QStyle::CC_ToolButton, &checked, &p, &button);
                                }),
                        QStringLiteral("Grid"));
        expectColour(label.colour, c.textOnAccentContainer, "a checked tool button's text", 0);
    });
}

// A field - a line edit, a combo box, a spin box - is the third surface with a one-pixel outline and the controls'
// radius; focused, a two-pixel border in the focus colour; disabled, painted at 38 % opacity.
TEST(ProxyStyleObservatory, FieldsAreTheThirdSurfaceWithAnOutline)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = panel(t);
        const QColor outline = an::ui::compositeOver(c.borderPrimary, c.bgInput);

        Probed<QLineEdit> edit;
        edit.resize(160, edit.sizeHint().height());
        EXPECT_EQ(edit.height(), t.metrics.control);
        Probed<QComboBox> combo;
        combo.addItem(QStringLiteral("Linear"));
        combo.resize(160, combo.sizeHint().height());
        EXPECT_EQ(combo.height(), t.metrics.control);
        Probed<QSpinBox> spin;
        spin.resize(160, spin.sizeHint().height());
        EXPECT_EQ(spin.height(), t.metrics.control);

        using Paint = std::function<void(QPainter&, QStyle::State)>;
        const std::vector<std::pair<const char*, Paint>> fields{
            {"line edit",
             [&](QPainter& p, const QStyle::State state) {
                 QStyleOptionFrame option;
                 edit.initStyleOption(&option);
                 option.state = (option.state & ~QStyle::State_Enabled) | state;
                 scope.style()->drawPrimitive(QStyle::PE_PanelLineEdit, &option, &p, &edit);
             }},
            {"combo box",
             [&](QPainter& p, const QStyle::State state) {
                 QStyleOptionComboBox option;
                 combo.initStyleOption(&option);
                 option.state = (option.state & ~QStyle::State_Enabled) | state;
                 scope.style()->drawComplexControl(QStyle::CC_ComboBox, &option, &p, &combo);
             }},
            {"spin box",
             [&](QPainter& p, const QStyle::State state) {
                 QStyleOptionSpinBox option;
                 spin.initStyleOption(&option);
                 option.state = (option.state & ~QStyle::State_Enabled) | state;
                 scope.style()->drawComplexControl(QStyle::CC_SpinBox, &option, &p, &spin);
             }},
        };
        const QSize size(160, t.metrics.control);
        for (const auto& [name, paint] : fields)
        {
            SCOPED_TRACE(name);
            for (const qreal ratio : kRenderRatios)
            {
                const RenderedPicture rest(size, ratio, bg, [&](QPainter& p) { paint(p, QStyle::State_Enabled); });
                expectColour(rest.at(4, size.height() / 2.0), c.bgInput, "fill");
                expectColour(rest.at(0.2, size.height() / 2.0), outline, "outline");
                expectColour(rest.at(2.5, size.height() / 2.0), c.bgInput, "inside the outline");
                expectColour(rest.at(1.0, 1.0), bg, "corner");
                const RenderedPicture focused(
                    size, ratio, bg, [&](QPainter& p) { paint(p, QStyle::State_Enabled | QStyle::State_HasFocus); });
                expectColour(focused.at(0.2, size.height() / 2.0), c.borderFocus, "focus, outer pixel");
                expectColour(focused.at(1.5, size.height() / 2.0), c.borderFocus, "focus, inner pixel");
            }
            const RenderedPicture disabled(size, 1.0, bg, [&](QPainter& p) { paint(p, QStyle::State_None); });
            expectColour(disabled.at(4, size.height() / 2.0), layered(c.bgInput, kDisabled, bg), "disabled");
        }
    });
}

// A combo box's arrow and a spin box's buttons have columns of their own inside the field, and the text field ends
// where they start; a hovered spin box button lays the state colour over its half.
TEST(ProxyStyleObservatory, ComboBoxAndSpinBoxArrowsHaveTheirColumns)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        Probed<QComboBox> combo;
        combo.addItem(QStringLiteral("Linear"));
        combo.resize(160, t.metrics.control);
        QStyleOptionComboBox comboOption;
        combo.initStyleOption(&comboOption);
        const QRect arrow =
            scope.style()->subControlRect(QStyle::CC_ComboBox, &comboOption, QStyle::SC_ComboBoxArrow, &combo);
        const QRect text =
            scope.style()->subControlRect(QStyle::CC_ComboBox, &comboOption, QStyle::SC_ComboBoxEditField, &combo);
        EXPECT_EQ(arrow.width(), 28);
        EXPECT_EQ(arrow.right(), combo.rect().right());
        EXPECT_EQ(text.right() + 1, arrow.left());
        EXPECT_EQ(text.left(), 11) << "the text starts past the border and the field's padding";

        Probed<QSpinBox> spin;
        spin.resize(160, t.metrics.control);
        QStyleOptionSpinBox spinOption;
        spin.initStyleOption(&spinOption);
        const QRect up = scope.style()->subControlRect(QStyle::CC_SpinBox, &spinOption, QStyle::SC_SpinBoxUp, &spin);
        const QRect down =
            scope.style()->subControlRect(QStyle::CC_SpinBox, &spinOption, QStyle::SC_SpinBoxDown, &spin);
        const QRect field =
            scope.style()->subControlRect(QStyle::CC_SpinBox, &spinOption, QStyle::SC_SpinBoxEditField, &spin);
        EXPECT_EQ(up.width(), 20);
        EXPECT_EQ(up.right(), spin.rect().right() - 1) << "inside the border";
        EXPECT_EQ(down.left(), up.left());
        EXPECT_EQ(up.bottom() + 1, down.top());
        EXPECT_LE(field.right(), up.left() - 1);

        spinOption.state |= QStyle::State_MouseOver;
        spinOption.activeSubControls = QStyle::SC_SpinBoxUp;
        const RenderedPicture hovered(spin.size(), 1.0, t.layers.surface1, [&](QPainter& p) {
            scope.style()->drawComplexControl(QStyle::CC_SpinBox, &spinOption, &p, &spin);
        });
        expectColour(hovered.at(up.left() + 3, up.top() + 3), layered(c.stateLayer, kHover, c.bgInput),
                     "the hovered button");
        expectColour(hovered.at(down.left() + 3, down.bottom() - 3), c.bgInput, "the other button");
    });
}

// A combo box is as wide as what it shows needs: at its size hint, sized to its contents, the text field between the
// field's padding and the arrow's column holds the widest item whole, with an icon before it or without, so no item it
// can show is cut - a short choice beside a label ("Recent", "Name", "Type") as much as a long one.
TEST(ProxyStyleObservatory, AComboBoxSizedToItsContentsShowsEveryItemWhole)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        for (const bool withIcon : {false, true})
        {
            SCOPED_TRACE(withIcon ? "with an icon" : "without an icon");
            Probed<QComboBox> combo;
            combo.setSizeAdjustPolicy(QComboBox::AdjustToContents);
            const QStringList items = {QStringLiteral("Recent"), QStringLiteral("Name"), QStringLiteral("Type"),
                                       QStringLiteral("A rather longer choice")};
            QPixmap glyph(16, 16);
            glyph.fill(t.colors.textPrimary);
            for (const QString& item : items)
            {
                if (withIcon)
                {
                    combo.addItem(QIcon(glyph), item);
                }
                else
                {
                    combo.addItem(item);
                }
            }
            combo.resize(combo.sizeHint());
            for (int index = 0; index < combo.count(); ++index)
            {
                combo.setCurrentIndex(index);
                QStyleOptionComboBox option;
                combo.initStyleOption(&option);
                const QRect field =
                    scope.style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, &combo);
                const int iconRoom = withIcon ? combo.iconSize().width() + t.spacing.xs + t.spacing.xs / 2 + 1 : 0;
                const int text =
                    static_cast<int>(std::ceil(QFontMetricsF(combo.font()).horizontalAdvance(items[index])));
                EXPECT_GE(field.width(), iconRoom + text)
                    << items[index].toStdString() << " is cut at " << combo.width() << " px";
            }
        }
    });
}

namespace
{

/// The first and the last column of a row of a list's picture where something is drawn on the row's background - its
/// check, its icon, its text - or -1 where nothing is. The background is read at the row's right end, in its padding.
std::pair<int, int> inkColumns(const QImage& picture, const QRect& row)
{
    const qreal ratio = picture.devicePixelRatio();
    const int left = static_cast<int>(row.left() * ratio);
    const int right = (std::min)(static_cast<int>((row.right() + 1) * ratio), picture.width()) - 1;
    const int top = static_cast<int>((row.top() + 6) * ratio);
    const int bottom = (std::min)(static_cast<int>((row.bottom() - 5) * ratio), picture.height() - 1);
    const QColor background = picture.pixelColor(right - 1, (top + bottom) / 2);
    int first = -1;
    int last = -1;
    for (int x = left; x <= right; ++x)
    {
        for (int y = top; y <= bottom; ++y)
        {
            const QColor here = picture.pixelColor(x, y);
            if (std::abs(here.red() - background.red()) + std::abs(here.green() - background.green()) +
                    std::abs(here.blue() - background.blue()) >
                90)
            {
                first = first < 0 ? x : first;
                last = x;
                break;
            }
        }
    }
    return {first < 0 ? -1 : static_cast<int>(first / ratio), last < 0 ? -1 : static_cast<int>(last / ratio)};
}

} // namespace

// A combo box's list, opened, is as wide as its rows need, and its rows lead with their text: each row is painted as a
// menu item - 8 px of padding, the check's column, 6 px, the text and the padding again. The check's column is only as
// wide as the 16 px check where no item has an icon, so the text starts 30 px in, and as wide as the icon and 4 px
// where the items have icons. The list shows that much of every row - which a row laid out wider than the list does not
// tell
// - so none is cut, with icons or without, and with a scroll bar when the list has more items than it shows; and the
// picture of the list puts the check, the icons and the text where the rows say.
TEST(ProxyStyleObservatory, AComboBoxsListShowsEveryItemWhole)
{
    forEachLook([](ObservatoryStyleScope&, const DesignTokens& t) {
        for (const int extra : {0, 14})
        {
            for (const bool withIcon : {false, true})
            {
                SCOPED_TRACE(std::string(withIcon ? "with icons" : "without icons") + (extra > 0 ? ", scrolling" : ""));
                QComboBox combo;
                combo.setSizeAdjustPolicy(QComboBox::AdjustToContents);
                QStringList items = {QStringLiteral("Recent"), QStringLiteral("Name"), QStringLiteral("Type"),
                                     QStringLiteral("Multiscale Linear Transform")};
                for (int more = 0; more < extra; ++more)
                {
                    items << QStringLiteral("Choice %1").arg(more);
                }
                QPixmap glyph(16, 16);
                glyph.fill(t.colors.textPrimary);
                for (const QString& item : items)
                {
                    if (withIcon)
                    {
                        combo.addItem(QIcon(glyph), item);
                    }
                    else
                    {
                        combo.addItem(item);
                    }
                }
                combo.setAttribute(Qt::WA_DontShowOnScreen);
                combo.resize(combo.sizeHint());
                combo.show();
                // The list's window too is kept off the screen, under a platform that maps windows.
                QAbstractItemView* const view = combo.view();
                view->window()->setAttribute(Qt::WA_DontShowOnScreen);
                combo.showPopup();
                ASSERT_TRUE(QTest::qWaitFor([view]() { return view->isVisible(); }, 2000));
                QCoreApplication::processEvents();
                const QFontMetricsF metrics(combo.font());
                // The row's decoration, which the list hands its delegate: its icon size, or the style's list icon.
                const int decoration = view->iconSize().isValid()
                                           ? view->iconSize().width()
                                           : combo.style()->pixelMetric(QStyle::PM_ListViewIconSize, nullptr, view);
                const int column = withIcon ? (std::max)(decoration + 4, 16) : 16;
                const int textLeft = 8 + column + 6;
                const QImage picture = view->viewport()->grab().toImage();
                for (int row = 0; row < combo.count(); ++row)
                {
                    // What the list shows of the row: the viewport cuts a row laid out wider than it.
                    const QRect place = view->visualRect(combo.model()->index(row, 0));
                    const int shown = (std::min)(place.right(), view->viewport()->rect().right()) - place.left() + 1;
                    const int needed =
                        textLeft + static_cast<int>(std::ceil(metrics.horizontalAdvance(items[row]))) + 8;
                    EXPECT_GE(shown, needed)
                        << items[row].toStdString() << " is cut in a list " << view->window()->width() << " px wide";
                    if (place.bottom() > view->viewport()->rect().bottom())
                    {
                        continue;
                    }
                    // Where the row is drawn: the current row's check, or an icon, in the column - a checked icon on
                    // a square 2 px wider at each side - and another row's text where the column and the gap end.
                    const auto [first, last] = inkColumns(picture, place);
                    ASSERT_GE(first, 0) << items[row].toStdString() << " draws nothing";
                    if (row == combo.currentIndex() || withIcon)
                    {
                        const int square = withIcon && row == combo.currentIndex() ? 2 : 0;
                        EXPECT_GE(first, place.left() + 8 - square) << items[row].toStdString();
                        EXPECT_LT(first, place.left() + 8 + column) << items[row].toStdString();
                    }
                    else
                    {
                        // A glyph whose ink starts left of its pen - DejaVu's "T" - marks the pixel before the text's
                        // place: the row is where it should be, and the font draws there.
                        const int bearing =
                            static_cast<int>(std::floor((std::min)(metrics.leftBearing(items[row].front()), 0.0)));
                        EXPECT_GE(first, place.left() + textLeft + bearing) << items[row].toStdString();
                        EXPECT_LE(first, place.left() + textLeft + 3)
                            << items[row].toStdString() << " starts " << first - place.left() << " px into its row";
                    }
                    EXPECT_LE(last, place.left() + shown - 8) << items[row].toStdString() << " runs into the padding";
                }
                combo.hidePopup();
            }
        }
    });
}

// A check box's indicator is sixteen pixels with a radius of four: unchecked, a two-pixel border in the secondary text;
// checked, filled with the accent. A radio button's is a circle of sixteen: checked, an accent ring and an accent dot.
TEST(ProxyStyleObservatory, CheckBoxAndRadioIndicators)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = panel(t);
        Probed<QCheckBox> check(QStringLiteral("Linked"));
        Probed<QRadioButton> radio(QStringLiteral("Mean"));
        const int extent = scope.style()->pixelMetric(QStyle::PM_IndicatorWidth, nullptr, &check);
        const QSize size(extent, extent);
        const auto indicator = [&](QWidget& widget, const QStyle::PrimitiveElement element, const QStyle::State state,
                                   const qreal ratio) {
            QStyleOptionButton option;
            option.initFrom(&widget);
            option.rect = QRect(QPoint(0, 0), size);
            option.state = (option.state & ~(QStyle::State_On | QStyle::State_Off)) | state;
            return RenderedPicture(size, ratio, bg,
                                   [&](QPainter& p) { scope.style()->drawPrimitive(element, &option, &p, &widget); });
        };
        const qreal mid = extent / 2.0;
        const qreal edge = mid - 8.0;
        for (const qreal ratio : kRenderRatios)
        {
            const RenderedPicture off = indicator(check, QStyle::PE_IndicatorCheckBox, QStyle::State_Off, ratio);
            expectColour(off.at(edge + 1.0, mid), c.textSecondary, "unchecked border");
            expectColour(off.at(mid, mid), bg, "unchecked inside");
            expectColour(off.at(edge + 0.2, edge + 0.2), bg, "corner");
            const RenderedPicture on = indicator(check, QStyle::PE_IndicatorCheckBox, QStyle::State_On, ratio);
            expectColour(on.at(mid, edge + 2.0), c.accentPrimary, "checked fill");
            expectColour(on.at(edge + 1.0, mid), c.accentPrimary, "checked edge");

            const RenderedPicture radioOff =
                indicator(radio, QStyle::PE_IndicatorRadioButton, QStyle::State_Off, ratio);
            expectColour(radioOff.at(edge + 1.0, mid), c.textSecondary, "radio border");
            expectColour(radioOff.at(mid, mid), bg, "radio inside");
            const RenderedPicture radioOn = indicator(radio, QStyle::PE_IndicatorRadioButton, QStyle::State_On, ratio);
            expectColour(radioOn.at(edge + 1.0, mid), c.accentPrimary, "radio ring");
            expectColour(radioOn.at(mid, mid), c.accentPrimary, "radio dot");
            expectColour(radioOn.at(mid, edge + 3.6), bg, "between the ring and the dot");
        }
        // The indicator is sixteen pixels across.
        const RenderedPicture measured = indicator(check, QStyle::PE_IndicatorCheckBox, QStyle::State_On, 1.0);
        int painted = 0;
        for (int x = 0; x < extent; ++x)
        {
            painted += sameColour(measured.at(x + 0.5, mid), bg) ? 0 : 1;
        }
        EXPECT_EQ(painted, 16);

        QStyleOptionButton disabled;
        disabled.initFrom(&check);
        disabled.rect = QRect(QPoint(0, 0), size);
        disabled.state = QStyle::State_On;
        const RenderedPicture dim(size, 1.0, bg, [&](QPainter& p) {
            scope.style()->drawPrimitive(QStyle::PE_IndicatorCheckBox, &disabled, &p, &check);
        });
        expectColour(dim.at(mid, edge + 2.0), layered(c.accentPrimary, kDisabled, bg), "disabled");
    });
}

// A slider is a four-pixel track in the accent's track colour, filled with the accent up to its knob, a fourteen-pixel
// accent circle; hovered, a soft accent halo lies around the knob; disabled, it is painted at 38 % opacity.
TEST(ProxyStyleObservatory, SliderTrackFillAndKnob)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = panel(t);
        Probed<QSlider> slider(Qt::Horizontal);
        slider.setRange(0, 100);
        slider.setValue(50);
        slider.resize(200, slider.sizeHint().height());
        QStyleOptionSlider option;
        slider.initStyleOption(&option);
        const QRect handle =
            scope.style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, &slider);
        const qreal cx = handle.center().x() + 0.5;
        const qreal cy = slider.height() / 2.0;
        for (const qreal ratio : kRenderRatios)
        {
            const RenderedPicture picture(slider.size(), ratio, bg, [&](QPainter& p) {
                scope.style()->drawComplexControl(QStyle::CC_Slider, &option, &p, &slider);
            });
            expectColour(picture.at(cx, cy), c.accentPrimary, "knob");
            expectColour(picture.at(cx - 5.5, cy), c.accentPrimary, "the knob's left edge");
            expectColour(picture.at(cx + 30, cy), c.accentTrack, "the track past the knob");
            expectColour(picture.at(cx - 30, cy), c.accentPrimary, "the track before the knob");
            expectColour(picture.at(cx + 30, cy - 4), bg, "above the track");
            expectColour(picture.at(cx, cy - 9), bg, "above the knob");
        }
        QStyleOptionSlider hovered = option;
        hovered.state |= QStyle::State_MouseOver;
        hovered.activeSubControls = QStyle::SC_SliderHandle;
        const RenderedPicture halo(slider.size(), 1.0, bg, [&](QPainter& p) {
            scope.style()->drawComplexControl(QStyle::CC_Slider, &hovered, &p, &slider);
        });
        expectColour(halo.at(cx, cy - 9), an::ui::compositeOver(c.accentSoft, bg), "the hovered knob's halo");

        QStyleOptionSlider disabled = option;
        disabled.state &= ~QStyle::State_Enabled;
        const RenderedPicture dim(slider.size(), 1.0, bg, [&](QPainter& p) {
            scope.style()->drawComplexControl(QStyle::CC_Slider, &disabled, &p, &slider);
        });
        expectColour(dim.at(cx, cy), layered(c.accentPrimary, kDisabled, bg), "disabled knob");
    });
}

// A progress bar is the accent's track, filled with the accent - or the status colour its tone names - for the share
// done. Without text it is four pixels thick; with text, the text is the primary text over the track and the text on
// the accent over the fill.
TEST(ProxyStyleObservatory, ProgressBarTrackAndChunk)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = panel(t);
        Probed<QProgressBar> bar;
        bar.setRange(0, 100);
        bar.setValue(40);
        bar.setTextVisible(false);
        bar.resize(200, 16);
        QStyleOptionProgressBar option;
        bar.initStyleOption(&option);
        for (const qreal ratio : kRenderRatios)
        {
            const RenderedPicture picture(bar.size(), ratio, bg, [&](QPainter& p) {
                scope.style()->drawControl(QStyle::CE_ProgressBar, &option, &p, &bar);
            });
            expectColour(picture.at(40, 8), c.accentPrimary, "done");
            expectColour(picture.at(150, 8), c.accentTrack, "to do");
            expectColour(picture.at(150, 4), bg, "above a bar without text");
        }

        bar.setProperty("anUsageTone", QStringLiteral("high"));
        QStyleOptionProgressBar toned;
        bar.initStyleOption(&toned);
        const RenderedPicture tonedPicture(bar.size(), 1.0, bg, [&](QPainter& p) {
            scope.style()->drawControl(QStyle::CE_ProgressBar, &toned, &p, &bar);
        });
        expectColour(tonedPicture.at(40, 8), c.statusError, "a bar toned high");
        bar.setProperty("anUsageTone", QVariant());

        bar.setTextVisible(true);
        bar.resize(200, 22);
        QStyleOptionProgressBar withText;
        bar.initStyleOption(&withText);
        const RenderedPicture textPicture(bar.size(), 1.0, bg, [&](QPainter& p) {
            scope.style()->drawControl(QStyle::CE_ProgressBar, &withText, &p, &bar);
        });
        expectColour(textPicture.at(150, 4), c.accentTrack, "a bar with text is its height");
        const std::vector<RecordedText> texts = textsOf(
            bar.size(), [&](QPainter& p) { scope.style()->drawControl(QStyle::CE_ProgressBar, &withText, &p, &bar); });
        bool overTrack = false;
        bool overFill = false;
        for (const RecordedText& text : texts)
        {
            overTrack = overTrack || (text.text.contains(QStringLiteral("40")) && text.colour == c.textPrimary);
            overFill = overFill || (text.text.contains(QStringLiteral("40")) && text.colour == c.textOnAccent);
        }
        EXPECT_TRUE(overTrack) << "the text over the track is the primary text";
        EXPECT_TRUE(overFill) << "the text over the fill is the text on the accent";
    });
}

// A tab is text: the selected one in the primary text with a three-pixel accent bar under it, ten pixels in from each
// side; the others in the secondary text with nothing under them, the state colour when hovered. Tabs are semibold, and
// the tab bar's base is a hairline.
TEST(ProxyStyleObservatory, TabsAreUnderlinedWhenSelected)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = panel(t);
        Probed<QTabBar> tabs;
        // Laid out at their own sizes: a hidden bar would spread them over its default width.
        tabs.setExpanding(false);
        tabs.addTab(QStringLiteral("Stars"));
        tabs.addTab(QStringLiteral("Background"));
        tabs.setCurrentIndex(0);
        tabs.resize(tabs.sizeHint());
        EXPECT_EQ(tabs.height(), t.metrics.strip);
        const QRect selected = tabs.tabRect(0);
        const QRect other = tabs.tabRect(1);
        for (const qreal ratio : kRenderRatios)
        {
            const RenderedPicture picture(tabs.size(), ratio, bg, [&](QPainter& p) {
                for (int i = 0; i < tabs.count(); ++i)
                {
                    QStyleOptionTab option;
                    tabs.initStyleOption(&option, i);
                    scope.style()->drawControl(QStyle::CE_TabBarTabShape, &option, &p, &tabs);
                }
            });
            const qreal barY = selected.bottom() + 1 - 1.5;
            expectColour(picture.at(selected.center().x(), barY), c.accentPrimary, "the selected tab's bar");
            expectColour(picture.at(selected.left() + 5, barY), bg, "the bar starts ten pixels in");
            expectColour(picture.at(selected.center().x(), selected.top() + 4), bg, "above the bar");
            expectColour(picture.at(other.center().x(), barY), bg, "an unselected tab has no bar");
        }
        QStyleOptionTab hovered;
        tabs.initStyleOption(&hovered, 1);
        hovered.state |= QStyle::State_MouseOver;
        const RenderedPicture hoverPicture(tabs.size(), 1.0, bg, [&](QPainter& p) {
            scope.style()->drawControl(QStyle::CE_TabBarTabShape, &hovered, &p, &tabs);
        });
        expectColour(hoverPicture.at(other.left() + 6, other.center().y()), layered(c.stateLayer, kHover, bg),
                     "a hovered tab");

        const std::vector<RecordedText> texts = textsOf(tabs.size(), [&](QPainter& p) {
            for (int i = 0; i < tabs.count(); ++i)
            {
                QStyleOptionTab option;
                tabs.initStyleOption(&option, i);
                scope.style()->drawControl(QStyle::CE_TabBarTabLabel, &option, &p, &tabs);
            }
        });
        const RecordedText stars = textHolding(texts, QStringLiteral("Stars"));
        const RecordedText background = textHolding(texts, QStringLiteral("Background"));
        expectColour(stars.colour, c.textPrimary, "the selected tab's text", 0);
        expectColour(background.colour, c.textSecondary, "an unselected tab's text", 0);
        EXPECT_EQ(stars.font.weight(), QFont::DemiBold);
        EXPECT_EQ(background.font.weight(), QFont::DemiBold);
        // Semibold text fits its tab: the tab was sized for it.
        EXPECT_GE(tabs.tabRect(1).width(),
                  QFontMetrics(background.font).horizontalAdvance(QStringLiteral("Background")));

        QStyleOptionTabBarBase base;
        base.initFrom(&tabs);
        base.rect = QRect(0, 0, 200, 2);
        base.shape = QTabBar::RoundedNorth;
        const RenderedPicture basePicture(QSize(200, 2), 1.0, bg, [&](QPainter& p) {
            scope.style()->drawPrimitive(QStyle::PE_FrameTabBarBase, &base, &p, &tabs);
        });
        expectColour(basePicture.at(100, 1.5), an::ui::compositeOver(c.borderSubtle, bg), "the base's hairline");
    });
}

// A tab's close button is sixteen pixels: a cross in the tertiary text at rest, in the primary text over the state
// colour when hovered, and the whole at 38 % opacity when disabled.
TEST(ProxyStyleObservatory, TabCloseButtonIsACrossOverTheStateColour)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = panel(t);
        EXPECT_EQ(scope.style()->pixelMetric(QStyle::PM_TabCloseIndicatorWidth), 16);
        EXPECT_EQ(scope.style()->pixelMetric(QStyle::PM_TabCloseIndicatorHeight), 16);
        QWidget host;
        const auto paintClose = [&](const QStyle::State state, const qreal ratio) {
            QStyleOption option;
            option.initFrom(&host);
            option.rect = QRect(0, 0, 16, 16);
            option.state = state;
            return RenderedPicture(QSize(16, 16), ratio, bg, [&](QPainter& p) {
                scope.style()->drawPrimitive(QStyle::PE_IndicatorTabClose, &option, &p, &host);
            });
        };
        for (const qreal ratio : kRenderRatios)
        {
            const RenderedPicture rest = paintClose(QStyle::State_Enabled, ratio);
            expectColour(rest.at(8.0, 8.0), c.textTertiary, "the cross", 40);
            expectColour(rest.at(1.5, 8.0), bg, "no ground at rest");
            const RenderedPicture hovered = paintClose(QStyle::State_Enabled | QStyle::State_MouseOver, ratio);
            expectColour(hovered.at(8.0, 8.0), c.textPrimary, "the cross under the pointer", 40);
            expectColour(hovered.at(1.5, 8.0), layered(c.stateLayer, kHover, bg), "the state colour");
        }
        const RenderedPicture enabled = paintClose(QStyle::State_Enabled, 1.0);
        const RenderedPicture disabled = paintClose(QStyle::State_None, 1.0);
        expectColour(disabled.at(8.0, 8.0), layered(enabled.at(8.0, 8.0), kDisabled, bg), "a disabled cross", 4);
    });
}

// A group box is a card - the second surface with the cards' radius and no border - and a flat one is a hairline over
// the window. Its title is semibold in the secondary text.
TEST(ProxyStyleObservatory, GroupBoxIsACardAndAFlatOneAHairline)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = t.layers.surface0;
        Probed<QGroupBox> group(QStringLiteral("Stars"));
        group.resize(240, 120);
        QStyleOptionGroupBox option;
        group.initStyleOption(&option);
        const QRect frame =
            scope.style()->subControlRect(QStyle::CC_GroupBox, &option, QStyle::SC_GroupBoxFrame, &group);
        for (const qreal ratio : kRenderRatios)
        {
            const RenderedPicture picture(group.size(), ratio, bg, [&](QPainter& p) {
                scope.style()->drawComplexControl(QStyle::CC_GroupBox, &option, &p, &group);
            });
            expectColour(picture.at(120, frame.center().y()), c.bgCard, "the card");
            expectColour(picture.at(0.2, frame.center().y()), c.bgCard, "a card has no border");
            expectColour(picture.at(frame.left() + 1.0, frame.top() + 1.0), bg, "the card's corner");
            expectColour(picture.at(frame.left() + 5.0, frame.top() + 5.0), c.bgCard, "inside the corner");
        }
        const RecordedText title = textHolding(
            textsOf(group.size(),
                    [&](QPainter& p) { scope.style()->drawComplexControl(QStyle::CC_GroupBox, &option, &p, &group); }),
            QStringLiteral("Stars"));
        expectColour(title.colour, c.textSecondary, "the title", 0);
        EXPECT_EQ(title.font.weight(), QFont::DemiBold);

        group.setFlat(true);
        QStyleOptionGroupBox flat;
        group.initStyleOption(&flat);
        const RenderedPicture flatPicture(group.size(), 1.0, bg, [&](QPainter& p) {
            scope.style()->drawComplexControl(QStyle::CC_GroupBox, &flat, &p, &group);
        });
        expectColour(flatPicture.at(120, frame.center().y()), bg, "a flat group has no fill");
        expectColour(flatPicture.at(120, frame.top() + 0.5), an::ui::compositeOver(c.borderSubtle, bg),
                     "a flat group's hairline");
    });
}

// A group a page made a section of - its title moved to the section's header, which a page marks the group with - keeps
// no room for a title: its card starts at its top and its contents under the card's padding. A group with its title
// keeps the room, and so does a checkable one, whose check box stands there.
TEST(ProxyStyleObservatory, AGroupTitledByItsSectionKeepsNoRoomForATitle)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const auto frameTop = [&scope](Probed<QGroupBox>& group) {
            QStyleOptionGroupBox option;
            group.initStyleOption(&option);
            return scope.style()->subControlRect(QStyle::CC_GroupBox, &option, QStyle::SC_GroupBoxFrame, &group).top();
        };
        Probed<QGroupBox> section(QStringLiteral("Stars"));
        section.resize(240, 120);
        section.setProperty("anPageSectionTitle", QStringLiteral("Stars"));
        section.setTitle(QString());
        EXPECT_EQ(frameTop(section), 0) << "the card starts under room for a title its section's header says";
        EXPECT_EQ(section.contentsMargins().top(), t.spacing.xs) << "the contents start under room for a title";

        Probed<QGroupBox> titled(QStringLiteral("Stars"));
        titled.resize(240, 120);
        EXPECT_GE(frameTop(titled), titled.fontMetrics().height()) << "a group's title keeps its room";

        Probed<QGroupBox> checkable;
        checkable.resize(240, 120);
        checkable.setProperty("anPageSectionTitle", QStringLiteral("Region"));
        checkable.setCheckable(true);
        EXPECT_GE(frameTop(checkable), checkable.fontMetrics().height()) << "a check box keeps the room it stands in";
    });
}

// A view's selected row is the accent at its soft share with a three-pixel accent bar at the row's start, a hovered row
// the state colour; the selected text stays the primary text. A header is the third surface with a hairline under it
// and its labels in small capitals of the secondary text. Grid lines are hairlines.
TEST(ProxyStyleObservatory, ItemViewRowsAndHeader)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = t.layers.surface1;
        QTableWidget table(3, 3);
        const QSize row(200, t.metrics.rowTable);
        const auto item = [&](const QStyle::State state, const QStyleOptionViewItem::ViewItemPosition position) {
            QStyleOptionViewItem option;
            option.initFrom(&table);
            option.rect = QRect(QPoint(0, 0), row);
            option.state = QStyle::State_Enabled | state;
            option.viewItemPosition = position;
            return option;
        };
        for (const qreal ratio : kRenderRatios)
        {
            const QStyleOptionViewItem first = item(QStyle::State_Selected, QStyleOptionViewItem::Beginning);
            const RenderedPicture picture(row, ratio, bg, [&](QPainter& p) {
                scope.style()->drawPrimitive(QStyle::PE_PanelItemViewItem, &first, &p, &table);
            });
            expectColour(picture.at(100, row.height() / 2.0), an::ui::compositeOver(c.accentSoft, bg), "selected");
            expectColour(picture.at(1.0, row.height() / 2.0), c.accentPrimary, "the selection's bar");
            expectColour(picture.at(4.5, row.height() / 2.0), an::ui::compositeOver(c.accentSoft, bg), "past the bar");
        }
        const QStyleOptionViewItem middle = item(QStyle::State_Selected, QStyleOptionViewItem::Middle);
        const RenderedPicture middlePicture(row, 1.0, bg, [&](QPainter& p) {
            scope.style()->drawPrimitive(QStyle::PE_PanelItemViewItem, &middle, &p, &table);
        });
        expectColour(middlePicture.at(1.0, row.height() / 2.0), an::ui::compositeOver(c.accentSoft, bg),
                     "a cell inside the row has no bar");
        const QStyleOptionViewItem hovered = item(QStyle::State_MouseOver, QStyleOptionViewItem::OnlyOne);
        const RenderedPicture hoverPicture(row, 1.0, bg, [&](QPainter& p) {
            scope.style()->drawPrimitive(QStyle::PE_PanelItemViewItem, &hovered, &p, &table);
        });
        expectColour(hoverPicture.at(100, row.height() / 2.0), layered(c.stateLayer, kHover, bg), "hovered");

        QStyleOptionViewItem selectedText = item(QStyle::State_Selected, QStyleOptionViewItem::OnlyOne);
        selectedText.text = QStringLiteral("M31");
        selectedText.features |= QStyleOptionViewItem::HasDisplay;
        const RecordedText cell =
            textHolding(textsOf(row,
                                [&](QPainter& p) {
                                    scope.style()->drawControl(QStyle::CE_ItemViewItem, &selectedText, &p, &table);
                                }),
                        QStringLiteral("M31"));
        expectColour(cell.colour, c.textPrimary, "selected text", 0);

        QHeaderView header(Qt::Horizontal);
        QStyleOptionHeader section;
        section.initFrom(&header);
        section.rect = QRect(0, 0, 160, t.metrics.rowTable);
        section.text = QStringLiteral("Frame");
        section.orientation = Qt::Horizontal;
        section.position = QStyleOptionHeader::Middle;
        const RenderedPicture headerPicture(section.rect.size(), 1.0, bg, [&](QPainter& p) {
            scope.style()->drawControl(QStyle::CE_HeaderSection, &section, &p, &header);
        });
        expectColour(headerPicture.at(80, 8), c.bgInput, "the header");
        expectColour(headerPicture.at(80, section.rect.height() - 0.5),
                     an::ui::compositeOver(c.borderSubtle, c.bgInput), "the header's hairline");
        const RecordedText label = textHolding(
            textsOf(section.rect.size(),
                    [&](QPainter& p) { scope.style()->drawControl(QStyle::CE_HeaderLabel, &section, &p, &header); }),
            QStringLiteral("Frame"));
        expectColour(label.colour, c.textSecondary, "the header's label", 0);
        EXPECT_EQ(label.font.capitalization(), QFont::AllUppercase);
        EXPECT_EQ(label.font.weight(), QFont::DemiBold);
        EXPECT_EQ(logicalPixels(label.font), t.metrics.fontCaption);

        EXPECT_EQ(static_cast<QRgb>(scope.style()->styleHint(QStyle::SH_Table_GridLineColor, nullptr, &table)),
                  c.borderSubtle.rgba());
    });
}

namespace
{

/// A header whose protected options a case reads, to paint a section as the header paints it.
class ProbedHeader final : public QHeaderView
{
public:
    using QHeaderView::QHeaderView;

    /// The option the header paints a section with.
    void sectionOption(QStyleOptionHeader* option, const int section) const
    {
        initStyleOption(option);
        initStyleOptionForIndex(option, section);
    }
};

/// What a header paints as the label of a section at a size, as the header draws it: its runs of text joined - a mark
/// drawn in a font of its own is a run of its own.
QString sectionLabel(const QStyle& style, ProbedHeader& header, const int section, const QSize size)
{
    QStyleOptionHeaderV2 option;
    header.sectionOption(&option, section);
    option.rect = QRect(QPoint(0, 0), size);
    QString label;
    for (const RecordedText& run :
         textsOf(size, [&](QPainter& p) { style.drawControl(QStyle::CE_Header, &option, &p, &header); }))
    {
        label += run.text;
    }
    return label;
}

} // namespace

// A header sized to its labels shows them whole: a column takes its label's size where it is sized to its contents,
// and a table's row numbers stand in a header as wide as their widest - a row's number with a mark beside it, as a
// list marks its reference frame, among them. Each label is painted in small capitals of the caption inside the
// section's padding, which the size holds.
TEST(ProxyStyleObservatory, AHeaderSizedToItsLabelsShowsThemWhole)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const QStringList columns = {QStringLiteral("ISO/Gain"), QStringLiteral("Exposure"), QStringLiteral("Tag"),
                                     QStringLiteral("Filter"), QStringLiteral("File / Group")};
        const QStringList rows = {QStringLiteral("1   ➡"), QStringLiteral("2"), QStringLiteral("10   ❗")};
        QTableWidget table(static_cast<int>(rows.size()), static_cast<int>(columns.size()));
        table.setHorizontalHeaderLabels(columns);
        table.setVerticalHeaderLabels(rows);

        ProbedHeader across(Qt::Horizontal);
        across.setModel(table.model());
        across.ensurePolished();
        for (int column = 0; column < columns.size(); ++column)
        {
            const QSize size(across.sectionSizeHint(column), t.metrics.rowTable);
            const QString painted = sectionLabel(*scope.style(), across, column, size);
            EXPECT_EQ(painted.toStdString(), columns[column].toStdString())
                << "a column " << size.width() << " px wide, its own size";
        }

        ProbedHeader down(Qt::Vertical);
        down.setModel(table.model());
        down.ensurePolished();
        const int width = down.sizeHint().width();
        for (int row = 0; row < rows.size(); ++row)
        {
            const QSize size(width, down.defaultSectionSize());
            const QString painted = sectionLabel(*scope.style(), down, row, size);
            EXPECT_EQ(painted.toStdString(), rows[row].toStdString())
                << "a header " << width << " px wide, its own size";
        }
    });
}

// A spin box at its size hint holds its longest value whole in its edit field - between the border, the field's
// padding and the buttons' column - as a combo box holds its widest item.
TEST(ProxyStyleObservatory, ASpinBoxAtItsSizeHintHoldsItsTextWhole)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens&) {
        Probed<QDoubleSpinBox> spin;
        spin.setRange(-1000000.0, 1000000.0);
        spin.setDecimals(3);
        spin.setValue(-999999.999);
        spin.resize(spin.sizeHint());
        QStyleOptionSpinBox option;
        spin.initStyleOption(&option);
        const QRect field =
            scope.style()->subControlRect(QStyle::CC_SpinBox, &option, QStyle::SC_SpinBoxEditField, &spin);
        const int text = spin.fontMetrics().horizontalAdvance(spin.textFromValue(spin.minimum()));
        EXPECT_GE(field.width(), text + 2) << "the field is " << field.width() << " px for " << text << " px of text";
    });
}

// A scroll bar shorter than a handle's least is its handle whole, and the handle never runs past its bar.
TEST(ProxyStyleObservatory, AScrollBarShorterThanAHandlesLeastIsItsHandleWhole)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        Probed<QScrollBar> bar(Qt::Vertical);
        bar.setRange(0, 1000);
        bar.setPageStep(10);
        bar.setValue(0);
        bar.resize(t.metrics.scrollBar, 12);
        QStyleOptionSlider option;
        bar.initStyleOption(&option);
        const QRect handle =
            scope.style()->subControlRect(QStyle::CC_ScrollBar, &option, QStyle::SC_ScrollBarSlider, &bar);
        EXPECT_LE(handle.height(), bar.height()) << "the handle runs past its bar";
        EXPECT_GE(handle.top(), 0);
    });
}

// A scroll bar has no arrows - its groove is its whole length - and its handle is the tertiary text at 40 %, 70 % when
// hovered, over nothing: the content shows under the groove.
TEST(ProxyStyleObservatory, ScrollBarHasNoArrowsAndATranslucentHandle)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = t.layers.surface1;
        Probed<QScrollBar> bar(Qt::Vertical);
        bar.setRange(0, 100);
        bar.setPageStep(20);
        bar.setValue(0);
        bar.resize(t.metrics.scrollBar, 200);
        QStyleOptionSlider option;
        bar.initStyleOption(&option);
        const auto rect = [&](const QStyle::SubControl part) {
            return scope.style()->subControlRect(QStyle::CC_ScrollBar, &option, part, &bar);
        };
        EXPECT_TRUE(rect(QStyle::SC_ScrollBarAddLine).isEmpty());
        EXPECT_TRUE(rect(QStyle::SC_ScrollBarSubLine).isEmpty());
        EXPECT_EQ(rect(QStyle::SC_ScrollBarGroove), bar.rect());
        const QRect handle = rect(QStyle::SC_ScrollBarSlider);
        EXPECT_EQ(handle.top(), 0);
        EXPECT_NEAR(handle.height(), 200 * 20 / 120, 1);
        EXPECT_EQ(rect(QStyle::SC_ScrollBarAddPage).top(), handle.bottom() + 1);
        for (const qreal ratio : kRenderRatios)
        {
            const RenderedPicture picture(bar.size(), ratio, bg, [&](QPainter& p) {
                scope.style()->drawComplexControl(QStyle::CC_ScrollBar, &option, &p, &bar);
            });
            expectColour(picture.at(t.metrics.scrollBar / 2.0, handle.center().y()), layered(c.textTertiary, 0.40, bg),
                         "the handle");
            expectColour(picture.at(t.metrics.scrollBar / 2.0, 150), bg, "the groove");
        }
        QStyleOptionSlider hovered = option;
        hovered.state |= QStyle::State_MouseOver;
        hovered.activeSubControls = QStyle::SC_ScrollBarSlider;
        const RenderedPicture hoverPicture(bar.size(), 1.0, bg, [&](QPainter& p) {
            scope.style()->drawComplexControl(QStyle::CC_ScrollBar, &hovered, &p, &bar);
        });
        expectColour(hoverPicture.at(t.metrics.scrollBar / 2.0, handle.center().y()), layered(c.textTertiary, 0.70, bg),
                     "the hovered handle");
    });
}

// A menu is a raised surface: the third surface with a hairline and the controls' radius, its window translucent with
// room for its shadow, its items inset from that surface, its surface where it was placed. The item under the pointer
// is the accent's container in its text; a shortcut is the tertiary text in the monospace; a separator is a hairline.
TEST(ProxyStyleObservatory, MenuIsARaisedSurface)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        Probed<QMenu> menu;
        QAction* const open = menu.addAction(QStringLiteral("Open"));
        open->setShortcut(QKeySequence(QStringLiteral("Ctrl+O")));
        menu.addSeparator();
        menu.addAction(QStringLiteral("Close"));
        menu.ensurePolished();
        const QMargins margins = an::ui::elevationWindowMargins();
        EXPECT_FALSE(margins.isNull());
        EXPECT_TRUE(menu.testAttribute(Qt::WA_TranslucentBackground));
        EXPECT_EQ(menu.contentsMargins(), margins);
        const int inset = scope.style()->pixelMetric(QStyle::PM_MenuPanelWidth, nullptr, &menu) +
                          scope.style()->pixelMetric(QStyle::PM_MenuHMargin, nullptr, &menu);
        menu.resize(menu.sizeHint());
        const QRect openRect = menu.actionGeometry(open);
        EXPECT_EQ(openRect.left(), margins.left() + inset);
        EXPECT_EQ(openRect.height(), t.metrics.rowDense);

        const QRect surface = menu.rect().marginsRemoved(margins);
        const RenderedPicture picture = RenderedPicture::ofWidget(menu, 1.0, Qt::transparent);
        expectColour(picture.at(surface.left() + 2.5, openRect.center().y()), c.bgInput, "the menu's surface");
        expectColour(picture.at(surface.left() + 0.2, surface.center().y()),
                     an::ui::compositeOver(c.borderSubtle, c.bgInput), "the menu's hairline");
        EXPECT_LT(picture.at(surface.left() + 0.5, surface.top() + 0.5).alpha(), 255) << "the surface is rounded";

        QStyleOptionMenuItem item;
        menu.initStyleOption(&item, open);
        item.rect = openRect;
        const QStyleOptionMenuItem rest = item;
        item.state |= QStyle::State_Selected;
        const RenderedPicture selected(menu.size(), 1.0, c.bgInput, [&](QPainter& p) {
            scope.style()->drawControl(QStyle::CE_MenuItem, &item, &p, &menu);
        });
        expectColour(selected.at(openRect.left() + 2, openRect.center().y()), c.accentContainer,
                     "the item under the pointer");
        const std::vector<RecordedText> selectedTexts = textsOf(
            menu.size(), [&](QPainter& p) { scope.style()->drawControl(QStyle::CE_MenuItem, &item, &p, &menu); });
        expectColour(textHolding(selectedTexts, QStringLiteral("Open")).colour, c.textOnAccentContainer,
                     "the item's text under the pointer", 0);
        const std::vector<RecordedText> restTexts = textsOf(
            menu.size(), [&](QPainter& p) { scope.style()->drawControl(QStyle::CE_MenuItem, &rest, &p, &menu); });
        expectColour(textHolding(restTexts, QStringLiteral("Open")).colour, c.textPrimary, "the item's text", 0);
        const RecordedText shortcut = textHolding(restTexts, QStringLiteral("Ctrl"));
        expectColour(shortcut.colour, c.textTertiary, "the shortcut", 0);
        EXPECT_EQ(shortcut.font.families().value(0), t.typography.monospace.families().value(0));

        // Placed at a point, the menu's surface - not its window - is there; a small menu, which the suite's screen
        // holds whole wherever it is placed.
        QMenu small;
        small.addAction(QStringLiteral("Go"));
        const QPoint at(20, 30);
        small.popup(at);
        ASSERT_TRUE(eventually([&small] { return small.isVisible(); }));
        EXPECT_EQ(small.geometry().topLeft() + QPoint(margins.left(), margins.top()), at);
        small.hide();
    });
}

// A menu bar is the first surface with a hairline under it; its item under the pointer lays the state colour.
TEST(ProxyStyleObservatory, MenuBarItemsLayerTheStateColour)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        QMenuBar bar;
        QMenu* const file = bar.addMenu(QStringLiteral("File"));
        bar.resize(300, bar.sizeHint().height());
        const QRect fileRect = bar.actionGeometry(file->menuAction());
        const RenderedPicture picture = RenderedPicture::ofWidget(bar, 1.0, t.layers.surface0);
        expectColour(picture.at(280, bar.height() / 2.0), t.materials.solidSurface, "the bar");
        expectColour(picture.at(280, bar.height() - 0.5),
                     an::ui::compositeOver(c.borderSubtle, t.materials.solidSurface), "the bar's hairline");

        QStyleOptionMenuItem item;
        item.initFrom(&bar);
        item.menuItemType = QStyleOptionMenuItem::Normal;
        item.text = QStringLiteral("File");
        item.rect = fileRect;
        item.state |= QStyle::State_Selected;
        const RenderedPicture hovered(bar.size(), 1.0, t.materials.solidSurface, [&](QPainter& p) {
            scope.style()->drawControl(QStyle::CE_MenuBarItem, &item, &p, &bar);
        });
        expectColour(hovered.at(fileRect.left() + 3, fileRect.center().y()),
                     layered(c.stateLayer, kHover, t.materials.solidSurface), "the item under the pointer");
    });
}

// A tooltip is a raised surface too: the fourth surface with a hairline and the small parts' radius, in the small text,
// its window translucent with room for its shadow. A tooltip is a label shown as a tooltip window, which is what the
// tooltip Qt shows is.
// A raised part that is a window of its own - a menu, a tooltip - is translucent so that its shadow can lie in its
// margin. Windows composes a window's alpha only when the window says it is frameless, which a popup and a tooltip do
// not say by their type, so the margin would show black; and the system's own shadow would lie under the part's. Both
// are frameless and cast no system shadow, still a popup and a tooltip.
TEST(ProxyStyleObservatory, RaisedWindowsAreFramelessAndCastNoSystemShadow)
{
    const auto raisedWindows = []() {
        auto menu = std::make_unique<QMenu>();
        menu->addAction(QStringLiteral("Open"));
        auto tip = std::make_unique<QLabel>(QStringLiteral("Background level"), nullptr, Qt::ToolTip);
        menu->ensurePolished();
        tip->ensurePolished();
        return std::pair{std::move(menu), std::move(tip)};
    };
    forEachLook([&raisedWindows](ObservatoryStyleScope&, const DesignTokens&) {
        const auto [menu, tip] = raisedWindows();
        for (QWidget* window : {static_cast<QWidget*>(menu.get()), static_cast<QWidget*>(tip.get())})
        {
            SCOPED_TRACE(window->metaObject()->className());
            EXPECT_TRUE(window->testAttribute(Qt::WA_TranslucentBackground));
            EXPECT_TRUE(window->windowFlags().testFlag(Qt::FramelessWindowHint));
            EXPECT_TRUE(window->windowFlags().testFlag(Qt::NoDropShadowWindowHint));
        }
        EXPECT_EQ(menu->windowType(), Qt::Popup);
        EXPECT_EQ(tip->windowType(), Qt::ToolTip);
    });
}

TEST(ProxyStyleObservatory, ToolTipIsTheFourthSurface)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        QLabel tip(QStringLiteral("Background level"), nullptr, Qt::ToolTip);
        tip.ensurePolished();
        tip.resize(tip.sizeHint());
        EXPECT_TRUE(tip.testAttribute(Qt::WA_TranslucentBackground));
        EXPECT_EQ(tip.contentsMargins(), an::ui::elevationWindowMargins());
        EXPECT_EQ(logicalPixels(tip.font()), t.metrics.fontSmall);
        expectColour(tip.palette().color(QPalette::ToolTipText), c.textPrimary, "the text", 0);
        const QRect surface = tip.rect().marginsRemoved(an::ui::elevationWindowMargins());
        ASSERT_FALSE(surface.isEmpty());
        QStyleOptionFrame option;
        option.initFrom(&tip);
        option.rect = tip.rect();
        for (const qreal ratio : kRenderRatios)
        {
            const RenderedPicture picture(tip.size(), ratio, Qt::transparent, [&](QPainter& p) {
                scope.style()->drawPrimitive(QStyle::PE_PanelTipLabel, &option, &p, &tip);
            });
            expectColour(picture.at(surface.left() + 3, surface.top() + 3), t.layers.surface4, "the tooltip's surface");
            EXPECT_GT(picture.at(surface.center().x(), surface.bottom() + 6).alpha(), 0) << "the shadow under it";
        }
        // The hairline, where the surface's edge is a whole device pixel. A tooltip is short, so its shadow is densest
        // just under its edge, and the edge's anti-aliased coverage lets a trace of it through: a few levels.
        const RenderedPicture edge(tip.size(), 1.0, t.layers.surface0, [&](QPainter& p) {
            scope.style()->drawPrimitive(QStyle::PE_PanelTipLabel, &option, &p, &tip);
        });
        expectColour(edge.at(surface.left() + 0.5, surface.center().y()),
                     an::ui::compositeOver(c.borderSubtle, t.layers.surface4), "the tooltip's hairline", 6);
    });
}

// A splitter's handle is a hairline, the accent's line when hovered; a process splitter's wider handle holds a grip.
TEST(ProxyStyleObservatory, SplitterHandleIsAHairline)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = t.layers.surface0;
        QSplitter splitter(Qt::Horizontal);
        splitter.addWidget(new QWidget);
        splitter.addWidget(new QWidget);
        splitter.resize(200, 100);
        QWidget* const handle = splitter.handle(1);
        const auto paint = [&](const QSize size, const QStyle::State state) {
            QStyleOption option;
            option.initFrom(handle);
            option.rect = QRect(QPoint(0, 0), size);
            option.state = QStyle::State_Enabled | QStyle::State_Horizontal | state;
            return RenderedPicture(size, 1.0, bg, [&](QPainter& p) {
                scope.style()->drawControl(QStyle::CE_Splitter, &option, &p, handle);
            });
        };
        expectColour(paint(QSize(2, 100), {}).at(0.5, 50), an::ui::compositeOver(c.borderSubtle, bg), "at rest");
        expectColour(paint(QSize(2, 100), QStyle::State_MouseOver).at(0.5, 50), an::ui::compositeOver(c.accentLine, bg),
                     "hovered");

        splitter.setProperty("anSplitterVariant", QStringLiteral("process"));
        const RenderedPicture process = paint(QSize(8, 100), {});
        expectColour(process.at(4, 50), an::ui::compositeOver(c.borderPrimary, bg), "a process splitter's grip");
        expectColour(process.at(0.5, 50), bg, "beside the grip");
    });
}

// A dialog's buttons take the roles their kind gives them: Ok is primary, Cancel outlined, Reset quiet, Discard
// destructive.
TEST(ProxyStyleObservatory, DialogButtonBoxButtonsTakeTheirRoles)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = panel(t);
        QDialogButtonBox box(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Reset |
                             QDialogButtonBox::Discard);
        box.ensurePolished();
        const std::vector<std::pair<QDialogButtonBox::StandardButton, QColor>> expected{
            {QDialogButtonBox::Ok, c.accentPrimary},
            {QDialogButtonBox::Cancel, bg},
            {QDialogButtonBox::Reset, bg},
            {QDialogButtonBox::Discard, c.statusError},
        };
        for (const auto& [which, fill] : expected)
        {
            QPushButton* const button = box.button(which);
            ASSERT_NE(button, nullptr);
            SCOPED_TRACE(button->text().toStdString());
            button->resize(120, t.metrics.control);
            const QStyleOptionButton option = plainButtonOption(*button);
            const RenderedPicture picture(button->size(), 1.0, bg, [&](QPainter& p) {
                scope.style()->drawControl(QStyle::CE_PushButton, &option, &p, button);
            });
            expectColour(picture.at(6, button->height() / 2.0), fill, "fill");
        }
        QPushButton* const reset = box.button(QDialogButtonBox::Reset);
        const QStyleOptionButton resetOption = plainButtonOption(*reset);
        const RenderedPicture resetPicture(reset->size(), 1.0, bg, [&](QPainter& p) {
            scope.style()->drawControl(QStyle::CE_PushButton, &resetOption, &p, reset);
        });
        expectColour(resetPicture.at(0.2, reset->height() / 2.0), bg, "a quiet button has no outline");
    });
}

// A dialog's buttons stand with the one that accepts at the right: Reset at the left, then, after the room between
// them, Apply, Cancel and Ok; of No and Yes, Yes at the right, in a box of buttons and in a message box.
TEST(ProxyStyleObservatory, ADialogsButtonsPutTheOneThatAcceptsAtTheRight)
{
    const auto leftOf = [](const QAbstractButton* button) {
        return button != nullptr ? button->mapTo(button->window(), QPoint(0, 0)).x() : -1;
    };
    forEachLook([&leftOf](ObservatoryStyleScope& scope, const DesignTokens&) {
        EXPECT_EQ(scope.style()->styleHint(QStyle::SH_DialogButtonLayout),
                  static_cast<int>(QDialogButtonBox::GnomeLayout));

        QDialogButtonBox box(QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply |
                             QDialogButtonBox::Reset);
        box.setAttribute(Qt::WA_DontShowOnScreen, true);
        box.resize(720, box.sizeHint().height());
        box.show();
        QCoreApplication::processEvents();
        const int reset = leftOf(box.button(QDialogButtonBox::Reset));
        const int apply = leftOf(box.button(QDialogButtonBox::Apply));
        const int cancel = leftOf(box.button(QDialogButtonBox::Cancel));
        const int ok = leftOf(box.button(QDialogButtonBox::Ok));
        EXPECT_LT(reset, apply);
        EXPECT_LT(apply, cancel);
        EXPECT_LT(cancel, ok) << "Ok does not stand at the right of Cancel";
        EXPECT_GT(apply - reset, box.button(QDialogButtonBox::Reset)->width() * 2)
            << "Reset does not stand apart at the left";

        QMessageBox question(QMessageBox::Question, QStringLiteral("Close"), QStringLiteral("Close the image?"),
                             QMessageBox::Yes | QMessageBox::No);
        question.setAttribute(Qt::WA_DontShowOnScreen, true);
        question.show();
        QCoreApplication::processEvents();
        EXPECT_LT(leftOf(question.button(QMessageBox::No)), leftOf(question.button(QMessageBox::Yes)))
            << "Yes does not stand at the right of No";
        question.hide();
    });
}

// Where Apply is the one button of a box that accepts - a window that applies and stays open, beside its Close - it
// stands at the right as Ok would: Reset at the left, then Close, then Apply.
TEST(ProxyStyleObservatory, ApplyStandsAtTheRightWhereNothingElseAccepts)
{
    forEachLook([](ObservatoryStyleScope&, const DesignTokens&) {
        QWidget window;
        window.setAttribute(Qt::WA_DontShowOnScreen, true);
        auto* const layout = new QVBoxLayout(&window);
        auto* const box =
            new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Close | QDialogButtonBox::Reset, &window);
        layout->addWidget(box);
        window.resize(720, 120);
        window.show();
        QCoreApplication::processEvents();
        const auto leftOf = [box](const QDialogButtonBox::StandardButton which) {
            return box->button(which)->mapTo(box, QPoint(0, 0)).x();
        };
        EXPECT_LT(leftOf(QDialogButtonBox::Reset), leftOf(QDialogButtonBox::Close));
        EXPECT_LT(leftOf(QDialogButtonBox::Close), leftOf(QDialogButtonBox::Apply))
            << "Apply does not stand at the right of Close";
        ASSERT_NE(box->button(QDialogButtonBox::Apply), nullptr);
        EXPECT_EQ(box->button(QDialogButtonBox::Apply)->property("anProcessButtonRole").toString(),
                  QStringLiteral("primary"));
    });
}

// A window that stays a window - a dialog - lies on the first surface, so that its cards, on the second, stand off it;
// what it holds takes the surface from it. A window that is no dialog keeps the application's.
TEST(ProxyStyleObservatory, ADialogLiesOnTheFirstSurface)
{
    forEachLook([](ObservatoryStyleScope&, const DesignTokens& t) {
        QDialog dialog;
        dialog.setAttribute(Qt::WA_DontShowOnScreen, true);
        auto* const layout = new QVBoxLayout(&dialog);
        auto* const label = new QLabel(QStringLiteral("What the window holds"), &dialog);
        layout->addWidget(label);
        dialog.show();
        QCoreApplication::processEvents();
        EXPECT_EQ(dialog.palette().color(QPalette::Window), t.layers.surface1);
        EXPECT_EQ(label->palette().color(QPalette::Window), t.layers.surface1);
        EXPECT_NE(t.layers.surface1, t.colors.bgCard) << "a card would not stand off the window";

        QWidget plain;
        plain.setAttribute(Qt::WA_DontShowOnScreen, true);
        plain.show();
        QCoreApplication::processEvents();
        EXPECT_EQ(plain.palette().color(QPalette::Window), QApplication::palette().color(QPalette::Window));
    });
}

// The process windows' card is the second surface with the cards' radius and no border; their banner is the status
// colour's soft share with a three-pixel bar of the colour at its start.
TEST(ProxyStyleObservatory, ProcessCardAndBanner)
{
    forEachLook([](ObservatoryStyleScope& scope, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bg = t.layers.surface0;
        QFrame card;
        card.setObjectName(QStringLiteral("anProcessShellCard"));
        card.setFrameShape(QFrame::StyledPanel);
        card.resize(200, 100);
        QStyleOptionFrame option;
        option.initFrom(&card);
        option.rect = card.rect();
        option.frameShape = QFrame::StyledPanel;
        for (const qreal ratio : kRenderRatios)
        {
            const RenderedPicture picture(card.size(), ratio, bg, [&](QPainter& p) {
                scope.style()->drawPrimitive(QStyle::PE_Frame, &option, &p, &card);
            });
            expectColour(picture.at(100, 50), c.bgCard, "the card");
            expectColour(picture.at(0.2, 50), c.bgCard, "no border");
            expectColour(picture.at(1.0, 1.0), bg, "the card's corner");
        }

        QFrame banner;
        banner.setObjectName(QStringLiteral("anProcessShellBanner"));
        banner.setProperty("anProcessMessageTone", QStringLiteral("warning"));
        banner.resize(200, 40);
        QStyleOptionFrame bannerOption;
        bannerOption.initFrom(&banner);
        bannerOption.rect = banner.rect();
        const RenderedPicture bannerPicture(banner.size(), 1.0, bg, [&](QPainter& p) {
            scope.style()->drawPrimitive(QStyle::PE_Frame, &bannerOption, &p, &banner);
        });
        expectColour(bannerPicture.at(100, 20), layered(c.statusWarning, 0.16, bg), "the banner");
        expectColour(bannerPicture.at(1.5, 20), c.statusWarning, "the banner's bar");
    });
}

// The window's bars are flat: a tool bar and a status bar are the first surface, the one with a hairline under it, the
// other over it.
TEST(ProxyStyleObservatory, ChromeBarsAreFlat)
{
    forEachLook([](ObservatoryStyleScope&, const DesignTokens& t) {
        const ColorTokens& c = t.colors;
        const QColor bar = t.materials.solidSurface;
        QMainWindow window;
        QToolBar* const tools = window.addToolBar(QStringLiteral("Tools"));
        tools->addAction(QStringLiteral("Zoom"));
        window.statusBar()->showMessage(QStringLiteral("Ready"));
        window.resize(400, 300);
        window.show();
        ASSERT_TRUE(eventually([&] { return tools->isVisible() && window.statusBar()->isVisible(); }));
        const RenderedPicture toolPicture = RenderedPicture::ofWidget(*tools, 1.0, t.layers.surface0);
        expectColour(toolPicture.at(tools->width() - 10, tools->height() / 2.0), bar, "the tool bar");
        expectColour(toolPicture.at(tools->width() - 10, tools->height() - 0.5),
                     an::ui::compositeOver(c.borderSubtle, bar), "the tool bar's hairline");
        QStatusBar* const status = window.statusBar();
        const RenderedPicture statusPicture = RenderedPicture::ofWidget(*status, 1.0, t.layers.surface0);
        expectColour(statusPicture.at(status->width() - 30, status->height() / 2.0), bar, "the status bar");
        expectColour(statusPicture.at(status->width() - 30, 0.5), an::ui::compositeOver(c.borderSubtle, bar),
                     "the status bar's hairline");
    });
}
