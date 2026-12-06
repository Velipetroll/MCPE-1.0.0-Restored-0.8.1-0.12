# Fase 4B + 4C — Jefes (`WitherBoss` + `EnderDragon`), `EndDragonFight`, Proyectiles Especiales, HUD de Jefes y Efectos

> **Fuentes verificadas 1:1**: desensamblado Thumb-2 de `reference/1.0.2.1/libminecraftpe.so` (`WitherBoss::aiStep` `0x00affa19`, `WitherBoss::newServerAiStep` `0x00b00cf9`, `WitherBoss::_performRangedAttack` `0x00b01a71`, `WitherBoss::reloadHardcoded` `0x00aff6e9`, `WitherBoss::getArmorValue` `0x00b03883`, `WitherBoss::getExperienceReward` `0x00b03991`, `EnderDragon::aiStep` `0x00b89c89`, `DragonFlamingGoal::tick` `0x00acab11`, `EnderDragon::tickDeath` `0x00b8c459`, `EndDragonFight` `0x00cf78b1..0x00cfa4e9`), `assets/resource_packs/vanilla/models/mobs.json`, `assets/behavior_packs/vanilla/entities/{wither_boss,enderdragon,dragonfireball}.json`, y código ya presente (`SpikeFeature.cpp`, `EndPodiumFeature.cpp`, `TheEndBiomeDecorator.cpp`, `ProjectileTntSystem.h`, `Gui.cpp`).

---

## 1. Texturas y Sonidos Verificados Físicamente en `assets/`

- **WitherBoss**: `textures/entity/wither_boss/wither.png` (`64×64`), `textures/entity/wither_boss/wither_invulnerable.png` (`64×64`), `textures/entity/wither_boss/wither_armor.png` (`64×64`); sonidos `mob/wither/{idle1..4,hurt1..4,death,shoot,spawn}.fsb`.
- **EnderDragon & EndCrystal**: `textures/entity/dragon/dragon.png` (`256×256`), `textures/entity/dragon/dragon_eyes.png` (`256×256`), `textures/entity/dragon/dragon_exploding.png` (`256×256`), `textures/entity/endercrystal/endercrystal.png` (`128×64`), `textures/entity/endercrystal/endercrystal_beam.png` (`16×256`), `textures/items/dragon_fireball.png`; sonidos `mob/enderdragon/{growl1..4,hit1..4,wings1..6,end}.fsb`.
- **HUD Jefes**: `textures/gui/newgui/EventBars.png` (`16×16`).

---

## 2. `MobType::WitherBoss` + `WitherSkull` (Sub-fase 4B-1)

### 2.1 Extensión de `MobType`, `WorldMobEntity` y `EntityDefinitionRegistry`
- Añadir `MobType::WitherBoss` y `MobType::EnderDragon` en `MobSystem.h` (mapeados a `EntityType::WitherBoss` ↔ `"minecraft:wither.boss"` y `EntityType::Dragon` ↔ `"minecraft:dragon"`, ya listos en `EntityDefinitionRegistry.cpp:231-232`).
- Campos en `WorldMobEntity` (`MobSystem.h`):
  ```cpp
  // WitherBoss
  int witherInvulnTicks = 0;         // 200t carga inicial invulnerable
  int witherPhase = 1;               // 1 (HP > 50%) / 2 (HP <= 50%, isPowered=true)
  bool witherSummonedSkeletons = false;
  int witherHeadCooldown[3] = { 40, 20, 30 }; // 0=central, 1=izq, 2=der
  int witherMissedShots[3] = { 0, 0, 0 };
  float witherHeadYaw[2] = { 0.0f, 0.0f };    // rotación cabezas laterales
  float witherHeadPitch[2] = { 0.0f, 0.0f };
  int witherDestroyBlocksTimer = 0;  // 20t tras recibir daño
  int witherRegenTicks = 0;          // +1 HP cada 20t
  int witherDashCooldown = 0;        // Fase 2 dash destructivo
  int witherDeathTicks = 0;          // 200t animación muerte

  // EnderDragon
  int dragonPhase = 0;               // 0=HoldingPattern, 1=StrafePlayer, 2=LandingApproach, 3=Landing, 4=SittingScanning, 5=SittingFlaming, 6=Takeoff, 7=ChargePlayer, 8=Dying
  float dragonFlapTime = 0.0f;
  float dragonOldFlapTime = 0.0f;
  int dragonPhaseTicks = 0;
  int dragonSittingDamage = 0;       // despega si >= 50 (25% de 200 HP)
  int dragonFlameCount = 0;          // máx 4 ataques por posada
  int dragonDeathTicks = 0;          // 0..200t
  int dragonHealCrystalIdx = -1;     // índice de EndCrystal activo en 32m
  Vec3 dragonHealCrystalPos = Vec3::ZERO;
  bool dragonHasHealBeam = false;
  float dragonOrbitAngle = 0.0f;
  bool dragonClockwise = true;
  Vec3 dragonTargetPos = Vec3::ZERO;
  Vec3 dragonPosHistory[64];         // buffer circular de latencia (0x00b8a03c)
  float dragonYawHistory[64] = {};
  int dragonHistoryIdx = 0;
  bool dragonHistoryInit = false;
  ```

