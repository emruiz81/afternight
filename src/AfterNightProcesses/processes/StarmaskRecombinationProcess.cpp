// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

/// @file
/// The Starmask Recombination window: the selectors, the blend, the strength, the mask's source and the profile's
/// shape on the GUI thread - the starless image becoming the window's target, the stars and the mask snapshotted into
/// each run; a profile read on the thread pool under an operation of its own; and, on the run's worker, a profile's
/// mask painted by the engine and softened by its exact Gaussian when asked, then one engine composition written in
/// the higher of the two images' representations as a new image beside the starless one.

#include "stdafx.hpp"
#include "StarmaskRecombinationProcess.h"
#include "controls/IAppContext.h"
#include "controls/ImageSelectorTooltipBuilder.h"
#include "controls/ImageViewControl.h"
#include "controls/ProcessButtonIcons.h"
#include "controls/ProcessPageLayout.h"
#include "controls/StarsFilterControl.h"
#include "processes/CombinationProcessSupport.h"
#include "processes/ProcessCommonUtils.h"
#include "processes/StarProfileStars.h"
#include "session/IEngineSessionProvider.h"
#include "widgets/ImageViewWidget.h"

#include <AfterNightConsumerRuntime/EngineSession.h>

#include <AfterNightEngine/Algorithms/Spatial/Gaussian.h>
#include <AfterNightEngine/Core/ErrorCode.h>
#include <AfterNightEngine/Image/ImageTransfer.h>
#include <AfterNightEngine/Runtime/EngineContext.h>
#include <AfterNightEngine/Runtime/ExecutionContext.h>

#include <QCoreApplication>
#include <QPointer>
#include <QSignalBlocker>
#include <QThreadPool>

#include <array>
#include <atomic>
#include <utility>

namespace
{

constexpr const char* kBinaryAreas = "Binary Areas";

struct ShapeEntry
{
    const char* label;
    an::StarMaskShape shape;
};

constexpr std::array<ShapeEntry, 6u> kShapes{{
    {"Bell", an::StarMaskShape::Bell},
    {"Truncated Bell", an::StarMaskShape::TruncatedBell},
    {"Linear", an::StarMaskShape::Linear},
    {"Truncated Linear", an::StarMaskShape::TruncatedLinear},
    {"Cubic", an::StarMaskShape::Cubic},
    {"Quadratic", an::StarMaskShape::Quadratic},
}};

[[nodiscard]] an::Status refusal(an::ErrorCode code, std::string message)
{
    return an::Status::failure(code, std::move(message));
}

/// Runs a function on the GUI thread through the event loop, never waited on.
void postToGui(std::function<void()> function)
{
    if (QCoreApplication* application = QCoreApplication::instance())
    {
        QMetaObject::invokeMethod(application, std::move(function), Qt::QueuedConnection);
    }
}

/// The mask painted from the profile's stars: a Float32 grey image of the starless image's size, every star a filled
/// ellipse of its fit scaled and softened, or a shaped area; held as coverages in the unit interval.
[[nodiscard]] an::Result<an::consumer::ImageAsset> paintProfileMask(const an::ui::ExecutionScope& scope,
                                                                    const an::ImageDescriptor& starless,
                                                                    const StarmaskRecombinationParams& params)
{
    const an::Result<an::ImageDescriptor> described =
        process_utils::compositionDescriptor(starless, 1u, an::SampleType::Float32, scope.engine().limits());
    if (!described.hasValue())
    {
        return described.status();
    }
    const an::ExecutionContext& execution = scope.execution();
    const std::span<const an::DetectedStar> stars = *params.profileStars;
    an::Result<an::consumer::ImageAsset> painted = process_utils::composeImage(
        scope, *described, an::ImageMetadata{}, [&](void* samples, const an::ImageLayout& layout) -> an::Status {
            const an::Result<an::StarMaskResult> ran =
                params.binaryAreas
                    ? an::paintEllipticalStarMask(execution, stars,
                                                  an::StarMaskEllipseRequest{.sizeScale = params.scaleFactor},
                                                  an::SampleType::Float32, samples, layout)
                    : an::paintShapedStarMask(execution, stars, params.shape, an::SampleType::Float32, samples, layout);
            return ran.hasValue() ? an::Status::success() : ran.status();
        });
    if (!painted.hasValue() || !params.binaryAreas || params.softenEdges <= 0.0)
    {
        return painted;
    }
    // The filled ellipses softened by the exact Gaussian of the stated deviation.
    an::GaussianRequest request;
    request.sigmaX = params.softenEdges;
    request.sigmaY = params.softenEdges;
    const an::Result<an::GaussianPlan> plan = an::planGaussianBlur(request);
    if (!plan.hasValue())
    {
        return plan.status();
    }
    an::Result<an::consumer::AssetReadLease> lease = painted->read(execution.stopToken());
    if (!lease.hasValue())
    {
        return lease.status();
    }
    an::Result<std::unique_ptr<process_utils::BoundImage>> bound =
        process_utils::BoundImage::bind(an::ui::ProcessSource::of(*lease));
    if (!bound.hasValue())
    {
        return bound.status();
    }
    return process_utils::composeImage(
        scope, *described, an::ImageMetadata{}, [&](void* samples, const an::ImageLayout& layout) -> an::Status {
            const an::Result<an::SpatialFilterResult> ran = an::blurImageGaussian(
                execution, an::SampleType::Float32, (*bound)->samples(), (*bound)->layout(), samples, layout, *plan);
            return ran.hasValue() ? an::Status::success() : ran.status();
        });
}

[[nodiscard]] an::StarMaskRecombinationSource recombinationSource(const process_utils::CompositionSource& bound)
{
    return an::StarMaskRecombinationSource{.descriptor = &bound.bound->descriptor(),
                                           .samples = bound.bound->samples(),
                                           .layout = &bound.bound->layout(),
                                           .validity = bound.bound->validity()};
}

} // namespace

