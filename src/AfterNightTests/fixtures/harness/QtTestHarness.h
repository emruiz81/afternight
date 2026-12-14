// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

// The Qt test harness: `TestHarness`'s storage root, temporary directory, logger and crash handler, Qt's own settings
// store under that root, then a headless QApplication with the test message filter and the Fusion style.
//
// The application is created last and destroyed first. Qt resolves and caches the temporary directory the first
// time anything asks, so the redirection has to be in place before the application exists; and the application may
// still hold files under the storage root while it runs, so it is gone before the root is removed. It names no
// engine: a suite composes it with the fixture adapter it needs.

#include "../HeadlessQtFixture.h"
#include "TestHarness.h"

#include <QApplication>
#include <QSettings>
#include <QString>
#include <QVariantMap>

#include <memory>
#include <optional>
#include <utility>

namespace an::tests::harness
{

/// What Qt's own store holds when the keeper is made - every key of the user's `QtProject` settings and its value -
/// given back as it was by `giveBack`: a key written since gone, a key changed as it was. On Windows that store is the
/// registry, which no storage root redirects, and Qt's own widget file dialog writes its history there.
class QtStoreKeeper
{
public:
    QtStoreKeeper() : m_found(entries()) {}

    void giveBack() const
    {
        if (entries() == m_found)
        {
            return;
        }
        QSettings store(QSettings::UserScope, QStringLiteral("QtProject"));
        store.clear();
        for (auto entry = m_found.cbegin(); entry != m_found.cend(); ++entry)
        {
            store.setValue(entry.key(), entry.value());
        }
        store.sync();
    }

private:
    [[nodiscard]] static QVariantMap entries()
    {
        const QSettings store(QSettings::UserScope, QStringLiteral("QtProject"));
        QVariantMap found;
        for (const QString& key : store.allKeys())
        {
            found.insert(key, store.value(key));
        }
        return found;
    }

    QVariantMap m_found;
};

/// A Qt suite's process services. Construct it first in `main`, before `InitGoogleTest`, and return `finish`.
class QtTestHarness
{
public:
    QtTestHarness(int& argc, char** argv, SuiteIdentity identity) : m_harness(std::move(identity))
    {
        if (!m_harness.valid())
        {
            return;
        }
        // Qt's own widget file dialog keeps its history in the native settings store. Where that is a file under the
        // user's configuration directory, a case that opens one writes it under the root instead; on Windows it is the
        // registry, which no path redirects, and the suite gives it back as it found it (`QtStoreKeeper`).
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope,
                           QString::fromStdWString(m_harness.storage().root().wstring()));
#ifdef _WIN32
        m_qtStore.emplace();
#endif
        an::tests::fixtures::prepareHeadlessQtEnvironment(argc, argv);
        m_application = std::make_unique<QApplication>(argc, argv);
        an::tests::fixtures::installQtTestMessageFilters();
        an::tests::fixtures::applyFusionStyle(*m_application);
    }

    ~QtTestHarness()
    {
        (void)finish(0);
    }

    QtTestHarness(const QtTestHarness&) = delete;
    QtTestHarness& operator=(const QtTestHarness&) = delete;

    /// Whether the storage root exists and the application was created.
    [[nodiscard]] bool valid() const noexcept
    {
        return m_harness.valid() && m_application != nullptr;
    }

    [[nodiscard]] const TestHarness& harness() const noexcept
    {
        return m_harness;
    }

    [[nodiscard]] const TestStorage& storage() const noexcept
    {
        return m_harness.storage();
    }

    /// Destroys the application, gives Qt's own store back as the suite found it, then does what `TestHarness::finish`
    /// does.
    [[nodiscard]] int finish(int result) noexcept
    {
        m_application.reset();
        if (m_qtStore.has_value())
        {
            m_qtStore->giveBack();
            m_qtStore.reset();
        }
        return m_harness.finish(result);
    }

private:
    TestHarness m_harness;
    std::unique_ptr<QApplication> m_application;
    std::optional<QtStoreKeeper> m_qtStore;
};

} // namespace an::tests::harness
