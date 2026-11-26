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
};

inline void updateArrowOrientation(ArrowEntity& a) {
    float horiz = std::sqrt(a.vx * a.vx + a.vz * a.vz);
    if (horiz > 0.0001f || std::abs(a.vy) > 0.0001f) {
        constexpr float radToDeg = 180.0f / 3.14159265f;
        a.yaw = std::atan2(a.vx, a.vz) * radToDeg;
        a.pitch = std::atan2(a.vy, horiz) * radToDeg;
    }
}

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

inline std::vector<PrimedTntEntity>& getTnts() {
    static std::vector<PrimedTntEntity> tnts;
    return tnts;
}

inline void clear() {
    getArrows().clear();
    getTnts().clear();
}

inline void spawnArrow(const Vec3& pos, const Vec3& dir, float speed, int damage, bool fromPlayer) {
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
    getArrows().push_back(a);
}

inline void spawnPrimedTnt(float x, float y, float z) {
    PrimedTntEntity t;
    t.x = x;
    t.y = y;
    t.z = z;
    // MCPE 1.0.2.1 PrimedTnt::PrimedTnt: horizontal speed 0.02 b/tick (0.4 b/s), vertical 0.20 b/tick (4.0 b/s), fuse 80 ticks (4.0s)
    float angle = ((std::rand() % 3600) / 3600.0f) * 6.2831853f;
    t.vx = -std::sin(angle) * 0.4f;
    t.vy = 4.0f;
    t.vz = -std::cos(angle) * 0.4f;
    t.fuse = 4.0f;
    t.onGround = false;
    t.smokeAccum = 0.0f;
    getTnts().push_back(t);
}

inline void pushTntsFromExplosion(const Vec3& expPos, float radius, float srcRadius, int ignoreTntIndex = -1) {
    if (radius <= 0.0f) return;
    auto& tnts = getTnts();
    constexpr float tntRadius = 0.49f;
    const float diameter = 2.0f * radius;
    for (size_t i = 0; i < tnts.size(); ++i) {
        if (static_cast<int>(i) == ignoreTntIndex) continue;
        PrimedTntEntity& t = tnts[i];
        float dx = t.x - expPos.x;
        float dy = t.y - expPos.y;
        float dz = t.z - expPos.z;
        float fullDist = std::sqrt(dx * dx + dy * dy + dz * dz);
        float distAdj = std::max(0.0f, fullDist - tntRadius - srcRadius);
        float distRatio = distAdj / diameter;
        if (distRatio > 1.0f || fullDist <= 0.0001f) continue;
        float impact = 1.0f - distRatio;
        float invLen = 1.0f / fullDist;
        t.vx += dx * invLen * impact * 20.0f;
        t.vy += dy * invLen * impact * 20.0f;
        t.vz += dz * invLen * impact * 20.0f;
        if (t.vy > 0.1f) {
            t.onGround = false;
        }
    }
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
