#include "MapRenderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace kendall {

namespace {

constexpr float PI = 3.14159265358979323846f;

Gdiplus::Color toGdi(ColorARGB c) {
    return Gdiplus::Color(c.a, c.r, c.g, c.b);
}

Gdiplus::Color darken(ColorARGB c, float factor) {
    return Gdiplus::Color(
        c.a,
        static_cast<BYTE>(std::clamp(c.r * factor, 0.0f, 255.0f)),
        static_cast<BYTE>(std::clamp(c.g * factor, 0.0f, 255.0f)),
        static_cast<BYTE>(std::clamp(c.b * factor, 0.0f, 255.0f)));
}

Gdiplus::Color lighten(ColorARGB c, float amt) {
    return Gdiplus::Color(
        c.a,
        static_cast<BYTE>(std::clamp(c.r + (255.0f - c.r) * amt, 0.0f, 255.0f)),
        static_cast<BYTE>(std::clamp(c.g + (255.0f - c.g) * amt, 0.0f, 255.0f)),
        static_cast<BYTE>(std::clamp(c.b + (255.0f - c.b) * amt, 0.0f, 255.0f)));
}

} // namespace

MapRenderer::MapRenderer() = default;

MapRenderer::~MapRenderer() {
    if (m_mapDC) {
        if (m_mapOldBmp) {
            SelectObject(m_mapDC, m_mapOldBmp);
        }
        DeleteDC(m_mapDC);
        m_mapDC = nullptr;
    }
    if (m_mapBmp) {
        DeleteObject(m_mapBmp);
        m_mapBmp = nullptr;
    }
}

std::wstring MapRenderer::toWide(const std::string& s) {
    if (s.empty()) return L"";
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (needed <= 1) return L"";
    std::wstring out(needed - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &out[0], needed);
    return out;
}

