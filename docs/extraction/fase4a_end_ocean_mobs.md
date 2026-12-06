# Fase 4A — Mobs del End y Océano (`EnderMan`, `Endermite`, `Shulker` + `ShulkerBullet`, `Guardian` & `ElderGuardian`)

> **Fuentes verificadas 1:1**: `reference/1.0.2.1/libminecraftpe.so`, `docs/extraction/mobs-render-audio-physics.md`, `docs/extraction/mobs-ai.md`, `assets/behavior_packs/vanilla/entities/{enderman,endermite,shulker,shulker_bullet,guardian,guardian_elder}.json`, `assets/behavior_packs/vanilla/loot_tables/entities/*.json`, y verificación física de texturas y `.fsb` en `assets/`.
> **Base existente a preservar y extender (NO duplicar)**: `MobType` ya incluye `EnderMan`, `Guardian`, `ElderGuardian`, `Shulker` y `Endermite` (`MobSystem.h:55-59`, `MobSystem.cpp:912-980, 5659-5745`) con modelos base y ojos emisivos + `rightArm` del Enderman corregido.

---

## 1. Fix Previo + Campos Nuevos en `WorldMobEntity`

### 1.1 Fix de ruta de Loot Table (`MobSystem.cpp:2404`)
- Cambiar `case MobType::ElderGuardian: tablePath = "loot_tables/entities/guardian_elder.json";` a **`"loot_tables/entities/elder_guardian.json"`** (nombre real verificado en `assets/behavior_packs/vanilla/loot_tables/entities/elder_guardian.json`).

### 1.2 Campos nuevos en `WorldMobEntity` (`handheld/src/common/client/game/MobSystem.h`)
```cpp
// EnderMan
BlockID carryBlockId = BlockID::AIR;
DataID carryBlockData = 0;
float endermanTeleportTimer = 0.0f;
float endermanBlockTimer = 0.0f;
float endermanStareTimer = 0.0f;
bool endermanPlayedStare = false;

// Endermite
int endermiteLifeTicks = 0;          // despawn a 2400 ticks (120s) si nameTag vacío

// Shulker
uint8_t shulkerColor = 0;            // 0=purple .. 15=yellow
FacingID shulkerAttachFace = 0;      // Facing::DOWN=0..EAST=5
BlockPos shulkerAttachPos = BlockPos::ZERO;
float shulkerPeek = 0.0f;            // 0.0..1.0 (0=cerrado, 0.3=entreabierto, 1.0=abierto)
float shulkerOldPeek = 0.0f;
float shulkerTargetPeek = 0.0f;
float shulkerPeekTimer = 1.5f;
float shulkerShootTimer = 2.0f;

// Guardian / ElderGuardian
float guardianTailAnim = 0.0f;
float guardianTailSpeed = 0.05f;
float guardianSpikesAnim = 1.0f;     // 1.0 = extendidas (espinas activas), 0.0 = retraídas (nadando)
bool guardianMoving = false;
int guardianAttackTicks = 0;         // 0..80 (Guardian) / 0..60 (ElderGuardian)
bool guardianLaserActive = false;
Vec3 guardianLaserTarget = Vec3::ZERO;
int guardianLaserTargetMobId = -1;   // -1 = jugador
int elderCurseCooldown = 200;        // primer chequeo rápido, luego cada 1200 ticks (60s)
```

---

## 2. `EnderMan` (1:1 `0x00b8ccd1`, `0x00b8d391`, `0x00b8d5f9`, `0x00b8d717`, `0x0121463d`)