namespace an::ui::processes::starmask_recombination_detail
{

std::optional<an::StarMaskShape> starMaskShapeFromLabel(const QString& label)
{
    for (const ShapeEntry& entry : kShapes)
    {
        if (label == QLatin1String(entry.label))
        {
            return entry.shape;
        }
    }
    return std::nullopt;
}

} // namespace an::ui::processes::starmask_recombination_detail

/// A profile read on its way: the generation a landing is checked against.
struct StarmaskRecombinationProcess::ProfileLoad
{
    std::atomic<std::uint64_t> generation{0u};
    bool loading = false;
};

StarmaskRecombinationProcess::StarmaskRecombinationProcess(QWidget* parent)
    : an::ui::TypedProcessControl<StarmaskRecombinationParams>(nullptr, getProcessNameStatic()),
      m_load(std::make_shared<ProfileLoad>())
{
    Q_UNUSED(parent);

    m_ui = an::ui::processes::buildStarmaskRecombinationProcessUi(this);
    setProcessDescription(QStringLiteral("Put stars back onto a starless image by addition or screen, at a strength, "
                                         "through a mask from an image or a star profile."));

    for (QGroupBox* group : {m_ui.groupBox, m_ui.recombinationGroupBox, m_ui.maskGroupBox, m_ui.profileGroupBox})
    {
        group->setFlat(true);
    }

    m_SupportTargetViewControlSelection = false;
    m_SupportPerChannelProcessing = false;
    m_ShowWaitingSpinner = true;
    m_SupportMasking = false;
    m_ImagePreviewLayout = m_ui.verticalLayout_2;
    m_MainHorizontalLayout = m_ui.horizontalLayoutMain;

    initializeStandardProcess(m_ui.horizontalLayoutMain, m_ui.verticalLayout_2, m_ui.preview, m_ui.buttonBox, nullptr,
                              nullptr, {.supportPerChannel = false, .showWaitingSpinner = true});
    // The box is handed over for a page's footer; Ok, Close and Reset are answered here.
    QObject::disconnect(m_ui.buttonBox, &QDialogButtonBox::clicked, this, nullptr);
    QObject::connect(m_ui.buttonBox, &QDialogButtonBox::clicked, this,
                     &StarmaskRecombinationProcess::on_dialog_box_button_clicked);
    for (QComboBox* selector : {m_ui.starmaskImage, m_ui.starlessImage, m_ui.maskImage})
    {
        QObject::connect(selector, &QComboBox::currentTextChanged, this, [this](const QString&) {
            validateSelectedImages();
            settingsUpdated();
        });
    }
    QObject::connect(m_ui.maskSource, &QComboBox::currentIndexChanged, this, [this](int) {
        profileChanged();
        validateSelectedImages();
        settingsUpdated();
    });
    QObject::connect(m_ui.blendSelector, &QComboBox::currentIndexChanged, this, [this](int) { settingsUpdated(); });
    QObject::connect(m_ui.invertMask, &QCheckBox::checkStateChanged, this,
                     [this](Qt::CheckState) { settingsUpdated(); });
    // A typed path is read when the field is left, not at every keystroke.
    QObject::connect(m_ui.starsProfile, &QLineEdit::editingFinished, this, [this]() {
        if (m_ui.starsProfile->text() != m_requestedProfile)
        {
            on_starsProfile_Changed(m_ui.starsProfile->text());
        }
    });
    QObject::connect(m_ui.openStarsProfileButton, &QPushButton::released, this,
                     &StarmaskRecombinationProcess::on_openStarsProfileButtonPushed);
    QObject::connect(m_ui.reloadStarsProfileButton, &QPushButton::released, this,
                     [this]() { on_starsProfile_Changed(m_ui.starsProfile->text()); });
    QObject::connect(m_ui.clearProfileButton, &QPushButton::released, this, [this]() {
        m_ui.starsProfile->setText(QString());
        on_starsProfile_Changed(QString());
    });
    QObject::connect(m_ui.starsFilterButton, &QPushButton::released, this,
                     &StarmaskRecombinationProcess::on_starsFilterButtonPushed);
    QObject::connect(m_ui.showStarProfiles, &QCheckBox::checkStateChanged, this,
                     [this](Qt::CheckState) { showProfileStars(); });
    QObject::connect(m_ui.shapeSelector, &QComboBox::currentTextChanged, this,
                     &StarmaskRecombinationProcess::on_shapeSelector_currentTextChanged);

    INIT_D_SPINBOX_CTRL(starsStrengthControl, m_ui.starsStrengthValue, m_ui.starsStrengthSlider,
                        [this](double) { settingsUpdated(); });
    INIT_D_SPINBOX_CTRL(tightenEdgesControl, m_ui.tightenEdgesValue, m_ui.tightenEdgesSlider,
                        [this](double) { settingsUpdated(); });
    INIT_D_SPINBOX_CTRL(scaleFactorControl, m_ui.scaleFactorValue, m_ui.scaleFactorSlider, [this](double value) {
        if (m_starSelectionController && m_ui.showStarProfiles->isChecked())
        {
            m_starSelectionController->setStarSelectionScaleFactor(static_cast<float>(value));
        }
        settingsUpdated();
    });
    INIT_D_SPINBOX_CTRL(softenEdgesControl, m_ui.softenEdgesValue, m_ui.softenEdgesSlider,
                        [this](double) { settingsUpdated(); });
    INIT_D_SPINBOX_CTRL(percentPixelIncreaseControl, m_ui.percentPixelIncreaseValue, m_ui.percentPixelIncreaseSlider,
                        [this](double) { settingsUpdated(); });
    INIT_SPINBOX_CTRL(pixelIncreaseControl, m_ui.pixelIncreaseValue, m_ui.pixelIncreaseSlider,
                      [this](int) { settingsUpdated(); });

    setWindowTitle(QStringLiteral("Starmask Recombination"));

    setExecutionAutostretchSupported(true);
    refreshTheme();
    initialize();
}

