# Fase 3B — Mobs Pasivos, Neutrales, Aldeanos y Gólems (15 Mobs 1:1)

> **Fuentes verificadas 1:1**: `reference/1.0.2.1/libminecraftpe.so`, `docs/extraction/mobs-render-audio-physics.md`, `docs/extraction/mobs-ai.md`, `assets/resource_packs/vanilla/models/mobs.json`, `assets/behavior_packs/vanilla/entities/*.json` y verificación física directa de todos los `.png`/`.tga` y `.fsb` en `assets/`.

---

## 1. Micro-ajustes Previos de 3A (3 líneas)

Antes de añadir los 15 mobs, aplicar 3 precisiones 1:1 detectadas al cerrar 3A:
1. `handheld/src/common/world/level/Spawner.cpp:152` (Slime en pantano): sustituir `static_cast<float>(region.getDimension().getMoonPhase()) * 0.125f` por `region.getDimension().getMoonBrightness()` (luna llena = `1.0f`, luna nueva = `0.0f`).
2. `handheld/src/common/world/level/Spawner.cpp:167-169` (`Blaze` / `Silverfish`): `Blaze::isDarkEnoughToSpawn` (`0x00b88fef`) y `Silverfish::isDarkEnoughToSpawn` (`0x00b93e1d`) retornan siempre `true` → `return difficulty > 0;`.
3. `handheld/src/common/world/level/biome/Biome.cpp:397` (`Biome::getMobs`): añadir `if (EntityClassTree::isTypeInstanceOf(category, EntityType::Ambient)) { return _ambientFriendlies; }` antes de `DEBUG_FAIL("Unknown category")`.

---

## 2. Extensión de `MobType`, `WorldMobEntity`, Huevos de Spawn y Gólems

### 2.1 `enum class MobType` (`handheld/src/common/client/game/MobSystem.h`)
Añadir las **15 nuevas entradas**:
- `Wolf`, `Ocelot`, `Rabbit`, `Horse`, `Donkey`, `Mule`, `SkeletonHorse`, `ZombieHorse`, `MushroomCow`, `Squid`, `Bat`, `PolarBear`, `Villager`, `IronGolem`, `SnowGolem`.

### 2.2 Campos nuevos en `WorldMobEntity` (`MobSystem.h`)
```cpp
int variant = 0;            // Horse color (0..6), Ocelot (0..3), Rabbit (0..5), Villager prof (0..4)
int markVariant = 0;        // Horse markings (0..4)
int horseArmorTier = 0;     // 0=none, 1=leather, 2=iron, 3=gold, 4=diamond
uint32_t horseArmorRgb = 0xA06540; // Leather armor tint
bool isTamed = false;
bool isSitting = false;
bool isAngry = false;
bool isChested = false;
bool isResting = false;     // Bat hanging on ceiling
bool isStanding = false;    // PolarBear stomp / Horse rear
float standingAnim = 0.0f;  // 0..1 (6 ticks)
bool isWet = false;         // Wolf wet darkening & shake
bool isShaking = false;
float shakeAnim = 0.0f;
uint8_t collarColor = 14;   // Wolf collar Palette index (default 14 = red)
float tentacleAngle = 0.0f; // Squid tentacle opening
float oldTentacleAngle = 0.0f;
float xBodyRot = 0.0f;      // Squid pitch
float zBodyRot = 0.0f;      // Squid roll
float jumpCompletion = 0.0f;// Rabbit hop anim (0..1)
int attackAnimTicks = 0;    // IronGolem 10-tick arm swing
int offerFlowerTicks = 0;   // IronGolem 400-tick poppy offer
float jumpStrength = 0.7f;  // Horse jump_strength (0.4..1.0)
bool riddenByPlayer = false;// Player riding Pig/Horse/Donkey/Mule/SkeletonHorse/ZombieHorse
int targetMobId = -1;       // Para IronGolem / SnowGolem / Wolf atacando a otro mob
```

