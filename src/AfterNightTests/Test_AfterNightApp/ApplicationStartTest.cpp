// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

// The application's start and end in their order: the stores open first, a shell is chosen among the registered ones -
// from the command line, the environment, the setting, or the default - the style is installed under the chosen
// shell's profile before the first widget, and the chosen shell is made over the core and built; the application shows
// it, and at its end asks it to keep its geometry before it goes with the session. Each case makes, starts and destroys
// a shell of its own: the Observatory shell, as the application registers it, or a recording shell that makes a plain
// window.

#include "app/ApplicationStart.h"
#include "core/ApplicationCore.h"
#include "core/ApplicationSession.h"
#include "core/IShell.h"
#include "core/ShellRegistry.h"
#include "core/ShellSelection.h"

#include "app/ExtensionThemeState.h"
#include "app/RuntimeStorageCoordinator.h"
#include "controls/GlobalSettingsPersistence.h"
#include "controls/IAppContext.h"
#include "controls/settings/SettingsKeys.h"
#include "fixtures/HeadlessQtFixture.h"
#include "fixtures/ScopedEnvVar.h"
#include "theme/AnDesignTokens.h"
#include "theme/AnProxyStyle.h"
#include "theme/ObservatoryDock.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QPalette>
#include <QProcessEnvironment>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QWidget>

#include <gtest/gtest.h>

#include <kddockwidgets/Config.h>

#include <memory>
#include <tuple>
#include <utility>

namespace
{

using an::ui::shell::ApplicationCore;
using an::ui::shell::IShell;
using an::ui::shell::IStatusDisplay;
using an::ui::shell::IViewHost;
using an::ui::shell::ShellChoiceSource;
using an::ui::shell::ShellDescriptor;
using an::ui::shell::ShellRegistry;

/// A shell that makes a plain window and records, in the log it is given, what the application asks of it.
class RecordingShell final : public IShell, public IViewHost, public IStatusDisplay
{
public:
    RecordingShell(QString id, QStringList& log) : m_id(std::move(id)), m_log(log)
    {
        m_log.append(m_id + QStringLiteral(" made"));
    }

    ~RecordingShell() override
    {
        m_log.append(m_id + QStringLiteral(" destroyed"));
    }

    RecordingShell(const RecordingShell&) = delete;
    RecordingShell& operator=(const RecordingShell&) = delete;

    void build() override
    {
        m_window = std::make_unique<QWidget>();
        m_log.append(m_id + QStringLiteral(" built"));
    }
    QWidget* mainWindow() override
    {
        return m_window.get();
    }
    IViewHost& viewHost() override
    {
        return *this;
    }
    IStatusDisplay& statusDisplay() override
    {
        return *this;
    }
    an::ui::IProcessPresenter* processPresenter() override
    {
        return nullptr;
    }
    void setSessionConsoleVisible(bool /*visible*/) override {}
    bool isSessionConsoleVisible() const override
    {
        return false;
    }
    void refreshTheme() override {}
    void showWithSavedGeometry() override
    {
        m_log.append(m_id + QStringLiteral(" shown"));
    }
    void saveGeometry() override
    {
        m_log.append(m_id + QStringLiteral(" saved its geometry"));
    }

    void place(ImageViewControl& /*view*/, const an::ui::shell::ViewPlacement& /*placement*/) override {}
    void activate(ImageViewControl& /*view*/) override {}
    void viewAdded(ImageViewControl& /*view*/, an::ui::shell::ViewOrigin /*origin*/) override {}
    void viewRemoved(ImageViewControl& /*view*/) override {}
    void viewRenamed(ImageViewControl& /*view*/, const std::string& /*previousName*/) override {}
    void maximize(ImageViewControl& /*view*/) override {}
    void restore(ImageViewControl& /*view*/) override {}
    bool isMaximizedViewActive() const override
    {
        return false;
    }
    an::ui::shell::DockTarget dockTarget(const ImageViewControl* /*view*/) override
    {
        return {};
    }
    void showHome() override {}
    void showViews() override {}