- **Atributos / Físicas**: `40 HP`, `7 dmg`, vel `0.30` calm / `0.45` angry (`SPEED_MODIFIER_ATTACKING`), hitbox `0.6 × 2.9`, **`mMaxAutoStep = 1.0625f`** (`0x00b8ccd1`, sube bloques enteros sin saltar en `stepMobPhysics`), `setAvoidWater(true)`, `setCanFloat(false)`, XP `5`, loot `loot_tables/entities/enderman.json` (`ender_pearl 0..1`).
- **Textura verificada**: `textures/entity/enderman/enderman.tga` (`64×32`, ojos violeta emisivos ya en `MobSystem.cpp:5679-5695`).
- **Partículas (`0x00b8d391`)**: emite **2 partículas `Portal`/tick** alrededor de su AABB (`ParticleSystem::spawnPortal` ligero / 2 partículas a 20 Hz).
- **Stare Aggro (`64m`, `enderman.json` + `EnderMan::isLookingAtMe`)**:
  - Cada tick de IA (si `!isCreative && allowCombat && !m.hasTarget`):
    - Comprobar que el jugador **NO** lleva `Block::mPumpkin` en el slot de casco (`helmet`).
    - Vector `toEye = (m.pos + Vec3(0, 2.55f, 0)) - playerEyePos`, `dist = toEye.length()`.
    - Si `dist <= 64.0f && dist > 0.1f`: `float dot = playerLookDir.dot(toEye / dist);`
    - Si `dot > (1.0f - 0.025f / dist)` y tiene línea de visión (`!region.clip(playerEyePos, endermanEye, ...).isHit()`):
      - `m.endermanStareTimer += dt;` — tras `>= 0.25s` activa `m.hasTarget = true; m.isAngry = true;` y reproduce **`mob.endermen.stare`** (`assets/sounds/mob/endermen/stare.fsb`) + **`mob.endermen.scream`** (`mob/endermen/scream*.fsb`).
- **Estado Creepy / Angry (`EnderManRenderer::render` `0x01214841`)**:
  - Cuando `m.isAngry || m.hasTarget`: eleva `head.yOffset = -19.0f` (mandíbula abierta), añade vibración aleatoria `±0.02f` en X/Z al renderizar, y persigue a vel `0.45`.
- **Teletransporte (`±32` XZ / `±16` Y)**:
  - Helper `bool teleportEnderman(WorldMobEntity& mob, BlockSource& region, const Vec3* nearTarget, Random& rng)`:
    - Hasta 16 intentos: si `nearTarget`, busca cerca del objetivo (`nearTarget + rand[-8..8, -4..4, -8..8]` o punto intermedio); si no, `mob.pos + (rand[-32..32], rand[-16..16], rand[-32..32])`.
    - Baja desde `ty` hasta encontrar bloque sólido debajo (`!isLiquid`), con 3 bloques libres arriba sin sólido ni líquido y chunks cargados.
    - Emite partículas `Portal` en origen y destino, reproduce `mob.endermen.portal` (`mob/endermen/portal*.fsb`), actualiza `mob.pos` y limpia path.
  - **Disparadores 1:1**:
    1. **Agua / lluvia (`hurt_when_wet`)**: si `mob.inWater` (o bajo lluvia con `canSeeSky`), sufre `1` daño y llama `teleportEnderman()` de inmediato.
    2. **Daño / Esquiva de proyectiles (`EnderMan::_hurt` `0x00b8d717`)**:
       - Ante cualquier proyectil (`Arrow`, `Snowball`, `Egg`, `ThrownPotion`, `LargeFireball`, `SmallFireball`, `ShulkerBullet`), en `renderer.cpp` / `MobManager::tryDodgeProjectile(idx, region)`: **anula el impacto (0 daño)** y teletransporta hasta 64 intentos!
       - Ante daño melee con `health > 0`: `25%` prob. de teletransportarse tras ser golpeado.
    3. **Luz / Reposo / Combate**: cada `30s` (`maxRandomTeleportTime = 30`) o `1%`/s bajo sol directo (`lightTeleportChance = 0.01`) teletransporta; en combate si `dist > 16m`, `5%`/s (`target_teleport_chance = 0.05`) teletransporta hacia el objetivo.
