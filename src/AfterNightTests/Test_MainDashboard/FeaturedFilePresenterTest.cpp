// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The featured file's presenter: the picture it decodes for a recent file covers the size it is asked for, and what
/// it reads of the person's files it reads on the thread pool.

#include "controls/FeaturedFilePresenter.h"

#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QPixmap>
#include <QSemaphore>
#include <QSize>
#include <QTemporaryDir>
#include <QThread>
#include <QThreadPool>
#include <QtTest/QTest>

#include <gtest/gtest.h>

#include <atomic>

namespace
{

constexpr int kWaitMs = 2000;

/// A recent file: a few bytes under its name.
void createRecentSourceFile(const QString& filePath)
{
    QFile sourceFile(filePath);
    ASSERT_TRUE(sourceFile.open(QIODevice::WriteOnly));
    sourceFile.write("recent-source");
    sourceFile.close();
}

} // namespace

// A thumbnail larger than the size asked for is decoded to cover it: at least as wide and as tall.
TEST(FeaturedFilePresenterTest, DecodeProducesCoverSizedHeroPreview)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());

    const QString sourcePath = QDir(tempDir.path()).filePath(QStringLiteral("hero_source.fit"));
    createRecentSourceFile(sourcePath);

    const QString thumbnailPath = QDir(tempDir.path()).filePath(QStringLiteral("hero_thumbnail.jpg"));
    QImage thumbnail(1800, 1200, QImage::Format_RGB32);
    thumbnail.fill(QColor(80, 110, 180));
    ASSERT_TRUE(thumbnail.save(thumbnailPath, "JPG"));

    an::ui::FeaturedFilePresenter presenter;
    presenter.setRecentFilePaths({sourcePath});
    presenter.setThumbnailPathResolver([thumbnailPath](const QString&) { return thumbnailPath; });

    const QSize targetSize(1200, 360);
    presenter.setPreferredDecodeSize(targetSize);

    QPixmap decodedPreview;
    QObject::connect(&presenter, &an::ui::FeaturedFilePresenter::featuredFileReady,
                     [&decodedPreview](const QString&, const QString&, const QString&, const QPixmap& preview,
                                       const bool) { decodedPreview = preview; });

    presenter.refresh();

    ASSERT_TRUE(QTest::qWaitFor([&decodedPreview]() { return !decodedPreview.isNull(); }, kWaitMs))
        << "the presenter decoded no picture";
    EXPECT_GE(decodedPreview.width(), targetSize.width());
    EXPECT_GE(decodedPreview.height(), targetSize.height());
}

// A recent file on a drive that does not answer - a sleeping disk, a mapped drive out of reach - holds up no window:
// whether each candidate is there is asked on the thread pool, never on the GUI thread, and a refresh returns while
// the answer is still on its way. Once the drive answers, the file is featured.
TEST(FeaturedFilePresenterTest, AFileOnADriveThatDoesNotAnswerHoldsUpNoWindow)
{
    QTemporaryDir tempDir;
    ASSERT_TRUE(tempDir.isValid());
    const QString sourcePath = QDir(tempDir.path()).filePath(QStringLiteral("away.fit"));
    createRecentSourceFile(sourcePath);
    const QString thumbnailPath = QDir(tempDir.path()).filePath(QStringLiteral("away_thumbnail.png"));
    QImage thumbnail(64, 48, QImage::Format_RGB32);
    thumbnail.fill(QColor(40, 90, 160));
    ASSERT_TRUE(thumbnail.save(thumbnailPath, "PNG"));

    an::ui::FeaturedFilePresenter presenter;
    presenter.setRecentFilePaths({sourcePath});
    presenter.setThumbnailPathResolver([thumbnailPath](const QString&) { return thumbnailPath; });
    QSemaphore driveAnswers;
    std::atomic<bool> asked{false};
    std::atomic<bool> askedOnTheGuiThread{false};
    QThread* const gui = QCoreApplication::instance()->thread();
    presenter.setFileCheck([&](const QString& path) {
        askedOnTheGuiThread = QThread::currentThread() == gui;
        asked = true;
        // The drive answers once the case lets it, or after a while.
        (void)driveAnswers.tryAcquire(1, kWaitMs);
        return QFileInfo(path).isFile();
    });
    QString featured;
    QObject::connect(&presenter, &an::ui::FeaturedFilePresenter::featuredFileReady,
                     [&featured](const QString& path, const QString&, const QString&, const QPixmap&, const bool) {
                         featured = path;
                     });

    QElapsedTimer refreshing;
    refreshing.start();
    presenter.refresh();
    EXPECT_LT(refreshing.elapsed(), kWaitMs / 2) << "the refresh waited for the drive";
    ASSERT_TRUE(QTest::qWaitFor([&asked]() { return asked.load(); }, kWaitMs)) << "no candidate was asked about";
    EXPECT_FALSE(askedOnTheGuiThread.load()) << "a candidate was asked about on the GUI thread";
    driveAnswers.release();
    EXPECT_TRUE(QTest::qWaitFor([&featured]() { return !featured.isEmpty(); }, kWaitMs));
    EXPECT_EQ(featured, sourcePath);
    QThreadPool::globalInstance()->waitForDone();
}