### 2.2 Invocación por Estructura T (`renderer.cpp`)
- Al colocar un cráneo de Wither Skeleton (`Item::mSkull` con `aux == 1`, `SkullBlock` en `placePos`):
  - Comprobar si hay **3 cráneos de Wither** en línea (eje X o eje Z) descansando sobre una T de **4 `Block::mSoulSand`** (3 en la barra superior + 1 debajo del centro, con aire a izquierda y derecha de la base).
  - Si coincide: borrar los 7 bloques (`FullBlock::AIR`), actualizar chunks, y spawnear `MobType::WitherBoss` centrado sobre la base con `witherInvulnTicks = 200` y `maxHealth` según dificultad!

### 2.3 Atributos, Fases y Comportamiento 1:1 (Verificados en `0x00affa18..0x00b01d50`)
- **HP por dificultad (`0x00aff6e9`)**: `Easy = 300`, `Normal = 450`, `Hard = 600`.
- **Defensas**: armadura innata **`4`** (`0x00b03883`, reduce ~16% daño melee), `fire_immune = true`, `fallDamage = 0.0`, `canBeAffected = false`, hitbox `1.0 × 3.0`, render escala **`2.0f`**, regenera **`+1 HP` cada `20` ticks** (`1s`).
- **Carga Invulnerable (`200` ticks = 10s, `0x00affa18`)**:
  - Inmune a todo daño mientras `witherInvulnTicks > 0`; su salud visual progresa de `maxHealth/3` hasta `maxHealth` (o de `0` a `maxHealth`).
  - Flota suavemente, emite `Smoke` + `MobSpell`.
  - Al llegar a `0`: **explosión radio `7.0f`** (`0x40e00000` en `0x00affc30`, con fuego y destrucción de bloques) + sonido **`mob.wither.spawn`** (`mob/wither/spawn.fsb`)!
- **Fase 1 (`HP > maxHealth / 2`)**:
  - Vuela libremente (`vy *= 0.6f`), se mantiene a ~`10..15m` por encima y alrededor del objetivo (jugador o cualquier mob **no-muerto** en radio `70m`).
  - Las 3 cabezas disparan `ThrownType::WitherSkull` (`mob.wither.shoot`, `vol=3.0`):
    - Cabeza central (`0`, cada ~40t) apunta al jugador/objetivo principal; cabezas laterales (`1`, `2`, cada `20..40t`) apuntan a objetivos cercanos o al principal.
    - **Calavera Negra** (normal): velocidad `18.0` m/s, `8` daño (`Normal`) / `12` (`Hard`), explosión `R=1.0`, aplica **`MobEffect::WITHER` II (`amp=1`)** durante `200t` (10s Normal) / `800t` (40s Hard).
    - **Calavera Azul (`isDangerous`)**: tras 3 fallos o `1%` prob., velocidad `13.5` m/s, destruye bloques respetando `canDestroy` (todo menos `Bedrock`, `EndPortal`, `EndPortalFrame`, `EndGateway`, `Barrier`).
  - Tras recibir daño (`witherDestroyBlocksTimer = 20t`): rompe bloques destructibles en `±1 × (0..3) × ±1` alrededor del Wither.
