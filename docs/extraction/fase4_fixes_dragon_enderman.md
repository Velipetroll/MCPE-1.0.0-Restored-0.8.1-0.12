# Auditoría 1:1 — Bug 4 (`EnderDragonModel` y animaciones) y Bug 5 (IA completa de `EnderMan`)

Fecha: 2026-11-29  
Rama auditada: `retry`  
Referencias contrastadas:
- `reference/1.0.2.1/libminecraftpe.so` (desensamblado Thumb-2 de `EnderDragonModel::render` `0x0112eef0`, `EnderDragonModel::prepareMobModel` `0x0112fac4`, `EnderDragonRenderer::setupRotations` `0x01213890`, `EnderMan::*`)
- `assets/behavior_packs/vanilla/entities/enderman.json`
- `handheld/src/common/client/game/MobSystem.h`, `handheld/src/common/client/game/MobSystem.cpp`, `handheld/src/common/world/entity/ai/goal/SpecialMobGoals.cpp`, `handheld/src/common/world/entity/ai/goal/TargetGoals.cpp`

---

## Bug 4 — Modelo y animaciones de `EnderDragon` mal implementadas (solo las alas se animan bien)

### Diagnóstico 1:1 (`MobSystem.cpp:1005-1042, 5871-5940, 7144-7264` vs `libminecraftpe.so`)

`EnderDragonModelData` (`MobSystem.cpp:1005-1042`) tiene las proporciones y UVs de los cubos bien definidas (256×256), **pero el renderizado y la animación en `MobSystem.cpp:5871-5940` y `7144-7264` omiten o rompen 6 partes críticas de `EnderDragonRenderer::setupRotations` (`0x01213890`) y `EnderDragonModel::render` (`0x0112eef0`)**:

1. **CRÍTICO — La cabeza y la mandíbula están incrustadas en el pecho (`Z = -8`) en lugar de la punta del cuello (`Z ≈ -62`) y `jaw` no es hija de `head`** (`MobSystem.cpp:7149-7168`):
   - `drawDragonHeadsAndLimbs()` dibuja `head` y `jaw` en un offset fijo `(0, 20*kPxScale, -8*kPxScale)` — justo en la base del cuello, atravesando el torso, **sin seguir la curva de los 5 segmentos del cuello y sin `yRot`/`xRot`/`zRot` de `head`**.
   - Además `jaw` se renderiza como hermana de `head` en vez de hija (`head.translateTo(kPxScale)`), y los 5 segmentos del cuello se espacian `6px` en lugar de `10px` sin encadenarse acumulativamente.
2. **CRÍTICO — Falta `EnderDragonRenderer::setupRotations` (`0x01213890`): sin inclinación vertical (pitch) al subir/bajar y sin `yaw` suavizado por latencia** (`MobSystem.cpp:5878-5918`):
   - En 1.0.2.1 (`0x01213890`), el cuerpo rota en Y con `getLatencyPos(7).yaw` y en X (pitch) con `(getLatencyPos(5).y - getLatencyPos(10).y) * 10.0f` grados.
   - Actualmente el dragón vuela completamente plano (`pitch = 0°`) incluso al picar en `LandingApproach` / `ChargePlayer` o subir en `Takeoff`.
3. **CRÍTICO — Falta el balanceo vertical por aleteo y el ladeo lateral (roll/banking) del cuerpo al girar** (`EnderDragonModel::render` `0x0112ef40..0x0112eff8` y `0x0112f4e0..0x0112f576`):
   - En 1.0.2.1:
     - `bounce = (sin(flap - 1.0f) + 1.0f) * (sin(flap - 1.0f) + 3.0f)` -> el modelo entero sube/baja `bounce * 0.05f - 2.0f` en Y (`-3.0f` en Z) y cabecea ligeramente con cada aletazo.
     - `tilt = wrapDegrees(getLatencyPos(5).yaw - getLatencyPos(10).yaw)` -> cuerpo, alas y patas se inclinan lateralmente en Z (`-tilt * 1.5f` grados) al describir círculos!
