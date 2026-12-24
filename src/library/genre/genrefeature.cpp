#include "library/genre/genrefeature.h"

#include <QMap>
#include <QRegularExpression>
#include <QSqlQuery>

#include "library/genre/genresummary.h"
#include "library/library.h"
#include "library/library_prefs.h"
#include "library/queryutil.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "library/treeitem.h"
#include "library/treeitemmodel.h"
#include "moc_genrefeature.cpp"
#include "track/track.h"
#include "util/assert.h"
#include "util/dnd.h"

const QString GenreFeature::kNoGenreDataKey = QStringLiteral("__NO_GENRE__");

GenreFeature::GenreFeature(Library* pLibrary, UserSettingsPointer pConfig)
        : LibraryFeature(pLibrary, pConfig, QStringLiteral("tracks")),
          m_pTrackCollectionManager(pLibrary->trackCollectionManager()),
          m_pTrackCollection(pLibrary->trackCollectionManager()->internalCollection()),
          m_pSidebarModel(new TreeItemModel(this)),
          m_genreTableModel(this, pLibrary->trackCollectionManager()) {
    m_pSidebarModel->setRootItem(TreeItem::newRoot(this));
    rebuildChildModel();

    connect(m_pTrackCollection,
            &TrackCollection::tracksChanged,
            this,
            &GenreFeature::slotTracksChanged);
    connect(m_pTrackCollection,
            &TrackCollection::tracksAdded,
            this,
            &GenreFeature::slotTracksChanged);
    connect(m_pTrackCollection,
            &TrackCollection::tracksRemoved,
            this,
            &GenreFeature::slotTracksChanged);
    connect(m_pTrackCollection,
            &TrackCollection::multipleTracksChanged,
            this,
            [this]() {
                slotTracksChanged(QSet<TrackId>{});
            });
}

QVariant GenreFeature::title() {
    return tr("Genres");
}

TreeItemModel* GenreFeature::sidebarModel() const {
    return m_pSidebarModel;
}

void GenreFeature::activate() {
    m_genreTableModel.selectGenre(QString(), false);
    emit showTrackModel(&m_genreTableModel);
    emit enableCoverArtDisplay(true);
}

void GenreFeature::activateChild(const QModelIndex& index) {
    auto* pTreeItem = static_cast<TreeItem*>(index.internalPointer());
    if (!pTreeItem) {
        return;
    }
    QString data = pTreeItem->getData().toString();
    bool isNoGenre = (data == kNoGenreDataKey);
    m_genreTableModel.selectGenre(data, isNoGenre);
    emit showTrackModel(&m_genreTableModel);
    emit enableCoverArtDisplay(true);
}

void GenreFeature::slotTracksChanged(const QSet<TrackId>& trackIds) {
    for (const auto& trackId : trackIds) {
        TrackPointer pTrack = m_pTrackCollectionManager->getTrackById(trackId);
        if (pTrack && pTrack->isDirty()) {
            m_pTrackCollectionManager->saveTrack(pTrack);
        }
    }
    rebuildChildModel();
    if (!m_genreTableModel.selectedGenre().isEmpty() || m_genreTableModel.isNoGenre()) {
        m_genreTableModel.select();
    }
}

void GenreFeature::rebuildChildModel() {
    TreeItem* pRootItem = m_pSidebarModel->getRootItem();
    VERIFY_OR_DEBUG_ASSERT(pRootItem != nullptr) {
        return;
    }
    m_pSidebarModel->removeRows(0, pRootItem->childRows());

    QSqlQuery query(m_pTrackCollection->database());
    query.prepare(QStringLiteral(
            "SELECT genre, COUNT(*), SUM(duration) FROM library "
            "WHERE mixxx_deleted = 0 "
            "GROUP BY genre;"));
    if (!query.exec()) {
        LOG_FAILED_QUERY(query);
        return;
    }

    QMap<QString, GenreSummary> genreSummaries;
    QHash<QString, QString> lowerToCanonical;
    GenreSummary noGenreSummary(tr("No Genre"));

    const QRegularExpression delimiterRegex(QStringLiteral("[,;]"));

    while (query.next()) {
        QString rawGenre = query.value(0).toString();
        uint count = query.value(1).toUInt();
        double duration = query.value(2).toDouble();

        if (rawGenre.trimmed().isEmpty()) {
            noGenreSummary.addTracks(count, duration);
            continue;
        }

        const QStringList tokens = rawGenre.split(delimiterRegex, Qt::SkipEmptyParts);
        QSet<QString> seenTokens;
        for (const QString& rawToken : tokens) {
            QString token = rawToken.trimmed();
            if (token.isEmpty()) {
                continue;
            }
            QString lowerKey = token.toLower();
            if (seenTokens.contains(lowerKey)) {
                continue;
            }
            seenTokens.insert(lowerKey);

            if (lowerToCanonical.contains(lowerKey)) {
                QString canonical = lowerToCanonical.value(lowerKey);
                genreSummaries[canonical].addTracks(count, duration);
            } else {
                lowerToCanonical.insert(lowerKey, token);
                genreSummaries.insert(token, GenreSummary(token, count, duration));
            }
        }
    }

    std::vector<std::unique_ptr<TreeItem>> modelRows;
    modelRows.reserve(genreSummaries.size() + (noGenreSummary.getTrackCount() > 0 ? 1 : 0));

    for (auto it = genreSummaries.constBegin(); it != genreSummaries.constEnd(); ++it) {
        const GenreSummary& summary = it.value();
        auto pTreeItem = TreeItem::newRoot(this);
        pTreeItem->setData(summary.getName());
        pTreeItem->setLabel(QStringLiteral("%1 (%2) %3")
                .arg(summary.getName(),
                     QString::number(summary.getTrackCount()),
                     summary.getTrackDurationText()));
        modelRows.push_back(std::move(pTreeItem));
    }

    if (noGenreSummary.getTrackCount() > 0) {
        auto pNoGenreItem = TreeItem::newRoot(this);
        pNoGenreItem->setData(kNoGenreDataKey);
        pNoGenreItem->setLabel(QStringLiteral("%1 (%2) %3")
                .arg(tr("No Genre"),
                     QString::number(noGenreSummary.getTrackCount()),
                     noGenreSummary.getTrackDurationText()));
        modelRows.push_back(std::move(pNoGenreItem));
    }

    m_pSidebarModel->insertTreeItemRows(std::move(modelRows), 0);
}