- **Llevar y Colocar Bloques (`EnderMan::mMayTake` `0x01e94530`, 14 bloques exactos)**:
  - Lista blanca 1:1: `Block::mGrass`, `mDirt`, `mSand`, `mGravel`, `mYellowFlower`, `mRedFlower`, `mBrownMushroom`, `mRedMushroom`, `mTNT`, `mCactus`, `mClay`, `mPumpkin`, `mMelon`, `mMycelium`.
  - **`EndermanTakeBlockGoal` (`0x00b8dac5`)**: si `carryBlockId == BlockID::AIR`, cada ~3s intenta muestrear un bloque en `(x + [-2..2], y + [0..2], z + [-2..2])`; si pertenece a `mMayTake`, lo recoge (`carryBlockId = fb.id; carryBlockData = fb.data; region.setBlockAndData(bp, FullBlock::AIR, Block::UPDATE_ALL)`).
  - **`EndermanLeaveBlockGoal` (`0x00b8d82d`)**: si `carryBlockId != BlockID::AIR`, cada ~8s busca una celda de aire sobre bloque sólido en `(x + [-1..1], y + [0..1], z + [-1..1])` sin colisionar con el mob y coloca el bloque (`carryBlockId = BlockID::AIR`).
  - **Render del bloque en brazos (`EnderManRenderer::additionalRendering` `0x01214a55`)**:
    - Si `m.carryBlockId != BlockID::AIR`: extiende brazos hacia adelante (`rightArm.xRot = leftArm.xRot = -0.5f`, `rightArm.zRot = 0.05f`, `leftArm.zRot = -0.05f`) y dibuja el bloque usando `GuiComponent::drawBlock3DModel(ItemInstance(m.carryBlockId, 1, m.carryBlockData), 0.5f, false)` trasladado al frente de las manos (`(0.0f, 0.6875f, -0.75f)` en espacio mundo del Enderman).
- **Aggro contra `Endermite`**: `EnderMan` selecciona automáticamente cualquier `Endermite` en radio `16m` como `targetMobId` y lo persigue/golpea.

---

## 3. `Endermite` (1:1 `0x00b8dff9..0x00b8e625`)

- **Atributos / Físicas**: `8 HP`, `2 dmg`, vel `0.25`, hitbox `0.4 × 0.3`, `eyeHeight = 0.1f` (`0x00b8e02d`), `getFlipDegrees = 180.0f` (`0x01215995`, añadir `MobType::Endermite` al chequeo de `180°` junto a `Spider`/`CaveSpider`/`Silverfish`), XP **`3`** (`0x00b8e60d`), sin drops (`endermite.json` vacío), sonido `"endermite"` (`mob/silverfish/*`).
- **Textura verificada**: `textures/entity/endermite.png` (`64×32`).
- **Spawn 5% al impactar `ThrownType::EnderPearl`** (`renderer.cpp`):
  - Al aterrizar una `EnderPearl` del jugador, tras teletransportar al jugador y aplicar 5 daño de caída: `if (rng.nextFloat() < 0.05f) { mobManager.spawnMobAt(MobType::Endermite, tpPos.x, tpPos.y, tpPos.z); }`.
- **Ciclo de vida y partículas (`Endermite::aiStep` `0x00b8e069`)**:
  - Emite 2 partículas `Portal`/tick (a 20 Hz) alrededor de su cuerpo.
  - Incrementa `m.endermiteLifeTicks` a 20 Hz; si `m.nameTag.empty() && m.endermiteLifeTicks >= 2400` (120s), despawnea limpiamente.

---

## 4. `Shulker` + `ShulkerBullet` (1:1 `0x00b9255d..0x00b93939`, `0x00bb52e1..0x00bb5371`, `0x01237d49`)

- **Atributos / Físicas (`Shulker`)**: `30 HP`, vel `0.0`, `fire_immune = true`, `isPushable = false` (`0x00b938ad`), hitbox sólida `1.0 × (1.0 + shulkerPeek * 0.5)`, XP **`5`** (`0x00b93939`, fijo).
- **Texturas verificadas (16 colores `shulkerColor = 0..15`, todas `64×64`)**:
  `0=shulker_purple.png`, `1=shulker_black.png`, `2=shulker_blue.png`, `3=shulker_brown.png`, `4=shulker_cyan.png`, `5=shulker_gray.png`, `6=shulker_green.png`, `7=shulker_light_blue.png`, `8=shulker_lime.png`, `9=shulker_magenta.png`, `10=shulker_orange.png`, `11=shulker_pink.png`, `12=shulker_red.png`, `13=shulker_silver.png`, `14=shulker_white.png`, `15=shulker_yellow.png` (bajo `textures/entity/shulker/`).