4. **CRÍTICO — Las 4 patas están 100% congeladas y los pies rígidos sin doblar** (`MobSystem.cpp:7171-7194`):
   - `frontLeg.xRot = 1.3f`, `frontLegTip.xRot = -0.5f`, `rearLeg.xRot = 1.0f`, `rearLegTip.xRot = 0.5f`, `frontFoot.xRot = 0`, `rearFoot.xRot = 0` — constantes fijas sin oscilación de aleteo ni ángulo `0.75f` en los pies (`0x0112f630`).
   - Tampoco siguen el roll (`-tilt * 1.5f`) del cuerpo.
5. **CRÍTICO — Los 12 segmentos de la cola están desconectados (no encadenados acumulativamente) y sin pitch ni roll** (`MobSystem.cpp:7212-7221`):
   - Cada segmento usa `Z = 58 + ti * 10` y `X = sin(dYaw) * 0.25 * ti` de forma independiente, lo que separa los bloques de la cola al girar y no sigue la altura histórica (`posHistory.y`) al subir/bajar.
   - En 1.0.2.1 (`0x0112f752..0x0112f91a`), los 12 segmentos empiezan en `(0, 10, 60)` y avanzan **acumulativamente** `10.0f` px por segmento usando `sin`/`cos` de `tail.xRot` y `tail.yRot`, más `tail.zRot` de roll.
6. **ALTO — El pase emisivo de ojos (`dragon_eyes.png`) sufre rechazo de Z-buffer (`GL_LESS`)** (`MobSystem.cpp:7224-7233`):
   - Igual que pasaba en Enderman, `MobManager::render` deja `glDepthFunc` en `GL_LESS` y Pass 2 dibuja `head` a la misma profundidad `z` sin `glDepthFunc(GL_LEQUAL)` ni `glPolygonOffset(-1.0f, -1.0f)`.

---

### Especificación Exacta 1:1 del Fix para Bug 4 (`MobSystem.cpp`)

#### 4.1 Helper de latencia en `WorldMobEntity` / `MobSystem.cpp`
Añadir un helper local `getDragonLatency(const WorldMobEntity& m, int stepsBack)` que devuelva `{ float yaw; float y; }`:
```cpp
struct DragonLatencySample {
    float yaw;
    float y;
};
auto getDragonLatency = [&](int stepsBack) -> DragonLatencySample {
    if (!m.dragonHistoryInit) return { m.yaw, m.pos.y };
    const int idx = (m.dragonHistoryIdx - stepsBack) & 63;
    return { m.dragonYawHistory[idx], m.dragonPosHistory[idx].y };
};
```
*(Nota: `m.dragonPosHistory[64]` y `m.dragonYawHistory[64]` ya se actualizan cada tick a 20 Hz en `MobSystem.cpp:4753-4762`.)*

#### 4.2 `EnderDragonRenderer::setupRotations` (`MobSystem.cpp:5878-5918`)
Antes de `glRotatef(180.0f - renderYaw, 0.0f, 1.0f, 0.0f)` en `MobSystem.cpp:5878`:
- Para `m.type == MobType::EnderDragon`:
  - `renderYaw = m.dragonHistoryInit ? m.dragonYawHistory[(m.dragonHistoryIdx - 7) & 63] : m.yaw;`
  - Después de `glRotatef(180.0f - renderYaw, 0.0f, 1.0f, 0.0f);`, aplicar el **pitch de vuelo** (`0x012138c0..0x01213976`):
    ```cpp
    if (m.type == MobType::EnderDragon && m.dragonHistoryInit) {
        const float y5  = m.dragonPosHistory[(m.dragonHistoryIdx - 5) & 63].y;
        const float y10 = m.dragonPosHistory[(m.dragonHistoryIdx - 10) & 63].y;
        const float pitchDeg = std::clamp((y5 - y10) * 10.0f, -45.0f, 45.0f);
        glRotatef(pitchDeg, 1.0f, 0.0f, 0.0f);
    }
    ```

