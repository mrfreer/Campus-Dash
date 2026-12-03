#include "Game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace kendall {

namespace {

constexpr float PI = 3.14159265358979323846f;
constexpr float PLAYER_RADIUS = 13.0f;

Gdiplus::Color toGdi(ColorARGB c) {
    return Gdiplus::Color(c.a, c.r, c.g, c.b);
}

std::wstring toW(const std::string& s) {
    return MapRenderer::toWide(s);
}

void drawShadowText(Gdiplus::Graphics& g,
                    const std::wstring& txt,
                    const Gdiplus::Font& font,
                    float x, float y,
                    Gdiplus::Color fg,
                    const Gdiplus::StringFormat* sf = nullptr) {
    Gdiplus::SolidBrush sh(Gdiplus::Color(150, 8, 15, 28));
    Gdiplus::SolidBrush br(fg);
    g.DrawString(txt.c_str(), -1, &font, Gdiplus::PointF(x + 1.5f, y + 1.5f), sf, &sh);
    g.DrawString(txt.c_str(), -1, &font, Gdiplus::PointF(x, y), sf, &br);
}

} // namespace

CampusDashGame::CampusDashGame() {
    m_characters = createCharacters();
    m_trips = createTrips();
}

CampusDashGame::~CampusDashGame() {
    shutdown();
}

void CampusDashGame::initialize(const std::wstring& exeDir) {
    m_scores.initialize(exeDir, m_trips.size());
    m_renderer.initialize(m_map);
    m_audio.start();

    // Start title flyover centered near Fred Shaw Plaza
    m_camPos = { 1320.0f, 1180.0f };
    m_playerPos = m_trips[0].startPos;
}

void CampusDashGame::shutdown() {
    m_audio.stop();
}

void CampusDashGame::startTrip(int tripIndex) {
    m_selectedTrip = std::clamp(tripIndex, 0, static_cast<int>(m_trips.size()) - 1);
    const auto& trip = m_trips[m_selectedTrip];
    const auto& ch = m_characters[m_selectedChar];

    m_map.resetRunEntities();
    m_playerPos = trip.startPos;
    m_playerVel = { 0.0f, 0.0f };

    // Face toward the destination right at the start line!
    Vec2 toGoal = trip.goalPos - trip.startPos;
    m_playerAngle = std::atan2(toGoal.y, toGoal.x);

    m_walkCycle = 0.0f;
    m_stamina = ch.maxStamina;
    m_staminaExhausted = false;
    m_wasSprinting = false;
    m_boostTimer = 0.0f;
    m_runTimer = 0.0f;
    m_countdownTimer = 1.95f;
    m_lastCountdownInt = 4;
    m_dust.clear();
    m_confetti.clear();

    m_camPos = m_playerPos;
    m_state = GameState::Countdown;
    m_audio.setMusicFast(true);
}

void CampusDashGame::spawnConfetti() {
    m_confetti.clear();
    const ColorARGB palette[] = {
        { 255, 250, 204, 21 },
        { 255, 56, 189, 248 },
        { 255, 52, 211, 153 },
        { 255, 248, 113, 113 },
        { 255, 192, 132, 252 },
        { 255, 255, 255, 255 }
    };
    for (int i = 0; i < 95; ++i) {
        float a = (static_cast<float>(i) / 95.0f) * 2.0f * PI + (i % 7) * 0.12f;
        float speed = 150.0f + static_cast<float>((i * 53) % 340);
        ConfettiParticle c;
        c.pos = { m_viewW * 0.5f, m_viewH * 0.38f };
        c.vel = { std::cos(a) * speed, std::sin(a) * speed - 180.0f };
        c.life = 2.6f + static_cast<float>(i % 10) * 0.14f;
        c.size = 5.5f + static_cast<float>(i % 5);
        c.angle = static_cast<float>(i * 29 % 360);
        c.spin = ((i % 2 == 0) ? 1.0f : -1.0f) * (160.0f + (i % 5) * 45.0f);
        c.color = palette[i % 6];
        m_confetti.push_back(c);
    }
}

void CampusDashGame::update(float dt) {
    m_globalTime += dt;
    m_map.updateAmbient(dt, m_globalTime);

    // Update dust particles
    for (auto it = m_dust.begin(); it != m_dust.end();) {
        it->life -= dt;
        it->pos += it->vel * dt;
        if (it->life <= 0.0f) it = m_dust.erase(it);
        else ++it;
    }

    // Update celebration confetti
    for (auto it = m_confetti.begin(); it != m_confetti.end();) {
        it->life -= dt;
        it->vel.y += 420.0f * dt;
        it->pos += it->vel * dt;
        it->angle += it->spin * dt;
        if (it->life <= 0.0f) it = m_confetti.erase(it);
        else ++it;
    }

    if (m_state == GameState::Title || m_state == GameState::CharacterSelect || m_state == GameState::TripSelect) {
        // Gentle scenic aerial orbit over MDC Kendall Campus!
        m_audio.setMusicFast(false);
        m_camPos.x = 1220.0f + std::cos(m_globalTime * 0.16f) * 380.0f;
        m_camPos.y = 1040.0f + std::sin(m_globalTime * 0.13f) * 280.0f;
        return;
    }

    if (m_state == GameState::Countdown) {
        m_countdownTimer -= dt;
        int curInt = static_cast<int>(std::ceil(m_countdownTimer / 0.65f));
        if (curInt < m_lastCountdownInt && curInt >= 1) {
            m_lastCountdownInt = curInt;
            m_audio.playCountdownBeep(false);
        }
        if (m_countdownTimer <= 0.0f) {
            m_audio.playCountdownBeep(true);
            m_state = GameState::Playing;
        }
        updateCamera(dt);
        return;
    }

    if (m_state == GameState::Playing) {
        updatePlaying(dt);
        updateCamera(dt);
        return;
    }

    if (m_state == GameState::Finished) {
        m_audio.setMusicFast(false);
        updateCamera(dt);
    }
}

