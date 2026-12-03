#pragma once

#include "Audio.h"
#include "CampusMap.h"
#include "MapRenderer.h"
#include "ScoreManager.h"
#include "Types.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include <string>
#include <vector>

namespace kendall {

struct UiButton {
    std::string id;
    RectF rect;
    std::string label;
    bool primary = false;
    bool subtle = false;
};

class CampusDashGame {
public:
    CampusDashGame();
    ~CampusDashGame();

    void initialize(const std::wstring& exeDir);
    void shutdown();

    void update(float dt);
    void render(HDC targetDC, int width, int height);

    void onKeyDown(WPARAM vk);
    void onKeyUp(WPARAM vk);
    void onMouseMove(int x, int y);
    void onMouseDown(int x, int y);

private:
    void startTrip(int tripIndex);
    void spawnConfetti();
    void updatePlaying(float dt);
    void updateCamera(float dt);

    // UI Rendering helpers
    void renderTitleUI(Gdiplus::Graphics& g, int w, int h);
    void renderCharacterSelectUI(Gdiplus::Graphics& g, int w, int h);
    void renderTripSelectUI(Gdiplus::Graphics& g, int w, int h);
    void renderGameplayHUD(Gdiplus::Graphics& g, int w, int h);
    void renderCountdownOverlay(Gdiplus::Graphics& g, int w, int h);
    void renderPauseOverlay(Gdiplus::Graphics& g, int w, int h);
    void renderFinishOverlay(Gdiplus::Graphics& g, int w, int h);

    void drawButton(Gdiplus::Graphics& g, const UiButton& btn, bool hovered);
    void drawMedalBadge(Gdiplus::Graphics& g, MedalRank rank, float cx, float cy, float r);
    void drawStatBar(Gdiplus::Graphics& g, float x, float y, float w, float h,
                     const std::string& label, float ratio, ColorARGB fillCol);

    void handleButtonClick(const std::string& id);

    CampusMap m_map;
    MapRenderer m_renderer;
    ScoreManager m_scores;
    AudioEngine m_audio;

    std::vector<CharacterDef> m_characters;
    std::vector<TripDef> m_trips;

    GameState m_state = GameState::Title;
    int m_selectedChar = 0;
    int m_selectedTrip = 0;

    // Gameplay state
    Vec2 m_playerPos{ 1200.0f, 1100.0f };
    Vec2 m_playerVel{ 0.0f, 0.0f };
    float m_playerAngle = 0.0f;
    float m_walkCycle = 0.0f;
    float m_stamina = 100.0f;
    bool m_staminaExhausted = false;
    bool m_wasSprinting = false;
    float m_boostTimer = 0.0f;
    float m_dustTimer = 0.0f;
    float m_runTimer = 0.0f;
    float m_countdownTimer = 0.0f;
    int m_lastCountdownInt = 4;

    // Last finished run summary
    float m_lastFinishTime = 0.0f;
    bool m_lastWasNewRecord = false;
    MedalRank m_lastMedal = MedalRank::None;
    float m_prevBestTime = 0.0f;
    bool m_hadPrevBest = false;

    // Camera
    Vec2 m_camPos{ 1300.0f, 1150.0f };
    float m_globalTime = 0.0f;
    int m_viewW = DEFAULT_WIN_W;
    int m_viewH = DEFAULT_WIN_H;

    // Particles
    std::vector<DustParticle> m_dust;
    std::vector<ConfettiParticle> m_confetti;

    // Input state
    bool m_keyUp = false;
    bool m_keyDown = false;
    bool m_keyLeft = false;
    bool m_keyRight = false;
    bool m_keySprint = false;
    Vec2 m_mousePos{ -100.0f, -100.0f };

    // Dynamic clickable regions updated every render frame
    std::vector<UiButton> m_buttons;
    std::vector<RectF> m_charCardRects;
    std::vector<RectF> m_tripRowRects;
};

} // namespace kendall
