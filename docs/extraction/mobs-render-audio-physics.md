# MCPE 1.0.2.1 — Extracción 1:1 de Mobs: Gráficos, Audios y Físicas

> **Fuentes verificadas (cero invenciones ni aproximaciones)**:
> - Binario: `reference/1.0.2.1/libminecraftpe.so` (ELF 32-bit ARM EABI5 Thumb-2, softfp, 31,705,264 bytes, 58,315 símbolos `.dynsym`). Convención de direcciones: valor exacto del símbolo en `nm -D -C` (bit 0 = 1 para Thumb-2; desensamblado con `llvm-objdump -d --triple=thumbv7-linux-androideabi`).
> - Geometría oficial de modelos: `assets/resource_packs/vanilla/models/mobs.json` (50 geometrías).
> - Definiciones de componentes de entidad: `assets/behavior_packs/vanilla/entities/*.json` (70 archivos, 45 mobs/NPCs/especiales).
> - Audio: `reference/1.0.2.1/vanilla_sounds.json`, `reference/1.0.2.1/sounds.json`, `reference/1.0.2.1/sounds_system.md`.
> - Combate y colisiones base: `reference/1.0.2.1/combat_entities_system.md`.
> - Código actual comparado (solo lectura): `handheld/src/common/world/entity/EntityTypes.h`, `EntityTypes.cpp`, `ParticleType.h`, `handheld/src/common/client/game/MobSystem.h`, `MobSystem.cpp`.

---

## 1. Resumen Ejecutivo e Inventario Completo de Mobs (1.0.2.1 vs Repo Actual)

### 1.1 Estado del Repositorio Actual (`retry`)

- `handheld/src/common/world/entity/EntityTypes.h` y `EntityTypes.cpp` declaran las 44 entradas de `EntityType` de mobs de 1.0.2.1, **pero no existen clases C++ de mobs individuales, modelos ni renderers en `handheld/src/common/world/entity/` ni en `handheld/src/common/client/renderer/`**.
- Toda la lógica y renderizado de mobs en runtime vive en `handheld/src/common/client/game/MobSystem.h` / `MobSystem.cpp` (2,699 líneas), que **solo soporta 9 mobs** (`enum class MobType`: `Pig`, `Cow`, `Sheep`, `Chicken`, `Zombie`, `Creeper`, `Skeleton`, `Spider`, `PigZombie`).
- **Hallazgo crítico en los 9 mobs existentes**: **los 9 están incompletos** respecto a 1.0.2.1 (destaca **`Spider`**, que **ni siquiera tiene `case` en `MobManager::render()`** ni struct `SpiderModelData`, y apunta a `spider.png` cuando el asset es `spider.tga`; `Sheep` solo tiene 6/16 colores y sin `jeb_`; `Creeper` sin capa cargada; `Pig` sin textura `pig_saddle`; humanoides sin capas de armadura, ítems en mano ni modelo bebé dedicado; `MobManager::spawnMobAt()` deja `health = maxHealth = 10` por defecto).
- **Mobs totalmente faltantes**: **32 mobs vanilla jugables** + **3 mobs EDU/especiales** (`Npc`, `Agent`, `TripodCamera`) = **35 mobs faltantes** (excluyendo `Player`).
- **Nota sobre Llama**: **NO existe en MCPE 1.0.2.1** (fue introducida en 1.1 Discovery Update; verificado en `.dynsym`, `EntityTypes.h`, `mobs.json`, `entities/` y `textures/entity/`).

### 1.2 Inventario Maestro de Todos los Mobs en MCPE 1.0.2.1

| # | `EntityType` (ID base / hex `getEntityTypeId()`) | Símbolo `getEntityTypeId()` | Identificador (`EntityTypes.cpp` / JSON) | Clase `*Model` | Clase `*Renderer` | Geometría `mobs.json` | Estado en Repo Actual |
|---:|---|---|---|---|---|---|---|
| 1 | `Chicken` (10 / `0x130a`) | `Chicken::getEntityTypeId` (`0x00af2a69`) | `chicken` | `ChickenModel` | `ChickenRenderer` | `geometry.chicken` | **Incompleto** (falta huevo/plop, baby head scale exacta) |
| 2 | `Cow` (11 / `0x130b`) | `Cow::getEntityTypeId` (`0x00af3041`) | `cow` | `CowModel` | `MobRenderer` | `geometry.cow` | **Incompleto** (física 0.8.1, falta sombra dinámica) |
| 3 | `Pig` (12 / `0x130c`) | `Pig::getEntityTypeId` (`0x00af61fd`) | `pig` | `PigModel` | `PigRenderer` | `geometry.pig` | **Incompleto** (falta `pig_saddle`, boost anim, `onLadder`) |
| 4 | `Sheep` (13 / `0x130d`) | `Sheep::getEntityTypeId` (`0x00af9331`) | `sheep` | `SheepModel` | `SheepRenderer` | `geometry.sheep` / `geometry.sheep.sheared` | **Incompleto** (solo 6/16 colores, falta `jeb_`) |
| 5 | `Wolf` (14 / `0x530e`) | `Wolf::getEntityTypeId` (`0x00afba3f`) | `wolf` | `WolfModel` | `WolfRenderer` | `geometry.wolf` | **FALTANTE** |
| 6 | `Villager` (15 / `0x030f`) | `Villager::getEntityTypeId` (`0x00b9ad1d`) | `villager` | `VillagerModel` | `VillagerRenderer` | `geometry.villager` | **FALTANTE** |
| 7 | `MushroomCow` (16 / `0x1310`) | `MushroomCow::getEntityTypeId` (`0x00af309d`) | `mooshroom` (`mushroom_cow.json`) | `CowModel` | `MushroomCowRenderer` | `geometry.cow` | **FALTANTE** |
| 8 | `Squid` (17 / `0x2311`) | `Squid::getEntityTypeId` (`0x00afa845`) | `squid` | `SquidModel` | `SquidRenderer` | `geometry.squid` | **FALTANTE** |
| 9 | `Rabbit` (18 / `0x1312`) | `Rabbit::getEntityTypeId` (`0x00af6793`) | `rabbit` | `RabbitModel` | `RabbitRenderer` | `geometry.rabbit` | **FALTANTE** |
| 10 | `Bat` (19 / `0x8113`) | `Bat::getEntityTypeId` (`0x00af2161`) | `bat` | `BatModel` | `BatRenderer` | `geometry.bat` | **FALTANTE** |
| 11 | `IronGolem` (20 / `0x0314`) | `IronGolem::getEntityTypeId` (`0x00af57f5`) | `iron_golem` (`irongolem.json`) | `IronGolemModel` | `IronGolemRenderer` | `geometry.irongolem` | **FALTANTE** |
| 12 | `SnowGolem` (21 / `0x0315`) | `SnowGolem::getEntityTypeId` (`0x00af941d`) | `snow_golem` (`snowgolem.json`) | `SnowGolemModel` | `SnowGolemRenderer` | `geometry.snowgolem` | **FALTANTE** |
| 13 | `Ocelot` (22 / `0x5316`) | `Ocelot::getEntityTypeId` (`0x00af6079`) | `ocelot` | `OcelotModel` | `OcelotRenderer` | `geometry.ocelot` | **FALTANTE** |
| 14 | `Horse` (23 / `0x205317`) | `Horse::getEntityTypeId` (`0x00af368d`) | `horse` | `HorseModel` | `HorseRenderer` | `geometry.horse` | **FALTANTE** |
| 15 | `Donkey` (24 / `0x205318`) | `Horse::getEntityTypeId` (`0x00af368d`) | `donkey` | `HorseModel` | `HorseRenderer` | `geometry.horse` | **FALTANTE** |
| 16 | `Mule` (25 / `0x205319`) | `Horse::getEntityTypeId` (`0x00af368d`) | `mule` | `HorseModel` | `HorseRenderer` | `geometry.horse` | **FALTANTE** |
| 17 | `SkeletonHorse` (26 / `0x215b1a`) | `Horse::getEntityTypeId` (`0x00af368d`) | `skeleton_horse` | `HorseModel` | `HorseRenderer` | `geometry.horse` | **FALTANTE** |
| 18 | `ZombieHorse` (27 / `0x215b1b`) | `Horse::getEntityTypeId` (`0x00af368d`) | `zombie_horse` | `HorseModel` | `HorseRenderer` | `geometry.horse` | **FALTANTE** |
| 19 | `PolarBear` (28 / `0x131c`) | `PolarBear::getEntityTypeId` (`0x00af65f9`) | `polar_bear` (`polarbear.json`) | `PolarBearModel` | `PolarBearRenderer` | `geometry.polarbear` | **FALTANTE** |
| 20 | `Zombie` (32 / `0x30b20`) | `Zombie::getEntityTypeId` (`0x00b98707`) | `zombie` | `ZombieModel` | `HumanoidMobRenderer` | `geometry.zombie` + `armor1/2` | **Incompleto** (falta armadura, ítems, baby scale) |
| 21 | `Creeper` (33 / `0x0b21`) | `Creeper::getEntityTypeId` (`0x00b8962f`) | `creeper` | `CreeperModel` | `CreeperRenderer` | `geometry.creeper` + `geometry.creeper.charged` | **Incompleto** (falta capa charged, `creeper_armor` UV scroll) |
| 22 | `Skeleton` (34 / `0x110b22`) | `Skeleton::getEntityTypeId` (`0x00b94729`) | `skeleton` | `SkeletonModel` | `SkeletonRenderer` | `geometry.skeleton` + `armor1/2` | **Incompleto** (falta armadura, `prepareMobModel` arco dinámico) |
| 23 | `Spider` (35 / `0x40b23`) | `Spider::getEntityTypeId` (`0x00b96849`) | `spider` | `SpiderModel` | `SpiderRenderer` | `geometry.spider` | **Incompleto / Roto** (sin modelo ni `render()` en `MobSystem.cpp`, ruta `.png` errónea vs `.tga`) |
| 24 | `PigZombie` (36 / `0x10b24`) | `PigZombie::getEntityTypeId` (`0x00b9253b`) | `zombie_pigman` (`pigzombie`) | `ZombieModel` | `HumanoidMobRenderer` | `geometry.pigzombie` + `.baby` + `armor1/2` | **Incompleto** (falta espada oro en mano, hat layer, baby, armadura) |
| 25 | `Slime` (37 / `0x0b25`) | `Slime::getEntityTypeId` (`0x00b95eb5`) | `slime` | `SlimeModel` | `SlimeRenderer` | `geometry.slime` + `geometry.slime.armor` | **FALTANTE** |
| 26 | `EnderMan` (38 / `0x0b26`) | `EnderMan::getEntityTypeId` (`0x00b8d689`) | `enderman` | `EnderManModel` | `EnderManRenderer` | `geometry.enderman` | **FALTANTE** |
| 27 | `Silverfish` (39 / `0x40b27`) | `Silverfish::getEntityTypeId` (`0x00b93d59`) | `silverfish` | `SilverfishModel` | `SilverfishRenderer` | `geometry.silverfish` | **FALTANTE** |
| 28 | `CaveSpider` (40 / `0x40b28`) | `CaveSpider::getEntityTypeId` (`0x00b96995`) | `cave_spider` (`cavespider.json`) | `SpiderModel` | `SpiderRenderer` | `geometry.spider` (escala `0.7f`) | **FALTANTE** |
| 29 | `Ghast` (41 / `0x0b29`) | `Ghast::getEntityTypeId` (`0x00b8e7ad`) | `ghast` | `GhastModel` | `GhastRenderer` | `geometry.ghast` | **FALTANTE** |
| 30 | `LavaSlime` (42 / `0x0b2a`) | `LavaSlime::getEntityTypeId` (`0x00b91889`) | `magma_cube` (`magmacube.json`) | `LavaSlimeModel` | `LavaSlimeRenderer` | `geometry.lavaslime` | **FALTANTE** |
| 31 | `Blaze` (43 / `0x0b2b`) | `Blaze::getEntityTypeId` (`0x00b88d69`) | `blaze` | `BlazeModel` | `BlazeRenderer` | `geometry.blaze` | **FALTANTE** |
| 32 | `ZombieVillager` (44 / `0x30b2c`) | `ZombieVillager::getEntityTypeId` (`0x00b98af5`) | `zombie_villager` | `VillagerZombieModel` | `VillagerZombieRenderer` | `geometry.zombie.villager` | **FALTANTE** |
| 33 | `Witch` (45 / `0x0b2d`) | `Witch::getEntityTypeId` (`0x00b96af1`) | `witch` | `WitchModel` | `WitchRenderer` | `geometry.villager.witch` | **FALTANTE** |
| 34 | `Stray` (46 / `0x110b2e`) | `Skeleton::getEntityTypeId` (`0x00b94729`, variant 2) | `stray` | `StrayModel` | `StrayRenderer` | `geometry.skeleton.stray` + `geometry.stray.armor` | **FALTANTE** |
| 35 | `Husk` (47 / `0x30b2f`) | `Zombie::getEntityTypeId` (`0x00b98707`, variant 2) | `husk` (`zombie_husk.json`) | `HuskModel` | `HumanoidMobRenderer` | `geometry.zombie.husk` + `armor1/2` | **FALTANTE** |
| 36 | `WitherSkeleton` (48 / `0x110b30`) | `Skeleton::getEntityTypeId` (`0x00b94729`, variant 1) | `wither_skeleton` (`wither.json`) | `SkeletonModel` | `SkeletonRenderer` | `geometry.skeleton.wither` + `armor1/2` | **FALTANTE** |
| 37 | `Guardian` (49 / `0x0b31`) | `Guardian::getEntityTypeId` (`0x00b8fc4b`, `!isElder`) | `guardian` | `GuardianModel` | `GuardianRenderer` | `geometry.guardian` | **FALTANTE** |
| 38 | `ElderGuardian` (50 / `0x0b32`) | `Guardian::getEntityTypeId` (`0x00b8fc4b`, `isElder`) | `elder_guardian` (`guardian_elder.json`) | `GuardianModel` | `GuardianRenderer` | `geometry.guardian` (escala `2.35f`) | **FALTANTE** |
| 39 | `Npc` (51 / `0x0133`) | `Npc::getEntityTypeId` (`0x00b9994d`) | `npc` | `NPCModel` | `NpcRenderer` | `geometry.npc` | **FALTANTE (EDU)** |
| 40 | `WitherBoss` (52 / `0x10b34`) | `WitherBoss::getEntityTypeId` (`0x00b03893`) | `wither` (`wither_boss.json`) | `WitherBossModel` | `WitherBossRenderer` | `geometry.witherBoss` + `.armor` | **FALTANTE** |
| 41 | `Dragon` (53 / `0x0b35`) | `EnderDragon::getEntityTypeId` (`0x00b89c03`) | `ender_dragon` (`enderdragon.json`) | `EnderDragonModel` | `EnderDragonRenderer` | Hardcoded C++ (`0x0112dd19`) | **FALTANTE** |
| 42 | `Shulker` (54 / `0x0b36`) | `Shulker::getEntityTypeId` (`0x00b928bd`) | `shulker` | `ShulkerModel` | `ShulkerRenderer` | Hardcoded C++ (`0x0113e3f5`) | **FALTANTE** |
| 43 | `Endermite` (55 / `0x40b37`) | `Endermite::getEntityTypeId` (`0x00b8e61b`) | `endermite` | `EndermiteModel` | `EndermiteRenderer` | Hardcoded C++ (`0x0112fc0d`) | **FALTANTE** |
| 44 | `Agent` (56 / `0x0138`) | `Agent::getEntityTypeId` (`0x00ac07e5`) | `agent` (`learntocodemascot.json`) | `AgentModel` | `AgentRenderer` | `geometry.learn_to_code_mascot` | **FALTANTE (EDU)** |
| 45 | `TripodCamera` (62 / `0x013e`) | `TripodCamera` (`EntityTypes.h`) | `tripod_camera` | `TripodCameraModel` | `TripodCameraRenderer` | Hardcoded C++ (`0x01140bc1`) | **FALTANTE (EDU)** |