#### 4.3 Reemplazo completo de `case MobType::EnderDragon:` (`MobSystem.cpp:7144-7234`)
Implementar 1:1 `EnderDragonModel::render` (`0x0112eef0..0x0112f9b8`):

```cpp
case MobType::EnderDragon: {
    const float flap = m.dragonFlapTime * kPi * 2.0f;
    const float openJaw = (m.dragonPhase == 5 || m.dragonPhase == 1) ? 0.35f : 0.0f;
    enderDragonModel.jaw.xRot = openJaw + (std::sin(flap) + 1.0f) * 0.2f; // 0x112ef4c..0x112ef9a

    // Vertical wingbeat bob (0x112ef58..0x112efde)
    const float bounce = (std::sin(flap - 1.0f) + 1.0f) * (std::sin(flap - 1.0f) + 3.0f);
    const bool isPerched = (m.dragonPhase == 4 || m.dragonPhase == 5);
    const float bobY = isPerched ? 0.0f : (bounce * 0.05f - 0.35f);

    const DragonLatencySample latStart = getDragonLatency(5);
    const DragonLatencySample lat10    = getDragonLatency(10);
    const DragonLatencySample lat0     = getDragonLatency(0);
    const float rotStart = latStart.yaw;
    const float tiltDeg  = std::clamp(wrapDegrees(latStart.yaw - lat10.yaw), -35.0f, 35.0f);
    const float headYOffBase = isPerched ? 0.0f : (latStart.y - lat0.y);

    glPushMatrix();
    glTranslatef(0.0f, bobY, 0.0f);

    // 1. Neck: 5 segments chained cumulatively from (0, 20, -12) (0x112f168..0x112f388)
    float xx = 0.0f;
    float yy = 20.0f;
    float zz = -12.0f;
    float rotYAcc = 0.0f;
    for (int ni = 0; ni < 5; ++ni) {
        const DragonLatencySample p1 = getDragonLatency(5 - ni);
        const float yWave = std::cos(static_cast<float>(ni) * 0.45f + flap) * 0.15f; // 0x112f054, 0x112f058
        const float dYawSeg = wrapDegrees(p1.yaw - rotStart);
        enderDragonModel.neck.yRot = dYawSeg * kDegToRad * 1.5f;
        enderDragonModel.neck.xRot = yWave + std::clamp((p1.y - latStart.y) * 0.08f, -0.45f, 0.45f);
        enderDragonModel.neck.zRot = -dYawSeg * kDegToRad * 1.5f;
        enderDragonModel.neck.setPos(xx, yy, zz);
        enderDragonModel.neck.render(kPxScale, cr, cg, cb, ca, flatOverlay);

        yy += std::sin(enderDragonModel.neck.xRot) * 10.0f;
        zz -= std::cos(enderDragonModel.neck.yRot) * std::cos(enderDragonModel.neck.xRot) * 10.0f;
        xx -= std::sin(enderDragonModel.neck.yRot) * std::cos(enderDragonModel.neck.xRot) * 10.0f;
        rotYAcc = dYawSeg;
    }

    // 2. Head + articulated child Jaw at the exact tip of the 5th neck segment (0x112f38e..0x112f4bc)
    const float headDYaw = wrapDegrees(lat0.yaw - rotStart);
    enderDragonModel.head.setPos(xx, yy, zz);
    enderDragonModel.head.yRot = headDYaw * kDegToRad * 1.5f;
    enderDragonModel.head.xRot = std::clamp(headYOffBase * 0.08f, -0.5f, 0.5f);
    enderDragonModel.head.zRot = -headDYaw * kDegToRad * 1.5f;

    auto drawDragonHeadAndJaw = [&](float dr, float dg, float db, float da, bool flat) {
        enderDragonModel.head.render(kPxScale, dr, dg, db, da, flat);
        glPushMatrix();
        enderDragonModel.head.translateTo(kPxScale);
        enderDragonModel.jaw.render(kPxScale, dr, dg, db, da, flat);
        glPopMatrix();
    };
    drawDragonHeadAndJaw(cr, cg, cb, ca, flatOverlay);

    // 3. Body + Wings + Legs with lateral roll/banking (-tiltDeg * 1.5f) (0x112f4e0..0x112f744)
    glPushMatrix();
    glTranslatef(0.0f, 1.0f, 0.0f);
    glRotatef(-tiltDeg * 1.5f, 0.0f, 0.0f, 1.0f);
    glTranslatef(0.0f, -1.0f, 0.0f);

    enderDragonModel.body.zRot = 0.0f;
    enderDragonModel.body.render(kPxScale, cr, cg, cb, ca, flatOverlay);

    const float legWave = isPerched ? 0.0f : (std::sin(flap) * 0.2f);
    for (int side = 0; side < 2; ++side) {
        glPushMatrix();
        if (side == 1) glScalef(-1.0f, 1.0f, 1.0f);

        // Wing + WingTip (already 1:1)
        enderDragonModel.wing.xRot = 0.125f - std::cos(flap) * 0.2f;
        enderDragonModel.wing.yRot = 0.25f;
        enderDragonModel.wing.zRot = (std::sin(flap) + 0.125f) * 0.8f;
        enderDragonModel.wing.render(kPxScale, cr, cg, cb, ca, flatOverlay);
        glPushMatrix();
        enderDragonModel.wing.translateTo(kPxScale);
        enderDragonModel.wingSkin.render(kPxScale, cr, cg, cb, ca, flatOverlay);
        enderDragonModel.wingTip.zRot = -(std::sin(flap + 2.0f) + 0.5f) * 0.75f;
        enderDragonModel.wingTip.render(kPxScale, cr, cg, cb, ca, flatOverlay);
        enderDragonModel.wingTip.translateTo(kPxScale);
        enderDragonModel.wingTipSkin.render(kPxScale, cr, cg, cb, ca, flatOverlay);
        glPopMatrix();

        // Rear Leg (mirrored automatically by side==1)
        enderDragonModel.rearLeg.setPos(-16.0f, 16.0f, 42.0f);
        enderDragonModel.rearLeg.xRot = (isPerched ? 0.6f : 1.0f) + legWave;
        enderDragonModel.rearLegTip.xRot = isPerched ? 0.9f : 0.5f;
        enderDragonModel.rearFoot.xRot = 0.75f;
        enderDragonModel.rearLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
        glPushMatrix();
        enderDragonModel.rearLeg.translateTo(kPxScale);
        enderDragonModel.rearLegTip.render(kPxScale, cr, cg, cb, ca, flatOverlay);
        enderDragonModel.rearLegTip.translateTo(kPxScale);
        enderDragonModel.rearFoot.render(kPxScale, cr, cg, cb, ca, flatOverlay);
        glPopMatrix();

        // Front Leg (mirrored automatically by side==1)
        enderDragonModel.frontLeg.setPos(-12.0f, 20.0f, 2.0f);
        enderDragonModel.frontLeg.xRot = (isPerched ? 0.9f : 1.3f) + legWave;
        enderDragonModel.frontLegTip.xRot = isPerched ? -0.3f : -0.5f;
        enderDragonModel.frontFoot.xRot = 0.75f;
        enderDragonModel.frontLeg.render(kPxScale, cr, cg, cb, ca, flatOverlay);
        glPushMatrix();
        enderDragonModel.frontLeg.translateTo(kPxScale);
        enderDragonModel.frontLegTip.render(kPxScale, cr, cg, cb, ca, flatOverlay);
        enderDragonModel.frontLegTip.translateTo(kPxScale);
        enderDragonModel.frontFoot.render(kPxScale, cr, cg, cb, ca, flatOverlay);
        glPopMatrix();

        glPopMatrix();
    }
    glPopMatrix(); // end body/wings/legs roll

    // 4. Tail: 12 segments chained cumulatively from (0, 10, 60) (0x112f752..0x112f91a)
    float txx = 0.0f;
    float tyy = 10.0f;
    float tzz = 60.0f;
    const DragonLatencySample tailBase = getDragonLatency(11);
    for (int ti = 0; ti < 12; ++ti) {
        const DragonLatencySample tp = getDragonLatency(12 + ti * 2);
        const float tWave = std::cos(static_cast<float>(ti) * 0.45f + flap) * 0.05f;
        const float tDYaw = wrapDegrees(tp.yaw - rotStart);
        enderDragonModel.tail.yRot = tDYaw * kDegToRad * 1.5f;
        enderDragonModel.tail.xRot = std::clamp((tp.y - tailBase.y) * 0.08f, -0.45f, 0.45f) + tWave;
        enderDragonModel.tail.zRot = -tDYaw * kDegToRad * 1.5f;
        enderDragonModel.tail.setPos(txx, tyy, tzz);
        enderDragonModel.tail.render(kPxScale, cr, cg, cb, ca, flatOverlay);

        tyy += std::sin(enderDragonModel.tail.xRot) * 10.0f;
        tzz += std::cos(enderDragonModel.tail.yRot) * std::cos(enderDragonModel.tail.xRot) * 10.0f;
        txx += std::sin(enderDragonModel.tail.yRot) * std::cos(enderDragonModel.tail.xRot) * 10.0f;
    }

    // 5. Emissive eyes pass (with GL_LEQUAL + polygon offset so depth test passes!)
    if (!flatOverlay && !m.isDying && GuiComponent::bindTexture("textures/entity/dragon/dragon_eyes.png")) {
        lastBoundTex = nullptr;
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(-1.0f, -1.0f);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        drawDragonHeadAndJaw(1.0f, 1.0f, 1.0f, 1.0f, true);
        glDisable(GL_POLYGON_OFFSET_FILL);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_BLEND);
    }

    glPopMatrix(); // end bobY

    // 6. Death prismatic beams (preserve existing 7236-7262)
    ...
}
```
*(Nota en `EnderDragonModelData` `1031-1040`: `wing`, `frontLeg`, `rearLeg` ahora fijan su posición por frame; asegúrate de que `wing.setPos(-12.0f, 5.0f, 2.0f)` se mantiene intacto.)*

