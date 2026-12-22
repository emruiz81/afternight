// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"
#include "PixelMathProcess.h"
#include "components/AnSideBySideLayout.h"
#include "controls/ImageViewControl.h"
#include "controls/PixelMathVocabulary.h"
#include "controls/ProcessPageLayout.h"
#include "processes/ProcessCommonUtils.h"
#include "processes/StretchProcessSupport.h"
#include "theme/AnDesignTokens.h"

#include <QEvent>
#include <QGridLayout>
#include <QHeaderView>
#include <QScrollArea>
#include <QTabBar>

#include <fmt/format.h>

#include <algorithm>
#include <atomic>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <random>
#include <utility>

namespace
{

/// How many rows of a reference table a page shows before the table scrolls.
constexpr int kReferenceRows = 6;

/// The height that shows a table's header and a number of its rows.
[[nodiscard]] int heightForRows(const QTableWidget& table, const int rows)
{
    const QHeaderView* rowsHeader = table.verticalHeader();
    const int row = (std::max)(rowsHeader->defaultSectionSize(), rowsHeader->minimumSectionSize());
    return table.horizontalHeader()->sizeHint().height() + row * rows + 2 * table.frameWidth();
}

/// Keeps a page's expression tabs at least a third of the body's height besides what their bar and a tab's margins
/// take, so the editor in a tab keeps it: set again whenever the body is resized. What the tabs take besides the editor
/// is read from their hints, never from sizes that may be in the middle of a resize.
class EditorHeight final : public QObject
{
public:
    EditorHeight(QWidget& viewport, QTabWidget& tabs) : QObject(&tabs), m_viewport(&viewport), m_tabs(&tabs)
    {
        viewport.installEventFilter(this);
        apply();
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == m_viewport && (event->type() == QEvent::Resize || event->type() == QEvent::Show))
        {
            apply();
        }
        return QObject::eventFilter(watched, event);
    }

private:
    void apply()
    {
        int chrome = m_tabs->tabBar()->sizeHint().height();
        if (const QWidget* page = m_tabs->currentWidget(); page != nullptr && page->layout() != nullptr)
        {
            chrome += page->layout()->contentsMargins().top() + page->layout()->contentsMargins().bottom();
        }
        const int wanted = (m_viewport->height() + 2) / 3 + chrome;
        if (m_tabs->minimumHeight() != wanted)
        {
            m_tabs->setMinimumHeight(wanted);
        }
    }

    QWidget* m_viewport;
    QTabWidget* m_tabs;
};

/// What a kept whole result was made of: the expressions and settings the preview reads, the seed, and the revision of
/// the target and of every image the expressions read.
[[nodiscard]] std::string keptKey(const PixelMathParams& params,
                                  const std::vector<std::shared_ptr<const an::consumer::ImageAsset>>& reads)
{
    const an::ui::processes::PixelMathSettings& asked = params.settings;
    std::string key = fmt::format("{}\x1f{}\x1f{}\x1f{}\x1f{}\x1f{}\x1f{}\x1f{}\x1f{}\x1f{}\x1f{}",
                                  asked.expressions[0], asked.expressions[1], asked.expressions[2],
                                  asked.expressions[3], asked.singleExpression, asked.localSymbols, asked.globalSymbols,
                                  asked.rescale, asked.rescaleLow, asked.rescaleHigh, params.seed);
    std::vector<std::shared_ptr<const an::consumer::ImageAsset>> named = reads;
    named.insert(named.begin(), params.target);
    for (const std::shared_ptr<const an::consumer::ImageAsset>& asset : named)
    {
        if (asset == nullptr)
        {
            key += "|-";
            continue;
        }
        const an::consumer::AssetRevision revision = asset->revision();
        key += fmt::format("|{}:{}:{}:{}", revision.assetIdentity, revision.pixelGeneration,
                           revision.semanticGeneration, revision.validityGeneration);
    }
    return key;
}

/// The words a run says itself in.
[[nodiscard]] an::ui::processes::GeometryRunWords runWords(const ImageViewControl& view)
{
    return an::ui::processes::GeometryRunWords{
        .title = QStringLiteral("PixelMath"),
        .progressText = QString::fromStdString(fmt::format("Executing PixelMath to sequence {}", view.getUniqueName())),
        .errorTitle = QStringLiteral("Error running PixelMath"),
        .errorLead = "An error occurred when executing the PixelMath process"};
}

} // namespace

/// The whole result a preview area is cut from, and what it was made of.
struct PixelMathKeptResult
{
    std::mutex mutex;
    std::string key;
    std::shared_ptr<const an::consumer::ImageAsset> whole;
};

