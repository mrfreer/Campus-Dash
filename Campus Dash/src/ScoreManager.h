#pragma once

#include "Types.h"
#include <string>
#include <vector>

namespace kendall {

class ScoreManager {
public:
    void initialize(const std::wstring& exeDir, size_t tripCount);

    const TripRecord& getRecord(int tripId) const;

    // Returns true if this run set a brand-new best time for the trip!
    bool submitRun(int tripId, float timeSec, const CharacterDef& character);

    int totalGoldMedals(const std::vector<TripDef>& trips) const;
    int totalCompletedTrips() const;

    static std::string formatTime(float seconds);

private:
    void load();
    void save() const;

    std::wstring m_filePath;
    std::vector<TripRecord> m_records;
    TripRecord m_emptyRecord{};
};

} // namespace kendall