StarmaskRecombinationProcess::~StarmaskRecombinationProcess()
{
    m_load->generation.fetch_add(1u);
    detachCurrentFilter();
}

std::string StarmaskRecombinationProcess::getProcessNameStatic()
{
    return "Starmask Recombination";
}

void StarmaskRecombinationProcess::refreshTheme()
{
    ImageProcessControl::refreshTheme();
    if (auto iconProvider = process_utils::currentIconProvider())
    {
        process_utils::applyDialogButtonBoxIcons(m_ui.buttonBox, iconProvider.get());
        m_ui.clearProfileButton->setIcon(iconProvider->getIcon(QStringLiteral("close")));
        m_ui.reloadStarsProfileButton->setIcon(iconProvider->getIcon(QStringLiteral("refresh")));
    }
}

void StarmaskRecombinationProcess::addViewToSelectors(const ImageViewControl* ctrl)
{
    const QString imageName = QString::fromUtf8(ctrl->getUniqueName());
    for (QComboBox* selector : {m_ui.starmaskImage, m_ui.starlessImage, m_ui.maskImage})
    {
        if (selector->findText(imageName) == -1)
        {
            selector->addItem(imageName);
            selector->setItemData(selector->count() - 1, an::ui::buildImageSelectorTooltip(ctrl), Qt::ToolTipRole);
        }
    }
}

void StarmaskRecombinationProcess::onViewControlCreated(const ImageViewControl* ctrl)
{
    addViewToSelectors(ctrl);
}

void StarmaskRecombinationProcess::onViewControlDestroyed(const ImageViewControl* ctrl)
{
    const QString imageName = QString::fromUtf8(ctrl->getUniqueName());
    for (QComboBox* selector : {m_ui.starmaskImage, m_ui.starlessImage, m_ui.maskImage})
    {
        const int idx = selector->findText(imageName);
        if (idx != -1)
        {
            if (selector->currentText() == imageName)
            {
                selector->setCurrentText(NO_IMAGE_STR);
            }
            selector->removeItem(idx);
        }
    }
    validateSelectedImages();
}

void StarmaskRecombinationProcess::onViewControlRenamed(const std::string& newName, const std::string& oldName,
                                                        const ImageViewControl* ctrl)
{
    const QString newImageName = QString::fromUtf8(newName);
    const QString oldImageName = QString::fromUtf8(oldName);
    for (QComboBox* selector : {m_ui.starmaskImage, m_ui.starlessImage, m_ui.maskImage})
    {
        const int idx = selector->findText(oldImageName);
        if (idx != -1)
        {
            selector->setItemText(idx, newImageName);
            selector->setItemData(idx, an::ui::buildImageSelectorTooltip(ctrl), Qt::ToolTipRole);
        }
    }
    validateSelectedImages();
}

void StarmaskRecombinationProcess::onViewControlUpdated(const ImageViewControl* ctrl)
{
    const QString name = QString::fromUtf8(ctrl->getUniqueName());
    if (ctrl == m_image_view_control || m_ui.starmaskImage->currentText() == name ||
        (currentMaskSource() == StarmaskRecombinationMask::Image && m_ui.maskImage->currentText() == name))
    {
        settingsUpdated();
    }
}

an::ui::StarListPtr StarmaskRecombinationProcess::getCurrentStarList()
{
    return m_profileStars;
}

void StarmaskRecombinationProcess::setCurrentStarList(const an::ui::StarListPtr& starList, bool fullUpdate)
{
    m_profileStars = starList ? starList : std::make_shared<const an::ui::StarList>();
    profileChanged();
    if (fullUpdate)
    {
        settingsUpdated();
    }
}

ImageViewControl* StarmaskRecombinationProcess::getViewControl()
{
    return m_rt_preview_view_control ? m_rt_preview_view_control : m_image_view_control;
}

void StarmaskRecombinationProcess::updateStarSelection(const an::ui::StarListPtr& starSelection)
{
    if (m_starSelectionController)
    {
        m_starSelectionController->updateStarSelection(starSelection);
    }
}

bool StarmaskRecombinationProcess::isForStarmaskRecombination()
{
    return true;
}

bool StarmaskRecombinationProcess::isPreviewEnabled()
{
    return m_ui.preview->isChecked();
}

void StarmaskRecombinationProcess::onStarSelected(size_t /*idx*/) {}

double StarmaskRecombinationProcess::getCurrentScaleFactor() const
{
    return scaleFactorControl->getValue();
}