PixelMathProcess::PixelMathProcess(ImageViewControl* control)
    : an::ui::TypedProcessControl<PixelMathParams>(control, getProcessNameStatic()),
      m_kept(std::make_shared<PixelMathKeptResult>())
{
    setHistoryStepName(an::ui::processes::kPixelMathStepName);
    setWindowSizeFitMultipliers(1.25, 1.0);
    m_ui = an::ui::processes::buildPixelMathProcessUi(this);

    this->setAttribute(Qt::WA_DeleteOnClose);

    initializeStandardProcess(m_ui.horizontalLayoutMain, m_ui.previewLayout, m_ui.preview, m_ui.buttonBox,
                              m_ui.targetImageSelector, nullptr,
                              /*supportPerChannel=*/false,
                              /*showWaitingSpinner=*/false);
    m_ui.buttonBox->button(QDialogButtonBox::Apply)->setEnabled(true);

    QObject::connect(m_ui.useSingleRGBKExpression, &QCheckBox::checkStateChanged, this,
                     &PixelMathProcess::on_useSingleRGBKExpression_clicked);
    QObject::connect(m_ui.rescaleResult, &QCheckBox::checkStateChanged, this,
                     &PixelMathProcess::on_rescaleResult_clicked);

    QObject::connect(m_ui.outputModeSelector, &QComboBox::currentTextChanged, this,
                     &PixelMathProcess::on_outputModeSelector_currentTextChanged);
    QObject::connect(m_ui.colorSpaceSelector, &QComboBox::currentTextChanged, this,
                     &PixelMathProcess::on_targetColorSpace_currentTextChanged);

    QObject::connect(m_ui.tabWidget, &QTabWidget::currentChanged, this, &PixelMathProcess::currentTabChanged);

    QObject::connect(m_ui.importButton, &QPushButton::released, this, &PixelMathProcess::on_importButtonPushed);
    QObject::connect(m_ui.exportButton, &QPushButton::released, this, &PixelMathProcess::on_exportButtonPushed);

    const QFont symbolsFont = an::ui::tokens().typography.monospace;
    m_ui.localSymbolsTextEdit->setFont(symbolsFont);
    m_ui.globalSymbolsTextEdit->setFont(symbolsFont);

    updateWindowTitle();
    setProcessDescription(QStringLiteral(
        "Evaluate pixel-wise expressions to transform target images or create new outputs from scripted formulas."));

    m_ui.functionsTableWidget1->setListener(this);
    m_ui.operatorsTableWidget1->setListener(this);
    m_ui.symbolsTableWidget1->setListener(this);

    m_ui.functionsTableWidget2->setListener(this);
    m_ui.operatorsTableWidget2->setListener(this);
    m_ui.symbolsTableWidget2->setListener(this);

    m_ui.functionsTableWidget3->setListener(this);
    m_ui.operatorsTableWidget3->setListener(this);
    m_ui.symbolsTableWidget3->setListener(this);

    m_ui.functionsTableWidget4->setListener(this);
    m_ui.operatorsTableWidget4->setListener(this);
    m_ui.symbolsTableWidget4->setListener(this);

    initialize();

    updateTargetImageInEditors();
    updateImageListInEditors(false);
    updateImageSymbolsInEditors(true);

    // Every text and value the result depends on asks for a preview of it.
    for (QPlainTextEdit* edit :
         {static_cast<QPlainTextEdit*>(m_ui.rgbkTextEdit), static_cast<QPlainTextEdit*>(m_ui.greenTextEdit),
          static_cast<QPlainTextEdit*>(m_ui.blueTextEdit), static_cast<QPlainTextEdit*>(m_ui.alphaTextEdit),
          m_ui.localSymbolsTextEdit, m_ui.globalSymbolsTextEdit})
    {
        QObject::connect(edit, &QPlainTextEdit::textChanged, this, [this]() { settingsUpdated(); });
    }
    for (QDoubleSpinBox* bound : {m_ui.lowerBoundValue, m_ui.upperBoundValue})
    {
        QObject::connect(bound, &QDoubleSpinBox::valueChanged, this, [this](double) { settingsUpdated(); });
    }

    m_FixedLayout = false;
    // An expression is often written over a linear image: its preview offers the display modes, Autostretch among them.
    setExecutionAutostretchSupported(true);
    setupPreviewControl(false);
    updatePreviewAvailability();
}

std::string PixelMathProcess::getProcessNameStatic()
{
    return "PixelMath";
}

bool PixelMathProcess::requiresExclusiveAccessStatic()
{
    return false;
}

an::ui::processes::PixelMathSettings PixelMathProcess::settings() const
{
    using namespace an::ui::processes;
    PixelMathSettings asked;
    asked.expressions = {
        m_ui.rgbkTextEdit->toPlainText().toStdString(), m_ui.greenTextEdit->toPlainText().toStdString(),
        m_ui.blueTextEdit->toPlainText().toStdString(), m_ui.alphaTextEdit->toPlainText().toStdString()};
    asked.singleExpression = !useSeparateRGBScripts();
    asked.localSymbols = m_ui.localSymbolsTextEdit->toPlainText().toStdString();
    asked.globalSymbols = m_ui.globalSymbolsTextEdit->toPlainText().toStdString();
    asked.rescale = m_ui.rescaleResult->isChecked();
    asked.rescaleLow = m_ui.lowerBoundValue->value();
    asked.rescaleHigh = m_ui.upperBoundValue->value();
    asked.outputMode = m_ui.outputModeSelector->currentIndex() == 1 ? PixelMathOutputMode::CreateNewImage
                                                                    : PixelMathOutputMode::ReplaceTarget;
    asked.newImageId = m_ui.newImadeIdEdit->text().toStdString();
    asked.width = static_cast<std::uint32_t>((std::max)(0, m_ui.widthValue->value()));
    asked.height = static_cast<std::uint32_t>((std::max)(0, m_ui.heightValue->value()));
    asked.colorSpace = static_cast<PixelMathColorSpace>(std::clamp(m_ui.colorSpaceSelector->currentIndex(), 0, 3));
    asked.colorFormat = static_cast<PixelMathColorFormat>(std::clamp(m_ui.colorFormatSelector->currentIndex(), 0, 5));
    return asked;
}

void PixelMathProcess::applySettings(const an::ui::processes::PixelMathSettings& settings)
{
    m_ui.useSingleRGBKExpression->setChecked(settings.singleExpression);
    m_ui.rescaleResult->setChecked(settings.rescale);
    m_ui.lowerBoundValue->setValue(settings.rescaleLow);
    m_ui.upperBoundValue->setValue(settings.rescaleHigh);

    m_ui.rgbkTextEdit->setPlainText(QString::fromStdString(settings.expressions[0]));
    m_ui.greenTextEdit->setPlainText(QString::fromStdString(settings.expressions[1]));
    m_ui.blueTextEdit->setPlainText(QString::fromStdString(settings.expressions[2]));
    m_ui.alphaTextEdit->setPlainText(QString::fromStdString(settings.expressions[3]));

    m_ui.localSymbolsTextEdit->setPlainText(QString::fromStdString(settings.localSymbols));
    m_ui.globalSymbolsTextEdit->setPlainText(QString::fromStdString(settings.globalSymbols));

    m_ui.outputModeSelector->setCurrentIndex(static_cast<int>(settings.outputMode));
    m_ui.newImadeIdEdit->setText(QString::fromStdString(settings.newImageId));
    m_ui.widthValue->setValue(static_cast<int>(settings.width));
    m_ui.heightValue->setValue(static_cast<int>(settings.height));
    m_ui.colorSpaceSelector->setCurrentIndex(static_cast<int>(settings.colorSpace));
    m_ui.colorFormatSelector->setCurrentIndex(static_cast<int>(settings.colorFormat));

    // The settings' own choice of one program or three is offered only where the output writes three channels.
    updateUseSeparateRGBScriptsCheckbox();
}

an::ui::processes::PixelMathImageSet PixelMathProcess::imageSet() const
{
    an::ui::processes::PixelMathImageSet images;
    images.targetName = m_image_view_control->getUniqueName();
    for (ImageViewControl* view : process_utils::listViewControls())
    {
        if (view == nullptr || view == m_image_view_control || !view->hasImage())
        {
            continue;
        }
        images.others.push_back(
            an::ui::processes::PixelMathNamedImage{.name = view->getUniqueName(), .asset = view->document().asset()});
    }
    // `$A`: the image active beside the target. On the task's page the target is always the active view, and the image
    // beside it is the one the person came to the page from.
    ImageViewControl* active = process_utils::currentActiveViewBeside(m_image_view_control);
    if (active != nullptr && active != m_image_view_control && active->hasImage())
    {
        images.active = active->document().asset();
    }
    ImageViewControl* mask = m_image_view_control->isMasked() ? m_image_view_control->getCurrentMask() : nullptr;
    if (mask != nullptr && mask->hasImage())
    {
        images.mask = mask->document().asset();
    }
    return images;
}

