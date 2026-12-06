# Verificación Independiente QA 1:1 — Fase 3 (IA/Spawner Data-Driven, 26 Mobs, Capas Humanoid, Elytra y Correas)

**Fecha:** 2026-11-28  
**Rama:** `retry`  
**Verificador:** `@verificador` (auditoría independiente en solo lectura + verificación física de assets + pruebas en vivo Test A y Test B)  
**Estado final:** **APROBADO 1:1 (`[fase-3-verified]`)**

---

## 1. Compilación, Assets y Pruebas en Vivo (Reglas #33 y #34)

| Comprobación | Comando / Alcance | Resultado |
|---|---|---|
| **Build** | `cmake --build build -j$(nproc)` | **`BUILD_EXIT=0`** (`[100%] Built target minecraftpe`), 0 errores ni warnings críticos. |
| **Test A (Arranque / Ventana)** | `(cd build && timeout 6s ./minecraftpe)` | **`TEST_A_EXIT=124`** (sin `SIGSEGV`, `SIGABRT` ni asserts fatales). |
| **Test B (Mundo / Chunks / 30 frames)** | `(cd build && timeout 45s ./minecraftpe --bench-chunks --bench-world worlds/_smoke_test --bench-seed 12345 --bench-frames 30)` | **`TEST_B_EXIT=0`**, `70` entity definitions y `49` loot tables cargadas, **0** errores `TileEntityType`, `AABB` o `Unknown category`. |
| **Verificación física de texturas** | `MobSystem.cpp`, `ProjectileTntSystem.h`, `renderer.cpp` vs `assets/resource_packs/vanilla/` | **117/117** rutas de textura verificadas físicamente (`MISSING: []`), incluyendo `.tga` y dimensiones exactas (`bat`/`villager`/`snow_golem`/`zombie_villager` `64×64`, `polarbear` `128×64`, `iron_golem`/`horse*` `128×128`, `witch` `64×128`, `elytra` `64×32`, `lead_rope` `4×1`). |
| **Cobertura CMake** | `handheld/src/CMakeLists.txt` | **12/12** nuevos `.cpp` de Fase 3 registrados en el bloque común (fuera de `if(USEGUI)`). |

---

## 2. Auditoría Sub-fase 3A — Fundación Data-Driven, IA, Loot Tables y `Spawner`

Verificado contra `docs/extraction/fase3a_ai_spawner.md` y `docs/extraction/mobs-ai.md`:

- **Startup & `Item::lookupByName`**:
  - `handheld/src-client/win/main.cpp`: invoca `BlockEntity::initBlockEntities()` tras `Block::initBlocks()`, `EntityDefinitionRegistry::getInstance().init()` y `LootTableManager::getInstance().init()` tras `Item::initServerData()`. Desapareció el warning `TileEntityType 2/5 is missing a mapping!` en Test B.
  - `handheld/src/common/world/item/Item.cpp:2184-2223`: `Item::lookupByName()` normaliza `minecraft:` en minúsculas con fallback a `item.`, `tile.` y `Block::lookupByName()`.
- **`EntityDefinitionRegistry`**:
  - Sanitizador JSON (`//`, `/* */`, comas colgantes respetando strings) carga los **70** archivos de `behavior_packs/vanilla/entities/*.json`.
  - Mapeo 1:1 verificado contra los `minecraft:identifier.id` reales (`minecraft:pig_zombie`, `minecraft:mushroomcow`, `minecraft:magmacube`, `minecraft:snowgolem`, `minecraft:irongolem`, `minecraft:cavespider`, `minecraft:skeleton.wither`, `minecraft:skeleton.stray`, `minecraft:polarbear`, `minecraft:skeletonhorse`, `minecraft:zombiehorse`, `minecraft:husk`, etc.), con soporte de aliases en `entityTypeForCanonicalId()`.
  - `executeEvent` (`add`/`remove`/`randomize`) y `buildEffectiveComponents` con ordenación estable de `GoalDefinition` por prioridad.
- **`LootTable` & `LootTableManager`**:
  - Carga los **49** archivos de `loot_tables/entities/*.json` (incluyendo tablas vacías `{}`).
  - Soporta `pools`, `rolls`, `tiers`, entradas `item`/`loot_table` (límite de recursión `depth <= 8`)/`empty`, las 5 condiciones (`killed_by_player`, `random_chance_with_looting`, `entity_properties`, `random_difficulty_chance`, `random_regional_difficulty_chance`) y las 7 funciones (`set_count`, `set_data`/`minecraft:set_data`, `minecraft:set_data_from_color_index`, `looting_enchant`, `furnace_smelt` 8 pares 1:1, `enchant_random_gear`).
