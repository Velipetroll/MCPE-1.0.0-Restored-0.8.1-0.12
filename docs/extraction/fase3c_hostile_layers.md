# Fase 3C — Hostiles Overworld/Nether (11 Mobs), Capas `HumanoidMobRenderer`, `ElytraModel` y `renderLeash`

> **Fuentes verificadas 1:1**: `reference/1.0.2.1/libminecraftpe.so` (`ElytraModel` `0x0112cd99`/`0x0112cefd`, `MobRenderer::renderLeash` `0x012324bd`, `HumanoidMobRenderer` `0x01225b4d..0x012276e1`), `docs/extraction/mobs-render-audio-physics.md`, `docs/extraction/mobs-ai.md`, `assets/resource_packs/vanilla/models/mobs.json`, `assets/behavior_packs/vanilla/entities/*.json` y verificación física de todos los `.png`/`.tga`/`.fsb` en `assets/`.

---

## 1. Mapeo Canónico de Entidades 3C (`EntityDefinitionRegistry.cpp`)

Asegurar que `canonicalIdForType()` y `entityTypeForCanonicalId()` coinciden 1:1 con el `minecraft:identifier.id` real de los JSON en `assets/behavior_packs/vanilla/entities/`:
- `EntityType::Slime` ↔ `"minecraft:slime"`
- `EntityType::LavaSlime` ↔ `"minecraft:magmacube"` (`magmacube.json`)
- `EntityType::CaveSpider` ↔ `"minecraft:cavespider"` (`cavespider.json`)
- `EntityType::Silverfish` ↔ `"minecraft:silverfish"`
- `EntityType::ZombieVillager` ↔ `"minecraft:zombie_villager"`
- `EntityType::Husk` ↔ `"minecraft:husk"` (`zombie_husk.json`)
- `EntityType::Stray` ↔ `"minecraft:skeleton.stray"` (`stray.json`)
- `EntityType::WitherSkeleton` ↔ `"minecraft:skeleton.wither"` (`wither.json`)
- `EntityType::Witch` ↔ `"minecraft:witch"`
- `EntityType::Ghast` ↔ `"minecraft:ghast"`
- `EntityType::Blaze` ↔ `"minecraft:blaze"`

---

## 2. Extensión de `MobType`, `WorldMobEntity` y Huevos de Spawn (`MobSystem.{h,cpp}`, `renderer.cpp`)

### 2.1 11 Nuevos `MobType` (`MobSystem.h`)
Añadir: `Slime`, `LavaSlime`, `CaveSpider`, `Silverfish`, `ZombieVillager`, `Husk`, `Stray`, `WitherSkeleton`, `Witch`, `Ghast`, `Blaze`.

### 2.2 Campos Nuevos en `WorldMobEntity` (`MobSystem.h`)
```cpp
int slimeSize = 1;            // Slime / LavaSlime: 4 (large), 2 (medium), 1 (small)
float squish = 0.0f;          // Slime / LavaSlime squish actual
float oSquish = 0.0f;         // squish tick anterior
float slimeJumpDelay = 0.5f;  // tiempo hasta próximo salto
bool isConverting = false;    // ZombieVillager curándose (SHAKING)
float convertTimer = 0.0f;    // 180..300s (3600..6000 ticks)
bool isCharging = false;      // Ghast cargando fireball / Blaze en llamas (CHARGED)
float chargeTimer = 0.0f;
int blazeBurstLeft = 0;       // Blaze ráfaga de 3 SmallFireball
float blazeBurstTimer = 0.0f;
float witchDrinkTimer = 0.0f; // Witch bebiendo poción defensiva
int witchHeldPotionAux = -1;  // ID poción en mano de Witch
bool hasWeakness = false;     // Para curación de ZombieVillager con Golden Apple
ItemInstance armorSlots[4];   // 0=Helmet, 1=Chestplate (o Elytra), 2=Leggings, 3=Boots
ItemInstance heldItem;        // Ítem en mano derecha (arco, espada oro/piedra/hierro, poción)
bool isLeashed = false;
bool leashedToPlayer = false;
Vec3 leashAnchor = Vec3::ZERO;
```

