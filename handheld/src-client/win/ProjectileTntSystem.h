#pragma once

#include <vector>
#include <cmath>
#include <algorithm>
#include <glad/glad.h>
#include "common/client/gui/GuiComponent.h"
#include "common/client/game/WorldLighting.h"
#include "world/item/ItemInstance.h"
#include "world/phys/Vec3.h"
#include "world/phys/AABB.h"
#include "world/level/BlockSource.h"
#include "world/level/block/Block.h"
#include "SoundEngine.h"
#include "ParticleSystem.h"

namespace ProjectileTntSystem {

struct ArrowEntity {
    float x, y, z;
    float vx, vy, vz;
    float yaw = 0.0f;
    float pitch = 0.0f;
    int damage = 4;
    bool fromPlayer = true;
    bool inGround = false;
    float age = 0.0f;
    int potionAux = 0;
    int punchLevel = 0;
    bool flaming = false;
    bool infinite = false;
};

inline void updateArrowOrientation(ArrowEntity& a) {
    float horiz = std::sqrt(a.vx * a.vx + a.vz * a.vz);
    if (horiz > 0.0001f || std::abs(a.vy) > 0.0001f) {
        constexpr float radToDeg = 180.0f / 3.14159265f;
        a.yaw = std::atan2(a.vx, a.vz) * radToDeg;
        a.pitch = std::atan2(a.vy, horiz) * radToDeg;
    }
}

enum class ThrownType {
    Snowball,
    Egg,
    EnderPearl,
    EyeOfEnder,
    SplashPotion,
    LingeringPotion,
    ExpBottle,
    LargeFireball,
    SmallFireball,
    ShulkerBullet,
    WitherSkull,
    DragonFireball
};

struct AreaEffectCloudEntity {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float radius = 3.0f;
    float minRadius = 0.5f;
    float age = 0.0f;
    float duration = 30.0f;
    float applyAccum = 0.0f;
    int potionAux = 0;
    bool fromPlayer = true;
    bool isDragonBreath = false;
};

struct FishingHookState {
    bool active = false;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float vx = 0.0f, vy = 0.0f, vz = 0.0f;
    float age = 0.0f;
    float biteTimer = 0.0f;
    float biteWindow = 0.0f;
    float fishAngle = 0.0f;
    float splashAccum = 0.0f;
    float wakeAccum = 0.0f;
    int lureTicks = 0;
    bool wasInWater = false;
    bool inWater = false;
    bool biting = false;
    int hookedMobId = 0;
};

struct EndCrystalEntity {
    int id = 1;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float age = 0.0f;
    AABB bb;
};

struct ThrownProjectileEntity {
    ThrownType type = ThrownType::Snowball;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float vx = 0.0f, vy = 0.0f, vz = 0.0f; // blocks/sec (MCPE b/tick * 20)
    float gravity = 12.0f;                 // b/s^2 (MCPE b/tick^2 * 400)
    float airDrag = 0.99f;                 // per 20Hz tick
    float waterDrag = 0.60f;               // per 20Hz tick
    int auxValue = 0;                      // potion auxValue
    bool fromPlayer = true;
    float age = 0.0f;
    float targetX = 0.0f, targetY = 0.0f, targetZ = 0.0f;
    bool hasTarget = false;
    bool surviveAfterDeath = true;
    float targetPosX = 0.0f, targetPosY = 0.0f, targetPosZ = 0.0f;
    int homingAxis = 0;      // 0=X, 1=Y, 2=Z
    int homingSteps = 0;     // 10..20 ticks until next axis choice
    float spinAngle = 0.0f;
    bool targetsPlayer = true;
    int targetMobId = -1;
    bool isDangerous = false;
};

struct PrimedTntEntity {
    float x, y, z;
    float vx, vy, vz;
    float fuse = 4.0f;
    bool onGround = false;
    float smokeAccum = 0.0f;
};

inline std::vector<ArrowEntity>& getArrows() {
    static std::vector<ArrowEntity> arrows;
    return arrows;
}

inline std::vector<ThrownProjectileEntity>& getThrownProjectiles() {
    static std::vector<ThrownProjectileEntity> thrown;
    return thrown;
}

inline std::vector<PrimedTntEntity>& getTnts() {
    static std::vector<PrimedTntEntity> tnts;
    return tnts;
}

inline std::vector<AreaEffectCloudEntity>& getAreaEffectClouds() {
    static std::vector<AreaEffectCloudEntity> clouds;
    return clouds;
}

inline FishingHookState& getFishingHook() {
    static FishingHookState hook;
    return hook;
}

inline std::vector<EndCrystalEntity>& getEndCrystals() {
    static std::vector<EndCrystalEntity> crystals;
    return crystals;
}

inline int& getNextCrystalId() {
    static int nextId = 1;
    return nextId;
}

inline void clear() {
    getArrows().clear();
    getThrownProjectiles().clear();
    getTnts().clear();
    getAreaEffectClouds().clear();
    getEndCrystals().clear();
    getFishingHook() = FishingHookState{};
    getNextCrystalId() = 1;
}

inline const char* getThrownTexturePath(ThrownType type) {
    switch (type) {
    case ThrownType::Snowball:        return "textures/items/snowball.png";
    case ThrownType::Egg:             return "textures/items/egg.png";
    case ThrownType::EnderPearl:      return "textures/items/ender_pearl.png";
    case ThrownType::EyeOfEnder:      return "textures/items/ender_eye.png";
    case ThrownType::SplashPotion:    return "textures/items/potion_bottle_splash.png";
    case ThrownType::LingeringPotion: return "textures/items/potion_bottle_lingering.png";
    case ThrownType::ExpBottle:       return "textures/items/experience_bottle.png";
    case ThrownType::LargeFireball:
    case ThrownType::SmallFireball:   return "textures/items/fireball.png";
    case ThrownType::ShulkerBullet:   return "textures/entity/shulker/spark.png";
    case ThrownType::WitherSkull:     return "textures/entity/wither_boss/wither.png";
    case ThrownType::DragonFireball:  return "textures/items/dragon_fireball.png";
    }
    return "textures/items/snowball.png";
}

inline void spawnWitherSkull(const Vec3& spawnPos, const Vec3& dir, bool isDangerous) {
    float len = dir.length();
    if (len < 0.0001f) return;
    ThrownProjectileEntity p;
    p.type = ThrownType::WitherSkull;
    p.x = spawnPos.x;
    p.y = spawnPos.y;
    p.z = spawnPos.z;
    p.gravity = 0.0f;
    p.airDrag = 1.00f;
    p.waterDrag = 1.00f;
    p.fromPlayer = false;
    p.age = 0.0f;
    p.isDangerous = isDangerous;
    const float speed = isDangerous ? 13.5f : 18.0f;
    p.vx = (dir.x / len) * speed;
    p.vy = (dir.y / len) * speed;
    p.vz = (dir.z / len) * speed;
    getThrownProjectiles().push_back(p);
}

inline void spawnDragonFireball(const Vec3& spawnPos, const Vec3& dir) {
    float len = dir.length();
    if (len < 0.0001f) return;
    ThrownProjectileEntity p;
    p.type = ThrownType::DragonFireball;
    p.x = spawnPos.x;
    p.y = spawnPos.y;
    p.z = spawnPos.z;
    p.gravity = 0.0f;
    p.airDrag = 1.00f;
    p.waterDrag = 1.00f;
    p.fromPlayer = false;
    p.age = 0.0f;
    constexpr float kDragonFireballSpeed = 22.0f;
    p.vx = (dir.x / len) * kDragonFireballSpeed;
    p.vy = (dir.y / len) * kDragonFireballSpeed;
    p.vz = (dir.z / len) * kDragonFireballSpeed;
    getThrownProjectiles().push_back(p);
}

inline void spawnShulkerBullet(const Vec3& spawnPos, int initialAxis, bool targetsPlayer, const Vec3& targetPos, int targetMobId = -1) {
    ThrownProjectileEntity p;
    p.type = ThrownType::ShulkerBullet;
    p.x = spawnPos.x;
    p.y = spawnPos.y;
    p.z = spawnPos.z;
    p.gravity = 0.0f;
    p.airDrag = 1.00f;
    p.waterDrag = 1.00f;
    p.fromPlayer = false;
    p.age = 0.0f;
    p.homingAxis = std::clamp(initialAxis, 0, 2);
    p.homingSteps = 10 + (std::rand() % 11);
    p.spinAngle = 0.0f;
    p.targetsPlayer = targetsPlayer;
    p.targetPosX = targetPos.x;
    p.targetPosY = targetPos.y;
    p.targetPosZ = targetPos.z;
    p.targetMobId = targetMobId;
    p.hasTarget = true;
    constexpr float kBulletSpeed = 3.0f; // 0.15 b/tick * 20
    p.vx = (p.homingAxis == 0) ? ((targetPos.x >= spawnPos.x) ? kBulletSpeed : -kBulletSpeed) : 0.0f;
    p.vy = (p.homingAxis == 1) ? ((targetPos.y >= spawnPos.y) ? kBulletSpeed : -kBulletSpeed) : 0.0f;
    p.vz = (p.homingAxis == 2) ? ((targetPos.z >= spawnPos.z) ? kBulletSpeed : -kBulletSpeed) : 0.0f;
    getThrownProjectiles().push_back(p);
}

inline void spawnEyeOfEnder(const Vec3& spawnPos, const BlockPos& strongholdPos) {
    ThrownProjectileEntity p;
    p.type = ThrownType::EyeOfEnder;
    p.x = spawnPos.x;
    p.y = spawnPos.y;
    p.z = spawnPos.z;
    p.gravity = 0.0f;
    p.airDrag = 1.00f;
    p.waterDrag = 1.00f;
    p.fromPlayer = true;
    p.age = 0.0f;
    p.hasTarget = true;
    p.surviveAfterDeath = (std::rand() % 5) != 0;

    const float shX = static_cast<float>(strongholdPos.x) + 0.5f;
    const float shY = static_cast<float>(strongholdPos.y);
    const float shZ = static_cast<float>(strongholdPos.z) + 0.5f;
    const float dx = shX - spawnPos.x;
    const float dz = shZ - spawnPos.z;
    const float dist = std::hypot(dx, dz);
    if (dist > 12.0f) {
        p.targetX = spawnPos.x + (dx / dist) * 12.0f;
        p.targetY = spawnPos.y + 8.0f;
        p.targetZ = spawnPos.z + (dz / dist) * 12.0f;
    } else {
        p.targetX = shX;
        p.targetY = shY;
        p.targetZ = shZ;
    }
    const float tx = p.targetX - spawnPos.x;
    const float ty = p.targetY - spawnPos.y;
    const float tz = p.targetZ - spawnPos.z;
    const float tlen = std::sqrt(tx * tx + ty * ty + tz * tz);
    if (tlen > 0.001f) {
        p.vx = (tx / tlen) * 4.5f;
        p.vy = (ty / tlen) * 4.5f;
        p.vz = (tz / tlen) * 4.5f;
    } else {
        p.vy = 2.0f;
    }
    getThrownProjectiles().push_back(p);
}

inline void spawnThrown(ThrownType type, const Vec3& pos, const Vec3& lookDir, float pitchDeg, float yawDeg, int auxValue = 0, bool fromPlayer = true) {
    ThrownProjectileEntity p;
    p.type = type;
    p.x = pos.x;
    p.y = pos.y;
    p.z = pos.z;
    p.auxValue = auxValue;
    p.fromPlayer = fromPlayer;
    p.age = 0.0f;

    float speed = 30.0f;
    float angleOffset = 0.0f;
    switch (type) {
    case ThrownType::Snowball:
    case ThrownType::Egg:
        speed = 30.0f;
        p.gravity = 12.0f;
        p.airDrag = 0.99f;
        p.waterDrag = 0.60f;
        angleOffset = 0.0f;
        break;
    case ThrownType::EnderPearl:
        speed = 30.0f;
        p.gravity = 10.0f;
        p.airDrag = 1.00f;
        p.waterDrag = 1.00f;
        angleOffset = 0.0f;
        break;
    case ThrownType::EyeOfEnder:
        speed = 10.0f;
        p.gravity = -1.2f;
        p.airDrag = 0.995f;
        p.waterDrag = 0.995f;
        angleOffset = 0.0f;
        break;
    case ThrownType::SplashPotion:
        speed = fromPlayer ? 10.0f : 15.0f;
        p.gravity = 20.0f;
        p.airDrag = 0.99f;
        p.waterDrag = 0.60f;
        angleOffset = -20.0f;
        break;
    case ThrownType::LingeringPotion:
    case ThrownType::ExpBottle:
        speed = 10.0f;
        p.gravity = 20.0f;
        p.airDrag = 0.99f;
        p.waterDrag = 0.60f;
        angleOffset = -20.0f;
        break;
    case ThrownType::LargeFireball:
        speed = 20.0f;
        p.gravity = 0.0f;
        p.airDrag = 1.00f;
        p.waterDrag = 1.00f;
        angleOffset = 0.0f;
        break;
    case ThrownType::SmallFireball:
        speed = 24.0f;
        p.gravity = 0.0f;
        p.airDrag = 1.00f;
        p.waterDrag = 1.00f;
        angleOffset = 0.0f;
        break;
    }

    float dx = lookDir.x;
    float dy = lookDir.y;
    float dz = lookDir.z;
    if (angleOffset != 0.0f && fromPlayer) {
        constexpr float kDegToRad = 3.14159265f / 180.0f;
        float launchPitchRad = std::clamp(pitchDeg - angleOffset, -89.0f, 89.0f) * kDegToRad;
        float launchYawRad = yawDeg * kDegToRad;
        dx = std::cos(launchYawRad) * std::cos(launchPitchRad);
        dy = std::sin(launchPitchRad);
        dz = std::sin(launchYawRad) * std::cos(launchPitchRad);
    }
    float len = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (len < 0.0001f) return;
    p.vx = (dx / len) * speed;
    p.vy = (dy / len) * speed;
    p.vz = (dz / len) * speed;
    getThrownProjectiles().push_back(p);
}

inline void spawnArrow(const Vec3& pos, const Vec3& dir, float speed, int damage, bool fromPlayer,
                       int potionAux = 0, int punchLevel = 0, bool flaming = false, bool infinite = false) {
    float len = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
    if (len < 0.0001f) return;
    ArrowEntity a;
    a.x = pos.x;
    a.y = pos.y;
    a.z = pos.z;
    a.vx = (dir.x / len) * speed;
    a.vy = (dir.y / len) * speed;
    a.vz = (dir.z / len) * speed;
    updateArrowOrientation(a);
    a.damage = damage;
    a.fromPlayer = fromPlayer;
    a.inGround = false;
    a.age = 0.0f;
    a.potionAux = potionAux;
    a.punchLevel = punchLevel;
    a.flaming = flaming;
    a.infinite = infinite;
    getArrows().push_back(a);
}

inline void spawnAreaEffectCloud(float x, float y, float z, int potionAux, bool fromPlayer = true,
                                  bool isDragonBreath = false, float radius = 3.0f, float duration = 30.0f) {
    AreaEffectCloudEntity c;
    c.x = x; c.y = y; c.z = z;
    c.potionAux = potionAux;
    c.fromPlayer = fromPlayer;
    c.isDragonBreath = isDragonBreath;
    c.radius = radius;
    c.minRadius = isDragonBreath ? 1.5f : 0.5f;
    c.duration = duration;
    c.age = 0.0f;
    c.applyAccum = 0.5f;
    getAreaEffectClouds().push_back(c);
}

inline void spawnEndCrystal(float x, float y, float z) {
    EndCrystalEntity ec;
    ec.id = getNextCrystalId()++;
    ec.x = x; ec.y = y; ec.z = z;
    ec.age = static_cast<float>(std::rand() % 100);
    ec.bb.set(x - 1.0f, y, z - 1.0f, x + 1.0f, y + 2.0f, z + 1.0f);
    getEndCrystals().push_back(ec);
}

inline int raycastEndCrystal(const Vec3& origin, const Vec3& dir, float maxDist, float& outDist) {
    const auto& crystals = getEndCrystals();
    float bestT = maxDist;
    int bestIdx = -1;
    for (size_t i = 0; i < crystals.size(); ++i) {
        const AABB& b = crystals[i].bb;
        float tmin = 0.0f, tmax = bestT;
        for (int a = 0; a < 3; ++a) {
            float o = (a == 0) ? origin.x : (a == 1 ? origin.y : origin.z);
            float d = (a == 0) ? dir.x : (a == 1 ? dir.y : dir.z);
            float bmin = (a == 0) ? b.min.x : (a == 1 ? b.min.y : b.min.z);
            float bmax = (a == 0) ? b.max.x : (a == 1 ? b.max.y : b.max.z);
            if (std::abs(d) < 1e-6f) {
                if (o < bmin || o > bmax) { tmin = 1e9f; break; }
            } else {
                float inv = 1.0f / d;
                float t1 = (bmin - o) * inv;
                float t2 = (bmax - o) * inv;
                if (t1 > t2) std::swap(t1, t2);
                tmin = std::max(tmin, t1);
                tmax = std::min(tmax, t2);
                if (tmin > tmax) { tmin = 1e9f; break; }
            }
        }
        if (tmin < bestT && tmin >= 0.0f) {
            bestT = tmin;
            bestIdx = static_cast<int>(i);
        }
    }
    outDist = bestT;
    return bestIdx;
}

inline void drawCrystalBox(float x0, float y0, float z0, float x1, float y1, float z1,
                           int u, int v, int sizeX, int sizeY, int sizeZ,
                           float texW, float texH, float r, float g, float b, float a) {
    const float sx = static_cast<float>(sizeX);
    const float sy = static_cast<float>(sizeY);
    const float sz = static_cast<float>(sizeZ);
    const float fu = static_cast<float>(u);
    const float fv = static_cast<float>(v);
    auto q = [](float ax, float ay, float az, float bx, float by, float bz,
                float cx, float cy, float cz, float dx, float dy, float dz,
                float u0, float v0, float u1, float v1) {
        glTexCoord2f(u0, v0); glVertex3f(ax, ay, az);
        glTexCoord2f(u1, v0); glVertex3f(bx, by, bz);
        glTexCoord2f(u1, v1); glVertex3f(cx, cy, cz);
        glTexCoord2f(u0, v1); glVertex3f(dx, dy, dz);
    };
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    // +Y
    q(x0, y1, z0, x1, y1, z0, x1, y1, z1, x0, y1, z1,
      (fu + sz) / texW, fv / texH, (fu + sz + sx) / texW, (fv + sz) / texH);
    // -Y
    q(x0, y0, z1, x1, y0, z1, x1, y0, z0, x0, y0, z0,
      (fu + sz + sx) / texW, fv / texH, (fu + sz + sx + sx) / texW, (fv + sz) / texH);
    // -Z
    q(x1, y1, z0, x0, y1, z0, x0, y0, z0, x1, y0, z0,
      (fu + sz + sx + sz) / texW, (fv + sz) / texH, (fu + sz + sx + sz + sx) / texW, (fv + sz + sy) / texH);
    // +Z
    q(x0, y1, z1, x1, y1, z1, x1, y0, z1, x0, y0, z1,
      (fu + sz) / texW, (fv + sz) / texH, (fu + sz + sx) / texW, (fv + sz + sy) / texH);
    // -X
    q(x0, y1, z0, x0, y1, z1, x0, y0, z1, x0, y0, z0,
      fu / texW, (fv + sz) / texH, (fu + sz) / texW, (fv + sz + sy) / texH);
    // +X
    q(x1, y1, z1, x1, y1, z0, x1, y0, z0, x1, y0, z1,
      (fu + sz + sx) / texW, (fv + sz) / texH, (fu + sz + sx + sz) / texW, (fv + sz + sy) / texH);
    glEnd();
}

inline void renderEndCrystals(BlockSource& region, float sunFactor) {
    const auto& crystals = getEndCrystals();
    if (crystals.empty()) return;
    if (!GuiComponent::bindTexture("textures/entity/endercrystal/endercrystal.png")) return;
    glEnable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.1f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    const float s = 1.0f / 16.0f;
    for (const auto& ec : crystals) {
        float light = std::clamp(WorldLighting::sampleWorldBrightness(
            region, BlockPos(Math::floor(ec.x), Math::floor(ec.y + 0.5f), Math::floor(ec.z)), sunFactor), 0.5f, 1.0f);
        float bob = std::sin(ec.age * 2.5f) * 0.18f;
        float rot = ec.age * 60.0f;

        glPushMatrix();
        glTranslatef(ec.x, ec.y, ec.z);
        // Bedrock base (12x4x12 world units, 24x8x24 UV at (0, 32) in 128x64 texture)
        drawCrystalBox(-6.0f * s, 0.0f, -6.0f * s, 6.0f * s, 4.0f * s, 6.0f * s,
                       0, 32, 24, 8, 24, 128.0f, 64.0f, light, light, light, 1.0f);

        // Floating glass shells + magenta core
        glTranslatef(0.0f, 1.15f + bob, 0.0f);
        glRotatef(rot, 0.0f, 1.0f, 0.0f);
        glRotatef(60.0f, 0.7071f, 0.0f, 0.7071f);
        drawCrystalBox(-7.0f * s, -7.0f * s, -7.0f * s, 7.0f * s, 7.0f * s, 7.0f * s,
                       0, 0, 16, 16, 16, 128.0f, 64.0f, light, light, light, 0.9f);

        glRotatef(60.0f, 0.7071f, 0.0f, 0.7071f);
        glRotatef(rot, 0.0f, 1.0f, 0.0f);
        drawCrystalBox(-6.125f * s, -6.125f * s, -6.125f * s, 6.125f * s, 6.125f * s, 6.125f * s,
                       0, 0, 16, 16, 16, 128.0f, 64.0f, light, light, light, 0.9f);

        glRotatef(60.0f, 0.7071f, 0.0f, 0.7071f);
        glRotatef(rot, 0.0f, 1.0f, 0.0f);
        drawCrystalBox(-4.5f * s, -4.5f * s, -4.5f * s, 4.5f * s, 4.5f * s, 4.5f * s,
                       64, 0, 16, 16, 16, 128.0f, 64.0f, 1.0f, 1.0f, 1.0f, 1.0f);
        glPopMatrix();
    }

    glDisable(GL_ALPHA_TEST);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

inline void renderFishingHook(const Vec3& handPos, float yawDeg, float pitchDeg) {
    const auto& hook = getFishingHook();
    if (!hook.active) return;

    glDisable(GL_TEXTURE_2D);
    glColor4f(0.12f, 0.12f, 0.12f, 1.0f);
    glLineWidth(1.5f);
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i <= 12; ++i) {
        float t = static_cast<float>(i) / 12.0f;
        float lx = handPos.x + (hook.x - handPos.x) * t;
        float ly = handPos.y + (hook.y - handPos.y) * t - std::sin(t * 3.14159265f) * 0.25f;
        float lz = handPos.z + (hook.z - handPos.z) * t;
        glVertex3f(lx, ly, lz);
    }
    glEnd();
    glEnable(GL_TEXTURE_2D);

    if (GuiComponent::bindTexture("textures/particle/particles.png")) {
        constexpr float kDegToRad = 3.14159265f / 180.0f;
        float yaw = yawDeg * kDegToRad;
        float pitch = pitchDeg * kDegToRad;
        float rx = -std::sin(yaw), rz = std::cos(yaw);
        float ux = -std::cos(yaw) * std::sin(pitch), uy = std::cos(pitch), uz = -std::sin(yaw) * std::sin(pitch);
        float s = 0.25f;
        constexpr float u0 = 1.0f / 16.0f;
        constexpr float u1 = 2.0f / 16.0f;
        constexpr float v0 = 2.0f / 16.0f;
        constexpr float v1 = 3.0f / 16.0f;
        glEnable(GL_ALPHA_TEST);
        glAlphaFunc(GL_GREATER, 0.1f);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        glBegin(GL_QUADS);
        glTexCoord2f(u0, v1); glVertex3f(hook.x - (rx + ux) * s, hook.y - uy * s, hook.z - (rz + uz) * s);
        glTexCoord2f(u1, v1); glVertex3f(hook.x + (rx - ux) * s, hook.y - uy * s, hook.z + (rz - uz) * s);
        glTexCoord2f(u1, v0); glVertex3f(hook.x + (rx + ux) * s, hook.y + uy * s, hook.z + (rz + uz) * s);
        glTexCoord2f(u0, v0); glVertex3f(hook.x - (rx - ux) * s, hook.y + uy * s, hook.z - (rz - uz) * s);
        glEnd();
        glDisable(GL_ALPHA_TEST);
    }
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

inline void renderAreaEffectClouds() {
    const auto& clouds = getAreaEffectClouds();
    if (clouds.empty()) return;
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_CULL_FACE);

    for (const auto& c : clouds) {
        float curR = c.radius + (c.minRadius - c.radius) * std::clamp(c.age / c.duration, 0.0f, 1.0f);
        if (c.isDragonBreath) {
            glColor4f(0.86f, 0.0f, 0.94f, 0.45f);
        } else {
            glColor4f(0.62f, 0.28f, 0.85f, 0.35f);
        }
        glBegin(GL_TRIANGLE_FAN);
        glVertex3f(c.x, c.y + 0.04f, c.z);
        for (int k = 0; k <= 24; ++k) {
            float ang = static_cast<float>(k) * (6.2831853f / 24.0f);
            glVertex3f(c.x + std::cos(ang) * curR, c.y + 0.04f, c.z + std::sin(ang) * curR);
        }
        glEnd();
    }

    glEnable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glEnable(GL_TEXTURE_2D);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

inline PrimedTntEntity makePrimedTnt(float x, float y, float z, float fuseSec = 4.0f) {
    PrimedTntEntity t;
    t.x = x;
    t.y = y;
    t.z = z;
    // MCPE 1.0.2.1 PrimedTnt::PrimedTnt: horizontal speed 0.02 b/tick (0.4 b/s), vertical 0.20 b/tick (4.0 b/s), fuse 80 ticks (4.0s)
    float angle = ((std::rand() % 3600) / 3600.0f) * 6.2831853f;
    t.vx = -std::sin(angle) * 0.4f;
    t.vy = 4.0f;
    t.vz = -std::cos(angle) * 0.4f;
    t.fuse = fuseSec;
    t.onGround = false;
    t.smokeAccum = 0.0f;
    return t;
}

inline void spawnPrimedTnt(float x, float y, float z, float fuseSec = 4.0f) {
    getTnts().push_back(makePrimedTnt(x, y, z, fuseSec));
}

template <typename SeenFn>
inline void pushTntsFromExplosion(const Vec3& expPos, float radius, float srcRadius, int ignoreTntIndex, SeenFn&& getSeenPercent) {
    if (radius <= 0.0f) return;
    auto& tnts = getTnts();
    constexpr float tntRadius = 0.49f;
    constexpr float tntHalfW = 0.49f;
    constexpr float tntHeight = 0.98f;
    const float diameter = 2.0f * radius;
    for (size_t i = 0; i < tnts.size(); ++i) {
        if (static_cast<int>(i) == ignoreTntIndex) continue;
        PrimedTntEntity& t = tnts[i];
        float dx = t.x - expPos.x;
        float dy = (t.y + 0.49f) - expPos.y;
        float dz = t.z - expPos.z;
        float fullDist = std::sqrt(dx * dx + dy * dy + dz * dz);
        float distAdj = std::max(0.0f, fullDist - tntRadius - srcRadius);
        float distRatio = distAdj / diameter;
        if (distRatio > 1.0f || fullDist <= 0.0001f) continue;
        AABB tntBB(t.x - tntHalfW, t.y, t.z - tntHalfW, t.x + tntHalfW, t.y + tntHeight, t.z + tntHalfW);
        float seenPercent = getSeenPercent(tntBB);
        if (seenPercent <= 0.0f) continue;
        float impact = (1.0f - distRatio) * seenPercent;
        float invLen = 1.0f / fullDist;
        t.vx += dx * invLen * impact * 20.0f;
        t.vy += dy * invLen * impact * 20.0f;
        t.vz += dz * invLen * impact * 20.0f;
        if (t.vy > 0.1f) {
            t.onGround = false;
        }
    }
}

inline void pushTntsFromExplosion(const Vec3& expPos, float radius, float srcRadius, int ignoreTntIndex = -1) {
    pushTntsFromExplosion(expPos, radius, srcRadius, ignoreTntIndex, [](const AABB&) { return 1.0f; });
}

inline void renderArrows() {
    auto& arrows = getArrows();
    if (arrows.empty()) return;
    if (!GuiComponent::bindTexture("textures/entity/arrows.png")) return;
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.1f);
    glDisable(GL_CULL_FACE);
    for (const auto& a : arrows) {
        glPushMatrix();
        glTranslatef(a.x, a.y, a.z);
        glRotatef(a.yaw, 0.0f, 1.0f, 0.0f);
        glRotatef(-a.pitch, 1.0f, 0.0f, 0.0f);
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 0.0f);         glVertex3f(0.0f, -0.09f, -0.45f);
        glTexCoord2f(0.5f, 0.0f);         glVertex3f(0.0f, -0.09f,  0.45f);
        glTexCoord2f(0.5f, 5.0f / 32.0f); glVertex3f(0.0f,  0.09f,  0.45f);
        glTexCoord2f(0.0f, 5.0f / 32.0f); glVertex3f(0.0f,  0.09f, -0.45f);

        glTexCoord2f(0.0f, 0.0f);         glVertex3f(-0.09f, 0.0f, -0.45f);
        glTexCoord2f(0.5f, 0.0f);         glVertex3f(-0.09f, 0.0f,  0.45f);
        glTexCoord2f(0.5f, 5.0f / 32.0f); glVertex3f( 0.09f, 0.0f,  0.45f);
        glTexCoord2f(0.0f, 5.0f / 32.0f); glVertex3f( 0.09f, 0.0f, -0.45f);
        glEnd();
        glPopMatrix();
    }
    glDisable(GL_ALPHA_TEST);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

inline void renderThrownProjectiles(float yawDeg, float pitchDeg) {
    auto& thrown = getThrownProjectiles();
    if (thrown.empty()) return;

    constexpr float kDegToRad = 3.14159265f / 180.0f;
    float yaw = yawDeg * kDegToRad;
    float pitch = pitchDeg * kDegToRad;
    float rx = -std::sin(yaw);
    float ry = 0.0f;
    float rz = std::cos(yaw);
    float ux = -std::cos(yaw) * std::sin(pitch);
    float uy = std::cos(pitch);
    float uz = -std::sin(yaw) * std::sin(pitch);

    glEnable(GL_TEXTURE_2D);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.1f);
    glDisable(GL_CULL_FACE);

