// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#include "stdafx.hpp"

#include "controls/HomeContinueRow.h"

#include "components/AnTag.h"
#include "controls/DashboardSettings.h"
#include "controls/DashboardThumbnailCache.h"
#include "controls/DashboardUtils.h"
#include "controls/FeaturedFilePresenter.h"
#include "controls/IAppContext.h"
#include "theme/AnDesignTokens.h"
#include "theme/ComponentParts.h"
#include "theme/NightImage.h"
#include "widgets/FeaturedFileCard.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QVBoxLayout>
#include <verdigris/wobjectimpl.h>

#include <algorithm>

W_OBJECT_IMPL(an::ui::HomeContinueRow)

namespace an::ui
{

namespace
{

/// A card of the row: the second surface inside a hairline, its corners rounded. Across its top, edge to edge and cut
/// to those corners, a recent file's picture - in Night's form under Night, made off the GUI thread - takes the height
/// the card's text leaves; the card's head, its eyebrow and its tag, is laid over the picture's top, the eyebrow on a
/// pill of the scrim while there is a picture, as a tile's tag is, so the rest of the picture is left clear.
class RowCard final : public QWidget
{
public:
    explicit RowCard(QWidget* parent) : QWidget(parent)
    {
        auto* column = new QVBoxLayout(this);
        column->setContentsMargins(0, 0, 0, 0);
        column->setSpacing(0);
        m_picturePlace = new QWidget(this);
        m_picturePlace->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
        auto* over = new QVBoxLayout(m_picturePlace);
        over->setContentsMargins(parts::kHomeCardPadding, parts::kHomeCardPadding, parts::kHomeCardPadding, 0);
        over->setSpacing(0);
        m_head = new QHBoxLayout();
        m_head->setContentsMargins(0, 0, 0, 0);
        over->addLayout(m_head);
        over->addStretch(1);
        column->addWidget(m_picturePlace, 1);
        m_body = new QVBoxLayout();
        m_body->setContentsMargins(parts::kHomeCardPadding, parts::kHomeTilePadding, parts::kHomeCardPadding,
                                   parts::kHomeCardPadding);
        m_body->setSpacing(parts::kHomeTileGap / 2);
        column->addLayout(m_body);
    }

    /// Where the picture is; its name names it.
    [[nodiscard]] QWidget* picturePlace() const
    {
        return m_picturePlace;
    }

    /// The head laid over the picture's top.
    [[nodiscard]] QHBoxLayout* head() const
    {
        return m_head;
    }

    /// What is under the picture.
    [[nodiscard]] QVBoxLayout* body() const
    {
        return m_body;
    }

    /// The head's eyebrow, at its left; what is added to the head after it is at its right.
    void setEyebrow(HomeText* eyebrow)
    {
        m_eyebrow = eyebrow;
        m_head->addWidget(eyebrow, 0);
        m_head->addStretch(1);
        showEyebrow();
    }

    void setPicture(const QImage& picture)
    {
        if (picture.isNull())
        {
            m_picture.clear();
        }
        else
        {
            m_picture.setPicture(picture);
        }
        showEyebrow();
        update();
    }