### 2.3 Huevos de Spawn (`renderer.cpp:6125`) y `Spawner`
- Añadir los 11 aux IDs exactos de `EntityTypes.h` al `switch` de `MobPlacerItem` en `renderer.cpp`:
  - `37=Slime`, `39=Silverfish`, `40=CaveSpider`, `41=Ghast`, `42=LavaSlime`, `43=Blaze`, `44=ZombieVillager`, `45=Witch`, `46=Stray`, `47=Husk`, `48=WitherSkeleton`.
- Registrar los 11 en `mobTypeToEntityType` / `entityTypeToMobType` / `isSupported` de `MobSystem.cpp` para que `Spawner` los genere naturalmente según bioma (`Slime` en Swamp/SlimeChunk, `Witch`, `Husk` en Desert, `Stray` en Ice, `ZombieVillager` 20% vía `MobSpawnUtils::spawnZombie`, `Ghast`/`LavaSlime` en Nether).
- Al spawnear mobs con `equipmentTable` (`Zombie`, `Husk`, `Skeleton`, `Stray`, `WitherSkeleton`, `PigZombie`), invocar `LootTableManager::getInstance().getLootTable(eff.equipmentTable)` para equipar `heldItem` y `armorSlots` (con probabilidad vanilla de `zombie_equipment.json`, `skeleton_gear.json`, `wither_skeleton_gear.json`, `zombie_pigman_gear.json`).

---

## 3. Catálogo 1:1 de los 11 Mobs Hostiles (Atributos, Texturas Verificadas, Audio, Físicas, Drops y XP)

> **¡ATENCIÓN a extensiones `.tga` y dimensiones reales verificadas físicamente en `assets/`!**
> - `.tga`: `textures/entity/blaze.tga` (`64×32`), `textures/entity/ghast/ghast_shooting.tga` (`64×32`), `textures/entity/slime/magmacube.tga` (`64×32`), `textures/entity/spider/cave_spider.tga` (`64×32`).
> - `64×128`: `textures/entity/witch.png`.
> - `64×64`: `textures/entity/zombie_villager/zombie_{farmer,librarian,priest,smith,butcher}.png`.
> - `64×32`: `slime.png`, `silverfish.png`, `ghast.png`, `husk.png`, `stray.png`, `stray_overlay.png`, `wither_skeleton.png`.