void StarmaskRecombinationProcess::onApplicationClose()
{
    close();
}

bool StarmaskRecombinationProcess::isProfileLoading() const noexcept
{
    return m_load->loading;
}

std::weak_ptr<const void> StarmaskRecombinationProcess::profileLoadHandle() const noexcept
{
    return m_load;
}

std::size_t StarmaskRecombinationProcess::profileStarCount() const
{
    return m_profileStars ? m_profileStars->size() : 0u;
}

StarmaskRecombinationMask StarmaskRecombinationProcess::currentMaskSource() const
{
    return static_cast<StarmaskRecombinationMask>(m_ui.maskSource->currentData().toInt());
}

void StarmaskRecombinationProcess::initialize()
{
    for (QComboBox* selector : {m_ui.starmaskImage, m_ui.starlessImage, m_ui.maskImage})
    {
        const QSignalBlocker blocker(selector);
        selector->addItem(NO_IMAGE_STR);
    }
    for (auto* viewControl : process_utils::listViewControls())
    {
        if (viewControl != nullptr && viewControl->hasImage())
        {
            addViewToSelectors(viewControl);
        }
    }
    for (QComboBox* selector : {m_ui.starmaskImage, m_ui.starlessImage, m_ui.maskImage})
    {
        selector->setCurrentText(NO_IMAGE_STR);
    }
    {
        const QSignalBlocker blendBlocker(m_ui.blendSelector);
        m_ui.blendSelector->addItem(QStringLiteral("Add"), static_cast<int>(an::StarRecombinationBlend::Add));
        m_ui.blendSelector->addItem(QStringLiteral("Screen"), static_cast<int>(an::StarRecombinationBlend::Screen));
        const QSignalBlocker maskBlocker(m_ui.maskSource);
        m_ui.maskSource->addItem(QStringLiteral("None"), static_cast<int>(StarmaskRecombinationMask::None));
        m_ui.maskSource->addItem(QStringLiteral("Image"), static_cast<int>(StarmaskRecombinationMask::Image));
        m_ui.maskSource->addItem(QStringLiteral("Star Profile"), static_cast<int>(StarmaskRecombinationMask::Profile));
    }
    m_ui.shapeSelector->addItem(QLatin1String(kBinaryAreas));
    for (const ShapeEntry& entry : kShapes)
    {
        m_ui.shapeSelector->addItem(QLatin1String(entry.label));
    }
    resetSettings();

    profileChanged();
    validateSelectedImages();
    adjustSize();
    resize(m_DefaultSizeNoPreview);
}

void StarmaskRecombinationProcess::resetSettings()
{
    m_ui.blendSelector->setCurrentIndex(
        m_ui.blendSelector->findData(static_cast<int>(an::StarRecombinationBlend::Add)));
    starsStrengthControl->setValue(1.0);
    tightenEdgesControl->setValue(0.0);
    m_ui.maskSource->setCurrentIndex(m_ui.maskSource->findData(static_cast<int>(StarmaskRecombinationMask::None)));
    m_ui.invertMask->setChecked(false);
    scaleFactorControl->setValue(1.0);
    softenEdgesControl->setValue(2.0);
    percentPixelIncreaseControl->setValue(0.5);
    pixelIncreaseControl->setValue(0);
    m_ui.shapeSelector->setCurrentText(QLatin1String(kBinaryAreas));
    on_shapeSelector_currentTextChanged(m_ui.shapeSelector->currentText());
}

void StarmaskRecombinationProcess::validateSelectedImages()
{
    const QString starlessStr = m_ui.starlessImage->currentText();
    const QString starmaskStr = m_ui.starmaskImage->currentText();
    const QString maskStr = m_ui.maskImage->currentText();

    // The starless view is the window's target: the result is a new image beside it, carrying its record.
    ImageViewControl* starless = starlessStr == NO_IMAGE_STR || starlessStr.isEmpty()
                                     ? nullptr
                                     : process_utils::findViewControlByName(starlessStr);
    if (starless != nullptr && starless != m_image_view_control)
    {
        changeTargetViewControl(starless);
    }
    ImageViewControl* stars = starmaskStr == NO_IMAGE_STR || starmaskStr.isEmpty()
                                  ? nullptr
                                  : process_utils::findViewControlByName(starmaskStr);
    const StarmaskRecombinationMask source = currentMaskSource();
    const bool hasMaskImage =
        maskStr != NO_IMAGE_STR && !maskStr.isEmpty() && process_utils::findViewControlByName(maskStr) != nullptr;
    const bool loaded = profileStarCount() > 0u;
    m_ui.invertMask->setEnabled((source == StarmaskRecombinationMask::Image && hasMaskImage) ||
                                (source == StarmaskRecombinationMask::Profile && loaded));

    const bool ready = starless != nullptr && starless == m_image_view_control && stars != nullptr && stars->hasImage();
    QStringList missing;
    if (starless == nullptr)
    {
        missing.append(m_ui.label->text());
    }
    if (stars == nullptr || !stars->hasImage())
    {
        missing.append(m_ui.label_2->text());
    }
    setMissingInputs(missing);
    m_ui.preview->setEnabled(ready);
    if (ready)
    {
        if (isPreviewEnabled())
        {
            createPreviewControl();
        }
    }
    else if (isPreviewEnabled())
    {
        destroyPreviewControl();
    }
    m_ui.starsFilterButton->setEnabled(ready && loaded && source == StarmaskRecombinationMask::Profile);
    if ((!ready || source != StarmaskRecombinationMask::Profile) && m_CurrentFilter)
    {
        m_CurrentFilter->forceClose();
        m_CurrentFilter = nullptr;
    }
    m_ui.buttonBox->button(QDialogButtonBox::Ok)->setEnabled(ready);
}