### 2.3 Mapeo 1:1 `MobType` ↔ `EntityType` y Huevos de Spawn
- Actualizar `mobTypeToEntityType`, `entityTypeToMobType` e `isSupported` en `MobSystem.cpp` para incluir los 15 mobs (así `Spawner` spawnea automáticamente `Wolf` en Taiga, `Ocelot` en Jungle, `Rabbit` en Forest/Taiga/Desert/Ice, `Horse` en Plains/Savanna, `MushroomCow` en MushroomIsland, `Squid` en Ocean/River, `Bat` en cuevas, `PolarBear` en Ice!).
- En `handheld/src-client/win/renderer.cpp:6125-6140` (MobPlacerItem / Spawn Egg aux IDs), añadir los 15 casos exactos de `EntityTypes.h`:
  - `14`: `Wolf`, `15`: `Villager`, `16`: `MushroomCow`, `17`: `Squid`, `18`: `Rabbit`, `19`: `Bat`, `20`: `IronGolem`, `21`: `SnowGolem`, `22`: `Ocelot`, `23`: `Horse`, `24`: `Donkey`, `25`: `Mule`, `26`: `SkeletonHorse`, `27`: `ZombieHorse`, `28`: `PolarBear`.
- **Construcción de Gólems al colocar calabaza (`renderer.cpp`)**:
  - Al colocar `Block::mPumpkin` o `Block::mLitPumpkin` en `pos`:
    - Si `pos.below()` y `pos.below(2)` son `Block::mSnow` → borrar los 3 bloques y spawnear `MobType::SnowGolem` en `pos.below(2) + (0.5, 0, 0.5)`.
    - Si `pos.below()` y `pos.below(2)` son `Block::mIronBlock` y los dos laterales en X (`±1`) o en Z (`±1`) de `pos.below()` son `Block::mIronBlock` → borrar los 5 bloques y spawnear `MobType::IronGolem` en `pos.below(2) + (0.5, 0, 0.5)`.

---

## 3. Catálogo 1:1 de los 15 Mobs (Atributos, Texturas Verificadas, Audio, Físicas, Interacciones, Drops y XP)

> Todas las rutas de textura y `.fsb` han sido verificadas físicamente en `assets/resource_packs/vanilla/textures/entity/` y `assets/sounds/mob/`.
> **¡ATENCIÓN a las dimensiones reales de textura!** (difieren de la cabecera de `mobs.json` en 3 mobs):
> - **`bat.png`**: **`64×64`**
> - **`villager/*.png`**: **`64×64`**
> - **`snow_golem.png`**: **`64×64`**
> - **`polarbear.png`**: **`128×64`**
> - **`iron_golem.png`** y **`horse/*.png` / `horse/armor/*`**: **`128×128`**
> - Resto (`wolf`, `cat`, `rabbit`, `mooshroom`, `squid`): **`64×32`**.

