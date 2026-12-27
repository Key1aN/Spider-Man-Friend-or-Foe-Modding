#pragma once

#include <cstdint>

enum class DebugCategory : uint8_t {
    Visuals,
    AiNavigation,
    Combat,
    Sidekick,
    BossWorld
};

enum class DebugValueType : uint8_t {
    Boolean,
    Integer,
    Float,
    Double
};

struct DebugFeature {
    const char* name;
    uintptr_t address;
    DebugCategory category;
    DebugValueType type;
    double minimum;
    double maximum;
    double step;
    bool experimental;
};

// Curated runtime values from the game's own string-backed debug/tuning
// registry.  The original Cheat Engine table's double addresses are the
// correct starts of their 8-byte values.
static const DebugFeature kDebugFeatures[] = {
    {"USE NEW COLLISION AVOIDANCE",       0x0058EA28, DebugCategory::AiNavigation, DebugValueType::Boolean, 0, 1, 1, false},
    {"AVOID NEARBY PHYSICS OBJECTS",      0x0058EA3C, DebugCategory::AiNavigation, DebugValueType::Boolean, 0, 1, 1, false},
    {"AVOID AVOIDABLES",                  0x0058EA50, DebugCategory::AiNavigation, DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW AVOIDABLES",                   0x0058EA64, DebugCategory::AiNavigation, DebugValueType::Boolean, 0, 1, 1, false},
    {"DISPLAY NAV INFO",                  0x0058EB04, DebugCategory::AiNavigation, DebugValueType::Boolean, 0, 1, 1, false},
    {"DISPLAY MINION PENS",               0x0058EB18, DebugCategory::AiNavigation, DebugValueType::Boolean, 0, 1, 1, false},
    {"OUTER FORCE STRENGTH",              0x0058EA78, DebugCategory::AiNavigation, DebugValueType::Float,   0, 100, 0.25, false},
    {"INNER FORCE STRENGTH",              0x0058EA8C, DebugCategory::AiNavigation, DebugValueType::Float,   0, 100, 0.25, false},
    {"INNER AVOIDANCE RADIUS",            0x0058EAA0, DebugCategory::AiNavigation, DebugValueType::Float,   0, 100, 0.25, false},
    {"OUTER AVOIDANCE RADIUS",            0x0058EAB4, DebugCategory::AiNavigation, DebugValueType::Float,   0, 100, 0.25, false},
    {"COLLISION AVOIDANCE RADIUS",        0x0058EAC8, DebugCategory::AiNavigation, DebugValueType::Float,   0, 100, 0.25, false},
    {"FLOCK RADIUS",                      0x0058EB2C, DebugCategory::AiNavigation, DebugValueType::Float,   0, 100, 0.25, false},
    {"DESIRED POSITION TOLERANCE",        0x0058EB40, DebugCategory::AiNavigation, DebugValueType::Float,   0, 100, 0.25, false},
    {"AVOIDANCE SCALE MAX",               0x0058EB54, DebugCategory::AiNavigation, DebugValueType::Float,   0, 20, 0.1, false},
    {"AVOIDANCE SCALE MIN",               0x0058EB68, DebugCategory::AiNavigation, DebugValueType::Float,   0, 20, 0.1, false},
    {"AVOIDANCE MAX DISTANCE",            0x0058EB7C, DebugCategory::AiNavigation, DebugValueType::Float,   0, 100, 0.25, false},
    {"AVOIDANCE MIN DISTANCE",            0x0058EB90, DebugCategory::AiNavigation, DebugValueType::Float,   0, 100, 0.25, false},
    {"SEEK POSITION SCALE",               0x0058EBA4, DebugCategory::AiNavigation, DebugValueType::Float,   0, 20, 0.1, false},
    {"ACCUMULATOR SCALE",                 0x0058EBB8, DebugCategory::AiNavigation, DebugValueType::Float,   0, 20, 0.1, false},
    {"STUCK MAX DISTANCE",                0x0058EC1C, DebugCategory::AiNavigation, DebugValueType::Float,   0, 100, 0.25, false},
    {"STUCK AVOIDANCE RADIUS",            0x0058EC30, DebugCategory::AiNavigation, DebugValueType::Float,   0, 100, 0.25, false},
    {"PLAYER SIDE HYSTERESIS",            0x0058EC44, DebugCategory::AiNavigation, DebugValueType::Float,   0, 100, 0.25, false},
    {"ATTACKABILITY CHECK DISTANCE",      0x0058EC54, DebugCategory::AiNavigation, DebugValueType::Double,  0, 100, 0.5, false},
    {"DEBUG NAVMESH INFINITE LOOPS",      0x0058EC6C, DebugCategory::AiNavigation, DebugValueType::Boolean, 0, 1, 1, false},
    {"PCS HAVE LIGHT REACTIONS",          0x0058EC98, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"PCS HAVE MEDIUM REACTIONS",         0x0058ECAC, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"GOOD GUYS HEALTH MULTIPLIER",       0x0058ECC0, DebugCategory::Combat,       DebugValueType::Float,   0, 10, 0.25, false},
    {"BAD GUYS HEALTH MULTIPLIER",        0x0058ECD4, DebugCategory::Combat,       DebugValueType::Float,   0, 10, 0.25, false},
    {"2P BOSS DAMAGE MULTIPLIER",         0x0058ECFC, DebugCategory::Combat,       DebugValueType::Float,   0, 10, 0.25, false},
    {"2P DAMAGE MULTIPLIER",              0x0058ED10, DebugCategory::Combat,       DebugValueType::Float,   0, 10, 0.25, false},
    {"DRAW CHARACTER POSITIONS",          0x0058ED24, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"ANIMATION NAMES",                   0x0058ED74, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"ANIMATION NAMES BELOW CHARACTER",   0x0058ED88, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW FACING VECTOR",                0x0058ED9C, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"RHINO PILLAR DISTANCE",             0x0058EDB0, DebugCategory::BossWorld,    DebugValueType::Float,   0, 100, 0.25, false},
    {"RHINO PILLAR MISS THRESHOLD",       0x0058EDC4, DebugCategory::BossWorld,    DebugValueType::Float,   0, 100, 0.25, false},
    {"RHINO ANGLE MISS THRESHOLD",        0x0058EDD8, DebugCategory::BossWorld,    DebugValueType::Float,   0, 180, 1, false},
    {"INVINCIBILITY TIME",                0x0058EDEC, DebugCategory::Combat,       DebugValueType::Float,   0, 60, 0.25, false},
    {"MEGA DAMAGE TIME",                  0x0058EE00, DebugCategory::Combat,       DebugValueType::Float,   0, 60, 0.25, false},
    {"MEGA DAMAGE MULTIPLIER",            0x0058EE10, DebugCategory::Combat,       DebugValueType::Double,  0, 100, 0.5, false},
    {"HEALTH REGEN AMOUNT",               0x0058EE28, DebugCategory::Combat,       DebugValueType::Float,   0, 100, 1, false},
    {"ENABLE INVINCIBLE POWERUP",         0x0058EE50, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"ENABLE DEATH BLOW POWERUP",         0x0058EE64, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"REGENERATION AMOUNT",               0x0058EE78, DebugCategory::Combat,       DebugValueType::Float,   0, 10, 0.1, false},
    {"DISPLAY KUNG FU",                   0x0058EE8C, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"KUNG FU ATTACK TYPE",               0x0058EEA0, DebugCategory::Combat,       DebugValueType::Integer, 0, 3, 1, false},
    {"DRAW WAYPOINTS",                    0x0058EF24, DebugCategory::AiNavigation, DebugValueType::Boolean, 0, 1, 1, false},
    {"PAUSE SIDEKICK",                    0x0058EF38, DebugCategory::Sidekick,     DebugValueType::Boolean, 0, 1, 1, false},
    {"PATH EDGE TO RENDER",               0x0058EF48, DebugCategory::AiNavigation, DebugValueType::Integer, -1, 255, 1, false},
    {"TIME TO DODGE",                     0x0058EF60, DebugCategory::Combat,       DebugValueType::Float,   0, 10, 0.1, false},
    {"TIME TO DODGE VARIANCE",            0x0058EF74, DebugCategory::Combat,       DebugValueType::Float,   0, 10, 0.1, false},
    {"DEBUG DRAW RADIUS",                 0x0058F014, DebugCategory::Visuals,      DebugValueType::Float,   0, 20, 0.25, false},
    {"DRAW GROUP DESCRIPTIONS",           0x0058F084, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"DEBUG RINGS TO DRAW",               0x0058F098, DebugCategory::Visuals,      DebugValueType::Integer, 0, 64, 1, false},
    {"SPIDEY TARGETABLE",                 0x0058F0C0, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"SIDEKICK TARGETABLE",               0x0058F0D4, DebugCategory::Sidekick,     DebugValueType::Boolean, 0, 1, 1, false},
    {"CHARACTER DAMAGE",                  0x0058F0E8, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW IMPACT BONES",                 0x0058F0FC, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"PRINT DAMAGE SOURCE",               0x0058F124, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"PRINT SPECIAL ABILITY SOURCE",      0x0058F138, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"CHARACTER HEALTH",                  0x0058F19C, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"TEST FLASHLIGHT",                   0x0058F1C4, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW FLASHLIGHT",                   0x0058F1D8, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"SIDEKICKS DO COOP MOVES",           0x0058F264, DebugCategory::Sidekick,     DebugValueType::Boolean, 0, 1, 1, false},
    {"PRINT GOOD GUYS",                   0x0058F278, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"PRINT BAD GUYS",                    0x0058F28C, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"CHARACTER NAMES",                   0x0058F2F0, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"LEDGE CONTROL ENABLED",             0x0058F390, DebugCategory::Sidekick,     DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW LEDGE CONTROL",                0x0058F3A4, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW LEDGE CLIMB TARGETS",          0x0058F3B8, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"ALL WEB ABILITIES ENABLED",         0x0058F50C, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"ALL WEB MODIFIERS ENABLED",         0x0058F520, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"SHOW COMBO POINTS",                 0x0058F660, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"DEBUG DRAW SPECIAL ABILITIES",      0x0058F688, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"RENDER SPECIAL ABILITIES",          0x0058F69C, DebugCategory::Visuals,      DebugValueType::Boolean, 0, 1, 1, false},
    {"PRINT MINION BEHAVIOUR",            0x00590510, DebugCategory::AiNavigation, DebugValueType::Boolean, 0, 1, 1, false},
    {"PRINT AI STATE INFO",               0x00590570, DebugCategory::AiNavigation, DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW NAVMESH ADJACENCY",            0x005906B4, DebugCategory::AiNavigation, DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW NAVMESH BOUNDARIES",           0x005906C8, DebugCategory::AiNavigation, DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW NAVMESH",                      0x00590704, DebugCategory::AiNavigation, DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW NAVMESH ON TOP",               0x0059072C, DebugCategory::AiNavigation, DebugValueType::Boolean, 0, 1, 1, false},
    {"PRINT SIDEKICK BEHAVIOUR",          0x00590844, DebugCategory::Sidekick,     DebugValueType::Boolean, 0, 1, 1, false},
    {"PRINT SIDEKICK ATTACK TYPE",        0x00590858, DebugCategory::Sidekick,     DebugValueType::Boolean, 0, 1, 1, false},
    {"RENDER CURRENT TARGET",             0x0059086C, DebugCategory::Sidekick,     DebugValueType::Boolean, 0, 1, 1, false},
    {"SIDEKICK SET POSITION",             0x00590B64, DebugCategory::Sidekick,     DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW ATTACK BONES",                 0x00590B8C, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW PREDICTED ATTACK",             0x00590BA0, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW SEEK TARGETS",                 0x00590BB4, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW ATTACK TARGETS",               0x00590BC8, DebugCategory::Combat,       DebugValueType::Boolean, 0, 1, 1, false},
    {"ENABLE SCENARIOS",                  0x00591AC8, DebugCategory::BossWorld,    DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW NEARBY PHYSICS OBJECTS",       0x00591B08, DebugCategory::BossWorld,    DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW ON HEAD",                      0x00591EE8, DebugCategory::BossWorld,    DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW EDGES",                        0x00591EFC, DebugCategory::BossWorld,    DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW NORMALS",                      0x00591F10, DebugCategory::BossWorld,    DebugValueType::Boolean, 0, 1, 1, false},
    {"SHOW BOSS LOCATORS",                0x00591F58, DebugCategory::BossWorld,    DebugValueType::Boolean, 0, 1, 1, false},
    {"BOSS BEHAVIOUR ON",                 0x00592020, DebugCategory::BossWorld,    DebugValueType::Boolean, 0, 1, 1, false},
    {"DRAW ACTIVE ACTIONS",               0x00592034, DebugCategory::BossWorld,    DebugValueType::Boolean, 0, 1, 1, false},
    {"USE CURRENT ACTION LEVEL",          0x00592048, DebugCategory::BossWorld,    DebugValueType::Boolean, 0, 1, 1, false},
    {"CURRENT ACTION LEVEL",              0x0059205C, DebugCategory::BossWorld,    DebugValueType::Integer, 0, 10, 1, false},
    {"SHOW GLIDER EFFECT STATE",          0x005921B0, DebugCategory::BossWorld,    DebugValueType::Boolean, 0, 1, 1, false},
};

static constexpr int kDebugFeatureCount = static_cast<int>(sizeof(kDebugFeatures) / sizeof(kDebugFeatures[0]));
