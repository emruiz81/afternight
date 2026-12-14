// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "views/DockHooks.h"

#include "controls/KDDockWidgetsHelper.h"

#include <AfterNightPlatform/Logging.h>

#include <kddockwidgets/Config.h>
#include <kddockwidgets/LayoutSaver.h>
#include <kddockwidgets/core/DockRegistry.h>
#include <kddockwidgets/DockWidget.h>
#include <kddockwidgets/MainWindow.h>
#include <kddockwidgets/core/DockWidget.h>
#include <kddockwidgets/core/Draggable_p.h>
#include <kddockwidgets/core/DropArea.h>
#include <kddockwidgets/core/MainWindow.h>
#include <kddockwidgets/core/TabBar.h>
#include <kddockwidgets/core/View.h>
#include <kddockwidgets/qtcommon/View.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLayout>
#include <QPointer>
#include <QSet>
#include <QSize>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>
#include <vector>

namespace an::ui::shell
{

namespace
{

struct Subscribed
{
    std::uint64_t token = 0;
    DockHooks::Subscriber subscriber;
};

/// The dispatcher's state, one for the process as the library's hooks are: they are plain functions that capture
/// nothing, so this is where they find the subscribers.
struct DispatcherState
{
    bool configured = false;
    std::uint64_t nextToken = 1;
    std::vector<Subscribed> subscribers;
    /// What the drag the subscribers last allowed named: the library tells the end of a drag with nothing.
    bool dragging = false;
    QPointer<KDDockWidgets::QtWidgets::MainWindow> draggedFrom;
    QPointer<KDDockWidgets::QtWidgets::DockWidget> dragged;
    /// What answers a name while a layout is applied; null otherwise. The library's factory is a plain function too.
    const DockHooks::DockWidgetResolver* resolver = nullptr;
};

DispatcherState& dispatcher()
{
    static DispatcherState state;
    return state;
}

QWidget* widgetOf(KDDockWidgets::Core::View* view)
{
    return view != nullptr ? KDDockWidgets::QtCommon::View_qt::asQWidget(view) : nullptr;
}

KDDockWidgets::QtWidgets::DockWidget* dockWidgetOf(KDDockWidgets::Core::DockWidget* dockWidget)
{
    return dockWidget != nullptr ? qobject_cast<KDDockWidgets::QtWidgets::DockWidget*>(widgetOf(dockWidget->view()))
                                 : nullptr;
}

// The library's three hooks.

bool dragAboutToStart(KDDockWidgets::Core::Draggable* draggable)
{
    DockDrag drag;
    if (draggable != nullptr)
    {
        KDDockWidgets::Core::View* const view = draggable->asView();
        drag.mainWindow = DockHooks::mainWindowHolding(widgetOf(view));
        // A draggable names its dock widget when it carries one alone; of a strip of several tabs, the tab pressed is
        // the strip's current one by the time the drag is asked about.
        KDDockWidgets::Core::DockWidget* carried = draggable->singleDockWidget();
        if (carried == nullptr && view != nullptr)
        {
            if (KDDockWidgets::Core::TabBar* const tabBar = view->asTabBarController())
            {
                carried = tabBar->currentDockWidget();
            }
        }
        drag.dockWidget = dockWidgetOf(carried);
    }

    const bool allowed = DockHooks::allowsDrag(drag);
    if (allowed)
    {
        DispatcherState& state = dispatcher();
        state.dragging = true;
        state.draggedFrom = drag.mainWindow;
        state.dragged = drag.dockWidget;
    }
    return allowed;
}

bool dropIndicatorAllowed(KDDockWidgets::DropLocation location,
                          const KDDockWidgets::Vector<KDDockWidgets::Core::DockWidget*>& /*source*/,
                          const KDDockWidgets::Vector<KDDockWidgets::Core::DockWidget*>& /*target*/,
                          KDDockWidgets::Core::DropArea* dropArea)
{
    DockDrop drop{.location = location};
    if (dropArea != nullptr)
    {
        if (KDDockWidgets::Core::MainWindow* const mainWindow = dropArea->mainWindow())
        {
            drop.mainWindow = qobject_cast<KDDockWidgets::QtWidgets::MainWindow*>(widgetOf(mainWindow->view()));
        }
    }
    return DockHooks::allowsDrop(drop);
}

void dragEnded()
{
    DispatcherState& state = dispatcher();
    if (!state.dragging)
    {
        return;
    }
    const DockDrag drag{.mainWindow = state.draggedFrom.data(), .dockWidget = state.dragged.data()};
    state.dragging = false;
    state.draggedFrom = nullptr;
    state.dragged = nullptr;
    DockHooks::tellDragEnded(drag);
}

/// The library's factory of dock widgets, asked for a name a layout holds that no dock widget has.
KDDockWidgets::Core::DockWidget* dockWidgetNamed(const QString& name)
{
    const DockHooks::DockWidgetResolver* const resolver = dispatcher().resolver;
    if (resolver == nullptr || !*resolver)
    {
        return nullptr;
    }
    KDDockWidgets::QtWidgets::DockWidget* const dockWidget = (*resolver)(name);
    return dockWidget != nullptr ? dockWidget->dockWidget() : nullptr;
}

/// Lays out a widget that is not on screen, and what is inside it: a hidden widget is laid out only as it is shown.
void layOutUnseen(QWidget& widget)
{
    if (QLayout* const layout = widget.layout())
    {
        layout->invalidate();
        layout->activate();
    }
    for (QObject* const child : widget.children())
    {
        if (auto* const inner = qobject_cast<QWidget*>(child); inner != nullptr && !inner->isWindow())
        {
            layOutUnseen(*inner);
        }
    }
}

/// Destroys the dock widgets that have lost their guest: ones that delete themselves when closed - a view's - whose
/// view was deleted from under them. Nothing is left to show in one, and the library does not expect one.
void destroyDockWidgetsWithNoGuest()
{
    std::vector<QPointer<KDDockWidgets::QtWidgets::DockWidget>> gone;
    for (KDDockWidgets::Core::DockWidget* const dockWidget : KDDockWidgets::DockRegistry::self()->dockwidgets())
    {
        if (dockWidget == nullptr || !(dockWidget->options() & KDDockWidgets::DockWidgetOption_DeleteOnClose))
        {
            continue;
        }
        // The guest is the dock widget's one child widget. It is asked of Qt, not of the library, which goes on
        // naming a guest that was deleted.
        KDDockWidgets::QtWidgets::DockWidget* const widget = dockWidgetOf(dockWidget);
        if (widget != nullptr && widget->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly).isEmpty())
        {
            gone.emplace_back(widget);
        }
    }
    for (const QPointer<KDDockWidgets::QtWidgets::DockWidget>& widget : gone)
    {
        delete widget.data();
    }
}

/// The size the layout of a main window had when it was saved; an empty one when the entry states none.
[[nodiscard]] QSize savedLayoutSize(const QJsonObject& mainWindow)
{
    const QJsonObject geometry = mainWindow.value(QLatin1String("multiSplitterLayout"))
                                     .toObject()
                                     .value(QLatin1String("layout"))
                                     .toObject()
                                     .value(QLatin1String("sizingInfo"))
                                     .toObject()
                                     .value(QLatin1String("geometry"))
                                     .toObject();
    return QSize(geometry.value(QLatin1String("width")).toInt(), geometry.value(QLatin1String("height")).toInt());
}

// ---- What a saved layout is held to before the library reads it.

/// How many dock areas - a project holds up to 1024 workspaces, each a dock area, beside the window's own - floating
/// windows and dock widgets a layout holds at most, how many items and how deep the
/// arrangement of one splitter is, how many places a dock widget remembers, and how far a coordinate goes - a widget
/// with no largest size states 16,777,215, and the bound is what a whole number of the library holds: each well past
/// what a window shows, and short of what would hold the GUI thread making widgets.
constexpr qsizetype kMaxLayoutMainWindows = 2048;
constexpr qsizetype kMaxLayoutFloatingWindows = 1024;
constexpr qsizetype kMaxLayoutDockWidgets = 4096;
constexpr qsizetype kMaxLayoutPlaceholders = 64;
constexpr int kMaxLayoutItems = 8192;
constexpr int kMaxLayoutDepth = 64;
constexpr double kMaxLayoutCoordinate = 1.0e9;

/// Whether a value is a whole number within bounds.
[[nodiscard]] bool isWhole(const QJsonValue& value, const double least, const double most)
{
    if (!value.isDouble())
    {
        return false;
    }
    const double number = value.toDouble();
    return std::isfinite(number) && number == std::floor(number) && number >= least && number <= most;
}

/// Whether a value the library reads as a rectangle or a size is one: absent, or an object whose `x`, `y`, `width`
/// and `height`, where it states them, are numbers a window can have.
[[nodiscard]] bool isGeometry(const QJsonValue& value)
{
    if (value.isUndefined())
    {
        return true;
    }
    if (!value.isObject())
    {
        return false;
    }
    const QJsonObject geometry = value.toObject();
    for (const char* const key : {"x", "y", "width", "height"})
    {
        const QJsonValue part = geometry.value(QLatin1String(key));
        if (!part.isUndefined() &&
            (!part.isDouble() || !std::isfinite(part.toDouble()) || std::abs(part.toDouble()) > kMaxLayoutCoordinate))
        {
            return false;
        }
    }
    return true;
}

/// Whether a value is absent or of a kind.
[[nodiscard]] bool isAbsentOr(const QJsonValue& value, const QJsonValue::Type type)
{
    return value.isUndefined() || value.type() == type;
}

/// Whether a value is a list or stands for an empty one: the library writes a list with nothing in it as null.
[[nodiscard]] bool isListOrNone(const QJsonValue& value)
{
    return value.isUndefined() || value.isNull() || value.isArray();
}

/// Why one item of a splitter's arrangement, and the ones below it, are not what the library reads; empty when they
/// are. The library reads these outside the place it catches a wrong type.
[[nodiscard]] QString layoutItemProblem(const QJsonObject& item, const QSet<QString>& groups, const int depth,
                                        int& items)
{
    if (depth > kMaxLayoutDepth)
    {
        return QStringLiteral("an arrangement is nested deeper than one is");
    }
    if (++items > kMaxLayoutItems)
    {
        return QStringLiteral("an arrangement holds more items than one does");
    }
    if (!isAbsentOr(item.value(QLatin1String("isVisible")), QJsonValue::Bool) ||
        !isAbsentOr(item.value(QLatin1String("isContainer")), QJsonValue::Bool) ||
        !isAbsentOr(item.value(QLatin1String("guestId")), QJsonValue::String))
    {
        return QStringLiteral("an item of an arrangement states something of another type than it is");
    }
    const QJsonValue orientation = item.value(QLatin1String("orientation"));
    if (!orientation.isUndefined() && !isWhole(orientation, 0.0, 2.0))
    {
        return QStringLiteral("an item of an arrangement states no orientation there is");
    }
    const QJsonValue sizing = item.value(QLatin1String("sizingInfo"));
    if (!isAbsentOr(sizing, QJsonValue::Object))
    {
        return QStringLiteral("an item of an arrangement states its size as no object");
    }
    const QJsonObject sizes = sizing.toObject();
    if (!isGeometry(sizes.value(QLatin1String("geometry"))) || !isGeometry(sizes.value(QLatin1String("minSize"))) ||
        !isGeometry(sizes.value(QLatin1String("maxSizeHint"))) ||
        !isAbsentOr(sizes.value(QLatin1String("percentageWithinParent")), QJsonValue::Double))
    {
        return QStringLiteral("an item of an arrangement states a size no window has");
    }
    const QString guest = item.value(QLatin1String("guestId")).toString();
    if (!guest.isEmpty() && !groups.contains(guest))
    {
        return QStringLiteral("an item of an arrangement shows a group the layout does not hold");
    }
    const QJsonValue children = item.value(QLatin1String("children"));
    if (!isListOrNone(children))
    {
        return QStringLiteral("an item of an arrangement states what is below it as no list");
    }
    for (const QJsonValue& child : children.toArray())
    {
        if (!child.isObject())
        {
            return QStringLiteral("an item of an arrangement is no object");
        }
        const QString problem = layoutItemProblem(child.toObject(), groups, depth + 1, items);
        if (!problem.isEmpty())
        {
            return problem;
        }
    }
    return {};
}

/// Why the splitter of a dock area or a floating window is not what the library reads; empty when it is.
[[nodiscard]] QString layoutSplitterProblem(const QJsonValue& value)
{
    if (value.isUndefined())
    {
        return {};
    }
    if (!value.isObject())
    {
        return QStringLiteral("a splitter is no object");
    }
    const QJsonObject splitter = value.toObject();
    QSet<QString> groups;
    const QJsonValue frames = splitter.value(QLatin1String("frames"));
    if (!frames.isUndefined() && !frames.isNull())
    {
        if (!frames.isObject() || frames.toObject().size() > kMaxLayoutItems)
        {
            return QStringLiteral("a splitter's groups are no list of groups, or more than a splitter has");
        }
        const QJsonObject listed = frames.toObject();
        for (auto entry = listed.begin(); entry != listed.end(); ++entry)
        {
            if (!entry.value().isObject())
            {
                return QStringLiteral("a group is no object");
            }
            const QJsonObject group = entry.value().toObject();
            const QJsonValue docked = group.value(QLatin1String("dockWidgets"));
            if (!isListOrNone(docked) || docked.toArray().size() > kMaxLayoutDockWidgets)
            {
                return QStringLiteral("a group's dock widgets are no list, or more than a group has");
            }
            for (const QJsonValue& name : docked.toArray())
            {
                if (!name.isString() || name.toString().isEmpty())
                {
                    return QStringLiteral("a group names a dock widget with no name");
                }
            }
            // The tab shown is one of the group's.
            const QJsonValue shown = group.value(QLatin1String("currentTabIndex"));
            const double tabs = static_cast<double>(docked.toArray().size());
            if (!shown.isUndefined() && !isWhole(shown, 0.0, (std::max)(0.0, tabs - 1.0)))
            {
                return QStringLiteral("a group shows a tab it does not have");
            }
            if (!isGeometry(group.value(QLatin1String("geometry"))))
            {
                return QStringLiteral("a group states a place no window has");
            }
            groups.insert(entry.key());
            groups.insert(group.value(QLatin1String("id")).toString());
        }
    }
    const QJsonValue arrangement = splitter.value(QLatin1String("layout"));
    if (arrangement.isUndefined())
    {
        return {};
    }
    if (!arrangement.isObject())
    {
        return QStringLiteral("a splitter's arrangement is no object");
    }
    int items = 0;
    return layoutItemProblem(arrangement.toObject(), groups, 0, items);
}

/// Whether two lists of affinities name the same ones.
[[nodiscard]] bool sameAffinities(QStringList left, QStringList right)
{
    left.removeDuplicates();
    right.removeDuplicates();
    left.sort();
    right.sort();
    return left == right;
}

/// The subscribers as they are now, so one that leaves while it is asked does not move the list being read.
std::vector<DockHooks::Subscriber> subscribersNow()
{
    std::vector<DockHooks::Subscriber> now;
    for (const Subscribed& subscribed : dispatcher().subscribers)
    {
        now.push_back(subscribed.subscriber);
    }
    return now;
}

} // namespace

