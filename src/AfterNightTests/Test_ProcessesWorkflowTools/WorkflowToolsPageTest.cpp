// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The four workflow tools as pages: each states a full page and is taken into one whole - what its window laid out,
/// in order, in the page's area, with no column and no menus of its own - which scrolls only where the centre is
/// smaller than the least the tool takes; and the page's primary action is the tool's own run button. Each case
/// records the least size its tool takes (`leastWidth`, `leastHeight`), which is the interface's when the suite is
/// started under the native platform, where text is as wide as the interface draws it.

#include "Test_ProcessesWorkflowTools/WorkflowToolsTestSupport.h"

#include "processes/ImageCalibrationProcess.h"
#include "processes/ImageListAnalyzerProcess.h"
#include "processes/ImageRegistrationProcess.h"
#include "processes/ImageStackingProcess.h"
#include "processes/WorkflowToolFiles.h"

#include <QAbstractButton>
#include <QTableWidget>
#include <QHeaderView>
#include <QFontMetrics>
#include <QApplication>
#include <QLayout>
#include <QMenuBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>

#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <string>

namespace an::tests::processes::workflow
{
namespace
{

/// Whether a scroll bar can move: the content is larger than the area along it.
[[nodiscard]] bool scrolls(const QScrollBar& bar)
{
    return bar.maximum() > bar.minimum();
}

/// The least size a page's contents take, as the page's area reads it: their least width, and at that width the
/// height they ask for where it follows the width - text that wraps - when that is more than their least height.
[[nodiscard]] QSize leastSizeOf(const QWidget& contents)
{
    QSize least = contents.minimumSizeHint();
    if (contents.layout() != nullptr && contents.layout()->hasHeightForWidth())
    {
        least.setHeight((std::max)(least.height(), contents.heightForWidth(least.width())));
    }
    return least;
}

/// The cases of the tools' pages.
class PageLayout : public WorkflowCase
{
protected:
    /// Holds a tool to its page.
    ///
    /// @param descriptorId the tool's id in the registry.
    /// @param runButtonOf the tool's own run button.
    template <typename ToolT>
    void fillsItsPage(const std::string& descriptorId, const std::function<QAbstractButton*(ToolT&)>& runButtonOf)
    {
        SCOPED_TRACE(descriptorId);
        const an::ui::process_registry::ProcessDescriptor* const descriptor = shared::registered(descriptorId);
        ASSERT_NE(descriptor, nullptr);
        EXPECT_EQ(descriptor->surface, an::ui::ProcessSurface::FullPage) << "the tool states a full page";

        PagedTool<ToolT> paged(context(), descriptorId);
        ASSERT_NE(paged.tool, nullptr) << "the tool's action opened it";
        ToolT& tool = *paged.tool;
        EXPECT_EQ(tool.processSurface(), an::ui::ProcessSurface::FullPage);
        ASSERT_TRUE(tool.isPresentedAsPage()) << "the presenter took the tool into a page";
        an::ui::ProcessPageLayout* const page = tool.pageLayout();
        ASSERT_NE(page, nullptr);
        QScrollArea* const area = page->fullArea();
        ASSERT_NE(area, nullptr) << "the tool is its page whole";
        EXPECT_EQ(page->column(), nullptr);
        EXPECT_EQ(page->canvas(), nullptr);
        EXPECT_TRUE(page->menus().isEmpty()) << "a tool has no menus of its own, so its header shows no menu button";
        EXPECT_TRUE(tool.template findChildren<QMenuBar*>().isEmpty());
        QWidget* const host = paged.host();
        ASSERT_NE(host, nullptr);
        EXPECT_EQ(page->page()->size(), host->size()) << "the page fills the centre";

        // What the window laid out is in the area: every button a person can press but the page's own Cancel.
        int inTheArea = 0;
        for (QAbstractButton* button : tool.template findChildren<QAbstractButton*>())
        {
            if (button == page->cancelButton() || !button->isVisibleTo(&tool))
            {
                continue;
            }
            EXPECT_TRUE(area->isAncestorOf(button))
                << "'" << button->text().toStdString() << "' (" << button->objectName().toStdString()
                << ") lies outside the page's area";
            ++inTheArea;
        }
        EXPECT_GT(inTheArea, 0);

        // The page's primary action is the tool's run button: nothing while the button is not offered, a press of it
        // otherwise.
        QAbstractButton* const run = runButtonOf(tool);
        ASSERT_NE(run, nullptr);
        EXPECT_TRUE(area->isAncestorOf(run));
        int pressed = 0;
        QObject::connect(run, &QAbstractButton::released, &tool, [&pressed]() { ++pressed; });
        const bool offered = run->isEnabled();
        run->setEnabled(false);
        EXPECT_FALSE(tool.triggerPrimaryAction()) << "a run button that is not offered is not pressed";
        EXPECT_EQ(pressed, 0);
        run->setEnabled(offered);

        // The page scrolls only where the centre is smaller than the least the tool takes: a centre as large holds
        // the tool whole, and a smaller one scrolls to the rest, the tool keeping its least size. The least is that
        // of the tool's narrowest arrangement - where the page cannot hold a row of it side by side, its margins give
        // way and the row stands one part under another, taller - so it is measured in a centre smaller than it.
        host->resize(1, 1);
        for (int round = 0; round < 3; ++round)
        {
            QCoreApplication::processEvents();
        }
        const QSize least = leastSizeOf(*area->widget());
        ASSERT_TRUE(least.isValid());
        ::testing::Test::RecordProperty("leastWidth", least.width());
        ::testing::Test::RecordProperty("leastHeight", least.height());
        host->resize(least);
        QCoreApplication::processEvents();
        EXPECT_FALSE(scrolls(*area->horizontalScrollBar()))
            << "a centre of the tool's least size, " << least.width() << " x " << least.height() << ", holds it whole";
        EXPECT_FALSE(scrolls(*area->verticalScrollBar()))
            << "a centre of the tool's least size, " << least.width() << " x " << least.height() << ", holds it whole";
        host->resize(least.width() / 2, least.height() / 2);
        QCoreApplication::processEvents();
        EXPECT_TRUE(scrolls(*area->horizontalScrollBar())) << "a smaller centre scrolls sideways";
        EXPECT_TRUE(scrolls(*area->verticalScrollBar())) << "and up and down";
        EXPECT_GE(area->widget()->width(), least.width()) << "the tool keeps its least size";
    }
};

} // namespace

TEST_F(PageLayout, ImageCalibrationFillsItsPage)
{
    fillsItsPage<ImageCalibrationProcess>(
        kImageCalibrationTool, [](ImageCalibrationProcess& tool) { return tool.ui().calibrateImagesButton; });
}

TEST_F(PageLayout, ImageRegistrationFillsItsPage)
{
    fillsItsPage<ImageRegistrationProcess>(kImageRegistrationTool,
                                           [](ImageRegistrationProcess& tool) { return tool.ui().registerButton; });
}

// Image Registration's runs stay in sight however little room its settings have: Register and Align lie under the
// settings that scroll, not among them, and at the least size the page takes each is whole. Among the settings, Align
// lay at the column's fold at 1536 x 864, half of it under the column's edge, where a page that does not scroll whole
// could not bring it.
TEST_F(PageLayout, ImageRegistrationsRunsStayInSight)
{
    PagedTool<ImageRegistrationProcess> paged(context(), kImageRegistrationTool);
    ASSERT_NE(paged.tool, nullptr);
    ImageRegistrationProcess& tool = *paged.tool;
    ASSERT_TRUE(tool.isPresentedAsPage());
    auto* const settings = tool.findChild<QScrollArea*>(QStringLiteral("settingsScrollArea"));
    ASSERT_NE(settings, nullptr);
    QWidget* const host = paged.host();
    ASSERT_NE(host, nullptr);
    const QSize least = leastSizeOf(*tool.pageLayout()->fullArea()->widget());
    ASSERT_TRUE(least.isValid());
    host->resize(least);
    QCoreApplication::processEvents();
    for (QPushButton* const run : {tool.ui().registerButton, tool.ui().alignButton})
    {
        ASSERT_NE(run, nullptr);
        EXPECT_FALSE(settings->isAncestorOf(run)) << run->text().toStdString() << " scrolls with the settings";
        EXPECT_EQ(run->visibleRegion().boundingRect(), run->rect())
            << run->text().toStdString() << " is not whole in sight at the page's least size";
    }
}

// The Analyzer's list shows every column within its width and never scrolls sideways: its page sets it in a column
// beside the preview, too narrow for the widths the other tools' lists give their columns, and the columns after Filter
// lay past its edge. The columns now share the list's width - each the width its contents need, the file's name what
// they leave, cut in the middle, its whole path in its tooltip. Under the suites' box font the widths of text are not
// the interface's, so the sum is held natively alone.
TEST_F(PageLayout, ImageListAnalyzersListShowsEveryColumn)
{
    const StarField field = an::tests::processes::stars::makeStarField(64u, 48u);
    QStringList paths;
    for (int index = 0; index < 3; ++index)
    {
        const QString path =
            temporaryPath(QStringLiteral("2023-10-10_00-19-34__21.00_180.00s_000%1_cal.fits").arg(index));
        ASSERT_TRUE(writeShiftedField(session(), path, field, index * 2.0, index * 1.0, false));
        paths << path;
    }
    PagedTool<ImageListAnalyzerProcess> paged(context(), kImageListAnalyzerTool);
    ASSERT_NE(paged.tool, nullptr);
    ASSERT_TRUE(paged.tool->isPresentedAsPage());
    paged.tool->addItemsNonBlocking(paths);
    ASSERT_TRUE(pumpUntil(
        [&paged, &paths]() { return paged.tool->isIdle() && paged.tool->fileList().paths().size() == paths.size(); }));
    QCoreApplication::processEvents();

    QTableWidget* const table = paged.tool->ui().tableWidget;
    ASSERT_NE(table, nullptr);
    QHeaderView* const header = table->horizontalHeader();
    EXPECT_EQ(table->horizontalScrollBarPolicy(), Qt::ScrollBarAlwaysOff) << "the list scrolls sideways";
    EXPECT_EQ(table->textElideMode(), Qt::ElideMiddle) << "a file's name is not cut in the middle";
    EXPECT_EQ(header->sectionResizeMode(0), QHeaderView::Stretch) << "the file's column does not take what is left";
    for (int column = 1; column < table->columnCount(); ++column)
    {
        EXPECT_EQ(header->sectionResizeMode(column), QHeaderView::ResizeToContents) << "column " << column;
    }
    const QFontMetrics metrics(QApplication::font());
    if (metrics.horizontalAdvance(QStringLiteral("iiiiiiiiii")) <
        metrics.horizontalAdvance(QStringLiteral("WWWWWWWWWW")))
    {
        int total = 0;
        for (int column = 0; column < table->columnCount(); ++column)
        {
            total += table->isColumnHidden(column) ? 0 : table->columnWidth(column);
        }
        EXPECT_LE(total, table->viewport()->width()) << "the columns run past the list's edge";
        EXPECT_GE(table->columnWidth(0), metrics.horizontalAdvance(QStringLiteral("2023-10…0000_cal.fits")))
            << "the file's name is left no room to read";
    }
}

TEST_F(PageLayout, ImageStackingFillsItsPage)
{
    fillsItsPage<ImageStackingProcess>(kImageStackingTool,
                                       [](ImageStackingProcess& tool) { return tool.ui().stackImagesButton; });
}

TEST_F(PageLayout, ImageListAnalyzerFillsItsPage)
{
    fillsItsPage<ImageListAnalyzerProcess>(kImageListAnalyzerTool,
                                           [](ImageListAnalyzerProcess& tool) { return tool.ui().optimizeButton; });
}

} // namespace an::tests::processes::workflow