- **IA (`GoalSelector` + `PathNavigation` + `*Goal`s)**:
  - `GoalSelector.cpp`: `_canCoExist` (`0x1`/`0x2`/`0x4`), `_canUseInSystem`, y `tick()` en 2 pasadas 1:1 con `0x00adbe76`.
  - `PathNavigation` (A* acotado a `<= 180` nodos, `AvoidWater`, `AvoidSun`, `CanOpenDoors`/`CanPassDoors`, `CanFloat`, `AvoidPortals`), `WallClimberPathNavigation` y `WaterBoundPathNavigation`.
  - `CoreGoals`, `TargetGoals`, `SpecialMobGoals` y `GoalFactory`: guarda y restauración de `AvoidWater` en `TemptGoal` y `FollowOwnerGoal`; tick 20 Hz integrado en `MobManager::update()`.
- **`MobSpawnInfo`, `Dimension` PopCaps y `Spawner`**:
  - PopCaps 1:1 en `Dimension.cpp` (Superficie `10/20/3/0/0`, Cueva `0/30/0/0/9`) y `TheEndDimension.cpp` (`+60` Monster superficie).
  - Anillo `24..54m` + exterior, `popCapAllows` (`1/150`), rechazo de bottom slabs (`SlabBlock::isBottomSlab`), `findNextSpawnBlockUnder`, `getMoonBrightness()` en Swamp + `isSlimeChunk`, `Biome::getMobs(Ambient)` + `_ambientFriendlies` y muestreo líquido para `WaterAnimal` (corregidos en QA, ver §5).

---

## 3. Auditoría Sub-fase 3B — 15 Mobs Pasivos, Neutrales, Aldeanos y Gólems

Verificado contra `docs/extraction/fase3b_passive_neutral_mobs.md` y `docs/extraction/mobs-render-audio-physics.md`:

- **15 nuevos `MobType` integrados** (`Wolf`, `Ocelot`, `Rabbit` incl. `Toast`, `Horse`, `Donkey`, `Mule`, `SkeletonHorse`, `ZombieHorse`, `MushroomCow`, `Squid`, `Bat`, `PolarBear`, `Villager` 5 profesiones, `IronGolem`, `SnowGolem`).
- **Modelos y dimensiones UV exactas**: `WolfModelData` (`64×32`, collar `wolf_tame.tga`), `OcelotModelData` (`64×32`), `RabbitModelData` (`64×32`, escala `0.6`/`0.4`), `HorseModelData` (`128×128`, 39 partes, capas marcas + armadura + tinte cuero, escalas `1.0`/`0.87`/`0.92`), `MushroomCow` (3 setas), `SquidModelData` (`64×32`, tentáculos + rotación 3D), `BatModelData` (`64×64`, escala `0.35`, vuelo/techo), `PolarBearModelData` (`128×64`, escala `1.2`, erguido), `VillagerModelData` (`64×64`, escala `0.9375`), `IronGolemModelData` (`128×128`, `kbRes=1.0`, sin `FloatGoal`, amapola), `SnowGolemModelData` (`64×64`, calabaza `0.625`, rastro de nieve).
- **Interacciones y `renderer.cpp`**: huevos de spawn `14..28`, construcción de `SnowGolem` (2 nieve + calabaza) e `IronGolem` (T de 4 hierro + calabaza), doma/sentar/teñir collar, estofado/ordeñar/esquilar `MushroomCow`, esquilar `SnowGolem`, silla/armadura/cofre/montar equinos y `Pig` (control WASD+Space+Shift).

---

## 4. Auditoría Sub-fase 3C — 11 Hostiles, Capas `HumanoidMobRenderer`, `ElytraModel` y `renderLeash`

Verificado contra `docs/extraction/fase3c_hostile_layers.md` y `docs/extraction/mobs-render-audio-physics.md`:

- **11 nuevos hostiles integrados** (`Slime`, `LavaSlime`, `CaveSpider`, `Silverfish`, `ZombieVillager`, `Husk`, `Stray`, `WitherSkeleton`, `Witch`, `Ghast`, `Blaze`) + huevos de spawn `37`, `39..48` + `equipmentTable` al spawnear.
- **Mecánicas 1:1 verificadas**:
  - `Slime` / `LavaSlime`: squish + división `4 -> 2 -> 1`, capa translúcida en `Slime`, `LavaSlime` inmune al fuego/caída/lava (`inLava = false`), salto `8.4f + slimeSize * 2.0f` m/s y drops exactos por tamaño (corregido en QA).
  - `CaveSpider` (escala `0.7`, `WallClimber`, veneno), `Silverfish` (10 partes, despierta `MonsterStoneEgg`), `ZombieVillager` (`64×64` 5 profesiones + curación `Weakness` + `GoldenApple` -> `Villager`), `Husk` (no arde + Hambre), `Stray` (`stray_overlay.png` + flechas `Slowness`), `WitherSkeleton` (escala `1.2`, espada piedra, `fire_immune`, Wither), `Witch` (`64×128`, bebe pociones defensivas + lanza `SplashPotion` + `WitchSpell`).
  - `Ghast` (escala `4.5`, vuelo 3D, `ghast_shooting.tga`, `LargeFireball` reflejable por melee en `4.5m` con explosión `R=1.0` + fuego) y `Blaze` (`blaze.tga`, 12 varillas en 3 anillos, ráfaga de 3 `SmallFireball` + `LargeSmoke`/`MobFlame`, `3` daño con bolas de nieve y daño en agua/lluvia).
