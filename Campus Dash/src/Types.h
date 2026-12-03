#pragma once

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace kendall {

constexpr int WORLD_W = 2400;
constexpr int WORLD_H = 1920;
constexpr int DEFAULT_WIN_W = 1280;
constexpr int DEFAULT_WIN_H = 760;

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;

    Vec2 operator+(const Vec2& o) const { return { x + o.x, y + o.y }; }
    Vec2 operator-(const Vec2& o) const { return { x - o.x, y - o.y }; }
    Vec2 operator*(float s) const { return { x * s, y * s }; }
    Vec2& operator+=(const Vec2& o) { x += o.x; y += o.y; return *this; }

    float lengthSq() const { return x * x + y * y; }
    float length() const { return std::sqrt(lengthSq()); }
    Vec2 normalized() const {
        float l = length();
        if (l < 1e-5f) return { 0.0f, 0.0f };
        return { x / l, y / l };
    }
};

struct RectF {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;

    float right() const { return x + w; }
    float bottom() const { return y + h; }
    Vec2 center() const { return { x + w * 0.5f, y + h * 0.5f }; }

    bool contains(float px, float py) const {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }
};

struct ColorARGB {
    uint8_t a = 255;
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
};

enum class TreeKind {
    RoyalPalm,
    OakCanopy,
    Poinciana,   // Bright Miami red-orange flowering tree!
    PineCluster,
    HedgeBush
};

struct TreeProp {
    Vec2 pos;
    float radius = 24.0f;
    TreeKind kind = TreeKind::OakCanopy;
    float phase = 0.0f;     // Wind sway phase
    uint32_t seed = 0;
    bool solidTrunk = false; // Tiny optional trunk obstacle only for huge palms if desired
};

struct BuildingPart {
    RectF rect;
    bool isAwning = false;
    bool isGarageRoof = false;
};

struct Building {
    std::string code;          // e.g. "2", "3", "100", "G", "L", "R", "E"
    std::string name;          // e.g. "The Learning Commons"
    std::string subtitle;      // e.g. "Library & Computer Courtyard"
    std::vector<BuildingPart> parts;
    ColorARGB roofColor;
    ColorARGB accentColor;
    Vec2 labelPos;
    bool hasSkylights = false;
    bool hasStarbucksAccent = false;
    bool isNursery = false;
};

struct WaterBody {
    std::string name;
    RectF bounds;
    bool isPool = false;
    bool isOrganic = true;
    float cornerRadius = 28.0f;
};

struct ParkingLot {
    std::string label;   // e.g. "LOT 2"
    RectF bounds;
    bool isEmployee = false;
    bool verticalStalls = false;
};

struct RoadSegment {
    Vec2 a;
    Vec2 b;
    float width = 44.0f;
    bool hasCenterLine = true;
};

struct RoadLabel {
    std::string text;
    Vec2 pos;
    float angleDeg = 0.0f;
};

struct CampusPickup {
    Vec2 pos;
    bool collected = false;
    float respawnTimer = 0.0f;
    std::string kind; // "cafecito" or "water"
};

struct CampusDuck {
    Vec2 home;
    Vec2 pos;
    Vec2 dir;
    float wanderTimer = 0.0f;
    float waddlePhase = 0.0f;
};

struct CharacterDef {
    int id = 0;
    std::string name;
    std::string nickname;
    std::string major;
    std::string homeBuilding;
    std::string backstory;
    std::string perkText;

    // Subtle distinct gameplay traits (all balanced to be fun and competitive!)
    float baseSpeed = 230.0f;       // px/sec jogging
    float sprintMult = 1.48f;       // sprint multiplier
    float maxStamina = 100.0f;
    float staminaDrain = 36.0f;     // per sec while sprinting
    float staminaRegen = 26.0f;     // per sec while not sprinting
    float grassPenalty = 0.88f;     // speed multiplier on grass
    float boostDuration = 2.6f;     // cafecito pickup boost duration

    // Visual styling
    ColorARGB shirtColor;
    ColorARGB accentColor;
    ColorARGB hairColor;
    ColorARGB skinColor;
    ColorARGB backpackColor;
    std::string propType; // "cafecito", "headband", "tube", "camera"
};

struct TripDef {
    int id = 0;
    std::string title;
    std::string fromName;
    std::string toName;
    std::string story;
    std::string tip;
    Vec2 startPos;
    Vec2 goalPos;
    float goalRadius = 56.0f;
    float goldTime = 15.0f;
    float silverTime = 20.0f;
    float bronzeTime = 27.0f;
};

enum class MedalRank {
    None,
    Bronze,
    Silver,
    Gold
};

struct TripRecord {
    bool hasScore = false;
    float bestTime = 0.0f;
    int bestCharId = 0;
    std::string bestCharName;
    int completions = 0;
};

struct DustParticle {
    Vec2 pos;
    Vec2 vel;
    float life = 0.0f;
    float maxLife = 0.4f;
    float size = 5.0f;
    ColorARGB color;
};

