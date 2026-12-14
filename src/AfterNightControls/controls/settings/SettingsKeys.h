// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

namespace SettingsKeys
{

// ═══════════════════════════════════════════════════════════════
// General Settings
// ═══════════════════════════════════════════════════════════════
inline constexpr auto GENERAL_LANGUAGE = "general/language";
inline constexpr auto GENERAL_DEFAULT_SAVE_FORMAT = "general/defaultSaveFormat";
inline constexpr auto GENERAL_RECENT_FILES_LIMIT = "general/recentFilesLimit";
inline constexpr auto GENERAL_RECENT_PROCESSES_LIMIT = "general/recentProcessesLimit";
inline constexpr auto GENERAL_CONFIRM_CLOSE_UNSAVED = "general/confirmCloseUnsaved";
inline constexpr auto GENERAL_TEMP_FILES_LOCATION = "general/tempFilesLocation";
inline constexpr auto GENERAL_CLEAR_TEMP_ON_EXIT = "general/clearTempOnExit";
inline constexpr auto GENERAL_CHECK_APP_UPDATES_ON_STARTUP = "general/checkAppUpdatesOnStartup";
inline constexpr auto GENERAL_CHECK_EXTENSION_UPDATES_ON_STARTUP = "general/checkExtensionUpdatesOnStartup";

// ═══════════════════════════════════════════════════════════════
// Raw Image Settings
// ═══════════════════════════════════════════════════════════════
inline constexpr auto RAW_WHITE_BALANCE_MODE = "raw/whiteBalanceMode";
inline constexpr auto RAW_CUSTOM_WB_R = "raw/customWbR";
inline constexpr auto RAW_CUSTOM_WB_G = "raw/customWbG";
inline constexpr auto RAW_CUSTOM_WB_B = "raw/customWbB";
inline constexpr auto RAW_AUTO_ROTATE = "raw/autoRotate";
inline constexpr auto RAW_DEMOSAIC_ALGORITHM = "raw/demosaicAlgorithm";

// ═══════════════════════════════════════════════════════════════
// External Tools Settings
// ═══════════════════════════════════════════════════════════════
inline constexpr auto TOOLS_STARNET_PATH = "tools/starnetPath";
inline constexpr auto TOOLS_DEEPSNR_PATH = "tools/deepsnrPath";
inline constexpr auto TOOLS_ASTAP_PATH = "tools/astapPath";
inline constexpr auto TOOLS_ASTROMETRY_LOCAL_PATH = "tools/astrometryLocalPath";
inline constexpr auto TOOLS_ASTROMETRY_API_KEY = "tools/astrometryApiKey";

// ═══════════════════════════════════════════════════════════════
// Processing Settings
// ═══════════════════════════════════════════════════════════════
inline constexpr auto PROCESSING_MAX_THREADS_BATCH = "processing/maxThreadsBatch";
inline constexpr auto PROCESSING_MAX_THREADS_PREVIEW = "processing/maxThreadsPreview";
inline constexpr auto PROCESSING_GPU_ENABLED = "processing/gpuEnabled";
inline constexpr auto PROCESSING_PREFERRED_GPU = "processing/preferredGpu";
inline constexpr auto PROCESSING_MEMORY_LIMIT_MB = "processing/memoryLimitMb";
inline constexpr auto PROCESSING_PREVIEW_FRAME_RATE = "processing/previewFrameRate";

// ═══════════════════════════════════════════════════════════════
// Interface Settings
// ═══════════════════════════════════════════════════════════════
inline constexpr auto INTERFACE_THEME = "interface/theme";
inline constexpr auto INTERFACE_MATERIAL_BACKDROP_MODE = "interface/materialBackdropMode";
inline constexpr auto INTERFACE_THEME_CONTRAST_PROFILE = "interface/themeContrastProfile";
inline constexpr auto INTERFACE_THEME_ACCENT_FAMILY = "interface/themeAccentFamily";
inline constexpr auto INTERFACE_THEME_SURFACE_TINT_FAMILY = "interface/themeSurfaceTintFamily";
inline constexpr auto INTERFACE_THEME_TINT_STRENGTH = "interface/themeTintStrength";
inline constexpr auto INTERFACE_DENSITY = "interface/density";
// The colour preset the accent, the tint and the strength were chosen as; read at start, it puts its three parts in
// force. Absent, the parts stored are kept as they are.
inline constexpr auto INTERFACE_THEME_PRESET = "interface/themePreset";
// Whether the application starts in Night, which is otherwise off at every start and never kept.
inline constexpr auto INTERFACE_START_IN_NIGHT = "interface/startInNight";
// Whether a shell whose menu bar shows on Alt keeps it shown.
inline constexpr auto INTERFACE_ALWAYS_SHOW_MENU_BAR = "interface/alwaysShowMenuBar";
// Whether a shell's Session Console drawer is open, how high it is, and whether the console is in a window of its own.
inline constexpr auto INTERFACE_CONSOLE_DRAWER_OPEN = "interface/consoleDrawerOpen";
inline constexpr auto INTERFACE_CONSOLE_DRAWER_HEIGHT = "interface/consoleDrawerHeight";
inline constexpr auto INTERFACE_CONSOLE_FLOATING = "interface/consoleFloating";
inline constexpr auto INTERFACE_ZOOM_SENSITIVITY = "interface/zoomSensitivity";
inline constexpr auto INTERFACE_ZOOM_REQUIRES_CTRL = "interface/zoomRequiresCtrl";
inline constexpr auto INTERFACE_LOCK_LAYOUT_BY_DEFAULT = "interface/lockLayoutByDefault";
inline constexpr auto INTERFACE_REMEMBER_WINDOW_SIZE = "interface/rememberWindowSize";
inline constexpr auto INTERFACE_WINDOW_GEOMETRY_X = "interface/windowGeometryX";
inline constexpr auto INTERFACE_WINDOW_GEOMETRY_Y = "interface/windowGeometryY";
inline constexpr auto INTERFACE_WINDOW_GEOMETRY_WIDTH = "interface/windowGeometryWidth";
inline constexpr auto INTERFACE_WINDOW_GEOMETRY_HEIGHT = "interface/windowGeometryHeight";
inline constexpr auto INTERFACE_WINDOW_MAXIMIZED = "interface/windowMaximized";
inline constexpr auto INTERFACE_DASHBOARD_SETTINGS_SCHEMA_VERSION = "interface/dashboardSettingsSchemaVersion";
inline constexpr auto INTERFACE_DASHBOARD_ACTION_ORDER = "interface/dashboardActionOrder";
inline constexpr auto INTERFACE_DASHBOARD_HIDDEN_ACTIONS = "interface/dashboardHiddenActions";
inline constexpr auto INTERFACE_DASHBOARD_PINNED_RECENTS = "interface/dashboardPinnedRecents";
inline constexpr auto INTERFACE_DASHBOARD_PINNED_HERO_FILE = "interface/dashboardPinnedHeroFile";
inline constexpr auto INTERFACE_DASHBOARD_RECENT_SORT_MODE = "interface/dashboardRecentSortMode";
inline constexpr auto INTERFACE_DASHBOARD_RECENT_SEARCH_TEXT = "interface/dashboardRecentSearchText";
/// How Home shows the recent files: `grid` or `list`.
inline constexpr auto INTERFACE_DASHBOARD_RECENT_ARRANGEMENT = "interface/dashboardRecentArrangement";
inline constexpr auto INTERFACE_DASHBOARD_LAST_ACTION = "interface/dashboardLastAction";
inline constexpr auto INTERFACE_RECENT_PROCESS_IDS = "interface/recentProcessIds";
inline constexpr auto INTERFACE_FAVORITE_PROCESS_IDS = "interface/favoriteProcessIds";
inline constexpr auto INTERFACE_ANIMATIONS_ENABLED = "interface/animationsEnabled";
inline constexpr auto INTERFACE_USE_SYSTEM_FILE_BROWSER = "interface/useSystemFileBrowser";
// The shell the application starts with, by its id; read at start, so a change takes effect at the next one.
inline constexpr auto INTERFACE_SHELL = "interface/shell";
// The commands the command palette ran last, most recent first, one id a line: no more than twenty.
inline constexpr auto INTERFACE_PALETTE_RECENT_COMMANDS = "interface/paletteRecentCommands";
// The readout's cards the person folded, by name, comma separated ("statistics,image"); absent until a card is folded
// or opened, and then the Image card starts folded only in a short window.
inline constexpr auto INTERFACE_READOUT_CARDS = "interface/readoutCards";
// Whether the readout column is collapsed to its button.
inline constexpr auto INTERFACE_READOUT_COLLAPSED = "interface/readoutCollapsed";

// ═══════════════════════════════════════════════════════════════
// Projects and the history
// ═══════════════════════════════════════════════════════════════
// The folder a new project is offered in.
inline constexpr auto PROJECTS_DEFAULT_LOCATION = "projects/defaultLocation";
// Whether an integration job run with no project open makes one in its output folder.
inline constexpr auto PROJECTS_CREATE_FOR_INTEGRATION_JOBS = "projects/createForIntegrationJobs";
// Whether the project used last is opened as the application starts.
inline constexpr auto PROJECTS_OPEN_LAST_ON_STARTUP = "projects/openLastOnStartup";
// The projects used last, most recent first: a JSON array of each one's folder and the name it was opened under.
inline constexpr auto PROJECTS_RECENT = "projects/recent";
// The folder of the project used last.
inline constexpr auto PROJECTS_LAST = "projects/last";
// The folder of the project a start is opening by itself, kept until that opening has ended: a start that finds it
// naming the last project does not open the project by itself again.
inline constexpr auto PROJECTS_STARTING = "projects/starting";
// How a history step's samples are compressed: `lz4`, `none` or `zstd`; a new project starts from it.
inline constexpr auto HISTORY_COMPRESSION = "history/compression";
// Above how many gigabytes of undo history a project asks to compact it: a whole number, at least one.
inline constexpr auto PROJECTS_COMPACT_ASK_THRESHOLD_GB = "projects/compactAskThresholdGb";

// ═══════════════════════════════════════════════════════════════
// Extensions
// ═══════════════════════════════════════════════════════════════
// The processes an extension contributed while it ran, under this prefix and the extension's id: the JSON array of its
// list as the application validated it, written by the application alone; absent when it contributed none.
inline constexpr auto EXTENSIONS_CONTRIBUTED_PROCESSES_PREFIX = "extensions/contributedProcesses/";

// ═══════════════════════════════════════════════════════════════
// Export Settings
// ═══════════════════════════════════════════════════════════════
inline constexpr auto EXPORT_TIFF_COMPRESSION = "export/tiffCompression";
inline constexpr auto EXPORT_XISF_COMPRESSION = "export/xisfCompression";
inline constexpr auto EXPORT_XISF_BYTE_SHUFFLE = "export/xisfByteShuffle";
inline constexpr auto EXPORT_XISF_CHECKSUM = "export/xisfChecksum";
inline constexpr auto EXPORT_JPEG_QUALITY = "export/jpegQuality";
inline constexpr auto EXPORT_PNG_COMPRESSION = "export/pngCompression";
inline constexpr auto EXPORT_FITS_FLOAT_FORMAT = "export/fitsFloatFormat";
inline constexpr auto EXPORT_EMBED_EXIF = "export/embedExif";
inline constexpr auto EXPORT_EMBED_HISTORY = "export/embedHistory";
inline constexpr auto EXPORT_DEFAULT_DIRECTORY = "export/defaultDirectory";

// ═══════════════════════════════════════════════════════════════
// Catalogs & Data Settings
// ═══════════════════════════════════════════════════════════════
inline constexpr auto CATALOGS_SPCC_CATALOG_DIRECTORY = "catalogs/spccCatalogDirectory";
inline constexpr auto CATALOGS_SPCC_CATALOG_PACK = "catalogs/spccCatalogPack";
inline constexpr auto CATALOGS_SPCC_REGIONAL_CACHE_REQUEST = "catalogs/spccRegionalCacheRequest";
inline constexpr auto CATALOGS_SPCC_RESPONSE_REPOSITORY_DIRECTORY = "catalogs/spccResponseRepositoryDirectory";
inline constexpr auto CATALOGS_SPCC_RESPONSE_PROFILE_MAPPINGS = "catalogs/spccResponseProfileMappings";

// ═══════════════════════════════════════════════════════════════
// Logging Settings
// Note: Logging settings are stored in a separate config file (logging.conf)
// that can be read before Qt initialization. These keys are kept for
// reference but should not be used with GlobalSettingsPersistence.
// ═══════════════════════════════════════════════════════════════
// inline constexpr auto LOGGING_DIRECTORY = "logging/directory";
// inline constexpr auto LOGGING_LEVEL = "logging/level";
// inline constexpr auto LOGGING_MAX_SIZE_MB = "logging/maxSizeMb";
// inline constexpr auto LOGGING_MAX_FILES = "logging/maxFiles";

// ═══════════════════════════════════════════════════════════════
// Plate Solving Settings (Future)
// ═══════════════════════════════════════════════════════════════
inline constexpr auto PLATESOLVE_DEFAULT_SOLVER = "platesolve/defaultSolver";
inline constexpr auto PLATESOLVE_SEARCH_RADIUS = "platesolve/searchRadius";
inline constexpr auto PLATESOLVE_DOWNSAMPLE = "platesolve/downsample";
inline constexpr auto PLATESOLVE_TIMEOUT = "platesolve/timeout";
inline constexpr auto PLATESOLVE_INDEX_PATH = "platesolve/indexPath";
inline constexpr auto PLATESOLVE_GAIA_CATALOG_DIRECTORY = "platesolve/gaiaCatalogDirectory";
inline constexpr auto PLATESOLVE_GAIA_CATALOG_PACK = "platesolve/gaiaCatalogPack";
inline constexpr auto PLATESOLVE_USE_HINTS = "platesolve/useHints";
inline constexpr auto PLATESOLVE_FOCAL_LENGTH_MM = "platesolve/focalLengthMm";
inline constexpr auto PLATESOLVE_PIXEL_SIZE_UM = "platesolve/pixelSizeUm";
inline constexpr auto PLATESOLVE_OBSERVER_LAT = "platesolve/observerLatitude";
inline constexpr auto PLATESOLVE_OBSERVER_LON = "platesolve/observerLongitude";
inline constexpr auto PLATESOLVE_RECENT_OBJECTS = "platesolve/recentObjects";
inline constexpr auto PLATESOLVE_ASTROMETRY_OVERLAY_ENABLED = "platesolve/astrometryOverlayEnabled";
inline constexpr auto PLATESOLVE_COORDINATE_GRID_ENABLED = "platesolve/coordinateGridEnabled";
inline constexpr auto PLATESOLVE_DISTORTION_MAP_ENABLED = "platesolve/distortionMapEnabled";
inline constexpr auto PLATESOLVE_DETECTED_STARS_ENABLED = "platesolve/detectedStarsEnabled";
inline constexpr auto PLATESOLVE_CATALOG_ANNOTATIONS_ENABLED = "platesolve/catalogAnnotationsEnabled";
inline constexpr auto PLATESOLVE_STAR_LABELS_ENABLED = "platesolve/starLabelsEnabled";
// The magnitude limit a view's annotations kept before they took a level of detail: read only to choose the level that
// names about as much, while no view choices are stored
inline constexpr auto PLATESOLVE_CATALOG_MAGNITUDE_LIMIT = "platesolve/catalogMagnitudeLimit";

// Annotate Image: every choice of an annotated picture but its title, as storedAnnotationSettings writes them
inline constexpr auto ANNOTATION_SETTINGS = "annotation/settings";

// A view's live annotations: the level of detail, the labels and the palette its menu chose, as
// storedAnnotationViewChoices writes them
inline constexpr auto ANNOTATION_VIEW_CHOICES = "annotation/view";

} // namespace SettingsKeys