void StarmaskRecombinationProcess::profileChanged()
{
    const StarmaskRecombinationMask source = currentMaskSource();
    const bool loaded = profileStarCount() > 0u;
    m_ui.label_4->setEnabled(source == StarmaskRecombinationMask::Image);
    m_ui.maskImage->setEnabled(source == StarmaskRecombinationMask::Image);
    m_ui.profileGroupBox->setEnabled(source == StarmaskRecombinationMask::Profile);
    m_ui.filteredStarsTxt->setText(QString::number(profileStarCount()));
    m_ui.filteredStarsTxt->setEnabled(loaded);
    m_ui.starsFilterButton->setEnabled(loaded && m_image_view_control != nullptr &&
                                       m_ui.starmaskImage->currentText() != NO_IMAGE_STR);
    m_ui.showStarProfiles->setEnabled(loaded);
    m_ui.label_6->setEnabled(loaded);
    m_ui.shapeSelector->setEnabled(loaded);
    m_ui.scaleFactorLabel->setEnabled(loaded);
    scaleFactorControl->setEnabled(loaded);
    m_ui.reloadStarsProfileButton->setEnabled(!m_ui.starsProfile->text().isEmpty());
    m_ui.clearProfileButton->setEnabled(!m_ui.starsProfile->text().isEmpty());
    on_shapeSelector_currentTextChanged(m_ui.shapeSelector->currentText());
    showProfileStars();
}

void StarmaskRecombinationProcess::showProfileStars()
{
    if (!m_starSelectionController)
    {
        return;
    }
    const bool show = currentMaskSource() == StarmaskRecombinationMask::Profile && m_ui.showStarProfiles->isChecked() &&
                      profileStarCount() > 0u;
    m_starSelectionController->enableStarSelection(show);
    if (show)
    {
        m_starSelectionController->setStarSelectionScaleFactor(static_cast<float>(scaleFactorControl->getValue()));
        m_starSelectionController->updateStarSelection(m_profileStars);
    }
}

void StarmaskRecombinationProcess::on_dialog_box_button_clicked(QAbstractButton* button)
{
    QDialogButtonBox* buttonBox = qobject_cast<QDialogButtonBox*>(sender());
    if (!buttonBox)
    {
        return;
    }
    const QDialogButtonBox::StandardButton sb = buttonBox->standardButton(button);
    if (sb == QDialogButtonBox::Ok)
    {
        m_IgnoreLastImageUpdatedEvent = true;
        applyProcess();
    }
    else if (sb == QDialogButtonBox::Reset)
    {
        resetSettings();
    }
    else if (sb == QDialogButtonBox::Close)
    {
        this->close();
    }
}

void StarmaskRecombinationProcess::on_starsProfile_Changed(const QString& text)
{
    m_requestedProfile = text;
    if (m_CurrentFilter)
    {
        m_CurrentFilter->forceClose();
        m_CurrentFilter = nullptr;
    }
    if (text.isEmpty())
    {
        m_load->generation.fetch_add(1u);
        m_load->loading = false;
        m_profileStars = std::make_shared<const an::ui::StarList>();
        profileChanged();
        validateSelectedImages();
        settingsUpdated();
        return;
    }
    loadProfile(text);
}

void StarmaskRecombinationProcess::loadProfile(const QString& path)
{
    auto* context = an::ui::appContext();
    an::ui::IEngineSessionProvider* provider = context ? context->getEngineSessionProvider() : nullptr;
    if (provider == nullptr)
    {
        return;
    }
    // Asking for a profile asks for its mask; the field shows the path asked for.
    m_requestedProfile = path;
    if (m_ui.starsProfile->text() != path)
    {
        const QSignalBlocker blocker(m_ui.starsProfile);
        m_ui.starsProfile->setText(path);
    }
    if (currentMaskSource() != StarmaskRecombinationMask::Profile)
    {
        m_ui.maskSource->setCurrentIndex(
            m_ui.maskSource->findData(static_cast<int>(StarmaskRecombinationMask::Profile)));
    }
    // The file is read on the thread pool under an operation of its own; the latest request wins.
    const std::uint64_t generation = m_load->generation.fetch_add(1u) + 1u;
    m_load->loading = true;
    const an::consumer::EngineSession* session = &provider->engineSession();
    QPointer<StarmaskRecombinationProcess> guard(this);
    // The worker holds what it shares with the window: the window may go while the worker has yet to start.
    const std::shared_ptr<ProfileLoad> load = m_load;
    const std::stop_token stop = windowStopToken();
    const std::string file = path.toUtf8().toStdString();
    QThreadPool::globalInstance()->start([session, guard, load, generation, stop, file]() {
        an::Result<an::ui::StarList> stars = refusal(an::ErrorCode::Cancelled, "the read was stopped");
        an::Result<an::ui::ExecutionScope> admitted = an::ui::ExecutionScope::admit(
            *session, an::ui::ExecutionRequest{.purpose = an::consumer::OperationPurpose::Preview, .stopToken = stop},
            an::ui::ExecutionObserver{});
        if (!admitted.hasValue())
        {
            stars = admitted.status();
        }
        else if (load->generation.load() == generation)
        {
            stars = process_utils::readProfileStars(admitted->execution(), file);
            admitted->finish(stars.hasValue() ? an::Status::success() : stars.status());
        }
        auto landing = std::make_shared<an::Result<an::ui::StarList>>(std::move(stars));
        postToGui([guard, load, generation, landing]() {
            if (!guard || load->generation.load() != generation)
            {
                return;
            }
            load->loading = false;
            if (!landing->hasValue())
            {
                guard->m_profileStars = std::make_shared<const an::ui::StarList>();
                guard->profileChanged();
                guard->validateSelectedImages();
                guard->notifyErrorMessage("Load Star Profile",
                                          QStringLiteral("Could NOT load the star profile file. Error message: ") +
                                              QString::fromUtf8(landing->status().message()));
                guard->settingsUpdated();
                return;
            }
            guard->m_profileStars = std::make_shared<const an::ui::StarList>(std::move(**landing));
            guard->profileChanged();
            guard->validateSelectedImages();
            guard->settingsUpdated();
        });
    });
}