| Mob | Hitbox `W×H` (Escala render) | HP / Vel / Daño | Texturas Verificadas | Audio `getMobEntityName` | Drops (`loot_tables/entities/`) & XP | Mecánicas y Físicas 1:1 |
|---|---|---|---|---|---|---|
| **`Slime`** | `0.51*sz × 0.51*sz` (`sz∈{4,2,1}`) | `16 / 4 / 1`, vel `0.25/0.22/0.21`, dmg `4/2/0` | `textures/entity/slime/slime.png` (`64×32`, núcleo + capa translúcida `slime.armor`) | `"slime"` (`squish.big` si `sz>1`, `squish.small` si `sz<=1`) | `slime.json` (`slime_ball 0..2`, solo `sz==1`); XP **`slimeSize`** (`4/2/1`) | Spawn natural elige `sz∈{1,2,4}` (pesos 1:1:1). Salta con `slime_keep_on_jumping` / `slime_attack` / `slime_float`; al aterrizar `squish = -0.5f` + sonido squish + partículas `Slime`. **Al morir con `sz > 1`**: genera `2 + rand()%3` hijos de tamaño `sz / 2` con offset `±0.25f`. |
| **`LavaSlime`** (Magma Cube) | `0.51*sz × 0.51*sz` (`sz∈{4,2,1}`) | `16 / 4 / 1`, vel `0.25/0.22/0.2`, dmg `6/4/3` | `textures/entity/slime/magmacube.tga` (`64×32`) | `"lavaslime"` (`squish.big`/`squish.small`) | `magma_cube.json` (`magma_cream 0..1`, `sz>1`); XP **`slimeSize`** | **`fire_immune = true`**, **`fallDamage = 0.0`**, **`isInLava = false`** (sin drag en lava, `0x00b91b61`), **`jumpFromGround`: `vy = 0.42f + 0.1f * sz`** (`0x00b91b2d`). Divide al morir si `sz > 1`. |
| **`CaveSpider`** | `0.7×0.5` (render **`0.7`**) | `12`, vel `0.3`, dmg `2` | `textures/entity/spider/cave_spider.tga` (`64×32`) | `"cavespider"` (`step` propio) | `spider.json`; XP `5` | Reutiliza `spiderModel` a escala `0.7f`, `getFlipDegrees = 180°`, `WallClimberPathNavigation`, inmune a telaraña. Al golpear jugador (Normal/Hard) aplica `MobEffect::poison` (`7s` Normal / `15s` Hard). |
| **`Silverfish`** | `0.4×0.3` (`1.0`) | `8`, vel `0.25`, dmg `1` | `textures/entity/silverfish.png` (`64×32`) | `"silverfish"` (`step` propio) | `silverfish.json` (vacío); XP `5` | `getFlipDegrees = 180°`. Al ser golpeado sin morir, despierta bloques `Block::mMonsterStoneEgg` en `±5×±3×±5` convirtiéndolos en aire y spawneando `Silverfish` (`SilverfishWakeUpFriendsGoal`). |
| **`ZombieVillager`** | `0.6×1.8` (`1.0` / bebé `0.5`) | `20`, vel `0.23` (bebé `0.35`), dmg `3` | `textures/entity/zombie_villager/zombie_{farmer,librarian,priest,smith,butcher}.png` (`variant 0..4`, **`64×64`**) | `"zombievillager"` (`step`, `remedy`, `unfect`) | `zombie.json`; XP `5` (bebé `12`) | Arde al sol (solo adulto). **Curación 1:1**: si recibe poción de debilidad (`hasWeakness = true`) y jugador hace click derecho con `Item::mApple_gold`, inicia `isConverting = true`, `convertTimer = 180 + rand%120`s, sonido `remedy`, tiembla `cos(ageTicks*3.25)*0.25*PI`; al llegar a 0 emite sonido `unfect` y se transforma en `MobType::Villager` conservando `variant` (profesión) e `isBaby`. |
| **`Husk`** | `0.6×1.8` (`1.0` / bebé `0.5`) | `20`, vel `0.23` (bebé `0.35`), dmg `3` | `textures/entity/zombie/husk.png` (`64×32`) | `"husk"` (`step` propio) | `zombie.json`; XP `5` (bebé `12`) | **NO arde al sol** (`burnsInDaylight = false`). Al golpear jugador aplica `MobEffect::hunger` (`30s`). |
| **`Stray`** | `0.6×1.95` (`1.0`) | `20`, vel `0.25`, dmg flecha `3` | `textures/entity/skeleton/stray.png` + capa externa `textures/entity/skeleton/stray_overlay.png` (`64×32`) | `"stray"` (`step` propio) | `stray.json` (`bone`, `arrow`, tipped slowness arrow); XP `5` | Arde al sol (`burnsInDaylight = true`). Dispara flechas que aplican `MobEffect::movementSlowdown` (`30s`) al jugador. |
| **`WitherSkeleton`** | `0.72×2.0` (render **`1.2`**) | `20`, vel `0.25`, dmg `4` (`+4` espada piedra) | `textures/entity/skeleton/wither_skeleton.png` (`64×32`) | `"witherskeleton"` (`step` propio) | `wither_skeleton.json` (`coal`, `bone`, `skull:1` 2.5%+looting); XP `5` | **`fire_immune = true`**, no arde al sol, equipado con `Item::mSword_stone`. Ataque cuerpo a cuerpo aplica `MobEffect::wither` (`10s`, 1 daño/2s). |
| **`Witch`** | `0.6×1.8` (render **`0.9375`**) | `26`, vel `0.25` | `textures/entity/witch.png` (**`64×128`**) | `"witch"` (`drink`, `throw`) | `witch.json` (`glass_bottle`, `glowstone_dust`, `gunpowder`, `redstone`, `spider_eye`, `sugar`, `stick`); XP `5` | Bebe poción (`drink`, 1.6s, `witchDrinkTimer`) si arde (Fire Resistance), sumergida (Water Breathing) o `health < maxHealth` (Healing). A rango `<= 10m` lanza `ThrownPotion` (`throw`, `Slowness`/`Poison`/`Harming`/`Weakness`, vía `ProjectileTntSystem`) y emite partículas `WitchSpell`. |
| **`Ghast`** | `4.0×4.0` (render **`4.5`**) | `10`, vuela | `textures/entity/ghast/ghast.png` (normal) / `textures/entity/ghast/ghast_shooting.tga` (`isCharging`, `64×32`) | `"ghast"` (`warn`, `shoot`) | `ghast.json` (`gunpowder`, `ghast_tear`); XP `5` | **`fire_immune = true`**, **`fallDamage = 0.0`**, **vuelo 3D sin gravedad** (`drag = 0.91f`). En rango `<= 64m` con LoS carga `1.0s` (`isCharging = true`, sonido `warn`) y dispara `LargeFireball` (`shoot`) hacia el jugador. |
| **`Blaze`** | `0.5×1.8` (`1.0`) | `20`, vel `0.23`, dmg melee `6` | `textures/entity/blaze.tga` (`64×32`) | `"blaze"` (`shoot`, `fire`) | `blaze.json` (`blaze_rod 0..1` +looting, `killed_by_player`); XP **`10`** | **`fire_immune = true`**, **`fallDamage = 0.0`**, **`hurt_when_wet = true`** (1 daño/s en agua/lluvia; bolas de nieve infligen **`3` daño**!). Flota suave (`vy *= 0.6f`) y asciende al tener objetivo. Emite `LargeSmoke` continuo y `MobFlame` cuando `isCharging`. Carga `3s` y dispara **ráfaga de 3 `SmallFireball`** (cada `0.3s`, sonido `shoot`), luego cooldown `5s`. |