std::uint64_t PixelMathProcess::drawRandomSeed() const
{
    std::random_device device;
    return (static_cast<std::uint64_t>(device()) << 32u) ^ static_cast<std::uint64_t>(device());
}

void PixelMathProcess::onImageUpdated(ImageViewControl* ctrl)
{
    ImageRTPreviewControl::onImageUpdated(ctrl);

    updateUseSeparateRGBScriptsCheckbox();
}

void PixelMathProcess::onViewControlCreated(const ImageViewControl* ctrl)
{
    ImageRTPreviewControl::onViewControlCreated(ctrl);

    updateImageListInEditors(true);
}

void PixelMathProcess::onViewControlDestroyed(const ImageViewControl* ctrl)
{
    ImageRTPreviewControl::onViewControlDestroyed(ctrl);

    updateImageListInEditors(true);
}

void PixelMathProcess::onViewControlRenamed(const std::string& newName, const std::string& oldName,
                                            const ImageViewControl* ctrl)
{
    ImageRTPreviewControl::onViewControlRenamed(newName, oldName, ctrl);

    updateImageListInEditors(true);
}

void PixelMathProcess::onViewControlChanged(ImageViewControl* oldCtrl, ImageViewControl* newCtrl)
{
    ImageRTPreviewControl::onViewControlChanged(oldCtrl, newCtrl);

    updateUseSeparateRGBScriptsCheckbox();
    updateTargetImageInEditors();
}

void PixelMathProcess::onRowDoubleClicked(TableWidget* sender, int row)
{
    QTableWidgetItem* item = sender->item(row, 0);
    if (item)
    {
        QString cellText = item->text();

        PixelMathEditControl* control = nullptr;
        if (m_ui.tabWidget->currentIndex() == 0)
        {
            control = m_ui.rgbkTextEdit;
        }
        else if (m_ui.tabWidget->currentIndex() == 1)
        {
            control = m_ui.greenTextEdit;
        }
        else if (m_ui.tabWidget->currentIndex() == 2)
        {
            control = m_ui.blueTextEdit;
        }
        else if (m_ui.tabWidget->currentIndex() == 3)
        {
            control = m_ui.alphaTextEdit;
        }

        if (control)
        {
            control->setFocus();
            control->insertPlainText(cellText);
            if (sender == m_ui.functionsTableWidget1 || sender == m_ui.functionsTableWidget2 ||
                sender == m_ui.functionsTableWidget3 || sender == m_ui.functionsTableWidget4)
            {
                control->insertPlainText("() ");
            }
            else
            {
                control->insertPlainText(" ");
            }
        }
    }
}

PixelMathProcess::~PixelMathProcess() {}

std::unique_ptr<an::ui::ProcessPageLayout> PixelMathProcess::makePageLayout()
{
    if (processSurface() == an::ui::ProcessSurface::PreviewPage)
    {
        arrangeForPage();
    }
    return ImageRTPreviewControl::makePageLayout();
}

void PixelMathProcess::pageLayoutMade()
{
    ImageRTPreviewControl::pageLayoutMade();
    if (an::ui::ProcessPageLayout* page = pageLayout())
    {
        new EditorHeight(*page->body()->viewport(), *m_ui.tabWidget);
    }
}

void PixelMathProcess::arrangeForPage()
{
    // The expressions take the height the body leaves: their row stretches, and the tabs share the column, each tab no
    // wider than its title.
    m_ui.tabWidget->setMinimumSize(0, 0);
    m_ui.tabWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_ui.tabWidget->tabBar()->setProperty("anTabMinWidth", QVariant());
    m_ui.tabWidget->tabBar()->setUsesScrollButtons(true);
    m_ui.verticalLayout->setStretchFactor(m_ui.horizontalLayout, 1);

    // One set of tables serves the expression of whichever tab is shown: the first tab's, in a group of their own under
    // the expressions, which the page makes a section; the other tabs keep none.
    auto* reference = new QGroupBox(tr("Functions, operators and symbols"), m_ui.verticalLayoutWidget);
    reference->setObjectName(QStringLiteral("pixelMathReference"));
    auto* referenceLayout = new QGridLayout(reference);
    TableWidget* const functions = m_ui.functionsTableWidget1;
    TableWidget* const operators = m_ui.operatorsTableWidget1;
    TableWidget* const symbols = m_ui.symbolsTableWidget1;
    for (TableWidget* table : {functions, operators, symbols})
    {
        m_ui.verticalLayout_2->removeWidget(table);
        table->setMinimumWidth(0);
        table->setMaximumSize(QWIDGETSIZE_MAX, heightForRows(*table, kReferenceRows));
        table->horizontalHeader()->setStretchLastSection(true);
    }
    referenceLayout->addWidget(functions, 0, 0);
    referenceLayout->addWidget(operators, 0, 1);
    referenceLayout->addWidget(symbols, 1, 0, 1, 2);
    for (TableWidget* table : {m_ui.functionsTableWidget2, m_ui.operatorsTableWidget2, m_ui.symbolsTableWidget2,
                               m_ui.functionsTableWidget3, m_ui.operatorsTableWidget3, m_ui.symbolsTableWidget3,
                               m_ui.functionsTableWidget4, m_ui.operatorsTableWidget4, m_ui.symbolsTableWidget4})
    {
        table->hide();
    }
    m_ui.verticalLayout->insertWidget(m_ui.verticalLayout->indexOf(m_ui.horizontalLayout_2) + 1, reference);

    // The Settings group's row of sizes and formats wraps: the colour space and the format on a row of their own, each
    // beside its label, the format under the colour space where a font draws the two wider than the column.
    if (auto* settings = qobject_cast<QBoxLayout*>(m_ui.groupBox->layout()))
    {
        auto* formats = new an::ui::AnSideBySideLayout();
        formats->setObjectName(QStringLiteral("formatsLayout"));
        settings->insertLayout(settings->indexOf(m_ui.horizontalLayout_10) + 1, formats);
        for (const auto& [label, selector] : std::initializer_list<std::pair<QWidget*, QWidget*>>{
                 {m_ui.label_6, m_ui.colorSpaceSelector}, {m_ui.label_8, m_ui.colorFormatSelector}})
        {
            auto* labelled = new QHBoxLayout();
            formats->addLayout(labelled);
            for (QWidget* widget : {label, selector})
            {
                m_ui.horizontalLayout_10->removeWidget(widget);
                labelled->addWidget(widget);
            }
        }
        formats->addStretch(1);
    }
}