---

## 2. Gráficos: Pipeline de Renderizado, Modelos (`*Model`) y Renderers (`*Renderer`)

### 2.1 Pipeline Base (`EntityRenderDispatcher`, `MobRenderer`, `HumanoidMobRenderer`)

- **Registro completo en `EntityRenderDispatcher::updateEntityRenderers()` (`0x01215dc5`, tamaño `0x5660`)**:
  - Construye e inserta en el mapa de `EntityRendererId` todos los renderers listados en la tabla §1.2, cargando las geometrías vía `GeometryGroup::getGeometry()` y las texturas vía `mce::TextureGroup::getTexture()`.
- **Transformaciones base en `MobRenderer::renderModel()` (`0x01231889`) y `MobRenderer::setupRotations()` (`0x01232091`)**:
  - Escala del modelo: lee `SynchedEntityData::getFloat(0x27)` (`SCALE`, key 39) y aplica `scale(s, s, s)`, luego `scale(-1.0f, -1.0f, 1.0f)` y `translate(0.0f, -24.0f * 0.0625f, 0.0f)` (`-1.5` bloques).
  - Ángulo de giro en muerte (`MobRenderer::getFlipDegrees()` `0x01232289`): **`90.0f`** grados por defecto. Overrides a **`180.0f`** (`0x43340000`) en artrópodos: `SpiderRenderer::getFlipDegrees` (`0x0123b565`), `SilverfishRenderer::getFlipDegrees` (`0x0123a235`), `EndermiteRenderer::getFlipDegrees` (`0x01215995`).
  - Límite de rotación de cabeza (`MobRenderer::renderModel`): clamp de yaw cabeza relativa a `[-85.0f, +85.0f]`.
  - Nombre invertido (`Dinnerbone` / `Grumm`): `MobRenderer::setupRotations` (`0x01232091`) compara el nametag y aplica rotación 180° en Z + traslación Y `height + 0.1f`.
  - **Sombra (`shadowRadius`)**:
    - `Entity::getShadowRadius()` (`0x00b294db`): retorna `mBBDim.x` (`+0x118`, ancho). `Entity::getShadowHeightOffs()` (`0x00b294c9`): `mBBDim.y * 0.5f`.
    - Overrides binarios de `Entity::getShadowRadius()`:
      - `Spider::getShadowRadius()` (`0x00b9682d`): `Entity::getShadowRadius() * 0.7f`.
      - `Horse::getShadowRadius()` (`0x00af56a1`): `Entity::getShadowRadius() * 0.6f`.
      - `EnderDragon::getShadowRadius()` (`0x00b8b765`): `Entity::getShadowRadius() * 0.3f`.
      - `Slime::getShadowRadius()` (`0x00b95527`): `0.25f * (float)getSlimeSize()` (`SynchedEntityData(2)`).
      - `IronGolem::getShadowRadius()` (`0x00af5c0f`) y `Shulker::getShadowRadius()` (`0x00b938b5`): `Entity::getShadowRadius() * (isBaby() ? 0.5f : 1.0f)`.
      - `TripodCamera::getShadowRadius()` (`0x00b7d90d`): `0.5f` fijo; `getShadowHeightOffs()` (`0x00b7d913`): `0.0f`.
    - Parámetro `shadowRadius` en constructores de `*Renderer` (`0x01215dc5` / `MobRenderer::MobRenderer`):
      - **`0.0f`** (delega al `getShadowRadius()` dinámico): `Cow`, `MushroomCow`, `Chicken`, `Sheep`, `PolarBear`, `Squid`, `Rabbit`, `Silverfish`, `Endermite`, `Npc`, `TripodCamera`.
      - **`0.25f`**: `BatRenderer` (`0x0120fe35`), `SlimeRenderer` (`0x0123a6ad`), `LavaSlimeRenderer` (`0x0122d879`).
      - **`0.5f`**: `Zombie`, `PigZombie`, `Husk`, `Skeleton`, `WitherSkeleton`, `Stray`, `VillagerZombie`, `CreeperRenderer` (`0x01211a6d`), `BlazeRenderer` (`0x01210169`), `GhastRenderer` (`0x01220f95`), `EnderManRenderer` (`0x0121463d`), `WolfRenderer` (`0x0123fa81`), `OcelotRenderer` (`0x01233805`), `VillagerRenderer` (`0x0123ce29`), `WitchRenderer` (`0x0121dba1`), `IronGolemRenderer` (`0x01228385`), `SnowGolemRenderer` (`0x0123ab0d`), `ShulkerRenderer` (`0x01237d49`), `HorseRenderer` (`0x012177a2`), `WitherBossRenderer` (`0x0123e791`), `EnderDragonRenderer` (`0x01212f75`), `AgentRenderer` (`0x0120eaf9`).
      - **`0.7f`**: `PigRenderer` (`0x012160f4`, `0x3f333333`).
      - **`1.0f`**: `SpiderRenderer` (`0x0123b1f1`), `GuardianRenderer` (`0x012213d5`).
- **Armaduras e Ítems en `HumanoidMobRenderer` (`0x01225b4d`, `0x01227549`, `0x012276e1`)**:
  - Texturas cargadas en `HumanoidMobRenderer::initTextures()` (`0x01225b4d`): `textures/models/armor/{leather,chain,iron,diamond,gold}_{1,2}` y `textures/models/armor/elytra`.
  - Modelos de armadura: `geometry.humanoid.armor1` (casco, peto, botas; inflación `+1.0f`) y `geometry.humanoid.armor2` (pantalones; inflación `+0.5f`).
  - `HumanoidMobRenderer::prepareArmor()` (`0x01227549`): soporta `isGlint()` (`_setupFoilShaderParameters`) y `ElytraModel`.
  - `HumanoidMobRenderer::additionalRendering()` (`0x012276e1`): renderiza calaveras en cabeza (`SkullBlockRenderer::renderSkull`), bloques en cabeza (calabaza) e ítems en mano (`ItemInHandRenderer::renderItem`), además de `ElytraModel`.
- **Fuego y Humo en `EntityRenderer::postRender()` (`0x0121ef69`)**:
  - `_emitFlame()` (`0x0121f011`) y `_emitSmoke()` (`0x0121f073`) emiten partículas sobre el AABB de entidades en llamas, con probabilidad por tick `0.03333f` / `0.16667f`.
- **Correas (`MobRenderer::renderLeash()` `0x012324bd`)**: dibuja correa de 24 segmentos (`1/24 = 0.04167f`, ancho `0.025f`, caída parabólica) usando `textures/entity/lead_rope.png`.

---

### 2.2 Especificación Gráfica Completa por Mob (Modelos, Animaciones, Renderers, Texturas y Variantes)

> **Convención de `mobs.json`**: Coordenadas en píxeles de modelo (`1 px = 0.0625` bloques). `piv=[x,y,z]` es el pivote del hueso (en coordenadas Y-arriba de `mobs.json`, donde suelo=0, tope=24), `orig=[x,y,z]` origen del cubo, `sz=[w,h,d]` tamaño, `uv=[u,v]`, `inf` inflación.

#### A. Animales Pasivos y Neutrales

1. **`QuadrupedModel` base (`0x0113c7e1`)** — usado por `Pig`, `Cow`, `MushroomCow`, `Sheep`, `PolarBear`:
   - `QuadrupedModel::setupAnim()` (`0x0113d02d`): `head.xRot = headPitch * (PI/180)`, `head.yRot = netHeadYaw * (PI/180)`, `body.xRot = PI/2`, `leg0/3.xRot = cos(walkPos * 0.6662f) * 1.4f * walkSpeed`, `leg1/2.xRot = cos(walkPos * 0.6662f + PI) * 1.4f * walkSpeed`.
   - `QuadrupedModel::render()` (`0x0113ceed`): en `isBaby`, dibuja cabeza a escala `1.0` desplazada por `(0, yHeadOffs * scale, zHeadOffs * scale)` y cuerpo+patas a escala `0.5` con `translate(0, 24*scale, 0)`.

2. **`Pig` (`PigModel` `0x0113b09d`, `PigRenderer` `0x012354b1`)**:
   - **Geometría** `geometry.pig` (`64×32`): `body` piv `[0,13,2]` `[-5,7,-5]` `[10,16,8]` uv `[28,8]`; `head` piv `[0,12,-6]` `[-4,8,-14]` `[8,8,8]` uv `[0,0]` + hocico `[-2,9,-15]` `[4,3,1]` uv `[16,16]`; `leg0..3` piv `[±3,6,7/-5]` `4×6×4` uv `[0,16]`.
   - **Animación**: `PigModel::prepareMobModel()` (`0x0113b0d9`): si `BoostableComponent::isBoosting()`, añade cabeceo sinusoidal (`freq=0.3`, `amp=5.0`).
   - **Texturas/Variantes** (`PigRenderer::getSkinPtr()` `0x012358d1`): `textures/entity/pig/pig` (normal) y `textures/entity/pig/pig_saddle` (cuando `hasSaddle() == true`). `shadowRadius = 0.7f`.

3. **`Cow` y `MushroomCow` (`CowModel` `0x0112c119`, `MobRenderer` / `MushroomCowRenderer` `0x01232d75`)**:
   - **Geometría** `geometry.cow` (`64×32`): `body` piv `[0,19,2]` `[-6,11,-5]` `[12,18,10]` uv `[18,4]` + ubre `[-2,11,-6]` `[4,6,1]` uv `[52,0]`; `head` piv `[0,20,-8]` `[-4,16,-14]` `[8,8,6]` uv `[0,0]` + cuernos `[-5/4,22,-12]` `[1,3,1]` uv `[22,0]`; `leg0..3` piv `[±4,12,7/-6]` `4×12×4` uv `[0,16]`.
   - **Texturas**: `textures/entity/cow/cow` (Cow), `textures/entity/cow/mooshroom` (MushroomCow).
   - **Capa extra `MushroomCowRenderer::additionalRendering()` (`0x01232f81`)**: si `!isBaby()`, renderiza 3 bloques de `red_mushroom` (`BlockTessellator::getMeshForBlock`) sobre el lomo y la cabeza (trasladados a `body` y `head` vía `ModelPart::translateTo`, escala `1.0`, offset Y `-0.75f`).

4. **`Sheep` (`SheepModel` `0x0113e179`, `SheepRenderer` `0x01237429`)**:
   - **Geometría**:
     - `geometry.sheep.sheared` (piel): `body` piv `[0,19,2]` `[-4,13,-5]` `[8,16,6]` uv `[28,8]`; `head` piv `[0,18,-8]` `[-3,16,-14]` `[6,6,8]` uv `[0,0]`; `leg0..3` `4×12×4` uv `[0,16]`.
     - `geometry.sheep` (lana, `64×64` en `sheep.tga`): `body` uv `[28,40]` `inf=1.75`; `head` `[-3,16,-12]` `[6,6,6]` uv `[0,32]` `inf=0.6`; `leg0..3` `4×6×4` uv `[0,48]` `inf=0.5`.
   - **Animación**: `SheepModel::prepareMobModel()` (`0x0113e1e3`): `head.y = 6.0f + getHeadEatPositionScale(a) * 9.0f`; `head.xRot = getHeadEatAngleScale(a)`.
   - **Renderer y Variantes** (`SheepRenderer::render()` `0x0123761d`):
     - Textura única `textures/entity/sheep/sheep` (`.tga` con máscara alfa de tinte).
     - **16 colores `Palette::getColor(getColor())`**: índices `0..15` (White, Orange, Magenta, LightBlue, Yellow, Lime, Pink, Gray, LightGray, Cyan, Purple, Blue, Brown, Green, Red, Black).
     - **Easter egg `jeb_`**: si `getNameTag() == "jeb_"`, interpola linealmente entre los 16 colores `Palette::getColor()` cada **25 ticks** (`step = 0.04f`, semilla `uniqueID * 34628967 + tickCount`).
     - Si `EntityFlags(26)` (`SHEARED`), cambia el modelo a `geometry.sheep.sheared`.

5. **`Chicken` (`ChickenModel` `0x0112b57d`, `ChickenRenderer` `0x012117cd`)**:
   - **Geometría** `geometry.chicken` (`64×32`, 8 huesos): `head` piv `[0,9,-4]` `[-2,9,-6]` `[4,6,3]` uv `[0,0]`; `beak` `[-2,11,-8]` `[4,2,2]` uv `[14,0]`; `comb` `[-1,9,-7]` `[2,2,2]` uv `[14,4]`; `body` piv `[0,8,0]` `[-3,4,-3]` `[6,8,6]` uv `[0,9]`; `leg0/1` piv `[-2/1,5,1]` `[3,5,3]` uv `[26,0]`; `wing0/1` piv `[±4,11,0]` `[1,4,6]` uv `[24,13]`.
   - **Animación**: `ChickenRenderer::getBob()` (`0x012119b1`): `flap = lerp(oFlap, flap, a)`, `flapSpeed = lerp(oFlapSpeed, flapSpeed, a)`, retorna `(sin(flap) + 1.0f) * flapSpeed`. `ChickenModel::setupAnim()` (`0x0112bf55`): `wing0.zRot = bob`, `wing1.zRot = -bob`, `body.xRot = 90°`, `leg0/1.xRot = ±cos(wp*0.6662)*1.4*ws`.
   - **Textura**: `textures/entity/chicken`.

6. **`Wolf` (`WolfModel` `0x011428e5`, `WolfRenderer` `0x0123fa81`)**:
   - **Geometría** `geometry.wolf` (`64×32`, 8 huesos): `head` piv `[-1,10.5,-7]` cabeza `6×6×4` uv `[0,0]` + orejas `2×2×1` uv `[16,14]` + hocico `3×3×4` uv `[0,10]`; `body` piv `[0,10,2]` `6×9×6` uv `[18,14]`; `upperBody` piv `[-1,10,2]` `8×6×7` uv `[21,0]`; `leg0..3` `2×8×2` uv `[0,18]`; `tail` piv `[-1,12,8]` `2×8×2` uv `[9,18]`.
   - **Animaciones** (`WolfModel::prepareMobModel()` `0x011432c1`, `setupAnim()` `0x0114327d`):
     - `isAngry()`: `tail.yRot = 0.0f`; normal: `tail.yRot = cos(wp * 0.6662f) * 1.4f * ws`.
     - `isSitting()`: reposiciona `upperBody`, `body` (`xRot = PI/4`), `tail`, `leg0/1` (`xRot = 1.5*PI`), `leg2/3` (`xRot = 1.85*PI`).
     - Inclinación de cabeza al mendigar comida: `head.zRot = Wolf::getHeadRollAngle(a) + Wolf::getBodyRollAngle(a, 0.0f)`.
     - Sacudida mojado: `upperBody.zRot = getBodyRollAngle(a, -0.08f)`, `body.zRot = getBodyRollAngle(a, -0.16f)`, `tail.zRot = getBodyRollAngle(a, -0.2f)`.
     - `WolfRenderer::getBob()` (`0x0123ffc5`): retorna `Wolf::getTailAngle()` (proporcional a la vida cuando domado).
   - **Texturas y Variantes** (`WolfRenderer::render()` `0x0123ffcd`, `shadowRadius=0.5f`):
     - `textures/entity/wolf/wolf` (salvaje), `textures/entity/wolf/wolf_angry` (`EntityFlags(21)`), `textures/entity/wolf/wolf_tame` (`.tga`, cuando `getOwner() != nullptr`).
     - Collar: cuando `isTame()`, aplica `Palette::getColor(getColor())` (16 colores; default `14` = rojo en `wolf.json`).
     - Oscurecimiento al estar mojado: `Wolf::getWetShade(a)` (`0x00afbc15` aprox. `[0.75..1.0]`).