- **Fase 2 (`HP <= maxHealth / 2`, `0x00b00e10..0x00b00f62`)**:
  - Al entrar en fase 2: **explosión radio `7.0f`** (`0x00b00e10`), activa **`isPowered = true`**.
  - **Inmune 100% a flechas** (`Arrow` rebota con 0 daño).
  - En Normal/Hard (`difficulty >= 2`): invoca **3 `MobType::WitherSkeleton`** alrededor (`0x00b00f02..0f62`, `EntityType 0x110b30`, `cmp r9, #3`) una sola vez (`witherSummonedSkeletons = true`).
  - **Dash destructivo**: cada `5..7s` embiste a gran velocidad (`16.0` m/s) hacia el jugador rompiendo bloques destructibles (`canDestroy`) a su paso.
- **Muerte (`0x00affeea`, `200` ticks)**:
  - Flota temblando con humo, al completar `200t` dispara explosión final `R=7.0f`, sonido `mob.wither.death`, drop `loot_tables/entities/wither_boss.json` (**1 `Item::mNetherStar`**) y **`50` XP** (`0x00b03991`).

### 2.4 Modelo y Renderer 1:1 de `WitherBoss` (`mobs.json`, `0x0123e791..0x0123f299`)
- **`WitherBossModelData` (`64×64`, 6 partes)**:
  - `upperBodyPart1` piv `(0, 0, 0)`: `(-10, 3.9, -0.5) 20×3×3 uv(0,16)`.
  - `upperBodyPart2` piv `(-2, 6.9, -0.5)`: espina `(0, 0, 0) 3×10×3 uv(0,22)` + 3 costillas `(-4, 1.5/4.0/6.5, 0.5) 11×2×2 uv(24,22)`. Animación: `xRot = (0.065f + 0.05f * cos(ageTicks * 0.1f)) * kPi`.
  - `upperBodyPart3` piv `(0, 0, 0)`: `(0, 0, 0) 3×6×3 uv(12,22)` (sigue curvatura de `upperBodyPart2`).
  - `head1` piv `(0, 4, 0)`: `(-4, -4, -4) 8×8×8 uv(0,0)`.
  - `head2` piv `(-9, 6, -1)`: `(-3, -4, -3) 6×6×6 uv(32,0)`.
  - `head3` piv `(9, 6, -1)`: `(-3, -4, -3) 6×6×6 uv(32,0)`.
- **Escala y Texturas**:
  - Escala base **`2.0f`** (durante `witherInvulnTicks > 0`, multiplicada por factor swell `1.0 - (invuln/220)*0.5` o hinchamiento Creeper).
  - Si `witherInvulnTicks > 0 && (witherInvulnTicks > 80 || ((witherInvulnTicks / 5) & 1) != 1)` → `textures/entity/wither_boss/wither_invulnerable.png`, si no `wither.png`.
  - Si `isPowered`: segunda pasada inflada (`+0.5f`) con **`textures/entity/wither_boss/wither_armor.png`**, `GL_BLEND` (`GL_ONE, GL_ONE`), `glDepthMask(GL_FALSE)` y UV scroll exacto **`u = cos(ageTicks * 0.02f) * 3.0f`, `v = ageTicks * 0.01f`** (`0x0123f0f5`), restaurando estado GL al terminar.

---

## 3. `MobType::EnderDragon`, `DragonFireball`, `AreaEffectCloud` y `EndDragonFight` (Sub-fase 4B-2)

### 3.1 Modelo Articulado `EnderDragonModelData` (`256×256`, `0x0112dd19`, `0x01212f75`)
- Texturas verificadas: `textures/entity/dragon/dragon.png`, `textures/entity/dragon/dragon_eyes.png` (pasada emisiva), `textures/entity/dragon/dragon_exploding.png` (pasada de disolución en muerte).
- **Partes jerárquicas**:
  - `body` (`24×24×64` + 3 crestas dorsales `2×4×12`), `neck` (×5 segmentos `10×10×10` con cresta `2×4×6` curvados con `dragonPosHistory`), `head` (`16×16×16` + hocico `12×5×16` + orejas + fosas nasales) + `jaw` (`12×4×16`, se abre durante `SittingFlaming`/`StrafePlayer`), `wing` (`56×8×8` + membrana `56×1×56`) + `wingTip` (`56×4×4` + membrana `56×1×56`) izquierdo y derecho (aleteo sinusoidal con `dragonFlapTime`), patas delanteras y traseras, y `tail` (×12 segmentos `10×10×10` curvados con `dragonPosHistory`).