// ---- The subscription

DockHooks::Subscription::Subscription(std::uint64_t token) noexcept : m_token(token) {}

DockHooks::Subscription::~Subscription()
{
    reset();
}

DockHooks::Subscription::Subscription(Subscription&& other) noexcept : m_token(std::exchange(other.m_token, 0)) {}

DockHooks::Subscription& DockHooks::Subscription::operator=(Subscription&& other) noexcept
{
    if (this != &other)
    {
        reset();
        m_token = std::exchange(other.m_token, 0);
    }
    return *this;
}

bool DockHooks::Subscription::active() const noexcept
{
    return m_token != 0;
}

void DockHooks::Subscription::reset() noexcept
{
    if (m_token == 0)
    {
        return;
    }
    std::erase_if(dispatcher().subscribers,
                  [token = m_token](const Subscribed& subscribed) { return subscribed.token == token; });
    m_token = 0;
}

// ---- The dispatcher

void DockHooks::configure()
{
    DispatcherState& state = dispatcher();
    if (state.configured)
    {
        return;
    }
    // The library refuses its flags and its minimum once a dock widget or a main window exists; the next core made
    // asks again rather than leave the process half configured.
    if (!KDDockWidgets::DockRegistry::self()->isEmpty(/*excludeBeingDeleted=*/false))
    {
        LOG_WARNING("The dock library was not configured: dock widgets or main windows already exist");
        return;
    }
    state.configured = true;

    KDDockWidgets::initFrontend(KDDockWidgets::FrontendType::QtWidgets);
    KDDockWidgets::Config& config = KDDockWidgets::Config::self();
    KDDockWidgets::Config::Flags flags = config.flags();
    for (const KDDockWidgets::Config::Flag flag : kDockLibraryFlags)
    {
        flags |= flag;
    }
    config.setFlags(flags);
    config.setDraggedWindowOpacity(kDraggedDockWindowOpacity);
    config.setAbsoluteWidgetMinSize(QSize(kDockWidgetMinimumSide, kDockWidgetMinimumSide));
    config.setViewFactory(new AN_ViewFactory);

    config.setDragAboutToStartFunc(&dragAboutToStart);
    config.setDropIndicatorAllowedFunc(&dropIndicatorAllowed);
    config.setDragEndedFunc(&dragEnded);
}