7. **`Ocelot` (`OcelotModel` `0x0113a119`, `OcelotRenderer` `0x01233805`)**:
   - **Geometría** `geometry.ocelot` (`64×32`, 8 huesos): `head` piv `[0,9,-9]` cabeza `5×4×5` uv `[0,0]` + nariz `3×2×2` uv `[0,24]` + orejas `1×1×2` uv `[0/6,10]`; `body` piv `[0,12,-10]` `4×16×6` uv `[20,0]`; `tail1` piv `[0,9,8]` rot `[50,0,0]` `1×8×1` uv `[0,15]`; `tail2` piv `[0,4,13]` `1×8×1` uv `[4,15]`; `backLegL/R` `2×6×2` uv `[8,13]`; `frontLegL/R` `2×10×2` uv `[40,0]`.
   - **Animaciones** (`OcelotModel::prepareMobModel` `0x0113ad05`, `setupAnim` `0x0113aac9`): 4 estados posturales (normal, sigilo `sneaking`, sprint, sentado `isSitting()`) ajustando posiciones/rotaciones de `body`, `tail1`, `tail2` y patas.
   - **Texturas/Variantes** (`OcelotRenderer::render` `0x01234135`, `shadowRadius=0.5f`): indexadas por `getVariant()`: `0` = `textures/entity/cat/ocelot`, `1` = `textures/entity/cat/blackcat` (tuxedo), `2` = `textures/entity/cat/red` (tabby), `3` = `textures/entity/cat/siamese`.

8. **`Rabbit` (`RabbitModel` `0x0113d101`, `RabbitRenderer` `0x01236ce1`)**:
   - **Geometría** `geometry.rabbit` (`64×32`, 12 huesos): `rearFootLeft/Right` `2×1×7`, `haunchLeft/Right` `2×4×5` (rot `-20°`), `body` `6×5×10` (rot `-20°`), `frontLegLeft/Right` `2×7×2` (rot `-10°`), `head` `5×4×5`, `earRight/Left` `2×5×1` (yaw `±15°`), `tail` `3×3×2`, `nose` `1×1×1`.
   - **Animaciones** (`RabbitModel::prepareMobModel` `0x0113e00d`, `setupAnim` `0x0113df31`, `render` `0x0113dd35`): usa `Rabbit::getJumpCompletion(a)` para rotar `haunch` (`+50°`), `rearFoot` (`-40°`), `frontLeg` (`-11° / -21°`) durante el salto; en `render` aplica escala bebé/adulto (`scale` en `rabbit.json`: adulto `0.6`, bebé `0.4`).
   - **Texturas/Variantes** (`RabbitRenderer::render` `0x01237305`, `shadowRadius=0.0f`):
     - `0` = `brown`, `1` = `white`, `2` = `blackrabbit`, `3` = `white_splotched`, `4` = `gold` (desierto), `5` = `salt`.
     - **Easter egg `"Toast"`**: si `getNameTag() == "Toast"`, fuerza índice **`6`** = `textures/entity/rabbit/toast`. (Nota: no existe textura de Killer Rabbit en 1.0.2.1; valores `> 6` caen a `0`.)

9. **`Horse`, `Donkey`, `Mule`, `SkeletonHorse`, `ZombieHorse` (`HorseModel` `0x0113218d`, `HorseRenderer` `0x01222bc5`)**:
   - **Geometría** `geometry.horse` (`128×128`, **39 huesos**): `Body`, `TailA/B/C`, `Leg1A..4C` (3 segmentos por pata), `Head`, `UMouth`, `LMouth`, `Ear1/2` (caballo), `MuleEarL/R` (burro/mula), `Neck`, `Bag1/2` (cofres si `isChested()`), `Saddle/B/C/L/L2/R/R2/MouthL/R/MouthLine/R/HeadSaddle` (si `hasSaddle()`), `Mane`.
   - **Animaciones** (`HorseModel::prepareMobModel` `0x01134dfd`, `render` `0x01134925`):
     - Interpola animaciones de encabritarse (`standAnim`), pastar (`eatAnim`), apertura de boca (`mouthAnim`), galope de patas articuladas (`Leg*A/B/C`) y balanceo de cola.
     - Oculta `MuleEarL/R` en caballos normales y `Ear1/2` en burro/mula; oculta `Bag1/2` si `!isChested()`, oculta arneses si `!hasSaddle()`.
   - **Escala** (`HorseRenderer::scale` `0x01225759`): Horse / SkeletonHorse / ZombieHorse = **`1.0f`**; Donkey (`horseType==1`) = **`0.87f`**; Mule (`horseType==2`) = **`0.92f`**. Potros usan `minecraft:scale_by_age` (`0.5` → `1.0`).
   - **Texturas y Capas Multi-Textura** (`HorseRenderer::render` `0x012257d1`, `shadowRadius=0.5f`):
     - Slot 0 (capa base): si `horseType == 0` (Horse), usa `getVariant() & 0xff` (`0..6`): `horse_white`, `horse_creamy`, `horse_chestnut`, `horse_brown`, `horse_black`, `horse_gray`, `horse_darkbrown`. Para tipos `1..4`: `donkey`, `mule`, `horse_zombie`, `horse_skeleton`.
     - Slot 1 (marcas, solo Horse): `getMarkVariant()` (`0..4`): `horse_markings_none`, `horse_markings_white`, `horse_markings_whitefield`, `horse_markings_whitedots`, `horse_markings_blackdots`.
     - Slot 2 (armadura, `getArmor(Torso=1)` tier `0..4`): `horse_armor_none`, `horse_armor_leather` (`.tga` teñible vía `Item::getColor`), `horse_armor_iron`, `horse_armor_gold`, `horse_armor_diamond`.
     - `SkeletonHorse` (`horseType == 4`) usa material alpha-test especial (`+0xcc` / `+0xd8`) para transparencia de costillas.

10. **`PolarBear` (`PolarBearModel` `0x0113c4cd`, `PolarBearRenderer` `0x01236a91`)**:
    - **Geometría** `geometry.polarbear` (`128×64`, 6 huesos): `head` (`7×7×7` + hocico `5×3×3` + orejas `2×2×1`), `body` (dos cajas `14×14×11` y `12×12×10`), `leg0/1` (`4×10×8`), `leg2/3` (`4×10×6`).
    - **Animación** (`PolarBearModel::prepareMobModel` `0x0113c7a1`, `setupAnim` `0x0113c651`, `render` `0x0113c501`): lee `PolarBear::getStandingAnimationScale(a)` (`0..1` en 6 ticks) para levantar el cuerpo (`body.xRot -= standing * PI * 0.35f`), reubicar patas delanteras y cabeza al ponerse de pie para el ataque `StompAttackGoal`.
    - **Escala y Textura**: `PolarBearRenderer::scale()` (`0x01236c81`) escala **`1.2f`** (`0x3f99999a`); bebé usa `scale: 0.5` en JSON (`1.25` factor interno en `PolarBearModel::render`). Textura: `textures/entity/polarbear`.

11. **`Squid` (`SquidModel` `0x0113ffbd`, `SquidRenderer` `0x0123b64d`)**:
    - **Geometría** `geometry.squid` (`64×32`, 9 huesos): `body` `[-6,-8,-6]` `[12,16,12]` uv `[0,0]` + `tentacle1..8` dispuestos en círculo cada 45° (`2×18×2` uv `[48,0]`).
    - **Animación y Rotaciones**:
      - `SquidRenderer::getBob()` (`0x0123b9c9`): `lerp(oldTentacleAngle, tentacleAngle, a)`.
      - `SquidModel::setupAnim()` (`0x01140abd`): `tentacle[i].xRot = bob` (apertura/cierre radial de los 8 tentáculos).
      - `SquidRenderer::setupRotations()` (`0x0123b851`): rota Y `180° - bodyYaw`, rota X `lerp(xBodyRotO, xBodyRot, a)`, rota Y `lerp(zBodyRotO, zBodyRot, a)`.
      - `SquidModel::render()` (`0x011408ed`): escala bebé especial (`0.5` en JSON + offset Y).
    - **Textura**: `textures/entity/squid`.

12. **`Bat` (`BatModel` `0x01129161`, `BatRenderer` `0x0120fe35`)**:
    - **Geometría** `geometry.bat` (8 huesos): `head` (`6×6×6`) + hijos `rightEar/leftEar` (`3×4×1`); `body` (`6×12×6` + membrana `10×16×1`) + hijos `rightWing/leftWing` (`10×16×1`) + nietos `rightWingTip/leftWingTip` (`8×12×1`).
    - **Animaciones y Rotaciones**:
      - `BatRenderer::scale()` (`0x01210031`): escala uniforme **`0.35f`** (`0x3eb33333`). `shadowRadius = 0.25f`.
      - `BatRenderer::setupRotations()` (`0x01210081`): si `Bat::isResting()`, desplaza Y `-0.1f`; si vuela, oscila Y `+cos(age * 0.3f) * 0.1f`.
      - `BatModel::render()` (`0x011299e1`): cuando `isResting()` cuelga cabeza abajo (`head.xRot = headPitch`, `body.xRot = PI`, alas plegadas); volando aletea con `cos(age * 1.3f) * PI * 0.25f`.
    - **Textura**: `textures/entity/bat`.

---

#### B. Aldeanos, Gólems y Bruja

13. **`Villager` (`VillagerModel` `0x01141025`, `VillagerRenderer` `0x0123ce29`)**:
    - **Geometría** `geometry.villager` (`64×64`, 6 huesos): `head` `8×10×8` + hijo `nose` `2×4×2`; `body` `8×12×6` + túnica `8×18×6` `inf=0.5`; `arms` (3 cajas cruzadas `8×4×4` + dos `4×8×4`, rot `-0.75 rad`); `leg0/1` `4×12×4`.
    - **Animación**: `VillagerModel::setupAnim` (`0x011416b9`): piernas `cos(wp*0.6662)*0.7*ws`.
    - **Escala y Texturas** (`VillagerRenderer::scale` `0x0123d8f5` = **`0.9375f`**; `shadowRadius = 0.5f`; `render` `0x0123d925`): indexado por `getVariant()` (`0..4`):
      - `0` = `textures/entity/villager/farmer` (Farmer/Fisherman/Shepherd/Fletcher)
      - `1` = `textures/entity/villager/librarian`
      - `2` = `textures/entity/villager/priest` (Cleric)
      - `3` = `textures/entity/villager/smith` (Armorer/Weaponsmith/Toolsmith)
      - `4` = `textures/entity/villager/butcher` (Butcher/Leatherworker)

14. **`Witch` (`WitchModel` `0x0121d48d`, `WitchRenderer` `0x0121dba1`)**:
    - **Geometría** `geometry.villager.witch:geometry.villager` (`64×128`): hereda `Villager` + verruga en `nose` (`1×1×1`, `inf=-0.25`) + sombrero jerárquico de 4 segmentos (`hat` `10×2×10`, `hat2` `7×4×7`, `hat3` `4×4×4`, `hat4` `1×2×1` `inf=0.25`).
    - **Animación**: `WitchModel::setupAnim` (`0x0121dac1`): sacude suavemente la nariz (`sin(age * f)` cuando `holdingItem` o idle).
    - **Escala y Capas**: `WitchRenderer::scale` (`0x0121dc4f`) = **`0.9375f`**, `shadowRadius = 0.5f`. `WitchRenderer::additionalRendering` (`0x0121dc81`) renderiza la poción sostenida en la mano al beber/lanzar. Textura: `textures/entity/witch`.

15. **`IronGolem` (`IronGolemModel` `0x01136db9`, `IronGolemRenderer` `0x01228385`)**:
    - **Geometría** `geometry.irongolem` (`128×128`, 6 huesos): `body` torso `18×12×11` + cintura `9×5×6` `inf=0.5`; `head` `8×10×8` + nariz `2×4×2`; `arm0/1` `4×30×6`; `leg0/1` `6×16×5`.
    - **Animaciones** (`IronGolemModel::setupAnim` `0x01137485`, `prepareMobModel` `0x011375b9`, `triangleWave` `0x01137559`):
      - Marcha con `triangleWave(wp, 13.0f)` (`1/13 = 0.07692`).
      - Ataque (`getAttackAnimationTick() > 0`, 10 ticks): levanta ambos brazos `-2.0f + 1.5f * triangleWave(tick - a, 10.0f)`.
      - Ofrecer flor (`getOfferFlowerTick() > 0`): extiende `arm0.xRot = -0.8f + 0.025f * triangleWave(tick, 70.0f)`.
      - `IronGolemRenderer::setupRotations` (`0x01228591`): balanceo lateral del cuerpo (`rotate Z`) proporcional a la velocidad de marcha (`abs(walkSpeed) >= 0.01`, `6.0f * (abs(fmod) - 0.5)`).
    - **Capa extra** (`IronGolemRenderer::additionalRendering` `0x012286a1`): si `getOfferFlowerTick() > 0`, renderiza una amapola (`red_flower`) en la mano (`BlockTessellator::getMeshForBlock`). Textura: `textures/entity/iron_golem`. `shadowRadius = 0.5f`.

16. **`SnowGolem` (`SnowGolemModel` `0x0113f8b9`, `SnowGolemRenderer` `0x0123ab0d`)**:
    - **Geometría** `geometry.snowgolem` (`64×64`, 5 huesos, todos `inf=-0.5`): `head` `8×8×8`, `arm1/2` `12×2×2`, `piece1` `10×10×10`, `piece2` `12×12×12`.
    - **Animación**: `SnowGolemModel::setupAnim` (`0x0113fe39`): rota torso (`piece1.yRot`) y brazos (`arm1/2`) ligeramente hacia la dirección de la cabeza.
    - **Capa extra** (`SnowGolemRenderer::additionalRendering` `0x0123ad81`): si `!isSheared()`, renderiza un bloque de `pumpkin` a escala **`0.625f`** sobre `head`. Textura: `textures/entity/snow_golem`. `shadowRadius = 0.5f`.

---

#### C. Hostiles del Overworld

17. **`Zombie`, `Husk`, `PigZombie` (`ZombieModel` `0x0121c2f5`, `HuskModel` `0x0121e161`, `HumanoidMobRenderer`)**:
    - **Geometría**: heredan `geometry.humanoid` (`64×32`): `head` `8×8×8`, `hat` `8×8×8` `inf=0.5`, `body` `8×12×4`, `rightArm/leftArm` `4×12×4`, `rightLeg/leftLeg` `4×12×4`. `PigZombie` registra además `geometry.pigzombie.baby`.
    - **Animación** (`ZombieModel::setupAnim` `0x0121c2f5`): brazos levantados `-PI/2`, balanceo de ataque sinusoidal y oscilación idle (`cos(age*0.09)*0.05+0.05`, `sin(age*0.067)*0.05`).
    - **`HuskModel::render()` (`0x0121e5a9`)**: dibuja partes extra copiadas (cabeza y brazos) con factor de cabeza bebé `0.046875 / scale` (`0.75x`).
    - **Texturas**: `textures/entity/zombie/zombie`, `textures/entity/zombie/husk`, `textures/entity/pig/pigzombie`. Todos usan `HumanoidMobRenderer` con armaduras `armor1`/`armor2` y `shadowRadius = 0.5f`.