void PixelMathProcess::on_useSingleRGBKExpression_clicked(Qt::CheckState state)
{
    if (state == Qt::Checked)
    {
        m_ui.tabWidget->setTabText(0, "RGB/K");
        m_ui.tabWidget->setTabEnabled(1, false);
        m_ui.tabWidget->setTabEnabled(2, false);
    }
    else
    {
        m_ui.tabWidget->setTabText(0, "R");
        m_ui.tabWidget->setTabEnabled(1, true);
        m_ui.tabWidget->setTabEnabled(2, true);
    }

    updateImageListInEditors();
    updateImageSymbolsInEditors();
    settingsUpdated();
}

void PixelMathProcess::on_rescaleResult_clicked(Qt::CheckState state)
{
    if (state == Qt::Checked)
    {
        m_ui.lowerBoundValue->setEnabled(true);
        m_ui.upperBoundValue->setEnabled(true);
    }
    else
    {
        m_ui.lowerBoundValue->setEnabled(false);
        m_ui.upperBoundValue->setEnabled(false);
    }
    settingsUpdated();
}

void PixelMathProcess::on_outputModeSelector_currentTextChanged(const QString& str)
{
    if (str == "Create new image")
    {
        m_ui.newImadeIdEdit->setEnabled(true);
        m_ui.widthValue->setEnabled(true);
        m_ui.heightValue->setEnabled(true);
        m_ui.colorSpaceSelector->setEnabled(true);
        m_ui.colorFormatSelector->setEnabled(true);
    }
    else
    {
        m_ui.newImadeIdEdit->setEnabled(false);
        m_ui.widthValue->setEnabled(false);
        m_ui.heightValue->setEnabled(false);
        m_ui.colorSpaceSelector->setEnabled(false);
        m_ui.colorFormatSelector->setEnabled(false);
    }

    updateUseSeparateRGBScriptsCheckbox();
    updatePreviewAvailability();
    settingsUpdated();
}

void PixelMathProcess::on_targetColorSpace_currentTextChanged(const QString&)
{
    updateUseSeparateRGBScriptsCheckbox();
}

void PixelMathProcess::currentTabChanged(int index)
{
    if (index >= 0 && index < 3)
    {
        updateImageSymbolsInEditors(true);
    }
    else if (index == 5)
    {
        updateImageSymbolsInEditors(true);
        updateSummaryTab();
    }
}

void PixelMathProcess::on_importButtonPushed()
{
    auto selectedFiles =
        process_utils::selectFiles(this, QStringLiteral("Import pixel math expression..."),
                                   QStringLiteral("__PIXEL_MATH_FOLDER__"), {QStringLiteral("Files (*.anpm)")});

    if (!selectedFiles.empty())
    {
        const QString file = selectedFiles.back();

        if (!m_ui.rgbkTextEdit->toPlainText().trimmed().isEmpty() ||
            !m_ui.greenTextEdit->toPlainText().trimmed().isEmpty() ||
            !m_ui.blueTextEdit->toPlainText().trimmed().isEmpty() ||
            !m_ui.alphaTextEdit->toPlainText().trimmed().isEmpty())
        {
            int ret = QMessageBox::No;
            process_utils::messageBoxYesNo(
                this, QStringLiteral("Import pixel math script"),
                QStringLiteral("This will override all the current content. Do you want to continue?"), true, &ret);

            if (ret == QMessageBox::No)
            {
                return;
            }
        }

        const an::Result<an::ui::processes::PixelMathSettings> read =
            an::ui::processes::readPixelMathSettingsFile(file);
        if (read.hasValue())
        {
            applySettings(*read);
            LOG_INFO("PixelMathProcess: Imported expression from file {}", file.toStdString());
        }
        else
        {
            LOG_WARNING("PixelMathProcess: {}", read.status().message());
            process_utils::notifyErrorMessage(this, QStringLiteral("Error importing pixel math script"),
                                              QString::fromStdString(read.status().message()));
        }

        m_ui.tabWidget->setCurrentIndex(0);
        updateImageSymbolsInEditors(true);
        updateSummaryTab();
    }
}

void PixelMathProcess::on_exportButtonPushed()
{
    auto selectedFiles =
        process_utils::saveFiles(this, QStringLiteral("Export pixel math expression..."), QString(),
                                 QStringLiteral("__PIXEL_MATH_FOLDER__"), {QStringLiteral("Files (*.anpm)")});

    if (!selectedFiles.empty())
    {
        const QString file = selectedFiles.back();
        const an::Status written = an::ui::processes::writePixelMathSettingsFile(file, settings());
        if (written.ok())
        {
            LOG_INFO("PixelMathProcess: Exported expression to file {}", file.toStdString());
        }
        else
        {
            LOG_WARNING("PixelMathProcess: {}", written.message());
            process_utils::notifyErrorMessage(this, QStringLiteral("Error exporting pixel math script"),
                                              QString::fromStdString(written.message()));
        }
    }
}

void PixelMathProcess::initialize()
{
    m_ui.tabWidget->setTabText(0, "RGB/K");
    m_ui.tabWidget->setTabEnabled(1, false);
    m_ui.tabWidget->setTabEnabled(2, false);

    m_ui.outputModeSelector->setCurrentText("Replace target image");
    m_ui.newImadeIdEdit->setEnabled(false);
    m_ui.widthValue->setEnabled(false);
    m_ui.heightValue->setEnabled(false);
    m_ui.colorSpaceSelector->setEnabled(false);
    m_ui.colorFormatSelector->setEnabled(false);

    // The expression tabs offered are the output's channels, as a change of target or output mode decides them: the
    // alpha tab only for an output with an alpha channel, since its expression is read for a fourth channel alone.
    updateUseSeparateRGBScriptsCheckbox();

    initializeTables();
}

void PixelMathProcess::initializeFunctionTable(TableWidget* functionTable, const QStringList& functions)
{
    functionTable->setAlternatingRowColors(true);

    functionTable->setColumnCount(1);
    functionTable->setHeaderLabels({"Functions"});
    functionTable->setupSelectionColors();
    functionTable->verticalHeader()->setDefaultSectionSize(10);

    functionTable->clearContents();
    functionTable->setRowCount(static_cast<int>(functions.size()));
    functionTable->setSortingEnabled(false);
    int currentRow = 0;
    for (const QString& function : functions)
    {
        auto item = new QTableWidgetItem(function);
        item->setToolTip(PixelMathEditControl::getDocForFunctionOrOperator(function));
        functionTable->setItem(currentRow, 0, item);

        currentRow++;
    }
}

