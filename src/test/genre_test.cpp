#include <gtest/gtest.h>

#include <QRegularExpression>
#include <QSet>
#include <QString>
#include <QStringList>

#include "control/controlobject.h"
#include "control/controlpotmeter.h"
#include "library/genre/genresummary.h"
#include "library/genre/genretablemodel.h"
#include "mixer/playerinfo.h"
#include "test/librarytest.h"
#include "track/track.h"

class GenreTest : public LibraryTest {
  protected:
    GenreTest()
            : m_crossfader(ConfigKey(QStringLiteral("[Master]"), QStringLiteral("crossfader")), -1.0, 1.0),
              m_numDecks(ConfigKey(QStringLiteral("[App]"), QStringLiteral("num_decks"))),
              m_numSamplers(ConfigKey(QStringLiteral("[App]"), QStringLiteral("num_samplers"))),
              m_numPreviewDecks(ConfigKey(QStringLiteral("[App]"), QStringLiteral("num_preview_decks"))) {
        PlayerInfo::create();
    }

    ~GenreTest() override {
        PlayerInfo::destroy();
    }

    ControlPotmeter m_crossfader;
    ControlObject m_numDecks;
    ControlObject m_numSamplers;
    ControlObject m_numPreviewDecks;

    TrackPointer createTrackWithGenreAndDuration(
            const QString& location,
            const QString& genre,
            double durationSeconds) {
        TrackPointer pTrack = getOrAddTrackByLocation(location);
        mixxx::TrackRecord record = pTrack->getRecord();
        record.refMetadata().refTrackInfo().setGenre(genre);
        pTrack->replaceRecord(record);
        pTrack->setDuration(durationSeconds);
        trackCollectionManager()->saveTrack(pTrack);
        return pTrack;
    }
};

TEST_F(GenreTest, GenreSummaryFormatting) {
    // 9350 seconds = 2h 35m 50s
    GenreSummary summary1(QStringLiteral("Funk / Soul"), 124, 9350.0);
    EXPECT_EQ(QStringLiteral("Funk / Soul"), summary1.getName());
    EXPECT_EQ(124u, summary1.getTrackCount());
    EXPECT_EQ(QStringLiteral("2:35:50"), summary1.getTrackDurationText());

    // 11106 seconds = 3h 05m 06s
    GenreSummary summary2(QStringLiteral("Pop"), 180, 11106.0);
    EXPECT_EQ(QStringLiteral("Pop"), summary2.getName());
    EXPECT_EQ(180u, summary2.getTrackCount());
    EXPECT_EQ(QStringLiteral("3:05:06"), summary2.getTrackDurationText());

    // Duration accumulation
    summary1.addTracks(2, 100.0);
    EXPECT_EQ(126u, summary1.getTrackCount());
    // 9350 + 100 = 9450 seconds = 2h 37m 30s
    EXPECT_EQ(QStringLiteral("2:37:30"), summary1.getTrackDurationText());
}

TEST_F(GenreTest, DelimiterSplittingAndCaseFolding) {
    const QRegularExpression delimiterRegex(QStringLiteral("[,;]"));

    struct TrackData {
        QString rawGenre;
        uint count;
        double duration;
    };

    QList<TrackData> tracks = {
        {QStringLiteral("House"), 1, 120.0},
        {QStringLiteral("house"), 1, 60.0}, // lower case variant
        {QStringLiteral("Funk, Soul"), 1, 180.0},
        {QStringLiteral("Funk; Disco"), 1, 240.0},
        {QStringLiteral("Soul, House"), 1, 200.0},
        {QStringLiteral(""), 1, 150.0}, // No genre
        {QStringLiteral("   "), 1, 50.0}, // Whitespace no genre
    };

    QMap<QString, GenreSummary> genreSummaries;
    QHash<QString, QString> lowerToCanonical;
    GenreSummary noGenreSummary(QStringLiteral("No Genre"));

    for (const auto& track : tracks) {
        if (track.rawGenre.trimmed().isEmpty()) {
            noGenreSummary.addTracks(track.count, track.duration);
            continue;
        }

        const QStringList tokens = track.rawGenre.split(delimiterRegex, Qt::SkipEmptyParts);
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
                genreSummaries[canonical].addTracks(track.count, track.duration);
            } else {
                lowerToCanonical.insert(lowerKey, token);
                genreSummaries.insert(token, GenreSummary(token, track.count, track.duration));
            }
        }
    }

    // Verify "House" merged with "house":
    // 3 tracks total: track 1 (120s), track 2 (60s), track 5 (200s) -> 380s
    ASSERT_TRUE(genreSummaries.contains(QStringLiteral("House")));
    EXPECT_EQ(3u, genreSummaries[QStringLiteral("House")].getTrackCount());
    EXPECT_DOUBLE_EQ(380.0, genreSummaries[QStringLiteral("House")].getTrackDuration());

    // Verify "Funk":
    // 2 tracks: track 3 (180s), track 4 (240s) -> 420s
    ASSERT_TRUE(genreSummaries.contains(QStringLiteral("Funk")));
    EXPECT_EQ(2u, genreSummaries[QStringLiteral("Funk")].getTrackCount());
    EXPECT_DOUBLE_EQ(420.0, genreSummaries[QStringLiteral("Funk")].getTrackDuration());

    // Verify "Soul":
    // 2 tracks: track 3 (180s), track 5 (200s) -> 380s
    ASSERT_TRUE(genreSummaries.contains(QStringLiteral("Soul")));
    EXPECT_EQ(2u, genreSummaries[QStringLiteral("Soul")].getTrackCount());
    EXPECT_DOUBLE_EQ(380.0, genreSummaries[QStringLiteral("Soul")].getTrackDuration());

    // Verify "Disco":
    // 1 track: track 4 (240s)
    ASSERT_TRUE(genreSummaries.contains(QStringLiteral("Disco")));
    EXPECT_EQ(1u, genreSummaries[QStringLiteral("Disco")].getTrackCount());
    EXPECT_DOUBLE_EQ(240.0, genreSummaries[QStringLiteral("Disco")].getTrackDuration());

    // Verify "No Genre":
    // 2 tracks: track 6 (150s), track 7 (50s) -> 200s
    EXPECT_EQ(2u, noGenreSummary.getTrackCount());
    EXPECT_DOUBLE_EQ(200.0, noGenreSummary.getTrackDuration());
}