- **Teñido interactivo (`shulker.json`)**: click derecho con `DyePowderItem` cambia `shulkerColor` según mapa 1:1 de `dye` aux → índice `0..15` (`0=black(1)`, `1=red(12)`, `2=green(6)`, `3=brown(3)`, `4=blue(2)`, `5=purple(0)`, `6=cyan(4)`, `7=silver(13)`, `8=gray(5)`, `9=pink(11)`, `10=lime(8)`, `11=yellow(15)`, `12=light_blue(7)`, `13=magenta(9)`, `14=orange(10)`, `15=white(14)`).
- **Anclaje y orientación (`ShulkerRenderer::setupRotations` `0x01239c85`)**:
  - Al spawnear, fija `shulkerAttachPos = BlockPos(floor(pos.x), floor(pos.y), floor(pos.z))`, busca cara sólida en orden `DOWN, UP, NORTH, SOUTH, WEST, EAST` → `shulkerAttachFace`, y bloquea posición en `(attachPos.x + 0.5, attachPos.y, attachPos.z + 0.5)` con `vel = Vec3::ZERO`.
  - En `render()`: aplica rotación del caparazón alrededor del centro `(0, 0.5, 0)` según `shulkerAttachFace` (`UP`: `180° X`, `NORTH`: `90° X`, `SOUTH`: `-90° X`, `WEST`: `-90° Z`, `EAST`: `90° Z`).
- **Estados Peek (`0.0 / 0.3 / 1.0`) y Sonidos**:
  - Sin objetivo: alterna entre `0.0` (cerrado) y `0.3` (entreabierto) cada `2..5s`.
  - Con objetivo en `16m`: `shulkerTargetPeek = 1.0f`; `shulkerPeek` interpola hacia `shulkerTargetPeek` a `2.5f * dt`. Al pasar `0 -> >0` emite `mob.shulker.open` (`mob/shulker/open*.fsb`), al pasar `>0 -> 0` emite `mob.shulker.close` (`mob/shulker/close*.fsb`).
  - Cuando `shulkerPeek >= 0.85f` y `shulkerShootTimer <= 0`: dispara `ShulkerBullet` hacia el objetivo, reproduce `mob.shulker.shoot`, reinicia timer `1.0 + rand * 2.0`s.
- **Armadura `+20` e Inmunidad a Flechas cuando cerrado (`0x00b936e8`, `0x00b93700`)**:
  - Si `shulkerPeek <= 0.01f`:
    - Flechas (`Arrow`): **0 daño** y rebote de la flecha (`arrow.vel *= -0.5f`).
    - Daño melee: armadura `+20` (aplica reducción `damage = max(1, (int)round(damage * 0.2f))`) y sonido `mob.shulker.hurt_closed`.
- **Teletransporte (`Shulker::teleportSomewhere` `0x00b93308`)**:
  - Si el bloque soporte en `shulkerAttachPos.neighbor(shulkerAttachFace)` se vuelve aire, si está en lava, o al recibir daño con `health < maxHealth / 2` (`25%` prob.): hasta **5 intentos** en cubo `±8` alrededor de `shulkerAttachPos` buscando aire con alguna cara vecina sólida; al moverse reproduce `mob.shulker.teleport` (o `portal`).
- **Proyectil `ShulkerBullet` (`ProjectileTntSystem.h` + `renderer.cpp`)**:
  - Añadir `ThrownType::ShulkerBullet` con campos en `ThrownProjectileEntity`: `Vec3 targetPos`, `int homingAxis` (`0=X,1=Y,2=Z`), `int homingSteps`, `float spinAngle`, `bool targetsPlayer`.
  - Hitbox **`0.625 × 0.625`**, sin gravedad, textura **`textures/entity/shulker/spark.png`** (`64×32`, cubo `6×6×6` girando sobre los 3 ejes con 2 capas rotatorias + rastro de partículas).
  - **Homing por ejes (paso `0.15` b/tick = `3.0` m/s)**: cada `homingSteps` ticks (10–20t) selecciona un eje ortogonal que reduzca la distancia hacia el jugador evitando ejes bloqueados por sólido, y avanza suavemente interpolando velocidad hacia ese eje a `3.0` m/s.
  - **Destruible al golpearlo (`destroyOnHurt = true`)**: en `renderer.cpp` (click izquierdo melee, radio `4.5m`, junto a la reflexión de `LargeFireball`), si el raycast golpea una `ShulkerBullet`, la destruye emitiendo partículas `Explode` y sonido `mob.shulker.bullet.hit` (`mob/shulker/shulker_bullet/hit*.fsb`).
  - **Impacto**: inflige **`4` daño** + aplica **`MobEffect::LEVITATION`** por **`200` ticks (10s)** al jugador!
  - **Física de `MobEffect::LEVITATION` en `renderer.cpp`**: mientras el jugador tenga `MobEffect::LEVITATION`, anular caída y aplicar velocidad vertical suave ascendente (`vy = lerp(vy, (0.9f * (amp + 1)), 0.2f)` por tick, ~`0.9` b/s en nivel I, reseteando `fallDistance = 0` mientras levita).