    void showImageInfo(ImageViewControl* /*view*/) override {}
    void showZoom(ImageViewControl* /*view*/) override {}
    void showCelestialCoordinates(double /*raDegrees*/, double /*decDegrees*/) override {}
    void clearCelestialCoordinates() override {}
    void clearImageInfo() override {}

private:
    QString m_id;
    QStringList& m_log;
    std::unique_ptr<QWidget> m_window;
};

/// A profile no shell of the product names - one exists - so that the style step is seen to be handed the chosen
/// shell's, not the profile there is.
constexpr auto kAnotherProfile = static_cast<an::ui::StyleProfile>(42);

ShellDescriptor recordingDescriptor(const QString& id, QStringList& log,
                                    const an::ui::StyleProfile profile = an::ui::StyleProfile::Observatory)
{
    return ShellDescriptor{
        .id = id,
        .displayName = id,
        .styleProfile = profile,
        .create = [id, &log](ApplicationCore&) -> std::unique_ptr<IShell> {
            return std::make_unique<RecordingShell>(id, log);
        },
    };
}

/// Three recording shells: `first`, `observatory` - the default - and `second`.
ShellRegistry recordingShells(QStringList& log)
{
    ShellRegistry registry;
    EXPECT_TRUE(registry.add(recordingDescriptor(QStringLiteral("first"), log)));
    EXPECT_TRUE(registry.add(recordingDescriptor(QStringLiteral("observatory"), log)));
    EXPECT_TRUE(registry.add(recordingDescriptor(QStringLiteral("second"), log, kAnotherProfile)));
    return registry;
}

/// What the style step was handed, as the log reads it.
QString styledUnder(const an::ui::StyleProfile profile, const bool storesOpen)
{
    return QStringLiteral("styled %1%2")
        .arg(profile == kAnotherProfile ? QStringLiteral("another profile")
                                        : an::ui::extensions::styleProfileName(profile),
             storesOpen ? QStringLiteral(", the stores open") : QString());
}

/// The shells the application registers, as it registers them.
ShellRegistry applicationShells()
{
    ShellRegistry registry;
    an::ui::registerApplicationShells(registry);
    return registry;
}

} // namespace

// The stores open before anything else, because a shell is chosen from one of them; the style is installed next, before
// the first widget exists, under the profile the Observatory shell names; and the shell's window is made last, over the
// core, and readied with the session.
TEST(ApplicationStart, TheStoresOpenBeforeTheStyleAndTheFirstWidget)
{
    ASSERT_EQ(an::ui::appContext(), nullptr);

    an::ui::ApplicationSession session;
    ApplicationCore core;
    core.setApplicationSession(&session);
    const ShellRegistry registry = applicationShells();
    ASSERT_FALSE(core.storesOpen());
    const qsizetype widgetsBefore = QApplication::allWidgets().size();
    int styled = 0;
    bool storesOpenWhenStyled = false;
    qsizetype widgetsWhenStyled = -1;
    QString profileWhenStyled;

    an::ui::StartedApplication started = an::ui::startApplication(
        core, registry, {QStringLiteral("AfterNight")}, QProcessEnvironment(), [&](const an::ui::StyleProfile profile) {
            ++styled;
            storesOpenWhenStyled = core.storesOpen();
            widgetsWhenStyled = QApplication::allWidgets().size();
            profileWhenStyled = styledUnder(profile, false);
        });

    ASSERT_NE(started.shell, nullptr);
    QWidget* const window = started.shell->mainWindow();
    ASSERT_NE(window, nullptr);
    EXPECT_EQ(styled, 1);
    EXPECT_EQ(profileWhenStyled, QStringLiteral("styled observatory"));
    EXPECT_TRUE(storesOpenWhenStyled) << "the style was installed before the stores were open";
    EXPECT_EQ(widgetsWhenStyled, widgetsBefore) << "a widget was made before the style was installed";
    EXPECT_TRUE(session.isOpen());
    ASSERT_NE(an::ui::appContext(), nullptr);
    EXPECT_EQ(an::ui::appContext()->getMainWindow(), window);
    EXPECT_EQ(an::ui::appContext()->getEngineSessionProvider(), &session);

    ASSERT_TRUE(window->close());
    const an::Status shut = an::ui::stopApplication(std::move(started.shell), session);
    EXPECT_TRUE(shut.ok()) << shut.message();
    EXPECT_EQ(an::ui::appContext(), nullptr);
}