---

## Bug 5 — Re-análisis completo de la IA de los `EnderMan`

### Todos los fallos encontrados (`MobSystem.cpp` vs `enderman.json` y `libminecraftpe.so`)

#### Bug 5.1 [CRÍTICO — CAUSA RAÍZ #1]: `minecraft:become_angry` NUNCA se dispara -> El Enderman nunca recibe `MeleeAttackGoal` y nunca persigue ni ataca!
- **Dónde**: `MobSystem.cpp:2850-2853`, `5156-5191`, `5438-5448` + `assets/behavior_packs/vanilla/entities/enderman.json:6-32`.
- **Por qué ocurre**:
  1. En `enderman.json`, `minecraft:enderman_calm` **NO tiene `minecraft:behavior.melee_attack`**. El goal `MeleeAttackGoal` SOLO existe dentro de `minecraft:enderman_angry`, que se activa mediante el evento `minecraft:become_angry` (`on_target_acquired`).
  2. Cuando el jugador mira al Enderman (`5439-5442`) o lo golpea (`2850-2852`), el código escribe directamente `m.hasTarget = true; m.isAngry = true;` **antes** del siguiente tick de `GoalSelector`.
  3. En el siguiente tick, línea `5115` lee `bool hadTarget = m.hasTarget;` (`true`!), por lo que línea `5179`:
     ```cpp
     if (!hadTarget && hasTargetNow && !eff.onTargetAcquiredEvent.empty())
     ```
     evalúa **`!hadTarget` como `false` y NUNCA ejecuta `minecraft:become_angry`**!
  4. **Resultado**: El Enderman se queda en `minecraft:enderman_calm` sin `MeleeAttackGoal`. Grita, abre la mandíbula y vibra, pero **nunca persigue ni ataca al jugador** (sigue haciendo `RandomStrollGoal`!).
  5. **Bug complementario (`5138-5146`)**: Incluso si entrase en `enderman_angry`, a los 25s se ejecuta `minecraft:on_calm` (quitando `MeleeAttackGoal`), pero `m.isAngry` nunca se limpia a `false` cuando `on_calm` corre, dejándolo en estado inconsistente.