---

## 5. `Guardian` y `ElderGuardian` (1:1 `0x00b8f771..0x00b90b91`, `0x012213d5..0x01222461`)

- **Atributos / Escalas / Drops / XP**:
  - `Guardian`: `30 HP`, vel `0.5`, hitbox `0.85 × 0.85`, escala `1.0f`, láser **`80` ticks**, `6 dmg`, XP `10`, loot `loot_tables/entities/guardian.json`.
  - `ElderGuardian`: `80 HP`, vel `0.3`, hitbox `1.99 × 1.99`, escala **`2.35f`**, láser **`60` ticks**, `8 dmg`, XP `10`, loot **`loot_tables/entities/elder_guardian.json`**.
- **Texturas verificadas**: `textures/entity/guardian.png` (`64×64`), `textures/entity/guardian_elder.png` (`64×64`), `textures/entity/guardian_beam.png` (`32×32`).
- **Física y Navegación (`Guardian::travel` `0x00b90b91`, `Guardian::aiStep` `0x00b90011`)**:
  - `WaterBoundPathNavigation(16.0f)`, `breathesWater = true, breathesAir = true`.
  - **En agua**: impulsos 3D hacia waypoint (`vel *= 0.9f`), hundimiento lento `-0.005` quieto, emite `Bubble`. Cuando se mueve (`speed > 0.1`): `guardianMoving = true`, `guardianTailSpeed = 1.0f`, `guardianSpikesAnim` decrece hacia `0.0f` (púas retraídas). Cuando está quieto/atacando: `guardianMoving = false`, `guardianTailSpeed = 0.05f`, `guardianSpikesAnim` sube a `1.0f` (púas extendidas).
  - **Fuera del agua**: si `!inWater && onGround`, brinca aleatoriamente cada `0.5..1.2s` (`vel.y = 8.0f`, `vel.x/z = ±4.0f`, sonido `mob.guardian.flop` `mob/guardian/flop*.fsb`).
- **Seguimiento de ojo (`GuardianModel::moveEye` `0x01131fb1`)**:
  - En `MobSystem.cpp::render()`, calcular vector normalizado hacia el objetivo (`playerEyePos` o `guardianLaserTarget`), proyectar sobre los ejes derecho/arriba locales del Guardian y desplazar `guardianModel.eye` (`±1.5 px` en X, `±1.0 px` en Y) antes de renderizarlo!
- **Espinas (`Guardian::_hurt` `0x00b90ae2`)**:
  - Si `!mob.guardianMoving` (`guardianSpikesAnim > 0.5f`) y recibe daño cuerpo a cuerpo directo del jugador (no proyectil), inflige **`2` de daño fijo** (`EntityDamageCause::Thorns`) al jugador!