struct ConfettiParticle {
    Vec2 pos;
    Vec2 vel;
    float life = 0.0f;
    float size = 7.0f;
    float angle = 0.0f;
    float spin = 0.0f;
    ColorARGB color;
};

enum class GameState {
    Title,
    CharacterSelect,
    TripSelect,
    Countdown,
    Playing,
    Paused,
    Finished
};

inline std::vector<CharacterDef> createCharacters() {
    std::vector<CharacterDef> chars;

    // 1. Mateo "Cafecito" Morales
    chars.push_back({
        0,
        "Mateo Morales",
        "\"Cafecito\"",
        "Computer Science & Engineering",
        "Building 9",
        "Lives in the Bldg 9 labs and runs on 80% Cuban colada from Bldg 100 Starbucks and 20% campus Wi-Fi. Somehow always parks in the far corner of Lot 2 ten minutes after class starts.",
        "Rapid Stamina Recovery + Extra Cafecito Boost",
        178.0f, 1.48f, 100.0f, 34.0f, 34.0f, 0.87f, 3.4f,
        { 255, 22, 74, 154 },   // MDC Navy hoodie
        { 255, 245, 198, 66 },  // Gold hoodie strings
        { 255, 42, 30, 24 },    // Dark brown hair
        { 255, 226, 178, 138 }, // Warm skin
        { 255, 55, 65, 81 },    // Laptop backpack
        "cafecito"
    });

    // 2. Sofia "Shark Sprinter" Delgado
    chars.push_back({
        1,
        "Sofia Delgado",
        "\"Shark Sprinter\"",
        "Sports Medicine & Athletics",
        "Building G",
        "Varsity MDC Shark athlete who treats every walk across Fred Shaw Plaza like a 400m final. Knows every grass shortcut between the Aquatic Center and Building 3.",
        "Highest Top Sprint Speed + Grass Runner",
        174.0f, 1.58f, 96.0f, 39.0f, 27.0f, 0.96f, 2.5f,
        { 255, 0, 138, 216 },   // Bright MDC Shark Blue jersey
        { 255, 255, 255, 255 }, // White athletic stripes
        { 255, 32, 22, 18 },    // Ponytail dark hair
        { 255, 212, 160, 120 }, // Tan Miami skin
        { 255, 18, 46, 94 },    // Gym drawstring bag
        "headband"
    });

    // 3. Devon "Makerspace" Brooks
    chars.push_back({
        2,
        "Devon Brooks",
        "\"Makerspace\"",
        "Architecture & Robotics",
        "Building N / 6",
        "Always hauling a fresh 3D-printed prototype from Building N Makerspace to Building 6 studio five minutes before critique. Built his own campus GPS... that only works outdoors.",
        "Huge Stamina Tank + Long-Distance Endurance",
        173.0f, 1.47f, 136.0f, 29.0f, 25.0f, 0.89f, 2.7f,
        { 255, 232, 114, 34 },  // Maker safety orange tee
        { 255, 245, 236, 200 }, // Cream collar/trim
        { 255, 28, 24, 24 },    // Short coiled black hair
        { 255, 138, 92, 62 },   // Deep brown skin
        { 255, 48, 122, 118 },  // Blueprint tube + pack
        "tube"
    });

    // 4. Camila "The Reporter" Vega
    chars.push_back({
        3,
        "Camila Vega",
        "\"The Reporter\"",
        "Journalism & Honors College",
        "Building M / 8",
        "Star writer for The Reporter in Bldg M and Honors scholar in Bldg 8. Always chasing breaking Kendall scoops—from Environmental Center turtles to Bookstore textbook drops.",
        "Fastest Base Jog Speed + Nimble Stride",
        190.0f, 1.44f, 108.0f, 35.0f, 29.0f, 0.91f, 2.8f,
        { 255, 16, 152, 142 },  // Vibrant tropical teal jacket
        { 255, 252, 116, 136 }, // Coral press lanyard
        { 255, 92, 46, 26 },    // Auburn wavy hair
        { 255, 238, 198, 166 }, // Light warm skin
        { 255, 146, 92, 48 },   // Messenger camera bag
        "camera"
    });

    return chars;
}