- **Pasada de ojos emisivos (`dragon_eyes.png`)**: `GL_ONE, GL_ONE` + `glDepthMask(GL_FALSE)` sobre `head`.
- **Efectos de muerte (`dragonDeathTicks > 0`, `200` ticks, `0x01213ab1`)**:
  - Haces prismáticos aditivos (`GL_SRC_ALPHA, GL_ONE`) girando desde el centro del dragón (creciendo en cantidad con `t = dragonDeathTicks / 200.0f`, colores blanco → magenta `1.0, 0.0, 1.0`).
  - Overlay `dragon_exploding.png` + explosiones `HugeExplosion` / `Explode`.

### 3.2 Daño Multiparte 1:1 & Física del Dragón
- **`200 HP`**, `knockback_resistance = 100.0f`, `fire_immune = true`, `fallDamage = 0.0`, `isPushable = false`, `canBeAffected = false`, `mNoPhysics = true`.
- **Daño multiparte (`EnderDragon::reallyHurt` `0x00b8bc61`)**:
  - Calcular `headPos = m.pos + forwardDir * 4.5f + Vec3(0, 1.0f, 0)` (radio `2.2f`):
    - Si el impacto (raycast melee o proyectil) está dentro del radio de la cabeza → **`100%` del daño** (`1.0x`).
    - Si golpea cuerpo/alas/cola → **`25%` del daño** (`std::max(1, damage / 4)`).
  - Si está posado (`dragonPhase == SittingScanning || dragonPhase == SittingFlaming`): **inmune a flechas** (`Arrow` rebota prendida en fuego).
- **Destrucción de bloques (`checkWalls` `0x00b8b459`)**: al moverse en vuelo, rompe bloques dentro de su AABB excepto `Bedrock`, `Obsidian`, `EndStone`, `IronFence`, `EndPortal`, `EndPortalFrame`, `EndGateway`, `DragonEgg`.

### 3.3 Máquina de 8 Estados 1:1 (`0x00b89c89`, `0x00acab11`)
- **`0 = HoldingPattern`**: orbita el centro `(0, 75..90, 0)` a radio `42m` (`dragonOrbitAngle`); cada vuelta tiene probabilidad de cambiar a `StrafePlayer` (si jugador en rango `<= 150m`) o `LandingApproach` (especialmente al quedar pocos cristales).
- **`1 = StrafePlayer`**: se acerca al jugador a ~`32m`, abre mandíbula y tras `20t` dispara **`ThrownType::DragonFireball`** (`textures/items/dragon_fireball.png`, sin gravedad, vel `22.0` m/s, reflejable con melee como `LargeFireball`), luego vuelve a `HoldingPattern`.
- **`2 = LandingApproach` → `3 = Landing`**: desciende en espiral hacia el podio central `(0, podiumY + 4, 0)` y aterriza en `(0, podiumY + 1, 0)`.
- **`4 = SittingScanning`** (`IDLE = 100t`, `ATTACK_RANGE = 20m`, `CHARGE_RANGE = 150m`): gira la cabeza hacia el jugador; si jugador `< 20m` → `SittingFlaming`; si pasan `100t` sin jugador cerca → `Takeoff` (o `ChargePlayer` si `< 150m`).
- **`5 = SittingFlaming`** (`DragonFlamingGoal` `0x00acab10`): `WARMUP = 10t`, `ROAR = 40t` (`mob.enderdragon.growl`), `FLAME = 200t`, máx **`4`** ciclos por posada; emite 8 partículas `DragonBreath`/tick y spawnea un **`AreaEffectCloud`** (`radius = 5.0f` `0x40a00000`, `duration = 200t`) en el suelo frente a la cabeza.
- **`6 = Takeoff`**: despega si `dragonFlameCount >= 4` O si recibe **`>= 50` daño** (`25%` HP) posado, regresando a `HoldingPattern`.
- **`7 = ChargePlayer`**: embiste directamente hacia el jugador (`10` daño melee + knockback fuerte al contacto), recuperación `10t` → `HoldingPattern`.
- **`8 = Dying`** (`200` ticks, `0x00b8c459`): vuela hacia `(0, podiumY + 6, 0)`, asciende lentamente girando con haces de luz y sonido `mob.enderdragon.end`; entre ticks `151..200` suelta **`12,000` XP** (primera muerte) o **`500` XP** (muertes posteriores) y notifica `EndDragonFight::onDragonKilled()`.

