#pragma once

#include <QString>

#include "util/duration.h"

class GenreSummary {
  public:
    explicit GenreSummary(const QString& name = QString(),
            uint trackCount = 0,
            double trackDuration = 0.0)
            : m_name(name),
              m_trackCount(trackCount),
              m_trackDuration(trackDuration) {
    }

    const QString& getName() const {
        return m_name;
    }
    void setName(const QString& name) {
        m_name = name;
    }

    uint getTrackCount() const {
        return m_trackCount;
    }
    void setTrackCount(uint trackCount) {
        m_trackCount = trackCount;
    }

    void addTracks(uint count, double duration) {
        m_trackCount += count;
        m_trackDuration += duration;
    }

    double getTrackDuration() const {
        return m_trackDuration;
    }
    void setTrackDuration(double trackDuration) {
        m_trackDuration = trackDuration;
    }

    QString getTrackDurationText() const {
        return mixxx::Duration::formatTime(
                getTrackDuration(), mixxx::Duration::Precision::SECONDS);
    }

  private:
    QString m_name;
    uint m_trackCount;
    double m_trackDuration;
};