18. **`ZombieVillager` (`VillagerZombieModel` `0x0114185d`, `VillagerZombieRenderer` `0x0123d9e5`)**:
    - **Geometría** `geometry.zombie.villager` (`64×64`): cabeza alta `8×10×8` + nariz `2×4×2` (`inf=0.25`), cuerpo `8×12×6` + túnica `8×18×6` (`inf=0.5`), brazos `4×12×4` levantados estilo zombie (`VillagerZombieModel::setupAnim` `0x01141da9`).
    - **Animación de curación** (`VillagerZombieRenderer::setupRotations` `0x0123e669`): si `ZombieVillager::isConverting()`, suma temblor de yaw `cos(tickCount * 3.25f) * 0.25f * PI`.
    - **Texturas/Variantes** (`VillagerZombieRenderer::render` `0x0123e55d`, `shadowRadius=0.5f`): indexado por `getProfession()` (`0..4`), las 5 texturas en `textures/entity/zombie_villager/`: `zombie_farmer`, `zombie_librarian`, `zombie_priest`, `zombie_smith`, `zombie_butcher` (ver orden de carga en ctor `0x0123d9e5`).

19. **`Skeleton`, `WitherSkeleton`, `Stray` (`SkeletonModel` `0x0121c15d`, `StrayModel` `0x0121e711`, `SkeletonRenderer` `0x0123a24d`, `StrayRenderer` `0x0123ba1d`)**:
    - **Geometría** `geometry.skeleton` (`64×32`): extremidades delgadas **`2×12×2`** (brazos y piernas), cabeza `8×8×8`, torso `8×12×4`.
    - **Animación**: `SkeletonModel::prepareMobModel` (`0x0121c25d`) activa pose de apuntado de arco (`bowAndArrow`) si lleva arco; `setupAnim` (`0x0121c15d`) anima brazos al apuntar o atacar melee (Wither Skeleton con espada de piedra).
    - **Escala y Variantes**:
      - `Skeleton`: `textures/entity/skeleton/skeleton`, escala `1.0`.
      - `WitherSkeleton` (`getSkeletonType() == 1` en `SkeletonRenderer::render` `0x0123a615`): `textures/entity/skeleton/wither_skeleton`, escala **`1.2f`** (vía `wither.json` `minecraft:scale: 1.2`).
      - `Stray` (`StrayRenderer::renderLayers` `0x0123be4d`): textura base `textures/entity/skeleton/stray` + **capa externa** `geometry.stray.armor` con `textures/entity/skeleton/stray_overlay`. `shadowRadius = 0.5f`.

20. **`Creeper` (`CreeperModel` `0x0112c16d`, `CreeperRenderer` `0x01211a6d`)**:
    - **Geometría** `geometry.creeper` (`64×32`): `head` `8×8×8` piv `[0,18,0]`, `body` `8×12×4`, `leg0..3` `4×6×4` piv `[±2,6,±4]`. Capa cargada: `geometry.creeper.charged` (inflada).
    - **Escala al hincharse** (`CreeperRenderer::scale` `0x01212045`):
      - `s = getSwelling(a)`, `w = 1.0f + sin(s * 100.0f) * s * 0.01f`, `sc = clamp(s, 0, 1)^4`, `hs = (1.0f + sc * 0.4f) * w`, `vs = (1.0f + sc * 0.1f) / w` → `scale(hs, vs, hs)`.
    - **Parpadeo blanco** (`CreeperRenderer::_getOverlayColor` `0x01212115`): si `((int)(getSwelling(a) * 10.0f) & 1) != 0 && getSwellDir() > -1`, retorna overlay blanco.
    - **Capa eléctrica Charged** (`CreeperRenderer::prepareArmor` `0x0121217d`): si `isPowered()` y `slot == 1`, dibuja `geometry.creeper.charged` con `textures/entity/creeper/creeper_armor` y UV scrolling `(u, v) = ((tickCount + a) * 0.01f, (tickCount + a) * 0.01f)`. `shadowRadius = 0.5f`.

21. **`Spider` y `CaveSpider` (`SpiderModel` `0x0121c4ad`, `SpiderRenderer` `0x0123b1f1`)**:
    - **Geometría** `geometry.spider` (`64×32`, 11 huesos): `head` `8×8×8` piv `[0,9,-3]`, `body0` `6×6×6` piv `[0,9,0]`, `body1` `10×8×12` piv `[0,9,9]`, `leg0..7` `16×2×2` (4 pares a ambos lados).
    - **Animación** (`SpiderModel::setupAnim` `0x0121d171`): los 4 pares de patas se abren en ángulos fijos Z (`±PI/4`, `±0.581`, etc.) y Y (`±PI/4`, `±PI/8`), oscilando con `cos(wp * 0.6662f * 2.0f + fase) * 0.4f * ws`.
    - **Escala, Muerte y Texturas** (`SpiderRenderer::scale` `0x0123b56d`, `render` `0x0123b5ab`, `getFlipDegrees` `0x0123b565`):
      - `Spider`: `getModelScale() = 1.0f` (`0x00b96825`), textura `textures/entity/spider/spider` (`.tga`, canal alfa controla ojos emisivos en shader).
      - `CaveSpider`: `getModelScale() = 0.7f` (`0x00b96a19`), textura `textures/entity/spider/cave_spider` (`.tga`).
      - `getFlipDegrees() = 180.0f` (cae patas arriba al morir). `shadowRadius = 1.0f` (base) / `width * 0.7f` (`0x00b9682d`).

22. **`Slime` (`SlimeModel` `0x0113f3e9`, `SlimeRenderer` `0x0123a6ad`)**:
    - **Geometría** (`64×32`): núcleo `geometry.slime` (`cube` `6×6×6` uv `[0,16]` + `eye0/1` `2×2×2` + `mouth` `1×1×1`) + capa translúcida externa `geometry.slime.armor` (`cube` `8×8×8` uv `[0,0]`, material `slime_outer`).
    - **Escala y Squish** (`SlimeRenderer::scale` `0x0123a9f9`):
      - `f1 = (float)getSlimeSize()`, `f2 = lerp(oSquish, squish, a) / (f1 * 0.5f + 1.0f)`, `f3 = 1.0f / (f2 + 1.0f)` → `scale(f3 * f1, (1.0f / f3) * f1, f3 * f1)`.
    - **Capa translúcida** (`SlimeRenderer::prepareArmor` `0x0123a9a9`): renderiza `geometry.slime.armor` en slot 0 con `textures/entity/slime/slime`. `shadowRadius = 0.25f * size` (`0x00b95527`).

23. **`Silverfish` (`SilverfishModel` `0x0113ec11`, `SilverfishRenderer` `0x0123a04d`)**:
    - **Geometría** `geometry.silverfish` (`64×32`, 10 huesos): 7 segmentos `bodyPart_0..6` (de `3×2×2` hasta `1×1×2`, máximo `bodyPart_2` `6×4×3`) + 3 capas de espinas `bodyLayer_0..2` (`10×8×3`, `6×4×3`, `6×5×2`).
    - **Animación** (`SilverfishModel::setupAnim` `0x0113f1e1`): serpenteo sinusoidal en cada segmento `yRot = cos(age * 0.9f + i * 0.15f * PI) * PI * 0.05f * (1 + abs(i - 2))`, `x = sin(age * 0.9f + i * 0.15f * PI) * PI * 0.2f * abs(i - 2)`.
    - **Renderer**: `getFlipDegrees() = 180.0f` (`0x0123a235`), textura `textures/entity/silverfish`.

---

#### D. Hostiles del Nether

24. **`Ghast` (`GhastModel` `0x01130181`, `GhastRenderer` `0x01220f95`)**:
    - **Geometría** `geometry.ghast` (`64×32`, 10 huesos): `body` cubo `16×16×16` piv `[0,8,0]` + `tentacles_0..8` (`2×{8..13}×2` dispuestos en rejilla 3×3 bajo el cuerpo).
    - **Animación** (`GhastModel::setupAnim` `0x011306c1`): cada tentáculo `i` oscila `xRot = 0.2f * sin(age * 0.3f + (float)i) + 0.4f`.
    - **Escala y Texturas** (`GhastRenderer::scale` `0x01221309`, `render` `0x01221339`):
      - Escala uniforme **`4.5f`** (`vmov.f32 q8, #4.5`). `shadowRadius = 0.5f`.
      - Textura: `textures/entity/ghast/ghast` (normal) y `textures/entity/ghast/ghast_shooting` (`.tga`, ojos/boca rojos emisivos cuando `Ghast::isCharging() == true`).

25. **`LavaSlime` / Magma Cube (`LavaSlimeModel` `0x01137801`, `LavaSlimeRenderer` `0x0122d879`)**:
    - **Geometría** `geometry.lavaslime` (`64×32`, 9 huesos): 8 rebanadas horizontales `bodyCube_0..7` (`8×1×8`) + `insideCube` (`4×4×4` uv `[0,16]`).
    - **Animación** (`LavaSlimeModel::prepareMobModel` `0x01137c11`): separa verticalmente las 8 rebanadas al saltar usando `sq = max(0, lerp(oSquish, squish, a))` con factores `[-6.8, -5.1, -3.4, -1.7, 0, +1.7, +3.4, +5.1]` (`(i - 4) * 1.7f * sq`), dejando visible el núcleo incandescente.
    - **Escala y Textura**: `LavaSlimeRenderer::scale` (`0x0122da5d`) idéntica a `SlimeRenderer::scale`. Textura: `textures/entity/slime/magmacube` (`.tga` emisivo). `shadowRadius = 0.25f * size`.

26. **`Blaze` (`BlazeModel` `0x01129cb9`, `BlazeRenderer` `0x01210169`)**:
    - **Geometría** `geometry.blaze` (`64×32`, 13 huesos): `head` `8×8×8` + 12 varillas `upperBodyParts0..11` (`2×8×2`, uv `[0,16]`).
    - **Animación** (`BlazeModel::setupAnim` `0x0112a23d`): 3 anillos de 4 varillas orbitando alrededor del eje Y a distintas radios (`9.0`, `7.0`, `5.0`) y velocidades angulares (`age * PI * -0.1f`, `age * PI * 0.03f`, `age * PI * -0.05f`), con oscilación vertical sinusoidal en Y.
    - **Textura**: `textures/entity/blaze` (`.tga` con brillo emisivo). `shadowRadius = 0.5f`.

---

#### E. Hostiles del End y Océano

27. **`EnderMan` (`EnderManModel` `0x01214c3d`, `EnderManRenderer` `0x0121463d`)**:
    - **Geometría** `geometry.enderman:geometry.humanoid` (`64×32`): `head`/`hat` (piv Y `38` / `24`, `hat` `inf=-0.5` para la mandíbula que baja al enfadarse), `body` `8×12×4` piv `[0,38,0]`, `rightArm/leftArm` **`2×30×2`** piv `[±3..5,36,0]`, `rightLeg/leftLeg` **`2×30×2`** piv `[±2,26,0]`.
    - **Animación y Efectos**:
      - `EnderManModel::setupAnim` (`0x012153d5`): limita amplitud de brazos/piernas, extiende ambos brazos hacia adelante cuando `carrying`, y desplaza la cabeza hacia arriba (`head.y -= 5.0`) dejando caer la mandíbula cuando `creepy` (`isAngry()`).
      - `EnderManRenderer::render` (`0x01214841`): cuando `isAngry()`, aplica vibración aleatoria gaussiana en X/Z de magnitud **`0.02f`** (`nextGaussian() * 0.02f`).
      - `EnderManRenderer::additionalRendering` (`0x01214a55`): si `getCarryingBlock() != air`, dibuja el bloque en las manos (`BlockTessellator::getMeshForBlock`, offset Y `0.6875f`, Z `-0.75f`, escala `0.5f`).
    - **Textura**: `textures/entity/enderman/enderman` (`.tga`, ojos violeta emisivos por canal alfa). `shadowRadius = 0.5f`.

28. **`Endermite` (`EndermiteModel` `0x0112fc0d`, `EndermiteRenderer` `0x012155b1`)**:
    - **Geometría hardcoded en C++** (`EndermiteModel::EndermiteModel` `0x0112fc0d`, tabla `.rodata` `0x01cbca68`, textura `64×32`):
      - 4 segmentos: `part0` **`4×3×2`** uv `(0,0)`, `part1` **`6×4×5`** uv `(0,5)`, `part2` **`3×3×1`** uv `(0,14)`, `part3` **`1×2×1`** uv `(0,18)`; posicionados a lo largo de Z desde `-3.5f` avanzando `(d_i + d_{i+1}) * 0.5f`, Y = `24 - h_i`.
    - **Animación** (`EndermiteModel::setupAnim` `0x0112ff01`): serpenteo sinusoidal similar a `Silverfish` (`freq = 0.9f`, fase `0.15f * PI`, `x` amp `0.1f`, `yRot` amp `0.05f`).
    - **Renderer**: `getFlipDegrees() = 180.0f` (`0x01215995`), textura `textures/entity/endermite`.

29. **`Shulker` (`ShulkerModel` `0x0113e3f5`, `ShulkerRenderer` `0x01237d49`)**:
    - **Geometría hardcoded en C++** (`ShulkerModel::ShulkerModel` `0x0113e3f5`, textura `64×64`; ignora `GeometryPtr` aunque `updateEntityRenderers` pase `geometry.snowgolem`):
      - `lid` (`+0x1b8`, uv `(0,0)`): caja `[-8,-16,-8]` tamaño `16×12×16`, piv `(0, 24, 0)`.
      - `base` (`+0x274`, uv `(0,28)`): caja `[-8,-8,-8]` tamaño `16×8×16`, piv `(0, 24, 0)`.
      - `head` (`+0xfc`, uv `(0,52)`): caja `[-3,0,-3]` tamaño `6×6×6`, piv `(0, 12, 0)`.
    - **Animación y Orientación**:
      - `ShulkerModel::setupAnim` (`0x0113ea55`) y `render` (`0x0113e551`): usa `Shulker::getClientPeekAmount(a)` (`0..1`) para elevar `lid` hasta `0.5` bloques (`8 px`) y rotar la tapa en Y al abrirse.
      - `ShulkerRenderer::setupRotations` (`0x01239c85`): rota todo el modelo 90° o 180° según `Shulker::getAttachFace()` (suelo, techo o 4 paredes).
      - `ShulkerRenderer::render` (`0x01239b5d`): interpolación cuadrática suave de posición al teletransportarse (`getClientSideTeleportInterpolation()`, `getOldAttachPosition()` → `getAttachPos()`).
    - **Texturas/Variantes** (`16 colores` en `shulker.json` y `ShulkerRenderer` `0x01237d49`, `shadowRadius=0.5f`):
      - `0`=purple, `1`=black, `2`=blue, `3`=brown, `4`=cyan, `5`=gray, `6`=green, `7`=light_blue, `8`=lime, `9`=magenta, `10`=orange, `11`=pink, `12`=red, `13`=silver, `14`=white, `15`=yellow (`textures/entity/shulker/shulker_<color>`).