#### Bug 5.2 [CRÍTICO]: `MeleeAttackGoal` y `HurtByTargetGoal` abortan persecución a `> 32m` mientras `EnderMan` mantiene aggro hasta `64m`
- **Dónde**: `SpecialMobGoals.cpp:46`, `TargetGoals.cpp:221`, `enderman.json:30`, `MobSystem.cpp:5474`.
- **Por qué ocurre**:
  - `enderman.json:30` define `"track_target": false`, por lo que `MeleeAttackGoal::canContinueToUse()` (`SpecialMobGoals.cpp:46`) devuelve `false` a `dist > 32m`.
  - `HurtByTargetGoal::canContinueToUse()` (`TargetGoals.cpp:221`) también corta a `32m`.
  - Si el jugador mira a un Enderman entre `32m` y `64m`, el Enderman queda `isAngry = true` gritando, pero **no puede correr hacia el jugador** porque `MeleeAttackGoal` rechaza `> 32m`!

#### Bug 5.3 [ALTO]: Probabilidades de teletransporte 20× demasiado bajas (multiplicadas por `0.05f` dentro del bucle de 20 Hz!)
- **Dónde**: `MobSystem.cpp:5508` y `5520`.
- **Código actual**:
  - Luz solar (`5508`): `rng.nextFloat() < 0.01f * 0.05f` (debería ser `0.01f` por tick, 1:1 con `lightTeleportChance: 0.01` en `enderman.json:72` -> era **20× menos frecuente**, 1 vez cada 100s!).
  - Combate (`5520`): `rng.nextFloat() < 0.05f * 0.05f` (debería ser `0.05f` por tick, 1:1 con `target_teleport_chance: 0.05` en `enderman.json:71` -> era **20× menos frecuente**, 1 vez cada 20s!).