void PixelMathProcess::initializeOperatorTable(TableWidget* operatorTable, const QStringList& operators)
{
    operatorTable->setAlternatingRowColors(true);

    operatorTable->setColumnCount(1);
    operatorTable->setHeaderLabels({"Operators"});
    operatorTable->setupSelectionColors();
    operatorTable->verticalHeader()->setDefaultSectionSize(10);

    operatorTable->clearContents();
    operatorTable->setRowCount(static_cast<int>(operators.size()));
    operatorTable->setSortingEnabled(false);
    int currentRow = 0;
    for (const QString& op : operators)
    {
        auto item = new QTableWidgetItem(op);
        item->setToolTip(PixelMathEditControl::getDocForFunctionOrOperator(op));
        operatorTable->setItem(currentRow, 0, item);

        currentRow++;
    }
}

std::map<std::string, double> PixelMathProcess::symbolMap(const QString& text) const
{
    std::map<std::string, double> symbols;
    for (const an::ui::processes::PixelMathSymbol& symbol :
         an::ui::processes::parsePixelMathSymbols(text.toStdString()))
    {
        symbols[symbol.name] = symbol.value;
    }
    return symbols;
}

void PixelMathProcess::initializeSymbolTable(TableWidget* symbolTable)
{
    const std::map<std::string, double> localsSymbolsMap = symbolMap(m_ui.localSymbolsTextEdit->toPlainText());
    const std::map<std::string, double> globalsSymbolsMap = symbolMap(m_ui.globalSymbolsTextEdit->toPlainText());

    const std::map<QString, QString> macros = {
        {"$T", "Target image"}, {"$A", "Active image"}, {"$M", "Target image mask"}};

    std::vector<std::string> images;
    for (auto* viewControl : process_utils::listViewControls())
    {
        if (viewControl)
        {
            images.push_back(viewControl->getUniqueName());
        }
    }

    int count = (int)(localsSymbolsMap.size() + globalsSymbolsMap.size() + macros.size() + images.size());

    symbolTable->setAlternatingRowColors(true);

    symbolTable->setColumnCount(2);
    symbolTable->setHeaderLabels({"Symbol", "Type"});
    symbolTable->setupSelectionColors();
    symbolTable->verticalHeader()->setDefaultSectionSize(10);

    symbolTable->clearContents();
    symbolTable->setRowCount(count);
    symbolTable->setSortingEnabled(false);

    int currentRow = 0;

    for (auto& it : macros)
    {
        symbolTable->setItem(currentRow, 0, new QTableWidgetItem(it.first));
        auto typeItem = new QTableWidgetItem(it.second);
        typeItem->setToolTip(it.second);
        symbolTable->setItem(currentRow, 1, typeItem);

        currentRow++;
    }

    for (auto& it : localsSymbolsMap)
    {
        symbolTable->setItem(currentRow, 0, new QTableWidgetItem(QString::fromStdString(it.first)));
        symbolTable->setItem(currentRow, 1, new QTableWidgetItem("Local symbol"));

        currentRow++;
    }

    for (auto& it : globalsSymbolsMap)
    {
        symbolTable->setItem(currentRow, 0, new QTableWidgetItem(QString::fromStdString(it.first)));
        symbolTable->setItem(currentRow, 1, new QTableWidgetItem("Global symbol"));

        currentRow++;
    }

    for (auto& it : images)
    {
        symbolTable->setItem(currentRow, 0, new QTableWidgetItem(QString::fromStdString(it)));
        symbolTable->setItem(currentRow, 1, new QTableWidgetItem("Image"));

        currentRow++;
    }
}

void PixelMathProcess::initializeTables()
{
    // The engine's language: every function name its tables answer to, the special ones beside them, and every
    // operator its syntax defines.
    const an::ui::PixelMathVocabulary vocabulary = an::ui::pixelMathVocabulary();
    QStringList functions = vocabulary.functions;
    functions.append(vocabulary.specialFunctions);
    std::sort(functions.begin(), functions.end(),
              [](const QString& a, const QString& b) { return QString::compare(a, b, Qt::CaseInsensitive) < 0; });

    initializeFunctionTable(m_ui.functionsTableWidget1, functions);
    initializeFunctionTable(m_ui.functionsTableWidget2, functions);
    initializeFunctionTable(m_ui.functionsTableWidget3, functions);
    initializeFunctionTable(m_ui.functionsTableWidget4, functions);

    initializeOperatorTable(m_ui.operatorsTableWidget1, vocabulary.operators);
    initializeOperatorTable(m_ui.operatorsTableWidget2, vocabulary.operators);
    initializeOperatorTable(m_ui.operatorsTableWidget3, vocabulary.operators);
    initializeOperatorTable(m_ui.operatorsTableWidget4, vocabulary.operators);

    initializeSymbolTable(m_ui.symbolsTableWidget1);
    initializeSymbolTable(m_ui.symbolsTableWidget2);
    initializeSymbolTable(m_ui.symbolsTableWidget3);
    initializeSymbolTable(m_ui.symbolsTableWidget4);
}

void PixelMathProcess::updateImageListInEditors(bool rehighlight)
{
    std::vector<std::string> vControls;
    for (auto* viewControl : process_utils::listViewControls())
    {
        if (viewControl)
        {
            vControls.push_back(viewControl->getUniqueName());
        }
    }

    // Add the special macros:
    vControls.push_back("$T");
    vControls.push_back("$A");
    vControls.push_back("$M"); // If any

    m_ui.rgbkTextEdit->getHighlighter()->setImageList(vControls);
    m_ui.alphaTextEdit->getHighlighter()->setImageList(vControls);
    m_ui.summaryTextEdit->getHighlighter()->setImageList(vControls);

    initializeSymbolTable(m_ui.symbolsTableWidget1);
    initializeSymbolTable(m_ui.symbolsTableWidget4);

    if (useSeparateRGBScripts())
    {
        m_ui.greenTextEdit->getHighlighter()->setImageList(vControls);
        m_ui.blueTextEdit->getHighlighter()->setImageList(vControls);

        initializeSymbolTable(m_ui.symbolsTableWidget2);
        initializeSymbolTable(m_ui.symbolsTableWidget3);
    }

    if (rehighlight)
    {
        m_ui.rgbkTextEdit->getHighlighter()->rehighlight();
        m_ui.alphaTextEdit->getHighlighter()->rehighlight();
        m_ui.summaryTextEdit->getHighlighter()->rehighlight();

        if (useSeparateRGBScripts())
        {
            m_ui.greenTextEdit->getHighlighter()->rehighlight();
            m_ui.blueTextEdit->getHighlighter()->rehighlight();
        }
    }
}