30. **`Guardian` y `ElderGuardian` (`GuardianModel` `0x0113097d`, `GuardianRenderer` `0x012213d5`)**:
    - **Geometría** `geometry.guardian` (`64×64`, 17 huesos): `head` (5 cajas formando octoedro `12×12×16` + placas laterales/sup/inf), `eye` (`2×2×1` uv `[8,0]`), `tailpart0` (`4×4×8`), `tailpart1` (`3×3×7`), `tailpart2` (`2×2×6` + aleta `1×9×9`), `spikepart0..11` (12 púas `2×9×2`).
    - **Animaciones**:
      - `GuardianModel::setupAnim` (`0x01131ba9`) y `moveEye` (`0x01131fb1`):
        - Púas (`spikepart0..11`): se extienden/retraen con `Guardian::getSpikesAnimation(a)` (extendidas = daño de espinas; retraídas al nadar rápido).
        - Cola (`tailpart0..2`): ondulación sinusoidal encadenada con `Guardian::getTailAnimation(a)`.
        - Ojo (`eye`): sigue dinámicamente al objetivo (`getTargetEntity()` / `getEyeTarget()`) desplazándose en el plano frontal de la cabeza.
    - **Escala, Láser y Efecto Fantasma** (`GuardianRenderer::scale` `0x0122196d`, `render` `0x01221a09`, `renderGuardianGhost` `0x01222461`):
      - Escala Elder Guardian: **`2.35f`** (`0x40166666`, guardado en `[guardian + 0xec4]` por `Guardian::Guardian` `0x00b8f771`).
      - Texturas: `textures/entity/guardian` (normal), `textures/entity/guardian_elder` (`isElder()`), `textures/entity/guardian_beam` (láser, material `entity_beam`). `shadowRadius = 1.0f`.
      - **Rayo Láser** (`GuardianRenderer::render` `0x01221a09`): cuando tiene objetivo y está atacando (`scale = getAttackAnimationScale(a)`), dibuja 4 planos cruzados con `Tessellator` y UV animada desde el ojo del Guardian hasta el centro del objetivo, interpolando el color según `scale` (morado/cian → amarillo/rojo al acercarse al disparo).
      - **Fantasma Elder Guardian** (`GuardianRenderer::renderGuardianGhost` `0x01222461`): cuando `isElderGhost()` es `true` (disparado al aplicar Mining Fatigue III), renderiza el modelo del Elder Guardian translúcido frente a la cámara del jugador.

---

#### F. Jefes (`WitherBoss` y `EnderDragon`)

31. **`WitherBoss` (`WitherBossModel` `0x01141fd1`, `WitherBossRenderer` `0x0123e791`)**:
    - **Geometría** `geometry.witherBoss` (`64×64`, 6 huesos): `upperBodyPart1` (hombros `20×3×3`), `upperBodyPart2` (espina `3×10×3` + 3 costillas `11×2×2`), `upperBodyPart3` (cola `3×6×3`), `head1` (central `8×8×8` piv `[0,20,0]`), `head2/3` (laterales `6×6×6` piv `[±9,18,-1]`). Capa de armadura: `geometry.witherBoss.armor`.
    - **Animaciones** (`WitherBossModel::setupAnim` `0x01142665`, `prepareMobModel` `0x011427a1`):
      - `upperBodyPart2.xRot = (0.065f + 0.05f * cos(age * 0.1f)) * PI`, `upperBodyPart3` sigue la curvatura de la espina (`6.9`, `0.265`).
      - `head2` y `head3` rotan independientemente leyendo `WitherBoss::getHeadRot(0/1)`.
    - **Escala, Invulnerabilidad y Armadura Wither** (`WitherBossRenderer`):
      - `scale()` (`0x0123f299`): escala base **`2.0f`** multiplicada por el mismo factor de hinchamiento que `CreeperRenderer::scale` usando `WitherBoss::getSwellAmount(a)`.
      - `render()` (`0x0123f21d`): si `invuln = getInvulnerableTicks() > 0` y (`invuln > 80` o `(invuln / 5) % 2 != 1`), usa `textures/entity/wither_boss/wither_invulnerable`; si no, `textures/entity/wither_boss/wither`.
      - `_getOverlayColor()` (`0x0123f1d1`): durante `invuln > 0`, overlay blanco con alfa `getOverlayAlpha()`.
      - `prepareArmor()` (`0x0123f0f5`): cuando `isPowered()` (`HP <= 50%`, inmune a flechas), dibuja `geometry.witherBoss.armor` con `textures/entity/wither_boss/wither_armor` y UV scrolling **`u = cos(age * 0.02f) * 3.0f`**, **`v = age * 0.01f`**. `shadowRadius = 0.5f`.

32. **`EnderDragon` (`EnderDragonModel` `0x0112dd19`, `EnderDragonRenderer` `0x01212f75`)**:
    - **Geometría hardcoded en C++** (`EnderDragonModel::EnderDragonModel` `0x0112dd19`, textura `256×256`): 12 `ModelPart` jerárquicos (`head` + `jaw`, `neck` ×5 segmentos, `body`, `wing` + `wingTip` izq/der, `frontLeg`/`frontLegTip`/`frontFoot`, `rearLeg`/`rearLegTip`/`rearFoot`, `tail` ×12 segmentos).
    - **Animación** (`EnderDragonModel::render` `0x0112eef1`, `EnderDragonRenderer::setupRotations` `0x01213891`):
      - Usa el historial circular `EnderDragon::getLatencyPos(idx, a)` para curvar el cuello (5 segmentos), el cuerpo (roll proporcional a la diferencia de yaw) y la cola (12 segmentos), más aleteo sinusoidal de `wing`/`wingTip` y apertura de `jaw`.
    - **Efectos especiales** (`EnderDragonRenderer::renderEffects` `0x01213ab1`, `_getOverlayColor` `0x01213a4d`):
      - **Rayo de curación a EnderCrystal**: si `getNearestCrystal() != nullptr`, llama `EnderCrystalRenderer::tessellateCrystalBeam()` con `textures/entity/endercrystal/endercrystal_beam` (material `entity_beam`).
      - **Haces de luz en muerte**: durante `deathTime > 0` (`200` ticks), dibuja múltiples haces prismáticos rotatorios (`entity_beam_additive`, colores blanco → magenta, semilla fija de `Random`).
      - **Disolución en muerte**: `_getOverlayColor` calcula `alpha = 2.3f - 0.01f * (deathTime + a)` con shaders `entity_dissolve_layer0` / `entity_dissolve_layer1` y textura `textures/entity/dragon/dragon_exploding`.
    - **Texturas**: `textures/entity/dragon/dragon`, `dragon_eyes` (emisivo), `dragon_exploding`. `shadowRadius = width * 0.3f` (`0x00b8b765`).

---

#### G. Mobs EDU / Especiales (`Npc`, `Agent`, `TripodCamera`)

33. **`Npc` (`NPCModel` `0x01139841`, `NpcRenderer` `0x012334d5`)**: `geometry.npc` (`64×64`, 10 huesos estilo aldeano + capas `hat/jacket/pants`); 10 skins `textures/entity/npc/npc_1..10.png` vía `_getSkinTexture()` (`0x01233321`).
34. **`Agent` (`AgentModel` `0x011286a9`, `AgentRenderer` `0x0120eaf9`)**: `geometry.learn_to_code_mascot` (`32×32`, 6 huesos), textura `textures/entity/learn_to_code_mascot` (`textures/entity/agent`), flotación sinusoidal al `isHovering()`, `additionalRendering` para bloques/ítems en mano, `shadowRadius = 0.5f`.
35. **`TripodCamera` (`TripodCameraModel` `0x01140bc1`, `TripodCameraRenderer` `0x0123c985`)**: geometría hardcoded en C++ (caja cámara + 3 patas), textura `textures/entity/camera_tripod`, `shadowRadius = 0.5f`.

---

## 3. Partículas Emitidas por Mobs y Enum Verificado `ParticleType` (1.0.2.1)

> **Hallazgo crítico verificado en `ParticleEngine::_create(ParticleType)` (`0x01161d0d`)**:  
> En `libminecraftpe.so` (1.0.2.1), el enum `ParticleType` tiene `BlockForceFieldParticle = 3`, desplazando **+1** respecto a `handheld/src/common/world/entity/ParticleType.h` desde el ID 3 en adelante (`Smoke = 4`, `Explode = 5`, `LargeSmoke = 9`, `MobFlame = 16`, `Heart = 17`, `WitchSpell = 37`, `EndRod = 40`, `DragonBreath = 41`).

| Mob | Función (`libminecraftpe.so`) | `ParticleType` (1.0.2.1 verificado) | Condición y Notas |
|---|---|---|---|
| Todos (muerte) | `Entity::spawnDeathParticles()` (`0x00b28fa1`) | `5` (`Explode` / puff blanco) | 20 partículas aleatorias sobre AABB al finalizar animación de muerte (`EntityEvent 61 / 0x3d`). |
| Todos (en llamas) | `EntityRenderer::_emitFlame` (`0x0121f011`), `_emitSmoke` (`0x0121f073`) | `7` (`Flame`), `4` (`Smoke`) | Desde `postRender` (`0x0121ef69`) mientras `isOnFire()`. |
| Todos (ahogándose) | `BreathableComponent::tick()` (`0x00b06bf9`) | `1` (`Bubble`) | 8 burbujas por tick al estar sumergido sin poder respirar (`generatesBubbles`). |
| Domables / Cría | `Entity::spawnTamingParticles(bool)` (`0x00b28869`) | `17` (`Heart`) o `4` (`Smoke`) | Corazones al domar/amar, humo al fallar doma. |
| **Blaze** | `Blaze::aiStep()` (`0x00b88d79`) | `9` (`LargeSmoke`) ×2/tick + `16` (`MobFlame`) | Emite 2 humos grandes continuos sobre su AABB; si `isCharged()`, añade llamas (`MobFlame`). |
| **EnderMan** | `EnderMan::normalTick()` (`0x00b8d391`) | `20` (`Portal`) ×2/tick | 2 partículas `Portal` por tick con velocidad aleatoria negativa/positiva alrededor del AABB. |
| **Endermite** | `Endermite::aiStep()` (`0x00b8e069`) | `20` (`Portal`) ×2/tick | 2 partículas `Portal` por tick alrededor del cuerpo. |
| **Silverfish** | `Silverfish::spawnAnim()` (`0x00b93e21`) | `5` (`Explode`) | Nube de explosión al emerger de bloque infestado (`EntityEvent 27 / 0x1b`). |
| **Witch** | `Witch::handleEntityEvent()` (`0x00b97539`) | `37` (`WitchSpell`) | Partículas moradas `SpellParticle` (hechizo bruja) alrededor de la cabeza/cuerpo. |
| **Guardian / Elder** | `Guardian::aiStep()` (`0x00b90011`) | `1` (`Bubble`) | Emite burbujas al nadar en agua y a lo largo del trayecto del rayo láser. |
| **Squid** | `Squid::aiStep()` (`0x00afaa11`) | `1` (`Bubble`) | Burbujas al impulsarse bajo el agua. |
| **Wolf** | `Wolf::normalTick()` (`0x00afb3f9`) | `21` (`Splash`) | Gotas de agua salpicando alrededor del cuerpo durante la sacudida (`mIsWet && mIsShaking`). |
| **Villager** | `Villager::handleEntityEvent()` (`0x00b9b339`) | `17` (`Heart`, ev `21`), `32` (`VillagerAngry`, ev `22`), `33` (`VillagerHappy`, ev `23`) | Vía `Villager::_addParticlesAroundSelf()` (`0x00b9b361`). |
| **WitherBoss** | `WitherBoss::aiStep()` (`0x00affa19`) | `4` (`Smoke`) + `26` (`MobSpell`) | Humo continuo del cuerpo y partículas `MobSpell` oscuras (y gris claro durante invulnerabilidad) desde las 3 cabezas. |
| **EnderDragon** | `EnderDragon::aiStep()` (`0x00b89c89`), `tickDeath()` (`0x00b8c459`) | `14` (`HugeExplosion`), `15` (`HugeExplosionSeed`) | Explosiones gigantes continuas durante los 200 ticks de muerte; `DragonFireball` deja `AreaEffectCloud` con `41` (`DragonBreath`). |
| **Slime / LavaSlime** | `Slime::normalTick()` (`0x00b9573d`) | `30` (`Slime`) / `7` (`Flame`) `[verificado en Slime/LavaSlime]` | Al aterrizar (`onGround && !wasOnGround`), emite partículas de impacto proporcionales a `size`. |

---

## 4. Sistema de Audio de Mobs (1.0.2.1)

### 4.1 Mecanismo Compartido y Temporizadores (`libminecraftpe.so` + `sounds_system.md`)

- **Despacho unificado**: En 1.0.2.1 los mobs no usan getters de string; emiten `LevelSoundEvent` mediante `Entity::playSound()` (`0x00b253d1`, bloqueado si `isSilent()`) o `Entity::playSynchronizedSound()` (`0x00b2e955`), resueltos por `SoundMapping::getSound()` (`0x01337659`) desde `vanilla_sounds.json` → `sounds.json`.
- **Pitch de bebés**: `SoundMapping::getSound()` suma **`+0.5f`** al pitch muestreado cuando `isBaby() == true` (`SynchedEntityData(0)` bit 11 / byte `+0x11` bit 3).
- **Frecuencia de sonido `ambient`** (`Mob::baseTick` `0x00b8011e..0x00b80166`):
  - Cada 16 ticks (`(ambientSoundTime++ & 0xf) == 0`), si `(rand() % mAmbientSoundInterval) < ambientSoundTime` → reinicia `ambientSoundTime = -getAmbientSoundPostponeTicks()` y llama `Mob::playAmbientSound()` (`0x00b8002a`).
  - **Overrides de `getAmbientSoundPostponeTicks()`**:
    - `Mob` default (`0x00b7fff5`): **`160` ticks (8 s)**
    - `Animal` (`0x00af2029`): **`240` ticks (12 s)**
    - `Horse` (`0x00af411d`): **`400` ticks (20 s)**
    - `Squid` (`0x00afb11b`): **`120` ticks (6 s)**
    - `Ghast` (`0x00b8f6a5`): **`100` ticks (5 s)**
    - `Guardian` (`0x00b8ff85`): **`160` ticks (8 s)**