#### Bug 5.4 [ALTO]: `teleportEnderman()` falla dentro de colinas/terreno elevado y no valida fuego/cactus
- **Dónde**: `MobSystem.cpp:2228-2247`.
- **Por qué falla**:
  - Si el punto aleatorio `(tx, ty, tz)` cae dentro de terreno sólido (muy frecuente en Overworld y en la isla del End), el bucle solo escanea **hacia abajo** (`--by`, máximo 16 bloques) y en la iteración 0 `belowPos` es sólido -> sale con `foundGround = true` y acto seguido `clearHeadroom` falla porque `by` es sólido -> **desperdicia la mayoría de intentos**.
  - En MCPE `EnderMan::_teleport(x, y, z)`: escanea hacia abajo hasta `y > 1` buscando un bloque sólido cuyo bloque superior (`by`) sea no sólido (o si arranca dentro de bloque sólido, sube primero hasta salir al aire / descarta), y además comprueba que `belowPos` y los 3 bloques de altura no sean líquidos ni `Block::mFire` / `Block::mCactus`.
  - Con `maxAttempts = 16`, en el borde de la isla de The End muchos intentos caen al vacío; usar `32..64` intentos al escapar de agua/daño garantiza que encuentre suelo sólido.

#### Bug 5.5 [ALTO]: Daño por agua/lluvia aplica 20 HP/s sin respetar `hurtTimer`!
- **Dónde**: `MobSystem.cpp:5489-5502`.
- **Código actual**: `if (m.inWater || inRain)` resta `m.health -= 1` **en cada tick de 20 Hz** sin comprobar `m.hurtTimer <= 0.0f`! Si el teletransporte falla 2 segundos bajo lluvia o en un lago, el Enderman pierde 40 HP y muere instantáneamente.
- **Fix**: comprobar `if (m.hurtTimer <= 0.0f)` antes de aplicar el daño de agua/lluvia (`m.health -= 1; m.hurtTimer = 0.50f;`), y en ese mismo tick intentar `teleportEnderman(..., 64)` y limpiar aggro si se calma al huir del agua (o mantener `wantTp = true` cada 0.5s mientras siga mojado).