// The shell the command line names is made and built - after the stores, and after the style installed under the
// profile that shell names - shown, asked at the end to keep its geometry, and destroyed before the session is shut
// down; the other registered shells are never made.
TEST(ApplicationStart, StartsTheChosenShell)
{
    QStringList log;
    const ShellRegistry registry = recordingShells(log);
    an::ui::ApplicationSession session;
    ApplicationCore core;
    core.setApplicationSession(&session);

    an::ui::StartedApplication started = an::ui::startApplication(
        core, registry, {QStringLiteral("AfterNight"), QStringLiteral("--shell=second")}, QProcessEnvironment(),
        [&](const an::ui::StyleProfile profile) { log.append(styledUnder(profile, core.storesOpen())); });

    ASSERT_NE(started.shell, nullptr);
    ASSERT_NE(started.choice.descriptor, nullptr);
    EXPECT_EQ(started.choice.descriptor->id, QStringLiteral("second"));
    EXPECT_EQ(started.choice.source, ShellChoiceSource::CommandLine);

    an::ui::showApplication(*started.shell);
    const an::Status shut = an::ui::stopApplication(std::move(started.shell), session);

    EXPECT_TRUE(shut.ok()) << shut.message();
    EXPECT_EQ(started.choice.styleProfile, kAnotherProfile) << "the style step was not handed the chosen shell's";
    EXPECT_EQ(log,
              (QStringList{QStringLiteral("styled another profile, the stores open"), QStringLiteral("second made"),
                           QStringLiteral("second built"), QStringLiteral("second shown"),
                           QStringLiteral("second saved its geometry"), QStringLiteral("second destroyed")}))
        << log.join(QStringLiteral(", ")).toStdString();
}

// The dock library is given the Observatory profile's separator, two pixels, once the profile is in force and before
// the shell is made, whatever it held before.
TEST(ApplicationStart, TheDockLibraryTakesTheSeparatorOfTheProfile)
{
    QStringList log;
    const ShellRegistry registry = recordingShells(log);
    an::ui::ApplicationSession session;
    ApplicationCore core;
    core.setApplicationSession(&session);
    // The library's own thickness, as a process that has not started holds it.
    constexpr int kLibrarySeparator = 5;
    KDDockWidgets::Config::self().setSeparatorThickness(kLibrarySeparator);
    int whenMade = -1;
    ShellRegistry watched;
    ShellDescriptor second = *registry.find(QStringLiteral("second"));
    second.create = [&whenMade, made = second.create](ApplicationCore& given) {
        whenMade = KDDockWidgets::Config::self().separatorThickness();
        return made(given);
    };
    ASSERT_TRUE(watched.add(std::move(second)));

    an::ui::StartedApplication started = an::ui::startApplication(
        core, watched, {QStringLiteral("AfterNight"), QStringLiteral("--shell=second")}, QProcessEnvironment(), {});

    EXPECT_EQ(whenMade, an::ui::kObservatoryDockSeparator) << "the shell was made before the separator was given";
    EXPECT_EQ(KDDockWidgets::Config::self().separatorThickness(), an::ui::kObservatoryDockSeparator);
    EXPECT_TRUE(an::ui::stopApplication(std::move(started.shell), session).ok());
}