| Mob | Hitbox `W×H` (Escala render) | HP / Vel / Daño | Texturas Verificadas (físicas) | Audio `getMobEntityName` (SoundEngine) | Drops (`loot_tables/entities/`) & XP | Físicas y Mecánicas Clave 1:1 |
|---|---|---|---|---|---|---|
| **`Wolf`** | `0.6×0.8` (`1.0` / bebé `0.5`) | `8` (domado `20`), vel `0.3`, dmg `3` (domado `4`) | `wolf/wolf.png`, `wolf/wolf_angry.png`, `wolf/wolf_tame.tga` (`64×32`, collar teñido con `Palette[collarColor]`) | `"wolf"` (`step` propio, `shake`) | `wolf.json` (vacío); XP `1-2` (adulto) | Domar con `Bone` (`prob 0.33`, corazones/humo, pasa a `maxHealth=20`, `collarColor=14` rojo). Click derecho domado sin comida → alternar `isSitting`. Carne cruda/cocida/rotten_flesh cura y reproduce (si HP lleno). `DyePowder` tiñe collar (16 colores). Mojarse en agua → `isWet` (oscurece `0.75..1.0`) y al salir sacude (`shake` + partículas `Splash`). Neutral: si le golpean salvaje, `isAngry = true` y alerta lobos cercanos (20m). Domado sigue dueño (`FollowOwnerGoal`, TP >12m) y defiende (`OwnerHurtByTarget`/`OwnerHurtTarget`). |
| **`Ocelot`** | `0.6×0.7` (`1.0` / bebé `0.5`) | `10` (domado `20`), vel `0.3`, dmg `3` | `cat/ocelot.png` (`0`), `cat/blackcat.png` (`1`), `cat/red.png` (`2`), `cat/siamese.png` (`3`) (`64×32`) | `"ocelot"` | `ocelot.json` (vacío); XP `1-2` | **`fallDamage = 0.0`**. Salvaje huye del jugador (`AvoidMobTypeGoal`) salvo si sostiene pescado crudo (`mFish_raw_cod`/`mFish_raw_salmon`). Domar con pescado crudo (`prob 0.33`) → `isTamed = true`, `variant = 1 + rand%3`, `maxHealth = 20`. Click derecho domado → `isSitting`. Ahuyenta Creepers (`AvoidMobTypeGoal` en Creeper). |
| **`Rabbit`** | `0.67×0.67` (**`0.6`** / bebé **`0.4`**) | `3`, vel `0.3` | `rabbit/brown.png` (`0`), `white.png` (`1`), `blackrabbit.png` (`2`), `white_splotched.png` (`3`), `gold.png` (`4`), `salt.png` (`5`), **`toast.png`** (`nameTag=="Toast"`) (`64×32`) | `"rabbit"` | `rabbit.json` (`rabbit_hide`, `rabbit`+`furnace_smelt`, `rabbit_foot` 10% +looting); XP `1-2` | Variante por bioma al spawnear (`Desert`→`4` gold, `Ice/Snow`→`1/3`, resto `0/2/5`). Movimiento por saltos (`getJumpPower = 0.5f`, anima `jumpCompletion`). Huye de Player/Wolf/Monster. Comida crianza: `carrot`, `golden_carrot`, `yellow_flower`. |
| **`Horse`** | `1.4×1.6` (`1.0`, potro `0.5→1.0`) | `15..30`, vel `0.1125..0.3375`, `jumpStrength 0.4..1.0` | Base `0..6`: `horse/horse_{white,creamy,chestnut,brown,black,gray,darkbrown}.png`; Marcas `0..4`: `horse/horse_markings_{none,white,whitefield,whitedots,blackdots}.png`; Armadura `1..4`: `horse/armor/horse_armor_{leather.tga,iron.png,gold.png,diamond.png}` (`128×128`) | `"horse"` (paso `wood`/`soft`, `mad`, `saddle`, `armor`, `jump`, `land`, `eat`, `gallop`, `breathe`) | `horse.json` (`leather 0..2`) + silla/armadura si lleva; XP `1-2` | **`causeFallDamage = 0.5x`**, `mMaxAutoStep = 1.0f`, `isPushable = !riddenByPlayer`, `onLadder = false`. Doma: montar sin domar corcovea (`RunAroundLikeCrazyGoal`) y doma tras varios intentos/comida (`wheat`, `sugar`, `apple`, `golden_carrot`, `golden_apple`). Equipar `Saddle` (`isSaddled`) y `HorseArmorItem` (`horseArmorTier 1..4`). Montado con silla: control directo del jugador (WASD + salto `Space` con `jumpStrength`, `Shift` desmonta). |
| **`Donkey`** | `1.4×1.6` (render **`0.87`**) | `15..30`, vel `0.175`, `jumpStrength 0.5` | `horse/donkey.png` (`128×128`, muestra `MuleEarL/R`, oculta `Ear1/2`) | `"donkey"` | `horse.json` + cofre/silla; XP `1-2` | Igual que `Horse`, sin marcas ni armadura; click derecho con `Chest` cuando domado activa `isChested = true` (muestra `Bag1/2` y sonido `add.chest`). |
| **`Mule`** | `1.4×1.6` (render **`0.92`**) | `15..30`, vel `0.175`, `jumpStrength 0.5` | `horse/mule.png` (`128×128`, muestra `MuleEarL/R`) | `"mule"` | `horse.json` + cofre/silla; XP `1-2` | Igual que `Donkey` (puede llevar cofre y silla, no cría). |
| **`SkeletonHorse`** | `1.4×1.6` (`1.0`) | `15`, vel `0.2`, `jumpStrength 0.4..1.0` | `horse/horse_skeleton.png` (`128×128`, alpha-test) | `"skeletonhorse"` | `skeleton_horse.json` (`bone 0..2`); XP `1-2` | No-muerto (`UndeadMob`), montable si domado, daño caída `0.5x`. |
| **`ZombieHorse`** | `1.4×1.6` (`1.0`) | `15`, vel `0.2`, `jumpStrength 0.4..1.0` | `horse/horse_zombie.png` (`128×128`) | `"zombiehorse"` | `zombie_horse.json` (`rotten_flesh 0..2`); XP `1-2` | No-muerto (`UndeadMob`), daño caída `0.5x`. |
| **`MushroomCow`** | `0.9×1.3` (`1.0` / bebé `0.5`) | `10`, vel `0.25` | `cow/mooshroom.png` (`64×32`) + 3 bloques `red_mushroom` en lomo/cabeza (adulto) | `"mushroomcow"` (`step` propio, `milk`, `shear`) | `cow.json` (adulto); XP `1-2` | Igual que `Cow` + click derecho con `Bowl` → `MushroomStew` (estofado de champiñones); con `Bucket:0` → `Bucket:1` (leche); con `Shears` → suelta `5` `Block::mRedMushroom`, sonido `shear` y transforma el mob en `MobType::Cow`! |
| **`Squid`** | `0.95×0.95` (`1.0` / bebé `0.5`) | `10`, vel `0.2` | `squid.png` (`64×32`) | `"squid"` | `squid.json` (`dye:0` ink sac `1..3` +looting); XP `1-2` | **`WaterBoundPathNavigation`**, `breathesAir = false, breathesWater = true` (se ahoga fuera del agua tras 15s = 2 daño/s). En agua nada 3D abriendo/cerrando tentáculos (`tentacleAngle` sinusoidal) y orientando `xBodyRot`/`zBodyRot` hacia la dirección de nado; fuera del agua cae con gravedad `-0.08f`. Emite `Bubble` al nadar. |
| **`Bat`** | `0.5×0.9` (render **`0.35`**) | `6`, vel `0.1` | `bat.png` (**`64×64`**) | `"bat"` (`takeoff`) | `bat.json` (vacío); XP **`0`** | **Vuelo 3D**, **`fallDamage = 0.0`**, **`isPushable = false`**. Al volar amortigua `vy *= 0.6f` y cambia destino aéreo aleatorio cada ~30t. Si hay bloque sólido justo encima y sin jugador `< 4m`, se posa (`isResting = true`, cabeza abajo `body.xRot = PI`, alas plegadas); si el jugador se acerca `< 4m` o se rompe el techo, despega (`isResting = false`, sonido `takeoff`). |
| **`PolarBear`** | `1.3×1.4` (render **`1.2`** / bebé `0.5`) | `30`, vel `0.25`, dmg `6` | `polarbear.png` (**`128×64`**) | `"polarbear"` (`step` propio, `mob.warning`, bebé `ambient.baby`) | `polar_bear.json` (`fish` 75% / `salmon` 25% `0..2` +looting); XP `1-2` | **`getWaterSlowDown() = 0.98f`** (`0x00af65b9`, nada casi sin frenarse!). Neutral: si golpeado o si un adulto está cerca de un bebé y el jugador se acerca `< 8m`, entra en modo hostil (`mob.warning`), persigue y al atacar se yergue (`isStanding`, `standingAnim 0..1` en 6t, `StompAttackGoal`). |
| **`Villager`** | `0.6×1.8` (render **`0.9375`** / bebé `0.5`) | `20`, vel `0.5` | `villager/{farmer,librarian,priest,smith,butcher}.png` (`variant 0..4`, **`64×64`**) | `"villager"` | *(ninguno)*; XP **`0`** | `eyeHeight = 1.62f` (bebé `0.81f`). `setCanOpenDoors(true)`. Al spawnear elige `variant = rng.nextInt(5)`. *(Nota 1:1: el trading de aldeanos estaba stubbed en 1.0.2.1; no inventar UI de trading).* |
| **`IronGolem`** | `1.4×2.9` (`1.0`) | **`100`**, vel `0.25`, dmg **`7..21`** | `iron_golem.png` (**`128×128`**) | `"irongolem"` (`walk` propio, `throw`) | `iron_golem.json` (`iron_ingot 3..5`, `red_flower 0..2`); XP **`0`** | **`kbRes = 1.0f`** (0 knockback), **`fallDamage = 0.0`**, **sin `FloatGoal`** (se hunde y camina por el fondo). Ataca automáticamente monstruos hostiles cercanos en radio 16m (`DefendVillageTargetGoal`) o al jugador si lo ataca (si no es creado por jugador); al golpear dispara `attackAnimTicks = 10`, sonido `throw` y lanza al blanco hacia arriba (`vel.y = +8.0f`). Balanceo lateral `setupRotations` al caminar y render de amapola cuando `offerFlowerTicks > 0`. |
| **`SnowGolem`** | `0.4×1.8` (`1.0`) | `4`, vel `0.2`, dmg `0` (bola nieve; `3` vs Blaze en 3C) | `snow_golem.png` (**`64×64`**) + bloque `pumpkin` a escala **`0.625f`** en la cabeza si `!isSheared` | `"snowgolem"` (`shoot`, `shear`) | `snowman.json` (`snowball 0..15`); XP **`0`** | **`fallDamage = 0.0`**. Ataca monstruos hostiles en radio 10m lanzando bolas de nieve (`ProjectileTntSystem` + sonido `shoot`). Al moverse, si `biome.mTemperature < 0.81f` y el bloque bajo sus pies es aire sobre sólido, coloca `Block::mSnowLayer`. Si está en agua/lluvia o `biome.mTemperature > 1.0f` sufre `1` daño por segundo. Click derecho con `Shears` → `isSheared = true` (quita la calabaza). |