TEST_F(GenreTest, GenreTableModelSelectMatching) {
    // Populate database with tracks
    TrackPointer pT1 = createTrackWithGenreAndDuration(
            QStringLiteral("/path/to/t1.mp3"), QStringLiteral("Funk, Soul"), 120.0);
    TrackPointer pT2 = createTrackWithGenreAndDuration(
            QStringLiteral("/path/to/t2.mp3"), QStringLiteral("Funk; Disco"), 180.0);
    TrackPointer pT3 = createTrackWithGenreAndDuration(
            QStringLiteral("/path/to/t3.mp3"), QStringLiteral("Soul, House"), 240.0);
    TrackPointer pT4 = createTrackWithGenreAndDuration(
            QStringLiteral("/path/to/t4.mp3"), QStringLiteral("House"), 300.0);
    TrackPointer pT5 = createTrackWithGenreAndDuration(
            QStringLiteral("/path/to/t5.mp3"), QStringLiteral("Acid House"), 200.0);
    TrackPointer pT6 = createTrackWithGenreAndDuration(
            QStringLiteral("/path/to/t6.mp3"), QStringLiteral("House Music"), 210.0);
    TrackPointer pT7 = createTrackWithGenreAndDuration(
            QStringLiteral("/path/to/t7.mp3"), QString(), 150.0);

    GenreTableModel model(nullptr, trackCollectionManager());

    // Select "House":
    // Should match pT3 ("Soul, House") and pT4 ("House"),
    // but NOT pT5 ("Acid House") or pT6 ("House Music").
    model.selectGenre(QStringLiteral("House"), false);
    model.select();
    EXPECT_EQ(2, model.rowCount());

    QSet<TrackId> houseTrackIds;
    for (int i = 0; i < model.rowCount(); ++i) {
        houseTrackIds.insert(model.getTrackId(model.index(i, 0)));
    }
    EXPECT_TRUE(houseTrackIds.contains(pT3->getId()));
    EXPECT_TRUE(houseTrackIds.contains(pT4->getId()));
    EXPECT_FALSE(houseTrackIds.contains(pT5->getId()));
    EXPECT_FALSE(houseTrackIds.contains(pT6->getId()));

    // Select "Funk":
    // Should match pT1 ("Funk, Soul") and pT2 ("Funk; Disco").
    model.selectGenre(QStringLiteral("Funk"), false);
    model.select();
    EXPECT_EQ(2, model.rowCount());

    QSet<TrackId> funkTrackIds;
    for (int i = 0; i < model.rowCount(); ++i) {
        funkTrackIds.insert(model.getTrackId(model.index(i, 0)));
    }
    EXPECT_TRUE(funkTrackIds.contains(pT1->getId()));
    EXPECT_TRUE(funkTrackIds.contains(pT2->getId()));

    // Select "Soul":
    // Should match pT1 ("Funk, Soul") and pT3 ("Soul, House").
    model.selectGenre(QStringLiteral("Soul"), false);
    model.select();
    EXPECT_EQ(2, model.rowCount());

    // Select "Disco":
    // Should match pT2 ("Funk; Disco") only.
    model.selectGenre(QStringLiteral("Disco"), false);
    model.select();
    EXPECT_EQ(1, model.rowCount());

    // Select "No Genre":
    // Should match pT7 only.
    model.selectGenre(QString(), true);
    model.select();
    EXPECT_EQ(1, model.rowCount());
    EXPECT_EQ(pT7->getId(), model.getTrackId(model.index(0, 0)));
}