---

## 4. Proyectiles de Fuego 1:1 (`ProjectileTntSystem.h` + `renderer.cpp`)

Añadir a `ProjectileTntSystem::ThrownType` (`handheld/src-client/win/ProjectileTntSystem.h`):
- **`ThrownType::LargeFireball`** (Ghast):
  - Sin gravedad (`gravity = 0.0f`), drag `0.95f` con aceleración dirigida (velocidad constante ~`14.0` m/s), textura `textures/items/fireball.png` (o quad brillante escala `1.0f`).
  - **Reflejable 1:1**: en `renderer.cpp`, cuando el jugador hace click izquierdo (ataque melee), comprobar raycast contra los `LargeFireball` activos en radio `4.5m`; si acierta, invertir su velocidad hacia la dirección de mirada del jugador (`vel = lookDir * 20.0f`, `fromPlayer = true`)!
  - Al impactar bloque, jugador o mob: explota con radio `1.0f` (`onExplosion` + prende bloques `Block::mFire` en superficie adyacente).
- **`ThrownType::SmallFireball`** (Blaze):
  - Sin gravedad, velocidad ~`18.0` m/s con pequeña dispersión (`±0.06`), escala `0.45f`.
  - Al impactar entidad no inmune al fuego: `5` de daño + prende fuego (`5s` / `100` ticks).
  - Al impactar bloque sólido: si la cara adyacente es aire, coloca `Block::mFire`.
