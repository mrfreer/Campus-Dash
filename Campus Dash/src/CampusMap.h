#pragma once

#include "Types.h"
#include <vector>

namespace kendall {

struct AthleticField {
    enum class Kind {
        Baseball,
        Softball,
        SoccerGrid,
        SoccerStadium,
        TennisCourtBank
    };
    Kind kind;
    RectF bounds;
    std::string label;
};

struct PlazaArea {
    RectF bounds;
    std::string label;
    bool hasMedallion = false;
};

class CampusMap {
public:
    CampusMap();

    const std::vector<Building>& buildings() const { return m_buildings; }
    const std::vector<WaterBody>& waterBodies() const { return m_water; }
    const std::vector<ParkingLot>& parkingLots() const { return m_lots; }
    const std::vector<RoadSegment>& roads() const { return m_roads; }
    const std::vector<RoadLabel>& roadLabels() const { return m_roadLabels; }
    const std::vector<RectF>& sidewalks() const { return m_sidewalks; }
    const std::vector<PlazaArea>& plazas() const { return m_plazas; }
    const std::vector<AthleticField>& fields() const { return m_fields; }
    const std::vector<TreeProp>& trees() const { return m_trees; }
    const std::vector<RectF>& solidColliders() const { return m_colliders; }

    std::vector<CampusPickup>& pickups() { return m_pickups; }
    const std::vector<CampusPickup>& pickups() const { return m_pickups; }

    std::vector<CampusDuck>& ducks() { return m_ducks; }
    const std::vector<CampusDuck>& ducks() const { return m_ducks; }

    // Smooth circle-vs-AABB movement resolution against buildings, water, and world bounds
    Vec2 resolveMovement(Vec2 currentPos, Vec2 desiredPos, float radius) const;

    // Returns true if position is on a road, sidewalk, plaza, or parking lot
    bool isPavedSurface(Vec2 pos) const;

    // Returns nearest building name/label if within range (for HUD location badge!)
    std::string describeLocation(Vec2 pos) const;

    // Reset pickups for a new timed run
    void resetRunEntities();

    // Update ambient ducks & pickup timers
    void updateAmbient(float dt, float elapsedSec);

private:
    void buildRoads();
    void buildParkingLots();
    void buildPlazasAndSidewalks();
    void buildAthleticFields();
    void buildWaterBodies();
    void buildBuildings();
    void buildTrees();
    void buildPickupsAndDucks();
    void rebuildColliders();

    bool overlapsAnySolid(Vec2 pos, float margin) const;

    std::vector<Building> m_buildings;
    std::vector<WaterBody> m_water;
    std::vector<ParkingLot> m_lots;
    std::vector<RoadSegment> m_roads;
    std::vector<RoadLabel> m_roadLabels;
    std::vector<RectF> m_sidewalks;
    std::vector<PlazaArea> m_plazas;
    std::vector<AthleticField> m_fields;
    std::vector<TreeProp> m_trees;
    std::vector<RectF> m_colliders;
    std::vector<CampusPickup> m_pickups;
    std::vector<CampusDuck> m_ducks;
};

} // namespace kendall