bool DockHooks::isConfigured() noexcept
{
    return dispatcher().configured;
}

DockHooks::Subscription DockHooks::subscribe(Subscriber subscriber)
{
    DispatcherState& state = dispatcher();
    const std::uint64_t token = state.nextToken++;
    state.subscribers.push_back(Subscribed{.token = token, .subscriber = std::move(subscriber)});
    return Subscription(token);
}

bool DockHooks::allowsDrag(const DockDrag& drag)
{
    bool allowed = true;
    for (const Subscriber& subscriber : subscribersNow())
    {
        // Every subscriber is asked, so none misses a drag another refused.
        if (subscriber.dragAboutToStart && !subscriber.dragAboutToStart(drag))
        {
            allowed = false;
        }
    }
    return allowed;
}

bool DockHooks::allowsDrop(const DockDrop& drop)
{
    bool allowed = true;
    for (const Subscriber& subscriber : subscribersNow())
    {
        if (subscriber.dropIndicatorAllowed && !subscriber.dropIndicatorAllowed(drop))
        {
            allowed = false;
        }
    }
    return allowed;
}

void DockHooks::tellDragEnded(const DockDrag& drag)
{
    for (const Subscriber& subscriber : subscribersNow())
    {
        if (subscriber.dragEnded)
        {
            subscriber.dragEnded(drag);
        }
    }
}