// The theme is read from the settings store as the shell starts; the tint strength among it, which the Observatory
// profile blends the surfaces' tint by.
TEST(ApplicationStart, TheTintStrengthIsReadFromTheSettingsStore)
{
    ASSERT_EQ(an::ui::themeTintStrength(), an::ui::ThemeTintStrength::Balanced);
    an::ui::ApplicationSession session;
    ApplicationCore core;
    core.setApplicationSession(&session);
    const ShellRegistry registry = applicationShells();
    core.openStores();
    ASSERT_NE(core.globalSettingsStore(), nullptr);
    const QString key = QString::fromLatin1(SettingsKeys::INTERFACE_THEME_TINT_STRENGTH);
    ASSERT_TRUE(core.globalSettingsStore()->upsert(key, QStringLiteral("strong")));

    an::ui::StartedApplication started =
        an::ui::startApplication(core, registry, {QStringLiteral("AfterNight")}, QProcessEnvironment(), {});

    EXPECT_EQ(an::ui::themeTintStrength(), an::ui::ThemeTintStrength::Strong);

    // The setting and the strength are taken back, so no case after this one starts from them; the stores close with
    // the application.
    EXPECT_TRUE(core.globalSettingsStore()->remove(key));
    an::ui::setThemeTintStrength(an::ui::ThemeTintStrength::Balanced);
    ASSERT_NE(started.shell, nullptr);
    ASSERT_TRUE(started.shell->mainWindow()->close());
    EXPECT_TRUE(an::ui::stopApplication(std::move(started.shell), session).ok());
}

// The shell starts in the density the settings store names, read with the rest of the theme: the controls are the
// density's height and the application's font is its body size. Changed and started again, it starts in the other.
TEST(ApplicationStart, TheShellStartsInTheDensityTheSettingsStoreNames)
{
    ASSERT_EQ(an::ui::themeDensity(), an::ui::ThemeDensity::Compact);
    const QPalette paletteBefore = QApplication::palette();
    const QFont fontBefore = QApplication::font();

    for (const auto& [setting, density, control, bodyPixels] :
         {std::tuple{QStringLiteral("comfortable"), an::ui::ThemeDensity::Comfortable, 36, 14},
          std::tuple{QStringLiteral("compact"), an::ui::ThemeDensity::Compact, 32, 13}})
    {
        SCOPED_TRACE(setting.toStdString());
        an::ui::ApplicationSession session;
        ApplicationCore core;
        core.setApplicationSession(&session);
        const ShellRegistry registry = applicationShells();
        core.openStores();
        ASSERT_NE(core.globalSettingsStore(), nullptr);
        const QString key = QString::fromLatin1(SettingsKeys::INTERFACE_DENSITY);
        ASSERT_TRUE(core.globalSettingsStore()->upsert(key, setting));

        an::ui::StartedApplication started =
            an::ui::startApplication(core, registry, {QStringLiteral("AfterNight")}, QProcessEnvironment(),
                                     [](const an::ui::StyleProfile /*profile*/) {
                                         // The application's step: the proxy style sets the font from the tokens.
                                         (void)an::ui::installAnProxyStyle();
                                     });

        ASSERT_NE(started.shell, nullptr);
        EXPECT_EQ(an::ui::themeDensity(), density);
        EXPECT_EQ(an::ui::tokens().metrics.control, control);
        const QFont font = QApplication::font();
        EXPECT_EQ(qRound(font.pointSizeF() * 96.0 / 72.0), bodyPixels);

        EXPECT_TRUE(core.globalSettingsStore()->remove(key));
        an::ui::setThemeDensity(an::ui::ThemeDensity::Compact);
        ASSERT_TRUE(started.shell->mainWindow()->close());
        EXPECT_TRUE(an::ui::stopApplication(std::move(started.shell), session).ok());

        // The process's style, palette and font as they were: the proxy style goes with the style it replaced.
        QApplication* const application = qobject_cast<QApplication*>(QCoreApplication::instance());
        ASSERT_NE(application, nullptr);
        an::tests::fixtures::applyFusionStyle(*application);
        an::ui::registerInstalledAnProxyStyle(nullptr);
        QApplication::setPalette(paletteBefore);
        QApplication::setFont(fontBefore);
    }
}