---

## 4. Geometrías y Animaciones Exactas (`mobs.json` → `MobSystem.cpp`)

> **Fórmula exacta de conversión `mobs.json` (Y-arriba) → `MobModelPart` (Y-abajo, igual que Pig/Cow/Sheep/Spider en `MobSystem.cpp`)**:
> Dado un hueso con `piv = [px, py, pz]` y cubo `origin = [ox, oy, oz]`, `size = [sx, sy, sz]`:
> - `part.pivX = px`, `part.pivY = 24.0f - py`, `part.pivZ = pz`
> - `boxX = ox - px`, `boxY = (24.0f - (oy + sy)) - part.pivY = py - (oy + sy)`, `boxZ = oz - pz`
> - Pasar `(texW, texH)` **exactos verificados en §3** (`bat=64×64`, `villager=64×64`, `snowgolem=64×64`, `polarbear=128×64`, `irongolem=128×128`, `horse=128×128`, resto `64×32`).

1. **`WolfModelData` (`64×32`, 8 partes)**:
   - `head` piv `(-1, 13.5, -7)`: cajas `(-3, -3, -2) 6×6×4 uv(0,0)`, orejas `(-3, -5, 0)` y `(1, -5, 0) 2×2×1 uv(16,14)`, hocico `(-1.5, 0, -5) 3×3×4 uv(0,10)`.
   - `body` piv `(0, 14, 2)`: `(-4, -2, -3) 6×9×6 uv(18,14)`, `xRot = PI/2` (o `PI/4` sentado).
   - `upperBody` piv `(-1, 14, 2)`: `(-4, -3, -3) 8×6×7 uv(21,0)`, `xRot = PI/2`.
   - `leg0..3` piv `(-2.5/0.5, 16, 7/-4)`: `(-1, 0, -1) 2×8×2 uv(0,18)`.
   - `tail` piv `(-1, 12, 8)`: `(-1, 0, -1) 2×8×2 uv(9,18)` (`xRot` proporcional a `health/maxHealth` si domado: `0.55f + 0.02f * health * PI/4` ≈ `0.55..1.72 rad`; `yRot = isAngry ? 0 : cos(wp*0.6662)*1.4*ws`).
   - Sentado (`isSitting`): baja torso/patas traseras (`leg0/1 xRot = 1.5*PI`, `leg2/3 xRot = 1.85*PI`, `body xRot = PI/4`).
   - Collar: cuando `isTamed`, textura `wolf_tame.tga` (base normal + tinte `Palette[collarColor]` en las zonas del collar, o segunda pasada teñida limpia).