### 3.4 `AreaEffectCloud` (`DragonBreath`) y Recolección con Frasco Vacío
- Añadir struct `AreaEffectCloudEntity` en `ProjectileTntSystem.h` (o `MobSystem.h`): `{ Vec3 pos; float radius; float maxRadius; int durationTicks; int ageTicks; bool isDragonBreath; int potionAux; float damageCooldown; }`.
- Actualización a 20 Hz: emite partículas `DragonBreath` (púrpura/magenta `#DC00EF`) dentro de `radius`; cada `10t` inflige **`6` daño mágico** a jugadores dentro del disco `radius` (salvo Creative).
- **Recolección 1:1 (`renderer.cpp`)**: al hacer click derecho con **`Item::mGlass_bottle`** si hay un `AreaEffectCloud` con `isDragonBreath == true` dentro de `cloud.radius + 2.5f` de la posición/mira del jugador:
  - Consume 1 `mGlass_bottle`, añade 1 **`Item::mDragon_breath`** al inventario, reproduce sonido `random.drink`/`bottle`, y reduce `cloud.radius -= 1.0f` (elimina la nube si `radius < 0.5f`).

### 3.5 `EndDragonFight` (Arena del End, 10 Pilares, Curación, Portal, Huevo, Gateway y Respawn)
- Crear módulo limpio (en `handheld/src/common/world/level/dimension/end/EndDragonFight.{h,cpp}` o integrado en `renderer.cpp` + `ProjectileTntSystem.h`, **recomendado `EndDragonFight.{h,cpp}` en `CMakeLists.txt`** para mantener `renderer.cpp` limpio):
  - **Inicialización al entrar en `DimensionId::TheEnd`**:
    - Calcula los **10 pilares** con **`TheEndBiomeDecorator::getSpikesForLevel(level)`** (`SpikeFeature::EndSpike`), asegura que cada pilar está colocado con `SpikeFeature::place` y spawnea su **`EndCrystal`** en `(spike.centerX + 0.5, spike.height + 1.0, spike.centerZ + 0.5)` (evitando duplicados si ya existe uno en radio 2m).
    - Determina `podiumPos = BlockPos(0, podiumY, 0)` (top sólido en `(0,0)` clamped a `[56..72]`, default `64`) y coloca el podio inactivo con **`EndPodiumFeature(false).place(region, podiumPos, rng)`**.
    - Spawnea `MobType::EnderDragon` en `(0.5, 110.0, 0.5)` si `!dragonKilled && !hasActiveDragon`.
  - **Haz de Curación (`endercrystal_beam.png`, `0x00b8ae09`)**:
    - En `MobManager::update`, el dragón busca el `EndCrystal` vivo más cercano en radio **`32m`**; si existe, se cura **`+1 HP` cada 10 ticks** y guarda `dragonHasHealBeam = true, dragonHealCrystalPos = crystalPos`.
    - En `MobManager::render` / `ProjectileTntSystem`, dibuja el haz cilíndrico animado con **`textures/entity/endercrystal/endercrystal_beam.png`** (`16×256`, UV scroll) desde el cristal hasta el dragón.
    - Al explotar un `EndCrystal` en `renderer.cpp` / `ProjectileTntSystem`: si era el cristal que curaba al dragón (`dist < 34m`), inflige **`10` de daño** al `EnderDragon` (`onCrystalDestroyed` `0x00b8c181`)!
  - **Al morir el dragón (`setDragonKilled` `0x00cfa081`)**:
    - Activa el portal de salida: **`EndPodiumFeature(true).place(region, podiumPos, rng)`**.
    - Si es la 1ª muerte (`!previouslyKilled`): coloca **`Block::mDragonEgg`** en `podiumPos.above(4)`!
    - Genera un **`EndGateway`** en radio `96m` (ángulo `gatewayCount * 2π / 20`): cápsula de `Block::mBedrock` con `Block::mEndGateway` en el centro y `EndGatewayBlockEntity` configurado con destino a islas exteriores (`cos*1000, 75, sin*1000`).
    - Marca `dragonKilled = true; previouslyKilled = true;` y reconstruye los chunks afectados.
  - **Respawn con 4 `EndCrystal` (`tryRespawn` `0x00cf918d`)**:
    - Cuando `dragonKilled == true` y el jugador coloca un `EndCrystal` en el borde del podio (`dist <= 5m` de `podiumPos`), comprobar si existen 4 `EndCrystal` en los 4 lados cardinales del borde (`(±3, +1, 0)` y `(0, +1, ±3)` respecto a `podiumPos`, tolerancia `1.5m`).
    - Si están los 4: inicia animación de respawn (~`100` ticks = 5s), desactiva el portal con `EndPodiumFeature(false)`, reconstruye los 10 pilares y los 10 `EndCrystal`, consume los 4 cristales del borde con explosión visual y spawnea un nuevo `MobType::EnderDragon`!

