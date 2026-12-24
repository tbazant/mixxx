#pragma once

#include <QHash>
#include <QString>

#include "library/basesqltablemodel.h"

class TrackCollectionManager;

class GenreTableModel final : public BaseSqlTableModel {
    Q_OBJECT

  public:
    GenreTableModel(QObject* parent, TrackCollectionManager* pTrackCollectionManager);
    ~GenreTableModel() final = default;

    void selectGenre(const QString& genre, bool isNoGenre = false);
    const QString& selectedGenre() const {
        return m_selectedGenre;
    }
    bool isNoGenre() const {
        return m_bIsNoGenre;
    }

    bool isColumnInternal(int column) override;

    Capabilities getCapabilities() const override;
    QString modelKey(bool noSearch) const override;

  private:
    QString m_selectedGenre;
    bool m_bIsNoGenre;
    int m_viewCounter;
    QHash<QString, QString> m_searchTexts;
};