- **Rayo Láser (`GuardianAttackGoal` `0x00adc174`, `GuardianRenderer::render` `0x01221a09`)**:
  - Cuando tiene objetivo (jugador no creativo o `Squid`) en `<= 16m`:
    - Si mantiene línea de visión (`!region.clip(guardianEye, targetCenter, ...).isHit()`):
      - `guardianLaserActive = true; ++guardianAttackTicks;` (a 20 Hz).
      - Al llegar a `duration` (`80` Guardian / `60` ElderGuardian): inflige daño (`6` / `8` + `2` daño mágico en Normal/Hard), reinicia `guardianAttackTicks = 0` y cooldown `20t`.
    - Si pierde línea de visión o dist `> 16m`: **cancela inmediatamente** (`guardianLaserActive = false; guardianAttackTicks = 0;`).
  - **Render 1:1 del láser (`MobManager::renderGuardianBeams`)**:
    - Para cada `Guardian`/`ElderGuardian` con `guardianLaserActive && guardianAttackTicks > 0`:
    - Usa `textures/entity/guardian_beam.png`, `GL_BLEND`, `GL_CULL_FACE` desactivado, `glDepthMask(GL_FALSE)`.
    - `float scale = (float)guardianAttackTicks / duration;` (0..1)
    - Color 1:1: `r = 0.25f + scale * 0.75f`, `g = 0.125f + scale * 0.75f`, `b = 0.50f - scale * 0.45f` (morado/cian → amarillo → rojo intenso), dibujando 2 planos cruzados rotatorios desde el ojo del Guardian hasta `guardianLaserTarget` con UV scroll `-age * 1.5f`. Restaurar `glDepthMask(GL_TRUE)` y `GL_BLEND`!
- **Maldición de `ElderGuardian` (`0x00b90011`, `0x01222461`)**:
  - Cada **`1200` ticks (60s)** si el jugador (no Creative) está en radio **`50.0f`** (`distSq < 2500.0f`):
    - Aplica `MobEffect::DIG_SLOWDOWN` (Mining Fatigue III, `amp = 2`) por **`6000` ticks (5 min)** al jugador.
    - Reproduce `mob.elderguardian.curse` (`mob/guardian/curse.fsb`).
    - Dispara callback `onElderCurse()` en `renderer.cpp` → activa `gElderGhostTimer = 3.0f` que dibuja el **fantasma translúcido de `ElderGuardian`** (`textures/entity/guardian_elder.png` / modelo) acercándose y desvaneciéndose en el centro del HUD durante 3 segundos!
  - **Efecto `Mining Fatigue` (`MobEffect::DIG_SLOWDOWN`) en picado (`renderer.cpp`)**:
    - En `evaluateBlockMining`: si el jugador tiene `DIG_SLOWDOWN` con nivel `lvl = amp + 1`, multiplicar velocidad de picado por `std::pow(0.3f, lvl)` (`0.3` / `0.09` / `0.0027` para I/II/III), y para `DIG_SPEED` (Haste) multiplicar por `1.0f + 0.2f * lvl`.

---

## 6. Spawning Natural 4A y Huevos de Spawn

- **`Spawner.cpp`**:
  - `EnderMan::checkSpawnRules` (`0x00b8d6ab`): si `region.getDimension().getId() == DimensionId::TheEnd` → retornar **`true`** (ignora luz; `TheEndDimension` ya tiene PopCap `80.0f` superficie para `Monster` y `TheEndBiome` tiene `EnderMan(10, 4-4)`!).
  - `Guardian` en océano profundo: en `Biome::deepOcean` (`OceanBiome` / `Biome.cpp`), asegurar entrada `MobSpawnerData(EntityType::Guardian, 1, 2, 4)` en `_waterFriendlies` (o comprobación de `Biome::deepOcean` en `Spawner.cpp`) y `Guardian::checkSpawnRules` (`0x00b90a27`): `difficulty > 0 && (rng.nextInt(5) == 0 || region.canSeeSky(pos))` dentro del agua.
- **Huevos de spawn en `renderer.cpp:6255+`**: confirmar/añadir casos `38=EnderMan`, `49=Guardian`, `50=ElderGuardian`, `54=Shulker`, `55=Endermite`.

---

## 7. Gate Obligatorio de 4A (#72)

1. `cmake --build build -j$(nproc)` (`BUILD_EXIT=0`).
2. `(cd build && timeout 6s ./minecraftpe >/dev/null 2>&1); echo "TEST_A_EXIT=$?"` (`124`).
3. `(cd build && timeout 45s ./minecraftpe --bench-chunks --bench-world worlds/_smoke_test --bench-seed 12345 --bench-frames 30 >/dev/null 2>&1); TBE=$?; rm -rf build/worlds/_smoke_test; echo "TEST_B_EXIT=$TBE"` (`0`).
