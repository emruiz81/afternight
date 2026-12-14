// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "views/WindowCaption.h"

#include "theme/AnDesignTokens.h"

#include <QColor>
#include <QWidget>

#ifdef _WIN32
#include <Windows.h>
#endif

namespace an::ui::shell
{

std::optional<bool> giveTitleBarNightsForm(QWidget& window)
{
    if (!window.testAttribute(Qt::WA_WState_Created))
    {
        // Not made yet: the window's show gives the title bar its form.
        return std::nullopt;
    }
    const bool night = an::ui::nightModeSet();
#ifdef _WIN32
    // Under Night the native title bar is drawn in the darkest surface with the primary text, where the system has the
    // attribute (Windows 11). Off, the system's own again.
    constexpr DWORD kCaptionColour = 35;
    constexpr DWORD kTextColour = 36;
    constexpr DWORD kDefaultColour = 0xFFFFFFFF;
    using SetAttribute = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    static const SetAttribute setAttribute = []() -> SetAttribute {
        HMODULE const library = LoadLibraryW(L"dwmapi.dll");
        return library != nullptr ? reinterpret_cast<SetAttribute>(
                                        reinterpret_cast<void*>(GetProcAddress(library, "DwmSetWindowAttribute")))
                                  : nullptr;
    }();
    if (setAttribute != nullptr)
    {
        const auto colourOf = [](const QColor& colour) {
            return static_cast<DWORD>(RGB(colour.red(), colour.green(), colour.blue()));
        };
        const an::ui::DesignTokens& t = an::ui::tokens();
        const DWORD caption = night ? colourOf(t.layers.surface0) : kDefaultColour;
        const DWORD text = night ? colourOf(t.colors.textPrimary) : kDefaultColour;
        const HWND handle = reinterpret_cast<HWND>(window.winId());
        (void)setAttribute(handle, kCaptionColour, &caption, sizeof(caption));
        (void)setAttribute(handle, kTextColour, &text, sizeof(text));
    }
#endif
    return night;
}

} // namespace an::ui::shell