void PixelMathProcess::updateImageSymbolsInEditors(bool rehighlight)
{
    const std::map<std::string, double> localsSymbolsMap = symbolMap(m_ui.localSymbolsTextEdit->toPlainText());
    const std::map<std::string, double> globalsSymbolsMap = symbolMap(m_ui.globalSymbolsTextEdit->toPlainText());

    m_ui.rgbkTextEdit->getHighlighter()->setSymbolMap(localsSymbolsMap, globalsSymbolsMap);
    m_ui.alphaTextEdit->getHighlighter()->setSymbolMap(localsSymbolsMap, globalsSymbolsMap);
    m_ui.summaryTextEdit->getHighlighter()->setSymbolMap(localsSymbolsMap, globalsSymbolsMap);

    initializeSymbolTable(m_ui.symbolsTableWidget1);
    initializeSymbolTable(m_ui.symbolsTableWidget4);

    if (useSeparateRGBScripts())
    {
        m_ui.greenTextEdit->getHighlighter()->setSymbolMap(localsSymbolsMap, globalsSymbolsMap);
        m_ui.blueTextEdit->getHighlighter()->setSymbolMap(localsSymbolsMap, globalsSymbolsMap);

        initializeSymbolTable(m_ui.symbolsTableWidget2);
        initializeSymbolTable(m_ui.symbolsTableWidget3);
    }

    if (rehighlight)
    {
        m_ui.rgbkTextEdit->getHighlighter()->rehighlight();
        m_ui.alphaTextEdit->getHighlighter()->rehighlight();
        m_ui.summaryTextEdit->getHighlighter()->rehighlight();

        if (useSeparateRGBScripts())
        {
            m_ui.greenTextEdit->getHighlighter()->rehighlight();
            m_ui.blueTextEdit->getHighlighter()->rehighlight();
        }
    }
}

void PixelMathProcess::updateTargetImageInEditors()
{
    m_ui.rgbkTextEdit->setTargetImageRealName(m_image_view_control->getUniqueName());
    m_ui.alphaTextEdit->setTargetImageRealName(m_image_view_control->getUniqueName());
    m_ui.summaryTextEdit->setTargetImageRealName(m_image_view_control->getUniqueName());

    if (useSeparateRGBScripts())
    {
        m_ui.greenTextEdit->setTargetImageRealName(m_image_view_control->getUniqueName());
        m_ui.blueTextEdit->setTargetImageRealName(m_image_view_control->getUniqueName());
    }
}

void PixelMathProcess::updateSummaryTab()
{
    QString summary;

    if (useSeparateRGBScripts())
    {
        auto tmpText = m_ui.rgbkTextEdit->toPlainText().trimmed();
        if (!tmpText.isEmpty())
        {
            summary += "// *****************************\n";
            summary += "//              Red:            \n";
            summary += "// *****************************\n\n";
            summary += tmpText;

            summary += "\n\n";
        }

        tmpText = m_ui.greenTextEdit->toPlainText().trimmed();
        if (!tmpText.isEmpty())
        {
            summary += "// *****************************\n";
            summary += "//              Green:          \n";
            summary += "// *****************************\n\n";
            summary += tmpText;

            summary += "\n\n";
        }

        tmpText = m_ui.blueTextEdit->toPlainText().trimmed();
        if (!tmpText.isEmpty())
        {
            summary += "// *****************************\n";
            summary += "//              Blue:           \n";
            summary += "// *****************************\n\n";
            summary += tmpText;

            summary += "\n\n";
        }
    }
    else
    {
        auto tmpText = m_ui.rgbkTextEdit->toPlainText().trimmed();
        if (!tmpText.isEmpty())
        {
            summary += "// *****************************\n";
            summary += "//              RGB/K:          \n";
            summary += "// *****************************\n\n";
            summary += tmpText;

            summary += "\n\n";
        }
    }

    auto tmpText = m_ui.alphaTextEdit->toPlainText().trimmed();
    if (!tmpText.isEmpty())
    {
        summary += "// *****************************\n";
        summary += "//              Alpha:          \n";
        summary += "// *****************************\n\n";
        summary += tmpText;

        summary += "\n\n";
    }

    auto tmpLocalSymbolsText = m_ui.localSymbolsTextEdit->toPlainText().trimmed();
    auto tmpglobalSymbolsText = m_ui.globalSymbolsTextEdit->toPlainText().trimmed();
    if (!tmpLocalSymbolsText.isEmpty() || !tmpglobalSymbolsText.isEmpty())
    {
        summary += "// *****************************\n";
        summary += "//              Symbols:          \n";
        summary += "// *****************************\n\n";
        if (!tmpLocalSymbolsText.isEmpty())
        {
            summary += "// Local symbols:\n";
            summary += tmpLocalSymbolsText;
            summary += "\n\n";
        }

        if (!tmpglobalSymbolsText.isEmpty())
        {
            summary += "// Global symbols:\n";
            summary += tmpglobalSymbolsText;
            summary += "\n\n";
        }
    }

    m_ui.summaryTextEdit->setPlainText(summary);
}

bool PixelMathProcess::useSeparateRGBScripts() const
{
    // One expression per colour channel is offered for an output of three channels or more, and read from what offers
    // it rather than from the box's enabled state, which a run in progress takes away with every other control's.
    bool offered = false;
    if (m_ui.outputModeSelector->currentText() == "Create new image" &&
        m_ui.colorSpaceSelector->currentText() != "As target")
    {
        offered = m_ui.colorSpaceSelector->currentText() != "Grayscale";
    }
    else
    {
        offered = targetChannelCount() >= 3u;
    }
    return offered && !m_ui.useSingleRGBKExpression->isChecked();
}

std::uint32_t PixelMathProcess::targetChannelCount() const
{
    const std::optional<an::ImageDescriptor> described =
        m_image_view_control != nullptr ? m_image_view_control->imageDescriptor() : std::nullopt;
    return described.has_value() ? described->extent().channelCount() : 1u;
}