- **Eventos compartidos de ciclo de vida**:
  - `Mob::playAmbientSound` (`0x00b8002a`) / `playSpawnSound` (`0x00b8008a`): cabeza en agua (`Material::Water=5` en `attachPos(3)`) → `ambient.in.water (0x0b)`; si `isBaby()` → `ambient.baby (0x0a)`; si no → `ambient (0x09)`.
  - `Mob::handleEntityEvent` (`0x00b85a9d`): `EntityEvent::HURT (2)` → `hurt.in.water (0x11)` / `hurt (0x10)`; `EntityEvent::DEATH (3)` → `death.in.water (0x0e)` / `death (0x0d)`.
  - `Mob::causeFallDamage` (`0x00b81e41`): si daño `> 4` → `fall.big (0x17)`, si no → `fall.small (0x18)` + sonido interactivo de bloque `fall (0x08)`.
  - `Mob::jumpFromGround` (`0x00b855f5`): `jump (0x03)` con `data = blockID`.
  - `Entity::_playStepSound` (`0x00b2e8e0`) / `Mob::_playStepSound` (`0x00b817f8`): `step (0x02)` con `data = blockID` (sonido del bloque), **excepto** los mobs con override (`data = -1`): `Chicken` (`0x00af2eb8`), `Cow` (`0x00af3054`), `Pig` (`0x00af63dc`), `IronGolem` (`0x00af5be0`), `Silverfish` (`0x00b93d9c`), `Spider` (`0x00b96890`), más los que definen `step` en `vanilla_sounds.json` (`sheep`, `wolf`, `polarbear`, `zombie`, `husk`, `ZombieVillager`, `skeleton`, `witherskeleton`, `stray`, `endermite`, `cavespider`).
  - `Entity::setTarget` (`0x00b22f60`): al fijar objetivo Mob → `mob.warning (0x55)` o `mob.warning.baby (0x56)`.
  - `Entity::doWaterSplashEffect` (`0x00b2fab8`) y `Entity::_playMovementSound` (`0x00b25158`): `splash (0x19)` y `swim (0x1c)` con volumen codificado en `data = (int)(vol * 2^31)`.

### 4.2 Tabla Completa de Audios por Mob (`vanilla_sounds.json` + `sounds.json` + Triggers Binarios)

> Base por defecto en `vanilla_sounds.json` cuando no se indica otro: `vol = 1.0`, `pitch = [0.8, 1.2]`.

| Mob (`entity_sounds` key) | Base `(vol, pitch)` | `ambient` | `hurt` | `death` | `step` `(vol, pitch)` | Sonidos Especiales y Condiciones Exactas (`.so` / JSON) |
|---|---|---|---|---|---|---|
| `chicken` | `(1.0, [0.8,1.2])` | `mob.chicken.say` | `mob.chicken.hurt` | `mob.chicken.hurt` | `mob.chicken.step` `(0.15, 1.0)` | `plop` (`0x21` → `mob.chicken.plop`) al poner huevo en `Chicken::aiStep` (`0x00af2a71`). |
| `cow` | `(1.0, [0.8,1.2])` | `mob.cow.say` | `mob.cow.hurt` | `mob.cow.hurt` | `mob.cow.step` `(0.15, 1.0)` | `milk` (`0x2b` → `mob.cow.milk`) en `cow.json` interact con cubo. |
| `mushroomcow` | `(1.0, [0.8,1.2])` | `mob.cow.say` | `mob.cow.hurt` | `mob.cow.hurt` | `mob.cow.step` `(0.15, 1.0)` | `milk` (`0x2b`), `shear` (`0x2a`) en `mushroom_cow.json`. |
| `pig` | `(1.0, [0.8,1.2])` | `mob.pig.say` | `mob.pig.say` | `mob.pig.death` | `mob.pig.step` `(0.15, 1.0)` | `boost` (`0x13` → `mob.pig.boost`, `1.0/1.0`) en `BoostableComponent::boost` (`0x00b052c0`); `saddle` (`0x23`) en `pig.json`; `death.to.zombie` (`mob.pig.death`, `vol=2.0`). |
| `sheep` | `(1.0, [0.8,1.2])` | `mob.sheep.say` | `mob.sheep.say` | `mob.sheep.say` | `mob.sheep.step` `(0.15, 1.0)` | `shear` (`0x2a` → `mob.sheep.shear`) en `sheep.json`. |
| `wolf` | `(1.0, [0.8,1.2])` | `mob.wolf.bark` | `mob.wolf.hurt` | `mob.wolf.death` | `mob.wolf.step` `(0.15, 1.0)` | `shake` (`0x20` → `mob.wolf.shake`, `1.0/[0.8,1.2]`) en `Wolf::normalTick` (`0x00afb3f9`) al iniciar sacudida. *(Nota: `growl`, `whine`, `panting` existen en `sounds.json` pero no están mapeados en `vanilla_sounds.json` 1.0.2.1.)* |
| `ocelot` | `(1.0, [0.8,1.2])` | `mob.cat.meow` | `mob.cat.hit` | `mob.cat.hit` | *(bloque)* | *(Nota: `mob.cat.hiss`, `purr`, `purreow` existen en `sounds.json` pero no están mapeados en `vanilla_sounds.json` 1.0.2.1.)* |
| `rabbit` | `(0.8, [0.8,1.2])` | `mob.rabbit.idle` (`subvol 0.25`) | `mob.rabbit.hurt` (`subvol 0.5`) | `mob.rabbit.death` (`bunnymurder`, `0.5`) | interactivo: bloque `(0.0375, 1.5)` | `interactive_sounds.entity_sounds.rabbit` multiplica cualquier sonido de paso/salto de bloque por `(0.0375, 1.5)`. |
| `bat` | `(0.1, [0.76,1.14])` | `mob.bat.idle` | `mob.bat.hurt` | `mob.bat.death` | *(vuela)* | `takeoff` (`0x1f` → `mob.bat.takeoff`, `vol=0.05, pitch=[0.8,1.2]`) en `Bat::normalTick` (`0x00af217d`) al despegar del techo. |
| `squid` | `(0.4, [0.8,1.2])` | `mob.squid.ambient` | `mob.squid.hurt` | `mob.squid.death` | *(nada)* | Sin sonidos especiales adicionales. |
| `polarbear` | `(1.0, [0.8,1.2])` | `mob.polarbear.idle` / bebé: `mob.polarbear_baby.idle` | `mob.polarbear.hurt` | `mob.polarbear.death` | `mob.polarbear.step` `(0.15, 1.0)` | `mob.warning` (`0x55` → `mob.polarbear.warning`, `vol=1.2, pitch=1.0`) desde `Entity::setTarget` (`0x00b22f60`). |
| `horse` | `(0.8, [0.8,1.2])` | `mob.horse.idle` | `mob.horse.hit` | `mob.horse.death` | interactivo: wood=`mob.horse.wood`, otros=`mob.horse.soft` `(0.15, 1.0)` | `mad` (`0x12` → `mob.horse.angry`, `Horse::makeMad` `0x00af4864`); `saddle` (`0x23` → `mob.horse.leather`, `0.5/1.0`); `armor` (`0x24` → `mob.horse.armor`, `0.5/1.0`); `add.chest` (`mob.horse.armor`, `1.0`); `breathe` (`0x0c` → `mob.horse.breathe`, `0.6/1.0`, cada 3 pasos si `gallop>=6 && rand%10==0`); `jump` (`mob.horse.jump`, `0.4/1.0`); `land` (`0x22` → `mob.horse.land`, `0.4/1.0`, `Horse::causeFallDamage` `0x00af3a01` si `dist>1`); `eat` (`mob.horse.eat`, `vol=[0.5,1.5]`); `heavy.step` (`0x06` → `mob.horse.wood`); `gallop` (`0x07` → `mob.horse.gallop`, en `Horse::_playStepSound` `0x00af3fb4`). |
| `donkey` / `mule` | `(0.8, [0.8,1.2])` | `mob.horse.donkey.idle` | `mob.horse.donkey.hit` | `mob.horse.donkey.death` | igual que `horse` | `mad` → `mob.horse.donkey.angry`; resto (`saddle`, `armor`, `add.chest`, `breathe`, `jump`, `land`, `eat`, `heavy.step`, `gallop`) igual que `horse`. |
| `skeletonhorse` | `(0.8, [0.8,1.2])` | `mob.horse.skeleton.idle` | `mob.horse.skeleton.hit` | `mob.horse.skeleton.death` | igual que `horse` | Igual que `horse` (sin `mad` ni `eat` en `vanilla_sounds.json`). |
| `zombiehorse` | `(0.8, [0.8,1.2])` | `mob.horse.zombie.idle` | `mob.horse.zombie.hit` | `mob.horse.zombie.death` | igual que `horse` | Igual que `horse` (sin `mad` ni `eat` en `vanilla_sounds.json`). |
| `villager` | `(1.0, [0.8,1.2])` | `mob.villager.idle` | `mob.villager.hit` | `mob.villager.death` | *(bloque)* | `death.to.zombie` (`0x0f` → `mob.villager.death`) en `Villager::onLightningHit` (`0x00b9bc7c`, si `!isBaby`). |
| `irongolem` | `(1.0, [0.8,1.2])` | `mob.irongolem.say` *(falta en `sounds.json`!)* | `mob.irongolem.hit` | `mob.irongolem.death` | `mob.irongolem.walk` `(1.0, 1.0)` | `throw` (`0x26` → `mob.irongolem.throw`, `1.0/1.0`) en `IronGolem::doHurtTarget` (`0x00af5ab8`) y `handleEntityEvent(4)` (`0x00af5b65`). |
| `snowgolem` | `(1.0, [0.8,1.2])` | *(silencioso)* | `mob.snowgolem.hurt` | `mob.snowgolem.death` | *(bloque)* | `shoot` (`0x33` → `mob.snowgolem.shoot` → `random/bow`) en `SnowGolem::performRangedAttack` (`0x00af9658`); `shear` (`0x2a`) en `snowgolem.json`. |
| `zombie` | `(1.0, [0.8,1.2])` | `mob.zombie.say` | `mob.zombie.hurt` | `mob.zombie.death` | `mob.zombie.step` `(0.15, 1.0)` | Golpe/rotura de puertas: `mob.zombie.wood` / `mob.zombie.woodbreak`. |
| `husk` | `(1.0, [0.8,1.2])` | `mob.husk.ambient` | `mob.husk.hurt` | `mob.husk.death` | `mob.husk.step` `(0.15, 1.0)` | — |
| `ZombieVillager` | `(1.0, [0.8,1.2])` | `mob.zombie.say` | `mob.zombie.hurt` | `mob.zombie.death` | `mob.zombie.step` `(0.15, 1.0)` | `remedy` (`0x35` → `mob.zombie.remedy`) en `handleEntityEvent(16)` (`0x00b98dcd`) y `zombie_villager.json`; `unfect` (`0x36` → `mob.zombie.unfect`) al completarse la curación. |
| `pigzombie` | `(1.0, [0.8,1.2])` | `mob.zombiepig.zpig` | `mob.zombiepig.zpighurt` | `mob.zombiepig.zpigdeath` | *(bloque)* | `mad` (`0x12` → `mob.zombiepig.zpigangry`, **`vol=2.0, pitch=[1.44, 2.16]`**) en `PigZombie::normalTick` (`0x00b92125`). |
| `creeper` | `(1.0, [0.8,1.2])` | *(silencioso)* | `mob.creeper.say` | `mob.creeper.death` | *(bloque)* | `fuse` (`0x30` → `random.fuse`, **`vol=1.0, pitch=0.5`**) en `Creeper::normalTick` (`0x00b89335`) al iniciar mecha; `ignite` (`0x2f` → `fire.ignite`) en `creeper.json` con mechero; explosión `random.explode`. |
| `skeleton` / `witherskeleton` | `(1.0, [0.8,1.2])` | `mob.skeleton.say` | `mob.skeleton.hurt` | `mob.skeleton.death` | `mob.skeleton.step` `(1.0, 1.0)` | Disparo arco vía `ShooterComponent::onShoot` (`0x00b19b50` → `random.bow`). |
| `stray` | `(1.0, [0.8,1.2])` | `mob.stray.ambient` | `mob.stray.hurt` | `mob.stray.death` | `mob.stray.step` `(1.0, 1.0)` | Disparo arco vía `ShooterComponent::onShoot`. |
| `spider` / `cavespider` | `(1.0, [0.8,1.2])` | `mob.spider.say` | `mob.spider.say` | `mob.spider.death` | `mob.spider.step` `(1.0, 1.0)` | — |
| `slime` | `(1.0, [0.8,1.2])` | *(silencioso)* | `mob.slime.small` | `mob.slime.small` | *(squish)* | `squish.big` (`0x15` → `mob.slime.big`, `1.0/[0.64,0.96]`, si `size > 1`) y `squish.small` (`0x16` → `mob.slime.small`, `1.0/[0.64,0.96]`, si `size <= 1`) en `Slime::playJumpSound`/`playLandSound` (`0x00b95494`/`0x00b954d2`); `attack` (`0x27` → `mob.attack`, *falta en `sounds.json`!*). |
| `lavaslime` | `(1.0, [0.8,1.2])` | *(silencioso)* | `mob.magmacube.small` | `mob.magmacube.small` | *(squish)* | `squish.big` → `mob.magmacube.big` (`1.0/[0.64,0.96]`), `squish.small` → `mob.magmacube.small` (`1.0/[0.64,0.96]`), `attack` → `mob.attack` (*falta en `sounds.json`!*). |
| `enderman` | `(1.0, [0.8,1.2])` | `mob.enderman.idle` *(typo! `sounds.json` tiene `mob.endermen.idle`)* | `mob.endermen.hit` | `mob.endermen.death` | *(bloque)* | `stare` (`mob.endermen.stare`, `1.0/1.0`); teleport vía `TeleportComponent` (`mob.endermen.portal`, `portal`/`portal2`). *(Nota: `mob.endermen.scream` existe en `sounds.json`.)* |
| `silverfish` | `(1.0, [0.8,1.2])` | `mob.silverfish.say` | `mob.silverfish.hit` | `mob.silverfish.kill` | `mob.silverfish.step` `(0.15, 1.0)` | — |
| `endermite` | `(1.0, [0.8,1.2])` | `mob.endermite.say` | `mob.endermite.hit` | `mob.endermite.kill` | `mob.endermite.step` `(0.15, 1.0)` | Reutiliza assets `mob/silverfish/*`. |
| `ghast` | **`(1000.0, [0.8,1.2])`** | `mob.ghast.moan` (`subvol 0.5`) | `mob.ghast.scream` (`subvol 0.5`) | `mob.ghast.death` (`subvol 0.5`) | *(vuela)* | `warn` (`0x29` → `mob.ghast.charge`, `subvol 0.5`) en `RangedAttackGoal::tick` (`0x00ae37d8`); `shoot` (`0x33` → `mob.ghast.fireball`) en `ShooterComponent::onShoot`; `scream` → `mob.ghast.affectionate_scream`. |
| `blaze` | `(1.0, [0.8,1.2])` | `mob.blaze.breathe` | `mob.blaze.hit` | `mob.blaze.death` | *(flota)* | `shoot` (`0x33` → `mob.blaze.shoot` → `mob/ghast/fireball4` `subvol 3.0`); además `Blaze::aiStep` (`0x00b88d79`) reproduce `Fire (0x2e)` (`fire.fire`) ambiental. |
| `witch` | `(1.0, [0.8,1.2])` | `mob.witch.ambient` | `mob.witch.hurt` | `mob.witch.death` | *(bloque)* | `drink` (`0x1d` → `mob.witch.drink`, `1.0/1.0`, `EntityEvent 29`); `throw` (`0x26` → `mob.witch.throw`, `1.0/1.0`, `EntityEvent 30`) en `Witch::handleEntityEvent` (`0x00b97539`). |
| `guardian` | `(1.0, [0.8,1.2])` | tierra: `mob.guardian.land_idle`; **agua**: `mob.guardian.ambient` | tierra: `mob.guardian.land_hit`; **agua**: `mob.guardian.hit` | tierra: `mob.guardian.land_death`; **agua**: `mob.guardian.death` | *(nada)* | `guardian.flop` (`0x53` → `mob.guardian.flop`, `1.0/1.0`) en `Guardian::aiStep` (`0x00b90011`) cuando está fuera del agua. (`mob.guardian.attack_loop` existe en `sounds.json`.) |
| `elderguardian` | `(1.0, [0.8,1.2])` | tierra: `mob.guardian.land_idle`; **agua**: `mob.elderguardian.idle` | tierra: `mob.guardian.land_hit`; **agua**: `mob.elderguardian.hit` | `mob.elderguardian.death` (agua y tierra) | *(nada)* | `guardian.flop` (`0x53`); `elderguardian.curse` (`0x54` → `mob.elderguardian.curse`, `1.0/1.0`) reproducido en `LocalPlayer::handleEntityEvent(0x23)` (`0x0116fdfc`) junto al fantasma de maldición. |
| `shulker` | `(1.0, [0.8,1.2])` | `mob.shulker.ambient` | `mob.shulker.hurt` *(nota: `mob.shulker.close.hurt` existe en `sounds.json`)* | `mob.shulker.death` | *(inmóvil)* | `shulker.open` (`0x58` → `mob.shulker.open`) y `shulker.close` (`0x59` → `mob.shulker.close`) en `PeekComponent::tick` (`0x00b116fc`); `teleport` (`0x57` → `mob.shulker.teleport`) en `Shulker::teleportSomewhere` (`0x00b93309`); `shoot` (`0x33` → `mob.shulker.shoot`, `subvol 2.0`) en `ShooterComponent::onShoot`. |
| `witherboss` | `(1.0, [0.8,1.2])` | `mob.wither.ambient` | `mob.wither.hurt` | `mob.wither.death` | *(vuela)* | `spawn` (`0x32` → `mob.wither.spawn`, `1.0/1.0`) al completar carga inicial en `WitherBoss::aiStep` (`0x00affa19`); `shoot` (`0x33` → `mob.wither.shoot`, **`vol=3.0, pitch=1.0`**) en `_performRangedAttack` (`0x00b01a70`); `break.block` (`0x34` → `mob.wither.break_block`, `1.0/1.0`) en `destroyBlocks` (`0x00b00bc0`). |
| `dragon` | **`(100.0, [0.8,1.2])`** | *(usa `mad`)* | `mob.enderdragon.hit` (`subvol 7`) | `mob.enderdragon.death` (`subvol 8`) | *(vuela)* | `flap` (`0x1b` → `mob.enderdragon.flap`, `subvol 5`) y `mad` (`0x12` → `mob.enderdragon.growl`, `subvol 8`) en `EnderDragon::aiStep` (`0x00b89c89`) y `DragonFlamingGoal::tick` (`0x00acab10`); `death` en `tickDeath` (`0x00b8c459`). |
| `minecraft:npc` | `(1.0, [0.8,1.2])` | `mob.villager.idle` | `mob.villager.hit` | `dig.wood` | *(bloque)* | — |