inline std::vector<TripDef> createTrips() {
    std::vector<TripDef> trips;

    // 1. Lot 2 -> Building 100 (Starbucks / Student Life)
    trips.push_back({
        0,
        "The Cafecito Emergency",
        "Parking Lot 2 (SW Corner)",
        "Building 100 (Starbucks / Student Life)",
        "You finally found a parking spot in the far corner of Lot 2 and your 8:00 AM exam starts in minutes. You NEED a Cuban colada from Building 100 Starbucks before your brain shuts down!",
        "Cut northeast past Building M and Public Safety (Bldg 5)!",
        { 360.0f, 1690.0f },
        { 1288.0f, 1235.0f },
        58.0f,
        5.8f, 7.6f, 10.5f
    });

    // 2. Parking Garage L -> Building 3 (Science & Math)
    trips.push_back({
        1,
        "Finals Week Calculator Dash",
        "Building L (Parking Garage)",
        "Building 3 (Science & Math)",
        "You left your graphing calculator in the car on Level 4 of Parking Garage L! Sprint past the Makerspace and Public Safety back to Building 3 before the calculus professor locks the door!",
        "Thread the breezeway between Building 5 and Building 100!",
        { 835.0f, 1072.0f },
        { 1285.0f, 1608.0f },
        58.0f,
        4.6f, 6.2f, 8.8f
    });

    // 3. Building M (The Reporter) -> Soccer Stadium
    trips.push_back({
        2,
        "Breaking Scoop: Duck on the Pitch!",
        "Building M (The Reporter)",
        "Soccer Stadium (Midfield)",
        "Hot tip into The Reporter newsroom: a very confident Muscovy duck is refusing to leave midfield at the Soccer Stadium! Grab your camera and sprint north for the front-page photo!",
        "Race up past Parking Garage L, across Bamboo Drive, and across the Soccer Fields!",
        { 662.0f, 1280.0f },
        { 1448.0f, 470.0f },
        64.0f,
        6.6f, 8.6f, 11.8f
    });

    // 4. Building 6 (Architecture) -> Building N (Makerspace)
    trips.push_back({
        3,
        "3D Printer Spaghetti Meltdown",
        "Building 6 (Architecture Studio)",
        "Building N (Makerspace)",
        "Your lab partner just texted: your 6-hour architectural scale model in the Makerspace is printing pure plastic spaghetti! Bolt from Building 6 to Building N and hit CANCEL!",
        "Quick technical dash! Watch the corners around Building 4 and Building K.",
        { 1388.0f, 1138.0f },
        { 915.0f, 1392.0f },
        54.0f,
        3.5f, 4.8f, 6.8f
    });

    // 5. Building 2 (Learning Commons) -> Building R (Admissions & Registration)
    trips.push_back({
        4,
        "Last-Minute Drop/Add Sprint",
        "Building 2 (Learning Commons)",
        "Building R (Admissions & Registration)",
        "Waitlist alert! One seat just opened in the highest-rated professor's class, and Advising in Building R closes at 4:30 PM! Tear across Fred Shaw Plaza and don't look back!",
        "Diagonal sprint through Fred Shaw Plaza and around the north side of Building 9!",
        { 1465.0f, 1418.0f },
        { 1885.0f, 1025.0f },
        58.0f,
        4.4f, 6.0f, 8.5f
    });

    // 6. Building 8 (Honors / Cafeteria) -> Building E (Environmental Center)
    trips.push_back({
        5,
        "Environmental Center Trail Rescue",
        "Building 8 (Honors / Cafeteria)",
        "Building E (Environmental Center)",
        "Earth Ethics club forgot the nature trail maps in Building 8 and the lakeside tour starts NOW! Sprint down Bamboo Drive, skirt the Baseball Diamond, and reach Building E!",
        "Follow Bamboo Drive west, then cut north along West Perimeter Road!",
        { 1150.0f, 882.0f },
        { 368.0f, 392.0f },
        60.0f,
        5.9f, 7.8f, 10.8f
    });

    // 7. Building G (Aquatic Center) -> Building 5 (Public Safety Rm 5118)
    trips.push_back({
        6,
        "Lost SharkCard Recovery",
        "Building G (Gym & Aquatic Center)",
        "Building 5 (Public Safety, Rm 5118)",
        "Good news: someone turned your lost SharkCard ID in to Public Safety Room 5118! Bolt from the Aquatic Center past Building 8 and Building 4 to grab it before your lab!",
        "Squeeze between Building 8 and Building 6 for the tightest racing line!",
        { 1490.0f, 940.0f },
        { 1065.0f, 1395.0f },
        56.0f,
        4.3f, 5.8f, 8.2f
    });

    // 8. Softball Diamond / Lot 7 (NE) -> Main Entrance (SW 104 St)
    trips.push_back({
        7,
        "The Grand Kendall Gauntlet",
        "Softball Diamond / Lot 7 (NE)",
        "Main Entrance (SW 104 Street)",
        "Your ride just pulled up at the SW 104 Street Main Entrance right as softball practice wrapped in the far northeast corner! Cross the ENTIRE MDC Kendall campus at record speed!",
        "Grab the Cafecito boosts near Racquet Sports and Fred Shaw Plaza!",
        { 1860.0f, 360.0f },
        { 1520.0f, 1805.0f },
        68.0f,
        8.6f, 11.2f, 15.0f
    });

    return trips;
}

inline MedalRank evaluateMedal(const TripDef& trip, float seconds) {
    if (seconds <= trip.goldTime) return MedalRank::Gold;
    if (seconds <= trip.silverTime) return MedalRank::Silver;
    if (seconds <= trip.bronzeTime) return MedalRank::Bronze;
    return MedalRank::None;
}

} // namespace kendall
