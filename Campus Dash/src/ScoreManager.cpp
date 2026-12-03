#include "ScoreManager.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdio>
#include <fstream>
#include <sstream>

namespace kendall {

void ScoreManager::initialize(const std::wstring& exeDir, size_t tripCount) {
    m_records.assign(tripCount, TripRecord{});
    m_filePath = exeDir + L"\\kendall_dash_scores.txt";
    load();
}

const TripRecord& ScoreManager::getRecord(int tripId) const {
    if (tripId < 0 || static_cast<size_t>(tripId) >= m_records.size()) {
        return m_emptyRecord;
    }
    return m_records[tripId];
}

bool ScoreManager::submitRun(int tripId, float timeSec, const CharacterDef& character) {
    if (tripId < 0 || static_cast<size_t>(tripId) >= m_records.size()) {
        return false;
    }
    auto& rec = m_records[tripId];
    rec.completions++;
    bool isNewRecord = (!rec.hasScore || timeSec < rec.bestTime - 0.005f);
    if (isNewRecord) {
        rec.hasScore = true;
        rec.bestTime = timeSec;
        rec.bestCharId = character.id;
        rec.bestCharName = character.name;
    }
    save();
    return isNewRecord;
}

int ScoreManager::totalGoldMedals(const std::vector<TripDef>& trips) const {
    int count = 0;
    for (size_t i = 0; i < trips.size() && i < m_records.size(); ++i) {
        if (m_records[i].hasScore && evaluateMedal(trips[i], m_records[i].bestTime) == MedalRank::Gold) {
            ++count;
        }
    }
    return count;
}

int ScoreManager::totalCompletedTrips() const {
    int count = 0;
    for (const auto& r : m_records) {
        if (r.hasScore) ++count;
    }
    return count;
}

std::string ScoreManager::formatTime(float seconds) {
    if (seconds < 0.0f) seconds = 0.0f;
    int totalCentis = static_cast<int>(seconds * 100.0f + 0.5f);
    int mins = totalCentis / 6000;
    int secs = (totalCentis / 100) % 60;
    int centis = totalCentis % 100;
    char buf[32];
    if (mins > 0) {
        std::snprintf(buf, sizeof(buf), "%d:%02d.%02d", mins, secs, centis);
    } else {
        std::snprintf(buf, sizeof(buf), "%02d.%02ds", secs, centis);
    }
    return std::string(buf);
}

void ScoreManager::load() {
    // Convert wide path safely to UTF-8 / narrow for standard fstream on Windows MinGW
    int needed = WideCharToMultiByte(CP_ACP, 0, m_filePath.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (needed <= 1) return;
    std::string narrowPath(needed - 1, '\0');
    WideCharToMultiByte(CP_ACP, 0, m_filePath.c_str(), -1, &narrowPath[0], needed, nullptr, nullptr);

    std::ifstream in(narrowPath);
    if (!in.is_open()) return;

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream iss(line);
        int tripId = -1;
        int hasScore = 0;
        float bestTime = 0.0f;
        int bestCharId = 0;
        int completions = 0;
        if (!(iss >> tripId >> hasScore >> bestTime >> bestCharId >> completions)) continue;
        std::string charName;
        std::getline(iss, charName);
        if (!charName.empty() && charName[0] == ' ') {
            charName.erase(0, 1);
        }

        if (tripId >= 0 && static_cast<size_t>(tripId) < m_records.size()) {
            m_records[tripId].hasScore = (hasScore != 0);
            m_records[tripId].bestTime = bestTime;
            m_records[tripId].bestCharId = bestCharId;
            m_records[tripId].completions = completions;
            m_records[tripId].bestCharName = charName;
        }
    }
}

void ScoreManager::save() const {
    int needed = WideCharToMultiByte(CP_ACP, 0, m_filePath.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (needed <= 1) return;
    std::string narrowPath(needed - 1, '\0');
    WideCharToMultiByte(CP_ACP, 0, m_filePath.c_str(), -1, &narrowPath[0], needed, nullptr, nullptr);

    std::ofstream out(narrowPath, std::ios::trunc);
    if (!out.is_open()) return;

    out << "# MDC Kendall Campus Dash — Top Scores\n";
    out << "# tripId hasScore bestTime bestCharId completions bestCharName\n";
    for (size_t i = 0; i < m_records.size(); ++i) {
        const auto& r = m_records[i];
        out << i << " "
            << (r.hasScore ? 1 : 0) << " "
            << r.bestTime << " "
            << r.bestCharId << " "
            << r.completions << " "
            << r.bestCharName << "\n";
    }
}

} // namespace kendall