void CampusDashGame::updatePlaying(float dt) {
    const auto& ch = m_characters[m_selectedChar];
    const auto& trip = m_trips[m_selectedTrip];

    m_runTimer += dt;
    if (m_boostTimer > 0.0f) {
        m_boostTimer = std::max(0.0f, m_boostTimer - dt);
    }

    // Read movement input
    Vec2 input{ 0.0f, 0.0f };
    if (m_keyUp) input.y -= 1.0f;
    if (m_keyDown) input.y += 1.0f;
    if (m_keyLeft) input.x -= 1.0f;
    if (m_keyRight) input.x += 1.0f;

    bool isMoving = (input.lengthSq() > 0.01f);
    Vec2 dir = isMoving ? input.normalized() : Vec2{ 0.0f, 0.0f };

    // Sprint & Stamina logic
    bool wantsSprint = m_keySprint && isMoving && !m_staminaExhausted;
    bool isSprinting = false;

    if (wantsSprint && m_stamina > 0.5f) {
        isSprinting = true;
        if (!m_wasSprinting) {
            m_audio.playDash();
        }
        m_stamina -= ch.staminaDrain * dt;
        if (m_stamina <= 0.0f) {
            m_stamina = 0.0f;
            m_staminaExhausted = true;
            isSprinting = false;
        }
    } else {
        m_stamina = std::min(ch.maxStamina, m_stamina + ch.staminaRegen * dt);
        if (m_staminaExhausted && m_stamina >= ch.maxStamina * 0.25f) {
            m_staminaExhausted = false;
        }
    }
    m_wasSprinting = isSprinting;

    // Calculate speed with surface bonus/penalty + Sprint + Cafecito boost!
    float speed = ch.baseSpeed;
    if (!m_map.isPavedSurface(m_playerPos)) {
        speed *= ch.grassPenalty;
    }
    if (isSprinting) {
        speed *= ch.sprintMult;
    }
    if (m_boostTimer > 0.0f) {
        speed *= 1.28f;
    }

    Vec2 targetVel = dir * speed;
    float accel = isMoving ? 14.0f : 12.0f;
    m_playerVel.x += (targetVel.x - m_playerVel.x) * std::min(1.0f, accel * dt);
    m_playerVel.y += (targetVel.y - m_playerVel.y) * std::min(1.0f, accel * dt);

    Vec2 desiredPos = m_playerPos + m_playerVel * dt;
    m_playerPos = m_map.resolveMovement(m_playerPos, desiredPos, PLAYER_RADIUS);

    // Smooth facing angle
    if (isMoving) {
        float targetAngle = std::atan2(dir.y, dir.x);
        float diff = targetAngle - m_playerAngle;
        while (diff > PI) diff -= 2.0f * PI;
        while (diff < -PI) diff += 2.0f * PI;
        m_playerAngle += diff * std::min(1.0f, 16.0f * dt);

        m_walkCycle += dt * (isSprinting ? 18.0f : 12.5f);

        // Spawn cute footstep dust / golden speed sparks!
        m_dustTimer -= dt;
        if (m_dustTimer <= 0.0f) {
            m_dustTimer = isSprinting || m_boostTimer > 0.0f ? 0.045f : 0.11f;
            DustParticle dp;
            dp.pos = m_playerPos - dir * 10.0f;
            dp.vel = { -dir.x * 24.0f, -dir.y * 24.0f };
            dp.maxLife = isSprinting ? 0.34f : 0.26f;
            dp.life = dp.maxLife;
            dp.size = (m_boostTimer > 0.0f) ? 6.0f : (isSprinting ? 5.2f : 3.6f);
            dp.color = (m_boostTimer > 0.0f)
                ? ColorARGB{ 210, 251, 191, 36 }
                : (isSprinting ? ColorARGB{ 165, 255, 255, 255 } : ColorARGB{ 115, 226, 222, 206 });
            m_dust.push_back(dp);
        }
    }

    // Check Cafecito / Water speed pickups!
    for (auto& p : m_map.pickups()) {
        if (p.collected) continue;
        if ((m_playerPos - p.pos).lengthSq() <= 32.0f * 32.0f) {
            p.collected = true;
            p.respawnTimer = 14.0f;
            m_stamina = ch.maxStamina;
            m_staminaExhausted = false;
            m_boostTimer = (p.kind == "cafecito") ? ch.boostDuration : (ch.boostDuration * 0.72f);
            m_audio.playBoost();

            // Sparkle burst!
            for (int i = 0; i < 10; ++i) {
                float a = i * (2.0f * PI / 10.0f);
                DustParticle sp;
                sp.pos = p.pos;
                sp.vel = { std::cos(a) * 75.0f, std::sin(a) * 75.0f };
                sp.maxLife = 0.42f;
                sp.life = 0.42f;
                sp.size = 5.5f;
                sp.color = (p.kind == "cafecito") ? ColorARGB{ 240, 251, 191, 36 }
                                                  : ColorARGB{ 240, 56, 189, 248 };
                m_dust.push_back(sp);
            }
        }
    }

    // Check Goal Completion!
    if ((m_playerPos - trip.goalPos).lengthSq() <= trip.goalRadius * trip.goalRadius) {
        const auto prev = m_scores.getRecord(trip.id);
        m_hadPrevBest = prev.hasScore;
        m_prevBestTime = prev.bestTime;

        m_lastFinishTime = m_runTimer;
        m_lastMedal = evaluateMedal(trip, m_lastFinishTime);
        m_lastWasNewRecord = m_scores.submitRun(trip.id, m_lastFinishTime, ch);

        m_state = GameState::Finished;
        m_audio.playFinish(m_lastWasNewRecord);
        spawnConfetti();
    }
}

void CampusDashGame::updateCamera(float dt) {
    // Smooth follow with subtle velocity look-ahead!
    Vec2 target = m_playerPos + m_playerVel * 0.18f;
    float halfW = m_viewW * 0.5f;
    float halfH = m_viewH * 0.5f;
    target.x = std::clamp(target.x, halfW, std::max(halfW, static_cast<float>(WORLD_W) - halfW));
    target.y = std::clamp(target.y, halfH, std::max(halfH, static_cast<float>(WORLD_H) - halfH));

    float follow = 1.0f - std::exp(-7.5f * dt);
    m_camPos.x += (target.x - m_camPos.x) * follow;
    m_camPos.y += (target.y - m_camPos.y) * follow;
}

void CampusDashGame::render(HDC targetDC, int width, int height) {
    m_viewW = std::max(640, width);
    m_viewH = std::max(480, height);
    m_buttons.clear();
    m_charCardRects.clear();
    m_tripRowRects.clear();

    Gdiplus::Graphics g(targetDC);
    g.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintClearTypeGridFit);

    const auto& ch = m_characters[m_selectedChar];
    const auto& trip = m_trips[m_selectedTrip];

    // Always render the living MDC Kendall Campus world underneath!
    bool isMoving = (m_state == GameState::Playing) && (m_playerVel.lengthSq() > 16.0f);
    m_renderer.drawWorld(targetDC, g, m_viewW, m_viewH,
                         m_map, m_camPos, m_playerPos, m_playerAngle, m_walkCycle,
                         isMoving, m_wasSprinting, m_boostTimer, ch, trip, m_dust, m_globalTime);

    switch (m_state) {
        case GameState::Title:
            renderTitleUI(g, m_viewW, m_viewH);
            break;
        case GameState::CharacterSelect:
            renderCharacterSelectUI(g, m_viewW, m_viewH);
            break;
        case GameState::TripSelect:
            renderTripSelectUI(g, m_viewW, m_viewH);
            break;
        case GameState::Countdown:
            renderGameplayHUD(g, m_viewW, m_viewH);
            renderCountdownOverlay(g, m_viewW, m_viewH);
            break;
        case GameState::Playing:
            renderGameplayHUD(g, m_viewW, m_viewH);
            break;
        case GameState::Paused:
            renderGameplayHUD(g, m_viewW, m_viewH);
            renderPauseOverlay(g, m_viewW, m_viewH);
            break;
        case GameState::Finished:
            renderGameplayHUD(g, m_viewW, m_viewH);
            renderFinishOverlay(g, m_viewW, m_viewH);
            break;
    }
}