void StarmaskRecombinationProcess::on_openStarsProfileButtonPushed()
{
    const QStringList selectedFiles = process_utils::selectFiles(this, QStringLiteral("Load star profile..."),
                                                                 QStringLiteral("__PROF_STAR_MASK_RECOMB_FOLDER__"),
                                                                 {QStringLiteral("Files (*.anstars)")});
    if (!selectedFiles.empty())
    {
        m_ui.starsProfile->setText(selectedFiles.back());
        on_starsProfile_Changed(selectedFiles.back());
    }
}

void StarmaskRecombinationProcess::on_starsFilterButtonPushed()
{
    auto* filter = new StarsFilterControl(this);
    filter->show();
}

void StarmaskRecombinationProcess::on_shapeSelector_currentTextChanged(const QString& text)
{
    const bool loaded = profileStarCount() > 0u;
    const bool binary = text == QLatin1String(kBinaryAreas);
    m_ui.label_7->setEnabled(loaded && binary);
    softenEdgesControl->setEnabled(loaded && binary);
    m_ui.label_8->setEnabled(loaded && !binary);
    percentPixelIncreaseControl->setEnabled(loaded && !binary);
    m_ui.label_9->setEnabled(loaded && !binary);
    pixelIncreaseControl->setEnabled(loaded && !binary);
    settingsUpdated();
}

bool StarmaskRecombinationProcess::isPreviewEnabled() const
{
    return m_ui.preview->isChecked();
}

void StarmaskRecombinationProcess::enablePreview(bool enabled)
{
    m_ui.preview->setChecked(enabled);
}

void StarmaskRecombinationProcess::settingsUpdatedImpl()
{
    m_ui.filteredStarsTxt->setText(QString::number(profileStarCount()));
}

void StarmaskRecombinationProcess::getBatchExecutionParameters(bool& createNewImage, bool& closeAtEnd,
                                                               bool& executeInBackground, std::string& newImageName)
{
    createNewImage = true;
    closeAtEnd = true;
    executeInBackground = true;
    newImageName = fmt::format("{} - {} - MERGED", m_image_view_control ? m_image_view_control->getUniqueName() : "",
                               m_ui.starmaskImage->currentText().toStdString());
}

void StarmaskRecombinationProcess::previewControlStarted()
{
    if (!m_rt_preview_view_control)
    {
        return;
    }
    m_starSelectionController =
        std::make_unique<ImageStarSelectionController>(m_rt_preview_view_control->getScrollArea(), this);
    m_starSelectionController->setListenerEnabled(true);
    m_starSelectionController->attachToViewWidget(m_rt_preview_view_control->getViewWidget());
    m_starSelectionController->setInputCaptureEnabled(false);
    if (auto* widget = m_starSelectionController->getViewWidget())
    {
        widget->enableQuickZoom(true);
    }
    showProfileStars();
    if (m_CurrentFilter && m_CurrentFilter->isPreviewEnabled() && isPreviewEnabled())
    {
        notifyFilterUpdated();
    }
}

void StarmaskRecombinationProcess::previewControlClosed()
{
    if (m_starSelectionController)
    {
        m_starSelectionController->destroy();
        m_starSelectionController.reset();
    }
}