---

## 4. HUD de Jefes, Cielo del Wither y Efectos de Estado (Sub-fase 4C)

### 4.1 Barra de Jefe en HUD (`Gui.cpp` + `renderer.cpp`)
- Añadir en `GuiContext` (`Gui.h` / `GuiContext`):
  ```cpp
  bool hasBossBar = false;
  std::string bossName;      // "Wither" o "Ender Dragon"
  float bossHealthFrac = 0.0f; // 0.0..1.0
  ```
- En `renderer.cpp` (cada frame): consultar `mobManager.getActiveBossInfo(playerPos, name, frac)` (busca `WitherBoss` o `EnderDragon` vivo en radio `128m`) y poblar `gGuiContext.hasBossBar/bossName/bossHealthFrac`.
- En `Gui::renderHud` (`Gui.cpp`): si `ctx->hasBossBar`, dibujar en la parte superior centrada (`barW = 182`, `barH = 5`, `x = (guiW - barW) / 2`, `y = 14`):
  - Título centrado encima (`y = 4`, texto blanco con sombra).
  - Fondo oscuro (`textures/gui/newgui/EventBars.png` con tinte oscuro `0.25, 0.08, 0.28`) y relleno proporcional `barW * bossHealthFrac` usando **`textures/gui/newgui/EventBars.png`** con tinte púrpura/magenta de MCPE 1.0 (`0.82f, 0.16f, 0.88f`).

### 4.2 Oscurecimiento de Cielo con `WitherBoss` (`renderer.cpp`)
- Cuando `mobManager.hasActiveWither(c.mPos, 128.0f)` es `true` en el Overworld/Nether, oscurecer el color de cielo/niebla (`skyR *= 0.42f; skyG *= 0.36f; skyB *= 0.45f;`) y reducir ligeramente `sunFactor` para reproducir el ambiente sombrío característico del Wither.

### 4.3 Efectos `Wither` (Daño + Corazones Negros), `Levitation` y `Mining Fatigue`
- **`MobEffect::WITHER`** (`renderer.cpp` + `Gui.cpp`):
  - En el tick de efectos del jugador (`renderer.cpp`): si tiene `MobEffect::WITHER`, cada `max(1, 40 >> amp)` ticks inflige **`1` daño letal** (`EntityDamageCause::Wither`, a diferencia de `POISON` que se detiene en 1 HP!).
  - Añadir `bool playerHasWither = false; bool playerHasPoison = false;` a `GuiContext`, poblados desde `c.mPlayer->hasEffect(*MobEffect::WITHER)` / `POISON`.
  - En **`Gui::renderHearts` (`Gui.cpp:242`)**:
    - Si `ctx->playerHasWither`: dibujar los corazones llenos/medios en **negro/carbón** (`r=0.18f, g=0.15f, b=0.18f`) para que el jugador distinga inmediatamente el efecto Wither en el HUD!
    - Si `ctx->playerHasPoison` (y no Wither): corazones verde oliva (`r=0.52f, g=0.72f, b=0.18f`).
- **`MobEffect::LEVITATION`** (ya diseñado en 4A): verificar que eleva suavemente al jugador (`~0.9 * (amp + 1)` b/s) y limpia `fallDistance`.
- **`MobEffect::DIG_SLOWDOWN` (Mining Fatigue)** (ya diseñado en 4A): verificar multiplicador `pow(0.3f, amp + 1)` en `evaluateBlockMining`.

---

## 5. Gate Obligatorio de 4B + 4C (#72)

1. Verificar existencia física de todas las texturas/sonidos usados (solo las rutas listadas en §1 y #72).
2. `cmake --build build -j$(nproc)` (`BUILD_EXIT=0`).
3. `(cd build && timeout 6s ./minecraftpe >/dev/null 2>&1); echo "TEST_A_EXIT=$?"` (`124`).
4. `(cd build && timeout 45s ./minecraftpe --bench-chunks --bench-world worlds/_smoke_test --bench-seed 12345 --bench-frames 30 >/dev/null 2>&1); TBE=$?; rm -rf build/worlds/_smoke_test; echo "TEST_B_EXIT=$TBE"` (`0`).