bool GenreFeature::dragMoveAcceptChild(const QModelIndex& index, const QList<QUrl>& urls) {
    if (!m_pConfig->getValue(mixxx::library::prefs::kUpdateGenreOnDropConfigKey, true)) {
        return false;
    }
    auto* pTreeItem = static_cast<TreeItem*>(index.internalPointer());
    if (!pTreeItem) {
        return false;
    }
    QString genre = pTreeItem->getData().toString();
    if (genre == kNoGenreDataKey) {
        return false;
    }
    return DragAndDropHelper::urlsContainSupportedTrackFiles(urls, true);
}

bool GenreFeature::dropAcceptChild(
        const QModelIndex& index, const QList<QUrl>& urls, QObject* pSource) {
    if (!m_pConfig->getValue(mixxx::library::prefs::kUpdateGenreOnDropConfigKey, true)) {
        return false;
    }
    auto* pTreeItem = static_cast<TreeItem*>(index.internalPointer());
    if (!pTreeItem) {
        return false;
    }
    QString targetGenre = pTreeItem->getData().toString();
    if (targetGenre == kNoGenreDataKey || targetGenre.trimmed().isEmpty()) {
        return false;
    }

    const QList<mixxx::FileInfo> fileInfos =
            DragAndDropHelper::supportedTracksFromUrls(urls, false, true);
    const QList<TrackId> trackIds =
            m_pLibrary->trackCollectionManager()->resolveTrackIds(fileInfos, pSource);
    if (trackIds.isEmpty()) {
        return false;
    }

    bool syncId3 = m_pConfig->getValue(
            mixxx::library::prefs::kUpdateGenreId3OnDropConfigKey, false);

    const QRegularExpression delimiterRegex(QStringLiteral("[,;]"));
    QSet<TrackId> changedTrackIds;

    for (const TrackId& trackId : trackIds) {
        TrackPointer pTrack = m_pLibrary->trackCollectionManager()->getTrackById(trackId);
        if (!pTrack) {
            continue;
        }

        QString currentGenre = pTrack->getGenre();
        const QStringList existingTokens = currentGenre.split(delimiterRegex, Qt::SkipEmptyParts);

        bool alreadyHasGenre = false;
        for (const QString& token : existingTokens) {
            if (token.trimmed().compare(targetGenre.trimmed(), Qt::CaseInsensitive) == 0) {
                alreadyHasGenre = true;
                break;
            }
        }

        if (alreadyHasGenre) {
            continue;
        }

        QString newGenre;
        if (currentGenre.trimmed().isEmpty()) {
            newGenre = targetGenre.trimmed();
        } else {
            newGenre = currentGenre.trimmed() + QStringLiteral(", ") + targetGenre.trimmed();
        }

        mixxx::TrackRecord record = pTrack->getRecord();
        record.refMetadata().refTrackInfo().setGenre(newGenre);
        pTrack->replaceRecord(record);

        if (syncId3) {
            pTrack->markForMetadataExport();
        }

        m_pLibrary->trackCollectionManager()->saveTrack(pTrack);
        changedTrackIds.insert(trackId);
    }

    if (!changedTrackIds.isEmpty()) {
        rebuildChildModel();
        m_genreTableModel.select();
    }

    return true;
}