void PixelMathProcess::updateUseSeparateRGBScriptsCheckbox()
{
    bool fromTarget = false;
    if (m_ui.outputModeSelector->currentText() == "Create new image")
    {
        auto cSpaceStr = m_ui.colorSpaceSelector->currentText();

        if (cSpaceStr == "As target")
        {
            fromTarget = true;
        }
        else if (cSpaceStr == "Grayscale")
        {
            m_ui.useSingleRGBKExpression->setEnabled(false);

            m_ui.tabWidget->setTabText(0, "RGB/K");
            m_ui.tabWidget->setTabEnabled(1, false);
            m_ui.tabWidget->setTabEnabled(2, false);
            m_ui.tabWidget->setTabEnabled(3, false);
        }
        else
        {
            m_ui.useSingleRGBKExpression->setEnabled(true);

            if (m_ui.useSingleRGBKExpression->isChecked())
            {
                m_ui.tabWidget->setTabText(0, "RGB/K");
                m_ui.tabWidget->setTabEnabled(1, false);
                m_ui.tabWidget->setTabEnabled(2, false);
            }
            else
            {
                m_ui.tabWidget->setTabText(0, "R");
                m_ui.tabWidget->setTabEnabled(1, true);
                m_ui.tabWidget->setTabEnabled(2, true);
            }

            m_ui.tabWidget->setTabEnabled(3, cSpaceStr == "RGBA");
        }
    }
    else
    {
        fromTarget = true;
    }

    if (fromTarget)
    {
        const std::uint32_t channels = targetChannelCount();
        if (channels >= 3u)
        {
            m_ui.useSingleRGBKExpression->setEnabled(true);

            if (m_ui.useSingleRGBKExpression->isChecked())
            {
                m_ui.tabWidget->setTabText(0, "RGB/K");
                m_ui.tabWidget->setTabEnabled(1, false);
                m_ui.tabWidget->setTabEnabled(2, false);
            }
            else
            {
                m_ui.tabWidget->setTabText(0, "R");
                m_ui.tabWidget->setTabEnabled(1, true);
                m_ui.tabWidget->setTabEnabled(2, true);
            }

            m_ui.tabWidget->setTabEnabled(3, channels == 4u);
        }
        else
        {
            m_ui.useSingleRGBKExpression->setChecked(true);
            m_ui.useSingleRGBKExpression->setEnabled(false);

            m_ui.tabWidget->setTabText(0, "RGB/K");
            m_ui.tabWidget->setTabEnabled(1, false);
            m_ui.tabWidget->setTabEnabled(2, false);

            m_ui.tabWidget->setTabEnabled(3, false);
        }
    }
}

void PixelMathProcess::executeNewImage()
{
    using namespace an::ui::processes;
    if (m_ExecutionInProgress || !m_image_view_control->hasImage())
    {
        return;
    }
    // The dialog and the images every view holds are read here, on the GUI thread; the run reads only these, and leases
    // the ones its expressions name before it is admitted.
    const PixelMathSettings asked = settings();
    const PixelMathImageSet images = imageSet();
    const std::uint64_t seed = currentSeed();

    m_ExecutionInProgress = true;
    m_ui.buttonBox->button(QDialogButtonBox::Apply)->setEnabled(false);
    m_ui.buttonBox->button(QDialogButtonBox::Close)->setEnabled(false);

    LOG_INFO("Executing process '{}' on {} '{}' with random seed {}... ", getProcessName(),
             m_image_view_control->isSequence() ? "sequence" : "image", m_image_view_control->getUniqueName(), seed);

    // A sequence's frames are run in order, each drawing its random numbers from a seed of its own.
    auto frames = std::make_shared<std::atomic<std::uint64_t>>(0u);
    const auto runOnce = [asked, images, seed, frames](const an::ui::ExecutionScope& scope,
                                                       const an::ui::ProcessSource& source) {
        const std::uint64_t frame = frames->fetch_add(1u);
        return runPixelMath(scope, source, asked, images, pixelMathFrameSeed(seed, frame));
    };

    QPointer<PixelMathProcess> guard(this);
    const auto done = [guard](const GeometryRunOutcome& outcome) {
        if (guard)
        {
            guard->finishRun(outcome);
        }
    };
    const std::string named = QString::fromStdString(asked.newImageId).trimmed().toStdString();
    NewViewsRunRequest request;
    request.words = runWords(*m_image_view_control);
    request.imageOutputs = {
        NewViewOutput{.name = named.empty() ? kPixelMathDefaultImageName : named, .history = kPixelMathImageHistory}};
    request.sequenceOutputs = {NewViewOutput{.name = named.empty() ? kPixelMathDefaultSequenceName : named,
                                             .history = kPixelMathSequenceHistory}};
    request.operation =
        [runOnce](const an::ui::ExecutionScope& scope,
                  const an::ui::ProcessSource& source) -> an::Result<std::vector<an::consumer::ImageAsset>> {
        an::Result<an::consumer::ImageAsset> made = runOnce(scope, source);
        if (!made.hasValue())
        {
            return made.status();
        }
        std::vector<an::consumer::ImageAsset> one;
        one.push_back(std::move(*made));
        return one;
    };
    request.readDemosaiced = m_image_view_control->isSequence() && m_image_view_control->isSequenceAutodebayerEnabled();
    request.showDemosaiced = false;
    request.reads = pixelMathImagesRead(asked, images);
    request.stop = beginRunStop();
    request.inFlight = beginRunInFlight();
    request.process = this;
    request.admissionHook = admissionHook();
    runToNewViews(*m_image_view_control, std::move(request), done);
}

void PixelMathProcess::finishRun(const an::ui::processes::GeometryRunOutcome& outcome)
{
    m_ExecutionInProgress = false;
    if (outcome.published)
    {
        LOG_INFO("Process '{}' executed successfully on '{}'", getProcessName(),
                 m_image_view_control != nullptr ? m_image_view_control->getUniqueName() : std::string());
        // An Apply draws new numbers: the next one draws from a seed of its own.
        m_seed.reset();
    }
    if (m_ProcessCloseRequested)
    {
        close();
        return;
    }
    m_ui.buttonBox->button(QDialogButtonBox::Apply)->setEnabled(true);
    m_ui.buttonBox->button(QDialogButtonBox::Close)->setEnabled(true);
}

std::uint64_t PixelMathProcess::currentSeed() const
{
    if (!m_seed.has_value())
    {
        m_seed = drawRandomSeed();
    }
    return *m_seed;
}

bool PixelMathProcess::isPreviewEnabled() const
{
    return m_ui.preview->isChecked();
}

void PixelMathProcess::enablePreview(bool enabled)
{
    m_ui.preview->setChecked(enabled);
}

void PixelMathProcess::updatePreviewAvailability()
{
    // A new image has its own size and channels, which no view of the target shows: it has no preview.
    const bool replaces = m_ui.outputModeSelector->currentIndex() != 1;
    if (!replaces && m_ui.preview->isChecked())
    {
        m_ui.preview->setChecked(false);
    }
    m_ui.preview->setEnabled(replaces);
}