2. **`OcelotModelData` (`64×32`, 8 partes)**:
   - `head` piv `(0, 15, -9)`: cabeza `5×4×5 uv(0,0)`, nariz `3×2×2 uv(0,24)`, orejas `1×1×2 uv(0,10)/(6,10)`.
   - `body` piv `(0, 12, -10)` `4×16×6 uv(20,0)` (`xRot = PI/2`), `tail1` piv `(0, 15, 8)` `1×8×1 uv(0,15)` (`xRot = 0.9f`), `tail2` piv `(0, 20, 13)` `1×8×1 uv(4,15)`, `backLegL/R` `2×6×2 uv(8,13)`, `frontLegL/R` `2×10×2 uv(40,0)`.
   - Estados: sentado (`isSitting`) inclina `body` `45°`, baja `tail2` plano y adelanta patas; normal balancea patas con `cos(wp*0.6662)*ws`.
3. **`RabbitModelData` (`64×32`, 12 partes)**:
   - Escala global `isBaby ? 0.4f : 0.6f`.
   - Huesos exactos de `mobs.json`: `rearFootLeft/Right` (`2×1×7`), `haunchLeft/Right` (`2×4×5`, rot `-20°`), `body` (`6×5×10`, rot `-20°`), `frontLegLeft/Right` (`2×7×2`, rot `-10°`), `head` (`5×4×5`), `earRight/Left` (`2×5×1`, yaw `±15°`), `tail` (`3×3×2`), `nose` (`1×1×1`).
   - Salto: `float j = std::sin(jumpCompletion * kPi);` rota `haunch` `+50°*j`, `rearFoot` `-40°*j`, `frontLeg` `-21°*j`.