void DockHooks::setDropIndicatorsInhibited(bool inhibited)
{
    KDDockWidgets::Config::self().setDropIndicatorsInhibited(inhibited);
}

bool DockHooks::dropIndicatorsInhibited()
{
    return KDDockWidgets::Config::self().dropIndicatorsInhibited();
}

QByteArray DockHooks::saveLayout()
{
    destroyDockWidgetsWithNoGuest();
    const KDDockWidgets::LayoutSaver saver;
    return saver.serializeLayout();
}

QStringList DockHooks::mainWindowsOf(const QByteArray& layout)
{
    QStringList names;
    const QJsonDocument stored = QJsonDocument::fromJson(layout);
    if (!stored.isObject())
    {
        return names;
    }
    for (const QJsonValue& entry : stored.object().value(QLatin1String("mainWindows")).toArray())
    {
        const QString name = entry.toObject().value(QLatin1String("uniqueName")).toString();
        if (!name.isEmpty())
        {
            names.append(name);
        }
    }
    return names;
}

QString DockHooks::layoutProblem(const QByteArray& layout)
{
    const QJsonDocument stored = QJsonDocument::fromJson(layout);
    if (!stored.isObject())
    {
        return QStringLiteral("it is no layout");
    }
    const QJsonObject whole = stored.object();
    KDDockWidgets::DockRegistry* const registry = KDDockWidgets::DockRegistry::self();

    // The dock areas: the process's own, each once, with the affinities it has now.
    const QJsonValue areas = whole.value(QLatin1String("mainWindows"));
    if (!areas.isArray() || areas.toArray().isEmpty() || areas.toArray().size() > kMaxLayoutMainWindows)
    {
        return QStringLiteral("it holds no dock area, or more than a window has");
    }
    QSet<QString> named;
    for (const QJsonValue& entry : areas.toArray())
    {
        if (!entry.isObject())
        {
            return QStringLiteral("a dock area is no object");
        }
        const QJsonObject area = entry.toObject();
        const QJsonValue name = area.value(QLatin1String("uniqueName"));
        if (!name.isString() || name.toString().isEmpty() || named.contains(name.toString()))
        {
            return QStringLiteral("a dock area has no name, or the name of another");
        }
        named.insert(name.toString());
        KDDockWidgets::Core::MainWindow* const there = registry->mainWindowByName(name.toString());
        if (there == nullptr)
        {
            return QStringLiteral("it holds the dock area '%1', which there is none of").arg(name.toString());
        }
        // The library gives a dock area the affinities its layout names, and one more for an older file's single name.
        const QJsonValue affinities = area.value(QLatin1String("affinities"));
        QStringList stated;
        if (!isListOrNone(affinities))
        {
            return QStringLiteral("a dock area's affinities are no list");
        }
        for (const QJsonValue& affinity : affinities.toArray())
        {
            if (!affinity.isString())
            {
                return QStringLiteral("a dock area's affinity is no name");
            }
            stated.append(affinity.toString());
        }
        QStringList own;
        for (const QString& affinity : there->affinities())
        {
            own.append(affinity);
        }
        if (area.contains(QLatin1String("affinityName")) || !sameAffinities(stated, own))
        {
            return QStringLiteral("it gives the dock area '%1' other affinities than it has").arg(name.toString());
        }
        const QString problem = layoutSplitterProblem(area.value(QLatin1String("multiSplitterLayout")));
        if (!problem.isEmpty())
        {
            return problem;
        }
    }

    // The floating windows, each of a dock area the layout holds.
    const QJsonValue floating = whole.value(QLatin1String("floatingWindows"));
    if (!isListOrNone(floating) || floating.toArray().size() > kMaxLayoutFloatingWindows)
    {
        return QStringLiteral("its floating windows are no list, or more than a window has");
    }
    const double lastArea = static_cast<double>(areas.toArray().size()) - 1.0;
    for (const QJsonValue& entry : floating.toArray())
    {
        if (!entry.isObject())
        {
            return QStringLiteral("a floating window is no object");
        }
        const QJsonObject window = entry.toObject();
        const QJsonValue parent = window.value(QLatin1String("parentIndex"));
        if (!parent.isUndefined() && !isWhole(parent, -1.0, lastArea))
        {
            return QStringLiteral("a floating window belongs to a dock area the layout does not hold");
        }
        if (!isGeometry(window.value(QLatin1String("geometry"))) ||
            !isGeometry(window.value(QLatin1String("normalGeometry"))))
        {
            return QStringLiteral("a floating window states a place no screen has");
        }
        const QString problem = layoutSplitterProblem(window.value(QLatin1String("multiSplitterLayout")));
        if (!problem.isEmpty())
        {
            return problem;
        }
    }

    // The dock widgets: each named, each place it remembers in a dock area or a floating window the layout holds.
    const QJsonValue widgets = whole.value(QLatin1String("allDockWidgets"));
    if (!isListOrNone(widgets) || widgets.toArray().size() > kMaxLayoutDockWidgets)
    {
        return QStringLiteral("its dock widgets are no list, or more than a window has");
    }
    const double lastFloating = static_cast<double>(floating.toArray().size()) - 1.0;
    for (const QJsonValue& entry : widgets.toArray())
    {
        if (!entry.isObject() || !entry.toObject().value(QLatin1String("uniqueName")).isString() ||
            entry.toObject().value(QLatin1String("uniqueName")).toString().isEmpty())
        {
            return QStringLiteral("a dock widget has no name");
        }
        const QJsonValue position = entry.toObject().value(QLatin1String("lastPosition"));
        if (!isAbsentOr(position, QJsonValue::Object))
        {
            return QStringLiteral("a dock widget's last place is no object");
        }
        const QJsonObject last = position.toObject();
        const QJsonValue tab = last.value(QLatin1String("tabIndex"));
        if (!tab.isUndefined() && !isWhole(tab, -1.0, static_cast<double>(kMaxLayoutDockWidgets)))
        {
            return QStringLiteral("a dock widget remembers a tab no group has");
        }
        const QJsonValue places = last.value(QLatin1String("placeholders"));
        if (!isListOrNone(places) || places.toArray().size() > kMaxLayoutPlaceholders)
        {
            return QStringLiteral("a dock widget's places are no list, or more than it remembers");
        }
        for (const QJsonValue& place : places.toArray())
        {
            if (!place.isObject())
            {
                return QStringLiteral("a dock widget's place is no object");
            }
            const QJsonObject held = place.toObject();
            const QJsonValue floats = held.value(QLatin1String("isFloatingWindow"));
            const QJsonValue item = held.value(QLatin1String("itemIndex"));
            if (!isAbsentOr(floats, QJsonValue::Bool) ||
                (!item.isUndefined() && !isWhole(item, -1.0, static_cast<double>(kMaxLayoutItems))))
            {
                return QStringLiteral("a dock widget's place states something of another type than it is");
            }
            if (floats.toBool())
            {
                const QJsonValue index = held.value(QLatin1String("indexOfFloatingWindow"));
                if (!index.isUndefined() && !isWhole(index, -1.0, lastFloating))
                {
                    return QStringLiteral("a dock widget's place is in a floating window the layout does not hold");
                }
            }
            else if (!named.contains(held.value(QLatin1String("mainWindowUniqueName")).toString()))
            {
                // The library reaches the dock area a place names without looking whether there is one.
                return QStringLiteral("a dock widget's place is in a dock area the layout does not hold");
            }
        }
    }
    return {};
}