- **Capas 1:1 verificadas**:
  - `HumanoidMobRenderer`: `armor1` (`+1.0`), `armor2` (`+0.5`), tinte RGB de cuero (`ArmorItem::getColor`), glint encantado (`GL_EQUAL`, `GL_SRC_COLOR`/`GL_ONE`, restauración completa de `GL_TEXTURE`/`GL_MODELVIEW`/`GL_LEQUAL`/`GL_DEPTH_MASK`), `heldItem` en mano derecha, cabeza de bebé `0.75f` con offset `16*kPxScale`; armadura RGB + glint + `ElytraModel` en 3ª persona del jugador.
  - `ElytraModel`: `elytra.png` (`64×32`), alas `10×20×2` (`inf=1.0`, UV `22,0`, pivotes `±5,0,0`), poses reposo/agachado/planeo y glint.
  - `renderLeashes`: `lead_rope.png` (`4×1`), 24 segmentos parabólicos en 2 tiras cruzadas, atar/desatar con `Item::mLead`, anclaje a `FenceBlock` y física `4m/6m/10m`.
  - Balance de estado GL verificado (`35/35` `glPushMatrix`/`glPopMatrix`, `GL_CULL_FACE` limpio tras fix #6).

---

## 5. Defectos Detectados en QA Independiente y Verificados Tras Corrección

Durante la auditoría independiente se detectaron **6 defectos** (1 crítico, 2 altos, 3 medios), reportados en `#42` (+ nota `#43` de `@investigador`) y corregidos por `@integrador` en `#44`, re-auditados línea por línea y re-verificados con build + Test A + Test B:

1. **[CRITICAL — CORREGIDO] `Spawner.cpp:275-293, 344-385` + `Biome.cpp:229` (`Bat` y `Squid` sin spawn natural):**
   - `EntityType::Ambient` faltaba en `kCategories` y `EntityType::Bat` estaba en `_enemies` en lugar de `_ambientFriendlies`. **Corregido:** `Bat` movido a `_ambientFriendlies` y `EntityType::Ambient` añadido a la pasada subterránea de `Spawner`.
   - `getAboveTopSolidBlock(wx, wz, true, false)` devolvía el bloque de aire encima del agua, haciendo que `isSpawnPositionOk` fallase siempre para `WaterAnimal` (`Squid`). **Corregido:** `WaterAnimal` muestrea `py` dentro de la columna líquida (`[max(2, seaLevel - 19) .. min(waterTop, seaLevel)]`).
2. **[HIGH — CORREGIDO] `renderer.cpp:4248-4260, 4357-4361` (tinte RGB de cuero en 3ª persona):** `am.render(..., ar)` descartaba los canales G y B. **Corregido:** añadido `render(..., r, g, b)` en `SteveModelPart3D`/`SteveHumanoidModel3D`, pasando `(ar, ag, ab)` para cuero y `(0.38f, 0.19f, 0.608f)` para el glint.
3. **[HIGH — CORREGIDO] `MobSystem.cpp:778` (`LavaSlimeModelData`):** UV duplicada `(24, 10)` en `bodyCubes[3]`. **Corregido:** `MobModelPart(24, 19, 64, 32)`.
4. **[MEDIUM — CORREGIDO] `MobSystem.cpp:2156-2159` (`LavaSlime` tamaño 1):** caía al fallback `magma_cube.json`. **Corregido:** guarda temprana `mob.type == MobType::LavaSlime && mob.slimeSize <= 1`.
5. **[MEDIUM — CORREGIDO] `MobSystem.cpp:1816, 1821` (salto de `LavaSlime` `0x00b91b2d`):** corregido de `8.4f + slimeSize * 1.5f` a `8.4f + slimeSize * 2.0f` m/s.
6. **[MEDIUM — CORREGIDO] `MobSystem.cpp:5547` (fuga `GL_CULL_FACE`):** eliminado `glEnable(GL_CULL_FACE)` dentro del bloque de fuego del bucle de `MobManager::render`.

---

## 6. Conclusión

Las sub-fases **3A**, **3B** y **3C** cumplen paridad 1:1 con MCPE 1.0.2.1 (`reference/1.0.2.1/libminecraftpe.so`, `docs/extraction/mobs-*.md` y `docs/extraction/fase3*.md`), con **117/117** texturas verificadas físicamente, compilación limpia (`EXIT=0`), Test A (`EXIT=124`) y Test B (`EXIT=0`) en verde sin errores ni regresiones de Fase 1 o Fase 2.