an::Status StarmaskRecombinationProcess::executeTypedProcessImpl(const an::ui::ProcessSource& source,
                                                                 an::ui::ProcessDestination& destination,
                                                                 const an::ui::ProcessRun& run,
                                                                 const StarmaskRecombinationParams& params,
                                                                 an::ui::ExecutionScope& scope)
{
    if (!params.stars)
    {
        return run.isForPreview() ? an::Status::success()
                                  : refusal(an::ErrorCode::InvalidArgument, "select the star image to put back");
    }
    const std::optional<an::ImageDescriptor> starlessDescribed = source.descriptor();
    if (!starlessDescribed.has_value())
    {
        return refusal(an::ErrorCode::NotInitialized, "the starless image holds nothing");
    }
    an::Result<process_utils::LeasedImage> stars =
        process_utils::LeasedImage::read(scope, *params.stars, run, params.previewArea, *starlessDescribed);
    if (!stars.hasValue())
    {
        return stars.status();
    }
    const an::ui::ProcessSource starsSource = stars->source();
    const std::optional<an::ImageDescriptor> starsDescribed = starsSource.descriptor();
    if (!starsDescribed.has_value())
    {
        return refusal(an::ErrorCode::NotInitialized, "the star image holds nothing");
    }
    if (!process_utils::sameSize(*starlessDescribed, *starsDescribed) ||
        starlessDescribed->extent().channelCount() != starsDescribed->extent().channelCount())
    {
        return refusal(an::ErrorCode::IncompatibleArguments,
                       "the star image does not have the starless image's size and channels");
    }

    // The mask: an image cropped to a preview's area as the framework cropped the target, or one painted from the
    // profile's stars over the whole starless image and cropped the same way; none when the profile holds no star.
    std::optional<an::consumer::ImageAsset> painted;
    std::optional<process_utils::LeasedImage> mask;
    std::optional<an::ui::ProcessSource> maskSource;
    const an::consumer::ImageAsset* maskAsset = nullptr;
    if (params.maskSource == StarmaskRecombinationMask::Image && params.mask)
    {
        maskAsset = params.mask.get();
    }
    else if (params.maskSource == StarmaskRecombinationMask::Profile && params.profileStars &&
             !params.profileStars->empty())
    {
        const std::optional<an::ImageDescriptor> wholeDescribed = params.stars->descriptor();
        if (!wholeDescribed.has_value())
        {
            return refusal(an::ErrorCode::NotInitialized, "the star image holds nothing");
        }
        an::Result<an::consumer::ImageAsset> made = paintProfileMask(scope, *wholeDescribed, params);
        if (!made.hasValue())
        {
            return made.status();
        }
        painted.emplace(std::move(*made));
        maskAsset = &*painted;
    }
    if (maskAsset != nullptr)
    {
        an::Result<process_utils::LeasedImage> leased =
            process_utils::LeasedImage::read(scope, *maskAsset, run, params.previewArea, *starlessDescribed);
        if (!leased.hasValue())
        {
            return leased.status();
        }
        mask.emplace(std::move(*leased));
        maskSource.emplace(mask->source());
    }

    const an::Result<an::StarMaskRecombinationPlan> plan =
        an::planStarMaskRecombination(an::StarMaskRecombinationRequest{.blend = params.blend,
                                                                       .starStrength = params.strength,
                                                                       .edgeTightening = params.tightenEdges,
                                                                       .invertMask = params.invertMask});
    if (!plan.hasValue())
    {
        return plan.status();
    }
    // The result is in the higher of the two images' representations; an integer image is recombined in fractions of
    // full scale through a working copy, and the result narrowed back.
    const an::SampleType resultType = an::starMaskRecombinationSampleType(*plan, *starlessDescribed, *starsDescribed);
    const an::SampleType working = process_utils::compositionWorkingType(resultType);
    // Two physical images keep their sum above one; any other pair, and every pair a screen reads, is read as
    // fractions of full scale.
    const process_utils::PhysicalReading reading =
        params.blend == an::StarRecombinationBlend::Screen
            ? process_utils::PhysicalReading::AsFractions
            : process_utils::recombinationReading(*starlessDescribed, *starsDescribed);
    an::Result<std::unique_ptr<process_utils::CompositionSource>> starless =
        process_utils::bindForComposition(scope, source, working, reading);
    if (!starless.hasValue())
    {
        return starless.status();
    }
    an::Result<std::unique_ptr<process_utils::CompositionSource>> starsBound =
        process_utils::bindForComposition(scope, starsSource, working, reading);
    if (!starsBound.hasValue())
    {
        return starsBound.status();
    }
    std::unique_ptr<process_utils::CompositionSource> maskBound;
    if (maskSource.has_value())
    {
        an::Result<std::unique_ptr<process_utils::CompositionSource>> bound =
            process_utils::bindForComposition(scope, *maskSource, working, process_utils::PhysicalReading::AsFractions);
        if (!bound.hasValue())
        {
            return bound.status();
        }
        maskBound = std::move(*bound);
    }
    const an::Result<an::ImageDescriptor> described = process_utils::compositionDescriptor(
        *starlessDescribed, starlessDescribed->extent().channelCount(), resultType, scope.engine().limits());
    if (!described.hasValue())
    {
        return described.status();
    }
    an::Result<an::ImageMetadata> metadata = process_utils::recombinedResultMetadata(
        source.metadata(), *described,
        process_utils::CombinationRecord{.stateOperation = "starmask-recombination",
                                         .engineOperation = "an::recombineStarMask",
                                         .detail = describeTypedProcessStep(params).description,
                                         .linearity = process_utils::CombinationLinearity::Nonlinear});
    if (!metadata.hasValue())
    {
        return metadata.status();
    }
    const an::StarMaskRecombinationSource starlessBound = recombinationSource(**starless);
    const an::StarMaskRecombinationSource starsSourceBound = recombinationSource(**starsBound);
    std::optional<an::StarMaskRecombinationSource> maskSourceBound;
    if (maskBound)
    {
        maskSourceBound.emplace(recombinationSource(*maskBound));
    }
    const an::ExecutionContext& execution = scope.execution();
    an::Result<an::consumer::ImageAsset> composed = process_utils::composeNarrowed(
        scope, *described, std::move(*metadata), [&](void* samples, const an::ImageLayout& layout) -> an::Status {
            const an::Result<an::StarMaskRecombinationResult> ran =
                an::recombineStarMask(execution, *plan, starlessBound, starsSourceBound,
                                      maskSourceBound.has_value() ? &*maskSourceBound : nullptr, samples, layout);
            return ran.hasValue() ? an::Status::success() : ran.status();
        });
    if (!composed.hasValue())
    {
        return composed.status();
    }
    return destination.replace(std::move(*composed));
}

