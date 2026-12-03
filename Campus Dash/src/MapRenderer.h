#pragma once

#include "CampusMap.h"
#include "Types.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <memory>
#include <string>
#include <vector>

namespace kendall {

class MapRenderer {
public:
    MapRenderer();
    ~MapRenderer();

    MapRenderer(const MapRenderer&) = delete;
    MapRenderer& operator=(const MapRenderer&) = delete;

    // Pre-renders the 2400x1920 campus base map and scaled minimap once after GDI+ starts
    void initialize(const CampusMap& map);

    // Draw the visible world slice (camera-centered) onto targetDC + Graphics
    void drawWorld(HDC targetDC,
                   Gdiplus::Graphics& g,
                   int viewW,
                   int viewH,
                   const CampusMap& map,
                   Vec2 camPos,
                   Vec2 playerPos,
                   float playerAngle,
                   float walkCycle,
                   bool isMoving,
                   bool isSprinting,
                   float boostTimer,
                   const CharacterDef& character,
                   const TripDef& trip,
                   const std::vector<DustParticle>& dust,
                   float timeSec);

    // Draw live minimap in HUD corner (or trip preview map on Trip Select screen!)
    void drawMinimap(Gdiplus::Graphics& g,
                     float x, float y, float w, float h,
                     const TripDef& trip,
                     bool showPlayer,
                     Vec2 playerPos,
                     float timeSec);

    // Draw charming vector character portrait inside card rect
    static void drawCharacterPortrait(Gdiplus::Graphics& g,
                                      const CharacterDef& ch,
                                      float cx, float cy, float radius,
                                      float animTime);

    // Draw rounded rectangle path helper
    static void addRoundedRect(Gdiplus::GraphicsPath& path,
                               float x, float y, float w, float h, float r);

    static std::wstring toWide(const std::string& s);

private:
    void bakeBaseMap(const CampusMap& map);
    void bakeMinimap(const CampusMap& map);

    void drawAthleticField(Gdiplus::Graphics& g, const AthleticField& field);
    void drawParkingLot(Gdiplus::Graphics& g, const ParkingLot& lot);
    void drawWaterStatic(Gdiplus::Graphics& g, const WaterBody& wb);
    void drawBuildingStatic(Gdiplus::Graphics& g, const Building& b);
    void drawTreeDynamic(Gdiplus::Graphics& g, const TreeProp& tree, float timeSec);
    void drawPlayerSprite(Gdiplus::Graphics& g,
                          Vec2 pos,
                          float angle,
                          float walkCycle,
                          bool isMoving,
                          bool isSprinting,
                          float boostTimer,
                          const CharacterDef& ch,
                          float timeSec);
    void drawDuck(Gdiplus::Graphics& g, const CampusDuck& d, float timeSec);
    void drawPickup(Gdiplus::Graphics& g, const CampusPickup& p, float timeSec);
    void drawGoalCompass(Gdiplus::Graphics& g, int viewW, int viewH,
                         Vec2 camPos, Vec2 playerPos, Vec2 goalPos, float timeSec);

    HDC m_mapDC = nullptr;
    HBITMAP m_mapBmp = nullptr;
    HBITMAP m_mapOldBmp = nullptr;
    void* m_mapBits = nullptr;

    std::unique_ptr<Gdiplus::Bitmap> m_minimapBmp;
    bool m_initialized = false;
};

} // namespace kendall