PixelMathParams PixelMathProcess::getParams() const
{
    PixelMathParams params;
    params.settings = settings();
    params.images = imageSet();
    params.seed = currentSeed();
    params.target = m_image_view_control != nullptr ? m_image_view_control->document().asset() : nullptr;
    params.area = previewArea();
    params.kept = m_kept;
    if (params.settings.outputMode == an::ui::processes::PixelMathOutputMode::ReplaceTarget)
    {
        // Reading the expressions parses them and evaluates nothing, so it is done here, on the GUI thread.
        params.refusal =
            an::ui::processes::pixelMathRefusal(params.settings, params.images, (std::max)(1u, targetChannelCount()))
                .value_or(std::string());
    }
    return params;
}

void PixelMathProcess::settingsUpdatedImpl()
{
    // An expression that cannot be read is said on the page, and the preview shows the image as it is.
    const PixelMathParams params = getParams();
    const QString refusal = QString::fromStdString(params.refusal);
    if (!refusal.isEmpty() && m_ui.preview->isChecked())
    {
        if (refusal != m_refusalShown)
        {
            showProcessMessage(QStringLiteral("The expression cannot be previewed"), refusal,
                               ProcessMessageTone::Error);
            m_refusalShown = refusal;
        }
    }
    else if (!m_refusalShown.isEmpty())
    {
        if (processMessage().contains(m_refusalShown))
        {
            clearProcessMessage();
        }
        m_refusalShown.clear();
    }
}

void PixelMathProcess::enableProcessControlsImpl(bool enabled)
{
    m_ui.buttonBox->button(QDialogButtonBox::Apply)->setEnabled(enabled);
    m_ui.buttonBox->button(QDialogButtonBox::Close)->setEnabled(enabled);
}

an::ui::ProcessStep PixelMathProcess::describeTypedProcessStep(const PixelMathParams& params) const
{
    // The expression of every tab the run reads, as the tab is titled, the symbols it declares and the rescale.
    const an::ui::processes::PixelMathSettings& asked = params.settings;
    std::vector<std::string> parts;
    std::vector<an::ui::processes::PixelMathExpressionTab> named;
    for (const auto& [tab, text] :
         an::ui::processes::pixelMathChannelExpressions(asked, (std::max)(1u, targetChannelCount())))
    {
        if (std::find(named.begin(), named.end(), tab) != named.end())
        {
            continue;
        }
        named.push_back(tab);
        parts.push_back(fmt::format("{}: {}", an::ui::processes::pixelMathTabText(tab, asked.singleExpression), text));
    }
    if (!asked.localSymbols.empty())
    {
        parts.push_back(fmt::format("Local symbols: {}", asked.localSymbols));
    }
    if (!asked.globalSymbols.empty())
    {
        parts.push_back(fmt::format("Global symbols: {}", asked.globalSymbols));
    }
    parts.push_back(asked.rescale ? fmt::format("Rescale: {} to {}", asked.rescaleLow, asked.rescaleHigh)
                                  : std::string("Rescale: off"));
    std::string description;
    for (const std::string& part : parts)
    {
        description += (description.empty() ? "" : "; ") + part;
    }
    return an::ui::ProcessStep{.name = historyStepName(), .description = std::move(description)};
}

std::vector<std::shared_ptr<const an::consumer::ImageAsset>>
PixelMathProcess::typedImagesRead(const PixelMathParams& params) const
{
    return an::ui::processes::pixelMathImagesRead(params.settings, params.images);
}

bool PixelMathProcess::isTypedIdentity(const PixelMathParams& params) const
{
    // Expressions that cannot be read, and a new image, which no view of the target shows, preview the image as it is.
    return !params.refusal.empty() ||
           params.settings.outputMode != an::ui::processes::PixelMathOutputMode::ReplaceTarget;
}

bool PixelMathProcess::runOwnApply()
{
    if (m_ui.outputModeSelector->currentIndex() != 1)
    {
        return false;
    }
    executeNewImage();
    return true;
}

void PixelMathProcess::executeProcessCompletedImpl(const RTPreviewMode previewMode, const bool)
{
    // An Apply draws new numbers: the next preview and Apply draw from a seed of their own.
    if (previewMode == RTPreviewMode::NoPreview)
    {
        m_seed.reset();
        if (m_ui.preview->isChecked())
        {
            schedulePreviewProcessExecution();
        }
    }
}

an::Status PixelMathProcess::executeTypedProcessImpl(const an::ui::ProcessSource& source,
                                                     an::ui::ProcessDestination& destination,
                                                     const an::ui::ProcessRun& run, const PixelMathParams& params,
                                                     an::ui::ExecutionScope& scope)
{
    using namespace an::ui::processes;
    const std::uint64_t seed = pixelMathFrameSeed(params.seed, run.frame);
    if (!readsViewOfTarget(run, params.area))
    {
        an::Result<an::consumer::ImageAsset> made = runPixelMath(scope, source, params.settings, params.images, seed);
        if (!made.hasValue())
        {
            return made.status();
        }
        return destination.replace(std::move(*made));
    }

    // A preview area is the area of the whole image's result - every statistic, position, stated sample and random
    // number the whole image's - kept while what it was made of stays.
    if (params.target == nullptr || params.kept == nullptr)
    {
        return an::Status::failure(an::ErrorCode::NotInitialized, "the preview's image is not known");
    }
    const std::string key = keptKey(params, pixelMathImagesRead(params.settings, params.images));
    std::shared_ptr<const an::consumer::ImageAsset> whole;
    {
        const std::lock_guard<std::mutex> held(params.kept->mutex);
        if (params.kept->key == key)
        {
            whole = params.kept->whole;
        }
    }
    if (whole == nullptr)
    {
        // The framework holds the target still while a view of it is processed; a writer waiting for it means the
        // image is changing, and the preview is asked for again.
        an::Result<an::consumer::AssetReadLease> target = params.target->tryRead();
        if (!target.hasValue())
        {
            return an::Status::failure(an::ErrorCode::Cancelled, "the image changes; the preview is asked for again");
        }
        an::Result<an::consumer::ImageAsset> made =
            runPixelMath(scope, an::ui::ProcessSource::of(*target), params.settings, params.images, seed);
        if (!made.hasValue())
        {
            return made.status();
        }
        whole = std::make_shared<const an::consumer::ImageAsset>(std::move(*made));
        const std::lock_guard<std::mutex> held(params.kept->mutex);
        params.kept->key = key;
        params.kept->whole = whole;
    }
    an::Result<an::consumer::AssetReadLease> result = whole->read();
    if (!result.hasValue())
    {
        return result.status();
    }
    const an::ui::ProcessSource made = an::ui::ProcessSource::of(*result);
    an::Result<an::consumer::ImageAsset> area = an::ui::cropProcessRegion(
        scope.session(), scope.engine(), scope.execution(), made.image(), made.validity(), params.area);
    if (!area.hasValue())
    {
        return area.status();
    }
    return destination.replace(std::move(*area));
}