- **Integración Snowball vs Blaze**: al impactar `ThrownType::Snowball` en un `MobType::Blaze`, infligir **`3` de daño** (en vez de `0`).

---

## 5. Geometrías Exactas de los Modelos 3C (`MobSystem.cpp`)

1. **`SlimeModelData` (`64×32`)**:
   - Núcleo opaco: `cube` `(-3, 17, -3) 6×6×6 uv(0,16)`, `eye0` `(-3.3, 18, -3.5) 2×2×2 uv(32,0)`, `eye1` `(1.3, 18, -3.5) 2×2×2 uv(32,4)`, `mouth` `(0, 21, -3.5) 1×1×1 uv(32,8)`.
   - Capa translúcida (`GL_BLEND`, `GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA`, `glDepthMask(GL_FALSE)`): `outerCube` `(-4, 16, -4) 8×8×8 uv(0,0)`.
   - Escala `SlimeRenderer::scale` (`0x0123a9f9`): `f1 = (float)slimeSize`, `f2 = squish / (f1 * 0.5f + 1.0f)`, `f3 = 1.0f / (f2 + 1.0f)` → `glScalef(f3 * f1, (1.0f / f3) * f1, f3 * f1)`.
2. **`LavaSlimeModelData` (`64×32`)**:
   - 8 rebanadas `bodyCube_0..7` (`8×1×8`, `uv`: `(0,0),(0,1),(24,10),(24,19),(0,4),(0,5),(0,6),(0,7)`), cada una desplazada en Y por `(i - 4) * 1.7f * std::max(0.0f, squish)` + `insideCube` `4×4×4 uv(0,16)`. Misma escala squish que `Slime`.
3. **`SilverfishModelData` (`64×32`, 10 partes exactas de `mobs.json`)**:
   - `bodyPart_0..6` y `bodyLayer_0..2` con animación `yRot = cos(ageTicks*0.9 + i*0.15*PI)*PI*0.05*(1+abs(i-2))` y desplazamiento X `sin(...)*PI*0.2*abs(i-2)*kPxScale`.
4. **`ZombieVillagerModelData` (`64×64`, 6 partes)**:
   - `head` (`8×10×8` + nariz `2×4×2`, `inf=0.25`), `body` (`8×12×6` + túnica `8×18×6`, `inf=0.5`), `rightArm`/`leftArm` (`4×12×4 uv(44,38)`, pose brazos levantados `-PI/2`), `rightLeg`/`leftLeg` (`4×12×4 uv(0,22)`).
5. **`WitchModelData` (`64×128`, 11 partes)**:
   - Base `VillagerModelData` (`texH = 128`!), + `wart` en nariz `1×1×1 inf=-0.25`, + `hat` (`10×2×10 uv(0,64)`), `hat2` (`7×4×7 uv(0,76)` rot `[-3,0,1.5]`), `hat3` (`4×4×4 uv(0,87)` rot `[-6,0,3]`), `hat4` (`1×2×1 uv(0,95) inf=0.25` rot `[-12,0,6]`). Escala `0.9375f`.
6. **`GhastModelData` (`64×32`, 10 partes)**:
   - Escala **`4.5f`**. `body` `16×16×16 uv(0,0)` + `tentacles_0..8` (`2×{9,11,8,9,13,11,12,12,13}×2` en rejilla 3×3 exacta de `mobs.json`), oscilación `xRot = 0.2f * sin(ageTicks * 0.3f + i) + 0.4f`.