std::unique_ptr<an::ui::ProcessPageLayout> StarmaskRecombinationProcess::makePageLayout()
{
    // The row of the profile's stars and its filter is wider than the wide column: its check box goes under it.
    if (auto* const profile = qobject_cast<QBoxLayout*>(m_ui.profileGroupBox->layout()))
    {
        an::ui::processes::wrapRowUnder(*profile, {m_ui.showStarProfiles});
    }
    return ImageRTPreviewControl::makePageLayout();
}

an::ui::PreviewScaling StarmaskRecombinationProcess::previewScaling() const
{
    // The stars are put back pixel by pixel, weighed by the mask at the same place - a profile's mask painted over the
    // whole image and cut with it: an interactive frame runs at full scale over the part of the target the preview view
    // shows, the stars and the mask cut to the same part.
    return an::ui::PreviewScaling::NativeRegion;
}

std::uint32_t StarmaskRecombinationProcess::typedPreviewRegionMargin(const StarmaskRecombinationParams& params) const
{
    // Tightening the edges reads the three by three Sobel window around each pixel; nothing else reads a neighbour.
    return params.tightenEdges > 0.0 ? 1u : 0u;
}

an::ui::ProcessStep
StarmaskRecombinationProcess::describeTypedProcessStep(const StarmaskRecombinationParams& params) const
{
    std::string mask;
    if (params.maskSource == StarmaskRecombinationMask::Image && params.mask)
    {
        mask =
            fmt::format(", through mask '{}'{}", params.maskName.toStdString(), params.invertMask ? " inverted" : "");
    }
    else if (params.maskSource == StarmaskRecombinationMask::Profile)
    {
        const std::size_t count = params.profileStars ? params.profileStars->size() : 0u;
        mask = fmt::format(
            "; {} profiled stars as {}{}{}", count,
            params.binaryAreas
                ? fmt::format("binary areas scaled {:.2f}, softened {:.2f}", params.scaleFactor, params.softenEdges)
                : fmt::format("{} areas, percent increase {:.2f}, pixel increase {:.0f}",
                              params.shapeName.toStdString(), params.shape.sizeScale, params.shape.sizeIncrease),
            params.invertMask ? ", mask inverted" : "", count == 0u ? ", unmasked" : "");
    }
    return an::ui::ProcessStep{
        .name = historyStepName(),
        .description = fmt::format(
            "Starmask Recombination: Image created from starless image '{}' and starmask image '{}' using operation "
            "{}{}{}{}",
            params.starlessName.toStdString(), params.starsName.toStdString(),
            params.blend == an::StarRecombinationBlend::Screen ? "screen" : "add",
            params.strength != 1.0 ? fmt::format(", stars at strength {:.2f}", params.strength) : std::string(),
            params.tightenEdges > 0.0 ? fmt::format(", edges tightened {:.2f}", params.tightenEdges) : std::string(),
            mask)};
}

// The stars and the mask image: other views' images the body reads, leased before the run is admitted.
std::vector<std::shared_ptr<const an::consumer::ImageAsset>>
StarmaskRecombinationProcess::typedImagesRead(const StarmaskRecombinationParams& params) const
{
    return {params.stars, params.mask};
}

StarmaskRecombinationParams StarmaskRecombinationProcess::getParams() const
{
    StarmaskRecombinationParams params;
    params.starlessName = m_ui.starlessImage->currentText();
    params.starsName = m_ui.starmaskImage->currentText();
    if (params.starsName != NO_IMAGE_STR && !params.starsName.isEmpty())
    {
        if (auto* stars = process_utils::findViewControlByName(params.starsName); stars != nullptr && stars->hasImage())
        {
            params.stars = stars->document().asset();
        }
    }
    params.blend = static_cast<an::StarRecombinationBlend>(m_ui.blendSelector->currentData().toInt());
    params.strength = starsStrengthControl->getValue();
    params.tightenEdges = tightenEdgesControl->getValue();
    params.maskSource = currentMaskSource();
    if (params.maskSource == StarmaskRecombinationMask::Image)
    {
        params.maskName = m_ui.maskImage->currentText();
        if (params.maskName != NO_IMAGE_STR && !params.maskName.isEmpty())
        {
            if (auto* mask = process_utils::findViewControlByName(params.maskName); mask != nullptr && mask->hasImage())
            {
                params.mask = mask->document().asset();
            }
        }
    }
    else if (params.maskSource == StarmaskRecombinationMask::Profile)
    {
        params.profileStars = m_profileStars;
    }
    params.shapeName = m_ui.shapeSelector->currentText();
    const std::optional<an::StarMaskShape> shape =
        an::ui::processes::starmask_recombination_detail::starMaskShapeFromLabel(params.shapeName);
    params.binaryAreas = !shape.has_value();
    params.scaleFactor = scaleFactorControl->getValue();
    params.softenEdges = softenEdgesControl->getValue();
    params.shape.shape = shape.value_or(an::StarMaskShape::TruncatedBell);
    params.shape.minimumSize = 0.0;
    params.shape.maximumSize = 100.0;
    params.shape.sizeScale = (std::max)(percentPixelIncreaseControl->getValue(), 0.01);
    params.shape.sizeIncrease = static_cast<double>(pixelIncreaseControl->getValue());
    params.invertMask = m_ui.invertMask->isChecked();
    params.previewArea = previewArea();
    return params;
}
