#include "CampusMap.h"

#include <algorithm>
#include <cmath>

namespace kendall {

namespace {

float distPointToSegmentSq(Vec2 p, Vec2 a, Vec2 b) {
    Vec2 ab = b - a;
    float lenSq = ab.lengthSq();
    if (lenSq < 1e-5f) return (p - a).lengthSq();
    float t = ((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / lenSq;
    t = std::clamp(t, 0.0f, 1.0f);
    Vec2 proj = { a.x + t * ab.x, a.y + t * ab.y };
    return (p - proj).lengthSq();
}

void pushCircleOutOfRect(Vec2& pos, float radius, const RectF& r) {
    float cx = std::clamp(pos.x, r.x, r.x + r.w);
    float cy = std::clamp(pos.y, r.y, r.y + r.h);
    float dx = pos.x - cx;
    float dy = pos.y - cy;
    float distSq = dx * dx + dy * dy;

    if (distSq < radius * radius) {
        if (distSq > 1e-6f) {
            float dist = std::sqrt(distSq);
            float push = radius - dist;
            pos.x += (dx / dist) * push;
            pos.y += (dy / dist) * push;
        } else {
            // Inside rect: push out along nearest edge
            float left = pos.x - r.x;
            float right = (r.x + r.w) - pos.x;
            float top = pos.y - r.y;
            float bottom = (r.y + r.h) - pos.y;
            float minPen = std::min({ left, right, top, bottom });
            if (minPen == left) pos.x = r.x - radius;
            else if (minPen == right) pos.x = r.x + r.w + radius;
            else if (minPen == top) pos.y = r.y - radius;
            else pos.y = r.y + r.h + radius;
        }
    }
}

uint32_t hashU32(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

} // namespace

CampusMap::CampusMap() {
    buildRoads();
    buildParkingLots();
    buildPlazasAndSidewalks();
    buildAthleticFields();
    buildWaterBodies();
    buildBuildings();
    rebuildColliders();
    buildTrees();
    buildPickupsAndDucks();
}

void CampusMap::buildRoads() {
    // Bottom highway: SW 104 Street
    m_roads.push_back({ { 0.0f, 1852.0f }, { 2400.0f, 1852.0f }, 62.0f, true });

    // West Perimeter Road / SW 113 Place (curving around Environmental Center)
    m_roads.push_back({ { 188.0f, 1852.0f }, { 188.0f, 940.0f }, 46.0f, true });
    m_roads.push_back({ { 188.0f, 940.0f }, { 265.0f, 760.0f }, 44.0f, true });
    m_roads.push_back({ { 265.0f, 760.0f }, { 385.0f, 520.0f }, 44.0f, true });
    m_roads.push_back({ { 385.0f, 520.0f }, { 430.0f, 295.0f }, 44.0f, true });
    m_roads.push_back({ { 430.0f, 295.0f }, { 520.0f, 206.0f }, 44.0f, true });

    // SW 112 Avenue ("To Kendall Drive")
    m_roads.push_back({ { 795.0f, 0.0f }, { 795.0f, 204.0f }, 52.0f, true });
    // Small loop into Motor Pool
    m_roads.push_back({ { 520.0f, 206.0f }, { 640.0f, 125.0f }, 30.0f, false });
    m_roads.push_back({ { 640.0f, 125.0f }, { 795.0f, 125.0f }, 30.0f, false });

    // North Perimeter Road (gentle scenic arc across north of campus)
    m_roads.push_back({ { 520.0f, 206.0f }, { 1140.0f, 202.0f }, 44.0f, true });
    m_roads.push_back({ { 1140.0f, 202.0f }, { 1640.0f, 188.0f }, 44.0f, true });
    m_roads.push_back({ { 1640.0f, 188.0f }, { 1985.0f, 145.0f }, 44.0f, true });
    m_roads.push_back({ { 1985.0f, 145.0f }, { 2165.0f, 178.0f }, 44.0f, true });
    m_roads.push_back({ { 2165.0f, 178.0f }, { 2238.0f, 285.0f }, 44.0f, true });

    // East Perimeter Road
    m_roads.push_back({ { 2238.0f, 285.0f }, { 2238.0f, 1852.0f }, 48.0f, true });
    // East exit: To SW 107 Avenue
    m_roads.push_back({ { 2238.0f, 1082.0f }, { 2400.0f, 1082.0f }, 46.0f, true });

    // Bamboo Drive (West Perimeter -> past Garage L & Bldg 8)
    m_roads.push_back({ { 328.0f, 636.0f }, { 465.0f, 795.0f }, 40.0f, true });
    m_roads.push_back({ { 465.0f, 795.0f }, { 1035.0f, 795.0f }, 40.0f, true });

    // Poinciana Drive (West Perimeter -> Lot 2 / Bldg M)
    m_roads.push_back({ { 188.0f, 1380.0f }, { 645.0f, 1380.0f }, 38.0f, true });

    // West-Central Interior Drop-off Drive (South from Bamboo Dr past L/M/Lot 2 to SW 104 St)
    m_roads.push_back({ { 964.0f, 795.0f }, { 964.0f, 1055.0f }, 26.0f, false });
    m_roads.push_back({ { 952.0f, 1410.0f }, { 952.0f, 1795.0f }, 32.0f, false });
    m_roads.push_back({ { 952.0f, 1795.0f }, { 1520.0f, 1795.0f }, 30.0f, false });

    // Main Entrance Boulevard (off SW 104 Street)
    m_roads.push_back({ { 1520.0f, 1852.0f }, { 1520.0f, 1525.0f }, 48.0f, true });
    m_roads.push_back({ { 1520.0f, 1525.0f }, { 1575.0f, 1485.0f }, 34.0f, false });

    // East Interior Campus Drive (connecting Lots 12, 11, 8, 7 and Bldg 9/R drop-off)
    m_roads.push_back({ { 1965.0f, 1795.0f }, { 1965.0f, 340.0f }, 38.0f, false });
    m_roads.push_back({ { 1965.0f, 1082.0f }, { 2238.0f, 1082.0f }, 42.0f, true });
    m_roads.push_back({ { 1768.0f, 1082.0f }, { 1965.0f, 1082.0f }, 36.0f, false });
    m_roads.push_back({ { 1768.0f, 1082.0f }, { 1768.0f, 1585.0f }, 34.0f, false });
    m_roads.push_back({ { 1520.0f, 1585.0f }, { 1965.0f, 1585.0f }, 32.0f, false });
    m_roads.push_back({ { 1520.0f, 1795.0f }, { 1965.0f, 1795.0f }, 32.0f, false });

    // Road name labels matching the official MDC Kendall map
    m_roadLabels.push_back({ "SW 104 STREET", { 1200.0f, 1852.0f }, 0.0f });
    m_roadLabels.push_back({ "MAIN ENTRANCE", { 1520.0f, 1745.0f }, 0.0f });
    m_roadLabels.push_back({ "NORTH PERIMETER ROAD", { 1045.0f, 202.0f }, 0.0f });
    m_roadLabels.push_back({ "SW 112 AVE (TO KENDALL DR)", { 795.0f, 75.0f }, -90.0f });
    m_roadLabels.push_back({ "WEST PERIMETER RD", { 188.0f, 1160.0f }, -90.0f });
    m_roadLabels.push_back({ "SW 113 PLACE", { 188.0f, 1650.0f }, -90.0f });
    m_roadLabels.push_back({ "EAST PERIMETER ROAD", { 2238.0f, 1480.0f }, -90.0f });
    m_roadLabels.push_back({ "TO SW 107 AVE", { 2320.0f, 1082.0f }, 0.0f });
    m_roadLabels.push_back({ "BAMBOO DRIVE", { 755.0f, 795.0f }, 0.0f });
    m_roadLabels.push_back({ "POINCIANA DRIVE", { 420.0f, 1380.0f }, 0.0f });
}

void CampusMap::buildParkingLots() {
    // West side student lots (Lot 5, Lot 3, huge Lot 2)
    m_lots.push_back({ "LOT 5", { 345.0f, 835.0f, 265.0f, 165.0f }, false, false });
    m_lots.push_back({ "LOT 3", { 255.0f, 1030.0f, 355.0f, 315.0f }, false, false });
    m_lots.push_back({ "LOT 2", { 255.0f, 1418.0f, 665.0f, 385.0f }, false, false });

    // North sports lots (Lot 4, Lot 16, Lot 7)
    m_lots.push_back({ "LOT 4", { 1245.0f, 270.0f, 65.0f, 415.0f }, true, true });
    m_lots.push_back({ "LOT 16", { 1615.0f, 520.0f, 330.0f, 82.0f }, false, false });
    m_lots.push_back({ "LOT 7", { 1995.0f, 290.0f, 200.0f, 310.0f }, false, true });

    // Central small employee/visitor lots (Lot 6, Lot 1, Lot 14)
    m_lots.push_back({ "LOT 6", { 980.0f, 902.0f, 56.0f, 138.0f }, true, true });
    m_lots.push_back({ "LOT 1", { 995.0f, 1408.0f, 118.0f, 135.0f }, true, false });
    m_lots.push_back({ "LOT 14", { 1422.0f, 1545.0f, 72.0f, 195.0f }, true, true });

    // East side lots (Lot 9, Lot 8, Lot 10, Lot 11, Lot 13, Lot 12)
    m_lots.push_back({ "LOT 9", { 1795.0f, 735.0f, 148.0f, 155.0f }, true, false });
    m_lots.push_back({ "LOT 8", { 1995.0f, 680.0f, 200.0f, 355.0f }, false, true });
    m_lots.push_back({ "LOT 10", { 1795.0f, 1130.0f, 148.0f, 255.0f }, true, true });
    m_lots.push_back({ "LOT 11", { 1995.0f, 1130.0f, 200.0f, 325.0f }, false, true });
    m_lots.push_back({ "LOT 13", { 1795.0f, 1425.0f, 148.0f, 130.0f }, true, false });
    m_lots.push_back({ "LOT 12", { 1995.0f, 1505.0f, 200.0f, 290.0f }, false, true });
}

void CampusMap::buildPlazasAndSidewalks() {
    // Fred Shaw Plaza — the iconic heart of MDC Kendall!
    m_plazas.push_back({ { 1388.0f, 1028.0f, 224.0f, 208.0f }, "FRED SHAW PLAZA", true });

    // Starbucks / Student Life courtyard (between 6, 100, 3, and 2)
    m_plazas.push_back({ { 1155.0f, 1222.0f, 238.0f, 185.0f }, "", false });

    // Pool deck surrounding Aquatic Center Pool
    m_plazas.push_back({ { 1332.0f, 934.0f, 178.0f, 100.0f }, "", false });

    // Main pedestrian spine walkways linking every building cleanly
    // East-West central promenade (M -> N -> 5 -> 100 -> 2 -> 9/R)
    m_sidewalks.push_back({ 665.0f, 1218.0f, 1110.0f, 32.0f });
    m_sidewalks.push_back({ 665.0f, 1378.0f, 1110.0f, 32.0f });
    // Upper central promenade (Garage L -> 8 -> Pool/G -> 9 -> R)
    m_sidewalks.push_back({ 680.0f, 1044.0f, 1275.0f, 30.0f });
    m_sidewalks.push_back({ 1025.0f, 882.0f, 285.0f, 28.0f });
    // North-South breezeways
    m_sidewalks.push_back({ 836.0f, 1044.0f, 34.0f, 360.0f });   // Between M and N/L
    m_sidewalks.push_back({ 958.0f, 1060.0f, 34.0f, 345.0f });   // Between N and K/5
    m_sidewalks.push_back({ 1138.0f, 895.0f, 36.0f, 520.0f });   // Between 4/5 and 6/100/3
    m_sidewalks.push_back({ 1368.0f, 930.0f, 34.0f, 675.0f });   // Between 6/100/3 and Plaza/2
    m_sidewalks.push_back({ 1588.0f, 925.0f, 34.0f, 665.0f });   // Along west side of Bldg 9 / 1
    m_sidewalks.push_back({ 1742.0f, 920.0f, 34.0f, 520.0f });   // East of Bldg 9 / 2 / 1
    // Walkway north to Soccer Stadium & Racquet Sports
    m_sidewalks.push_back({ 1435.0f, 670.0f, 32.0f, 115.0f });
    m_sidewalks.push_back({ 1545.0f, 600.0f, 30.0f, 350.0f });
    // Environmental Center boardwalk trail
    m_sidewalks.push_back({ 342.0f, 370.0f, 75.0f, 34.0f });
    // South walkway around Building 3 & Building 1
    m_sidewalks.push_back({ 1140.0f, 1592.0f, 455.0f, 26.0f });
}

void CampusMap::buildAthleticFields() {
    // Baseball Diamond (NW)
    m_fields.push_back({ AthleticField::Kind::Baseball, { 555.0f, 335.0f, 315.0f, 295.0f }, "Baseball Diamond" });

    // 4 Soccer Fields (North-Center-West)
    m_fields.push_back({ AthleticField::Kind::SoccerGrid, { 915.0f, 260.0f, 315.0f, 405.0f }, "Soccer Fields" });

    // Soccer Stadium (North-Center-East)
    m_fields.push_back({ AthleticField::Kind::SoccerStadium, { 1328.0f, 270.0f, 240.0f, 390.0f }, "Soccer Stadium" });

    // Softball Diamond (NE)
    m_fields.push_back({ AthleticField::Kind::Softball, { 1618.0f, 295.0f, 232.0f, 208.0f }, "Softball Diamond" });

    // Racquet Sports Complex (RS) — 3 court banks with walkable aisles between them!
    m_fields.push_back({ AthleticField::Kind::TennisCourtBank, { 1598.0f, 616.0f, 326.0f, 94.0f }, "RS" });
    m_fields.push_back({ AthleticField::Kind::TennisCourtBank, { 1598.0f, 734.0f, 166.0f, 82.0f }, "" });
    m_fields.push_back({ AthleticField::Kind::TennisCourtBank, { 1598.0f, 832.0f, 166.0f, 82.0f }, "" });
}

void CampusMap::buildWaterBodies() {
    // Environmental Center Lake (NW)
    m_water.push_back({ "Environmental Center Lake", { 215.0f, 185.0f, 112.0f, 415.0f }, false, true, 46.0f });

    // West Edge Retention Pond (just west of West Perimeter Rd)
    m_water.push_back({ "West Pond", { 112.0f, 875.0f, 44.0f, 255.0f }, false, true, 22.0f });

    // Small pond tucked near Lot 5 / Lot 3
    m_water.push_back({ "Lotus Pond", { 255.0f, 965.0f, 88.0f, 52.0f }, false, true, 22.0f });

    // South-West Campus Lake (south of Building 3)
    m_water.push_back({ "South-West Lake", { 1028.0f, 1630.0f, 340.0f, 118.0f }, false, true, 32.0f });

    // South-East Campus Lake (east of Main Entrance, south of Building 1)
    m_water.push_back({ "South-East Lake", { 1605.0f, 1630.0f, 315.0f, 118.0f }, false, true, 32.0f });

    // Aquatic Center Pool (just south of Building G)
    m_water.push_back({ "Aquatic Center Pool", { 1368.0f, 954.0f, 108.0f, 58.0f }, true, false, 6.0f });
}

void CampusMap::buildBuildings() {
    // Classic MDC Royal Blue architectural roof tones with subtle variation
    const ColorARGB mdcBlue     = { 255, 18, 92, 168 };
    const ColorARGB mdcDeepBlue = { 255, 14, 72, 142 };
    const ColorARGB mdcSlate    = { 255, 38, 106, 174 };
    const ColorARGB mdcTeal     = { 255, 22, 118, 152 };
    const ColorARGB mdcAccent   = { 255, 76, 156, 228 };
    const ColorARGB goldAccent  = { 255, 240, 192, 68 };

    // Landscape Technology Nursery (NW corner)
    m_buildings.push_back({
        "NURSERY", "Landscape Technology Nursery", "Greenhouse & Nursery",
        { { { 112.0f, 88.0f, 128.0f, 68.0f }, false, false } },
        { 255, 44, 114, 148 }, mdcAccent, { 176.0f, 122.0f }, true, false, true
    });

    // Motor Pool / Grounds Maintenance (NW)
    m_buildings.push_back({
        "MAINT", "Motor Pool / Grounds Maintenance", "Campus Facilities",
        { { { 368.0f, 98.0f, 162.0f, 74.0f }, false, false } },
        { 255, 62, 92, 126 }, mdcAccent, { 449.0f, 135.0f }, false, false, false
    });

    // Building E — Environmental Center (on NW Lake)
    m_buildings.push_back({
        "E", "Environmental Center", "Nature Preserve & Trail",
        { { { 256.0f, 336.0f, 96.0f, 104.0f }, false, false } },
        mdcTeal, { 255, 92, 206, 188 }, { 304.0f, 388.0f }, true, false, false
    });

    // Building L — Parking Garage
    m_buildings.push_back({
        "L", "Parking Garage L", "Student Parking & Facilities",
        { { { 696.0f, 888.0f, 250.0f, 148.0f }, false, true } },
        { 255, 34, 86, 148 }, { 255, 112, 176, 232 }, { 821.0f, 962.0f }, false, false, false
    });

    // Building M — Art Gallery, Blackbox Theatre, The Reporter, Recording Studio
    m_buildings.push_back({
        "M", "Building M", "The Reporter, Art Gallery & Blackbox",
        {
            { { 692.0f, 1110.0f, 68.0f, 342.0f }, false, false },
            { { 760.0f, 1212.0f, 64.0f, 118.0f }, false, false }
        },
        mdcBlue, mdcAccent, { 756.0f, 1272.0f }, true, false, false
    });

    // Building N — Makerspace
    m_buildings.push_back({
        "N", "Building N — Makerspace", "3D Printing & Innovation Lab",
        { { { 876.0f, 1246.0f, 76.0f, 114.0f }, false, false } },
        mdcSlate, { 255, 245, 158, 66 }, { 914.0f, 1303.0f }, true, false, false
    });

    // Building K — Conference Center - Fascell
    m_buildings.push_back({
        "K", "Conference Center - Fascell", "Events & Conferences",
        { { { 972.0f, 1104.0f, 54.0f, 108.0f }, false, false } },
        mdcDeepBlue, mdcAccent, { 999.0f, 1158.0f }, false, false, false
    });

    // Building 4 — School for Advanced Studies
    m_buildings.push_back({
        "4", "Building 4", "School for Advanced Studies",
        { { { 1058.0f, 1104.0f, 68.0f, 108.0f }, false, false } },
        mdcBlue, mdcAccent, { 1092.0f, 1158.0f }, false, false, false
    });

    // Building 5 — Public Safety (Rm 5118), Duplicating Center, Mailroom
    m_buildings.push_back({
        "5", "Building 5 — Public Safety", "Room 5118 & Mailroom",
        { { { 998.0f, 1254.0f, 132.0f, 110.0f }, false, false } },
        mdcDeepBlue, goldAccent, { 1064.0f, 1309.0f }, false, false, false
    });

    // Building 8 — Cafeteria, Bookstore, Honors College, Campus Admin
    m_buildings.push_back({
        "8", "Building 8", "Cafeteria, Bookstore & Honors College",
        { { { 1044.0f, 912.0f, 214.0f, 122.0f }, false, false } },
        mdcBlue, mdcAccent, { 1151.0f, 973.0f }, true, false, false
    });

    // Building G — Gymnasium, Athletics, SharkFit Recreation
    m_buildings.push_back({
        "G", "Building G — Gymnasium", "Athletics, SharkFit & Aquatic Center",
        { { { 1314.0f, 774.0f, 216.0f, 148.0f }, false, false } },
        mdcDeepBlue, { 255, 64, 196, 240 }, { 1422.0f, 848.0f }, true, false, false
    });

    // Building 6 — Architecture, Education, Social Sciences, McCarthy Hall
    m_buildings.push_back({
        "6", "Building 6", "Architecture, Education & McCarthy Hall",
        { { { 1180.0f, 1072.0f, 186.0f, 144.0f }, false, false } },
        mdcBlue, mdcAccent, { 1273.0f, 1144.0f }, true, false, false
    });

    // Building 100 — Starbucks & Student Life (Room 127)
    m_buildings.push_back({
        "100", "Building 100 — Starbucks", "Student Life (Rm 127) & Coffee",
        { { { 1244.0f, 1266.0f, 86.0f, 102.0f }, false, false } },
        mdcSlate, { 255, 22, 163, 74 }, { 1287.0f, 1317.0f }, false, true, false
    });

    // Building 3 — Science & Mathematics (Iconic Cross-Shaped Building!)
    m_buildings.push_back({
        "3", "Building 3 — Science & Math", "Science Labs & Mathematics",
        {
            { { 1168.0f, 1456.0f, 232.0f, 92.0f }, false, false },
            { { 1228.0f, 1412.0f, 112.0f, 176.0f }, false, false }
        },
        mdcDeepBlue, mdcAccent, { 1284.0f, 1502.0f }, true, false, false
    });

    // Building 9 — Engineering, Technology, Network Services, Dean of Students
    m_buildings.push_back({
        "9", "Building 9 — Engineering", "Technology & Dean of Students",
        { { { 1624.0f, 944.0f, 108.0f, 248.0f }, false, false } },
        mdcBlue, mdcAccent, { 1678.0f, 1068.0f }, true, false, false
    });

    // Building 2 — The Learning Commons (Library, Computer Courtyard, English, ACCESS)
    m_buildings.push_back({
        "2", "Building 2 — Learning Commons", "Library, Computer Courtyard & ACCESS",
        { { { 1404.0f, 1246.0f, 304.0f, 142.0f }, false, false } },
        mdcDeepBlue, goldAccent, { 1556.0f, 1317.0f }, true, false, false
    });

    // Building 1 — College Administrative Offices
    m_buildings.push_back({
        "1", "Building 1", "College Administrative Offices",
        { { { 1602.0f, 1446.0f, 114.0f, 106.0f }, false, false } },
        mdcBlue, mdcAccent, { 1659.0f, 1499.0f }, false, false, false
    });

    // Building R — Admissions & Registration, Student Support, School of Global Business
    m_buildings.push_back({
        "R", "Building R — Admissions", "Registration, Advising & Global Business",
        {
            { { 1784.0f, 928.0f, 198.0f, 72.0f }, false, false },
            { { 1872.0f, 906.0f, 82.0f, 24.0f }, false, false }
        },
        mdcDeepBlue, { 255, 92, 188, 248 }, { 1882.0f, 964.0f }, true, false, false
    });
}

void CampusMap::rebuildColliders() {
    m_colliders.clear();
    for (const auto& b : m_buildings) {
        for (const auto& p : b.parts) {
            m_colliders.push_back(p.rect);
        }
    }
    for (const auto& w : m_water) {
        // Inset slightly so rounded pond edges feel generous and fair
        RectF c = w.bounds;
        if (w.isOrganic) {
            c.x += 8.0f;
            c.y += 8.0f;
            c.w -= 16.0f;
            c.h -= 16.0f;
        }
        m_colliders.push_back(c);
    }
}

bool CampusMap::overlapsAnySolid(Vec2 pos, float margin) const {
    for (const auto& r : m_colliders) {
        if (pos.x >= r.x - margin && pos.x <= r.x + r.w + margin &&
            pos.y >= r.y - margin && pos.y <= r.y + r.h + margin) {
            return true;
        }
    }
    return false;
}

void CampusMap::buildTrees() {
    m_trees.clear();
    uint32_t seedCounter = 101;

    auto addTree = [&](float x, float y, float radius, TreeKind kind) {
        Vec2 p = { x, y };
        if (x < 45.0f || x > WORLD_W - 45.0f || y < 45.0f || y > WORLD_H - 95.0f) return;
        if (overlapsAnySolid(p, 12.0f)) return;

        // Avoid blocking center of roads
        for (const auto& seg : m_roads) {
            float halfW = seg.width * 0.5f + 12.0f;
            if (distPointToSegmentSq(p, seg.a, seg.b) < halfW * halfW) {
                return;
            }
        }
        // Avoid parking lot asphalt centers
        for (const auto& lot : m_lots) {
            if (lot.bounds.contains(x, y)) return;
        }
        // Avoid athletic field playing surfaces
        for (const auto& f : m_fields) {
            if (f.bounds.contains(x, y)) return;
        }

        uint32_t h = hashU32(seedCounter++);
        float phase = static_cast<float>(h % 628) * 0.01f;
        m_trees.push_back({ p, radius, kind, phase, h, false });
    };

    // 1. Dense Environmental Center nature preserve (NW forest around Lake & Bldg E!)
    const Vec2 preserveTrees[] = {
        { 148, 225 }, { 165, 290 }, { 142, 355 }, { 172, 425 }, { 146, 495 },
        { 170, 565 }, { 135, 625 }, { 195, 645 }, { 255, 650 }, { 315, 625 },
        { 102, 685 }, { 162, 700 }, { 215, 712 }, { 92, 752 }, { 142, 770 },
        { 360, 235 }, { 382, 285 }, { 366, 465 }, { 342, 535 }, { 310, 145 },
        { 255, 130 }, { 195, 158 }, { 118, 210 }, { 100, 440 }, { 96, 540 }
    };
    for (size_t i = 0; i < std::size(preserveTrees); ++i) {
        TreeKind k = (i % 5 == 0) ? TreeKind::PineCluster :
                     (i % 7 == 0) ? TreeKind::RoyalPalm : TreeKind::OakCanopy;
        addTree(preserveTrees[i].x, preserveTrees[i].y, 24.0f + (i % 4) * 5.0f, k);
    }

    // 2. Lush tree belt along North Perimeter Road (authentic to the MDC Kendall map!)
    for (float x = 510.0f; x <= 2120.0f; x += 62.0f) {
        if (x > 740.0f && x < 850.0f) continue; // Keep SW 112 Ave clear
        uint32_t h = hashU32(seedCounter++);
        float yNorth = (x < 1600.0f) ? 132.0f : (x < 1980.0f ? 96.0f : 112.0f);
        float jitterY = static_cast<float>((h % 28)) - 14.0f;
        TreeKind k = (h % 6 == 0) ? TreeKind::Poinciana :
                     (h % 4 == 0) ? TreeKind::RoyalPalm : TreeKind::OakCanopy;
        addTree(x, yNorth + jitterY, 22.0f + (h % 9), k);

        // Occasional tree just inside North Perimeter Rd
        if (h % 2 == 0) {
            float ySouth = (x < 1550.0f) ? 242.0f : 228.0f;
            addTree(x + 18.0f, ySouth + (h % 12), 20.0f + (h % 7),
                    (h % 3 == 0) ? TreeKind::RoyalPalm : TreeKind::OakCanopy);
        }
    }

    // 3. Northeast grove around Softball Diamond & East Perimeter curve
    const Vec2 neGrove[] = {
        { 1888, 242 }, { 1938, 264 }, { 1905, 310 }, { 1915, 375 }, { 1900, 440 },
        { 1940, 495 }, { 2120, 228 }, { 2180, 245 }, { 2055, 225 }, { 1845, 228 },
        { 1765, 232 }, { 1675, 238 }, { 1595, 248 }, { 1525, 242 }, { 2295, 260 }
    };
    for (size_t i = 0; i < std::size(neGrove); ++i) {
        addTree(neGrove[i].x, neGrove[i].y, 23.0f + (i % 4) * 4.0f,
                (i % 5 == 0) ? TreeKind::Poinciana : TreeKind::OakCanopy);
    }

    // 4. Palm boulevard along East Perimeter Road & SW 104 Street
    for (float y = 320.0f; y <= 1780.0f; y += 92.0f) {
        if (y > 1030.0f && y < 1140.0f) continue; // Keep SW 107 Ave exit open
        addTree(2305.0f, y, 22.0f, (static_cast<int>(y) % 184 == 0) ? TreeKind::RoyalPalm : TreeKind::OakCanopy);
    }
    for (float x = 260.0f; x <= 2160.0f; x += 115.0f) {
        if (x > 1445.0f && x < 1600.0f) continue; // Keep Main Entrance grand & clear
        addTree(x, 1796.0f, 19.0f, TreeKind::RoyalPalm);
    }

    // 5. Iconic Royal Palms framing the Main Entrance & South Lakes!
    const Vec2 southLakeTrees[] = {
        { 1468, 1762 }, { 1572, 1762 }, { 1468, 1680 }, { 1572, 1680 },
        { 1005, 1680 }, { 1005, 1748 }, { 1120, 1770 }, { 1245, 1770 },
        { 1385, 1720 }, { 1392, 1635 }, { 1650, 1770 }, { 1790, 1770 },
        { 1925, 1735 }, { 1930, 1645 }, { 1122, 1595 }, { 1425, 1520 }
    };
    for (size_t i = 0; i < std::size(southLakeTrees); ++i) {
        TreeKind k = (i < 4) ? TreeKind::RoyalPalm :
                     (i % 4 == 0) ? TreeKind::Poinciana : TreeKind::OakCanopy;
        addTree(southLakeTrees[i].x, southLakeTrees[i].y, 21.0f + (i % 3) * 4.0f, k);
    }

    // 6. Signature Royal Palms & Poinciana trees in the Central Campus (Fred Shaw Plaza, Bamboo Drive, Courtyard!)
    const Vec2 campusAccentTrees[] = {
        // Fred Shaw Plaza corners (Royal Palms!)
        { 1418, 1054 }, { 1582, 1054 }, { 1418, 1212 }, { 1582, 1212 },
        // Bamboo Drive palms
        { 515, 748 }, { 615, 748 }, { 715, 748 }, { 815, 748 }, { 915, 748 },
        { 535, 845 }, { 645, 845 },
        // Green courtyard between L, M, K, 4, 8, 6
        { 888, 1110 }, { 925, 1152 }, { 888, 1185 },
        { 1015, 1072 }, { 1158, 1055 }, { 1260, 1052 },
        { 1085, 855 }, { 1185, 855 }, { 1272, 855 },
        // Near Baseball & Soccer Fields
        { 515, 420 }, { 515, 520 }, { 515, 620 },
        { 595, 685 }, { 715, 685 }, { 835, 685 },
        { 910, 710 }, { 1030, 710 }, { 1160, 710 }, { 1280, 710 },
        // Near Bldg 9, R, and Racquet Sports
        { 1562, 815 }, { 1562, 912 }, { 1758, 868 }, { 1758, 965 },
        { 1955, 865 }, { 1762, 1410 }, { 1962, 1475 },
        // Near Lot 2 & M / West Perimeter
        { 642, 1065 }, { 642, 1165 }, { 642, 1275 }, { 642, 1345 },
        { 118, 1265 }, { 118, 1455 }, { 118, 1655 }
    };
    for (size_t i = 0; i < std::size(campusAccentTrees); ++i) {
        TreeKind k = TreeKind::RoyalPalm;
        if (i >= 11 && i % 3 == 1) k = TreeKind::OakCanopy;
        if (i == 13 || i == 25 || i == 33 || i == 39) k = TreeKind::Poinciana; // Vibrant Miami Royal Poincianas!
        addTree(campusAccentTrees[i].x, campusAccentTrees[i].y, 20.0f + (i % 4) * 3.0f, k);
    }

    // Sort trees by Y for clean 2.5D painter's overlap
    std::sort(m_trees.begin(), m_trees.end(), [](const TreeProp& a, const TreeProp& b) {
        return a.pos.y < b.pos.y;
    });
}

void CampusMap::buildPickupsAndDucks() {
    // Strategic Cafecito & Shark Water boost pickups along key campus corridors!
    m_pickups = {
        { { 1500.0f, 1132.0f }, false, 0.0f, "cafecito" }, // Center of Fred Shaw Plaza
        { { 770.0f, 795.0f },   false, 0.0f, "cafecito" }, // Bamboo Drive by Garage L
        { { 972.0f, 1235.0f },  false, 0.0f, "cafecito" }, // Courtyard between N, K, 5
        { { 1158.0f, 1234.0f }, false, 0.0f, "cafecito" }, // Walkway between 6, 4, 5, 100
        { { 1384.0f, 1388.0f }, false, 0.0f, "water" },    // Corner between 100, 3, and 2
        { { 1286.0f, 892.0f },  false, 0.0f, "water" },    // Breezeway between Bldg 8 & Bldg G
        { { 1560.0f, 710.0f },  false, 0.0f, "water" },    // Soccer Stadium / RS corner
        { { 1756.0f, 1082.0f }, false, 0.0f, "cafecito" }, // Bldg 9 / R roundabout
        { { 635.0f, 1520.0f },  false, 0.0f, "cafecito" }, // Lot 2 east exit
        { { 430.0f, 560.0f },   false, 0.0f, "water" },    // West Perimeter Rd toward Bldg E
        { { 1090.0f, 675.0f },  false, 0.0f, "water" },    // South edge of Soccer Fields
        { { 1545.0f, 1580.0f }, false, 0.0f, "cafecito" }  // Main Entrance approach
    };

    // Authentic MDC Kendall Muscovy Ducks!
    m_ducks = {
        { { 1448.0f, 470.0f },  { 1448.0f, 470.0f },  { 1.0f, 0.0f },  1.2f, 0.0f }, // Famous Soccer Stadium duck!
        { { 1160.0f, 1605.0f }, { 1160.0f, 1605.0f }, { -1.0f, 0.2f }, 2.0f, 1.1f }, // SW Lake shore duck 1
        { { 1240.0f, 1612.0f }, { 1240.0f, 1612.0f }, { 0.8f, -0.3f }, 0.7f, 2.4f }, // SW Lake shore duck 2
        { { 1710.0f, 1608.0f }, { 1710.0f, 1608.0f }, { 0.5f, 0.7f },  1.5f, 3.2f }, // SE Lake shore duck
        { { 355.0f, 455.0f },   { 355.0f, 455.0f },   { 0.2f, 1.0f },  1.8f, 4.1f }  // Environmental Center duck
    };
}

void CampusMap::resetRunEntities() {
    for (auto& p : m_pickups) {
        p.collected = false;
        p.respawnTimer = 0.0f;
    }
}

void CampusMap::updateAmbient(float dt, float elapsedSec) {
    for (auto& p : m_pickups) {
        if (p.collected) {
            p.respawnTimer -= dt;
            if (p.respawnTimer <= 0.0f) {
                p.collected = false;
            }
        }
    }

    for (size_t i = 0; i < m_ducks.size(); ++i) {
        auto& d = m_ducks[i];
        d.waddlePhase += dt * 7.0f;
        d.wanderTimer -= dt;
        if (d.wanderTimer <= 0.0f) {
            float angle = elapsedSec * 1.3f + static_cast<float>(i) * 2.1f;
            d.dir = { std::cos(angle), std::sin(angle) };
            d.wanderTimer = 1.8f + static_cast<float>(i % 3) * 0.7f;
        }
        Vec2 next = d.pos + d.dir * (18.0f * dt);
        Vec2 offset = next - d.home;
        if (offset.length() > 36.0f) {
            d.dir = (d.home - d.pos).normalized();
            next = d.pos + d.dir * (18.0f * dt);
        }
        if (!overlapsAnySolid(next, 10.0f)) {
            d.pos = next;
        }
    }
}

Vec2 CampusMap::resolveMovement(Vec2 /*currentPos*/, Vec2 desiredPos, float radius) const {
    Vec2 pos = desiredPos;

    // Clamp to campus boundaries
    pos.x = std::clamp(pos.x, radius + 24.0f, static_cast<float>(WORLD_W) - radius - 24.0f);
    pos.y = std::clamp(pos.y, radius + 24.0f, static_cast<float>(WORLD_H) - radius - 24.0f);

    // 2 solver iterations ensure rock-solid corner sliding even in tight breezeways
    for (int iter = 0; iter < 2; ++iter) {
        for (const auto& col : m_colliders) {
            pushCircleOutOfRect(pos, radius, col);
        }
    }

    pos.x = std::clamp(pos.x, radius + 24.0f, static_cast<float>(WORLD_W) - radius - 24.0f);
    pos.y = std::clamp(pos.y, radius + 24.0f, static_cast<float>(WORLD_H) - radius - 24.0f);
    return pos;
}

bool CampusMap::isPavedSurface(Vec2 pos) const {
    for (const auto& p : m_plazas) {
        if (p.bounds.contains(pos.x, pos.y)) return true;
    }
    for (const auto& s : m_sidewalks) {
        if (s.contains(pos.x, pos.y)) return true;
    }
    for (const auto& lot : m_lots) {
        if (lot.bounds.contains(pos.x, pos.y)) return true;
    }
    for (const auto& seg : m_roads) {
        float halfW = seg.width * 0.5f + 6.0f;
        if (distPointToSegmentSq(pos, seg.a, seg.b) <= halfW * halfW) {
            return true;
        }
    }
    return false;
}

std::string CampusMap::describeLocation(Vec2 pos) const {
    for (const auto& p : m_plazas) {
        if (!p.label.empty() && p.bounds.contains(pos.x, pos.y)) {
            return p.label;
        }
    }
    for (const auto& f : m_fields) {
        if (!f.label.empty() && f.bounds.contains(pos.x, pos.y)) {
            return f.label == "RS" ? "Racquet Sports Complex" : f.label;
        }
    }
    for (const auto& lot : m_lots) {
        if (lot.bounds.contains(pos.x, pos.y)) {
            return "Parking " + lot.label;
        }
    }

    // Nearest building within 165 px
    float bestDistSq = 165.0f * 165.0f;
    std::string nearest = "MDC Kendall Campus";
    for (const auto& b : m_buildings) {
        float dSq = (pos - b.labelPos).lengthSq();
        if (dSq < bestDistSq) {
            bestDistSq = dSq;
            nearest = "Near " + b.name;
        }
    }
    return nearest;
}

} // namespace kendall