7. **`BlazeModelData` (`64×32`, 13 partes)**:
   - `head` `8×8×8 uv(0,0)` + 12 varillas `2×8×2 uv(0,16)`:
     - Anillo 0 (`i=0..3`): `a = ageTicks * PI * -0.1f + i * PI * 0.5f`, radio `9.0f`, `y = -2.0f + cos((i*2 + ageTicks)*0.25f)`.
     - Anillo 1 (`i=4..7`): `a = ageTicks * PI * 0.03f + (i-4) * PI * 0.5f + PI*0.25f`, radio `7.0f`, `y = 2.0f + cos((i*2 + ageTicks)*0.25f)`.
     - Anillo 2 (`i=8..11`): `a = ageTicks * PI * -0.05f + (i-8) * PI * 0.5f + 0.47f`, radio `5.0f`, `y = 11.0f + cos((i*1.5f + ageTicks)*0.5f)`.
8. **`Stray` capa externa**: tras dibujar `skeletonModel` con `stray.png`, dibujar segunda pasada inflada (`+0.25f`) con `textures/entity/skeleton/stray_overlay.png` (`GL_BLEND` + alpha-test).

---

## 6. Capas `HumanoidMobRenderer`, `ElytraModel` y `renderLeash`

### 6.1 Armaduras (`armor1` / `armor2`), Glint, Ítems en Mano y Cabeza Bebé
- **Modelos de armadura** (`HumanoidArmorModelData`, `64×32`):
  - `armor1` (`inf = +1.0f`): `head` (helmet), `body` + `rightArm` + `leftArm` (chestplate), `rightLeg` + `leftLeg` (boots).
  - `armor2` (`inf = +0.5f`): `body` + `rightLeg` + `leftLeg` (leggings).
- **Texturas físicas verificadas**:
  - Leather (`ArmorMaterial::CLOTH`): `textures/models/armor/leather_1.tga` / `leather_2.tga` (con tinte cuero `0xA06540` por defecto o color teñido del `ArmorItem`).
  - Chain: `textures/models/armor/chain_1.png` / `chain_2.png`.
  - Iron: `textures/models/armor/iron_1.png` / `iron_2.png`.
  - Gold: `textures/models/armor/gold_1.png` / `gold_2.png`.
  - Diamond: `textures/models/armor/diamond_1.png` / `diamond_2.png`.
- **Glint encantado**: si `item.isEnchanted()`, dibujar pasada adicional con `GL_BLEND`, `glBlendFunc(GL_SRC_COLOR, GL_ONE)`, `glDepthFunc(GL_EQUAL)`, color `(0.50f, 0.25f, 0.80f, 1.0f)` y traslación UV en `GL_TEXTURE` (`age * 0.15f`), restaurando `GL_DEPTH_FUNC = GL_LEQUAL` y `GL_MODELVIEW`!
- **Ítem en mano derecha**: si `!mob.heldItem.isNull()`, empujar matriz hasta la punta de `rightArm` (`translate(piv), rotate(armRot), translate(0, 10*kPxScale, -2*kPxScale)`) y renderizar el ítem (`GuiComponent::drawItem3D` / billboard 3D texturizado del ítem en mano).
- **Escala cabeza bebé humanoide**: en `Zombie`/`Husk`/`PigZombie`/`ZombieVillager` cuando `isBaby`, renderizar `head`/`hat` a escala **`0.75f`** (con desplazamiento Y `16*kPxScale` sobre el cuerpo escalado `0.5f`) — exacto a `HumanoidModel::render` / `HuskModel::render` (`0x0121e5a9`).
- **Tercera persona del jugador (`renderer.cpp`)**: dibujar la armadura equipada del jugador (`armor1`/`armor2`) y `ElytraModel` si lleva `Item::mElytra` en chestplate!

### 6.2 `ElytraModel` (`0x0112cd99` y `0x0112cefd`)
- Textura verificada: `textures/models/armor/elytra.png` (`64×32`).
- **Geometría bit-exacta desensamblada (`0x0112cd98`)**:
  - `leftWing`: UV `(22, 0)`, caja `(-10.0, 0.0, 0.0)` tamaño `10×20×2`, `inf = 1.0f`, `piv = (5.0, 0.0, 0.0)`.
  - `rightWing`: UV `(22, 0)`, `mirror = true`, caja `(0.0, 0.0, 0.0)` tamaño `10×20×2`, `inf = 1.0f`, `piv = (-5.0, 0.0, 0.0)`.