#### Bug 5.6 [MEDIO]: Detección de mirada (`stare`) demasiado lenta/rígida y sin efecto de congelación/stare
- **Dónde**: `MobSystem.cpp:5427-5453`.
- **Problemas**:
  - Exige `0.25s` continuos con un cono muy estrecho (`1.0f - 0.025f / dist`) sin tolerancia y sin comprobar que `m.isAngry` no esté ya activo; además `region.clip(..., 50, false)` debería usar `maxDistance = 64`.
  - Cuando el jugador mira a un Enderman a `<= 64m` sin calabaza: en MCPE 1.0, basta `~0.10s` (2 ticks) o mirada directa; mientras el jugador mantiene la mirada fija en los ojos del Enderman, éste **se queda quieto temblando mirando al jugador** (si está a `> 4m`), y en cuanto el jugador desvía la mirada o se acerca, **carga / teletransporta hacia el jugador**.

#### Bug 5.7 [MEDIO]: Robo/colocación de bloques demasiado agresivo, atraviesa paredes y no dropea el bloque al morir
- **Dónde**: `MobSystem.cpp:5530-5557` y `spawnDropsForMob`.
- **Problemas**:
  - Roba un bloque cada `3.0s` fijos (destroza praderas enteras en segundos) y sin línea de visión; en `libminecraftpe.so` (`EndermanTakeBlockGoal::canUse` `0x00b8dae5` / `EndermanLeaveBlockGoal::canUse` `0x00b8d84d`): probabilidad `1/20` por tick (~1/s solo si el bloque elegido al azar es válido y visible) para coger? No: en 1.0.2.1 es `rng.nextInt(20) == 0` para tomar (en radio `±2` XZ, `0..+2` Y, **comprobando `region.clip` LOS** y solo si `!m.isAngry`) y `rng.nextInt(2000) == 0` para soltar (~100s de media, o en nuestro sistema timer aleatorio `10..25s` para tomar y `25..60s` para soltar, solo cuando `!m.isAngry && !m.hasTarget`).
  - Al morir un Enderman que lleva `m.carryBlockId != BlockID::AIR`, `spawnDropsForMob` debe dropear `ItemInstance(m.carryBlockId, 1, m.carryBlockData)`.

---

### Especificación Exacta 1:1 del Fix para Bug 5 (`MobSystem.cpp` + `SpecialMobGoals.cpp`)

