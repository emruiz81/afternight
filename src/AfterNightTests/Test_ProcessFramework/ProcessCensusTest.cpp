// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The shape of every process window, which a presentation of a process other than its own window is built on: each
/// registered descriptor is launched as the application launches it, on a colour view with a grey one open beside it,
/// and what its window is made of is compared with the record beside this suite - the framework class it derives
/// from, whether it is laid out as the controls and the preview beside each other and what holds the two, whether its
/// preview checkbox puts the preview view in the preview's pane, its button box, the selectors that list the open
/// images and the channels, its menus, whether its window is of a fixed size or changes its window flags, what the
/// person marks on a view for it, and every key sequence its own actions and shortcuts carry, each with its context.
///
/// No size is read: the suite's platform measures text with the fonts of the host it runs on, so a pane's width is
/// not the same number on two hosts. Every window opens under settings of its own that hold nothing, so no case that
/// ran before decides what a window restores.

#include "Test_ProcessFramework/FrameworkCaseSupport.h"
#include "Test_ProcessFramework/ProcessWindowCaseSupport.h"

#include "fixtures/BaselineRecord.h"

#include "app/ProcessRegistry.h"
#include "components/AnCollapsibleSection.h"
#include "controls/ImageCropController.h"
#include "controls/ImagePointSelectionController.h"
#include "controls/ImageProcessControl.h"
#include "controls/ImageRTPreviewControl.h"
#include "controls/ImageSampleSelectionController.h"
#include "controls/ImageStarSelectionController.h"
#include "controls/ImageViewControl.h"
#include "controls/ProcessExecution.h"
#include "controls/TopLevelProcessBaseControl.h"