    [[nodiscard]] bool hasPicture() const
    {
        return !m_picture.isNull();
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        const DesignTokens& t = tokens();
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QRectF place = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        QPainterPath shape;
        shape.addRoundedRect(place, parts::kHomeCardRadius, parts::kHomeCardRadius);
        painter.fillPath(shape, t.layers.surface2);

        painter.save();
        painter.setClipPath(shape);
        const QRect area = m_picturePlace->geometry();
        const QRectF picture(place.left(), place.top(), place.width(), area.bottom() + 1 - place.top());
        paintHomePicture(painter, picture, m_picture.shown(this, [this]() { update(); }), 0.0);
        if (hasPicture() && m_eyebrow != nullptr && !m_eyebrow->text().isEmpty())
        {
            // The eyebrow's text keeps its contrast on the scrim, a pill as high as a tag around it.
            const QRectF eyebrow(QPointF(m_eyebrow->mapTo(this, QPoint(0, 0))), QSizeF(m_eyebrow->size()));
            const qreal height = t.metrics.tag;
            painter.setPen(Qt::NoPen);
            painter.setBrush(t.colors.scrim);
            painter.drawRoundedRect(
                QRectF(eyebrow.left(), eyebrow.center().y() - height / 2.0, eyebrow.width(), height), parts::kTagRadius,
                parts::kTagRadius);
        }
        painter.restore();

        painter.setPen(QPen(t.colors.borderSubtle, 1.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(shape);
    }

private:
    void showEyebrow()
    {
        if (m_eyebrow != nullptr)
        {
            // On the picture its text is inset in its pill as a tag's is.
            const bool onPicture = hasPicture();
            const int inset = onPicture ? parts::kTagPadding : 0;
            m_eyebrow->setRole(onPicture ? HomeText::Role::CapsOnImage : HomeText::Role::Caps);
            m_eyebrow->setContentsMargins(inset, 0, inset, 0);
        }
    }

    QWidget* m_picturePlace = nullptr;
    QHBoxLayout* m_head = nullptr;
    QVBoxLayout* m_body = nullptr;
    HomeText* m_eyebrow = nullptr;
    NightPicture m_picture;
};

/// A card's eyebrow, at least as high as a tag: its pill over a picture is a tag's, and the heads of the row's cards
/// are as high whether a tag is beside the eyebrow or not.
class CardEyebrow final : public HomeText
{
public:
    CardEyebrow(const QString& text, QWidget* parent) : HomeText(Role::Caps, text, parent) {}

    [[nodiscard]] QSize sizeHint() const override
    {
        QSize hint = HomeText::sizeHint();
        hint.setHeight((std::max)(hint.height(), tokens().metrics.tag));
        return hint;
    }

    [[nodiscard]] QSize minimumSizeHint() const override
    {
        QSize hint = HomeText::minimumSizeHint();
        hint.setHeight((std::max)(hint.height(), tokens().metrics.tag));
        return hint;
    }
};

/// The size a side card's picture is decoded at: its place is never wider than the card nor taller than the row, and
/// is shown at up to twice its size on a high-density screen.
QSize sidePictureDecodeSize()
{
    return {parts::kHomeSideCardWidth * 2, parts::kHomeContinueRowHeight * 2};
}

QIcon providedIcon(const QString& name)
{
    if (IAppContext* context = appContext())
    {
        if (const IIconProviderPtr icons = context->getIconProvider())
        {
            return icons->getIcon(name);
        }
    }
    return {};
}

} // namespace

struct HomeContinueRow::Impl
{
    FeaturedFileCard* featured = nullptr;
    FeaturedFilePresenter* presenter = nullptr;
    std::unique_ptr<DashboardThumbnailCache> ownCache = std::make_unique<DashboardThumbnailCache>(64);
    DashboardThumbnailCache* cache = nullptr;
    HomeRecentProbe probe = &probeHomeRecentFile;

    RowCard* project = nullptr;
    HomeText* projectName = nullptr;
    AnTag* projectObject = nullptr;
    HomeText* projectCounts = nullptr;
    AnTag* projectWorkspaces = nullptr;
    AnTag* projectSize = nullptr;
    HomeText* projectOpened = nullptr;
    QPushButton* openProject = nullptr;
    std::optional<HomeProjectSummary> lastProject;
    quint64 projectRead = 0;

    RowCard* sequence = nullptr;
    HomeText* sequenceName = nullptr;
    HomeText* sequenceFacts = nullptr;
    HomeText* sequenceDate = nullptr;
    QPushButton* resume = nullptr;
    QString sequencePath;
    quint64 sequenceRead = 0;
    /// The last change of the thumbnail the card was read from, and whether its facts were read: a busy session
    /// leaves them unread, and the card reads again the next time the recent files are given.
    qint64 sequenceStamp = -1;
    bool sequenceFactsRead = false;