// The colour preset the settings store names is put in force as the shell starts: its accent, tint and strength,
// whatever the store holds of them.
TEST(ApplicationStart, ThePresetIsReadFromTheSettingsStore)
{
    ASSERT_EQ(an::ui::themePreset(), an::ui::ThemePreset::SlateBlue);
    an::ui::ApplicationSession session;
    ApplicationCore core;
    core.setApplicationSession(&session);
    const ShellRegistry registry = applicationShells();
    core.openStores();
    ASSERT_NE(core.globalSettingsStore(), nullptr);
    const QString key = QString::fromLatin1(SettingsKeys::INTERFACE_THEME_PRESET);
    ASSERT_TRUE(core.globalSettingsStore()->upsert(key, QStringLiteral("nebula")));

    an::ui::StartedApplication started =
        an::ui::startApplication(core, registry, {QStringLiteral("AfterNight")}, QProcessEnvironment(), {});

    EXPECT_EQ(an::ui::themePreset(), an::ui::ThemePreset::Nebula);
    EXPECT_EQ(an::ui::themeAccentFamily(), an::ui::ThemeAccentFamily::Rose);
    EXPECT_EQ(an::ui::themeSurfaceTintFamily(), an::ui::ThemeSurfaceTintFamily::Amethyst);
    EXPECT_EQ(an::ui::themeTintStrength(), an::ui::ThemeTintStrength::Balanced);

    EXPECT_TRUE(core.globalSettingsStore()->remove(key));
    an::ui::applyThemePreset(an::ui::ThemePreset::SlateBlue);
    ASSERT_NE(started.shell, nullptr);
    ASSERT_TRUE(started.shell->mainWindow()->close());
    EXPECT_TRUE(an::ui::stopApplication(std::move(started.shell), session).ok());
}

// The settings of an earlier version name no preset: the accent and the tint they hold are kept as they are, and the
// preset is the one they make - here none, so Custom.
TEST(ApplicationStart, AnEarlierVersionsAccentAndTintAreKept)
{
    an::ui::ApplicationSession session;
    ApplicationCore core;
    core.setApplicationSession(&session);
    const ShellRegistry registry = applicationShells();
    core.openStores();
    ASSERT_NE(core.globalSettingsStore(), nullptr);
    const QString accent = QString::fromLatin1(SettingsKeys::INTERFACE_THEME_ACCENT_FAMILY);
    const QString tint = QString::fromLatin1(SettingsKeys::INTERFACE_THEME_SURFACE_TINT_FAMILY);
    ASSERT_TRUE(core.globalSettingsStore()->upsert(accent, QStringLiteral("amber")));
    ASSERT_TRUE(core.globalSettingsStore()->upsert(tint, QStringLiteral("ocean")));

    an::ui::StartedApplication started =
        an::ui::startApplication(core, registry, {QStringLiteral("AfterNight")}, QProcessEnvironment(), {});

    EXPECT_EQ(an::ui::themeAccentFamily(), an::ui::ThemeAccentFamily::Amber);
    EXPECT_EQ(an::ui::themeSurfaceTintFamily(), an::ui::ThemeSurfaceTintFamily::Ocean);
    EXPECT_EQ(an::ui::themePreset(), an::ui::ThemePreset::Custom)
        << "the Observatory preset's Strong strength is not an earlier version's";

    EXPECT_TRUE(core.globalSettingsStore()->remove(accent));
    EXPECT_TRUE(core.globalSettingsStore()->remove(tint));
    an::ui::applyThemePreset(an::ui::ThemePreset::SlateBlue);
    ASSERT_NE(started.shell, nullptr);
    ASSERT_TRUE(started.shell->mainWindow()->close());
    EXPECT_TRUE(an::ui::stopApplication(std::move(started.shell), session).ok());
}