void MapRenderer::addRoundedRect(Gdiplus::GraphicsPath& path,
                                 float x, float y, float w, float h, float r) {
    float d = std::min(r * 2.0f, std::min(w, h));
    if (d <= 0.5f) {
        path.AddRectangle(Gdiplus::RectF(x, y, w, h));
        return;
    }
    path.AddArc(x, y, d, d, 180.0f, 90.0f);
    path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
    path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
    path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void MapRenderer::initialize(const CampusMap& map) {
    if (m_initialized) return;

    HDC screenDC = GetDC(nullptr);
    m_mapDC = CreateCompatibleDC(screenDC);

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = WORLD_W;
    bmi.bmiHeader.biHeight = -WORLD_H; // top-down DIB
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    m_mapBits = nullptr;
    m_mapBmp = CreateDIBSection(m_mapDC, &bmi, DIB_RGB_COLORS, &m_mapBits, nullptr, 0);
    m_mapOldBmp = static_cast<HBITMAP>(SelectObject(m_mapDC, m_mapBmp));
    ReleaseDC(nullptr, screenDC);

    bakeBaseMap(map);
    GdiFlush();
    bakeMinimap(map);
    m_initialized = true;
}

void MapRenderer::bakeBaseMap(const CampusMap& map) {
    Gdiplus::Graphics g(m_mapDC);
    g.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);

    // 1. Lush sunny South Florida campus lawn gradient
    Gdiplus::LinearGradientBrush bgBrush(
        Gdiplus::PointF(0, 0),
        Gdiplus::PointF(static_cast<float>(WORLD_W), static_cast<float>(WORLD_H)),
        Gdiplus::Color(255, 198, 228, 190),
        Gdiplus::Color(255, 182, 218, 174));
    g.FillRectangle(&bgBrush, 0, 0, WORLD_W, WORLD_H);

    // Subtle manicured lawn stripes & sun-dappled turf patches
    Gdiplus::SolidBrush stripeBrush(Gdiplus::Color(16, 120, 176, 105));
    for (int y = 0; y < WORLD_H; y += 64) {
        g.FillRectangle(&stripeBrush, 0, y, WORLD_W, 32);
    }

    // Soft darker green nature preserve ground around Environmental Center (NW)
    {
        Gdiplus::SolidBrush preserveBrush(Gdiplus::Color(55, 84, 154, 92));
        Gdiplus::GraphicsPath p;
        addRoundedRect(p, 55.0f, 115.0f, 365.0f, 650.0f, 75.0f);
        g.FillPath(&preserveBrush, &p);
    }

    // 2. Athletic Fields (Baseball, Soccer, Stadium, Softball, Racquet Sports)
    for (const auto& f : map.fields()) {
        drawAthleticField(g, f);
    }

    // 3. Parking Lots
    for (const auto& lot : map.parkingLots()) {
        drawParkingLot(g, lot);
    }

    // 4. Pedestrian Sidewalks & Plazas
    {
        Gdiplus::SolidBrush walkBorder(Gdiplus::Color(255, 196, 192, 176));
        Gdiplus::SolidBrush walkFill(Gdiplus::Color(255, 232, 228, 214));
        for (const auto& s : map.sidewalks()) {
            Gdiplus::GraphicsPath p;
            addRoundedRect(p, s.x - 2.0f, s.y - 2.0f, s.w + 4.0f, s.h + 4.0f, 6.0f);
            g.FillPath(&walkBorder, &p);
            Gdiplus::GraphicsPath p2;
            addRoundedRect(p2, s.x, s.y, s.w, s.h, 5.0f);
            g.FillPath(&walkFill, &p2);
        }

        // Plazas (Fred Shaw Plaza, Starbucks Courtyard, Pool Deck)
        for (const auto& pl : map.plazas()) {
            Gdiplus::GraphicsPath p;
            addRoundedRect(p, pl.bounds.x, pl.bounds.y, pl.bounds.w, pl.bounds.h, 16.0f);
            Gdiplus::SolidBrush plazaFill(Gdiplus::Color(255, 236, 228, 206));
            g.FillPath(&plazaFill, &p);

            // Warm stone tile grid inside plazas
            g.SetClip(&p);
            Gdiplus::Pen tilePen(Gdiplus::Color(48, 164, 150, 122), 1.0f);
            for (float tx = pl.bounds.x; tx <= pl.bounds.right(); tx += 22.0f) {
                g.DrawLine(&tilePen, tx, pl.bounds.y, tx, pl.bounds.bottom());
            }
            for (float ty = pl.bounds.y; ty <= pl.bounds.bottom(); ty += 22.0f) {
                g.DrawLine(&tilePen, pl.bounds.x, ty, pl.bounds.right(), ty);
            }
            g.ResetClip();

            Gdiplus::Pen borderPen(Gdiplus::Color(255, 188, 178, 152), 2.5f);
            g.DrawPath(&borderPen, &p);

            if (pl.hasMedallion) {
                // Iconic Fred Shaw Plaza MDC compass medallion!
                Vec2 c = pl.bounds.center();
                Gdiplus::SolidBrush outerRing(Gdiplus::Color(255, 22, 82, 148));
                Gdiplus::SolidBrush innerRing(Gdiplus::Color(255, 240, 232, 212));
                Gdiplus::SolidBrush goldStar(Gdiplus::Color(255, 230, 180, 56));
                g.FillEllipse(&outerRing, c.x - 42.0f, c.y - 42.0f, 84.0f, 84.0f);
                g.FillEllipse(&innerRing, c.x - 32.0f, c.y - 32.0f, 64.0f, 64.0f);

                // Compass 8-point star
                Gdiplus::PointF star[8];
                for (int i = 0; i < 8; ++i) {
                    float a = i * (PI / 4.0f) - PI * 0.5f;
                    float rad = (i % 2 == 0) ? 26.0f : 11.0f;
                    star[i] = { c.x + std::cos(a) * rad, c.y + std::sin(a) * rad };
                }
                g.FillPolygon(&goldStar, star, 8);
                Gdiplus::SolidBrush centerDot(Gdiplus::Color(255, 18, 72, 136));
                g.FillEllipse(&centerDot, c.x - 7.0f, c.y - 7.0f, 14.0f, 14.0f);

                // Label
                Gdiplus::FontFamily ff(L"Segoe UI");
                Gdiplus::Font font(&ff, 11.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
                Gdiplus::SolidBrush txt(Gdiplus::Color(220, 52, 68, 92));
                Gdiplus::StringFormat sf;
                sf.SetAlignment(Gdiplus::StringAlignmentCenter);
                g.DrawString(L"FRED SHAW PLAZA", -1, &font,
                             Gdiplus::PointF(c.x, c.y + 52.0f), &sf, &txt);
            }
        }
    }

    // 5. Roads (three-pass rendering: curb shadow -> asphalt -> dashed centerlines)
    {
        for (const auto& seg : map.roads()) {
            Gdiplus::Pen curbPen(Gdiplus::Color(255, 170, 174, 178), seg.width + 8.0f);
            curbPen.SetStartCap(Gdiplus::LineCapRound);
            curbPen.SetEndCap(Gdiplus::LineCapRound);
            g.DrawLine(&curbPen, seg.a.x, seg.a.y, seg.b.x, seg.b.y);
        }
        for (const auto& seg : map.roads()) {
            Gdiplus::Pen roadPen(Gdiplus::Color(255, 92, 100, 110), seg.width);
            roadPen.SetStartCap(Gdiplus::LineCapRound);
            roadPen.SetEndCap(Gdiplus::LineCapRound);
            g.DrawLine(&roadPen, seg.a.x, seg.a.y, seg.b.x, seg.b.y);
        }
        // Subtle roundabout at Bldg 9 / R drop-off
        {
            Gdiplus::SolidBrush asphalt(Gdiplus::Color(255, 92, 100, 110));
            Gdiplus::SolidBrush island(Gdiplus::Color(255, 152, 206, 138));
            Gdiplus::Pen islandCurb(Gdiplus::Color(255, 204, 208, 212), 3.0f);
            g.FillEllipse(&asphalt, 1744.0f, 1044.0f, 76.0f, 76.0f);
            g.FillEllipse(&island, 1764.0f, 1064.0f, 36.0f, 36.0f);
            g.DrawEllipse(&islandCurb, 1764.0f, 1064.0f, 36.0f, 36.0f);
        }
        for (const auto& seg : map.roads()) {
            if (!seg.hasCenterLine) continue;
            Gdiplus::Pen dashPen(Gdiplus::Color(195, 242, 206, 92), 2.2f);
            dashPen.SetDashStyle(Gdiplus::DashStyleDash);
            g.DrawLine(&dashPen, seg.a.x, seg.a.y, seg.b.x, seg.b.y);
        }

        // Crosswalks at key student crossings!
        auto drawCrosswalk = [&](float cx, float cy, bool horizontal, float length) {
            Gdiplus::SolidBrush white(Gdiplus::Color(200, 245, 248, 250));
            int stripes = 5;
            for (int i = 0; i < stripes; ++i) {
                float off = (i - (stripes - 1) * 0.5f) * 7.0f;
                if (horizontal) {
                    g.FillRectangle(&white, cx - length * 0.5f, cy + off - 2.0f, length, 4.0f);
                } else {
                    g.FillRectangle(&white, cx + off - 2.0f, cy - length * 0.5f, 4.0f, length);
                }
            }
        };
        drawCrosswalk(820.0f, 795.0f, false, 34.0f);   // Bamboo Dr at Garage L
        drawCrosswalk(1520.0f, 1615.0f, true, 40.0f);  // Main Entrance
        drawCrosswalk(1768.0f, 1280.0f, false, 30.0f); // East of Bldg 2

        // Road name labels painted softly onto roads
        Gdiplus::FontFamily ff(L"Segoe UI");
        Gdiplus::Font roadFont(&ff, 11.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush labelBg(Gdiplus::Color(150, 32, 40, 52));
        Gdiplus::SolidBrush labelFg(Gdiplus::Color(235, 246, 250, 255));
        Gdiplus::StringFormat sf;
        sf.SetAlignment(Gdiplus::StringAlignmentCenter);
        sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);

        for (const auto& rl : map.roadLabels()) {
            auto state = g.Save();
            g.TranslateTransform(rl.pos.x, rl.pos.y);
            if (std::fabs(rl.angleDeg) > 0.1f) g.RotateTransform(rl.angleDeg);
            std::wstring wtxt = toWide(rl.text);
            float pillW = static_cast<float>(rl.text.size()) * 7.2f + 16.0f;
            Gdiplus::GraphicsPath pill;
            addRoundedRect(pill, -pillW * 0.5f, -9.5f, pillW, 19.0f, 8.0f);
            g.FillPath(&labelBg, &pill);
            g.DrawString(wtxt.c_str(), -1, &roadFont, Gdiplus::PointF(0.0f, 0.0f), &sf, &labelFg);
            g.Restore(state);
        }
    }

    // 6. Water Bodies (Lakes, Ponds & Aquatic Center Pool)
    for (const auto& wb : map.waterBodies()) {
        drawWaterStatic(g, wb);
    }

    // 7. All MDC Kendall Buildings (2.5D architectural style!)
    for (const auto& b : map.buildings()) {
        drawBuildingStatic(g, b);
    }

    // 8. Decorative Compass Rose in the North-West sky/lawn corner (just like the official map!)
    {
        float cx = 1205.0f, cy = 88.0f;
        Gdiplus::SolidBrush ringBg(Gdiplus::Color(210, 255, 255, 255));
        Gdiplus::Pen ringPen(Gdiplus::Color(255, 28, 86, 152), 2.5f);
        g.FillEllipse(&ringBg, cx - 34.0f, cy - 34.0f, 68.0f, 68.0f);
        g.DrawEllipse(&ringPen, cx - 34.0f, cy - 34.0f, 68.0f, 68.0f);

        Gdiplus::SolidBrush northRed(Gdiplus::Color(255, 214, 58, 58));
        Gdiplus::SolidBrush southBlue(Gdiplus::Color(255, 28, 86, 152));
        Gdiplus::PointF nTri[3] = { { cx, cy - 26.0f }, { cx - 7.0f, cy }, { cx + 7.0f, cy } };
        Gdiplus::PointF sTri[3] = { { cx, cy + 26.0f }, { cx - 7.0f, cy }, { cx + 7.0f, cy } };
        g.FillPolygon(&northRed, nTri, 3);
        g.FillPolygon(&southBlue, sTri, 3);

        Gdiplus::FontFamily ff(L"Segoe UI");
        Gdiplus::Font f(&ff, 11.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush txt(Gdiplus::Color(255, 24, 52, 92));
        Gdiplus::StringFormat sf;
        sf.SetAlignment(Gdiplus::StringAlignmentCenter);
        g.DrawString(L"N", -1, &f, Gdiplus::PointF(cx, cy - 49.0f), &sf, &txt);
    }
}

void MapRenderer::drawAthleticField(Gdiplus::Graphics& g, const AthleticField& field) {
    const RectF& r = field.bounds;
    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::Font lblFont(&ff, 12.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::StringFormat sf;
    sf.SetAlignment(Gdiplus::StringAlignmentCenter);
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);

    if (field.kind == AthleticField::Kind::Baseball || field.kind == AthleticField::Kind::Softball) {
        bool isBaseball = (field.kind == AthleticField::Kind::Baseball);
        // Outfield lush green sector
        Gdiplus::GraphicsPath turfPath;
        addRoundedRect(turfPath, r.x, r.y, r.w, r.h, 28.0f);
        Gdiplus::SolidBrush outfield(Gdiplus::Color(255, 86, 156, 86));
        g.FillPath(&outfield, &turfPath);
        Gdiplus::Pen fencePen(Gdiplus::Color(255, 58, 110, 62), 3.0f);
        g.DrawPath(&fencePen, &turfPath);

        // Clay infield diamond
        Vec2 home = isBaseball
            ? Vec2{ r.x + 56.0f, r.bottom() - 52.0f }
            : Vec2{ r.x + 50.0f, r.y + 46.0f };
        float dirY = isBaseball ? -1.0f : 1.0f;
        float size = isBaseball ? 96.0f : 72.0f;

        Gdiplus::SolidBrush clay(Gdiplus::Color(255, 206, 134, 78));
        Gdiplus::SolidBrush innerGrass(Gdiplus::Color(255, 102, 174, 96));
        Gdiplus::PointF clayPoly[4] = {
            { home.x - 16.0f, home.y - dirY * 14.0f },
            { home.x + size + 16.0f, home.y - dirY * 14.0f },
            { home.x + size + 16.0f, home.y + dirY * (size + 16.0f) },
            { home.x - 16.0f, home.y + dirY * (size + 16.0f) }
        };
        g.FillPolygon(&clay, clayPoly, 4);

        Gdiplus::PointF grassDia[4] = {
            { home.x + size * 0.5f, home.y + dirY * 12.0f },
            { home.x + size - 12.0f, home.y + dirY * size * 0.5f },
            { home.x + size * 0.5f, home.y + dirY * (size - 12.0f) },
            { home.x + 12.0f, home.y + dirY * size * 0.5f }
        };
        g.FillPolygon(&innerGrass, grassDia, 4);

        // Foul lines & white bases
        Gdiplus::Pen chalk(Gdiplus::Color(225, 255, 255, 255), 2.2f);
        g.DrawLine(&chalk, home.x, home.y, r.right() - 14.0f, home.y);
        g.DrawLine(&chalk, home.x, home.y, home.x, isBaseball ? r.y + 14.0f : r.bottom() - 14.0f);

        Gdiplus::SolidBrush baseBrush(Gdiplus::Color(255, 255, 255, 255));
        g.FillRectangle(&baseBrush, home.x - 5.0f, home.y - 5.0f, 10.0f, 10.0f);
        g.FillRectangle(&baseBrush, home.x + size - 5.0f, home.y - 5.0f, 10.0f, 10.0f);
        g.FillRectangle(&baseBrush, home.x - 5.0f, home.y + dirY * size - 5.0f, 10.0f, 10.0f);
        g.FillRectangle(&baseBrush, home.x + size - 5.0f, home.y + dirY * size - 5.0f, 10.0f, 10.0f);

        // Pitcher's mound
        g.FillEllipse(&clay, home.x + size * 0.48f - 8.0f, home.y + dirY * size * 0.48f - 8.0f, 16.0f, 16.0f);

        Gdiplus::SolidBrush txtShadow(Gdiplus::Color(150, 20, 44, 24));
        Gdiplus::SolidBrush txtWhite(Gdiplus::Color(240, 248, 255, 246));
        Vec2 lp = { r.center().x + 28.0f, isBaseball ? r.y + 62.0f : r.bottom() - 42.0f };
        std::wstring wt = toWide(field.label);
        g.DrawString(wt.c_str(), -1, &lblFont, Gdiplus::PointF(lp.x + 1, lp.y + 1), &sf, &txtShadow);
        g.DrawString(wt.c_str(), -1, &lblFont, Gdiplus::PointF(lp.x, lp.y), &sf, &txtWhite);
    } else if (field.kind == AthleticField::Kind::SoccerGrid || field.kind == AthleticField::Kind::SoccerStadium) {
        bool isStadium = (field.kind == AthleticField::Kind::SoccerStadium);
        Gdiplus::SolidBrush turfA(isStadium ? Gdiplus::Color(255, 92, 174, 96) : Gdiplus::Color(255, 134, 198, 132));
        Gdiplus::SolidBrush turfB(isStadium ? Gdiplus::Color(255, 82, 162, 86) : Gdiplus::Color(255, 124, 188, 122));

        g.FillRectangle(&turfA, r.x, r.y, r.w, r.h);
        for (float y = r.y; y < r.bottom(); y += 36.0f) {
            float sh = std::min(18.0f, r.bottom() - y);
            g.FillRectangle(&turfB, r.x, y, r.w, sh);
        }

        Gdiplus::Pen linePen(Gdiplus::Color(215, 255, 255, 255), isStadium ? 2.4f : 1.6f);

        if (isStadium) {
            // Bleachers on east/west flanks
            Gdiplus::SolidBrush bleacher(Gdiplus::Color(255, 172, 182, 192));
            Gdiplus::Pen bleacherLine(Gdiplus::Color(255, 118, 128, 138), 1.2f);
            g.FillRectangle(&bleacher, r.x - 16.0f, r.y + 65.0f, 14.0f, r.h - 130.0f);
            g.DrawRectangle(&bleacherLine, r.x - 16.0f, r.y + 65.0f, 14.0f, r.h - 130.0f);
            g.FillRectangle(&bleacher, r.right() + 2.0f, r.y + 65.0f, 14.0f, r.h - 130.0f);
            g.DrawRectangle(&bleacherLine, r.right() + 2.0f, r.y + 65.0f, 14.0f, r.h - 130.0f);

            // Pitch border, halfway line, center circle, penalty boxes
            g.DrawRectangle(&linePen, r.x + 14.0f, r.y + 18.0f, r.w - 28.0f, r.h - 36.0f);
            g.DrawLine(&linePen, r.x + 14.0f, r.center().y, r.right() - 14.0f, r.center().y);
            g.DrawEllipse(&linePen, r.center().x - 34.0f, r.center().y - 34.0f, 68.0f, 68.0f);
            g.DrawRectangle(&linePen, r.center().x - 56.0f, r.y + 18.0f, 112.0f, 48.0f);
            g.DrawRectangle(&linePen, r.center().x - 56.0f, r.bottom() - 66.0f, 112.0f, 48.0f);
        } else {
            // 2x2 grid of 4 practice soccer fields
            float pw = r.w * 0.5f;
            float ph = r.h * 0.5f;
            for (int row = 0; row < 2; ++row) {
                for (int col = 0; col < 2; ++col) {
                    float fx = r.x + col * pw + 10.0f;
                    float fy = r.y + row * ph + 10.0f;
                    float fw = pw - 20.0f;
                    float fh = ph - 20.0f;
                    g.DrawRectangle(&linePen, fx, fy, fw, fh);
                    g.DrawLine(&linePen, fx, fy + fh * 0.5f, fx + fw, fy + fh * 0.5f);
                    g.DrawEllipse(&linePen, fx + fw * 0.5f - 18.0f, fy + fh * 0.5f - 18.0f, 36.0f, 36.0f);
                }
            }
        }

        Gdiplus::SolidBrush txtShadow(Gdiplus::Color(150, 20, 46, 28));
        Gdiplus::SolidBrush txtWhite(Gdiplus::Color(242, 252, 255, 248));
        std::wstring wt = toWide(field.label);
        float ly = isStadium ? r.center().y - 52.0f : r.bottom() + 14.0f;
        g.DrawString(wt.c_str(), -1, &lblFont, Gdiplus::PointF(r.center().x + 1, ly + 1), &sf, &txtShadow);
        g.DrawString(wt.c_str(), -1, &lblFont, Gdiplus::PointF(r.center().x, ly), &sf, &txtWhite);
    } else if (field.kind == AthleticField::Kind::TennisCourtBank) {
        // Vibrant Miami Racquet Sports Complex blue/teal tennis courts!
        Gdiplus::SolidBrush apron(Gdiplus::Color(255, 58, 146, 134));
        Gdiplus::Pen border(Gdiplus::Color(255, 36, 98, 92), 2.5f);
        g.FillRectangle(&apron, r.x, r.y, r.w, r.h);
        g.DrawRectangle(&border, r.x, r.y, r.w, r.h);

        int courts = (r.w > 240.0f) ? 6 : 3;
        float cw = (r.w - 16.0f) / static_cast<float>(courts);
        Gdiplus::SolidBrush courtBlue(Gdiplus::Color(255, 44, 128, 186));
        Gdiplus::Pen courtLine(Gdiplus::Color(230, 255, 255, 255), 1.4f);
        Gdiplus::Pen netPen(Gdiplus::Color(235, 30, 42, 54), 2.0f);

        for (int i = 0; i < courts; ++i) {
            float cx = r.x + 8.0f + i * cw + 4.0f;
            float cy = r.y + 8.0f;
            float w = cw - 8.0f;
            float h = r.h - 16.0f;
            g.FillRectangle(&courtBlue, cx, cy, w, h);
            g.DrawRectangle(&courtLine, cx, cy, w, h);
            g.DrawLine(&courtLine, cx + 5.0f, cy, cx + 5.0f, cy + h);
            g.DrawLine(&courtLine, cx + w - 5.0f, cy, cx + w - 5.0f, cy + h);
            g.DrawLine(&netPen, cx - 2.0f, cy + h * 0.5f, cx + w + 2.0f, cy + h * 0.5f);
        }

        if (!field.label.empty()) {
            Gdiplus::SolidBrush badge(Gdiplus::Color(235, 18, 86, 152));
            Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
            g.FillEllipse(&badge, r.center().x - 18.0f, r.center().y - 18.0f, 36.0f, 36.0f);
            g.DrawString(L"RS", -1, &lblFont, Gdiplus::PointF(r.center().x, r.center().y), &sf, &white);
        }
    }
}

void MapRenderer::drawParkingLot(Gdiplus::Graphics& g, const ParkingLot& lot) {
    const RectF& r = lot.bounds;
    Gdiplus::GraphicsPath p;
    addRoundedRect(p, r.x, r.y, r.w, r.h, 10.0f);

    Gdiplus::SolidBrush asphalt(Gdiplus::Color(255, 168, 174, 182));
    Gdiplus::Pen curb(Gdiplus::Color(255, 134, 140, 148), 2.2f);
    g.FillPath(&asphalt, &p);
    g.DrawPath(&curb, &p);

    // Crisp painted parking stall lines
    Gdiplus::Pen stallPen(Gdiplus::Color(115, 245, 248, 252), 1.3f);
    if (!lot.verticalStalls) {
        for (float sy = r.y + 28.0f; sy < r.bottom() - 20.0f; sy += 44.0f) {
            g.DrawLine(&stallPen, r.x + 14.0f, sy, r.right() - 14.0f, sy);
            for (float sx = r.x + 18.0f; sx < r.right() - 14.0f; sx += 18.0f) {
                g.DrawLine(&stallPen, sx, sy - 12.0f, sx, sy + 12.0f);
            }
        }
    } else {
        for (float sx = r.x + 28.0f; sx < r.right() - 20.0f; sx += 44.0f) {
            g.DrawLine(&stallPen, sx, r.y + 14.0f, sx, r.bottom() - 14.0f);
            for (float sy = r.y + 18.0f; sy < r.bottom() - 14.0f; sy += 18.0f) {
                g.DrawLine(&stallPen, sx - 12.0f, sy, sx + 12.0f, sy);
            }
        }
    }

    // Authentic MDC Parking 'P' + Lot circle badge!
    Vec2 c = r.center();
    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::Font pFont(&ff, 15.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font lotFont(&ff, 10.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::StringFormat sf;
    sf.SetAlignment(Gdiplus::StringAlignmentCenter);
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);

    Gdiplus::SolidBrush pBg(lot.isEmployee ? Gdiplus::Color(235, 255, 255, 255)
                                           : Gdiplus::Color(235, 0, 146, 214));
    Gdiplus::Pen pBorder(lot.isEmployee ? Gdiplus::Color(255, 58, 52, 48)
                                        : Gdiplus::Color(255, 255, 255, 255), 2.0f);
    Gdiplus::SolidBrush pFg(lot.isEmployee ? Gdiplus::Color(255, 52, 46, 42)
                                           : Gdiplus::Color(255, 255, 255, 255));

    Gdiplus::GraphicsPath badge;
    addRoundedRect(badge, c.x - 13.0f, c.y - 24.0f, 26.0f, 26.0f, 5.0f);
    g.FillPath(&pBg, &badge);
    g.DrawPath(&pBorder, &badge);
    g.DrawString(L"P", -1, &pFont, Gdiplus::PointF(c.x, c.y - 11.0f), &sf, &pFg);

    // Lot number pill below P
    Gdiplus::SolidBrush lotBg(Gdiplus::Color(210, 62, 68, 76));
    Gdiplus::SolidBrush lotFg(Gdiplus::Color(255, 250, 252, 255));
    Gdiplus::GraphicsPath lotPill;
    addRoundedRect(lotPill, c.x - 24.0f, c.y + 6.0f, 48.0f, 18.0f, 8.0f);
    g.FillPath(&lotBg, &lotPill);
    std::wstring wl = toWide(lot.label);
    g.DrawString(wl.c_str(), -1, &lotFont, Gdiplus::PointF(c.x, c.y + 15.0f), &sf, &lotFg);
}

void MapRenderer::drawWaterStatic(Gdiplus::Graphics& g, const WaterBody& wb) {
    const RectF& r = wb.bounds;
    if (wb.isPool) {
        // Aquatic Center swimming pool!
        Gdiplus::SolidBrush deck(Gdiplus::Color(255, 232, 238, 242));
        g.FillRectangle(&deck, r.x - 6.0f, r.y - 6.0f, r.w + 12.0f, r.h + 12.0f);

        Gdiplus::LinearGradientBrush waterGrad(
            Gdiplus::PointF(r.x, r.y), Gdiplus::PointF(r.x, r.bottom()),
            Gdiplus::Color(255, 58, 206, 238),
            Gdiplus::Color(255, 24, 168, 212));
        g.FillRectangle(&waterGrad, r.x, r.y, r.w, r.h);

        // Swim lane dividers
        Gdiplus::Pen lanePen(Gdiplus::Color(150, 255, 255, 255), 1.4f);
        lanePen.SetDashStyle(Gdiplus::DashStyleDash);
        for (int i = 1; i <= 4; ++i) {
            float ly = r.y + (r.h * i) / 5.0f;
            g.DrawLine(&lanePen, r.x + 4.0f, ly, r.right() - 4.0f, ly);
        }

        Gdiplus::Pen rim(Gdiplus::Color(255, 16, 114, 158), 2.5f);
        g.DrawRectangle(&rim, r.x, r.y, r.w, r.h);

        Gdiplus::FontFamily ff(L"Segoe UI");
        Gdiplus::Font f(&ff, 10.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush txt(Gdiplus::Color(225, 255, 255, 255));
        Gdiplus::StringFormat sf;
        sf.SetAlignment(Gdiplus::StringAlignmentCenter);
        sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        g.DrawString(L"POOL", -1, &f, Gdiplus::PointF(r.center().x, r.center().y), &sf, &txt);
    } else {
        // Natural Miami campus lakes & ponds with warm sandy/stone bank + deep teal water!
        Gdiplus::GraphicsPath bankPath;
        addRoundedRect(bankPath, r.x - 5.0f, r.y - 5.0f, r.w + 10.0f, r.h + 10.0f, wb.cornerRadius + 4.0f);
        Gdiplus::SolidBrush bankBrush(Gdiplus::Color(255, 162, 198, 158));
        g.FillPath(&bankBrush, &bankPath);

        Gdiplus::GraphicsPath waterPath;
        addRoundedRect(waterPath, r.x, r.y, r.w, r.h, wb.cornerRadius);
        Gdiplus::LinearGradientBrush waterGrad(
            Gdiplus::PointF(r.x, r.y), Gdiplus::PointF(r.right(), r.bottom()),
            Gdiplus::Color(255, 26, 178, 196),
            Gdiplus::Color(255, 14, 134, 164));
        g.FillPath(&waterGrad, &waterPath);

        // Inner shallow-water turquoise glow
        Gdiplus::Pen shoreGlow(Gdiplus::Color(110, 146, 236, 240), 5.0f);
        g.DrawPath(&shoreGlow, &waterPath);
        Gdiplus::Pen shoreRim(Gdiplus::Color(255, 20, 112, 136), 2.0f);
        g.DrawPath(&shoreRim, &waterPath);
    }
}

void MapRenderer::drawBuildingStatic(Gdiplus::Graphics& g, const Building& b) {
    // 1. Soft 2.5D South-East drop shadow for all parts first
    Gdiplus::SolidBrush shadowBrush(Gdiplus::Color(92, 18, 34, 48));
    for (const auto& part : b.parts) {
        Gdiplus::GraphicsPath sp;
        addRoundedRect(sp, part.rect.x + 9.0f, part.rect.y + 11.0f,
                       part.rect.w, part.rect.h, 6.0f);
        g.FillPath(&shadowBrush, &sp);
    }

    // 2. Extruded lower facade edge (gives clean 2.5D top-down architectural height!)
    Gdiplus::SolidBrush wallBrush(darken(b.roofColor, 0.58f));
    for (const auto& part : b.parts) {
        Gdiplus::GraphicsPath wp;
        addRoundedRect(wp, part.rect.x, part.rect.y + 5.0f,
                       part.rect.w, part.rect.h, 5.0f);
        g.FillPath(&wallBrush, &wp);
    }

    // 3. Main Roof Deck with sunlit gradient & architectural trim
    for (const auto& part : b.parts) {
        const RectF& r = part.rect;
        Gdiplus::GraphicsPath rp;
        addRoundedRect(rp, r.x, r.y, r.w, r.h, 5.0f);

        Gdiplus::LinearGradientBrush roofGrad(
            Gdiplus::PointF(r.x, r.y), Gdiplus::PointF(r.right(), r.bottom()),
            lighten(b.roofColor, 0.14f),
            darken(b.roofColor, 0.84f));
        g.FillPath(&roofGrad, &rp);

        // Inner recessed parapet roof panel
        if (r.w > 38.0f && r.h > 38.0f) {
            Gdiplus::GraphicsPath inner;
            addRoundedRect(inner, r.x + 8.0f, r.y + 8.0f, r.w - 16.0f, r.h - 16.0f, 3.0f);
            Gdiplus::SolidBrush innerBrush(darken(b.roofColor, 0.90f));
            Gdiplus::Pen innerRim(Gdiplus::Color(95, 255, 255, 255), 1.3f);
            g.FillPath(&innerBrush, &inner);
            g.DrawPath(&innerRim, &inner);
        }

        // Parking Garage L special top deck markings!
        if (part.isGarageRoof) {
            Gdiplus::Pen deckLine(Gdiplus::Color(110, 210, 232, 255), 1.6f);
            for (float sx = r.x + 24.0f; sx < r.right() - 24.0f; sx += 22.0f) {
                g.DrawLine(&deckLine, sx, r.y + 16.0f, sx, r.y + 42.0f);
                g.DrawLine(&deckLine, sx, r.bottom() - 42.0f, sx, r.bottom() - 16.0f);
            }
            Gdiplus::Pen rampLine(Gdiplus::Color(120, 255, 230, 120), 2.0f);
            rampLine.SetDashStyle(Gdiplus::DashStyleDash);
            g.DrawLine(&rampLine, r.x + 24.0f, r.center().y, r.right() - 24.0f, r.center().y);
        }

        // Greenhouse ribs for Landscape Technology Nursery
        if (b.isNursery) {
            Gdiplus::Pen glassPen(Gdiplus::Color(150, 210, 248, 255), 2.0f);
            for (float gx = r.x + 18.0f; gx < r.right() - 12.0f; gx += 18.0f) {
                g.DrawLine(&glassPen, gx, r.y + 8.0f, gx, r.bottom() - 8.0f);
            }
        }

        // Skylights & rooftop HVAC units for architectural charm!
        if (b.hasSkylights && r.w >= 90.0f && r.h >= 68.0f) {
            Gdiplus::SolidBrush skyGlass(Gdiplus::Color(160, 146, 218, 255));
            Gdiplus::Pen skyFrame(Gdiplus::Color(180, 230, 246, 255), 1.4f);
            float sw = std::min(34.0f, r.w * 0.18f);
            float sh = std::min(22.0f, r.h * 0.22f);
            g.FillRectangle(&skyGlass, r.x + 16.0f, r.y + 15.0f, sw, sh);
            g.DrawRectangle(&skyFrame, r.x + 16.0f, r.y + 15.0f, sw, sh);

            // Cute rooftop HVAC box in opposite corner
            Gdiplus::SolidBrush hvac(Gdiplus::Color(255, 148, 164, 182));
            Gdiplus::Pen hvacRim(Gdiplus::Color(255, 76, 92, 112), 1.2f);
            g.FillRectangle(&hvac, r.right() - 34.0f, r.bottom() - 28.0f, 18.0f, 14.0f);
            g.DrawRectangle(&hvacRim, r.right() - 34.0f, r.bottom() - 28.0f, 18.0f, 14.0f);
        }

        // Building 100 Starbucks emerald green café awning strip!
        if (b.hasStarbucksAccent) {
            Gdiplus::SolidBrush sbGreen(Gdiplus::Color(255, 18, 128, 72));
            Gdiplus::SolidBrush sbStripe(Gdiplus::Color(255, 240, 250, 244));
            g.FillRectangle(&sbGreen, r.x + 6.0f, r.y - 4.0f, r.w - 12.0f, 12.0f);
            for (float sx = r.x + 12.0f; sx < r.right() - 14.0f; sx += 14.0f) {
                g.FillRectangle(&sbStripe, sx, r.y - 4.0f, 5.0f, 12.0f);
            }
        }

        // Crisp roof outline
        Gdiplus::Pen roofOutline(darken(b.roofColor, 0.52f), 2.2f);
        g.DrawPath(&roofOutline, &rp);
    }

    // 4. Environmental Center wooden dock onto the lake!
    if (b.code == "E") {
        Gdiplus::SolidBrush wood(Gdiplus::Color(255, 168, 118, 72));
        Gdiplus::Pen plank(Gdiplus::Color(255, 112, 76, 42), 1.5f);
        g.FillRectangle(&wood, 224.0f, 372.0f, 36.0f, 32.0f);
        g.DrawRectangle(&plank, 224.0f, 372.0f, 36.0f, 32.0f);
        for (float px = 230.0f; px < 258.0f; px += 6.0f) {
            g.DrawLine(&plank, px, 372.0f, px, 404.0f);
        }
    }

    // 5. Crisp Building Code Badge & Readable Short Label!
    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::StringFormat sf;
    sf.SetAlignment(Gdiplus::StringAlignmentCenter);
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);

    bool longCode = (b.code.size() > 3);
    float badgeR = longCode ? 16.0f : 19.0f;

    if (!longCode) {
        Gdiplus::SolidBrush badgeFill(Gdiplus::Color(245, 255, 255, 255));
        Gdiplus::Pen badgeRing(toGdi(b.accentColor), 3.0f);
        g.FillEllipse(&badgeFill, b.labelPos.x - badgeR, b.labelPos.y - badgeR - 6.0f,
                      badgeR * 2.0f, badgeR * 2.0f);
        g.DrawEllipse(&badgeRing, b.labelPos.x - badgeR, b.labelPos.y - badgeR - 6.0f,
                      badgeR * 2.0f, badgeR * 2.0f);

        Gdiplus::Font codeFont(&ff, b.code.size() >= 3 ? 13.5f : 17.5f,
                               Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush codeText(Gdiplus::Color(255, 14, 58, 116));
        std::wstring wc = toWide(b.code);
        g.DrawString(wc.c_str(), -1, &codeFont,
                     Gdiplus::PointF(b.labelPos.x, b.labelPos.y - 6.0f), &sf, &codeText);
    }

    // Short readable campus nickname right under the badge
    std::string tag;
    if (b.code == "2") tag = "LEARNING COMMONS";
    else if (b.code == "3") tag = "SCIENCE & MATH";
    else if (b.code == "100") tag = "STARBUCKS";
    else if (b.code == "6") tag = "ARCHITECTURE";
    else if (b.code == "8") tag = "CAFETERIA / HONORS";
    else if (b.code == "G") tag = "GYM / ATHLETICS";
    else if (b.code == "9") tag = "ENGINEERING";
    else if (b.code == "R") tag = "ADMISSIONS";
    else if (b.code == "L") tag = "PARKING GARAGE";
    else if (b.code == "M") tag = "THE REPORTER / ART";
    else if (b.code == "N") tag = "MAKERSPACE";
    else if (b.code == "5") tag = "PUBLIC SAFETY";
    else if (b.code == "1") tag = "ADMIN";
    else if (b.code == "4") tag = "SAS";
    else if (b.code == "K") tag = "FASCELL";
    else if (b.code == "E") tag = "ENV. CENTER";
    else if (b.code == "NURSERY") tag = "LANDSCAPE NURSERY";
    else if (b.code == "MAINT") tag = "MOTOR POOL";

    if (!tag.empty()) {
        Gdiplus::Font tagFont(&ff, 9.5f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::SolidBrush tagShadow(Gdiplus::Color(180, 6, 22, 46));
        Gdiplus::SolidBrush tagWhite(Gdiplus::Color(245, 240, 248, 255));
        float ty = longCode ? b.labelPos.y : (b.labelPos.y + 22.0f);
        std::wstring wt = toWide(tag);
        g.DrawString(wt.c_str(), -1, &tagFont, Gdiplus::PointF(b.labelPos.x + 1, ty + 1), &sf, &tagShadow);
        g.DrawString(wt.c_str(), -1, &tagFont, Gdiplus::PointF(b.labelPos.x, ty), &sf, &tagWhite);
    }
}

void MapRenderer::bakeMinimap(const CampusMap& map) {
    if (!m_mapBits) return;
    const int mw = 600;
    const int mh = 480;
    m_minimapBmp = std::make_unique<Gdiplus::Bitmap>(mw, mh, PixelFormat32bppARGB);

    // Wrap top-down 32-bit DIBSection memory directly (safe while m_mapBmp is selected in m_mapDC)
    Gdiplus::Bitmap src(WORLD_W, WORLD_H, WORLD_W * 4, PixelFormat32bppRGB,
                        static_cast<BYTE*>(m_mapBits));
    Gdiplus::Graphics g(m_minimapBmp.get());
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
    g.DrawImage(&src, 0, 0, mw, mh);

    // Stamp crisp foliage clusters onto minimap so the overview matches the lush Kendall map!
    float sx = static_cast<float>(mw) / static_cast<float>(WORLD_W);
    float sy = static_cast<float>(mh) / static_cast<float>(WORLD_H);
    Gdiplus::SolidBrush greenTree(Gdiplus::Color(225, 52, 138, 66));
    Gdiplus::SolidBrush palmTree(Gdiplus::Color(225, 68, 166, 76));
    Gdiplus::SolidBrush flameTree(Gdiplus::Color(235, 232, 86, 46));
    for (const auto& t : map.trees()) {
        float tx = t.pos.x * sx;
        float ty = t.pos.y * sy;
        float tr = std::max(3.5f, t.radius * sx * 1.05f);
        auto* br = (t.kind == TreeKind::Poinciana) ? &flameTree
                 : (t.kind == TreeKind::RoyalPalm) ? &palmTree : &greenTree;
        g.FillEllipse(br, tx - tr, ty - tr, tr * 2.0f, tr * 2.0f);
    }
}

void MapRenderer::drawWorld(HDC targetDC,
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
                            float timeSec) {
    if (!m_initialized) return;

    // 1. Ultra-fast BitBlt of the pre-rendered campus map viewport!
    int camX = static_cast<int>(std::round(camPos.x - viewW * 0.5f));
    int camY = static_cast<int>(std::round(camPos.y - viewH * 0.5f));
    camX = std::clamp(camX, 0, std::max(0, WORLD_W - viewW));
    camY = std::clamp(camY, 0, std::max(0, WORLD_H - viewH));

    BitBlt(targetDC, 0, 0, viewW, viewH, m_mapDC, camX, camY, SRCCOPY);

    // 2. Transform into world space for all live animated elements
    auto state = g.Save();
    g.TranslateTransform(-static_cast<float>(camX), -static_cast<float>(camY));
    g.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);

    RectF viewRect = { static_cast<float>(camX) - 90.0f, static_cast<float>(camY) - 90.0f,
                       static_cast<float>(viewW) + 180.0f, static_cast<float>(viewH) + 180.0f };

    // 2a. Animated water ripples/sparkles on visible lakes & pool
    {
        Gdiplus::Pen shimmerPen(Gdiplus::Color(115, 225, 252, 255), 2.0f);
        shimmerPen.SetStartCap(Gdiplus::LineCapRound);
        shimmerPen.SetEndCap(Gdiplus::LineCapRound);
        for (const auto& wb : map.waterBodies()) {
            const RectF& r = wb.bounds;
            if (r.right() < viewRect.x || r.x > viewRect.right() ||
                r.bottom() < viewRect.y || r.y > viewRect.bottom()) continue;

            int rippleCount = wb.isPool ? 3 : 6;
            for (int i = 0; i < rippleCount; ++i) {
                float fx = r.x + 22.0f + std::fmod(i * 53.7f, std::max(20.0f, r.w - 44.0f));
                float fy = r.y + 18.0f + std::fmod(i * 41.3f, std::max(20.0f, r.h - 36.0f));
                float wave = std::sin(timeSec * 2.4f + i * 1.4f);
                float len = 10.0f + wave * 5.0f;
                g.DrawLine(&shimmerPen, fx - len, fy, fx + len, fy);
            }
        }
    }

    // 2b. Subtle Start Pad marker
    {
        Vec2 s = trip.startPos;
        Gdiplus::Pen startPen(Gdiplus::Color(155, 255, 255, 255), 3.0f);
        startPen.SetDashStyle(Gdiplus::DashStyleDash);
        g.DrawEllipse(&startPen, s.x - 26.0f, s.y - 26.0f, 52.0f, 52.0f);
    }

    // 2c. Pulsing Destination Goal Beacon!
    {
        Vec2 goal = trip.goalPos;
        float pulse = 0.5f + 0.5f * std::sin(timeSec * 5.0f);
        float expand = std::fmod(timeSec * 0.9f, 1.0f);

        // Expanding sonar ring
        BYTE alpha = static_cast<BYTE>((1.0f - expand) * 190.0f);
        float ringR = trip.goalRadius * (0.65f + expand * 0.75f);
        Gdiplus::Pen sonarPen(Gdiplus::Color(alpha, 255, 212, 48), 4.0f);
        g.DrawEllipse(&sonarPen, goal.x - ringR, goal.y - ringR, ringR * 2.0f, ringR * 2.0f);

        // Glowing target pad
        Gdiplus::SolidBrush padGlow(Gdiplus::Color(static_cast<BYTE>(65 + pulse * 45), 255, 214, 52));
        Gdiplus::Pen padRing(Gdiplus::Color(240, 255, 198, 28), 3.5f);
        g.FillEllipse(&padGlow, goal.x - trip.goalRadius * 0.72f, goal.y - trip.goalRadius * 0.72f,
                      trip.goalRadius * 1.44f, trip.goalRadius * 1.44f);
        g.DrawEllipse(&padRing, goal.x - trip.goalRadius * 0.72f, goal.y - trip.goalRadius * 0.72f,
                      trip.goalRadius * 1.44f, trip.goalRadius * 1.44f);

        // Inner checkered finish ring
        Gdiplus::SolidBrush innerDot(Gdiplus::Color(235, 16, 185, 129));
        g.FillEllipse(&innerDot, goal.x - 16.0f, goal.y - 16.0f, 32.0f, 32.0f);

        // Bouncing floating destination pin!
        float bob = std::sin(timeSec * 6.0f) * 7.0f;
        float py = goal.y - 34.0f + bob;
        Gdiplus::SolidBrush pinFill(Gdiplus::Color(255, 239, 68, 68));
        Gdiplus::Pen pinRim(Gdiplus::Color(255, 255, 255, 255), 2.5f);
        Gdiplus::PointF tip[3] = { { goal.x, py + 24.0f }, { goal.x - 11.0f, py + 6.0f }, { goal.x + 11.0f, py + 6.0f } };
        g.FillPolygon(&pinFill, tip, 3);
        g.FillEllipse(&pinFill, goal.x - 15.0f, py - 15.0f, 30.0f, 30.0f);
        g.DrawEllipse(&pinRim, goal.x - 15.0f, py - 15.0f, 30.0f, 30.0f);
        Gdiplus::SolidBrush whiteDot(Gdiplus::Color(255, 255, 255, 255));
        g.FillEllipse(&whiteDot, goal.x - 5.5f, py - 5.5f, 11.0f, 11.0f);
    }

    // 2d. Cafecito & Water Speed Boost Pickups
    for (const auto& p : map.pickups()) {
        if (p.collected) continue;
        if (!viewRect.contains(p.pos.x, p.pos.y)) continue;
        drawPickup(g, p, timeSec);
    }

    // 2e. Ambient MDC Kendall Muscovy Ducks!
    for (const auto& d : map.ducks()) {
        if (!viewRect.contains(d.pos.x, d.pos.y)) continue;
        drawDuck(g, d, timeSec);
    }

    // 2f. Footstep dust & sprint sparks
    for (const auto& pt : dust) {
        float t = std::clamp(pt.life / pt.maxLife, 0.0f, 1.0f);
        BYTE a = static_cast<BYTE>(pt.color.a * t);
        Gdiplus::SolidBrush b(Gdiplus::Color(a, pt.color.r, pt.color.g, pt.color.b));
        float sz = pt.size * (0.5f + 0.6f * (1.0f - t));
        g.FillEllipse(&b, pt.pos.x - sz, pt.pos.y - sz, sz * 2.0f, sz * 2.0f);
    }

    // 2g. Animated Top-Down Student Player Sprite!
    drawPlayerSprite(g, playerPos, playerAngle, walkCycle, isMoving, isSprinting, boostTimer, character, timeSec);

    // 2h. Swaying Trees & Palms drawn OVER ground/player for crisp 2.5D canopy depth!
    for (const auto& tree : map.trees()) {
        if (!viewRect.contains(tree.pos.x, tree.pos.y)) continue;
        drawTreeDynamic(g, tree, timeSec);
    }

    g.Restore(state);

    // 3. Edge-of-screen Target Compass pointing toward goal if off-screen!
    drawGoalCompass(g, viewW, viewH, { static_cast<float>(camX + viewW * 0.5f), static_cast<float>(camY + viewH * 0.5f) },
                    playerPos, trip.goalPos, timeSec);
}

void MapRenderer::drawTreeDynamic(Gdiplus::Graphics& g, const TreeProp& tree, float timeSec) {
    float sway = std::sin(timeSec * 1.9f + tree.phase) * 2.6f;
    float swayY = std::cos(timeSec * 1.5f + tree.phase) * 1.4f;
    float x = tree.pos.x;
    float y = tree.pos.y;
    float r = tree.radius;

    // Soft tree shadow on lawn
    Gdiplus::SolidBrush shadow(Gdiplus::Color(62, 18, 42, 24));
    g.FillEllipse(&shadow, x - r * 0.85f + 7.0f, y - r * 0.85f + 9.0f, r * 1.7f, r * 1.7f);

    if (tree.kind == TreeKind::RoyalPalm) {
        // South Florida Royal Palm: radiating swaying green fronds + coconuts!
        auto st = g.Save();
        g.TranslateTransform(x + sway * 0.6f, y + swayY * 0.6f);
        g.RotateTransform(sway * 2.2f + static_cast<float>(tree.seed % 60));

        Gdiplus::SolidBrush frondDark(Gdiplus::Color(242, 42, 134, 62));
        Gdiplus::SolidBrush frondLight(Gdiplus::Color(242, 74, 174, 78));
        Gdiplus::Pen ribPen(Gdiplus::Color(180, 142, 212, 108), 1.4f);

        const int fronds = 7;
        for (int i = 0; i < fronds; ++i) {
            float a = (static_cast<float>(i) / fronds) * 2.0f * PI;
            auto fs = g.Save();
            g.RotateTransform(a * 180.0f / PI);

            Gdiplus::PointF leaf[4] = {
                { 0.0f, 0.0f },
                { r * 0.55f, -r * 0.28f },
                { r * 1.18f, 0.0f },
                { r * 0.55f, r * 0.28f }
            };
            g.FillPolygon((i % 2 == 0) ? &frondDark : &frondLight, leaf, 4);
            g.DrawLine(&ribPen, 2.0f, 0.0f, r * 1.05f, 0.0f);
            g.Restore(fs);
        }

        // Cute coconut cluster center
        Gdiplus::SolidBrush coco(Gdiplus::Color(255, 118, 76, 42));
        g.FillEllipse(&coco, -4.5f, -4.5f, 9.0f, 9.0f);
        g.Restore(st);
    } else if (tree.kind == TreeKind::Poinciana) {
        // Iconic Miami Royal Poinciana: lush green base + vibrant scarlet-orange blossom tufts!
        float cx = x + sway * 0.45f;
        float cy = y + swayY * 0.45f;
        Gdiplus::SolidBrush baseGreen(Gdiplus::Color(240, 44, 128, 60));
        Gdiplus::SolidBrush flameRed(Gdiplus::Color(245, 232, 76, 42));
        Gdiplus::SolidBrush flameOrange(Gdiplus::Color(245, 250, 132, 46));

        g.FillEllipse(&baseGreen, cx - r, cy - r, r * 2.0f, r * 2.0f);
        for (int i = 0; i < 6; ++i) {
            float a = i * (PI / 3.0f) + static_cast<float>(tree.seed % 10) * 0.2f;
            float bx = cx + std::cos(a) * r * 0.48f;
            float by = cy + std::sin(a) * r * 0.48f;
            float br = r * 0.46f;
            g.FillEllipse((i % 2 == 0) ? &flameRed : &flameOrange, bx - br, by - br, br * 2.0f, br * 2.0f);
        }
        g.FillEllipse(&flameOrange, cx - r * 0.35f, cy - r * 0.35f, r * 0.7f, r * 0.7f);
    } else if (tree.kind == TreeKind::PineCluster) {
        // Layered evergreen pine around Environmental Center
        float cx = x + sway * 0.35f;
        float cy = y + swayY * 0.35f;
        Gdiplus::SolidBrush darkPine(Gdiplus::Color(245, 28, 96, 56));
        Gdiplus::SolidBrush midPine(Gdiplus::Color(245, 46, 134, 74));
        Gdiplus::SolidBrush tipPine(Gdiplus::Color(245, 84, 168, 96));

        Gdiplus::PointF star[12];
        for (int i = 0; i < 12; ++i) {
            float a = i * (PI / 6.0f);
            float rad = (i % 2 == 0) ? r * 1.05f : r * 0.56f;
            star[i] = { cx + std::cos(a) * rad, cy + std::sin(a) * rad };
        }
        g.FillPolygon(&darkPine, star, 12);
        for (int i = 0; i < 12; ++i) {
            float a = i * (PI / 6.0f) + 0.25f;
            float rad = (i % 2 == 0) ? r * 0.72f : r * 0.38f;
            star[i] = { cx + std::cos(a) * rad, cy + std::sin(a) * rad };
        }
        g.FillPolygon(&midPine, star, 12);
        g.FillEllipse(&tipPine, cx - r * 0.24f, cy - r * 0.24f, r * 0.48f, r * 0.48f);
    } else {
        // Lush multi-lobed Tropical Oak Canopy!
        float cx = x + sway * 0.45f;
        float cy = y + swayY * 0.45f;
        Gdiplus::SolidBrush deepLeaf(Gdiplus::Color(242, 36, 112, 54));
        Gdiplus::SolidBrush midLeaf(Gdiplus::Color(242, 62, 152, 74));
        Gdiplus::SolidBrush sunLeaf(Gdiplus::Color(235, 114, 192, 96));

        // 5 scalloped canopy lobes
        for (int i = 0; i < 5; ++i) {
            float a = i * (2.0f * PI / 5.0f) + static_cast<float>(tree.seed % 17) * 0.2f;
            float lx = cx + std::cos(a) * r * 0.42f;
            float ly = cy + std::sin(a) * r * 0.42f;
            float lr = r * 0.62f;
            g.FillEllipse(&deepLeaf, lx - lr, ly - lr, lr * 2.0f, lr * 2.0f);
        }
        g.FillEllipse(&midLeaf, cx - r * 0.76f, cy - r * 0.76f, r * 1.52f, r * 1.52f);
        // Warm top-left sunlit crown highlight
        g.FillEllipse(&sunLeaf, cx - r * 0.56f, cy - r * 0.58f, r * 0.88f, r * 0.88f);
    }
}

void MapRenderer::drawPickup(Gdiplus::Graphics& g, const CampusPickup& p, float timeSec) {
    float bob = std::sin(timeSec * 4.5f + p.pos.x * 0.03f) * 4.0f;
    float x = p.pos.x;
    float y = p.pos.y + bob;
    bool isCoffee = (p.kind == "cafecito");

    // Pulsing glow halo
    float pulse = 0.5f + 0.5f * std::sin(timeSec * 5.0f);
    Gdiplus::SolidBrush halo(isCoffee
        ? Gdiplus::Color(static_cast<BYTE>(60 + pulse * 45), 245, 158, 11)
        : Gdiplus::Color(static_cast<BYTE>(60 + pulse * 45), 56, 189, 248));
    g.FillEllipse(&halo, x - 20.0f, p.pos.y - 20.0f, 40.0f, 40.0f);

    // Crisp circular token
    Gdiplus::SolidBrush bg(isCoffee ? Gdiplus::Color(255, 255, 248, 232) : Gdiplus::Color(255, 232, 248, 255));
    Gdiplus::Pen rim(isCoffee ? Gdiplus::Color(255, 217, 119, 6) : Gdiplus::Color(255, 2, 132, 199), 2.5f);
    g.FillEllipse(&bg, x - 13.0f, y - 13.0f, 26.0f, 26.0f);
    g.DrawEllipse(&rim, x - 13.0f, y - 13.0f, 26.0f, 26.0f);

    if (isCoffee) {
        // Cute mini Cafecito cup!
        Gdiplus::SolidBrush cup(Gdiplus::Color(255, 180, 83, 9));
        Gdiplus::SolidBrush lid(Gdiplus::Color(255, 255, 255, 255));
        Gdiplus::SolidBrush sleeve(Gdiplus::Color(255, 22, 163, 74));
        g.FillRectangle(&cup, x - 5.5f, y - 4.0f, 11.0f, 11.5f);
        g.FillRectangle(&sleeve, x - 5.5f, y - 0.5f, 11.0f, 5.0f);
        g.FillRectangle(&lid, x - 6.8f, y - 6.5f, 13.6f, 3.0f);
    } else {
        // Cute Shark Water / Lightning droplet!
        Gdiplus::SolidBrush drop(Gdiplus::Color(255, 14, 165, 233));
        Gdiplus::PointF tri[3] = { { x, y - 8.5f }, { x - 5.5f, y + 1.0f }, { x + 5.5f, y + 1.0f } };
        g.FillPolygon(&drop, tri, 3);
        g.FillEllipse(&drop, x - 5.5f, y - 2.0f, 11.0f, 9.5f);
    }
}

void MapRenderer::drawDuck(Gdiplus::Graphics& g, const CampusDuck& d, float /*timeSec*/) {
    auto st = g.Save();
    g.TranslateTransform(d.pos.x, d.pos.y);
    float angle = std::atan2(d.dir.y, d.dir.x) * 180.0f / PI;
    float waddle = std::sin(d.waddlePhase) * 9.0f;
    g.RotateTransform(angle + waddle);

    // Shadow
    Gdiplus::SolidBrush sh(Gdiplus::Color(70, 0, 0, 0));
    g.FillEllipse(&sh, -8.0f, -5.0f, 16.0f, 12.0f);

    // Muscovy duck body (white + dark slate wings + tiny red caruncle/beak!)
    Gdiplus::SolidBrush body(Gdiplus::Color(255, 245, 248, 250));
    Gdiplus::SolidBrush wing(Gdiplus::Color(255, 42, 54, 62));
    Gdiplus::SolidBrush beak(Gdiplus::Color(255, 224, 72, 48));
    g.FillEllipse(&body, -9.0f, -5.5f, 16.0f, 11.0f);
    g.FillEllipse(&wing, -6.0f, -4.5f, 10.0f, 9.0f);
    g.FillEllipse(&body, 3.5f, -3.5f, 7.0f, 7.0f);
    g.FillEllipse(&beak, 9.0f, -2.0f, 4.5f, 4.0f);

    g.Restore(st);
}

void MapRenderer::drawPlayerSprite(Gdiplus::Graphics& g,
                                   Vec2 pos,
                                   float angle,
                                   float walkCycle,
                                   bool isMoving,
                                   bool isSprinting,
                                   float boostTimer,
                                   const CharacterDef& ch,
                                   float timeSec) {
    // Active Cafecito speed boost aura!
    if (boostTimer > 0.0f) {
        float p = 0.5f + 0.5f * std::sin(timeSec * 14.0f);
        Gdiplus::Pen auraPen(Gdiplus::Color(static_cast<BYTE>(150 + p * 90), 251, 191, 36), 3.0f);
        g.DrawEllipse(&auraPen, pos.x - 22.0f, pos.y - 22.0f, 44.0f, 44.0f);
    }

    // Soft ground shadow
    Gdiplus::SolidBrush shadow(Gdiplus::Color(90, 12, 24, 38));
    g.FillEllipse(&shadow, pos.x - 13.0f, pos.y - 9.0f + 5.0f, 26.0f, 20.0f);

    auto st = g.Save();
    g.TranslateTransform(pos.x, pos.y);
    g.RotateTransform(angle * 180.0f / PI);

    float stride = isMoving ? std::sin(walkCycle) * (isSprinting ? 7.5f : 5.0f) : 0.0f;
    float armSwing = isMoving ? std::cos(walkCycle) * 4.5f : 0.0f;

    // 1. Animated running sneakers!
    Gdiplus::SolidBrush shoe(Gdiplus::Color(255, 242, 246, 252));
    Gdiplus::Pen shoeTrim(Gdiplus::Color(255, 30, 41, 59), 1.4f);
    g.FillEllipse(&shoe, stride - 4.0f, -10.0f, 9.5f, 6.0f);
    g.DrawEllipse(&shoeTrim, stride - 4.0f, -10.0f, 9.5f, 6.0f);
    g.FillEllipse(&shoe, -stride - 4.0f, 4.0f, 9.5f, 6.0f);
    g.DrawEllipse(&shoeTrim, -stride - 4.0f, 4.0f, 9.5f, 6.0f);

    // 2. Backpack / Drafting Tube / Messenger Bag behind torso
    Gdiplus::SolidBrush packBrush(toGdi(ch.backpackColor));
    Gdiplus::Pen outline(Gdiplus::Color(255, 18, 28, 42), 1.8f);
    if (ch.propType == "tube") {
        // Devon's architecture blueprint tube angled across back!
        Gdiplus::GraphicsPath tube;
        addRoundedRect(tube, -13.0f, -12.0f, 7.5f, 24.0f, 3.0f);
        g.FillPath(&packBrush, &tube);
        g.DrawPath(&outline, &tube);
    } else {
        Gdiplus::GraphicsPath pack;
        addRoundedRect(pack, -13.5f, -9.0f, 9.0f, 18.0f, 4.0f);
        g.FillPath(&packBrush, &pack);
        g.DrawPath(&outline, &pack);
    }

    // 3. Arms & Hands
    Gdiplus::SolidBrush skin(toGdi(ch.skinColor));
    Gdiplus::SolidBrush shirt(toGdi(ch.shirtColor));
    g.FillEllipse(&shirt, -2.0f + armSwing, -13.5f, 9.0f, 6.5f);
    g.FillEllipse(&skin, 4.5f + armSwing, -12.5f, 5.5f, 5.5f);
    g.FillEllipse(&shirt, -2.0f - armSwing, 7.0f, 9.0f, 6.5f);
    g.FillEllipse(&skin, 4.5f - armSwing, 7.0f, 5.5f, 5.5f);

    // Character hand prop!
    if (ch.propType == "cafecito") {
        // Mateo holding a steaming cafecito cup!
        Gdiplus::SolidBrush cup(Gdiplus::Color(255, 255, 255, 255));
        Gdiplus::SolidBrush coffee(Gdiplus::Color(255, 110, 56, 22));
        g.FillEllipse(&cup, 8.0f - armSwing, 6.5f, 6.5f, 6.5f);
        g.FillEllipse(&coffee, 9.3f - armSwing, 7.8f, 4.0f, 4.0f);
    } else if (ch.propType == "camera") {
        // Camila holding a press camera!
        Gdiplus::SolidBrush cam(Gdiplus::Color(255, 30, 36, 46));
        g.FillRectangle(&cam, 7.5f - armSwing, 5.5f, 6.0f, 7.5f);
    }

    // 4. Torso / Shoulders in signature MDC student outfit
    Gdiplus::GraphicsPath torso;
    addRoundedRect(torso, -7.0f, -11.5f, 14.0f, 23.0f, 6.5f);
    g.FillPath(&shirt, &torso);
    g.DrawPath(&outline, &torso);

    // Accent collar / athletic stripe
    Gdiplus::SolidBrush accent(toGdi(ch.accentColor));
    g.FillRectangle(&accent, 1.5f, -7.5f, 3.5f, 15.0f);

    // 5. Head & Hair
    g.FillEllipse(&skin, -4.5f, -7.5f, 14.5f, 15.0f);
    g.DrawEllipse(&outline, -4.5f, -7.5f, 14.5f, 15.0f);

    Gdiplus::SolidBrush hair(toGdi(ch.hairColor));
    // Hair cap covering back & top of head
    g.FillPie(&hair, -5.5f, -8.0f, 14.0f, 16.0f, 95.0f, 170.0f);
    g.FillEllipse(&hair, -4.5f, -6.5f, 9.5f, 13.0f);

    if (ch.propType == "headband") {
        // Sofia's athletic ponytail + crisp white Shark headband!
        g.FillEllipse(&hair, -10.5f, -3.5f, 7.5f, 7.0f);
        Gdiplus::Pen hb(Gdiplus::Color(255, 255, 255, 255), 2.5f);
        g.DrawArc(&hb, -4.0f, -7.5f, 13.5f, 15.0f, -65.0f, 130.0f);
    } else if (ch.propType == "camera") {
        // Camila's wavy hair flow
        g.FillEllipse(&hair, -8.5f, -6.5f, 8.0f, 13.0f);
    }

    // Bright directional forward nose/eyes cue so facing is crystal clear!
    Gdiplus::SolidBrush eye(Gdiplus::Color(255, 20, 24, 34));
    g.FillEllipse(&eye, 6.0f, -4.2f, 2.5f, 2.5f);
    g.FillEllipse(&eye, 6.0f, 1.7f, 2.5f, 2.5f);

    g.Restore(st);
}

void MapRenderer::drawGoalCompass(Gdiplus::Graphics& g, int viewW, int viewH,
                                  Vec2 camPos, Vec2 playerPos, Vec2 goalPos, float timeSec) {
    // Check if goal is already well inside screen viewport
    float sx = goalPos.x - (camPos.x - viewW * 0.5f);
    float sy = goalPos.y - (camPos.y - viewH * 0.5f);
    if (sx > 60.0f && sx < viewW - 60.0f && sy > 90.0f && sy < viewH - 60.0f) {
        return;
    }

    Vec2 diff = goalPos - playerPos;
    float distPx = diff.length();
    float distMeters = distPx * 0.28f; // Fun realistic Kendall scale!
    float angle = std::atan2(diff.y, diff.x);

    // Clamp indicator neatly along screen perimeter (avoiding top HUD bar & bottom-right minimap)
    float marginX = 56.0f;
    float marginTop = 98.0f;
    float marginBottom = 64.0f;
    float cx = viewW * 0.5f;
    float cy = viewH * 0.5f;
    float dx = std::cos(angle);
    float dy = std::sin(angle);

    float tx = (std::fabs(dx) > 1e-4f) ? ((dx > 0 ? (viewW - marginX - cx) : (marginX - cx)) / dx) : 1e6f;
    float ty = (std::fabs(dy) > 1e-4f) ? ((dy > 0 ? (viewH - marginBottom - cy) : (marginTop - cy)) / dy) : 1e6f;
    float t = std::min(tx, ty);
    float ix = cx + dx * t;
    float iy = cy + dy * t;

    float pulse = 1.0f + 0.08f * std::sin(timeSec * 8.0f);

    auto st = g.Save();
    g.TranslateTransform(ix, iy);

    // Glowing pill badge + directional arrow
    Gdiplus::SolidBrush badgeBg(Gdiplus::Color(235, 15, 28, 52));
    Gdiplus::Pen badgeBorder(Gdiplus::Color(255, 250, 204, 21), 2.5f);
    g.FillEllipse(&badgeBg, -26.0f * pulse, -26.0f * pulse, 52.0f * pulse, 52.0f * pulse);
    g.DrawEllipse(&badgeBorder, -26.0f * pulse, -26.0f * pulse, 52.0f * pulse, 52.0f * pulse);

    // Directional chevron outside the badge
    {
        auto as = g.Save();
        g.RotateTransform(angle * 180.0f / PI);
        Gdiplus::SolidBrush arrow(Gdiplus::Color(255, 250, 204, 21));
        Gdiplus::PointF pts[3] = { { 36.0f, 0.0f }, { 23.0f, -9.0f }, { 23.0f, 9.0f } };
        g.FillPolygon(&arrow, pts, 3);
        g.Restore(as);
    }

    wchar_t distBuf[32];
    swprintf(distBuf, 32, L"%dm", static_cast<int>(std::round(distMeters)));
    Gdiplus::FontFamily ff(L"Segoe UI");
    Gdiplus::Font f(&ff, 12.0f, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
    Gdiplus::StringFormat sf;
    sf.SetAlignment(Gdiplus::StringAlignmentCenter);
    sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    g.DrawString(distBuf, -1, &f, Gdiplus::PointF(0.0f, 0.0f), &sf, &white);

    g.Restore(st);
}

void MapRenderer::drawMinimap(Gdiplus::Graphics& g,
                              float x, float y, float w, float h,
                              const TripDef& trip,
                              bool showPlayer,
                              Vec2 playerPos,
                              float timeSec) {
    if (!m_minimapBmp) return;

    // Frame shadow & dark navy casing
    Gdiplus::GraphicsPath frame;
    addRoundedRect(frame, x - 5.0f, y - 5.0f, w + 10.0f, h + 10.0f, 12.0f);
    Gdiplus::SolidBrush frameBg(Gdiplus::Color(225, 14, 26, 46));
    Gdiplus::Pen frameBorder(Gdiplus::Color(220, 96, 178, 248), 2.0f);
    g.FillPath(&frameBg, &frame);
    g.DrawPath(&frameBorder, &frame);

    // Clipped campus minimap image
    Gdiplus::GraphicsPath inner;
    addRoundedRect(inner, x, y, w, h, 8.0f);
    auto st = g.Save();
    g.SetClip(&inner);
    g.DrawImage(m_minimapBmp.get(), x, y, w, h);

    auto mapPt = [&](Vec2 wp) -> Gdiplus::PointF {
        return { x + (wp.x / WORLD_W) * w, y + (wp.y / WORLD_H) * h };
    };

    Gdiplus::PointF sp = mapPt(trip.startPos);
    Gdiplus::PointF gp = mapPt(trip.goalPos);

    // Dashed route preview line
    Gdiplus::Pen routePen(Gdiplus::Color(215, 250, 204, 21), 2.2f);
    routePen.SetDashStyle(Gdiplus::DashStyleDash);
    g.DrawLine(&routePen, showPlayer ? mapPt(playerPos) : sp, gp);

    // Start dot
    Gdiplus::SolidBrush startFill(Gdiplus::Color(255, 56, 189, 248));
    Gdiplus::Pen whiteRim(Gdiplus::Color(255, 255, 255, 255), 1.8f);
    g.FillEllipse(&startFill, sp.X - 4.5f, sp.Y - 4.5f, 9.0f, 9.0f);
    g.DrawEllipse(&whiteRim, sp.X - 4.5f, sp.Y - 4.5f, 9.0f, 9.0f);

    // Pulsing destination dot
    float pulse = 5.0f + 3.5f * std::sin(timeSec * 6.0f);
    Gdiplus::Pen goalPulse(Gdiplus::Color(235, 239, 68, 68), 2.2f);
    Gdiplus::SolidBrush goalFill(Gdiplus::Color(255, 239, 68, 68));
    g.DrawEllipse(&goalPulse, gp.X - pulse, gp.Y - pulse, pulse * 2.0f, pulse * 2.0f);
    g.FillEllipse(&goalFill, gp.X - 5.0f, gp.Y - 5.0f, 10.0f, 10.0f);
    g.DrawEllipse(&whiteRim, gp.X - 5.0f, gp.Y - 5.0f, 10.0f, 10.0f);

    // Live player dot!
    if (showPlayer) {
        Gdiplus::PointF pp = mapPt(playerPos);
        Gdiplus::SolidBrush pFill(Gdiplus::Color(255, 250, 204, 21));
        Gdiplus::Pen pRim(Gdiplus::Color(255, 15, 23, 42), 2.0f);
        g.FillEllipse(&pFill, pp.X - 5.5f, pp.Y - 5.5f, 11.0f, 11.0f);
        g.DrawEllipse(&pRim, pp.X - 5.5f, pp.Y - 5.5f, 11.0f, 11.0f);
    }

    g.Restore(st);
}

void MapRenderer::drawCharacterPortrait(Gdiplus::Graphics& g,
                                        const CharacterDef& ch,
                                        float cx, float cy, float radius,
                                        float animTime) {
    float bob = std::sin(animTime * 3.0f + ch.id * 1.4f) * 2.2f;

    // Circular backdrop
    Gdiplus::LinearGradientBrush bg(
        Gdiplus::PointF(cx, cy - radius), Gdiplus::PointF(cx, cy + radius),
        lighten(ch.shirtColor, 0.55f),
        darken(ch.shirtColor, 0.72f));
    g.FillEllipse(&bg, cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

    Gdiplus::GraphicsPath clip;
    clip.AddEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
    auto st = g.Save();
    g.SetClip(&clip);

    float s = radius / 44.0f;
    float py = cy + bob;

    // Shoulders & MDC Shirt
    Gdiplus::SolidBrush shirt(toGdi(ch.shirtColor));
    Gdiplus::SolidBrush accent(toGdi(ch.accentColor));
    Gdiplus::SolidBrush skin(toGdi(ch.skinColor));
    Gdiplus::SolidBrush hair(toGdi(ch.hairColor));
    Gdiplus::Pen ink(Gdiplus::Color(255, 18, 28, 42), 2.0f);

    g.FillEllipse(&shirt, cx - 32.0f * s, py + 12.0f * s, 64.0f * s, 46.0f * s);
    g.DrawEllipse(&ink, cx - 32.0f * s, py + 12.0f * s, 64.0f * s, 46.0f * s);

    // Neck
    g.FillRectangle(&skin, cx - 7.0f * s, py + 4.0f * s, 14.0f * s, 14.0f * s);

    // Shirt collar / hoodie strings / lanyard
    if (ch.propType == "cafecito") {
        Gdiplus::Pen stringPen(toGdi(ch.accentColor), 2.2f * s);
        g.DrawLine(&stringPen, cx - 6.0f * s, py + 16.0f * s, cx - 6.0f * s, py + 32.0f * s);
        g.DrawLine(&stringPen, cx + 6.0f * s, py + 16.0f * s, cx + 6.0f * s, py + 32.0f * s);
    } else if (ch.propType == "camera") {
        // Press lanyard + badge
        Gdiplus::Pen strap(toGdi(ch.accentColor), 2.5f * s);
        g.DrawLine(&strap, cx - 10.0f * s, py + 14.0f * s, cx, py + 29.0f * s);
        g.DrawLine(&strap, cx + 10.0f * s, py + 14.0f * s, cx, py + 29.0f * s);
        Gdiplus::SolidBrush card(Gdiplus::Color(255, 255, 255, 255));
        g.FillRectangle(&card, cx - 6.0f * s, py + 28.0f * s, 12.0f * s, 10.0f * s);
    } else if (ch.propType == "headband") {
        // Jersey number #305 feel
        Gdiplus::Pen vneck(toGdi(ch.accentColor), 3.0f * s);
        g.DrawLine(&vneck, cx - 12.0f * s, py + 14.0f * s, cx, py + 25.0f * s);
        g.DrawLine(&vneck, cx + 12.0f * s, py + 14.0f * s, cx, py + 25.0f * s);
    } else if (ch.propType == "tube") {
        // Maker safety vest trim
        Gdiplus::SolidBrush strap(toGdi(ch.backpackColor));
        g.FillRectangle(&strap, cx + 12.0f * s, py + 12.0f * s, 7.0f * s, 30.0f * s);
    }

    // Back hair for Sofia / Camila
    if (ch.propType == "headband") {
        g.FillEllipse(&hair, cx + 13.0f * s, py - 20.0f * s, 16.0f * s, 26.0f * s);
    } else if (ch.propType == "camera") {
        g.FillEllipse(&hair, cx - 22.0f * s, py - 18.0f * s, 44.0f * s, 40.0f * s);
    }

    // Head
    g.FillEllipse(&skin, cx - 18.0f * s, py - 24.0f * s, 36.0f * s, 36.0f * s);
    g.DrawEllipse(&ink, cx - 18.0f * s, py - 24.0f * s, 36.0f * s, 36.0f * s);

    // Front hair crown
    g.FillPie(&hair, cx - 19.0f * s, py - 26.0f * s, 38.0f * s, 28.0f * s, 180.0f, 180.0f);

    if (ch.propType == "headband") {
        Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
        g.FillRectangle(&white, cx - 18.0f * s, py - 15.0f * s, 36.0f * s, 4.5f * s);
    }

    // Expressive eyes & big friendly smile!
    Gdiplus::SolidBrush eyeBrush(Gdiplus::Color(255, 22, 28, 38));
    g.FillEllipse(&eyeBrush, cx - 8.5f * s, py - 9.0f * s, 4.5f * s, 5.2f * s);
    g.FillEllipse(&eyeBrush, cx + 4.0f * s, py - 9.0f * s, 4.5f * s, 5.2f * s);

    if (ch.propType == "tube") {
        // Devon's stylish glasses!
        Gdiplus::Pen glasses(Gdiplus::Color(255, 28, 36, 48), 2.0f * s);
        g.DrawRectangle(&glasses, cx - 12.5f * s, py - 11.5f * s, 10.5f * s, 8.5f * s);
        g.DrawRectangle(&glasses, cx + 2.0f * s, py - 11.5f * s, 10.5f * s, 8.5f * s);
        g.DrawLine(&glasses, cx - 2.0f * s, py - 7.5f * s, cx + 2.0f * s, py - 7.5f * s);
    }

    Gdiplus::Pen smile(Gdiplus::Color(255, 136, 48, 42), 2.2f * s);
    g.DrawArc(&smile, cx - 7.5f * s, py - 4.0f * s, 15.0f * s, 10.0f * s, 20.0f, 140.0f);

    // Cute mini Cafecito cup held in corner for Mateo!
    if (ch.propType == "cafecito") {
        Gdiplus::SolidBrush cup(Gdiplus::Color(255, 245, 245, 245));
        Gdiplus::SolidBrush band(Gdiplus::Color(255, 22, 163, 74));
        g.FillRectangle(&cup, cx + 16.0f * s, py + 15.0f * s, 12.0f * s, 16.0f * s);
        g.FillRectangle(&band, cx + 16.0f * s, py + 20.0f * s, 12.0f * s, 6.0f * s);
    }

    g.Restore(st);

    // Portrait frame ring
    Gdiplus::Pen ring(Gdiplus::Color(255, 255, 255, 255), 3.0f);
    g.DrawEllipse(&ring, cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
}

} // namespace kendall