    std::deque<QString> recent;
    std::deque<QString> images;
    QString pinned;
};

HomeContinueRow::HomeContinueRow(QWidget* parent) : QWidget(parent), m_impl(std::make_unique<Impl>())
{
    setObjectName(QStringLiteral("homeContinueRow"));
    setFixedHeight(parts::kHomeContinueRowHeight);
    auto* row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(parts::kHomeCardGap);

    // The featured image: the featured file card and its presenter.
    m_impl->featured = new FeaturedFileCard(this);
    // The card fills the row.
    m_impl->featured->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_impl->featured->hide();
    m_impl->presenter = new FeaturedFilePresenter(this);
    m_impl->presenter->setThumbnailPathResolver([](const QString& path) { return homeThumbnailPath(path); });
    m_impl->presenter->setThumbnailCacheTileSize(parts::kHomeContinueRowHeight * 2);
    m_impl->presenter->setPreferredDecodeSize(
        QSize(parts::kHomeContinueRowHeight * 5, parts::kHomeContinueRowHeight * 2));
    m_impl->cache = m_impl->ownCache.get();
    m_impl->presenter->setThumbnailCache(m_impl->cache);
    QObject::connect(m_impl->presenter, &FeaturedFilePresenter::featuredFileReady, this,
                     [this](const QString& filePath, const QString& displayName, const QString& metadataText,
                            const QPixmap& backgroundPixmap, const bool pinned) {
                         m_impl->featured->setFeaturedFile(filePath, displayName, metadataText, backgroundPixmap,
                                                           pinned);
                         m_impl->featured->show();
                     });
    QObject::connect(m_impl->presenter, &FeaturedFilePresenter::noFeaturedFileAvailable, this, [this]() {
        m_impl->featured->clearFeaturedFile();
        m_impl->featured->hide();
    });
    QObject::connect(m_impl->featured, &FeaturedFileCard::continueRequested, this, [this](const QString& filePath) {
        recordDashboardLastAction(QCoreApplication::translate("MainDashboard", "Continue featured file"));
        emit openRecentFileRequested(filePath);
    });
    QObject::connect(m_impl->featured, &FeaturedFileCard::pinToggled, this,
                     [this](const QString& filePath, const bool pinned) { setPinned(filePath, pinned); });
    row->addWidget(m_impl->featured, 1);

    // The project used last: its picture across the card's top, under its eyebrow and its object.
    m_impl->project = new RowCard(this);
    m_impl->project->setObjectName(QStringLiteral("homeLastProjectCard"));
    m_impl->project->setFixedWidth(parts::kHomeSideCardWidth);
    m_impl->project->picturePlace()->setObjectName(QStringLiteral("homeLastProjectPicture"));
    auto* projectEyebrow = new CardEyebrow(tr("Last project"), m_impl->project->picturePlace());
    projectEyebrow->setObjectName(QStringLiteral("homeLastProjectEyebrow"));
    m_impl->project->setEyebrow(projectEyebrow);
    m_impl->projectObject = new AnTag(QString(), AnTag::Tone::Accent, m_impl->project->picturePlace());
    m_impl->project->head()->addWidget(m_impl->projectObject, 0);
    QVBoxLayout* const projectCard = m_impl->project->body();
    m_impl->projectName = new HomeText(HomeText::Role::Section, QString(), m_impl->project);
    m_impl->projectName->setObjectName(QStringLiteral("homeLastProjectName"));
    m_impl->projectName->setElideMode(Qt::ElideMiddle);
    projectCard->addWidget(m_impl->projectName);
    m_impl->projectCounts = new HomeText(HomeText::Role::Mono, QString(), m_impl->project);
    m_impl->projectCounts->setObjectName(QStringLiteral("homeLastProjectCounts"));
    projectCard->addWidget(m_impl->projectCounts);
    auto* projectTags = new QHBoxLayout();
    projectTags->setContentsMargins(0, 0, 0, 0);
    projectTags->setSpacing(parts::kHubWayTagGap);
    m_impl->projectWorkspaces = new AnTag(QString(), AnTag::Tone::Neutral, m_impl->project);
    projectTags->addWidget(m_impl->projectWorkspaces, 0);
    m_impl->projectSize = new AnTag(QString(), AnTag::Tone::Neutral, m_impl->project);
    projectTags->addWidget(m_impl->projectSize, 0);
    projectTags->addStretch(1);
    projectCard->addLayout(projectTags);
    auto* projectFoot = new QHBoxLayout();
    projectFoot->setContentsMargins(0, 0, 0, 0);
    m_impl->projectOpened = new HomeText(HomeText::Role::Mono, QString(), m_impl->project);
    projectFoot->addWidget(m_impl->projectOpened, 1);
    m_impl->openProject = new QPushButton(tr("Open project"), m_impl->project);
    m_impl->openProject->setObjectName(QStringLiteral("homeLastProjectOpen"));
    m_impl->openProject->setProperty("anButtonVariant", QStringLiteral("tonal"));
    QObject::connect(m_impl->openProject, &QPushButton::clicked, this, [this]() {
        if (m_impl->lastProject.has_value())
        {
            emit openProjectRequested(m_impl->lastProject->folder);
        }
    });
    projectFoot->addWidget(m_impl->openProject, 0);
    projectCard->addLayout(projectFoot);
    m_impl->project->hide();
    row->addWidget(m_impl->project, 0);

    // The last sequence: its picture across the card's top, under its eyebrow.
    m_impl->sequence = new RowCard(this);
    m_impl->sequence->setObjectName(QStringLiteral("homeLastSequenceCard"));
    m_impl->sequence->setFixedWidth(parts::kHomeSideCardWidth);
    m_impl->sequence->picturePlace()->setObjectName(QStringLiteral("homeLastSequencePicture"));
    auto* eyebrow = new CardEyebrow(tr("Last sequence"), m_impl->sequence->picturePlace());
    eyebrow->setObjectName(QStringLiteral("homeLastSequenceEyebrow"));
    m_impl->sequence->setEyebrow(eyebrow);
    QVBoxLayout* const card = m_impl->sequence->body();
    m_impl->sequenceName = new HomeText(HomeText::Role::Section, QString(), m_impl->sequence);
    m_impl->sequenceName->setObjectName(QStringLiteral("homeLastSequenceName"));
    m_impl->sequenceName->setElideMode(Qt::ElideMiddle);
    card->addWidget(m_impl->sequenceName);
    m_impl->sequenceFacts = new HomeText(HomeText::Role::Mono, QString(), m_impl->sequence);
    m_impl->sequenceFacts->setObjectName(QStringLiteral("homeLastSequenceFacts"));
    card->addWidget(m_impl->sequenceFacts);
    auto* foot = new QHBoxLayout();
    foot->setContentsMargins(0, 0, 0, 0);
    m_impl->sequenceDate = new HomeText(HomeText::Role::Mono, QString(), m_impl->sequence);
    m_impl->sequenceDate->setObjectName(QStringLiteral("homeLastSequenceDate"));
    foot->addWidget(m_impl->sequenceDate, 1);
    m_impl->resume = new QPushButton(tr("Resume"), m_impl->sequence);
    m_impl->resume->setObjectName(QStringLiteral("homeLastSequenceResume"));
    m_impl->resume->setProperty("anButtonVariant", QStringLiteral("tonal"));
    m_impl->resume->setToolTip(tr("Open the last sequence again"));
    QObject::connect(m_impl->resume, &QPushButton::clicked, this, [this]() {
        if (!m_impl->sequencePath.isEmpty())
        {
            recordDashboardLastAction(tr("Resume the last sequence"));
            emit openRecentFileRequested(m_impl->sequencePath);
        }
    });
    foot->addWidget(m_impl->resume, 0);
    card->addLayout(foot);
    m_impl->sequence->hide();
    row->addWidget(m_impl->sequence, 0);
}

HomeContinueRow::~HomeContinueRow() = default;

bool HomeContinueRow::event(QEvent* event)
{
    // The pin's icons are drawn in the tokens' colours in force when the row is polished, and again when the
    // application's icons are refreshed.
    if (event != nullptr && event->type() == QEvent::Polish)
    {
        refreshIcons();
    }
    return QWidget::event(event);
}

void HomeContinueRow::setThumbnailCache(DashboardThumbnailCache* cache)
{
    m_impl->cache = cache != nullptr ? cache : m_impl->ownCache.get();
    m_impl->presenter->setThumbnailCache(m_impl->cache);
}

void HomeContinueRow::setFactsProbe(HomeRecentProbe probe)
{
    m_impl->probe = std::move(probe);
}

void HomeContinueRow::setRecentFiles(const std::deque<QString>& recentFiles)
{
    m_impl->recent = recentFiles;
    m_impl->images.clear();
    QString lastSequence;
    for (const QString& path : recentFiles)
    {
        if (isHomeSequence(path))
        {
            if (lastSequence.isEmpty())
            {
                lastSequence = path;
            }
        }
        else
        {
            m_impl->images.push_back(path);
        }
    }

    // A pinned file no longer recent is unpinned. One that is not on disk keeps its pin - its drive may be away, and
    // nothing is read of it here, on the GUI thread: the presenter passes over it on the thread pool, and features it
    // again once it is back.
    QString pinned = loadPinnedFeaturedFile();
    if (!pinned.isEmpty() && std::find(recentFiles.cbegin(), recentFiles.cend(), pinned) == recentFiles.cend())
    {
        pinned.clear();
        storePinnedFeaturedFile(QString());
    }
    m_impl->pinned = pinned;
    refreshFeatured();
    showSequence(lastSequence);
}

void HomeContinueRow::refreshIcons()
{
    const ColorTokens& c = tokens().colors;
    if (IAppContext* context = appContext())
    {
        if (const IIconProviderPtr icons = context->getIconProvider())
        {
            const QSize size(parts::kHomeActionIcon, parts::kHomeActionIcon);
            m_impl->featured->setPinIcons(
                QIcon(
                    icons->loadSvgFileAsPixmap(QStringLiteral(":/AfterNight/icons/SVG/star.svg"), size, c.textOnImage)),
                QIcon(icons->loadSvgFileAsPixmap(QStringLiteral(":/AfterNight/icons/SVG/star_filled.svg"), size,
                                                 c.accentPinned)));
        }
    }
    m_impl->resume->setIcon(providedIcon(QStringLiteral("play")));
    m_impl->featured->refreshTheme();
}

FeaturedFileCard* HomeContinueRow::featuredCard() const
{
    return m_impl->featured;
}

QString HomeContinueRow::featuredFilePath() const
{
    return m_impl->featured->isVisibleTo(this) ? m_impl->featured->currentFilePath() : QString();
}

bool HomeContinueRow::isFeaturedPinned() const
{
    return !m_impl->pinned.isEmpty() && m_impl->featured->currentFilePath() == m_impl->pinned;
}

QWidget* HomeContinueRow::sequenceCard() const
{
    return m_impl->sequence;
}

void HomeContinueRow::setLastProject(const std::optional<HomeProjectSummary>& project)
{
    const bool samePicture = project.has_value() && m_impl->lastProject.has_value() &&
                             project->picture == m_impl->lastProject->picture && m_impl->project->hasPicture();
    m_impl->lastProject = project;
    if (!project.has_value())
    {
        m_impl->project->hide();
        return;
    }
    m_impl->projectName->setText(project->name);
    m_impl->projectName->setToolTip(QDir::toNativeSeparators(project->folder));
    m_impl->projectObject->setText(project->object);
    m_impl->projectObject->setVisible(!project->object.isEmpty());
    m_impl->projectCounts->setText(homeProjectCountsText(*project, true));
    m_impl->projectWorkspaces->setText(project->workspaces == 1 ? tr("1 workspace")
                                                                : tr("%1 workspaces").arg(project->workspaces));
    m_impl->projectWorkspaces->setVisible(project->workspaces > 0);
    m_impl->projectSize->setText(homeSizeText(project->bytes));
    m_impl->projectSize->setVisible(project->bytes >= 0);
    m_impl->projectOpened->setText(
        project->lastOpened.isValid()
            ? tr("opened %1").arg(project->lastOpened.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm")))
            : QString());
    m_impl->project->show();
    if (!samePicture)
    {
        showProjectPicture();
    }
}

QWidget* HomeContinueRow::lastProjectCard() const
{
    return m_impl->project;
}

QString HomeContinueRow::lastProjectName() const
{
    return m_impl->lastProject.has_value() ? m_impl->lastProject->name : QString();
}

QString HomeContinueRow::lastProjectCountsText() const
{
    return m_impl->projectCounts->text();
}

QAbstractButton* HomeContinueRow::openProjectButton() const
{
    return m_impl->openProject;
}

void HomeContinueRow::showProjectPicture()
{
    const quint64 read = ++m_impl->projectRead;
    m_impl->project->setPicture(QImage());
    if (!m_impl->lastProject.has_value() || m_impl->lastProject->picture.isEmpty())
    {
        return;
    }
    const QString file = m_impl->lastProject->picture;
    const QString thumbnail = homeThumbnailPath(file);
    if (thumbnail.isEmpty())
    {
        return;
    }
    const QPointer<HomeContinueRow> self(this);
    readHomeRecentFile(this, file, thumbnail, sidePictureDecodeSize(), {},
                       [self, read](const QImage& picture, const HomeRecentFacts& /*facts*/) {
                           if (self && read == self->m_impl->projectRead)
                           {
                               self->m_impl->project->setPicture(picture);
                           }
                       });
}

QString HomeContinueRow::lastSequencePath() const
{
    return m_impl->sequencePath;
}

bool HomeContinueRow::hasSequencePicture() const
{
    return m_impl->sequence->hasPicture();
}

QString HomeContinueRow::sequenceFactsText() const
{
    return m_impl->sequenceFacts->text();
}

QAbstractButton* HomeContinueRow::resumeButton() const
{
    return m_impl->resume;
}

void HomeContinueRow::setPinned(const QString& filePath, const bool pinned)
{
    const QString path = DashboardUtils::normalizeRecentFilePath(filePath);
    if (pinned)
    {
        if (path.isEmpty() || path == m_impl->pinned)
        {
            return;
        }
        m_impl->pinned = path;
    }
    else
    {
        if (path != m_impl->pinned)
        {
            return;
        }
        m_impl->pinned.clear();
    }
    storePinnedFeaturedFile(m_impl->pinned);
    refreshFeatured();
}

void HomeContinueRow::refreshFeatured()
{
    if (m_impl->images.empty())
    {
        m_impl->featured->clearFeaturedFile();
        m_impl->featured->hide();
        return;
    }
    m_impl->presenter->setPinnedHeroFilePath(m_impl->pinned);
    m_impl->presenter->setRecentFilePaths(m_impl->images);
    m_impl->presenter->refresh();
}

void HomeContinueRow::showSequence(const QString& filePath)
{
    m_impl->sequence->setVisible(!filePath.isEmpty());
    const QString thumbnail = filePath.isEmpty() ? QString() : homeThumbnailPath(filePath);
    const QFileInfo thumbnailInfo(thumbnail);
    const qint64 stamp =
        !thumbnail.isEmpty() && thumbnailInfo.isFile() ? thumbnailInfo.lastModified().toMSecsSinceEpoch() : 0;
    if (filePath == m_impl->sequencePath && stamp == m_impl->sequenceStamp && m_impl->sequenceFactsRead)
    {
        return;
    }
    if (filePath != m_impl->sequencePath)
    {
        m_impl->sequencePath = filePath;
        m_impl->sequenceName->setText(QFileInfo(filePath).fileName());
        m_impl->sequenceFacts->setText(homeTypeText(filePath));
        m_impl->sequenceDate->clear();
        m_impl->sequence->setPicture(QImage());
    }
    m_impl->sequenceStamp = stamp;
    m_impl->sequenceFactsRead = false;
    if (filePath.isEmpty())
    {
        return;
    }
    // The picture and the facts are read off the GUI thread; a read the card has moved past is dropped.
    const quint64 read = ++m_impl->sequenceRead;
    readHomeRecentFile(
        this, filePath, stamp != 0 ? thumbnail : QString(), sidePictureDecodeSize(), m_impl->probe,
        [this, read, filePath](const QImage& picture, const HomeRecentFacts& facts) {
            if (read != m_impl->sequenceRead)
            {
                return;
            }
            // A file gone is not read again; a busy session's refusal is.
            m_impl->sequenceFactsRead =
                facts.size.isValid() || facts.frameCount.has_value() || !facts.modified.isValid();
            if (!picture.isNull())
            {
                m_impl->sequence->setPicture(picture);
            }
            HomeRecentFacts shown = facts;
            shown.modified = QDateTime();
            const QString line = homeFactsText(shown);
            m_impl->sequenceFacts->setText(line.isEmpty() ? homeTypeText(filePath)
                                                          : homeTypeText(filePath) + QStringLiteral(" · ") + line);
            m_impl->sequenceDate->setText(
                facts.modified.isValid() ? QLocale::c().toString(facts.modified, QStringLiteral("yyyy-MM-dd HH:mm"))
                                         : QString());
        });
}

} // namespace an::ui