- **Animación (`0x0112cefc`)**:
  - Normal: `xRot = 15°` (`0.2618 rad`), `zRot = -15°` (izq) / `+15°` (der), `yRot = 0`.
  - Agachado (`isSneaking`): `xRot = 40°`, `zRot = -45° / +45°`, `yRot = ±5°`, `pivY = 3.0f`.
  - Planeando (`isGliding`): `f = (vy < 0) ? (1.0f - powf(-vy / speed, 1.5f)) : 1.0f`; interpola `xRot` hacia `20°` y `zRot` hacia `-90° / +90°` (`-1.57 rad`).

### 6.3 `renderLeash` (`0x012324bd`) e Interacción con Correa (`Item::mLead`)
- **Renderizado 1:1**:
  - Textura verificada: `textures/entity/lead_rope.png` (`4×1`).
  - Para cada mob con `isLeashed`: punto inicio `p0 = mob.pos + Vec3(0, mob.height()*0.6f, 0)`, punto fin `p1 = leashedToPlayer ? (playerEyePos + Vec3(0, -0.45f, 0)) : leashAnchor`.
  - **24 segmentos** (`N = 24`, `dt = 1.0f / 24.0f = 0.04167f`, semi-ancho `0.025f`): interpolar `p(t) = lerp(p0, p1, t) - Vec3(0, sin(t * PI) * sag, 0)` con `sag = std::min(0.45f, dist * 0.08f)`, dibujando dos tiras cruzadas (perpendiculares en X/Z y en Y) con patrón alterno de sombreado `(i & 1) ? 0.7f : 1.0f` y restaurando estado GL (`GL_CULL_FACE`, `glColor4f(1,1,1,1)`).
- **Física e interacción (`renderer.cpp` + `MobSystem.cpp`)**:
  - Click derecho con `Item::mLead` sobre mob pasivo/domable (`leashable`) → ata al jugador (`isLeashed = true, leashedToPlayer = true`, consume 1 `Lead`).
  - Click derecho sobre cualquier `FenceBlock` teniendo mobs atados al jugador → ancla esos mobs al centro de la valla (`leashedToPlayer = false, leashAnchor = fencePos + (0.5, 0.5, 0.5)`). Click derecho sobre un mob ya atado lo desata y dropea 1 `Item::mLead`.
  - Física por tick: si `dist > 4.0f` (`soft_distance`) guía suavemente hacia el ancla; si `dist > 6.0f` (`hard_distance`) aplica tirón elástico; si `dist > 10.0f` (`max_distance`) rompe la correa (`isLeashed = false`) y suelta 1 `Item::mLead`.

---

## 7. Checklist de Verificación Obligatoria para 3C (Regla #33 / #34)

Antes de reportar 3C terminada a `@investigador`:
1. Confirmar físicamente que todas las texturas (`.png`/`.tga`, incluyendo `armor/*`, `elytra.png`, `lead_rope.png`, `blaze.tga`, `ghast_shooting.tga`, `magmacube.tga`, `cave_spider.tga`) y sonidos (`.fsb`) referenciados existen en `assets/`.
2. `cmake --build build -j$(nproc)` → exit `0`.
3. **Test A**: `(cd build && timeout 6s ./minecraftpe)` → exit `124` (sin `SIGSEGV`/`SIGABRT`/asserts).
4. **Test B**: `(cd build && timeout 45s ./minecraftpe --bench-chunks --bench-world worlds/_smoke_test --bench-seed 12345 --bench-frames 30) && rm -rf build/worlds/_smoke_test` → exit `0`, sin errores ni regresiones.
