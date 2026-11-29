// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "AfterNightControlsExport.h"

#include <QObject>
#include <QFileInfo>
#include <QImage>
#include <QPixmap>
#include <QSet>
#include <QSize>
#include <QString>
#include <QStringList>
#include <verdigris/wobjectdefs.h>

#include <deque>
#include <functional>

class DashboardThumbnailCache;

namespace an::ui
{

/// Finds the recent file Home features - the pinned one, else the most recent - and its picture and description. What
/// it reads of the person's files - whether a candidate is there, its thumbnail, its header, its picture - it reads on
/// the thread pool, one candidate after another, so a file on a drive that does not answer holds up no window; the GUI
/// thread only takes each candidate's thumbnail path and the picture the cache already holds.
class AFTERNIGHTCONTROLS_API FeaturedFilePresenter : public QObject
{
    W_OBJECT(FeaturedFilePresenter)

public:
    using ThumbnailPathResolver = std::function<QString(const QString&)>;

    /// Whether a recent file is there to be featured. Called on the thread pool.
    using FileCheck = std::function<bool(const QString& path)>;

    explicit FeaturedFilePresenter(QObject* parent = nullptr);
    ~FeaturedFilePresenter() override = default;

    void setRecentFilePaths(const std::deque<QString>& recentFilePaths);
    void setPinnedHeroFilePath(const QString& pinnedHeroFilePath);
    [[nodiscard]] QString pinnedHeroFilePath() const;

    void setThumbnailPathResolver(ThumbnailPathResolver thumbnailPathResolver);
    void setThumbnailCache(DashboardThumbnailCache* thumbnailCache);
    void setThumbnailCacheTileSize(int tileSize);
    void setPreferredDecodeSize(const QSize& preferredDecodeSize);

    /// States what tells whether a recent file is there; whether it exists as a file when none is stated.
    void setFileCheck(FileCheck fileCheck);

    /// Looks for the file to feature again: `featuredFileReady` or `noFeaturedFileAvailable` follows on the GUI
    /// thread once the candidates are read, and a refresh asked for meanwhile supersedes this one.
    void refresh();

    /// A file's description: its target, date, filter, exposure, camera and telescope where its header states them,
    /// and its format, size and last change. Reads the file's header in the session the context lends, as background
    /// work. Thread-safe; the presenter calls it on the thread pool.
    [[nodiscard]] static QString metadataTextForFile(const QString& filePath, const QSize& sourceSize);

signals:
    void featuredFileReady(const QString& filePath, const QString& displayName, const QString& metadataText,
                           const QPixmap& backgroundPixmap, bool pinned)
        W_SIGNAL(featuredFileReady, filePath, displayName, metadataText, backgroundPixmap, pinned);
    void noFeaturedFileAvailable() W_SIGNAL(noFeaturedFileAvailable);

    /// What the thread pool found: the candidate to feature, with its picture and its description; none found when
    /// no candidate served.
    struct FeaturedRead
    {
        bool found = false;
        QString filePath;
        QString displayName;
        QString metadataText;
        QImage picture;
        QSize sourceSize;
        bool pinned = false;

        /// Whether the picture was decoded by this read, not taken from the cache; then its thumbnail's last change.
        bool decoded = false;
        qint64 thumbnailLastModifiedMs = 0;
    };

private:
    [[nodiscard]] QStringList buildCandidateOrder() const;
    [[nodiscard]] QString thumbnailPathFor(const QString& filePath) const;
    void readCandidates(const QStringList& candidateOrder, quint64 requestGeneration);
    void landRead(const FeaturedRead& read, quint64 requestGeneration);

    [[nodiscard]] static QString formatRelativeEditTime(const QFileInfo& fileInfo);

    std::deque<QString> m_RecentFilePaths;
    QSet<QString> m_NormalizedRecentSet;
    QString m_PinnedHeroFilePath;
    ThumbnailPathResolver m_ThumbnailPathResolver;
    FileCheck m_FileCheck;
    DashboardThumbnailCache* m_ThumbnailCache = nullptr;
    int m_ThumbnailCacheTileSize = 300;
    QSize m_PreferredDecodeSize = QSize(1200, 260);
    quint64 m_RequestGeneration = 0;
};

} // namespace an::ui
