// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

// A table whose columns are fitted to its width: each column has the width its contents need and the stretching one
// what they leave; where that is less than the stretching column can be read in, the yielding column gives up its own
// width for it, down to a least of its own, and takes it back where the table is wide again; and the columns never run
// past the table's edge while they can be fitted.

#include "widgets/TableWidget.h"

#include <QCoreApplication>
#include <QHeaderView>
#include <QString>
#include <QTableWidgetItem>

#include <gtest/gtest.h>

namespace
{

constexpr int kName = 0;
constexpr int kDate = 1;
constexpr int kFigure = 2;

/// A table of one frame: its name, which stretches, its date, which yields, and a figure.
class FittedTable
{
public:
    explicit FittedTable(const int yieldingColumn = kDate) : table(1, 3)
    {
        table.setHorizontalHeaderLabels({QStringLiteral("File"), QStringLiteral("Date"), QStringLiteral("Stars")});
        table.setItem(0, kName, new QTableWidgetItem(QStringLiteral("2023-10-10_00-19-34__21.00_180.00s_0000.fits")));
        table.setItem(0, kDate, new QTableWidgetItem(QStringLiteral("2023-10-10 00:19:34.462")));
        table.setItem(0, kFigure, new QTableWidgetItem(QStringLiteral("548")));
        table.fitColumnsToWidth(kName, yieldingColumn);
        table.setAttribute(Qt::WA_DontShowOnScreen);
        table.show();
    }

    /// Gives the columns a width to share.
    void share(const int width)
    {
        table.resize(width + table.width() - table.viewport()->width(), 200);
        QCoreApplication::processEvents();
        ASSERT_EQ(table.viewport()->width(), width);
    }

    TableWidget table;
};

} // namespace

TEST(FittedTableWidget, TheYieldingColumnGivesItsWidthWhereTheStretchingOneCannotBeRead)
{
    FittedTable fitted;
    TableWidget& table = fitted.table;
    ASSERT_NO_FATAL_FAILURE(fitted.share(3000));
    const int date = table.columnWidth(kDate);
    const int figure = table.columnWidth(kFigure);
    const int readable = table.stretchingColumnLeast();
    EXPECT_GT(readable, table.horizontalHeader()->sectionSizeHint(kName));
    EXPECT_EQ(table.columnWidth(kName), 3000 - date - figure) << "the name takes what the others leave";

    // Exactly the room of all three: nothing yields.
    ASSERT_NO_FATAL_FAILURE(fitted.share(readable + date + figure));
    EXPECT_EQ(table.columnWidth(kName), readable);
    EXPECT_EQ(table.columnWidth(kDate), date);

    // Less: the date gives what is lacking, and the figure nothing.
    ASSERT_NO_FATAL_FAILURE(fitted.share(readable + date + figure - 20));
    EXPECT_EQ(table.columnWidth(kName), readable);
    EXPECT_EQ(table.columnWidth(kDate), date - 20);
    EXPECT_EQ(table.columnWidth(kFigure), figure);
    EXPECT_EQ(table.horizontalHeader()->sectionResizeMode(kDate), QHeaderView::ResizeToContents);

    // Less than the date can give, whatever the font: it keeps its least, its label's width, the name what is left, and
    // nothing runs past the edge.
    const int least = table.horizontalHeader()->sectionSizeHint(kDate);
    ASSERT_LT(least, date - 20);
    ASSERT_NO_FATAL_FAILURE(fitted.share(readable + least + figure - 20));
    EXPECT_EQ(table.columnWidth(kDate), least) << "its label reads whole";
    EXPECT_EQ(table.columnWidth(kName), readable - 20);
    EXPECT_LE(table.horizontalHeader()->length(), table.viewport()->width());

    // Wide again, it has its width back.
    ASSERT_NO_FATAL_FAILURE(fitted.share(3000));
    EXPECT_EQ(table.columnWidth(kDate), date);
}

TEST(FittedTableWidget, WithNoYieldingColumnTheStretchingOneAloneGivesWay)
{
    FittedTable fitted(-1);
    TableWidget& table = fitted.table;
    ASSERT_NO_FATAL_FAILURE(fitted.share(3000));
    const int date = table.columnWidth(kDate);
    const int figure = table.columnWidth(kFigure);
    ASSERT_NO_FATAL_FAILURE(fitted.share(table.stretchingColumnLeast() + date + figure - 20));
    EXPECT_EQ(table.columnWidth(kDate), date);
    EXPECT_EQ(table.columnWidth(kName), table.stretchingColumnLeast() - 20);
}