// The theme's parts stored are the person's own and win over a preset stored beside them, which fills only the parts
// stored nowhere: an earlier version's Teal and Mint, imported with a file that named Slate Blue, stay Teal and Mint.
TEST(ApplicationStart, TheStoredPartsWinOverAPresetStoredBesideThem)
{
    an::ui::ApplicationSession session;
    ApplicationCore core;
    core.setApplicationSession(&session);
    const ShellRegistry registry = applicationShells();
    core.openStores();
    ASSERT_NE(core.globalSettingsStore(), nullptr);
    const QString accent = QString::fromLatin1(SettingsKeys::INTERFACE_THEME_ACCENT_FAMILY);
    const QString tint = QString::fromLatin1(SettingsKeys::INTERFACE_THEME_SURFACE_TINT_FAMILY);
    const QString preset = QString::fromLatin1(SettingsKeys::INTERFACE_THEME_PRESET);
    ASSERT_TRUE(core.globalSettingsStore()->upsert(accent, QStringLiteral("teal")));
    ASSERT_TRUE(core.globalSettingsStore()->upsert(tint, QStringLiteral("mint")));
    ASSERT_TRUE(core.globalSettingsStore()->upsert(preset, QStringLiteral("slate")));

    an::ui::StartedApplication started =
        an::ui::startApplication(core, registry, {QStringLiteral("AfterNight")}, QProcessEnvironment(), {});

    EXPECT_EQ(an::ui::themeAccentFamily(), an::ui::ThemeAccentFamily::Teal) << "the preset replaced the accent stored";
    EXPECT_EQ(an::ui::themeSurfaceTintFamily(), an::ui::ThemeSurfaceTintFamily::Mint)
        << "the preset replaced the tint stored";

    EXPECT_TRUE(core.globalSettingsStore()->remove(accent));
    EXPECT_TRUE(core.globalSettingsStore()->remove(tint));
    EXPECT_TRUE(core.globalSettingsStore()->remove(preset));
    an::ui::applyThemePreset(an::ui::ThemePreset::SlateBlue);
    ASSERT_NE(started.shell, nullptr);
    ASSERT_TRUE(started.shell->mainWindow()->close());
    EXPECT_TRUE(an::ui::stopApplication(std::move(started.shell), session).ok());
}

/// The first file of that path at or above the working directory or the executable's; empty when there is none.
QString fileAbove(const QString& path)
{
    for (const QString& seed : {QDir::currentPath(), QCoreApplication::applicationDirPath()})
    {
        QDir folder(seed);
        do
        {
            if (QFileInfo(folder.filePath(path)).isFile())
            {
                return folder.filePath(path);
            }
        } while (folder.cdUp());
    }
    return {};
}

