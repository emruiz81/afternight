// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

// A record case compares the product with its checked-in record. Written instead, it says it compared nothing, so a
// run with the record variable left set fails rather than passes; and it is never written into the folder of the
// checked-in record it would replace. The records here are a temporary folder's, found from it as the working
// directory, never the repository's own.

#include "fixtures/BaselineRecord.h"
#include "fixtures/ScopedEnvVar.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include <gtest/gtest.h>

#include <string>

namespace
{

using an::tests::fixtures::BaselineRecord;
using an::tests::fixtures::kWriteBaselineRecordsVariable;

constexpr const char* kRecordPath = "Probe/data/ProbeRecord.txt";

/// A checked-in record under a temporary folder, which is the working directory while the case runs.
class TemporaryRecord
{
public:
    TemporaryRecord() : m_previous(QDir::currentPath())
    {
        EXPECT_TRUE(m_root.isValid());
        EXPECT_TRUE(QDir(m_root.path()).mkpath(QStringLiteral("Probe/data")));
        QFile record(file());
        EXPECT_TRUE(record.open(QIODevice::WriteOnly));
        record.write("# A probe.\n\n[section]\nrecorded\n");
        record.close();
        EXPECT_TRUE(QDir::setCurrent(m_root.path()));
    }

    ~TemporaryRecord()
    {
        (void)QDir::setCurrent(m_previous);
    }

    TemporaryRecord(const TemporaryRecord&) = delete;
    TemporaryRecord& operator=(const TemporaryRecord&) = delete;

    [[nodiscard]] QString file() const
    {
        return QDir(m_root.path()).filePath(QString::fromLatin1(kRecordPath));
    }

    [[nodiscard]] QByteArray text() const
    {
        QFile record(file());
        return record.open(QIODevice::ReadOnly) ? record.readAll() : QByteArray();
    }

private:
    QTemporaryDir m_root;
    QString m_previous;
};

TEST(BaselineRecord, ComparesTheCheckedInRecord)
{
    const TemporaryRecord checkedIn;
    BaselineRecord record(QString::fromLatin1(kRecordPath), {QStringLiteral("A probe.")});
    ASSERT_FALSE(record.writing());
    EXPECT_TRUE(record.matches(QStringLiteral("section"), {QStringLiteral("recorded")}));
    EXPECT_FALSE(record.matches(QStringLiteral("section"), {QStringLiteral("changed")}));
}

TEST(BaselineRecord, AWrittenSectionSaysItComparedNothing)
{
    const TemporaryRecord checkedIn;
    QTemporaryDir elsewhere;
    ASSERT_TRUE(elsewhere.isValid());
    const TestHelpers::ScopedEnvVar writing(kWriteBaselineRecordsVariable, elsewhere.path().toUtf8().constData());
    const ::testing::AssertionResult result = [&]() {
        BaselineRecord record(QString::fromLatin1(kRecordPath), {QStringLiteral("A probe.")});
        EXPECT_TRUE(record.writing());
        return record.matches(QStringLiteral("section"), {QStringLiteral("written")});
    }();
    EXPECT_FALSE(result) << "a section written instead of compared passed";
    EXPECT_NE(std::string(result.message()).find("compared with nothing"), std::string::npos) << result.message();
    QFile written(QDir(elsewhere.path()).filePath(QStringLiteral("ProbeRecord.txt")));
    ASSERT_TRUE(written.open(QIODevice::ReadOnly)) << "nothing was written";
    EXPECT_TRUE(written.readAll().contains("written"));
    EXPECT_TRUE(checkedIn.text().contains("recorded")) << "the checked-in record changed";
}

TEST(BaselineRecord, IsNeverWrittenIntoTheFolderOfTheRecordItWouldReplace)
{
    const TemporaryRecord checkedIn;
    const QByteArray before = checkedIn.text();
    const QString folder = QFileInfo(checkedIn.file()).absolutePath();
    const TestHelpers::ScopedEnvVar writing(kWriteBaselineRecordsVariable, folder.toUtf8().constData());
    const ::testing::AssertionResult result = [&]() {
        BaselineRecord record(QString::fromLatin1(kRecordPath), {QStringLiteral("A probe.")});
        return record.matches(QStringLiteral("section"), {QStringLiteral("written")});
    }();
    EXPECT_FALSE(result) << "the record was written beside the suite";
    EXPECT_EQ(checkedIn.text(), before) << "the checked-in record was written over";
}

} // namespace
