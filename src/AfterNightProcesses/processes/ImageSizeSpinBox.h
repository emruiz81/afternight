// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The spin box of a process's size field: any size up to `kMaximumImageSide`, in the room of a size images have.

#pragma once

#include <QFontMetrics>
#include <QSize>
#include <QSpinBox>
#include <QString>

#include <algorithm>

namespace an::ui::processes
{

/// A spin box for a width, a height or a position in an image, in pixels. A spin box asks for the room of its widest
/// value, which at `kMaximumImageSide` is ten digits: three such fields in a row are wider than a page's narrow column.
/// This one asks for the room of six digits, more than any camera's side needs, and for that of the size it shows while
/// that is wider.
class ImageSizeSpinBox final : public QSpinBox
{
public:
    explicit ImageSizeSpinBox(QWidget* parent = nullptr) : QSpinBox(parent)
    {
        QObject::connect(this, &QSpinBox::valueChanged, this, [this]() {
            const int room = shownRoom();
            if (room != m_room)
            {
                m_room = room;
                updateGeometry();
            }
        });
    }

    [[nodiscard]] QSize sizeHint() const override
    {
        return withShownRoom(QSpinBox::sizeHint());
    }

    [[nodiscard]] QSize minimumSizeHint() const override
    {
        return withShownRoom(QSpinBox::minimumSizeHint());
    }

private:
    /// The width of the text the field makes room for.
    [[nodiscard]] int shownRoom() const
    {
        const QFontMetrics metrics(fontMetrics());
        return (std::max)(metrics.horizontalAdvance(textFromValue(kUsualLargest)),
                          metrics.horizontalAdvance(textFromValue(value())));
    }

    /// A hint of the spin box's own, its widest value's room given for the room the field asks for.
    [[nodiscard]] QSize withShownRoom(QSize hint) const
    {
        const int widest = (std::max)(fontMetrics().horizontalAdvance(textFromValue(minimum())),
                                      fontMetrics().horizontalAdvance(textFromValue(maximum())));
        hint.rwidth() -= (std::max)(0, widest - shownRoom());
        return hint;
    }

    /// The widest size of six digits.
    static constexpr int kUsualLargest = 999999;

    int m_room = 0;
};

} // namespace an::ui::processes