void CampusDashGame::renderTitleUI(Gdiplus::Graphics& g, int w, int h) {
    // Rich translucent Miami ocean-navy vignette over live campus flyover
    Gdiplus::LinearGradientBrush dim(
        Gdiplus::PointF(0, 0), Gdiplus::PointF(0, static_cast<float>(h)),
        Gdiplus::Color(168, 8, 22, 46),
        Gdiplus::Color(195, 10, 32, 62));
    g.FillRectangle(&dim, 0, 0, w, h);

    float cardW = std::min(740.0f, w - 60.0f);
    float cardH = 440.0f;
    float cx = (w - cardW) * 0.5f;
    float cy = (h - cardH) * 0.5f;

    // Frosted card
    Gdiplus::GraphicsPath card;
    MapRenderer::addRoundedRect(card, cx, cy, cardW, cardH, 24.0f);
    Gdiplus::SolidBrush cardBg(Gdiplus::Color(232, 12, 27, 52));
    Gdiplus::Pen cardRim(Gdiplus::Color(210, 56, 189, 248), 2.5f);
    g.FillPath(&cardBg, &card);
    g.DrawPath(&cardRim, &card);

    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::StringFormat center;
    center.SetAlignment(Gdiplus::StringAlignmentCenter);

    // MDC Kendall Pill Badge
    Gdiplus::GraphicsPath pill;
    MapRenderer::addRoundedRect(pill, w * 0.5f - 170.0f, cy + 28.0f, 340.0f, 30.0f, 15.0f);
    Gdiplus::SolidBrush pillBg(Gdiplus::Color(255, 0, 118, 198));
    g.FillPath(&pillBg, &pill);
    Gdiplus::Font pillFont(&ff, 12.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
    g.DrawString(L"MIAMI DADE COLLEGE  \x2022  KENDALL CAMPUS", -1, &pillFont,
                 Gdiplus::PointF(w * 0.5f, cy + 35.0f), &center, &white);

    // Main Hero Title
    Gdiplus::Font titleFont(&ff, 46.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    drawShadowText(g, L"KENDALL CAMPUS DASH", titleFont, w * 0.5f, cy + 74.0f,
                   Gdiplus::Color(255, 255, 255, 255), &center);

    Gdiplus::Font subFont(&ff, 16.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::SolidBrush softBlue(Gdiplus::Color(255, 186, 224, 252));
    g.DrawString(L"Sprint across the real Kendall Campus map, grab Cafecito boosts, and set campus records!",
                 -1, &subFont, Gdiplus::PointF(w * 0.5f, cy + 134.0f), &center, &softBlue);

    // Show all 4 runner portraits lined up cheerfully!
    float rowY = cy + 216.0f;
    float spacing = 104.0f;
    float startX = w * 0.5f - spacing * 1.5f;
    for (int i = 0; i < 4; ++i) {
        MapRenderer::drawCharacterPortrait(g, m_characters[i], startX + i * spacing, rowY, 34.0f, m_globalTime);
    }

    // Progress badge (trips & gold medals)
    wchar_t progBuf[96];
    swprintf(progBuf, 96, L"Campus Records: %d / %d Trips Completed   \x2022   %d Gold Medals",
             m_scores.totalCompletedTrips(), static_cast<int>(m_trips.size()),
             m_scores.totalGoldMedals(m_trips));
    Gdiplus::Font progFont(&ff, 14.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::SolidBrush gold(Gdiplus::Color(255, 250, 204, 21));
    g.DrawString(progBuf, -1, &progFont, Gdiplus::PointF(w * 0.5f, cy + 266.0f), &center, &gold);

    // Primary Play Button
    UiButton playBtn{ "goto_chars", { w * 0.5f - 140.0f, cy + 305.0f, 280.0f, 54.0f }, "CHOOSE YOUR RUNNER", true, false };
    m_buttons.push_back(playBtn);
    drawButton(g, playBtn, playBtn.rect.contains(m_mousePos.x, m_mousePos.y));

    // Controls hint strip
    Gdiplus::Font hintFont(&ff, 12.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::SolidBrush muted(Gdiplus::Color(215, 168, 190, 214));
    g.DrawString(L"WASD / Arrows: Run   \x2022   SHIFT / SPACE: Sprint   \x2022   R: Quick Restart   \x2022   M: Toggle Music",
                 -1, &hintFont, Gdiplus::PointF(w * 0.5f, cy + 382.0f), &center, &muted);

    // Top-right Audio toggle
    UiButton muteBtn{ "toggle_mute", { static_cast<float>(w) - 126.0f, 18.0f, 108.0f, 34.0f },
                      m_audio.isMuted() ? "Audio: OFF" : "Audio: ON", false, true };
    m_buttons.push_back(muteBtn);
    drawButton(g, muteBtn, muteBtn.rect.contains(m_mousePos.x, m_mousePos.y));
}

void CampusDashGame::renderCharacterSelectUI(Gdiplus::Graphics& g, int w, int h) {
    Gdiplus::SolidBrush dim(Gdiplus::Color(196, 8, 20, 42));
    g.FillRectangle(&dim, 0, 0, w, h);

    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::StringFormat center;
    center.SetAlignment(Gdiplus::StringAlignmentCenter);

    Gdiplus::Font headFont(&ff, 34.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    drawShadowText(g, L"PICK YOUR MDC KENDALL STUDENT", headFont, w * 0.5f, 26.0f,
                   Gdiplus::Color(255, 255, 255, 255), &center);

    Gdiplus::Font subFont(&ff, 14.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::SolidBrush soft(Gdiplus::Color(255, 178, 214, 246));
    g.DrawString(L"Each student has their own Kendall campus backstory and unique running perk!",
                 -1, &subFont, Gdiplus::PointF(w * 0.5f, 70.0f), &center, &soft);

    // 4 responsive student cards side-by-side
    float margin = 28.0f;
    float gap = 18.0f;
    float totalW = static_cast<float>(w) - margin * 2.0f;
    float cardW = (totalW - gap * 3.0f) / 4.0f;
    float cardH = std::min(530.0f, static_cast<float>(h) - 196.0f);
    float topY = 104.0f;

    Gdiplus::Font nameFont(&ff, 19.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font nickFont(&ff, 13.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font majorFont(&ff, 12.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font bodyFont(&ff, 12.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font perkFont(&ff, 11.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);

    for (int i = 0; i < static_cast<int>(m_characters.size()); ++i) {
        const auto& ch = m_characters[i];
        RectF cr = { margin + i * (cardW + gap), topY, cardW, cardH };
        m_charCardRects.push_back(cr);

        bool selected = (i == m_selectedChar);
        bool hovered = cr.contains(m_mousePos.x, m_mousePos.y);

        Gdiplus::GraphicsPath cp;
        MapRenderer::addRoundedRect(cp, cr.x, cr.y, cr.w, cr.h, 18.0f);
        Gdiplus::SolidBrush cbg(selected ? Gdiplus::Color(246, 20, 46, 86)
                                         : (hovered ? Gdiplus::Color(238, 17, 36, 68)
                                                    : Gdiplus::Color(225, 13, 28, 54)));
        Gdiplus::Pen crim(selected ? Gdiplus::Color(255, 250, 204, 21)
                                   : (hovered ? Gdiplus::Color(220, 96, 178, 248)
                                              : Gdiplus::Color(120, 72, 110, 152)),
                          selected ? 3.5f : 1.8f);
        g.FillPath(&cbg, &cp);
        g.DrawPath(&crim, &cp);

        float cx = cr.x + cr.w * 0.5f;

        // Selected ribbon tag
        if (selected) {
            Gdiplus::GraphicsPath tag;
            MapRenderer::addRoundedRect(tag, cx - 54.0f, cr.y - 12.0f, 108.0f, 24.0f, 12.0f);
            Gdiplus::SolidBrush goldBg(Gdiplus::Color(255, 250, 204, 21));
            Gdiplus::SolidBrush darkTxt(Gdiplus::Color(255, 15, 23, 42));
            g.FillPath(&goldBg, &tag);
            Gdiplus::StringFormat sf;
            sf.SetAlignment(Gdiplus::StringAlignmentCenter);
            sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
            g.DrawString(L"SELECTED", -1, &perkFont, Gdiplus::PointF(cx, cr.y), &sf, &darkTxt);
        }

        // Portrait
        MapRenderer::drawCharacterPortrait(g, ch, cx, cr.y + 68.0f, 44.0f, m_globalTime);

        // Name & Nickname
        Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
        Gdiplus::SolidBrush gold(Gdiplus::Color(255, 250, 204, 21));
        Gdiplus::SolidBrush cyan(Gdiplus::Color(255, 125, 211, 252));
        Gdiplus::SolidBrush lightGray(Gdiplus::Color(235, 218, 230, 244));

        g.DrawString(toW(ch.name).c_str(), -1, &nameFont, Gdiplus::PointF(cx, cr.y + 122.0f), &center, &white);
        g.DrawString(toW(ch.nickname).c_str(), -1, &nickFont, Gdiplus::PointF(cx, cr.y + 146.0f), &center, &gold);

        std::string majLine = ch.major + "  (" + ch.homeBuilding + ")";
        g.DrawString(toW(majLine).c_str(), -1, &majorFont,
                     Gdiplus::RectF(cr.x + 12.0f, cr.y + 168.0f, cr.w - 24.0f, 34.0f), &center, &cyan);

        // Backstory paragraph (cleanly word-wrapped!)
        Gdiplus::StringFormat leftWrap;
        leftWrap.SetAlignment(Gdiplus::StringAlignmentNear);
        g.DrawString(toW(ch.backstory).c_str(), -1, &bodyFont,
                     Gdiplus::RectF(cr.x + 16.0f, cr.y + 206.0f, cr.w - 32.0f, 132.0f), &leftWrap, &lightGray);

        // Stat Bars near bottom of card
        float statY = cr.bottom() - 168.0f;
        float barW = cr.w - 36.0f;
        drawStatBar(g, cr.x + 18.0f, statY, barW, 9.0f, "Base Speed",
                    (ch.baseSpeed - 155.0f) / 42.0f, { 255, 56, 189, 248 });
        drawStatBar(g, cr.x + 18.0f, statY + 34.0f, barW, 9.0f, "Sprint Burst",
                    (ch.sprintMult - 1.32f) / 0.30f, { 255, 250, 204, 21 });
        drawStatBar(g, cr.x + 18.0f, statY + 68.0f, barW, 9.0f, "Stamina Tank",
                    (ch.maxStamina - 70.0f) / 72.0f, { 255, 52, 211, 153 });

        // Perk Box
        Gdiplus::GraphicsPath perkBox;
        MapRenderer::addRoundedRect(perkBox, cr.x + 14.0f, cr.bottom() - 60.0f, cr.w - 28.0f, 44.0f, 10.0f);
        Gdiplus::SolidBrush perkBg(Gdiplus::Color(180, 10, 22, 42));
        g.FillPath(&perkBg, &perkBox);
        Gdiplus::StringFormat perkSf;
        perkSf.SetAlignment(Gdiplus::StringAlignmentCenter);
        perkSf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        g.DrawString(toW(ch.perkText).c_str(), -1, &perkFont,
                     Gdiplus::RectF(cr.x + 18.0f, cr.bottom() - 58.0f, cr.w - 36.0f, 40.0f), &perkSf, &gold);
    }

    // Bottom Navigation Buttons
    float btnY = static_cast<float>(h) - 68.0f;
    UiButton backBtn{ "goto_title", { 28.0f, btnY, 150.0f, 46.0f }, "Back", false, true };
    UiButton nextBtn{ "goto_trips", { w * 0.5f - 155.0f, btnY, 310.0f, 48.0f }, "PICK A CAMPUS TRIP  ->", true, false };
    m_buttons.push_back(backBtn);
    m_buttons.push_back(nextBtn);
    drawButton(g, backBtn, backBtn.rect.contains(m_mousePos.x, m_mousePos.y));
    drawButton(g, nextBtn, nextBtn.rect.contains(m_mousePos.x, m_mousePos.y));
}

void CampusDashGame::renderTripSelectUI(Gdiplus::Graphics& g, int w, int h) {
    Gdiplus::SolidBrush dim(Gdiplus::Color(202, 8, 20, 42));
    g.FillRectangle(&dim, 0, 0, w, h);

    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::Font headFont(&ff, 30.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    drawShadowText(g, L"CHOOSE YOUR CAMPUS TRIP", headFont, 32.0f, 22.0f, Gdiplus::Color(255, 255, 255, 255));

    // Active runner pill in top-right
    const auto& ch = m_characters[m_selectedChar];
    float runnerBoxX = static_cast<float>(w) - 340.0f;
    Gdiplus::GraphicsPath rp;
    MapRenderer::addRoundedRect(rp, runnerBoxX, 16.0f, 308.0f, 52.0f, 14.0f);
    Gdiplus::SolidBrush rbg(Gdiplus::Color(225, 18, 38, 72));
    Gdiplus::Pen rrim(Gdiplus::Color(180, 56, 189, 248), 1.6f);
    g.FillPath(&rbg, &rp);
    g.DrawPath(&rrim, &rp);
    MapRenderer::drawCharacterPortrait(g, ch, runnerBoxX + 28.0f, 42.0f, 20.0f, m_globalTime);

    Gdiplus::Font smallBold(&ff, 13.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font tiny(&ff, 11.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
    Gdiplus::SolidBrush soft(Gdiplus::Color(255, 168, 210, 246));
    g.DrawString(toW(ch.name).c_str(), -1, &smallBold, Gdiplus::PointF(runnerBoxX + 56.0f, 23.0f), &white);
    g.DrawString(toW(ch.nickname + " • " + ch.homeBuilding).c_str(), -1, &tiny, Gdiplus::PointF(runnerBoxX + 56.0f, 42.0f), &soft);

    UiButton switchBtn{ "goto_chars", { runnerBoxX + 226.0f, 26.0f, 72.0f, 32.0f }, "Switch", false, true };
    m_buttons.push_back(switchBtn);
    drawButton(g, switchBtn, switchBtn.rect.contains(m_mousePos.x, m_mousePos.y));

    // Left Panel: 8 Campus Trips List
    float leftX = 32.0f;
    float topY = 84.0f;
    float leftW = std::min(530.0f, w * 0.44f);
    float availH = static_cast<float>(h) - topY - 28.0f;
    float rowGap = 8.0f;
    float rowH = (availH - rowGap * (static_cast<float>(m_trips.size()) - 1.0f)) / static_cast<float>(m_trips.size());

    Gdiplus::Font rowTitle(&ff, 14.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font rowSub(&ff, 11.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font scoreFont(&ff, 13.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::SolidBrush gold(Gdiplus::Color(255, 250, 204, 21));
    Gdiplus::SolidBrush muted(Gdiplus::Color(200, 152, 174, 198));
    Gdiplus::StringFormat rightAlign;
    rightAlign.SetAlignment(Gdiplus::StringAlignmentFar);

    for (int i = 0; i < static_cast<int>(m_trips.size()); ++i) {
        const auto& t = m_trips[i];
        const auto& rec = m_scores.getRecord(t.id);
        RectF rr = { leftX, topY + i * (rowH + rowGap), leftW, rowH };
        m_tripRowRects.push_back(rr);

        bool sel = (i == m_selectedTrip);
        bool hov = rr.contains(m_mousePos.x, m_mousePos.y);

        Gdiplus::GraphicsPath p;
        MapRenderer::addRoundedRect(p, rr.x, rr.y, rr.w, rr.h, 12.0f);
        Gdiplus::SolidBrush bg(sel ? Gdiplus::Color(246, 22, 54, 102)
                                   : (hov ? Gdiplus::Color(232, 18, 40, 74)
                                          : Gdiplus::Color(215, 13, 28, 54)));
        Gdiplus::Pen rim(sel ? Gdiplus::Color(255, 250, 204, 21)
                             : Gdiplus::Color(115, 72, 112, 154), sel ? 2.6f : 1.3f);
        g.FillPath(&bg, &p);
        g.DrawPath(&rim, &p);

        MedalRank rank = rec.hasScore ? evaluateMedal(t, rec.bestTime) : MedalRank::None;
        drawMedalBadge(g, rank, rr.x + 26.0f, rr.center().y, 13.5f);

        std::string numTitle = std::to_string(i + 1) + ". " + t.title;
        g.DrawString(toW(numTitle).c_str(), -1, &rowTitle, Gdiplus::PointF(rr.x + 48.0f, rr.y + 8.0f), &white);
        std::string route = t.fromName + "  ->  " + t.toName;
        g.DrawString(toW(route).c_str(), -1, &rowSub,
                     Gdiplus::RectF(rr.x + 48.0f, rr.y + 29.0f, rr.w - 155.0f, 22.0f), nullptr, &soft);

        if (rec.hasScore) {
            g.DrawString(toW("BEST " + ScoreManager::formatTime(rec.bestTime)).c_str(),
                         -1, &scoreFont, Gdiplus::PointF(rr.right() - 14.0f, rr.y + 12.0f), &rightAlign, &gold);
            g.DrawString(toW(rec.bestCharName).c_str(),
                         -1, &rowSub, Gdiplus::PointF(rr.right() - 14.0f, rr.y + 32.0f), &rightAlign, &muted);
        } else {
            g.DrawString(L"NO TIME YET", -1, &rowSub,
                         Gdiplus::PointF(rr.right() - 14.0f, rr.center().y - 7.0f), &rightAlign, &muted);
        }
    }

    // Right Panel: Selected Trip Story, Interactive Route Map Preview & Start Button!
    float rightX = leftX + leftW + 24.0f;
    float rightW = static_cast<float>(w) - rightX - 32.0f;
    float rightH = availH;

    Gdiplus::GraphicsPath panel;
    MapRenderer::addRoundedRect(panel, rightX, topY, rightW, rightH, 18.0f);
    Gdiplus::SolidBrush panelBg(Gdiplus::Color(238, 13, 29, 56));
    Gdiplus::Pen panelRim(Gdiplus::Color(175, 56, 189, 248), 2.0f);
    g.FillPath(&panelBg, &panel);
    g.DrawPath(&panelRim, &panel);

    const auto& selTrip = m_trips[m_selectedTrip];
    const auto& selRec = m_scores.getRecord(selTrip.id);

    Gdiplus::Font bigTitle(&ff, 23.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font storyFont(&ff, 14.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font tipFont(&ff, 12.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);

    g.DrawString(toW(selTrip.title).c_str(), -1, &bigTitle,
                 Gdiplus::PointF(rightX + 22.0f, topY + 18.0f), &white);

    std::string routeLine = "START: " + selTrip.fromName + "   |   GOAL: " + selTrip.toName;
    g.DrawString(toW(routeLine).c_str(), -1, &tipFont,
                 Gdiplus::RectF(rightX + 22.0f, topY + 50.0f, rightW - 44.0f, 24.0f), nullptr, &gold);

    // Live scaled MDC Kendall Campus Route Preview Map!
    float mapW = std::min(rightW - 48.0f, 395.0f);
    float mapH = mapW * (static_cast<float>(WORLD_H) / static_cast<float>(WORLD_W));
    float maxMapH = rightH * 0.44f;
    if (mapH > maxMapH) {
        mapH = maxMapH;
        mapW = mapH * (static_cast<float>(WORLD_W) / static_cast<float>(WORLD_H));
    }
    float mapX = rightX + (rightW - mapW) * 0.5f;
    float mapY = topY + 84.0f;
    m_renderer.drawMinimap(g, mapX, mapY, mapW, mapH, selTrip, false, { 0, 0 }, m_globalTime);

    // Mission Backstory Box
    float storyY = mapY + mapH + 18.0f;
    Gdiplus::SolidBrush storyColor(Gdiplus::Color(245, 226, 238, 250));
    g.DrawString(toW(selTrip.story).c_str(), -1, &storyFont,
                 Gdiplus::RectF(rightX + 22.0f, storyY, rightW - 44.0f, 76.0f), nullptr, &storyColor);

    // Pro Tip
    Gdiplus::SolidBrush emerald(Gdiplus::Color(255, 110, 231, 183));
    g.DrawString(toW("ROUTE TIP: " + selTrip.tip).c_str(), -1, &tipFont,
                 Gdiplus::RectF(rightX + 22.0f, storyY + 78.0f, rightW - 44.0f, 26.0f), nullptr, &emerald);

    // Medal Targets & Best Record Strip
    float metaY = topY + rightH - 134.0f;
    Gdiplus::GraphicsPath metaBox;
    MapRenderer::addRoundedRect(metaBox, rightX + 20.0f, metaY, rightW - 40.0f, 52.0f, 12.0f);
    Gdiplus::SolidBrush metaBg(Gdiplus::Color(200, 8, 20, 40));
    g.FillPath(&metaBg, &metaBox);

    wchar_t targetsBuf[128];
    swprintf(targetsBuf, 128, L"GOLD <= %hs   \x2022   SILVER <= %hs   \x2022   BRONZE <= %hs",
             ScoreManager::formatTime(selTrip.goldTime).c_str(),
             ScoreManager::formatTime(selTrip.silverTime).c_str(),
             ScoreManager::formatTime(selTrip.bronzeTime).c_str());
    Gdiplus::StringFormat center;
    center.SetAlignment(Gdiplus::StringAlignmentCenter);
    g.DrawString(targetsBuf, -1, &tipFont, Gdiplus::PointF(rightX + rightW * 0.5f, metaY + 8.0f), &center, &gold);

    std::string recLine = selRec.hasScore
        ? ("Top Score: " + ScoreManager::formatTime(selRec.bestTime) + "  by " + selRec.bestCharName +
           "  (" + std::to_string(selRec.completions) + " runs)")
        : "Top Score: Unclaimed — Be the first to set the Kendall Campus record!";
    g.DrawString(toW(recLine).c_str(), -1, &rowSub,
                 Gdiplus::PointF(rightX + rightW * 0.5f, metaY + 29.0f), &center, &soft);

    // Big START RUN Button!
    UiButton startBtn{ "start_trip", { rightX + 22.0f, topY + rightH - 68.0f, rightW - 44.0f, 50.0f },
                       "START TIMED RUN!  (ENTER)", true, false };
    m_buttons.push_back(startBtn);
    drawButton(g, startBtn, startBtn.rect.contains(m_mousePos.x, m_mousePos.y));
}

void CampusDashGame::renderGameplayHUD(Gdiplus::Graphics& g, int w, int h) {
    const auto& ch = m_characters[m_selectedChar];
    const auto& trip = m_trips[m_selectedTrip];
    const auto& rec = m_scores.getRecord(trip.id);

    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
    Gdiplus::SolidBrush gold(Gdiplus::Color(255, 250, 204, 21));
    Gdiplus::SolidBrush cyan(Gdiplus::Color(255, 125, 211, 252));

    // 1. Top-Left Mission & Runner Status Panel
    {
        Gdiplus::GraphicsPath p;
        MapRenderer::addRoundedRect(p, 16.0f, 14.0f, 344.0f, 84.0f, 16.0f);
        Gdiplus::SolidBrush bg(Gdiplus::Color(220, 12, 26, 50));
        Gdiplus::Pen rim(Gdiplus::Color(175, 56, 189, 248), 1.8f);
        g.FillPath(&bg, &p);
        g.DrawPath(&rim, &p);

        MapRenderer::drawCharacterPortrait(g, ch, 52.0f, 56.0f, 26.0f, m_globalTime);

        Gdiplus::Font fTitle(&ff, 13.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::Font fSub(&ff, 11.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        g.DrawString(toW("GOAL: " + trip.toName).c_str(), -1, &fTitle,
                     Gdiplus::RectF(88.0f, 20.0f, 262.0f, 20.0f), nullptr, &gold);

        std::string loc = m_map.describeLocation(m_playerPos);
        g.DrawString(toW(loc).c_str(), -1, &fSub,
                     Gdiplus::RectF(88.0f, 40.0f, 262.0f, 18.0f), nullptr, &cyan);

        // Stamina bar!
        float stamRatio = std::clamp(m_stamina / ch.maxStamina, 0.0f, 1.0f);
        ColorARGB barCol = (m_boostTimer > 0.0f)
            ? ColorARGB{ 255, 250, 204, 21 }
            : (m_staminaExhausted ? ColorARGB{ 255, 239, 68, 68 } : ColorARGB{ 255, 52, 211, 153 });

        Gdiplus::GraphicsPath track;
        MapRenderer::addRoundedRect(track, 88.0f, 64.0f, 256.0f, 12.0f, 6.0f);
        Gdiplus::SolidBrush trackBg(Gdiplus::Color(180, 30, 46, 72));
        g.FillPath(&trackBg, &track);

        if (stamRatio > 0.02f) {
            Gdiplus::GraphicsPath fill;
            MapRenderer::addRoundedRect(fill, 88.0f, 64.0f, std::max(12.0f, 256.0f * stamRatio), 12.0f, 6.0f);
            Gdiplus::SolidBrush fb(toGdi(barCol));
            g.FillPath(&fb, &fill);
        }

        Gdiplus::Font micro(&ff, 9.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        std::wstring stamTxt = (m_boostTimer > 0.0f) ? L"CAFECITO SPEED BOOST!"
                                                     : (m_staminaExhausted ? L"RECOVERING..." : L"SHIFT / SPACE: SPRINT");
        g.DrawString(stamTxt.c_str(), -1, &micro, Gdiplus::PointF(92.0f, 78.0f), &white);
    }

    // 2. Top-Center Live Stopwatch!
    {
        float tw = 220.0f;
        float tx = (w - tw) * 0.5f;
        Gdiplus::GraphicsPath p;
        MapRenderer::addRoundedRect(p, tx, 14.0f, tw, 72.0f, 16.0f);
        Gdiplus::SolidBrush bg(Gdiplus::Color(228, 10, 22, 44));
        Gdiplus::Pen rim(Gdiplus::Color(235, 250, 204, 21), 2.2f);
        g.FillPath(&bg, &p);
        g.DrawPath(&rim, &p);

        Gdiplus::StringFormat center;
        center.SetAlignment(Gdiplus::StringAlignmentCenter);
        Gdiplus::Font timerFont(&ff, 30.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::Font bestFont(&ff, 11.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);

        std::string tStr = ScoreManager::formatTime(m_runTimer);
        g.DrawString(toW(tStr).c_str(), -1, &timerFont, Gdiplus::PointF(w * 0.5f, 19.0f), &center, &white);

        std::string bStr = rec.hasScore
            ? ("TOP SCORE: " + ScoreManager::formatTime(rec.bestTime))
            : ("GOLD TARGET: " + ScoreManager::formatTime(trip.goldTime));
        g.DrawString(toW(bStr).c_str(), -1, &bestFont, Gdiplus::PointF(w * 0.5f, 59.0f), &center, &gold);
    }

    // 3. Top-Right Quick Action Pills (Restart / Trips / Audio)
    {
        float rx = static_cast<float>(w) - 16.0f;
        UiButton pauseBtn{ "pause_game", { rx - 82.0f, 16.0f, 82.0f, 34.0f }, "Menu", false, true };
        UiButton restartBtn{ "restart_trip", { rx - 178.0f, 16.0f, 88.0f, 34.0f }, "Retry (R)", false, true };
        UiButton muteBtn{ "toggle_mute", { rx - 266.0f, 16.0f, 80.0f, 34.0f },
                          m_audio.isMuted() ? "Muted" : "Audio", false, true };
        m_buttons.push_back(pauseBtn);
        m_buttons.push_back(restartBtn);
        m_buttons.push_back(muteBtn);
        drawButton(g, pauseBtn, pauseBtn.rect.contains(m_mousePos.x, m_mousePos.y));
        drawButton(g, restartBtn, restartBtn.rect.contains(m_mousePos.x, m_mousePos.y));
        drawButton(g, muteBtn, muteBtn.rect.contains(m_mousePos.x, m_mousePos.y));
    }

    // 4. Bottom-Right Live Minimap!
    float mmW = 225.0f;
    float mmH = 180.0f;
    m_renderer.drawMinimap(g, static_cast<float>(w) - mmW - 18.0f, static_cast<float>(h) - mmH - 18.0f,
                           mmW, mmH, trip, true, m_playerPos, m_globalTime);

    // 5. Bottom-Left Mini Legend Pill
    {
        Gdiplus::GraphicsPath p;
        MapRenderer::addRoundedRect(p, 16.0f, static_cast<float>(h) - 42.0f, 345.0f, 28.0f, 10.0f);
        Gdiplus::SolidBrush bg(Gdiplus::Color(185, 12, 26, 50));
        g.FillPath(&bg, &p);
        Gdiplus::Font f(&ff, 11.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush soft(Gdiplus::Color(235, 210, 230, 248));
        g.DrawString(L"WASD/Arrows: Run  \x2022  Shift/Space: Sprint  \x2022  Grab Cafecito Boosts!",
                     -1, &f, Gdiplus::PointF(26.0f, static_cast<float>(h) - 35.0f), &soft);
    }
}

void CampusDashGame::renderCountdownOverlay(Gdiplus::Graphics& g, int w, int h) {
    int count = std::max(1, static_cast<int>(std::ceil(m_countdownTimer / 0.65f)));
    const auto& trip = m_trips[m_selectedTrip];

    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::StringFormat center;
    center.SetAlignment(Gdiplus::StringAlignmentCenter);

    // Trip banner above countdown
    Gdiplus::GraphicsPath p;
    MapRenderer::addRoundedRect(p, w * 0.5f - 260.0f, h * 0.20f, 520.0f, 78.0f, 16.0f);
    Gdiplus::SolidBrush bg(Gdiplus::Color(225, 12, 26, 52));
    Gdiplus::Pen rim(Gdiplus::Color(220, 250, 204, 21), 2.0f);
    g.FillPath(&bg, &p);
    g.DrawPath(&rim, &p);

    Gdiplus::Font tFont(&ff, 20.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font sFont(&ff, 13.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::SolidBrush gold(Gdiplus::Color(255, 250, 204, 21));
    Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
    g.DrawString(toW(trip.title).c_str(), -1, &tFont, Gdiplus::PointF(w * 0.5f, h * 0.20f + 12.0f), &center, &gold);
    g.DrawString(toW("Dash to " + trip.toName + "!").c_str(), -1, &sFont,
                 Gdiplus::PointF(w * 0.5f, h * 0.20f + 44.0f), &center, &white);

    // Huge pulsing 3 - 2 - 1!
    Gdiplus::Font numFont(&ff, 92.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    drawShadowText(g, std::to_wstring(count), numFont, w * 0.5f, h * 0.42f,
                   Gdiplus::Color(255, 250, 204, 21), &center);
}

void CampusDashGame::renderPauseOverlay(Gdiplus::Graphics& g, int w, int h) {
    Gdiplus::SolidBrush dim(Gdiplus::Color(168, 8, 18, 36));
    g.FillRectangle(&dim, 0, 0, w, h);

    float cw = 360.0f, ch = 300.0f;
    float cx = (w - cw) * 0.5f, cy = (h - ch) * 0.5f;

    Gdiplus::GraphicsPath p;
    MapRenderer::addRoundedRect(p, cx, cy, cw, ch, 20.0f);
    Gdiplus::SolidBrush bg(Gdiplus::Color(242, 14, 30, 58));
    Gdiplus::Pen rim(Gdiplus::Color(220, 56, 189, 248), 2.2f);
    g.FillPath(&bg, &p);
    g.DrawPath(&rim, &p);

    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::Font head(&ff, 26.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::StringFormat center;
    center.SetAlignment(Gdiplus::StringAlignmentCenter);
    drawShadowText(g, L"PAUSED", head, w * 0.5f, cy + 22.0f, Gdiplus::Color(255, 255, 255, 255), &center);

    UiButton resume{ "resume_game", { cx + 36.0f, cy + 74.0f, cw - 72.0f, 44.0f }, "Resume Run", true, false };
    UiButton retry{ "restart_trip", { cx + 36.0f, cy + 128.0f, cw - 72.0f, 42.0f }, "Restart Trip (R)", false, false };
    UiButton trips{ "goto_trips", { cx + 36.0f, cy + 180.0f, cw - 72.0f, 42.0f }, "Choose Another Trip", false, true };
    UiButton chars{ "goto_chars", { cx + 36.0f, cy + 232.0f, cw - 72.0f, 42.0f }, "Switch Student", false, true };

    for (const auto& b : { resume, retry, trips, chars }) {
        m_buttons.push_back(b);
        drawButton(g, b, b.rect.contains(m_mousePos.x, m_mousePos.y));
    }
}

void CampusDashGame::renderFinishOverlay(Gdiplus::Graphics& g, int w, int h) {
    Gdiplus::SolidBrush dim(Gdiplus::Color(152, 8, 18, 36));
    g.FillRectangle(&dim, 0, 0, w, h);

    // Draw lively confetti!
    for (const auto& c : m_confetti) {
        auto st = g.Save();
        g.TranslateTransform(c.pos.x, c.pos.y);
        g.RotateTransform(c.angle);
        Gdiplus::SolidBrush br(toGdi(c.color));
        g.FillRectangle(&br, -c.size * 0.5f, -c.size * 0.3f, c.size, c.size * 0.6f);
        g.Restore(st);
    }

    const auto& trip = m_trips[m_selectedTrip];
    const auto& ch = m_characters[m_selectedChar];
    const auto& rec = m_scores.getRecord(trip.id);

    float cw = 520.0f, cardH = 420.0f;
    float cx = (w - cw) * 0.5f, cy = (h - cardH) * 0.5f;

    Gdiplus::GraphicsPath card;
    MapRenderer::addRoundedRect(card, cx, cy, cw, cardH, 22.0f);
    Gdiplus::SolidBrush bg(Gdiplus::Color(246, 13, 29, 58));
    Gdiplus::Pen rim(m_lastWasNewRecord ? Gdiplus::Color(255, 250, 204, 21)
                                        : Gdiplus::Color(235, 56, 189, 248), 3.0f);
    g.FillPath(&bg, &card);
    g.DrawPath(&rim, &card);

    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::StringFormat center;
    center.SetAlignment(Gdiplus::StringAlignmentCenter);
    Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
    Gdiplus::SolidBrush gold(Gdiplus::Color(255, 250, 204, 21));
    Gdiplus::SolidBrush cyan(Gdiplus::Color(255, 125, 211, 252));
    Gdiplus::SolidBrush emerald(Gdiplus::Color(255, 110, 231, 183));

    if (m_lastWasNewRecord) {
        Gdiplus::GraphicsPath ribbon;
        MapRenderer::addRoundedRect(ribbon, w * 0.5f - 130.0f, cy - 16.0f, 260.0f, 32.0f, 16.0f);
        Gdiplus::SolidBrush goldBg(Gdiplus::Color(255, 250, 204, 21));
        Gdiplus::SolidBrush ink(Gdiplus::Color(255, 15, 23, 42));
        g.FillPath(&goldBg, &ribbon);
        Gdiplus::Font ribFont(&ff, 13.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        g.DrawString(L"NEW CAMPUS RECORD!", -1, &ribFont, Gdiplus::PointF(w * 0.5f, cy - 8.0f), &center, &ink);
    }

    Gdiplus::Font headFont(&ff, 24.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font subFont(&ff, 13.5f, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    Gdiplus::Font timeFont(&ff, 46.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);

    drawShadowText(g, L"TRIP COMPLETE!", headFont, w * 0.5f, cy + 28.0f, Gdiplus::Color(255, 255, 255, 255), &center);
    g.DrawString(toW(trip.title + "  (" + ch.name + ")").c_str(), -1, &subFont,
                 Gdiplus::PointF(w * 0.5f, cy + 62.0f), &center, &cyan);

    // Portrait + Giant Time + Medal side by side
    MapRenderer::drawCharacterPortrait(g, ch, cx + 88.0f, cy + 148.0f, 38.0f, m_globalTime);
    drawShadowText(g, toW(ScoreManager::formatTime(m_lastFinishTime)), timeFont, w * 0.5f, cy + 118.0f,
                   Gdiplus::Color(255, 250, 204, 21), &center);
    drawMedalBadge(g, m_lastMedal, cx + cw - 88.0f, cy + 148.0f, 34.0f);

    std::string medalLabel = (m_lastMedal == MedalRank::Gold) ? "GOLD MEDAL! Pure Kendall Legend!"
                           : (m_lastMedal == MedalRank::Silver) ? "SILVER MEDAL! So close to Gold!"
                           : (m_lastMedal == MedalRank::Bronze) ? "BRONZE MEDAL! Made it before the bell!"
                           : "COMPLETED! Grab Cafecito boosts to shave seconds!";
    Gdiplus::Font medFont(&ff, 14.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    g.DrawString(toW(medalLabel).c_str(), -1, &medFont, Gdiplus::PointF(w * 0.5f, cy + 204.0f), &center, &emerald);

    // Record comparison box
    Gdiplus::GraphicsPath box;
    MapRenderer::addRoundedRect(box, cx + 28.0f, cy + 236.0f, cw - 56.0f, 54.0f, 12.0f);
    Gdiplus::SolidBrush boxBg(Gdiplus::Color(195, 8, 20, 40));
    g.FillPath(&boxBg, &box);

    std::string compStr;
    if (m_lastWasNewRecord && m_hadPrevBest) {
        compStr = "Smashed the previous best by -" + ScoreManager::formatTime(m_prevBestTime - m_lastFinishTime) + "!";
    } else if (m_lastWasNewRecord) {
        compStr = "You set the very first Top Score for this trip!";
    } else {
        compStr = "Trip Top Score: " + ScoreManager::formatTime(rec.bestTime) + " (" + rec.bestCharName + ")";
    }
    g.DrawString(toW(compStr).c_str(), -1, &subFont, Gdiplus::PointF(w * 0.5f, cy + 245.0f), &center, &white);

    std::string targetStr = "Gold Target: " + ScoreManager::formatTime(trip.goldTime) +
                            "   •   Silver: " + ScoreManager::formatTime(trip.silverTime);
    g.DrawString(toW(targetStr).c_str(), -1, &subFont, Gdiplus::PointF(w * 0.5f, cy + 266.0f), &center, &gold);

    // Action Buttons
    UiButton nextTrip{ "next_trip", { cx + 28.0f, cy + 308.0f, (cw - 68.0f) * 0.5f, 46.0f }, "Next Trip (Enter)", true, false };
    UiButton runAgain{ "restart_trip", { cx + 40.0f + (cw - 68.0f) * 0.5f, cy + 308.0f, (cw - 68.0f) * 0.5f, 46.0f }, "Run Again (R)", false, false };
    UiButton allTrips{ "goto_trips", { cx + 28.0f, cy + 364.0f, (cw - 68.0f) * 0.5f, 38.0f }, "Trip Board", false, true };
    UiButton switchChar{ "goto_chars", { cx + 40.0f + (cw - 68.0f) * 0.5f, cy + 364.0f, (cw - 68.0f) * 0.5f, 38.0f }, "Switch Runner", false, true };

    for (const auto& b : { nextTrip, runAgain, allTrips, switchChar }) {
        m_buttons.push_back(b);
        drawButton(g, b, b.rect.contains(m_mousePos.x, m_mousePos.y));
    }
}

void CampusDashGame::drawButton(Gdiplus::Graphics& g, const UiButton& btn, bool hovered) {
    Gdiplus::GraphicsPath p;
    MapRenderer::addRoundedRect(p, btn.rect.x, btn.rect.y, btn.rect.w, btn.rect.h, 11.0f);

    Gdiplus::Color fill, rim, txt;
    if (btn.primary) {
        fill = hovered ? Gdiplus::Color(255, 253, 224, 71) : Gdiplus::Color(255, 250, 204, 21);
        rim = Gdiplus::Color(255, 255, 255, 255);
        txt = Gdiplus::Color(255, 15, 23, 42);
    } else if (btn.subtle) {
        fill = hovered ? Gdiplus::Color(235, 30, 58, 98) : Gdiplus::Color(210, 18, 38, 70);
        rim = hovered ? Gdiplus::Color(220, 125, 211, 252) : Gdiplus::Color(135, 86, 128, 174);
        txt = Gdiplus::Color(255, 236, 246, 255);
    } else {
        fill = hovered ? Gdiplus::Color(255, 14, 154, 224) : Gdiplus::Color(255, 2, 122, 192);
        rim = Gdiplus::Color(220, 186, 230, 253);
        txt = Gdiplus::Color(255, 255, 255, 255);
    }

    Gdiplus::SolidBrush fb(fill);
    Gdiplus::Pen rp(rim, hovered ? 2.2f : 1.5f);
    g.FillPath(&fb, &p);
    g.DrawPath(&rp, &p);

    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::Font font(&ff, btn.rect.h >= 46.0f ? 15.5f : 13.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::SolidBrush tb(txt);
    Gdiplus::StringFormat sf;
    sf.SetAlignment(Gdiplus::StringAlignmentCenter);
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    g.DrawString(toW(btn.label).c_str(), -1, &font,
                 Gdiplus::PointF(btn.rect.center().x, btn.rect.center().y), &sf, &tb);
}

void CampusDashGame::drawMedalBadge(Gdiplus::Graphics& g, MedalRank rank, float cx, float cy, float r) {
    Gdiplus::Color fill, rim, txt;
    std::wstring ch = L"-";
    if (rank == MedalRank::Gold) {
        fill = Gdiplus::Color(255, 250, 204, 21);
        rim = Gdiplus::Color(255, 254, 240, 138);
        txt = Gdiplus::Color(255, 113, 63, 18);
        ch = L"G";
    } else if (rank == MedalRank::Silver) {
        fill = Gdiplus::Color(255, 203, 213, 225);
        rim = Gdiplus::Color(255, 248, 250, 252);
        txt = Gdiplus::Color(255, 51, 65, 85);
        ch = L"S";
    } else if (rank == MedalRank::Bronze) {
        fill = Gdiplus::Color(255, 217, 119, 6);
        rim = Gdiplus::Color(255, 253, 186, 116);
        txt = Gdiplus::Color(255, 67, 20, 7);
        ch = L"B";
    } else {
        fill = Gdiplus::Color(150, 30, 48, 76);
        rim = Gdiplus::Color(140, 94, 122, 158);
        txt = Gdiplus::Color(180, 148, 163, 184);
        ch = L"-";
    }

    Gdiplus::SolidBrush fb(fill);
    Gdiplus::Pen rp(rim, 2.5f);
    g.FillEllipse(&fb, cx - r, cy - r, r * 2.0f, r * 2.0f);
    g.DrawEllipse(&rp, cx - r, cy - r, r * 2.0f, r * 2.0f);

    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::Font f(&ff, r * 1.05f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::SolidBrush tb(txt);
    Gdiplus::StringFormat sf;
    sf.SetAlignment(Gdiplus::StringAlignmentCenter);
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    g.DrawString(ch.c_str(), -1, &f, Gdiplus::PointF(cx, cy), &sf, &tb);
}

void CampusDashGame::drawStatBar(Gdiplus::Graphics& g, float x, float y, float w, float h,
                                 const std::string& label, float ratio, ColorARGB fillCol) {
    ratio = std::clamp(ratio, 0.15f, 1.0f);
    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::Font f(&ff, 11.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::SolidBrush lbl(Gdiplus::Color(225, 198, 218, 240));
    g.DrawString(toW(label).c_str(), -1, &f, Gdiplus::PointF(x, y), &lbl);

    float by = y + 15.0f;
    Gdiplus::GraphicsPath track;
    MapRenderer::addRoundedRect(track, x, by, w, h, h * 0.5f);
    Gdiplus::SolidBrush tb(Gdiplus::Color(170, 28, 46, 74));
    g.FillPath(&tb, &track);

    Gdiplus::GraphicsPath fill;
    MapRenderer::addRoundedRect(fill, x, by, std::max(h, w * ratio), h, h * 0.5f);
    Gdiplus::SolidBrush fb(toGdi(fillCol));
    g.FillPath(&fb, &fill);
}

void CampusDashGame::handleButtonClick(const std::string& id) {
    m_audio.playClick();
    if (id == "goto_title") {
        m_state = GameState::Title;
    } else if (id == "goto_chars") {
        m_state = GameState::CharacterSelect;
    } else if (id == "goto_trips") {
        m_state = GameState::TripSelect;
    } else if (id == "start_trip" || id == "restart_trip") {
        startTrip(m_selectedTrip);
    } else if (id == "next_trip") {
        startTrip((m_selectedTrip + 1) % static_cast<int>(m_trips.size()));
    } else if (id == "pause_game") {
        if (m_state == GameState::Playing || m_state == GameState::Countdown) {
            m_state = GameState::Paused;
        }
    } else if (id == "resume_game") {
        m_state = GameState::Playing;
    } else if (id == "toggle_mute") {
        m_audio.toggleMute();
    }
}

void CampusDashGame::onMouseMove(int x, int y) {
    m_mousePos = { static_cast<float>(x), static_cast<float>(y) };
}

void CampusDashGame::onMouseDown(int x, int y) {
    m_mousePos = { static_cast<float>(x), static_cast<float>(y) };

    for (const auto& b : m_buttons) {
        if (b.rect.contains(m_mousePos.x, m_mousePos.y)) {
            handleButtonClick(b.id);
            return;
        }
    }

    if (m_state == GameState::CharacterSelect) {
        for (int i = 0; i < static_cast<int>(m_charCardRects.size()); ++i) {
            if (m_charCardRects[i].contains(m_mousePos.x, m_mousePos.y)) {
                m_audio.playClick();
                if (m_selectedChar == i) {
                    m_state = GameState::TripSelect;
                } else {
                    m_selectedChar = i;
                }
                return;
            }
        }
    } else if (m_state == GameState::TripSelect) {
        for (int i = 0; i < static_cast<int>(m_tripRowRects.size()); ++i) {
            if (m_tripRowRects[i].contains(m_mousePos.x, m_mousePos.y)) {
                m_audio.playClick();
                if (m_selectedTrip == i) {
                    startTrip(i);
                } else {
                    m_selectedTrip = i;
                }
                return;
            }
        }
    }
}

void CampusDashGame::onKeyDown(WPARAM vk) {
    if (vk == 'M') {
        m_audio.toggleMute();
        return;
    }

    if (vk == 'W' || vk == VK_UP) m_keyUp = true;
    if (vk == 'S' || vk == VK_DOWN) m_keyDown = true;
    if (vk == 'A' || vk == VK_LEFT) m_keyLeft = true;
    if (vk == 'D' || vk == VK_RIGHT) m_keyRight = true;
    if (vk == VK_SHIFT || vk == VK_SPACE) m_keySprint = true;

    if (m_state == GameState::Title) {
        if (vk == VK_RETURN || vk == VK_SPACE) {
            m_audio.playClick();
            m_state = GameState::CharacterSelect;
        }
    } else if (m_state == GameState::CharacterSelect) {
        if (vk == VK_LEFT || vk == 'A') {
            m_selectedChar = (m_selectedChar + static_cast<int>(m_characters.size()) - 1) % static_cast<int>(m_characters.size());
            m_audio.playClick();
        } else if (vk == VK_RIGHT || vk == 'D') {
            m_selectedChar = (m_selectedChar + 1) % static_cast<int>(m_characters.size());
            m_audio.playClick();
        } else if (vk == VK_RETURN) {
            m_audio.playClick();
            m_state = GameState::TripSelect;
        } else if (vk == VK_ESCAPE) {
            m_audio.playClick();
            m_state = GameState::Title;
        }
    } else if (m_state == GameState::TripSelect) {
        if (vk == VK_UP || vk == 'W') {
            m_selectedTrip = (m_selectedTrip + static_cast<int>(m_trips.size()) - 1) % static_cast<int>(m_trips.size());
            m_audio.playClick();
        } else if (vk == VK_DOWN || vk == 'S') {
            m_selectedTrip = (m_selectedTrip + 1) % static_cast<int>(m_trips.size());
            m_audio.playClick();
        } else if (vk == VK_RETURN) {
            m_audio.playClick();
            startTrip(m_selectedTrip);
        } else if (vk == VK_ESCAPE) {
            m_audio.playClick();
            m_state = GameState::CharacterSelect;
        }
    } else if (m_state == GameState::Playing || m_state == GameState::Countdown) {
        if (vk == 'R') {
            startTrip(m_selectedTrip);
        } else if (vk == VK_ESCAPE) {
            m_state = GameState::Paused;
        }
    } else if (m_state == GameState::Paused) {
        if (vk == VK_ESCAPE) {
            m_state = GameState::Playing;
        } else if (vk == 'R') {
            startTrip(m_selectedTrip);
        }
    } else if (m_state == GameState::Finished) {
        if (vk == 'R') {
            startTrip(m_selectedTrip);
        } else if (vk == VK_RETURN) {
            startTrip((m_selectedTrip + 1) % static_cast<int>(m_trips.size()));
        } else if (vk == VK_ESCAPE) {
            m_state = GameState::TripSelect;
        }
    }
}

void CampusDashGame::onKeyUp(WPARAM vk) {
    if (vk == 'W' || vk == VK_UP) m_keyUp = false;
    if (vk == 'S' || vk == VK_DOWN) m_keyDown = false;
    if (vk == 'A' || vk == VK_LEFT) m_keyLeft = false;
    if (vk == 'D' || vk == VK_RIGHT) m_keyRight = false;
    if (vk == VK_SHIFT || vk == VK_SPACE) m_keySprint = false;
}

} // namespace kendall