    for (const auto& p : thrown) {
        const char* tPath = getThrownTexturePath(p.type);
        if (p.type == ThrownType::WitherSkull && p.isDangerous) {
            tPath = "textures/entity/wither_boss/wither_invulnerable.png";
        }
        if (!GuiComponent::bindTexture(tPath)) continue;
        if (p.type == ThrownType::WitherSkull) {
            const float yawRad = std::atan2(p.vx, p.vz) * (180.0f / 3.14159265f);
            const float hLen = std::hypot(p.vx, p.vz);
            const float pitchRad = -std::atan2(p.vy, std::max(0.001f, hLen)) * (180.0f / 3.14159265f);
            glPushMatrix();
            glTranslatef(p.x, p.y, p.z);
            glRotatef(yawRad, 0.0f, 1.0f, 0.0f);
            glRotatef(pitchRad, 1.0f, 0.0f, 0.0f);
            drawCrystalBox(-0.25f, -0.25f, -0.25f, 0.25f, 0.25f, 0.25f,
                           0, 0, 8, 8, 8, 64.0f, 64.0f, 1.0f, 1.0f, 1.0f, 1.0f);
            glPopMatrix();
            continue;
        }
        if (p.type == ThrownType::ShulkerBullet) {
            auto drawSparkBox = [&](float halfExt, float alpha) {
                glColor4f(1.0f, 1.0f, 1.0f, alpha);
                constexpr float u0 = 0.0f, v0 = 0.0f;
                constexpr float uMid = 12.0f / 64.0f, vMid = 6.0f / 32.0f;
                const float s = halfExt;
                glBegin(GL_QUADS);
                glTexCoord2f(u0, vMid); glVertex3f(-s, -s,  s);
                glTexCoord2f(uMid, vMid); glVertex3f( s, -s,  s);
                glTexCoord2f(uMid, v0); glVertex3f( s,  s,  s);
                glTexCoord2f(u0, v0); glVertex3f(-s,  s,  s);

                glTexCoord2f(u0, vMid); glVertex3f( s, -s, -s);
                glTexCoord2f(uMid, vMid); glVertex3f(-s, -s, -s);
                glTexCoord2f(uMid, v0); glVertex3f(-s,  s, -s);
                glTexCoord2f(u0, v0); glVertex3f( s,  s, -s);

                glTexCoord2f(u0, vMid); glVertex3f(-s, -s, -s);
                glTexCoord2f(uMid, vMid); glVertex3f(-s, -s,  s);
                glTexCoord2f(uMid, v0); glVertex3f(-s,  s,  s);
                glTexCoord2f(u0, v0); glVertex3f(-s,  s, -s);

                glTexCoord2f(u0, vMid); glVertex3f( s, -s,  s);
                glTexCoord2f(uMid, vMid); glVertex3f( s, -s, -s);
                glTexCoord2f(uMid, v0); glVertex3f( s,  s, -s);
                glTexCoord2f(u0, v0); glVertex3f( s,  s,  s);

                glTexCoord2f(u0, vMid); glVertex3f(-s,  s,  s);
                glTexCoord2f(uMid, vMid); glVertex3f( s,  s,  s);
                glTexCoord2f(uMid, v0); glVertex3f( s,  s, -s);
                glTexCoord2f(u0, v0); glVertex3f(-s,  s, -s);

                glTexCoord2f(u0, vMid); glVertex3f(-s, -s, -s);
                glTexCoord2f(uMid, vMid); glVertex3f( s, -s, -s);
                glTexCoord2f(uMid, v0); glVertex3f( s, -s,  s);
                glTexCoord2f(u0, v0); glVertex3f(-s, -s,  s);
                glEnd();
            };
            glPushMatrix();
            glTranslatef(p.x, p.y, p.z);
            glPushMatrix();
            glRotatef(p.spinAngle * 1.0f, 1.0f, 0.0f, 0.0f);
            glRotatef(p.spinAngle * 0.7f, 0.0f, 1.0f, 0.0f);
            glRotatef(p.spinAngle * 0.5f, 0.0f, 0.0f, 1.0f);
            drawSparkBox(0.1875f, 1.0f);
            glPopMatrix();

            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glPushMatrix();
            glRotatef(-p.spinAngle * 0.8f, 1.0f, 0.0f, 0.0f);
            glRotatef( p.spinAngle * 1.1f, 0.0f, 1.0f, 0.0f);
            glRotatef(-p.spinAngle * 0.6f, 0.0f, 0.0f, 1.0f);
            drawSparkBox(0.24f, 0.55f);
            glPopMatrix();
            glDisable(GL_BLEND);
            glPopMatrix();
            continue;
        }
        float s = 0.25f;
        if (p.type == ThrownType::LargeFireball) s = 0.65f;
        else if (p.type == ThrownType::DragonFireball) s = 0.55f;
        else if (p.type == ThrownType::SmallFireball) s = 0.30f;
        glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        float x0 = p.x - (rx + ux) * s, y0 = p.y - (ry + uy) * s, z0 = p.z - (rz + uz) * s;
        float x1 = p.x + (rx - ux) * s, y1 = p.y + (ry - uy) * s, z1 = p.z + (rz - uz) * s;
        float x2 = p.x + (rx + ux) * s, y2 = p.y + (ry + uy) * s, z2 = p.z + (rz + uz) * s;
        float x3 = p.x - (rx - ux) * s, y3 = p.y - (ry - uy) * s, z3 = p.z - (rz - uz) * s;
        glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y0, z0);
        glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y1, z1);
        glTexCoord2f(1.0f, 0.0f); glVertex3f(x2, y2, z2);
        glTexCoord2f(0.0f, 0.0f); glVertex3f(x3, y3, z3);
        glEnd();
    }

    glDisable(GL_ALPHA_TEST);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