TEST_F(GenreTest, DragAndDropGenreUpdateLogic) {
    const QRegularExpression delimiterRegex(QStringLiteral("[,;]"));

    auto updateGenreOnDrop = [](const QString& currentGenre, const QString& targetGenre) -> QString {
        const QStringList existingTokens = currentGenre.split(
                QRegularExpression(QStringLiteral("[,;]")), Qt::SkipEmptyParts);

        for (const QString& token : existingTokens) {
            if (token.trimmed().compare(targetGenre.trimmed(), Qt::CaseInsensitive) == 0) {
                return currentGenre; // Already present, no change
            }
        }

        if (currentGenre.trimmed().isEmpty()) {
            return targetGenre.trimmed();
        } else {
            return currentGenre.trimmed() + QStringLiteral(", ") + targetGenre.trimmed();
        }
    };

    // Appending to an empty genre
    EXPECT_EQ(QStringLiteral("House"), updateGenreOnDrop(QString(), QStringLiteral("House")));
    EXPECT_EQ(QStringLiteral("House"), updateGenreOnDrop(QStringLiteral("   "), QStringLiteral("House")));

    // Appending to existing genres with comma
    EXPECT_EQ(QStringLiteral("Funk, Soul, House"),
              updateGenreOnDrop(QStringLiteral("Funk, Soul"), QStringLiteral("House")));

    // Preserving semicolon in existing genre when appending with comma
    EXPECT_EQ(QStringLiteral("Funk; Disco, House"),
              updateGenreOnDrop(QStringLiteral("Funk; Disco"), QStringLiteral("House")));

    // Not duplicating if already present (case-insensitive)
    EXPECT_EQ(QStringLiteral("Soul, House"),
              updateGenreOnDrop(QStringLiteral("Soul, House"), QStringLiteral("House")));
    EXPECT_EQ(QStringLiteral("Soul, House"),
              updateGenreOnDrop(QStringLiteral("Soul, House"), QStringLiteral("house")));
    EXPECT_EQ(QStringLiteral("Soul, House"),
              updateGenreOnDrop(QStringLiteral("Soul, House"), QStringLiteral("HOUSE")));
}

TEST_F(GenreTest, TrackGenreEditUpdatesModelAndDatabase) {
    TrackPointer pT1 = createTrackWithGenreAndDuration(
            QStringLiteral("/path/to/edit_t1.mp3"), QStringLiteral("House"), 120.0);
    TrackPointer pT2 = createTrackWithGenreAndDuration(
            QStringLiteral("/path/to/edit_t2.mp3"), QStringLiteral("Techno"), 180.0);

    GenreTableModel model(nullptr, trackCollectionManager());

    // Initially "House" has pT1
    model.selectGenre(QStringLiteral("House"), false);
    model.select();
    EXPECT_EQ(1, model.rowCount());
    EXPECT_EQ(pT1->getId(), model.getTrackId(model.index(0, 0)));

    // Initially "Techno" has pT2
    model.selectGenre(QStringLiteral("Techno"), false);
    model.select();
    EXPECT_EQ(1, model.rowCount());
    EXPECT_EQ(pT2->getId(), model.getTrackId(model.index(0, 0)));

    // Edit pT1's genre from "House" to "Techno"
    pT1->updateGenre(QStringLiteral("Techno"));
    EXPECT_TRUE(pT1->isDirty());

    // Simulate what GenreFeature::slotTracksChanged does when tracks change
    trackCollectionManager()->saveTrack(pT1);
    EXPECT_FALSE(pT1->isDirty());

    // Now check "House": pT1 must NO LONGER be in House
    model.selectGenre(QStringLiteral("House"), false);
    model.select();
    EXPECT_EQ(0, model.rowCount());

    // Now check "Techno": both pT1 and pT2 must be in Techno
    model.selectGenre(QStringLiteral("Techno"), false);
    model.select();
    EXPECT_EQ(2, model.rowCount());

    QSet<TrackId> technoTrackIds;
    for (int i = 0; i < model.rowCount(); ++i) {
        technoTrackIds.insert(model.getTrackId(model.index(i, 0)));
    }
    EXPECT_TRUE(technoTrackIds.contains(pT1->getId()));
    EXPECT_TRUE(technoTrackIds.contains(pT2->getId()));

    // Now edit pT2's genre to empty / "No Genre"
    pT2->updateGenre(QString());
    trackCollectionManager()->saveTrack(pT2);

    // Techno should now only have pT1
    model.selectGenre(QStringLiteral("Techno"), false);
    model.select();
    EXPECT_EQ(1, model.rowCount());
    EXPECT_EQ(pT1->getId(), model.getTrackId(model.index(0, 0)));

    // No Genre should now have pT2
    model.selectGenre(QString(), true);
    model.select();
    EXPECT_EQ(1, model.rowCount());
    EXPECT_EQ(pT2->getId(), model.getTrackId(model.index(0, 0)));
}
