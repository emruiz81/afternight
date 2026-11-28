// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

/// @file
/// What a workspace shows with no image docked in it: the images floating in windows of their own, or nothing.

#include "AfterNightShellObservatoryExport.h"

#include <QPointer>
#include <QWidget>

#include <functional>
#include <vector>

class ImageViewControl;
class QLabel;
class QPushButton;
class QVBoxLayout;

namespace an::ui::observatory
{

/// The quiet page of a workspace with no docked image, centred. While images float: "The images of this workspace are
/// floating", a row per floating image - a small picture of it, its full name and `Dock here` - then `Dock all here`,
/// "or drag a window back here" and `Open file...`. With none listed: "This workspace is empty", `Open file...` and "or
/// drag an image here".
///
/// A row is made once for its image and kept while the image is listed: a refresh that lists the same images changes
/// no row, and the picture is taken of the image's window when its row is made and again when the page comes into
/// view - not at every refresh, which follows every press on an image.
class AFTERNIGHTSHELLOBSERVATORY_API FloatingImagesPage final : public QWidget
{
public:
    /// What the page's buttons do.
    struct Dependencies
    {
        std::function<void(ImageViewControl& view)> dockHere;
        std::function<void()> dockAll;
        std::function<void()> openFile;
    };

    /// The side of a row's picture.
    static constexpr int kPictureSide = 40;

    explicit FloatingImagesPage(Dependencies dependencies, QWidget* parent = nullptr);

    /// Lists the floating images, a row each, in the order given; with none, the page says the workspace is empty.
    /// The row of an image listed before is kept, its name said again.
    void setViews(const std::vector<ImageViewControl*>& views);
    /// What the page says at its top, and under its rows.
    [[nodiscard]] QString title() const;
    [[nodiscard]] QString hint() const;
    [[nodiscard]] const std::vector<ImageViewControl*>& views() const noexcept;

    /// The `Dock here` of a listed image; null when it is not listed.
    [[nodiscard]] QPushButton* dockHereButton(const ImageViewControl* view) const;
    [[nodiscard]] QPushButton* dockAllButton() const noexcept;
    [[nodiscard]] QPushButton* openFileButton() const noexcept;
    /// The name a listed image's row shows; empty when it is not listed.
    [[nodiscard]] QString rowName(const ImageViewControl* view) const;

protected:
    void showEvent(QShowEvent* event) override;

private:
    /// An image's row: its picture, its name and its Dock here.
    struct Row
    {
        QPointer<ImageViewControl> view;
        QWidget* line = nullptr;
        QLabel* picture = nullptr;
        QLabel* name = nullptr;
        QPushButton* dockHere = nullptr;
    };

    /// Takes a small picture of what the image's window shows.
    static void takePicture(Row& row);

    Dependencies m_dependencies;
    QVBoxLayout* m_rows = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_hint = nullptr;
    QPushButton* m_dockAll = nullptr;
    QPushButton* m_openFile = nullptr;
    std::vector<ImageViewControl*> m_views;
    /// The rows, in the order of `m_views`.
    std::vector<Row> m_rowsShown;
};

} // namespace an::ui::observatory