1. **Unificar la transición a `minecraft:enderman_angry` (`MobSystem.cpp:2849-2856`, `5138-5193`, `5417-5483`)**:
   - **NO** poner `mob.hasTarget = true` en `damageMob()` (`2851`) ni en stare aggro (`5440`) saltándose el sistema de eventos! En su lugar:
     - En `damageMob()` (`2850-2853`): si `byPlayer`, poner `mob.isAngry = true; mob.angryTimer = 25.0f;` (dejando que `hurtByPlayerTicks` y `m.isAngry` activen `hasTargetNow` en el tick de IA!).
     - En el tick de IA **ANTES** de `m.targetSelector->tick()` (`5156`):
       - Ejecutar la detección de **stare** (`64m`, `!playerHasPumpkinHelmet`, `lookDot > 1.0f - 0.025f / dist`, `!region.clip(playerEyePos, eEye, false, true, 64, false).isHit()`): si mira `>= 0.10f` (2 ticks), marcar `m.isAngry = true; m.angryTimer = 25.0f;` y reproducir `stare` + `scream` si `!m.endermanPlayedStare`.
       - Si `m.isAngry` y `!eff.hasAngry` (el Enderman aún está en `minecraft:enderman_calm`!): ejecutar explícitamente `EntityDefinitionRegistry::getInstance().executeEvent(*def, "minecraft:become_angry", m.activeGroups, rng)` y reconstruir `eff` + `applyMobComponentsAndGoals(m, eff, false)` para garantizar que **`MeleeAttackGoal` SIEMPRE se instala**!
       - Si `eff.hasAngry` expira (`m.angryTimer <= 0.0f` tras `on_calm`): limpiar `m.isAngry = false; m.hasTarget = false; m.endermanPlayedStare = false; ctx.hasTargetPlayer = false;` (renovando `m.angryTimer = 25.0f` cada vez que el jugador esté a `< 16m` o golpee al Enderman).
       - Eliminar la búsqueda duplicada de `Endermite` en `5456-5472` (conservar solo la de `5161-5174` antes de `goalSelector->tick()`, y si `bestEmIdx >= 0`, activar también `m.isAngry = true; m.angryTimer = 25.0f;` para que `MeleeAttackGoal` se instale y persiga al Endermite!).
   - En `SpecialMobGoals.cpp:46` (`MeleeAttackGoal::canContinueToUse`):
     - Permitir `64.0f * 64.0f` cuando `mCtx.entityType == EntityType::EnderMan` (en lugar de `32.0f * 32.0f`), para que el Enderman realmente persiga al jugador mirado entre `32m` y `64m`!
   - En `MobSystem.cpp:5426-5453`: mientras el jugador sigue mirando fijamente al Enderman a `dist > 4.0f` (stare activo), opcionalmente reducir su movimiento (`m.desiredSpeed = 0.0f; m.targetBodyYaw = m.targetHeadYaw = dirToMcpeYaw(playerEyePos.x - m.pos.x, playerEyePos.z - m.pos.z);`) igual que en MCPE/Java, y al apartar la mirada o recibir daño, perseguir/teletransportarse a velocidad `0.45f`.

2. **Corregir probabilidades de teletransporte, daño por agua y `teleportEnderman()` (`MobSystem.cpp:2193-2265`, `5484-5528`)**:
   - **Agua/lluvia (`5489-5502`)**: envolver el daño en `if (m.hurtTimer <= 0.0f)` (`m.health -= 1; m.hurtTimer = 0.50f;`), poner `wantTp = true;`, y usar `64` intentos al escapar del agua/lluvia.
   - **Probabilidades (`5508`, `5520`)**:
     - Luz solar (`5508`): cambiar `0.01f * 0.05f` -> `0.01f` (y solo en Overworld cuando `sunFactor > 0.68f && region.canSeeSky(headBp)`).
     - Combate (`5520`): cambiar `0.05f * 0.05f` -> `0.05f` (y permitir teletransporte hacia el objetivo tanto cuando `dist > 16m` como cuando lleva > 2s atascado sin acercarse!).
   - **`teleportEnderman()` (`2224-2247`)**:
     - Si el bloque inicial `(bx, by, bz)` es sólido, subir hasta 8 bloques buscando aire antes de bajar; luego bajar hasta `by > 1` (sin tope artificial de 16 bloques) hasta encontrar `region.isSolidBlockingBlock(belowPos)` que NO sea líquido ni `Block::mFire` ni `Block::mCactus`.
     - Comprobar que los 3 bloques de altura (`by, by+1, by+2`) no sean sólidos, líquidos ni `Block::mFire`.

3. **Ajustar TakeBlock / LeaveBlock y drop del bloque llevado (`MobSystem.cpp:5530-5557` + `spawnDropsForMob`)**:
   - Solo ejecutar TakeBlock/LeaveBlock cuando `!m.isAngry && !m.hasTarget`.
   - Usar intervalos realistas (`10..25s` para tomar con check de LOS `!region.clip(eEye, Vec3(pickBp.x+0.5f, pickBp.y+0.5f, pickBp.z+0.5f), false, true, 8, false).isHit()`, `25..60s` para soltar).
   - En `spawnDropsForMob`: si `m.type == MobType::EnderMan && m.carryBlockId != BlockID::AIR`, dropear `ItemInstance(m.carryBlockId, 1, m.carryBlockData)` y limpiar `m.carryBlockId = BlockID::AIR`.