inline void renderTnts(BlockSource& region, float sunFactor) {
    auto& tnts = getTnts();
    if (tnts.empty() || !Block::mTNT) return;

    const ItemInstance tntItem(Block::mTNT->mID, 1, 0);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_CULL_FACE);

    for (const auto& t : tnts) {
        // MCPE 1.0.2.1 TntRenderer::render (0x0123c6cd)
        float ticksLeft = std::max(0.0f, t.fuse * 20.0f);
        float swell = 1.0f;
        if (ticksLeft < 10.0f) {
            float f = std::clamp(1.0f - ticksLeft / 10.0f, 0.0f, 1.0f);
            f = f * f;
            f = f * f;
            swell = 1.0f + f * 0.3f;
        }

        float light = WorldLighting::sampleWorldBrightness(
            region,
            BlockPos(static_cast<int>(std::floor(t.x)),
                     static_cast<int>(std::floor(t.y + 0.49f)),
                     static_cast<int>(std::floor(t.z))),
            sunFactor);

        glPushMatrix();
        glTranslatef(t.x, t.y + 0.49f, t.z);
        glScalef(swell, swell, swell);

        GuiComponent::drawBlock3DModel(tntItem, light, false);

        // Flash white every 5 ticks ((fuseTicks / 5) % 2 == 0, alpha 0.8f from 0x3f4ccccd)
        bool flash = ((static_cast<int>(ticksLeft) / 5) % 2) == 0;
        if (flash) {
            constexpr float s = 0.502f;
            glDisable(GL_TEXTURE_2D);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glColor4f(1.0f, 1.0f, 1.0f, 0.8f);
            glBegin(GL_QUADS);
            // Front
            glVertex3f(-s, -s, s); glVertex3f(s, -s, s); glVertex3f(s, s, s); glVertex3f(-s, s, s);
            // Back
            glVertex3f(s, -s, -s); glVertex3f(-s, -s, -s); glVertex3f(-s, s, -s); glVertex3f(s, s, -s);
            // Left
            glVertex3f(-s, -s, -s); glVertex3f(-s, -s, s); glVertex3f(-s, s, s); glVertex3f(-s, s, -s);
            // Right
            glVertex3f(s, -s, s); glVertex3f(s, -s, -s); glVertex3f(s, s, -s); glVertex3f(s, s, s);
            // Top
            glVertex3f(-s, s, s); glVertex3f(s, s, s); glVertex3f(s, s, -s); glVertex3f(-s, s, -s);
            // Bottom
            glVertex3f(-s, -s, -s); glVertex3f(s, -s, -s); glVertex3f(s, -s, s); glVertex3f(-s, -s, s);
            glEnd();
            glDisable(GL_BLEND);
            glEnable(GL_TEXTURE_2D);
        }

        glPopMatrix();
    }
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

} // namespace ProjectileTntSystem