4. **`HorseModelData` (`128×128`, 39 partes exactas de `mobs.json`)**:
   - `Body` (`10×10×24`), `TailA/B/C`, 4 patas de 3 segmentos (`Leg1A..4C`), `Neck`, `Head`, `UMouth`, `LMouth`, `Mane`, `Ear1/2` (Horse/SkeletonHorse/ZombieHorse) vs `MuleEarL/R` (Donkey/Mule), `Bag1/2` (solo si `isChested`), `Saddle/B/C/L/L2/R/R2/MouthL/R/MouthLine/R/HeadSaddle` (solo si `isSaddled`).
   - Escala por tipo (`HorseRenderer::scale` `0x01225759`): Horse/Skeleton/Zombie `1.0f`, Donkey `0.87f`, Mule `0.92f` (× `0.5f` si `isBaby`).
   - Multi-capa en `render()`: (1) textura base (`horse_*` / `donkey` / `mule` / `horse_skeleton` / `horse_zombie`), (2) si `Horse` y `markVariant > 0`: overlay con `GL_BLEND` + `GL_POLYGON_OFFSET_FILL` usando `horse_markings_*`, (3) si `Horse` y `horseArmorTier > 0`: overlay con `horse_armor_*` (teñido con `horseArmorRgb` si `leather`).
5. **`MushroomCow`**: reutiliza `cowModel` con `textures/entity/cow/mooshroom.png` + si `!isBaby`, dibuja 3 `Block::mRedMushroom` (dos sobre el lomo y uno sobre la cabeza usando `GuiComponent::drawBlock3DModel` o quads cruzados de `red_mushroom` trasladados a `body` y `head`).
6. **`SquidModelData` (`64×32`, 9 partes)**:
   - `body` piv `(0, 12, 0)`: `(-6, -8, -6) 12×16×12 uv(0,0)` + `tentacle1..8` en círculo radio `5` cada `45°` (`2×18×2 uv(48,0)`), rotando `xRot = tentacleAngle`.
   - `setupRotations`: rota X `xBodyRot`, rota Y `zBodyRot`.
7. **`BatModelData` (`64×64`, 8 partes jerárquicas)**:
   - Escala **`0.35f`**. `head` (`6×6×6`) + `rightEar/leftEar` (`3×4×1`); `body` (`6×12×6` + membrana `10×16×1 uv(0,34)`) + `rightWing/leftWing` (`10×16×1`) + `rightWingTip/leftWingTip` (`8×12×1`).
   - `isResting`: `translate(0, -0.1, 0)`, `body.xRot = PI`, alas plegadas (`yRot = ±1.25f`). Volando: `translate(0, cos(age*6.0f)*0.1f, 0)`, aleteo `wing.yRot = cos(age*26.0f) * PI * 0.25f`, `wingTip.yRot = wing.yRot * 0.5f`.
