#pragma once

#include <QList>
#include <QModelIndex>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QUrl>
#include <QVariant>

#include "library/genre/genretablemodel.h"
#include "library/libraryfeature.h"
#include "preferences/usersettings.h"
#include "track/trackid.h"

class Library;
class TrackCollection;
class TrackCollectionManager;
class WLibrarySidebar;

class GenreFeature : public LibraryFeature {
    Q_OBJECT

  public:
    static const QString kNoGenreDataKey;

    GenreFeature(Library* pLibrary, UserSettingsPointer pConfig);
    ~GenreFeature() override = default;

    QVariant title() override;

    TreeItemModel* sidebarModel() const override;

    void bindSidebarWidget(WLibrarySidebar* pSidebarWidget) override;

    bool dropAcceptChild(const QModelIndex& index,
            const QList<QUrl>& urls,
            QObject* pSource) override;
    bool dragMoveAcceptChild(const QModelIndex& index, const QList<QUrl>& urls) override;

  public slots:
    void activate() override;
    void activateChild(const QModelIndex& index) override;
    void rebuildChildModel();

  private slots:
    void slotTracksChanged(const QSet<TrackId>& trackIds);

  private:
    bool isChildIndexSelectedInSidebar(const QModelIndex& index) const;

    TrackCollectionManager* m_pTrackCollectionManager;
    TrackCollection* m_pTrackCollection;
    TreeItemModel* m_pSidebarModel;
    GenreTableModel m_genreTableModel;
    QPointer<WLibrarySidebar> m_pSidebarWidget;
    QModelIndex m_lastClickedIndex;
    bool m_rootActivated;
};