/// Names `folder` the temporary folder in the settings store at `databasePath`, through a connection of its own that is
/// gone again when this returns: true when the store's one row of it was written.
bool nameTheTemporaryFolder(const QString& databasePath, const QString& folder)
{
    bool written = false;
    const QString connection = QStringLiteral("application_start_temporary_folder");
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
        db.setDatabaseName(databasePath);
        if (db.open())
        {
            QSqlQuery update(db);
            written =
                update.prepare(QStringLiteral("UPDATE global_settings SET setting_value = ? WHERE setting_key = ?"));
            update.addBindValue(folder);
            update.addBindValue(QString::fromLatin1(SettingsKeys::GENERAL_TEMP_FILES_LOCATION));
            written = written && update.exec() && update.numRowsAffected() == 1;
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(connection);
    return written;
}

// The settings store AfterNight 1.1.0 wrote starts this version, as a person who updates starts it: the store is not
// set aside, and the theme, the contrast, the accent and the tint they chose are in force, Compact the density and the
// Observatory the shell, which 1.1 stored none of. Test_Persistence holds the store's every key; this starts the
// application over it. The one key changed in the copy is the temporary folder: 1.1 stored the folder of the host it
// was recorded on, which the application makes as it opens the stores - on Windows a folder of another drive, elsewhere
// a path under the working directory - so the copy names one inside the case's root, and nothing is written outside it.
TEST(ApplicationStart, AStoreAfterNight1_1WroteStartsTheApplicationWithItsChoices)
{
    const QString recorded =
        fileAbove(QStringLiteral("src/AfterNightTests/fixtures/common/settings/afternight-1.1.0.db"));
    ASSERT_FALSE(recorded.isEmpty()) << "the recorded store is not above the executable or the working directory";
    QTemporaryDir root;
    ASSERT_TRUE(root.isValid());
    const QString store = QDir(root.path()).filePath(QStringLiteral("afternight_data.db"));
    ASSERT_TRUE(QFile::copy(recorded, store));
    ASSERT_TRUE(QFile::setPermissions(store, QFile::ReadOwner | QFile::WriteOwner));
    ASSERT_TRUE(nameTheTemporaryFolder(store, QDir(root.path()).filePath(QStringLiteral("temp"))))
        << "the copy of the 1.1 store holds no temporary folder to move";
    const TestHelpers::ScopedEnvVar storage("AFTERNIGHT_TEST_STORAGE_ROOT", root.path().toUtf8().constData());

    {
        an::ui::ApplicationSession session;
        ApplicationCore core;
        core.setApplicationSession(&session);
        const ShellRegistry registry = applicationShells();
        core.openStores();
        ASSERT_NE(core.globalSettingsStore(), nullptr) << "the 1.1 store did not open";
        const QString temporary = QDir::cleanPath(core.runtimeStorage().getTempDirPath());
        EXPECT_TRUE(temporary.startsWith(QDir::cleanPath(root.path()) + QLatin1Char('/')))
            << "the session's temporary folder is outside the case's storage root: " << temporary.toStdString();

        an::ui::StartedApplication started =
            an::ui::startApplication(core, registry, {QStringLiteral("AfterNight")}, QProcessEnvironment(), {});
        ASSERT_NE(started.shell, nullptr);
        ASSERT_NE(started.choice.descriptor, nullptr);
        EXPECT_EQ(started.choice.descriptor->id, QStringLiteral("observatory"));
        EXPECT_EQ(an::ui::themePreference(), an::ui::ThemePreference::Light);
        EXPECT_EQ(an::ui::themeContrastProfile(), an::ui::ThemeContrastProfile::High);
        EXPECT_EQ(an::ui::themeAccentFamily(), an::ui::ThemeAccentFamily::Rose);
        EXPECT_EQ(an::ui::themeSurfaceTintFamily(), an::ui::ThemeSurfaceTintFamily::Amethyst);
        EXPECT_EQ(an::ui::themeTintStrength(), an::ui::ThemeTintStrength::Balanced);
        EXPECT_EQ(an::ui::themeDensity(), an::ui::ThemeDensity::Compact);
        EXPECT_EQ(core.globalSettingsStore()->selectOptional(QString::fromLatin1(SettingsKeys::INTERFACE_THEME)),
                  std::optional<QString>(QStringLiteral("light")))
            << "the store opened is not the one 1.1 wrote";

        an::ui::setThemePreference(an::ui::ThemePreference::System);
        an::ui::setThemeContrastProfile(an::ui::ThemeContrastProfile::Balanced);
        an::ui::applyThemePreset(an::ui::ThemePreset::SlateBlue);
        ASSERT_TRUE(started.shell->mainWindow()->close());
        EXPECT_TRUE(an::ui::stopApplication(std::move(started.shell), session).ok());
    }
}

// Night is off at a start unless the settings store asks to start in it.
TEST(ApplicationStart, NightIsSetAtStartOnlyWhenAskedFor)
{
    for (const bool asked : {false, true})
    {
        SCOPED_TRACE(asked ? "asked" : "not asked");
        an::ui::ApplicationSession session;
        ApplicationCore core;
        core.setApplicationSession(&session);
        const ShellRegistry registry = applicationShells();
        core.openStores();
        ASSERT_NE(core.globalSettingsStore(), nullptr);
        const QString key = QString::fromLatin1(SettingsKeys::INTERFACE_START_IN_NIGHT);
        if (asked)
        {
            ASSERT_TRUE(core.globalSettingsStore()->upsert(key, QStringLiteral("1")));
        }

        an::ui::StartedApplication started =
            an::ui::startApplication(core, registry, {QStringLiteral("AfterNight")}, QProcessEnvironment(), {});

        EXPECT_EQ(an::ui::nightModeSet(), asked);

        if (asked)
        {
            EXPECT_TRUE(core.globalSettingsStore()->remove(key));
        }
        an::ui::setNightMode(false);
        ASSERT_NE(started.shell, nullptr);
        ASSERT_TRUE(started.shell->mainWindow()->close());
        EXPECT_TRUE(an::ui::stopApplication(std::move(started.shell), session).ok());
    }
}

// With nothing on the command line or in the environment, the shell the settings store names is the one made.
TEST(ApplicationStart, ReadsTheShellFromTheSettingsStore)
{
    QStringList log;
    const ShellRegistry registry = recordingShells(log);
    an::ui::ApplicationSession session;
    ApplicationCore core;
    core.setApplicationSession(&session);
    core.openStores();
    ASSERT_NE(core.globalSettingsStore(), nullptr);
    ASSERT_TRUE(core.globalSettingsStore()->upsert(QString::fromLatin1(SettingsKeys::INTERFACE_SHELL),
                                                   QStringLiteral("second")));

    an::ui::StartedApplication started =
        an::ui::startApplication(core, registry, {QStringLiteral("AfterNight")}, QProcessEnvironment(), {});

    ASSERT_NE(started.choice.descriptor, nullptr);
    EXPECT_EQ(started.choice.descriptor->id, QStringLiteral("second"));
    EXPECT_EQ(started.choice.source, ShellChoiceSource::Setting);
    EXPECT_TRUE(log.contains(QStringLiteral("second built")));
    EXPECT_FALSE(log.contains(QStringLiteral("first made")));
    EXPECT_FALSE(log.contains(QStringLiteral("observatory made")));

    // The setting lasts: it is taken back, so no case after this one starts from it.
    ASSERT_TRUE(core.globalSettingsStore()->remove(QString::fromLatin1(SettingsKeys::INTERFACE_SHELL)));
    EXPECT_TRUE(an::ui::stopApplication(std::move(started.shell), session).ok());
}

// A shell no registered shell answers to is passed over with a warning, and the default is made: a mistyped option
// never stops the application from starting.
TEST(ApplicationStart, UnknownShellFallsBack)
{
    QStringList log;
    const ShellRegistry registry = recordingShells(log);
    an::ui::ApplicationSession session;
    ApplicationCore core;
    core.setApplicationSession(&session);

    an::ui::StartedApplication started = an::ui::startApplication(
        core, registry, {QStringLiteral("AfterNight"), QStringLiteral("--shell=nope")}, QProcessEnvironment(), {});

    ASSERT_NE(started.choice.descriptor, nullptr);
    EXPECT_EQ(started.choice.descriptor->id, QStringLiteral("observatory"));
    EXPECT_EQ(started.choice.source, ShellChoiceSource::Default);
    ASSERT_FALSE(started.choice.warnings.isEmpty());
    EXPECT_TRUE(started.choice.warnings.front().contains(QStringLiteral("nope")))
        << started.choice.warnings.join(QStringLiteral("; ")).toStdString();
    EXPECT_TRUE(log.contains(QStringLiteral("observatory built")));
    EXPECT_TRUE(an::ui::stopApplication(std::move(started.shell), session).ok());
}