---

## 5. Físicas, Hitboxes, Atributos y Comportamiento en Agua/Lava/Fuego

### 5.1 Constantes Físicas Globales Verificadas en `libminecraftpe.so`

- **Gravedad, drag y fricción (`Mob::travel` `0x00b822e9`)**:
  - **En aire / tierra**:
    - Fricción horizontal base en aire: **`0.91f`**. En suelo: `blockFriction * 0.91f` (bloque normal `0.6f * 0.91f =` **`0.546f`**).
    - Gravedad por tick: **`-0.08f`** bloques/tick² (`-32` bloques/s² nominales antes de drag).
    - Drag vertical en aire: **`0.98f`** por tick (velocidad terminal `~-3.92` b/tick).
    - Empuje en escalera (`onLadder`): limita `vel.x/z` a `[-0.15, +0.15]` y `vel.y >= -0.15`; si colisiona horizontalmente sube a `+0.2f`.
  - **En agua (`isInWater()`)**:
    - `Mob::getWaterSlowDown()` (`0x00b822dd`): **`0.8f`** (`0x3f4ccccd`). **Override único**: `PolarBear::getWaterSlowDown()` (`0x00af65b9`) = **`0.98f`** (`0x3f7ae148`).
    - Aceleración lateral base en agua: `0.02f` (modificable por Depth Strider); gravedad en agua: **`-0.02f`** por tick; drag vertical en agua: **`0.8f`**.
    - Al colisionar contra borde en agua con espacio libre arriba (`isFree(vel.x, vel.y + 0.6f, vel.z)`): impulso de salida **`vel.y = 0.3f`** (en `Mob::travel`).
    - `Entity::updateWaterState()` (`0x00b2f9a1`): comprueba `MaterialType::Water (5)`, dispara `doWaterSplashEffect()`, resetea `fallDistance = 0.0f` (`+0xc8`), y apaga fuego (`onFireTicks = 0`, `+0x164`) — también extingue fuego en calderos con agua (reduciendo nivel de agua en 1).
  - **En lava (`isInLava()`)**:
    - `Entity::isInLava()` (`0x00b23a15`): comprueba `MaterialType::Lava (6)` en `mBB.grow(-0.1f, -0.4f, -0.1f)`.
    - Drag en lava (`Mob::travel`): **`0.5f`** en X/Y/Z; gravedad **`-0.02f`** por tick.
    - `Entity::lavaHurt()` (`0x00b2952d`): si `!isFireImmune` (`+0x15f`), inflige **`4` de daño** (`EntityDamageCause::Lava = 8`) y prende fuego.
    - **Override `LavaSlime::isInLava()` (`0x00b91b61`)**: retorna **`false`** (sin drag en lava) y `LavaSlime::isOnFire()` (`0x00b91b01`) retorna **`false`**.
- **Salto y auto-step**:
  - `Mob::getJumpPower()` (`0x00b85c6d`): **`0.42f`** (`0x3ed70a3d`, `+0.1f` por nivel de Jump Boost en `Mob::jumpFromGround` `0x00b855f5`).
  - `Mob::mMaxAutoStep` (`+0x12c`, `Mob::Mob` `0x00b7e0b9`): **`0.5625f`** (`9/16`). **Override**: `EnderMan::EnderMan` (`0x00b8ccd1`) = **`1.0625f`** (`17/16`). `Horse` usa `foot_size` (1.0 bloque).
- **Daño de caída (`Mob::causeFallDamage` `0x00b81e41`)**:
  - Fórmula base: `dmg = ceil(fallDistance * fallDamageScale - 3.0f - (jumpBoostAmp + 1))`.
  - Mobs inmunes (`minecraft:fall_damage: {"value": 0.0}` o override `bx lr`): `Bat` (`0x00af2709`), `Blaze`, `Chicken`, `EnderDragon`, `Ghast`, `IronGolem`, `LavaSlime`, `Ocelot`, `SnowGolem`, `WitherBoss` (`0x00b03879`).
  - `Horse::causeFallDamage` (`0x00af3a01`): **`ceil(fallDistance * 0.5f - 3.0f)`** (inmune hasta 6 bloques; transmite el mismo daño al jinete).
- **Respiración y ahogamiento (`BreathableComponent::tick` `0x00b06bf9`)**:
  - Suministro base: `totalSupply = 15s` (`300` ticks, `SynchedEntityData(44)`), `suffocateTime = 0`. Al agotarse el aire: inflige **`2` de daño** (`EntityDamageCause::Drowning = 9` en agua, `Suffocation = 4` en aire para `Squid`) cada vez que `airSupply <= suffocateTime`, reiniciando `airSupply = 0`.
  - **En agua**: `Squid` (`breathesAir: false, breathesWater: true` → se ahoga en tierra); `Guardian` / `ElderGuardian` (`breathesWater: true` → respira en agua y aire); `Blaze`, `EnderDragon`, `LavaSlime`, `Agent`, `Npc`, `TripodCamera` carecen de `BreathableComponent` (no se ahogan).
- **Daño por agua/lluvia/calor**:
  - `minecraft:hurt_when_wet: true`: **`Blaze`** (JSON), **`EnderMan`** (en agua/lluvia se teletransporta y sufre daño), **`SnowGolem`** (`SnowGolem::aiStep` `0x00af9429`: si `isInWaterOrRain()` → **`1` daño** `cause=12`; si `biome.getTemperature() > 1.0f` → **`1` daño** `cause=12`; si `temp < 0.81f` deja capas de nieve en las 4 esquinas `±0.25`).
- **Empuje y colisión sólida (`Mob::isPushable` `0x00b7ff3f`, `combat_entities_system.md` §4.3)**:
  - Empujables por defecto si `!isRemoved() && !isImmobile()`.
  - **NO empujables (`isPushable() = false`)**: `Bat` (`0x00af2167`), `Shulker` (`0x00b938ad`, además `mCollidableMob = true` → hitbox sólida como bloque), `EnderDragon` (`0x00b8ca09`, además `mNoPhysics = true` en `0x00b896cd`), `Npc` (`0x00b99987`), `Agent` (`0x00ac0a19`), `TripodCamera` (`0x00b7d3f1`).
  - `Horse::isPushable()` (`0x00af38fb`): solo empujable si no tiene jinete (`riders.empty()`).
- **Atributos registrados en C++ (`Mob::registerAttributes` `0x00b7e74d`, `Horse::registerAttributes` `0x00af34d9`)**:
  - `HEALTH` (default `20.0f`), `ABSORPTION` (`max 16.0f`), `KNOCKBACK_RESISTANCE` (`[0.0f..1.0f]`), `MOVEMENT_SPEED` (default `0.7f`, sobrescrito por cada `entities/*.json`), `LUCK` (`[-1024..1024]`), `UNDERWATER_MOVEMENT_SPEED` (`1.0f`), `FOLLOW_RANGE` (`[0, 16.0f, 2048.0f]`). `Horse` registra `HORSE_JUMP_STRENGTH` (`[0.0f, 0.7f, 2.0f]`).

---

### 5.2 Tabla Maestra de Físicas de los 45 Mobs (`libminecraftpe.so` + `entities/*.json`)