8. **`PolarBearModelData` (`128×64`, 6 partes)**:
   - Escala **`1.2f`** (bebé `0.6f`). `head` (`7×7×7` + hocico `5×3×3` + orejas `2×2×1`), `body` (`14×14×11` + `12×12×10`), `leg0/1` (`4×10×8`), `leg2/3` (`4×10×6`).
   - `standingAnim` (`0..1`): `body.xRot = PI/2 - standingAnim * PI * 0.35f`, levanta cabeza y patas delanteras al erguirse.
9. **`VillagerModelData` (`64×64`, 6 partes)**:
   - Escala **`0.9375f`** (bebé `0.5f` con cabeza grande). `head` (`8×10×8`) + `nose` (`2×4×2`), `body` (`8×12×6` + túnica `8×18×6 inf=0.5`), `arms` (3 cajas cruzadas rot `-0.75 rad`), `leg0/1` (`4×12×4`, `cos(wp*0.6662)*0.7*ws`).
10. **`IronGolemModelData` (`128×128`, 6 partes)**:
    - `body` (`18×12×11` + cintura `9×5×6 inf=0.5`), `head` (`8×10×8` + nariz `2×4×2`), `arm0/1` (`4×30×6`), `leg0/1` (`6×16×5`).
    - Marcha `triangleWave(wp, 13.0f)`; ataque (`attackAnimTicks > 0`): `arm0/1.xRot = -2.0f + 1.5f * triangleWave(ticks, 10.0f)`; `offerFlowerTicks > 0`: `arm0.xRot = -0.8f` + dibuja `Block::mRedFlower` en la mano. Balanceo lateral del torso en Z (`setupRotations`).
11. **`SnowGolemModelData` (`64×64`, 5 partes, `inf=-0.5`)**:
    - `head` (`8×8×8`), `arm1/2` (`12×2×2`), `piece1` (`10×10×10`), `piece2` (`12×12×12`).
    - Si `!isSheared`: dibuja bloque `Block::mPumpkin` a escala **`0.625f`** centrado sobre `head`.

---

## 5. Integración de Montura y Control del Jugador (`renderer.cpp` + `MobSystem.cpp`)

- Añadir soporte limpio en `MobManager` y `renderer.cpp`:
  - `int mRiddenMobId = -1;` en `renderer.cpp` (o `MobManager::getRiddenMob()`).
  - Click derecho en `Pig` (`isSaddled`) o `Horse`/`Donkey`/`Mule`/`SkeletonHorse`/`ZombieHorse`:
    - Si `Horse`/`Donkey`/`Mule` no domado y manos vacías: monta y cada ~2s intenta domar (partículas corazones si domado, humo y desmonta si falla).
    - Si domado y sin silla y jugador sostiene `Item::mSaddle` → equipa silla (`isSaddled = true`, consume 1, sonido `saddle`).
    - Si `Horse` domado y sostiene `HorseArmorItem` → equipa armadura (`horseArmorTier = 1..4`, sonido `armor`).
    - Si `Donkey`/`Mule` domado y sostiene `Block::mChest` → `isChested = true` (sonido `add.chest`).
    - Si montado con silla: posiciona cámara/jugador sobre el asiento del mob (`pos + Vec3(0, seatY, 0)`), WASD dirige al mob (en `Pig` requiere sostener `carrotOnAStick`), `Space` dispara salto con `jumpStrength` (en equinos), `Shift` desmonta limpiamente.

---

## 6. Checklist de Verificación Obligatoria para 3B (Regla #33 / #34)

Antes de reportar 3B terminada a `@investigador`:
1. Confirmar que todas las rutas de texturas y sonidos referenciadas existen físicamente en `assets/`.
2. `cmake --build build -j$(nproc)` → exit `0`.
3. **Test A**: `(cd build && timeout 6s ./minecraftpe)` → exit `124` (sin `SIGSEGV`/`SIGABRT`/asserts).
4. **Test B**: `(cd build && timeout 45s ./minecraftpe --bench-chunks --bench-world worlds/_smoke_test --bench-seed 12345 --bench-frames 30) && rm -rf build/worlds/_smoke_test` → exit `0`, sin crashes ni errores de mapping/categoría.