bool DockHooks::restoreLayout(const QByteArray& layout, const DockWidgetResolver& resolver)
{
    KDDockWidgets::DockRegistry* const registry = KDDockWidgets::DockRegistry::self();
    // The library gives up part way at a main window it does not find, with the others already emptied: a layout
    // that holds one the process lacks is not applied at all.
    const QStringList mainWindows = mainWindowsOf(layout);
    if (mainWindows.isEmpty())
    {
        return false;
    }
    for (const QString& name : mainWindows)
    {
        if (!registry->containsMainWindow(name))
        {
            LOG_WARNING("A saved layout holds the dock area '{}', which there is none of: it is not applied",
                        name.toStdString());
            return false;
        }
    }
    // A layout is a file: what the library would take from it unchecked is checked first.
    if (const QString problem = layoutProblem(layout); !problem.isEmpty())
    {
        LOG_WARNING("A saved layout is not applied: {}", problem.toStdString());
        return false;
    }

    // The library fits each layout to the size its main window has now. One that is not on screen may have no size
    // of its own yet - a page never shown - and a layout squeezed into it loses where its splitters were: it takes
    // the size its layout was saved at, and is laid out at it. Its parent gives it its place when it is shown.
    for (const QJsonValue& entry :
         QJsonDocument::fromJson(layout).object().value(QLatin1String("mainWindows")).toArray())
    {
        const QJsonObject saved = entry.toObject();
        KDDockWidgets::Core::MainWindow* const mainWindow =
            registry->mainWindowByName(saved.value(QLatin1String("uniqueName")).toString());
        QWidget* const widget = mainWindow != nullptr ? widgetOf(mainWindow->view()) : nullptr;
        const QSize size = savedLayoutSize(saved);
        if (widget == nullptr || widget->isVisible() || size.isEmpty() || widget->size() == size)
        {
            continue;
        }
        widget->resize(size);
        layOutUnseen(*widget);
    }

    // The library shows the guest of every dock widget a layout names: one that has lost its guest goes first.
    destroyDockWidgetsWithNoGuest();

    // A dock widget the layout names is closed before it is placed, and one that deletes itself when closed would be
    // placed and gone: each such one is told not to while the layout is applied.
    std::vector<QPointer<KDDockWidgets::QtWidgets::DockWidget>> kept;
    for (KDDockWidgets::Core::DockWidget* const dockWidget : registry->dockwidgets())
    {
        if (dockWidget == nullptr || !(dockWidget->options() & KDDockWidgets::DockWidgetOption_DeleteOnClose))
        {
            continue;
        }
        const QByteArray quoted = '"' + dockWidget->uniqueName().toUtf8() + '"';
        if (!layout.contains(quoted))
        {
            continue;
        }
        if (KDDockWidgets::QtWidgets::DockWidget* const widget = dockWidgetOf(dockWidget))
        {
            widget->setOptions(widget->options() &
                               ~KDDockWidgets::DockWidgetOptions(KDDockWidgets::DockWidgetOption_DeleteOnClose));
            kept.emplace_back(widget);
        }
    }

    DispatcherState& state = dispatcher();
    state.resolver = &resolver;
    KDDockWidgets::Config::self().setDockWidgetFactoryFunc(&dockWidgetNamed);
    // The window the dock areas are in keeps its place and its size, which are its own setting; a floating window
    // goes where it was on the screen.
    KDDockWidgets::LayoutSaver saver(KDDockWidgets::RestoreOptions(
        KDDockWidgets::RestoreOption_RelativeToMainWindow | KDDockWidgets::RestoreOption_AbsoluteFloatingDockWindows));
    // The library reads part of a layout outside the place it catches what it throws, and an exception that left here
    // would leave the event loop: it is caught, said, and the layout counts as not applied.
    bool restored = false;
    try
    {
        restored = saver.restoreLayout(layout);
    }
    catch (const std::exception& thrown)
    {
        LOG_WARNING("The dock library gave up on a saved layout: {}", thrown.what());
    }
    catch (...)
    {
        LOG_WARNING("The dock library gave up on a saved layout");
    }
    KDDockWidgets::Config::self().setDockWidgetFactoryFunc(nullptr);
    state.resolver = nullptr;

    for (const QPointer<KDDockWidgets::QtWidgets::DockWidget>& widget : kept)
    {
        if (!widget.isNull())
        {
            widget->setOptions(widget->options() | KDDockWidgets::DockWidgetOption_DeleteOnClose);
        }
    }
    return restored;
}

KDDockWidgets::QtWidgets::MainWindow* DockHooks::mainWindowHolding(const QWidget* widget)
{
    for (const QWidget* current = widget; current != nullptr; current = current->parentWidget())
    {
        if (auto* const mainWindow = qobject_cast<KDDockWidgets::QtWidgets::MainWindow*>(const_cast<QWidget*>(current)))
        {
            return mainWindow;
        }
        if (current->isWindow())
        {
            return nullptr;
        }
    }
    return nullptr;
}

} // namespace an::ui::shell