| Mob | Hitbox `W×H` (Escala adulto / bebé) | `eyeHeight` | `maxHealth` | `movement` (base) | `kbRes` | `fallDmg` | Agua / Lava / Fuego / Sol / Físicas Especiales |
|---|---|---|---|---|---|---|---|
| `chicken` | `0.6 × 0.8` (`1.0` / `0.5`) | `0.85*H` | `4` | `0.25` | `0` | **`0.0`** | **Planeo** (`Chicken::aiStep` `0x00af2a71`): `!onGround && !inWater && vy<0` → `vy *= 0.6f`. Flota (`behavior.float`). |
| `cow` | `0.9 × 1.3` (`1.0` / `0.5`) | `0.85*H` | `10` | `0.25` (max `0.5`) | `0` | Normal | Flota (`behavior.float`), respira aire (`15s`). |
| `mushroom_cow` | `0.9 × 1.3` (`1.0` / `0.5`) | `0.85*H` | `10` | `0.25` (max `0.5`) | `0` | Normal | Igual que `cow`. |
| `pig` | `0.9 × 0.9` (`1.0` / `0.5`) | `0.85*H` | `10` | `0.25` (max `0.5`) | `0` | Normal | Flota (`priority 2`). `Pig::onLadder` (`0x00af6469`) override especial. |
| `sheep` | `0.9 × 1.3` (`1.0` / `0.5`) | `0.85*H` | `8` | `0.25` (max `0.5`) | `0` | Normal | `Sheep::jumpFromGround` (`0x00af9337`): bloqueado mientras come hierba (`eatTimer > 0`). |
| `wolf` | `0.6 × 0.8` (`1.0` / `0.5`) | `0.85*H` | `8` (domado **`20`**) | `0.3` | `0` | Normal | Flota. Se moja en agua/lluvia (`mIsWet`) y se sacude al salir. |
| `ocelot` | `0.6 × 0.7` (`1.0` / `0.5`) | `0.85*H` | `10` (domado **`20`**) | `0.3` | `0` | **`0.0`** | Inmune a caída (`ocelot.json`). Flota. |
| `rabbit` | `0.67 × 0.67` (**`0.6`** / **`0.4`**) | `0.85*H` | `3` | `0.3` | `0` | Normal | `Rabbit::getJumpPower` (`0x00af6815`): **`0.5f`** al subir bloque (`wantedY > y + 0.5`), o tabla `MoveType`. |
| `bat` | `0.5 × 0.9` (render `0.35`) | `0.85*H` | `6` | `0.1` | `0` | **`0.0`** | **Vuelo 3D** (`Bat::normalTick` `0x00af217d`): `vy *= 0.6f` al volar; se cuelga de techos (`isResting`). No empujable (`0x00af2167`). |
| `squid` | `0.95 × 0.95` (`1.0` / `0.5`) | `0.85*H` | `10` | `0.2` (max `0.5`) | `0` | Normal | **Acuático** (`Squid::aiStep` `0x00afaa11`, `travel` `0x00afb08d`): `breathesAir: false, breathesWater: true` (se ahoga en tierra tras 15s); en agua se impulsa con `tentacleAngle`, en aire cae (`vy -= 0.08`, `vy *= 0.98`, `vx/vz *= 0.9`). `getJumpPower = 0.2f` (`0x00afb0e3`). |
| `polarbear` | `1.3 × 1.4` (`1.0` / `0.5`; render `1.2`) | `0.85*H` | `30` | `0.25` | `0` | Normal | **`getWaterSlowDown() = 0.98f`** (`0x00af65b9`, nada muy rápido sin frenarse). Flota. |
| `horse` | `1.4 × 1.6` (potro `0.5→1.0`) | `0.85*H` | `15..30` | `0.1125..0.3375` | `0` | **`0.5x`** | `jump_strength`: `0.4..1.0` (`Horse::registerAttributes` `0x00af34d9`, `Horse::travel` `0x00af4995`). `Horse::causeFallDamage` (`0x00af3a01`): mitad de daño. `onLadder = false` (`0x00af521d`). `isPushable = riders.empty()`. |
| `donkey` | `1.4 × 1.6` (render `0.87`) | `0.85*H` | `15..30` | `0.175` | `0` | **`0.5x`** | `jump_strength: 0.5`. Resto igual que `horse`. |
| `mule` | `1.4 × 1.6` (render `0.92`) | `0.85*H` | `15..30` | `0.175` | `0` | **`0.5x`** | `jump_strength: 0.5`. Resto igual que `horse`. |
| `skeleton_horse` | `1.4 × 1.6` | `0.85*H` | `15` | `0.2` | `0` | **`0.5x`** | `jump_strength: 0.4..1.0`. No-muerto, flota. |
| `zombie_horse` | `1.4 × 1.6` | `0.85*H` | `15` | `0.2` | `0` | **`0.5x`** | `jump_strength: 0.4..1.0`. No-muerto, flota. |
| `villager` | `0.6 × 1.8` (`1.0` / `0.5`; render `0.9375`) | **`1.62` / `0.81`** (`0x00b9b255`) | `20` | `0.5` | `0` | Normal | Flota, respira aire. |
| `irongolem` | `1.4 × 2.9` | `0.85*H` | **`100`** | `0.25` | **`1.0`** | **`0.0`** | **100% resistencia a knockback**, inmune a caída. **Sin `behavior.float`** (se hunde y camina por el fondo del agua). |
| `snowgolem` | `0.4 × 1.8` | `0.85*H` | `4` | `0.2` | `0` | **`0.0`** | **Daño por agua/lluvia y calor** (`SnowGolem::aiStep` `0x00af9429`): `1` daño en agua/lluvia o bioma con `temp > 1.0f`; deja nieve si `temp < 0.81f`. |
| `zombie` | `0.6 × 1.8` (`1.0` / `0.5`) | `0.85*H` | `20` | `0.23` (bebé **`0.35`**) | `0` | Normal | **Arde al sol** (solo adulto: `burns_in_daylight` en `zombie_adult`). `getRidingHeight = base - 0.5f` (`0x00b987c9`). |
| `husk` | `0.6 × 1.8` (`1.0` / `0.5`) | `0.85*H` | `20` | `0.23` (bebé **`0.35`**) | `0` | Normal | **NO arde al sol** (sin `burns_in_daylight`). |
| `zombie_villager` | `0.6 × 1.8` (`1.0` / `0.5`) | `0.85*H` | `20` | `0.23` (bebé **`0.35`**) | `0` | Normal | **Arde al sol** (solo adulto). |
| `zombie_pigman` | `0.6 × 1.8` (`1.0` / `0.5`) | `0.85*H` | `20` | `0.23` (max `0.5`) | `0` | Normal | **`fire_immune: true`**, `burns_in_daylight: false`. Flota. |
| `creeper` | `0.6 × 1.8` | `0.85*H` | `20` | `0.2` | `0` | Normal | Flota, respira aire. |
| `skeleton` | `0.6 × 1.95` | `0.85*H` | `20` | `0.25` | `0` | Normal | **Arde al sol** (`burns_in_daylight`). `getRidingHeight = base - 0.5f` (`0x00b94a39`). |
| `stray` | `0.6 × 1.95` | `0.85*H` | `20` | `0.25` | `0` | Normal | **Arde al sol** (`burns_in_daylight`). |
| `wither_skeleton` | `0.72 × 2.0` (`scale 1.2` → `0.864 × 2.4`) | `0.85*H` | `20` | `0.25` | `0` | Normal | **`fire_immune: true`**, no arde al sol. |
| `spider` | `1.4 × 0.9` | `0.85*H` | `16` | `0.3` | `0` | Normal | **Escala muros** (`Spider::onLadder` `0x00b96817` lee `EntityFlags(18)` `WALLCLIMBING`). **Inmune a telaraña** (`Spider::makeStuckInWeb` `0x00b96823` = no-op). |
| `cavespider` | `0.7 × 0.5` (render `0.7`) | `0.85*H` | `12` | `0.3` | `0` | Normal | Hereda `Spider::onLadder` y `makeStuckInWeb`. |
| `slime` | `0.51*size × 0.51*size` (`0x00b95e7c`; JSON `0.52/0.78/1.04`) | `0.85*H` | `16 / 4 / 1` | `0.25 / 0.22 / 0.21` | `0` | Normal | Movimiento por saltos (`slime_keep_on_jumping`, `slime_float`). |
| `magma_cube` | `0.51*size × 0.51*size` (JSON `0.52/0.78/1.04`) | `0.85*H` | `16 / 4 / 1` | `0.25 / 0.22 / 0.2` | `0` | **`0.0`** | **`fire_immune: true`**, `isInLava() = false` (`0x00b91b61`), `isOnFire() = false` (`0x00b91b01`), **`jumpFromGround`: `vy = 0.42f + 0.1f * size`** (`0x00b91b2d`). |
| `enderman` | `0.6 × 2.9` | `0.85*H` | `40` | `0.3` (angry **`0.45`**) | `0` | Normal | **`mMaxAutoStep = 1.0625f`** (`0x00b8ccd1`, sube bloques enteros sin saltar). **Sensible a agua/lluvia** (daño + teletransporte inmediato). |
| `silverfish` | `0.4 × 0.3` | `0.85*H` | `8` | `0.25` | `0` | Normal | Flota (`priority 1`). |
| `endermite` | `0.4 × 0.3` | **`0.1f`** (`0x00b8e02d`) | `8` | `0.25` | `0` | Normal | `getRidingHeight = 0.1f` (`0x00b8e42b`). Flota. |
| `ghast` | `4.0 × 4.0` (render `4.5`) | `0.85*H` | `10` | *(vuela)* | `0` | **`0.0`** | **`fire_immune: true`** (JSON y C++ `0x00b8e641`). **Vuelo sin gravedad** (`Ghast::travel` `0x00b8e9a5`: drag `0.8f` agua, `0.5f` lava, `0.91f` aire / `0.546f` suelo; `onLadder = false` `0x00b8ec99`). |
| `blaze` | `0.5 × 1.8` | `0.85*H` | `20` | `0.23` | `0` | **`0.0`** | **`fire_immune: true`**, **`hurt_when_wet: true`** (daño en agua/lluvia). **Flotación** (`Blaze::travel` `0x00b88ff9`): sube/baja `±0.1f` hacia `target.eyeY + allowedHeightOffset`, sin objetivo cae suave `vy *= 0.6f`. |
| `witch` | `0.6 × 1.8` (default `Entity`; render `0.9375`) | **`1.62f`** (`0x00b97f61`) | `26` | `0.25` | `0` | Normal | Flota (`priority 1`); bebe Water Breathing al sumergirse y Fire Resistance al arder (`Witch::aiStep` `0x00b96b09`). |
| `guardian` | `0.85 × 0.85` | **`0.5*H`** (`0x00b8ff8d`) | `30` | `0.5` | `0` | Normal | `breathesWater: true`. **Nado 3D** (`Guardian::travel` `0x00b90b91`): en agua `moveRelative(0.1f)`, `vel *= 0.9f`, hundimiento lento `-0.005` si quieto; fuera del agua da brincos descontrolados (`aiStep` `0x00b90011`). `maxHeadXRot = 180°` (`0x00b90b83`). |
| `elder_guardian` | `1.99 × 1.99` (render `2.35`) | **`0.5*H`** (`0x00b8ff8d`) | `80` | `0.3` | `0` | Normal | Misma física acuática que `Guardian`, más lento (`0.3`). |
| `shulker` | `1.0 × 1.0` + expansión por `peek` (`0x00b92c22`) | **`0.5f`** (`0x00b93907`) | `30` | `0.0` | *(inmóvil)* | Normal | **`fire_immune: true`**, `isPushable = false` (`0x00b938ad`), **`mCollidableMob = true`** (sólido para caminar encima), `aiStep` (`0x00b928c7`) pone `vel = (0,0,0)` cada tick. `maxHeadXRot = 180°` (`0x00b9390d`). |
| `wither_boss` | `1.0 × 3.0` (render `2.0`) | `0.85*H` | **`600`** (`300/450/600` esc.) | `0.25` | `0` | **`0.0`** | **`fire_immune: true`** (C++ `0x00aff391`), **`makeStuckInWeb = no-op`** (`0x00b03877`), **`causeFallDamage = no-op`** (`0x00b03879`). Vuela con `vy *= 0.6f` y seguimiento aéreo en `WitherBoss::aiStep` (`0x00affa19`). |
| `ender_dragon` | `13.0 × 4.0` (sub-partes) | `0.85*H` | **`200`** | `0.3` (`flying_speed 0.6`) | **`100.0`** | **`0.0`** | **`fire_immune: true`** y **`mNoPhysics = true`** (`0x00b896cd`, atraviesa bloques, destruyendo bloques no-End). `isPushable = false` (`0x00b8ca09`). Vuelo cinemático propio en `EnderDragon::aiStep` (`0x00b89c89`). |
| `npc` | `0.6 × 2.1` | **`1.62f`** (`0x00b9998f`) | `20` | `0.5` | `0` | Normal | `isPushable = false` (`0x00b99987`). |
| `agent` | `0.6 × 0.93` | `0.85*H` | *(invuln)* | `0.25` | `0` | Normal | `isPushable = false` (`0x00ac0a19`), `Agent::travel` (`0x00ac0c1d`) por rejilla. |
| `tripod_camera` | `0.75 × 1.8` | `0.85*H` | `4` | `0.0` | `0` | Normal | `isPushable = false` (`0x00b7d3f1`). |

---

## 6. Discrepancias Exactas en los 9 Mobs Ya Existentes (`MobSystem.cpp`)

| Mob existente en `MobSystem.cpp` | Discrepancias verificadas frente a MCPE 1.0.2.1 (`libminecraftpe.so` / assets) |
|---|---|
| **`Spider`** | **Crítico**: No tiene `SpiderModelData` ni `case MobType::Spider` en `MobManager::render()` (`MobSystem.cpp:2386-2583`) → **invisible al renderizar**; `getMobTexturePath` (`L573`) pide `spider.png` en vez de `spider.tga`; falta `getFlipDegrees = 180°`, escalada de muros (`onLadder`) e inmunidad a telaraña (`makeStuckInWeb`). |
| **`Sheep`** | `getSheepFleeceRGB()` (`L473-482`) solo soporta 6 colores en vez de los **16** de `Palette::getColor()` y carece del ciclo arcoíris `jeb_` (25 ticks en `SheepRenderer::render` `0x0123761d`). |
| **`Creeper`** | Falta estado `isPowered()` (Charged Creeper) y capa eléctrica `geometry.creeper.charged` + `creeper_armor` con UV scroll `0.01f * (tickCount + a)` (`CreeperRenderer::prepareArmor` `0x0121217d`). |
| **`Pig`** | Falta textura `textures/entity/pig/pig_saddle` (`PigRenderer::getSkinPtr` `0x012358d1`), animación de boost (`PigModel::prepareMobModel` `0x0113b0d9`) y `Pig::onLadder` (`0x00af6469`). |
| **`Zombie`** | Faltan capas de armadura (`armor1`/`armor2`), ítems en mano (`additionalRendering`), velocidad bebé `0.35` (vs `0.23` adulto) y renderizado de cabeza grande para bebés (`HumanoidModel::render`). |
| **`PigZombie`** | Faltan capa `hat` (`geometry.pigzombie` / `.baby`), espada de oro en mano, armadura, e inmunidad al fuego/lava (`fire_immune: true`). |
| **`Skeleton`** | Faltan capas de armadura (`armor1`/`armor2`), pose melee vs arco (`SkeletonModel::prepareMobModel` `0x0121c25d`) y variantes `WitherSkeleton` / `Stray`. |
| **`Chicken` / `Cow`** | `Cow` usa `shadowRadius = 0.0f` dinámico en 1.0.2.1; `MobSystem.cpp` no renderiza sombras circulares proyectadas para ningún mob (`EntityRenderDispatcher::render`), ni correas (`renderLeash`). |
| **Física global en `MobSystem.cpp`** | Usa gravedad `28.0f` b/s² (`L808`) y auto-step `0.55f` (`L867`) en vez del tick de 1.0.2.1 (`-0.08f` b/tick² con drag `0.98f` y `mMaxAutoStep = 0.5625f`); `spawnMobAt()` (`L2685`) olvida inicializar `m.maxHealth = getMaxHealthForType(type)` (deja 10 HP); falta daño por ahogamiento (`BreathableComponent::tick` `2 dmg`) y daño real por lava (`4 dmg` + fuego). |

---

## 7. Índice Rápido de Símbolos Binarios Verificados (`libminecraftpe.so`)

| Categoría | Símbolo | Dirección (Thumb) |
|---|---|---|
| Registro Renderers | `EntityRenderDispatcher::updateEntityRenderers()` | `0x01215dc5` |
| Pipeline MobRenderer | `MobRenderer::renderModel` / `setupRotations` / `getFlipDegrees` / `renderLeash` | `0x01231889` / `0x01232091` / `0x01232289` / `0x012324bd` |
| Pipeline Humanoid | `HumanoidMobRenderer::initTextures` / `prepareArmor` / `additionalRendering` | `0x01225b4d` / `0x01227549` / `0x012276e1` |
| Renderers (Escala/Especial) | `BatRenderer::scale` (`0.35`) / `GhastRenderer::scale` (`4.5`) / `PolarBearRenderer::scale` (`1.2`) | `0x01210031` / `0x01221309` / `0x01236c81` |
| Renderers (Escala/Especial) | `VillagerRenderer::scale` (`0.9375`) / `WitchRenderer::scale` (`0.9375`) / `HorseRenderer::scale` | `0x0123d8f5` / `0x0121dc4f` / `0x01225759` |
| Renderers (Escala/Especial) | `CreeperRenderer::scale` / `prepareArmor` / `_getOverlayColor` | `0x01212045` / `0x0121217d` / `0x01212115` |
| Renderers (Escala/Especial) | `SlimeRenderer::scale` / `prepareArmor` / `LavaSlimeRenderer::scale` | `0x0123a9f9` / `0x0123a9a9` / `0x0122da5d` |
| Renderers (Escala/Especial) | `GuardianRenderer::scale` (`2.35`) / `render` (láser) / `renderGuardianGhost` | `0x0122196d` / `0x01221a09` / `0x01222461` |
| Renderers (Escala/Especial) | `WitherBossRenderer::scale` / `prepareArmor` / `render` / `_getOverlayColor` | `0x0123f299` / `0x0123f0f5` / `0x0123f21d` / `0x0123f1d1` |
| Renderers (Escala/Especial) | `EnderDragonRenderer::setupRotations` / `renderEffects` / `_getOverlayColor` | `0x01213891` / `0x01213ab1` / `0x01213a4d` |
| Renderers (Variantes) | `HorseRenderer::render` / `SheepRenderer::render` / `RabbitRenderer::render` / `WolfRenderer::render` | `0x012257d1` / `0x0123761d` / `0x01237305` / `0x0123ffcd` |
| Renderers (Variantes) | `ShulkerRenderer::render` / `setupRotations` / `VillagerZombieRenderer::render` / `setupRotations` | `0x01239b5d` / `0x01239c85` / `0x0123e55d` / `0x0123e669` |
| Renderers (Capas) | `StrayRenderer::renderLayers` / `MushroomCowRenderer::additionalRendering` / `SnowGolemRenderer::additionalRendering` / `IronGolemRenderer::additionalRendering` / `EnderManRenderer::additionalRendering` | `0x0123be4d` / `0x01232f81` / `0x0123ad81` / `0x012286a1` / `0x01214a55` |
| Modelos Hardcoded C++ | `EnderDragonModel::ctor` / `EndermiteModel::ctor` (`BODY_SIZES` `0x01cbca68`) / `ShulkerModel::ctor` / `TripodCameraModel::ctor` | `0x0112dd19` / `0x0112fc0d` / `0x0113e3f5` / `0x01140bc1` |
| Partículas | `ParticleEngine::_create(ParticleType)` / `Entity::spawnDeathParticles` | `0x01161d0d` / `0x00b28fa1` |
| Físicas Base | `Mob::travel` / `Mob::baseTick` / `Mob::registerAttributes` / `Mob::getJumpPower` / `Mob::getWaterSlowDown` | `0x00b822e9` / `0x00b800f5` / `0x00b7e74d` / `0x00b85c6d` / `0x00b822dd` |
| Físicas Agua/Lava/Aire | `Entity::updateWaterState` / `Entity::lavaHurt` / `Entity::isInLava` / `BreathableComponent::tick` | `0x00b2f9a1` / `0x00b2952d` / `0x00b23a15` / `0x00b06bf9` |
| Físicas Específicas | `PolarBear::getWaterSlowDown` (`0.98`) / `SnowGolem::aiStep` / `Blaze::travel` / `Ghast::travel` / `Guardian::travel` / `Squid::aiStep` / `Chicken::aiStep` / `LavaSlime::jumpFromGround` / `Rabbit::getJumpPower` / `Horse::causeFallDamage` | `0x00af65b9` / `0x00af9429` / `0x00b88ff9` / `0x00b8e9a5` / `0x00b90b91` / `0x00afaa11` / `0x00af2a71` / `0x00b91b2d` / `0x00af6815` / `0x00af3a01` |
