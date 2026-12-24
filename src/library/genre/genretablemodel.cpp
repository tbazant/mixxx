#include "library/genre/genretablemodel.h"

#include <QSqlQuery>

#include "library/columncache.h"
#include "library/dao/trackschema.h"
#include "library/queryutil.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "mixer/playerinfo.h"
#include "moc_genretablemodel.cpp"

namespace {
const QString kModelName = QStringLiteral("genre:");
} // anonymous namespace

GenreTableModel::GenreTableModel(
        QObject* parent,
        TrackCollectionManager* pTrackCollectionManager)
        : BaseSqlTableModel(parent, pTrackCollectionManager, "mixxx.db.model.genre"),
          m_bIsNoGenre(false),
          m_viewCounter(0) {
}

void GenreTableModel::selectGenre(const QString& genre, bool isNoGenre) {
    QString currSearch = currentSearch();
    if (!m_selectedGenre.isEmpty() || m_bIsNoGenre) {
        QString key = m_bIsNoGenre ? QStringLiteral("__NO_GENRE__") : m_selectedGenre;
        if (!currSearch.trimmed().isEmpty()) {
            m_searchTexts.insert(key, currSearch);
        } else {
            m_searchTexts.remove(key);
        }
    }

    m_selectedGenre = genre;
    m_bIsNoGenre = isNoGenre;

    m_viewCounter++;
    QString tableName = QStringLiteral("genre_view_%1").arg(m_viewCounter);

    QStringList columns;
    columns << "library." + LIBRARYTABLE_ID
            << "'' AS " + LIBRARYTABLE_PREVIEW
            << LIBRARYTABLE_COVERART_DIGEST + " AS " + LIBRARYTABLE_COVERART;

    QString whereClause;
    if (m_bIsNoGenre) {
        whereClause = QStringLiteral("(library.genre IS NULL OR TRIM(library.genre) = '')");
    } else if (m_selectedGenre.isEmpty()) {
        whereClause = QStringLiteral("1=1");
    } else {
        QString escapedGenre = m_selectedGenre;
        escapedGenre.replace("'", "''");
        whereClause = QStringLiteral(
                "(TRIM(library.genre) = '%1' COLLATE NOCASE "
                "OR (',' || REPLACE(REPLACE(REPLACE(library.genre, ';', ','), ', ', ','), ' ,', ',') || ',') LIKE '%,%1,%')")
                .arg(escapedGenre);
    }

    QString queryString = QStringLiteral(
            "CREATE TEMPORARY VIEW IF NOT EXISTS %1 AS "
            "SELECT %2 FROM library "
            "INNER JOIN track_locations ON library.location=track_locations.id "
            "WHERE (mixxx_deleted=0 AND fs_deleted=0) AND %3")
            .arg(tableName, columns.join(','), whereClause);

    FwdSqlQuery(m_database, queryString).execPrepared();

    QStringList tableColumns;
    tableColumns << LIBRARYTABLE_ID;
    tableColumns << LIBRARYTABLE_PREVIEW;
    tableColumns << LIBRARYTABLE_COVERART;
    setTable(tableName,
            LIBRARYTABLE_ID,
            std::move(tableColumns),
            m_pTrackCollectionManager->internalCollection()->getTrackSource());

    QString key = m_bIsNoGenre ? QStringLiteral("__NO_GENRE__") : m_selectedGenre;
    setSearch(m_searchTexts.value(key));
    setDefaultSort(fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_ARTIST), Qt::AscendingOrder);
}

bool GenreTableModel::isColumnInternal(int column) {
    return column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_ID) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_URL) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_CUEPOINT) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_SAMPLERATE) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_MIXXXDELETED) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_HEADERPARSED) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_PLAYED) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_KEY_ID) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_BPM_LOCK) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_BEATS_VERSION) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_CHANNELS) ||
            column == fieldIndex(ColumnCache::COLUMN_TRACKLOCATIONSTABLE_DIRECTORY) ||
            column == fieldIndex(ColumnCache::COLUMN_TRACKLOCATIONSTABLE_FSDELETED) ||
            (PlayerInfo::instance().numPreviewDecks() == 0 &&
                    column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_PREVIEW)) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_COVERART_SOURCE) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_COVERART_TYPE) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_COVERART_LOCATION) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_COVERART_COLOR) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_COVERART_DIGEST) ||
            column == fieldIndex(ColumnCache::COLUMN_LIBRARYTABLE_COVERART_HASH);
}

TrackModel::Capabilities GenreTableModel::getCapabilities() const {
    return Capability::AddToTrackSet |
            Capability::AddToAutoDJ |
            Capability::EditMetadata |
            Capability::LoadToDeck |
            Capability::LoadToSampler |
            Capability::LoadToPreviewDeck |
            Capability::ResetPlayed |
            Capability::Hide |
            Capability::RemoveFromDisk |
            Capability::Analyze |
            Capability::Properties |
            Capability::Sorting;
}

QString GenreTableModel::modelKey(bool noSearch) const {
    QString key = m_bIsNoGenre ? QStringLiteral("__NO_GENRE__") : m_selectedGenre;
    if (noSearch) {
        return kModelName + key;
    }
    return kModelName + key + QStringLiteral("#") + currentSearch();
}
