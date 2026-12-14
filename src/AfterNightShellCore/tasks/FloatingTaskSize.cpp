// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "tasks/FloatingTaskSize.h"

#include "controls/IAppContext.h"

namespace an::ui::shell
{

QSize floatingTaskSize(an::ui::IProcessSettingsProvider* const settings, const QString& processName, const QSize centre,
                       const QSize least, const std::optional<QSize> available)
{
    QSize size;
    if (settings != nullptr && !processName.isEmpty())
    {
        int state = Qt::WindowNoState;
        int width = -1;
        int height = -1;
        QString json;
        if (settings->select(processName, state, width, height, json) && width > 0 && height > 0)
        {
            size = QSize(width, height);
        }
    }
    if (!size.isValid())
    {
        // Never given a size: three quarters of the centre.
        size = centre * 3 / 4;
    }
    // Within the screen, as a process window's remembered size is, and never under the least size: a screen that
    // cannot hold that bounds nothing.
    if (available.has_value() && available->width() >= least.width() && available->height() >= least.height())
    {
        size = size.boundedTo(*available);
    }
    return size.expandedTo(least);
}

void keepFloatingTaskSize(an::ui::IProcessSettingsProvider* const settings, const QString& processName,
                          const QSize size)
{
    if (settings == nullptr || processName.isEmpty() || !size.isValid() || size.isEmpty())
    {
        return;
    }
    int state = Qt::WindowNoState;
    int width = -1;
    int height = -1;
    QString json;
    if (!settings->select(processName, state, width, height, json))
    {
        state = Qt::WindowNoState;
        json.clear();
    }
    (void)settings->upsert(processName, state, size.width(), size.height(), json);
}

} // namespace an::ui::shell