#include <QAbstractButton>
#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QAction>
#include <QBoxLayout>
#include <QButtonGroup>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QKeySequence>
#include <QLayout>
#include <QLayoutItem>
#include <QLineEdit>
#include <QList>
#include <QMenu>
#include <QMenuBar>
#include <QObject>
#include <QPointer>
#include <QRadioButton>
#include <QScrollBar>
#include <QSet>
#include <QShortcut>
#include <QSpinBox>
#include <QSplitter>
#include <QString>
#include <QStringList>
#include <QTabWidget>
#include <QWidget>

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{

using an::tests::processes::Channels;
using an::tests::processes::pumpQuietly;
using an::tests::processes::pumpUntil;
using an::tests::processes::framework::ContextView;
using an::tests::processes::framework::floatView;
using an::tests::processes::framework::ScopedAppContext;
using an::tests::processes::framework::suiteContext;
using an::tests::processes::framework::WindowSettingsContext;
using an::tests::processes::shared::closeOpenedProcessWindows;
using an::tests::processes::shared::OpenedProcessWindow;
using an::tests::processes::shared::openedProcessWindows;
using an::ui::process_registry::ProcessDescriptor;
using an::ui::process_registry::ProcessLaunchMode;

/// The record, from the repository's root.
constexpr const char* kProcessShapesPath = "src/AfterNightTests/Test_ProcessFramework/data/ProcessShapes.txt";

/// The record's one section.
constexpr const char* kShapesSection = "shapes";

/// The name of the colour view every window is opened on, which a selector of the open images lists.
constexpr const char* kTargetName = "census target";

/// The name of the grey view open beside it, which a selector that takes only a grey image lists.
constexpr const char* kGreyName = "census grey";

/// The widget a process window's own layout is moved into when the window is first shown.
constexpr const char* kShellContentName = "anProcessShellContent";

/// The comment the record opens with.
[[nodiscard]] QStringList processShapesPreamble()
{
    return {
        QStringLiteral("The shape of the window every registered process opens, in the registry's order, extensions"),
        QStringLiteral("left out:"),
        QStringLiteral("  id | window class | framework class | layout | preview | button box | image selectors |"),
        QStringLiteral("  channel selector | menus | window | marks | key sequences"),
        QString(),
        QStringLiteral("framework class   the nearest of TopLevelProcessBaseControl, ImageProcessControl and"),
        QStringLiteral("                  ImageRTPreviewControl the window derives from."),
        QStringLiteral("layout            of a window with a preview: `splitter: controls, preview` when the"),
        QStringLiteral("                  splitter named mainSplitter has two panes, the first holding the window's"),
        QStringLiteral("                  inputs and the second none; `row: controls, preview` when the window has"),
        QStringLiteral("                  no such splitter and its layout is a row whose first item holds the"),
        QStringLiteral("                  inputs and whose last holds none. The controls are a widget in a splitter"),
        QStringLiteral("                  and a layout in a row."),
        QStringLiteral("preview           `checkbox, preview pane` when a checkbox named for the preview, checked,"),
        QStringLiteral("                  puts the preview view inside the splitter's second pane or the row's last"),
        QStringLiteral("                  item; `opens on` is added when the window opens with it checked."),
        QStringLiteral("button box        the standard buttons of the window's button boxes, by name; `custom` for"),
        QStringLiteral("                  each button that is not a standard one."),
        QStringLiteral("image selectors   how many combo boxes list the open images: the colour view the window"),
        QStringLiteral("                  is opened on or the grey view open beside it."),
        QStringLiteral("channel selector  `yes` when a combo box lists the channels a process runs on."),
        QStringLiteral("menus             the titles of the window's own menu bar."),
        QStringLiteral("window            `resizable` or `fixed size`, then each window hint the window adds to or"),
        QStringLiteral("                  takes from a process window's."),
        QStringLiteral("marks             what the person marks on a view for the process: an area, samples,"),
        QStringLiteral("                  stars, points. A window with a preview marks them on its preview view"),
        QStringLiteral("                  while it shows one, and the preview area every such window has is not"),
        QStringLiteral("                  listed; any other window marks them on the view it runs on."),
        QStringLiteral("key sequences     every key sequence of the window's own actions and shortcuts, with its"),
        QStringLiteral("                  context and the action's text; `the keys of Undo` for the sequences the"),
        QStringLiteral("                  platform binds to a standard key. Keys a window reads in a key press are"),
        QStringLiteral("                  not listed: Escape closes every process window."),
        QString(),
        QStringLiteral("A descriptor that opens no process window says so. No size is recorded: a pane's width"),
        QStringLiteral("follows the fonts of the host."),
        QString(),
        QStringLiteral("ProcessCensus.EveryProcessStatesItsShape in Test_ProcessFramework compares every window with"),
        QStringLiteral("this record. An entry is edited by the change that means to move it - a process given a"),
        QStringLiteral("preview, a new shortcut, a retired process; the record is not written again whole. A field"),
        QStringLiteral("is `-` when empty; `\\|` is a bar inside a text."),
    };
}

/// A text without the ampersand that marks its mnemonic and without what follows a tab.
[[nodiscard]] QString plainText(QString text)
{
    const qsizetype tab = text.indexOf(QLatin1Char('\t'));
    if (tab >= 0)
    {
        text.truncate(tab);
    }
    QString plain;
    plain.reserve(text.size());
    for (qsizetype index = 0; index < text.size(); ++index)
    {
        if (text[index] == QLatin1Char('&') && index + 1 < text.size())
        {
            ++index;
        }
        plain += text[index];
    }
    return plain.trimmed();
}

/// Whether a widget is one a person sets a value with or acts through; a scroll bar is not.
[[nodiscard]] bool isInput(const QWidget& widget)
{
    if (qobject_cast<const QScrollBar*>(&widget) != nullptr)
    {
        return false;
    }
    return qobject_cast<const QAbstractButton*>(&widget) != nullptr ||
           qobject_cast<const QAbstractSpinBox*>(&widget) != nullptr ||
           qobject_cast<const QAbstractSlider*>(&widget) != nullptr ||
           qobject_cast<const QComboBox*>(&widget) != nullptr || qobject_cast<const QLineEdit*>(&widget) != nullptr;
}

/// Whether a widget is an image view or inside one: a view brings a toolbar of its own, which is no part of the
/// window that shows the view.
[[nodiscard]] bool isPartOfAView(const QWidget& widget)
{
    for (const QWidget* at = &widget; at != nullptr; at = at->parentWidget())
    {
        if (dynamic_cast<const ImageViewControl*>(at) != nullptr)
        {
            return true;
        }
    }
    return false;
}

/// Whether a pane holds an input of the window's own, itself included.
[[nodiscard]] bool holdsInput(const QWidget& pane)
{
    if (isInput(pane) && !isPartOfAView(pane))
    {
        return true;
    }
    for (const QWidget* child : pane.findChildren<QWidget*>())
    {
        if (isInput(*child) && !isPartOfAView(*child))
        {
            return true;
        }
    }
    return false;
}

/// The nearest framework class a process window derives from.
[[nodiscard]] QString frameworkClassOf(const TopLevelProcessBaseControl& window)
{
    if (dynamic_cast<const ImageRTPreviewControl*>(&window) != nullptr)
    {
        return QStringLiteral("ImageRTPreviewControl");
    }
    if (dynamic_cast<const ImageProcessControl*>(&window) != nullptr)
    {
        return QStringLiteral("ImageProcessControl");
    }
    return QStringLiteral("TopLevelProcessBaseControl");
}

/// Whether a layout item - a widget, or a layout and what it lays out - satisfies a predicate anywhere inside it.
template <typename Predicate> [[nodiscard]] bool anywhereIn(QLayoutItem* item, const Predicate& predicate)
{
    if (item == nullptr)
    {
        return false;
    }
    if (const QWidget* widget = item->widget())
    {
        return predicate(*widget);
    }
    if (QLayout* layout = item->layout())
    {
        for (int index = 0; index < layout->count(); ++index)
        {
            if (anywhereIn(layout->itemAt(index), predicate))
            {
                return true;
            }
        }
    }
    return false;
}

/// The two sides of a window laid out as its controls and its preview beside each other: the panes of its main
/// splitter, or the first and last items of the row its layout is.
struct Sides
{
    /// `splitter`, `row`, or empty for a window that is laid out as neither.
    QString kind;

    /// How many panes the splitter has, or items the row.
    int count = 0;

    /// Whether the controls' side holds an input, and whether the preview's does.
    bool controlsHoldInputs = false;
    bool previewHoldsInputs = false;

    /// The preview's side: a pane of the splitter, or an item of the row.
    QWidget* previewPane = nullptr;
    QLayoutItem* previewItem = nullptr;
};

/// The sides of a window with a preview; of no kind for any other window. The main splitter is the one the process
/// framework looks for by its name; a window without it is read as the row its own layout is, which the window's
/// shell moves into a content widget when the window is first shown.
[[nodiscard]] Sides sidesOf(const TopLevelProcessBaseControl& window)
{
    Sides sides;
    if (dynamic_cast<const ImageRTPreviewControl*>(&window) == nullptr)
    {
        return sides;
    }
    if (const auto* splitter = window.findChild<QSplitter*>(QStringLiteral("mainSplitter")))
    {
        sides.kind = QStringLiteral("splitter");
        sides.count = splitter->count();
        if (sides.count == 2)
        {
            sides.controlsHoldInputs = holdsInput(*splitter->widget(0));
            sides.previewHoldsInputs = holdsInput(*splitter->widget(1));
            sides.previewPane = splitter->widget(1);
        }
        return sides;
    }
    const QWidget* const content = window.findChild<QWidget*>(QString::fromLatin1(kShellContentName));
    const auto* const row = qobject_cast<QHBoxLayout*>(content != nullptr ? content->layout() : window.layout());
    if (row == nullptr || row->count() < 2)
    {
        return sides;
    }
    sides.kind = QStringLiteral("row");
    sides.count = row->count();
    sides.controlsHoldInputs = anywhereIn(row->itemAt(0), holdsInput);
    sides.previewItem = row->itemAt(row->count() - 1);
    sides.previewHoldsInputs = anywhereIn(sides.previewItem, holdsInput);
    return sides;
}

/// How a window with a preview is laid out.
[[nodiscard]] QString layoutShape(const Sides& sides)
{
    if (sides.kind.isEmpty())
    {
        return {};
    }
    QString what;
    if (sides.count != 2)
    {
        what = QStringLiteral("%1 parts").arg(sides.count);
    }
    else if (sides.controlsHoldInputs && !sides.previewHoldsInputs)
    {
        what = QStringLiteral("controls, preview");
    }
    else if (sides.controlsHoldInputs)
    {
        what = QStringLiteral("inputs on both sides");
    }
    else
    {
        what = sides.previewHoldsInputs ? QStringLiteral("inputs on the second side") : QStringLiteral("no inputs");
    }
    return sides.kind + QStringLiteral(": ") + what;
}

/// The checkbox named for the preview, or null: the first of the window's own whose text says so. The preview view
/// has a checkbox for its preview area, which is the view's.
[[nodiscard]] QCheckBox* previewCheckboxOf(const QWidget& window)
{
    for (QCheckBox* checkbox : window.findChildren<QCheckBox*>())
    {
        if (!isPartOfAView(*checkbox) &&
            plainText(checkbox->text()).contains(QStringLiteral("preview"), Qt::CaseInsensitive))
        {
            return checkbox;
        }
    }
    return nullptr;
}

/// Whether a widget is another or inside it.
[[nodiscard]] bool isWithin(const QWidget* widget, const QWidget* ancestor)
{
    return widget != nullptr && ancestor != nullptr && (widget == ancestor || ancestor->isAncestorOf(widget));
}

/// What the window's preview is made of: its checkbox, checked for the reading, and where the preview view then is.
/// The checkbox is left checked; the window is closed after it is read.
[[nodiscard]] QString previewShape(TopLevelProcessBaseControl& window, const Sides& sides)
{
    QCheckBox* const checkbox = previewCheckboxOf(window);
    auto* const preview = dynamic_cast<ImageRTPreviewControl*>(&window);
    if (checkbox == nullptr)
    {
        return preview != nullptr && preview->previewView() != nullptr ? QStringLiteral("view without a checkbox")
                                                                       : QString();
    }
    QStringList parts{QStringLiteral("checkbox")};
    const bool opensChecked = checkbox->isChecked();
    if (!opensChecked && checkbox->isEnabled())
    {
        checkbox->click();
        pumpQuietly();
    }
    const ImageViewControl* const view = preview != nullptr ? preview->previewView() : nullptr;
    const auto holdsTheView = [view](const QWidget& widget) { return isWithin(view, &widget); };
    if (view == nullptr)
    {
        parts.append(QStringLiteral("no view"));
    }
    else if ((sides.previewPane != nullptr && isWithin(view, sides.previewPane)) ||
             anywhereIn(sides.previewItem, holdsTheView))
    {
        parts.append(QStringLiteral("preview pane"));
    }
    else
    {
        parts.append(QStringLiteral("view elsewhere"));
    }
    if (opensChecked)
    {
        parts.append(QStringLiteral("opens on"));
    }
    return parts.join(QStringLiteral(", "));
}

/// A standard button's name.
[[nodiscard]] QString standardButtonName(const QDialogButtonBox::StandardButton button)
{
    struct Named
    {
        QDialogButtonBox::StandardButton button;
        const char* name;
    };
    static constexpr std::array<Named, 18> kNames{{
        {QDialogButtonBox::Ok, "Ok"},
        {QDialogButtonBox::Open, "Open"},
        {QDialogButtonBox::Save, "Save"},
        {QDialogButtonBox::Cancel, "Cancel"},
        {QDialogButtonBox::Close, "Close"},
        {QDialogButtonBox::Discard, "Discard"},
        {QDialogButtonBox::Apply, "Apply"},
        {QDialogButtonBox::Reset, "Reset"},
        {QDialogButtonBox::RestoreDefaults, "RestoreDefaults"},
        {QDialogButtonBox::Help, "Help"},
        {QDialogButtonBox::SaveAll, "SaveAll"},
        {QDialogButtonBox::Yes, "Yes"},
        {QDialogButtonBox::YesToAll, "YesToAll"},
        {QDialogButtonBox::No, "No"},
        {QDialogButtonBox::NoToAll, "NoToAll"},
        {QDialogButtonBox::Abort, "Abort"},
        {QDialogButtonBox::Retry, "Retry"},
        {QDialogButtonBox::Ignore, "Ignore"},
    }};
    for (const Named& named : kNames)
    {
        if (named.button == button)
        {
            return QString::fromLatin1(named.name);
        }
    }
    return QStringLiteral("standard %1").arg(static_cast<int>(button));
}

/// The buttons of the window's button boxes: the standard ones by name, in name order - the order a box lays them
/// out in follows the platform - and `custom` for each other one.
[[nodiscard]] QString buttonBoxShape(const QWidget& window)
{
    QStringList standard;
    int custom = 0;
    for (const QDialogButtonBox* box : window.findChildren<QDialogButtonBox*>())
    {
        for (QAbstractButton* button : box->buttons())
        {
            const QDialogButtonBox::StandardButton which = box->standardButton(button);
            if (which == QDialogButtonBox::NoButton)
            {
                ++custom;
            }
            else
            {
                standard.append(standardButtonName(which));
            }
        }
    }
    standard.sort();
    for (int index = 0; index < custom; ++index)
    {
        standard.append(QStringLiteral("custom"));
    }
    return standard.join(QStringLiteral(", "));
}

/// How many of the window's combo boxes list the open images: the ones that offer, by its name, the colour view the
/// window was opened on or the grey view open beside it.
[[nodiscard]] int imageSelectorCount(const QWidget& window)
{
    int count = 0;
    for (const QComboBox* combo : window.findChildren<QComboBox*>())
    {
        if (combo->findText(QString::fromLatin1(kTargetName)) >= 0 ||
            combo->findText(QString::fromLatin1(kGreyName)) >= 0)
        {
            ++count;
        }
    }
    return count;
}

/// Whether a combo box lists the channels a process runs on: every choice of the framework's table, in its order,
/// and nothing else but the separators.
[[nodiscard]] bool listsProcessChannels(const QComboBox& combo)
{
    QStringList listed;
    for (int index = 0; index < combo.count(); ++index)
    {
        const QString text = combo.itemText(index);
        if (!text.isEmpty())
        {
            listed.append(text);
        }
    }
    QStringList choices;
    for (const an::ui::ProcessChannelChoice& choice : an::ui::processChannelChoices())
    {
        choices.append(QString::fromLatin1(choice.label));
    }
    return !listed.isEmpty() && listed == choices;
}

/// Whether the window has a selector of the channels a process runs on.
[[nodiscard]] bool hasChannelSelector(const QWidget& window)
{
    for (const QComboBox* combo : window.findChildren<QComboBox*>())
    {
        if (listsProcessChannels(*combo))
        {
            return true;
        }
    }
    return false;
}

/// The titles of the window's own menu bars' menus.
[[nodiscard]] QString menusShape(const QWidget& window)
{
    QStringList titles;
    for (const QMenuBar* bar : window.findChildren<QMenuBar*>())
    {
        for (const QAction* entry : bar->actions())
        {
            titles.append(plainText(entry->text()));
        }
    }
    return titles.join(QStringLiteral(", "));
}

/// Whether the window is of a fixed size, and each window hint it adds to or takes from the ones every process window
/// is made with.
[[nodiscard]] QString windowShape(const TopLevelProcessBaseControl& window)
{
    struct Hint
    {
        Qt::WindowType flag;
        const char* name;
    };
    static constexpr std::array<Hint, 9> kHints{{
        {Qt::WindowTitleHint, "title"},
        {Qt::WindowSystemMenuHint, "system menu"},
        {Qt::WindowCloseButtonHint, "close button"},
        {Qt::WindowMinimizeButtonHint, "minimize button"},
        {Qt::WindowMaximizeButtonHint, "maximize button"},
        {Qt::WindowStaysOnTopHint, "stays on top"},
        {Qt::FramelessWindowHint, "frameless"},
        {Qt::CustomizeWindowHint, "customized"},
        {Qt::WindowContextHelpButtonHint, "help button"},
    }};
    constexpr Qt::WindowFlags kProcessWindowHints = Qt::WindowTitleHint | Qt::WindowSystemMenuHint |
                                                    Qt::WindowCloseButtonHint | Qt::WindowMinimizeButtonHint |
                                                    Qt::WindowMaximizeButtonHint;

    const bool fixed = window.property("anFixedSizeWindow").toBool() ||
                       (window.minimumSize() == window.maximumSize() && !window.minimumSize().isEmpty());
    QStringList parts{fixed ? QStringLiteral("fixed size") : QStringLiteral("resizable")};
    if (window.windowType() != Qt::Window)
    {
        parts.append(QStringLiteral("window type %1").arg(static_cast<int>(window.windowType())));
    }
    const Qt::WindowFlags flags = window.windowFlags();
    for (const Hint& hint : kHints)
    {
        const bool has = flags.testFlag(hint.flag);
        const bool made = kProcessWindowHints.testFlag(hint.flag);
        if (has != made)
        {
            parts.append(QStringLiteral("%1 %2").arg(has ? QStringLiteral("with") : QStringLiteral("without"),
                                                     QString::fromLatin1(hint.name)));
        }
    }
    return parts.join(QStringLiteral(", "));
}

/// What the person marks on a view for the process. Every window with a preview is an area selector for its preview
/// area, so an area is listed only for a window without one, which marks it on the view it runs on.
[[nodiscard]] QString marksShape(TopLevelProcessBaseControl& window)
{
    QStringList marks;
    if (dynamic_cast<ImageRTPreviewControl*>(&window) == nullptr &&
        dynamic_cast<ImageAreaSelectorControl*>(&window) != nullptr)
    {
        marks.append(QStringLiteral("an area"));
    }
    if (dynamic_cast<ImageSampleSelectorControl*>(&window) != nullptr)
    {
        marks.append(QStringLiteral("samples"));
    }
    if (dynamic_cast<ImageStarSelectorControl*>(&window) != nullptr)
    {
        marks.append(QStringLiteral("stars"));
    }
    if (dynamic_cast<ImagePointSelectorControl*>(&window) != nullptr)
    {
        marks.append(QStringLiteral("points"));
    }
    return marks.join(QStringLiteral(", "));
}

/// A shortcut context's name.
[[nodiscard]] QString contextName(const Qt::ShortcutContext context)
{
    switch (context)
    {
    case Qt::WidgetShortcut:
        return QStringLiteral("widget");
    case Qt::WidgetWithChildrenShortcut:
        return QStringLiteral("widget with children");
    case Qt::WindowShortcut:
        return QStringLiteral("window");
    case Qt::ApplicationShortcut:
        return QStringLiteral("application");
    }
    return QStringLiteral("context %1").arg(static_cast<int>(context));
}

/// The standard key a list of key sequences is the bindings of, by its name, or empty. Only a list of more than one
/// sequence is looked up: the bindings of a standard key are the platform's, so they are recorded by the key's name,
/// and a single sequence is recorded as itself.
[[nodiscard]] QString standardKeyNameOf(const QList<QKeySequence>& keys)
{
    struct Named
    {
        QKeySequence::StandardKey key;
        const char* name;
    };
    static constexpr std::array<Named, 12> kStandardKeys{{
        {QKeySequence::Undo, "Undo"},
        {QKeySequence::Redo, "Redo"},
        {QKeySequence::Find, "Find"},
        {QKeySequence::Delete, "Delete"},
        {QKeySequence::Copy, "Copy"},
        {QKeySequence::Cut, "Cut"},
        {QKeySequence::Paste, "Paste"},
        {QKeySequence::SelectAll, "SelectAll"},
        {QKeySequence::Open, "Open"},
        {QKeySequence::Save, "Save"},
        {QKeySequence::Refresh, "Refresh"},
        {QKeySequence::Close, "Close"},
    }};
    if (keys.size() < 2)
    {
        return {};
    }
    for (const Named& named : kStandardKeys)
    {
        if (QKeySequence::keyBindings(named.key) == keys)
        {
            return QString::fromLatin1(named.name);
        }
    }
    return {};
}

/// Every key sequence the window's own actions and shortcuts carry, each with its context and, for an action, its
/// text; in the order the window holds them, each once. What belongs to an image view the window shows is the
/// view's.
[[nodiscard]] QString keySequencesShape(const QWidget& window)
{
    QStringList sequences;
    const auto add = [&sequences](const QString& keys, const Qt::ShortcutContext context, const QString& what) {
        QString entry = QStringLiteral("%1 (%2").arg(keys, contextName(context));
        if (!what.isEmpty())
        {
            entry += QStringLiteral(": ") + what;
        }
        entry += QLatin1Char(')');
        if (!sequences.contains(entry))
        {
            sequences.append(entry);
        }
    };
    const auto addAll = [&add](const QList<QKeySequence>& keys, const Qt::ShortcutContext context,
                               const QString& what) {
        const QString standard = standardKeyNameOf(keys);
        if (!standard.isEmpty())
        {
            add(QStringLiteral("the keys of ") + standard, context, what);
            return;
        }
        for (const QKeySequence& sequence : keys)
        {
            if (!sequence.isEmpty())
            {
                add(sequence.toString(QKeySequence::PortableText), context, what);
            }
        }
    };
    const auto ofAView = [](const QObject* object) {
        for (; object != nullptr; object = object->parent())
        {
            if (dynamic_cast<const ImageViewControl*>(object) != nullptr)
            {
                return true;
            }
        }
        return false;
    };
    for (const QAction* action : window.findChildren<QAction*>())
    {
        if (!ofAView(action))
        {
            addAll(action->shortcuts(), action->shortcutContext(), plainText(action->text()));
        }
    }
    for (const QShortcut* shortcut : window.findChildren<QShortcut*>())
    {
        if (!ofAView(shortcut))
        {
            addAll(shortcut->keys(), shortcut->context(), {});
        }
    }
    return sequences.join(QStringLiteral("; "));
}

/// The record's entry of a process window.
[[nodiscard]] QString shapeEntry(const ProcessDescriptor& descriptor, const OpenedProcessWindow& opened)
{
    TopLevelProcessBaseControl& window = *opened.window;
    // What the window is made with is read before its preview is asked for: checking the preview resizes the window.
    const QString windowHints = windowShape(window);
    const Sides sides = sidesOf(window);
    const QString layout = layoutShape(sides);
    const QString buttons = buttonBoxShape(window);
    const int imageSelectors = imageSelectorCount(window);
    const bool channelSelector = hasChannelSelector(window);
    const QString menus = menusShape(window);
    const QString marks = marksShape(window);
    const QString keys = keySequencesShape(window);
    const QString preview = previewShape(window, sides);
    return an::tests::fixtures::baselineEntry({
        QString::fromStdString(descriptor.id),
        QString::fromStdString(opened.className),
        frameworkClassOf(window),
        layout,
        preview,
        buttons,
        imageSelectors == 0 ? QString() : QString::number(imageSelectors),
        channelSelector ? QStringLiteral("yes") : QString(),
        menus,
        windowHints,
        marks,
        keys,
    });
}

/// The top-level widgets shown now that are no process window.
[[nodiscard]] std::vector<QPointer<QWidget>> otherShownWindows()
{
    std::vector<QPointer<QWidget>> shown;
    for (QWidget* widget : QApplication::topLevelWidgets())
    {
        if (widget->isVisible() && dynamic_cast<TopLevelProcessBaseControl*>(widget) == nullptr)
        {
            shown.emplace_back(widget);
        }
    }
    return shown;
}

/// Closes the windows a launch showed that are no process window - the mask selector an action of the image menu
/// opens - and deletes the ones that do not delete themselves.
void closeWindowsShownSince(const std::vector<QPointer<QWidget>>& before)
{
    for (const QPointer<QWidget>& shown : otherShownWindows())
    {
        bool wasShown = false;
        for (const QPointer<QWidget>& earlier : before)
        {
            wasShown = wasShown || earlier == shown;
        }
        if (wasShown || shown.isNull())
        {
            continue;
        }
        const bool deletesItself = shown->testAttribute(Qt::WA_DeleteOnClose);
        shown->close();
        if (!deletesItself && !shown.isNull())
        {
            shown->deleteLater();
        }
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
}

} // namespace

// Every process of the application opens the window the record describes: a process laid out as the controls and the
// preview beside each other stays so, one with a preview checkbox keeps it and the pane its preview lands in, a
// window of a fixed size stays one, and a key sequence a process defines is the record's. A process that changes
// shape fails here until its entry says so: whatever shows a process other than as its own window is arranged from
// these parts.
TEST(ProcessCensus, EveryProcessStatesItsShape)
{
    WindowSettingsContext settings(suiteContext());
    const ScopedAppContext installed(settings);
    const an::tests::processes::shared::ClosesOpenedWindows closesWindows;
    const std::unique_ptr<ContextView> target =
        floatView(kTargetName, 96u, 64u, Channels::Rgb, [](std::uint32_t x, std::uint32_t y, std::uint32_t channel) {
            return static_cast<float>(x + y + channel) / 256.0f;
        });
    ASSERT_NE(target, nullptr);
    ASSERT_TRUE(static_cast<bool>(*target));
    const std::unique_ptr<ContextView> grey =
        floatView(kGreyName, 96u, 64u, Channels::Grey,
                  [](std::uint32_t x, std::uint32_t y, std::uint32_t) { return static_cast<float>(x + y) / 256.0f; });
    ASSERT_NE(grey, nullptr);
    ASSERT_TRUE(static_cast<bool>(*grey));

    QStringList entries;
    // The registry is copied: a launch reads it, and nothing here may read a descriptor a case's change moved.
    const std::vector<ProcessDescriptor> descriptors = an::ui::process_registry::ProcessRegistry::instance().all();
    for (const ProcessDescriptor& descriptor : descriptors)
    {
        if (descriptor.is_extension_process)
        {
            continue;
        }
        const QString id = QString::fromStdString(descriptor.id);
        if (descriptor.launch_mode == ProcessLaunchMode::NonInteractive)
        {
            entries.append(an::tests::fixtures::baselineEntry({id, QStringLiteral("runs without a window")}));
            continue;
        }

        suiteContext().setActiveImageViewControl(target->get());
        const std::vector<QPointer<QWidget>> shownBefore = otherShownWindows();
        if (descriptor.launch_mode == ProcessLaunchMode::SingleImage)
        {
            ASSERT_TRUE(static_cast<bool>(descriptor.launch_single_image)) << descriptor.id;
            descriptor.launch_single_image(target->get());
        }
        else
        {
            ASSERT_TRUE(static_cast<bool>(descriptor.launch_top_level)) << descriptor.id;
            descriptor.launch_top_level();
        }
        pumpQuietly();

        const std::vector<OpenedProcessWindow> opened = openedProcessWindows();
        ASSERT_LE(opened.size(), 1u) << descriptor.id;
        if (opened.empty())
        {
            entries.append(an::tests::fixtures::baselineEntry({id, QStringLiteral("opens no process window")}));
        }
        else
        {
            entries.append(shapeEntry(descriptor, opened.front()));
        }
        closeOpenedProcessWindows();
        closeWindowsShownSince(shownBefore);
        ASSERT_TRUE(pumpUntil([]() { return QThreadPool::globalInstance()->activeThreadCount() == 0; }))
            << descriptor.id;
    }

    an::tests::fixtures::BaselineRecord record(QString::fromLatin1(kProcessShapesPath), processShapesPreamble());
    EXPECT_TRUE(record.matches(QString::fromLatin1(kShapesSection), entries));
}

// Every process the record shows with its preview beside its controls, and that is launched on an image, is a page: its
// descriptor states a preview page, in the column its controls need. A process launched on no image, which chooses
// every image it reads itself, and a process with no preview are pages of other kinds.
TEST(ProcessSurfaces, EveryPreviewProcessWithATargetIsAPage)
{
    const an::tests::fixtures::BaselineRecord record(QString::fromLatin1(kProcessShapesPath), processShapesPreamble());
    const QStringList entries = record.entries(QString::fromLatin1(kShapesSection));
    ASSERT_FALSE(entries.isEmpty()) << "the record holds the processes' shapes";
    int previews = 0;
    QStringList windows;
    for (const QString& entry : entries)
    {
        const QStringList fields = an::tests::fixtures::baselineFields(entry);
        if (fields.size() < 4)
        {
            continue;
        }
        const QString& layout = fields[3];
        if (!layout.startsWith(QStringLiteral("splitter:")) && !layout.startsWith(QStringLiteral("row:")))
        {
            continue;
        }
        const ProcessDescriptor* const descriptor =
            an::ui::process_registry::ProcessRegistry::instance().find(fields[0].toStdString());
        ASSERT_NE(descriptor, nullptr) << fields[0].toStdString() << " is registered";
        if (descriptor->launch_mode != ProcessLaunchMode::SingleImage)
        {
            continue;
        }
        ++previews;
        if (descriptor->surface != an::ui::ProcessSurface::PreviewPage)
        {
            windows.append(fields[0]);
        }
    }
    EXPECT_GT(previews, 0);
    EXPECT_TRUE(windows.isEmpty()) << "preview processes launched on an image that are not pages: "
                                   << windows.join(QStringLiteral(", ")).toStdString();
}

namespace
{

/// The record of the surfaces, from the repository's root.
constexpr const char* kProcessSurfacesPath = "src/AfterNightTests/Test_ProcessFramework/data/ProcessSurfaces.txt";

/// The record's one section.
constexpr const char* kSurfacesSection = "surfaces";

/// The comment the record of the surfaces opens with.
[[nodiscard]] QStringList processSurfacesPreamble()
{
    return {
        QStringLiteral("Where every registered process is shown when a shell's presenter takes it, and the width of"),
        QStringLiteral("its page's column, in the registry's order, extensions left out:"),
        QStringLiteral("  id | surface | column"),
        QString(),
        QStringLiteral("surface   `preview page`, `mirror page`, `full page` or `window`."),
        QStringLiteral("column    `standard` or `wide` for a page with a column; `-` for a full page and a window."),
        QString(),
        QStringLiteral("A descriptor the record of the shapes shows opening no process window says so, whatever its"),
        QStringLiteral("descriptor states."),
        QString(),
        QStringLiteral("ProcessSurfaces.MatchTheRecord in Test_ProcessFramework compares every descriptor with this"),
        QStringLiteral("record, and holds every process that opens a window to a page: none is a window of its own."),
        QStringLiteral(
            "An entry is edited by the change that means to move it; the record is not written again whole."),
    };
}

/// A surface as the record names it.
[[nodiscard]] QString surfaceName(const an::ui::ProcessSurface surface)
{
    switch (surface)
    {
    case an::ui::ProcessSurface::PreviewPage:
        return QStringLiteral("preview page");
    case an::ui::ProcessSurface::MirrorPage:
        return QStringLiteral("mirror page");
    case an::ui::ProcessSurface::FullPage:
        return QStringLiteral("full page");
    case an::ui::ProcessSurface::Window:
        break;
    }
    return QStringLiteral("window");
}

} // namespace

// Every descriptor states the surface and the column the record holds for it, and every process that opens a window of
// its own is a page - a preview page, a mirror page or a full page - but the integration workflow's: none is a window.
TEST(ProcessSurfaces, MatchTheRecord)
{
    // Which descriptors open a process window, as the record of the shapes says.
    const an::tests::fixtures::BaselineRecord shapes(QString::fromLatin1(kProcessShapesPath), processShapesPreamble());
    QSet<QString> opensNoWindow;
    for (const QString& entry : shapes.entries(QString::fromLatin1(kShapesSection)))
    {
        const QStringList fields = an::tests::fixtures::baselineFields(entry);
        if (fields.size() == 2)
        {
            opensNoWindow.insert(fields[0]);
        }
    }
    ASSERT_FALSE(opensNoWindow.isEmpty()) << "the record of the shapes is read";

    QStringList entries;
    QStringList windows;
    for (const ProcessDescriptor& descriptor : an::ui::process_registry::ProcessRegistry::instance().all())
    {
        if (descriptor.is_extension_process)
        {
            continue;
        }
        const QString id = QString::fromStdString(descriptor.id);
        if (opensNoWindow.contains(id))
        {
            entries.append(an::tests::fixtures::baselineEntry({id, QStringLiteral("opens no process window")}));
            continue;
        }
        const bool column = descriptor.surface == an::ui::ProcessSurface::PreviewPage ||
                            descriptor.surface == an::ui::ProcessSurface::MirrorPage;
        const QString width = !column                                                      ? QString()
                              : descriptor.columnWidth == an::ui::ProcessColumnWidth::Wide ? QStringLiteral("wide")
                                                                                           : QStringLiteral("standard");
        entries.append(an::tests::fixtures::baselineEntry({id, surfaceName(descriptor.surface), width}));
        if (descriptor.surface == an::ui::ProcessSurface::Window)
        {
            windows.append(id);
        }
    }

    an::tests::fixtures::BaselineRecord record(QString::fromLatin1(kProcessSurfacesPath), processSurfacesPreamble());
    EXPECT_TRUE(record.matches(QString::fromLatin1(kSurfacesSection), entries));
    EXPECT_TRUE(windows.isEmpty()) << "processes that open a window of their own: "
                                   << windows.join(QStringLiteral(", ")).toStdString();
}

namespace
{

/// A control a person sets that the history step of its window need not name, and why.
struct UnnamedControl
{
    /// The descriptor the control belongs to, or "*" for every window.
    const char* descriptor;

    /// The control's object name, its accessible name where it has none, or "*" for every control of the window.
    const char* object;

    /// Why the step need not name it.
    const char* reason;
};

/// The controls a step leaves out, each for a reason: what they change is not the run's result.
constexpr UnnamedControl kUnnamedControls[] = {
    {"*", "preview", "turns the preview on and off, which no Apply reads"},
    {"*", "previewCheckbox", "turns the preview on and off, which no Apply reads"},
    {"*", "previewDisplaySelector", "chooses what the preview shows"},
    {"*", "previewDisplayMode", "chooses what the preview shows"},
    {"*", "applyPreviewStf", "stretches the preview alone"},
    // The preview's own toolbar holds both where it has the room, and hides them behind its extension where a font
    // leaves it none.
    {"*", "Display Mode", "chooses how the preview's view is displayed"},
    {"*", "View Channel", "chooses the channel the preview's view displays"},
    {"*", "targetImageSelector", "chooses the image the step is recorded in, not what the run does to it"},
    {"*", "showHistogram", "shows or hides the window's histogram"},
    {"*", "showHistogramAreas", "draws the histogram as areas"},
    {"*", "showClippingInfo", "shows the fractions the stretch clips"},
    {"*", "localChannelNormalization", "scales each channel's histogram on its own"},
    {"*", "plotResolution", "sets how finely the histogram is drawn"},
    {"*", "gridButton", "draws a grid over the histogram"},
    {"*", "transferCurve", "draws the transfer curve over the histogram"},
    {"*", "guideLine", "draws a guide over the curve"},
    {"*", "histogramButton", "draws the histogram behind the curve"},
    {"*", "anCollapsibleSectionToggle", "opens or closes a section of the window"},
    {"*", "outputGradientModel", "opens the model beside the result, recorded in that image's own history"},
    {"*", "outputProtectionMask", "opens the mask beside the result, recorded in that image's own history"},
    {"*", "outputBackgroundModel", "opens the model beside the result, recorded in that image's own history"},
    {"*", "createMaskImage", "opens the mask beside the result, recorded in that image's own history"},
    {"*", "createStarsImage", "opens the stars beside the result, recorded in that image's own history"},
    {"*", "returnColorizedLayers", "opens each layer beside the result, recorded in its own history"},
    {"star_object.actionStar_Reduction", "reduceTargetImage",
     "chooses where the result lands - in place, or a new image whose history begins with the step"},
    {"star_object.actionStar_Reduction", "createNewImage",
     "chooses where the result lands - in place, or a new image whose history begins with the step"},
    {"transforms.actionGeneralized_Hyperbolic_Transformation", "spFromImage",
     "arms a picker of the symmetry point, which the step names once picked"},
    {"transforms.actionGeneralized_Hyperbolic_Transformation", "spFromImageArea",
     "arms a picker of the symmetry point, which the step names once picked"},
    {"transforms.actionGeneralized_Hyperbolic_Transformation", "spFromHistogram",
     "arms a picker of the symmetry point, which the step names once picked"},
    {"mask_generation.actionBinarize", "selectionMode",
     "chooses one threshold or three; the step names each channel's threshold, which is what either runs"},
    {"star_object.actionStar_Reduction", "enableSmallStarProtection",
     "turns the view's protection mask on or off; a mask on the view weighs every process's result alike"},
    {"star_object.actionStar_Reduction", "enableReverseStretch",
     "reverses the stretch of the stars opened beside the result, which that image's own history records"},
    {"transforms.actionGeneralized_Hyperbolic_Transformation", "protectShadowsValue",
     "held at or below the symmetry point, which the window opens at 0; the step names it once it moves"},
    {"color.actionNBRGB_Combination", "redBandwidth",
     "takes part once the channel's narrowband image is chosen, when the step names it"},
    {"color.actionNBRGB_Combination", "redScale",
     "takes part once the channel's narrowband image is chosen, when the step names it"},
    {"color.actionNBRGB_Combination", "greenBandwidth",
     "takes part once the channel's narrowband image is chosen, when the step names it"},
    {"color.actionNBRGB_Combination", "greenScale",
     "takes part once the channel's narrowband image is chosen, when the step names it"},
    {"color.actionNBRGB_Combination", "blueBandwidth",
     "takes part once the channel's narrowband image is chosen, when the step names it"},
    {"color.actionNBRGB_Combination", "blueScale",
     "takes part once the channel's narrowband image is chosen, when the step names it"},
    {"color.actionNBColorMapper", "layerImageSelector", "edits the layer the table selects, which the step names"},
    {"color.actionNBColorMapper", "layerBlackpoint", "edits the layer the table selects, which the step names"},
    {"color.actionNBColorMapper", "layerMidtones", "edits the layer the table selects, which the step names"},
    {"color.actionNBColorMapper", "backgroundLowerSigma",
     "takes part once the background is neutralized, when the step names it"},
    {"color.actionNBColorMapper", "backgroundUpperSigma",
     "takes part once the background is neutralized, when the step names it"},
    {"color.actionNBColorMapper", "backgroundRescaleHigh",
     "takes part once the background is neutralized, when the step names it"},
    {"color.actionNBColorMapper", "stfTargetBackground",
     "stretches the preview, and the result once it is stretched, when the step names it"},
    {"star_object.actionStar_Mask", "roundnessRange",
     "turning the window on keeps its top at the 1 it opens at, as off; the step names the top once it moves"},
    {"transforms.actionPixel_Math_2", "outputModeSelector",
     "chooses a new image, which no preview shows and whose history begins with a step of its own"},
    {"mask_generation.actionMask_Drawing", "*",
     "its tools shape the strokes a person paints; the mask the step records is the drawing they make"},
    {"multi_image_stacking.actionImage_Compare", "*", "compares two images and applies nothing, so records no step"},
};

[[nodiscard]] bool unnamedByReason(const std::string& descriptor, const QString& object)
{
    for (const UnnamedControl& unnamed : kUnnamedControls)
    {
        if ((std::string_view(unnamed.descriptor) == "*" || descriptor == unnamed.descriptor) &&
            (std::string_view(unnamed.object) == "*" || object == QLatin1String(unnamed.object)))
        {
            return true;
        }
    }
    return false;
}

/// One change a person makes to a control, and its undoing.
struct ControlChange
{
    std::function<void()> make;
    std::function<void()> undo;
};

/// The change a person would make to a control - the far end of a spin box, the next choice of a list, the other state
/// of a box - or nothing for a control no person sets.
[[nodiscard]] std::optional<ControlChange> changeOf(QWidget* widget)
{
    if (auto* spin = qobject_cast<QDoubleSpinBox*>(widget))
    {
        if (spin->isReadOnly() || !(spin->maximum() > spin->minimum()))
        {
            return std::nullopt;
        }
        const double before = spin->value();
        const double other = before - spin->minimum() > spin->maximum() - before ? spin->minimum() : spin->maximum();
        return ControlChange{[spin, other]() { spin->setValue(other); }, [spin, before]() { spin->setValue(before); }};
    }
    if (auto* spin = qobject_cast<QSpinBox*>(widget))
    {
        if (spin->isReadOnly() || !(spin->maximum() > spin->minimum()))
        {
            return std::nullopt;
        }
        const int before = spin->value();
        const int other = before - spin->minimum() > spin->maximum() - before ? spin->minimum() : spin->maximum();
        return ControlChange{[spin, other]() { spin->setValue(other); }, [spin, before]() { spin->setValue(before); }};
    }
    if (auto* combo = qobject_cast<QComboBox*>(widget))
    {
        if (combo->count() < 2)
        {
            return std::nullopt;
        }
        const int before = combo->currentIndex();
        const int other = (before + 1) % combo->count();
        return ControlChange{[combo, other]() { combo->setCurrentIndex(other); },
                             [combo, before]() { combo->setCurrentIndex(before); }};
    }
    if (auto* group = qobject_cast<QGroupBox*>(widget))
    {
        if (!group->isCheckable())
        {
            return std::nullopt;
        }
        const bool before = group->isChecked();
        return ControlChange{[group, before]() { group->setChecked(!before); },
                             [group, before]() { group->setChecked(before); }};
    }
    if (auto* radio = qobject_cast<QRadioButton*>(widget))
    {
        if (radio->isChecked())
        {
            return std::nullopt;
        }
        QAbstractButton* checked = nullptr;
        if (radio->group() != nullptr)
        {
            checked = radio->group()->checkedButton();
        }
        else if (radio->parentWidget() != nullptr)
        {
            for (QRadioButton* sibling : radio->parentWidget()->findChildren<QRadioButton*>(Qt::FindDirectChildrenOnly))
            {
                if (sibling->isChecked())
                {
                    checked = sibling;
                }
            }
        }
        QPointer<QAbstractButton> previous(checked);
        return ControlChange{[radio]() { radio->click(); },
                             [previous]() {
                                 if (previous)
                                 {
                                     previous->click();
                                 }
                             }};
    }
    if (auto* button = qobject_cast<QAbstractButton*>(widget))
    {
        if (!button->isCheckable())
        {
            return std::nullopt;
        }
        return ControlChange{[button]() { button->click(); }, [button]() { button->click(); }};
    }
    return std::nullopt;
}

/// The step's text as one string: its name and its description.
[[nodiscard]] std::string stepText(const an::ui::ProcessStep& step)
{
    return step.name + " | " + step.description;
}

} // namespace

// What an Apply records says what it applied: in every process window whose run is described by its parameters,
// changing any one control a person sets changes the step's text - or the control is named, with its reason, as one
// whose change is not the run's.
TEST(ProcessCensus, EveryControlOfARunChangesItsHistoryStep)
{
    WindowSettingsContext settings(suiteContext());
    const ScopedAppContext installed(settings);
    const an::tests::processes::shared::ClosesOpenedWindows closesWindows;
    const std::unique_ptr<ContextView> target =
        floatView(kTargetName, 96u, 64u, Channels::Rgb, [](std::uint32_t x, std::uint32_t y, std::uint32_t channel) {
            return static_cast<float>(x + y + channel) / 256.0f;
        });
    ASSERT_NE(target, nullptr);
    ASSERT_TRUE(static_cast<bool>(*target));

    QStringList silent;
    std::size_t windows = 0u;
    std::size_t controls = 0u;
    const std::vector<ProcessDescriptor> descriptors = an::ui::process_registry::ProcessRegistry::instance().all();
    for (const ProcessDescriptor& descriptor : descriptors)
    {
        if (descriptor.is_extension_process || descriptor.launch_mode != ProcessLaunchMode::SingleImage)
        {
            continue;
        }
        suiteContext().setActiveImageViewControl(target->get());
        const std::vector<QPointer<QWidget>> shownBefore = otherShownWindows();
        descriptor.launch_single_image(target->get());
        pumpQuietly();
        const std::vector<OpenedProcessWindow> opened = openedProcessWindows();
        auto* window = opened.empty() ? nullptr : dynamic_cast<ImageRTPreviewControl*>(opened.front().window);
        if (window != nullptr)
        {
            ++windows;
            if (auto* preview = window->findChild<QCheckBox*>(QStringLiteral("preview")); preview != nullptr)
            {
                preview->setChecked(false);
            }
            // Every section open, so the controls a person reaches by opening one are walked too. A Verdigris class is
            // not one findChildren knows: every widget is asked.
            for (QWidget* widget : window->findChildren<QWidget*>())
            {
                if (auto* section = dynamic_cast<an::ui::AnCollapsibleSection*>(widget))
                {
                    section->setExpanded(true);
                }
            }
            pumpQuietly();
            // Each page of each tab widget in turn, so the controls of every page are walked once.
            std::vector<std::function<void()>> pages{[]() {}};
            for (QTabWidget* tabs : window->findChildren<QTabWidget*>())
            {
                for (int index = 0; index < tabs->count(); ++index)
                {
                    pages.emplace_back([tabs = QPointer<QTabWidget>(tabs), index]() {
                        if (tabs)
                        {
                            tabs->setCurrentIndex(index);
                        }
                    });
                }
            }
            QSet<QWidget*> tested;
            std::vector<QPointer<QWidget>> walked;
            for (const std::function<void()>& page : pages)
            {
                page();
                pumpQuietly();
                for (QWidget* widget : window->findChildren<QWidget*>())
                {
                    if (!tested.contains(widget) && widget->isEnabled() && widget->isVisibleTo(window))
                    {
                        tested.insert(widget);
                        walked.emplace_back(widget);
                    }
                }
            }
            for (const QPointer<QWidget>& widget : walked)
            {
                if (!widget || !widget->isEnabled() ||
                    qobject_cast<QAbstractSpinBox*>(widget->parentWidget()) != nullptr)
                {
                    continue;
                }
                const QString object = widget->objectName().isEmpty() ? widget->accessibleName() : widget->objectName();
                if (unnamedByReason(descriptor.id, object))
                {
                    continue;
                }
                const std::optional<ControlChange> change = changeOf(widget.data());
                if (!change.has_value())
                {
                    continue;
                }
                ++controls;
                const std::string before = stepText(window->stepOfCurrentSettings());
                change->make();
                pumpQuietly();
                const std::string after = stepText(window->stepOfCurrentSettings());
                change->undo();
                pumpQuietly();
                if (after == before)
                {
                    silent << QStringLiteral("%1: %2 (%3)")
                                  .arg(QString::fromStdString(descriptor.id),
                                       object.isEmpty() ? QStringLiteral("<unnamed>") : object,
                                       QString::fromLatin1(widget->metaObject()->className()));
                }
            }
        }
        closeOpenedProcessWindows();
        closeWindowsShownSince(shownBefore);
        ASSERT_TRUE(pumpUntil([]() { return QThreadPool::globalInstance()->activeThreadCount() == 0; }))
            << descriptor.id;
    }
    EXPECT_GT(windows, 20u);
    EXPECT_GT(controls, 100u);
    EXPECT_TRUE(silent.isEmpty()) << silent.size() << " controls change nothing the step says:\n"
                                  << silent.join(QLatin1Char('\n')).toStdString();
}
