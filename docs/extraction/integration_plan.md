# Plan Maestro de Integración 1:1 — MCPE 1.0.2.1 (`retry`)

> **Fuentes verificadas 1:1 (cero aproximaciones):**
> - `docs/extraction/items.md`
> - `docs/extraction/blocks.md`
> - `docs/extraction/mobs-render-audio-physics.md`
> - `docs/extraction/mobs-ai.md`
> - Verificaciones directas en `reference/1.0.2.1/libminecraftpe.so` (`ParticleEngine::_create` `0x01161d0d`, `Palette` init `0x008032c0` / `Palette::getColor` `0x01234f65`, `SpiderModel::setupAnim` `0x0121d171`) y en `assets/` (`models/mobs.json`, `loot_tables/entities/*.json`, `sounds/sounds.json`, `resource_packs/vanilla/sounds.json`).
>
> **Regla de compilación continua:** Cada fase y sub-paso debe mantener `cmake --build build -j$(nproc)` en verde (exit code `0`) sobre la arquitectura real de la rama `retry` (`handheld/src` + `handheld/src-client/win`).

---

## Hoja de Ruta General (Fases 1–4)

### Fase 1 — Cimientos y Fixes Críticos 1:1 de Paridad *(ALCANCE ACTUAL)*
Repara todas las discrepancias críticas verificadas en el código activo sin requerir aún el motor de grafos de Redstone ni los 21 `BlockEntity` faltantes:
1. **Bloques e Ítems base**: `obsidian` `destroyTime = 35.0f`; descomentado de hooks en `WebBlock`, `CactusBlock`, `Entity::makeStuckInWeb`; hooks físicos en `renderer.cpp` (`SlimeBlock` `onFallOn`/`updateEntityAfterFallOn`/`onStepOn`, `SoulSand`, `Web`, `Cactus`, `Farmland`, `mMaxAutoStep = 0.5625f`); fixes de ítems (`wooden_door`/`iron_door` + stack `64`, `fishing_rod` `maxDamage = 384`, `ChorusFruit` cooldown `20t` + `LevelEvent::SoundEndermanTeleport (1018)`, registro limpio de ítems necesarios en Fase 1: `string`, `gold_nugget`, `ender_pearl`, `potion`, `splash_potion`, `lingering_potion`, `experience_bottle`).
2. **Paridad en los 9 Mobs existentes + Física base**: reparar `Spider` (`SpiderModelData`, `case MobType::Spider`, `spider.tga`, `getFlipDegrees = 180°`, escalada de muros `onLadder`, inmunidad a telaraña, spawn natural); `MobManager::spawnMobAt()` con `maxHealth = getMaxHealthForType(type)`; `Sheep` 16 colores `Palette` 1:1 + `jeb_` (25 ticks); `Creeper` capa `isPowered` (`geometry.creeper.charged` + `creeper_armor.png` UV scroll `0.01f`); `Pig` textura `pig_saddle.png`; drops reales 1:1 de los 9 mobs (incluyendo `Spider`, `PigZombie`, `furnace_smelt` y drops raros por jugador); constantes 1:1 de `Mob::travel` (`-0.08f` b/t², drag vertical `0.98f`, horizontal aire `0.91f` / suelo `block.friction * 0.91f`, agua `0.80f`, lava `0.50f`, `mMaxAutoStep = 0.5625f`, daño lava `4` y ahogamiento `BreathableComponent` `300t` / `2 dmg`).
3. **Partículas, Audio y Proyectiles**: alinear `ParticleType.h` 1:1 contra `ParticleEngine::_create` (`0x01161d0d`) y añadir soporte en `ParticleSystem.h` + `renderer.cpp`; completar `SoundEngine.h` (legacy `SoundId` + fallbacks faltantes en `sounds.json` para `jump.ladder`, `step.anvil`, `jump.anvil`, verificando `.fsb` reales en `assets/sounds/`); reemplazar el hack de `Snowball`/`Egg` como flechas en `ProjectileTntSystem.h` + `renderer.cpp` por proyectiles reales 1:1 (`Snowball`, `ThrownEgg`, `ThrownEnderpearl`, `ThrownPotion`, `ThrownExpBottle`, `Arrow` water drag `0.60f`).

### Fase 2 — Subsistemas de Mundo: `CircuitSystem`, `BlockEntity` (21 faltantes) y `Item` Subclasses / `Potion`
*Diferido explícitamente a Fase 2 para evitar romper el build durante Fase 1:*
- **Redstone (`CircuitSystem`)**: implementar las 14 clases de `world/redstone/circuit/` (`CircuitSystem`, `CircuitSceneGraph`, `BaseCircuitComponent`, `ProducerComponent`, `ConsumerComponent`, `TransporterComponent`, `CapacitorComponent`, `RepeaterCapacitor`, `ComparatorCapacitor`, `RedstoneTorchCapacitor`, `PulseCapacitor`, `PistonConsumer`, `PoweredBlockComponent`, `BaseRailTransporter`) y reactivar los 26 bloques del Grupo A (`blocks.md` §7).
- **`MovingBlock` (ID 250) y 21 `BlockEntity` faltantes**: `MovingBlock`, `PistonBlockEntity`, `MovingBlockEntity`, `BrewingStandBlockEntity`, `CauldronBlockEntity`, `EnchantingTableEntity`, `HopperBlockEntity`, `DispenserBlockEntity`, `DropperBlockEntity`, `BeaconBlockEntity`, `SkullBlockEntity`, `FlowerPotBlockEntity`, `ItemFrameBlockEntity`, `MobSpawnerBlockEntity` + `BaseMobSpawner`, `MusicBlockEntity`, `ComparatorBlockEntity`, `DaylightDetectorBlockEntity`, `EndPortalBlockEntity`, `EndGatewayBlockEntity`, `EnderChest`, más completar `Chest`/`Furnace`/`Sign` y los 12 `BlockEntityRenderer`.
- **Subclases de `Item`, `SeedItemComponent`, `Item::addBlockItems()`, `Item::initClientData()` y `Potion` (37 pociones)**: migrar stubs de `CraftingRecipes.cpp` a subclases reales (`WeaponItem`, `DiggerItem`, `ArmorItem`, `BowItem`, `BucketItem`, `PotionItem`, `SplashPotionItem`, `LingeringPotionItem`, `DoorItem`, `FishingRodItem`, `BlockPlanterItem`, etc.) y poblar `Item::initCreativeItems()`.

### Fase 3 — Motor Data-Driven de Entidades, IA (`GoalSelector`) y Mobs Faltantes (Pasivos, Neutrales, Hostiles Overworld/Nether)
- Arquitectura `PathfinderMob` / `Animal` / `Monster` / `WaterAnimal` / `TamableAnimal`, `GoalSelector` (`mGoalSelector`/`mTargetSelector`), `PathNavigation` (`WallClimberPathNavigation`, `WaterBoundPathNavigation`), parser de `assets/behavior_packs/vanilla/entities/*.json` y `loot_tables/entities/*.json`, y `Spawner` 1:1 (anillo 24–54m, PopCaps por `Dimension`, 14 `checkSpawnRules`).
- Integrar mobs pasivos/neutrales y hostiles estándar: `Wolf`, `Ocelot`, `Rabbit`, `Horse`/`Donkey`/`Mule`/`SkeletonHorse`/`ZombieHorse`, `MushroomCow`, `Squid`, `Bat`, `PolarBear`, `Villager`, `IronGolem`, `SnowGolem`, `Slime`, `CaveSpider`, `Silverfish`, `ZombieVillager`, `Husk`, `Stray`, `WitherSkeleton`, `Witch`, `Ghast`, `LavaSlime`, `Blaze`.
- Capas de `HumanoidMobRenderer` (armaduras `armor1`/`armor2`, ítems en mano, bebés humanoides), `ElytraModel` y `renderLeash`.

### Fase 4 — End, Océano, Jefes, Vehículos y Paridad Final
- Mobs avanzados y jefes: `EnderMan`, `Endermite`, `Shulker`, `Guardian`, `ElderGuardian`, `WitherBoss`, `EnderDragon` (más `EndDragonFight`, `EnderCrystal`, `AreaEffectCloud`, `ShulkerBullet`, `DragonFireball`, `WitherSkull`, `EyeOfEnder`).
- Vehículos y entidades restantes: `Boat`, `Minecart` (Chest/TNT/Hopper), `FishingHook`, `Painting`, `LeashFenceKnotEntity`, `MapItem` / `EmptyMapItem`.
- Efectos visuales y audio avanzados: rayos láser de `Guardian`, fantasma `ElderGuardian`, haces/disolución de muerte de `EnderDragon`, `BlockEntityRenderer` restantes, sonidos de `NoteBlock` y `Portal` loops.

---

## Especificación Exacta Paso a Paso — FASE 1

Todos los archivos, líneas exactas, constantes y firmas están verificados contra el código actual de `retry` y `libminecraftpe.so`.

---

### Paso 1.1 — Bloques: `obsidian` y Hooks de Física (`Block.cpp`, `*Block.cpp`, `Entity`, `renderer.cpp`)

#### 1.1.1 `handheld/src/common/world/level/block/Block.cpp`
- **Línea 428**: Cambiar `setDestroyTime(10.0f)` a **`setDestroyTime(35.0f)`** (`0x420c0000` en `Block::initBlocks()` `0x00c6828a`):
  ```cpp
  mObsidian = &registerBlock<ObsidianBlock>("obsidian", 49, false).setDestroyTime(35.0f).setExplodeable(2000).setCategory(CreativeItemCategory::BuildingBlocks);
  ```

#### 1.1.2 `handheld/src/common/world/entity/Entity.h` y `Entity.cpp`
- **`Entity.h:621`**: Descomentar `virtual void makeStuckInWeb();`.
- **`Entity.cpp:1128-1131`**: Descomentar:
  ```cpp
  void Entity::makeStuckInWeb() {
      mIsStuckInWeb = true;
      mFallDistance = 0;
  }
  ```

#### 1.1.3 `handheld/src/common/world/level/block/WebBlock.cpp` y `CactusBlock.cpp`
- **`WebBlock.cpp:22-32`**: Descomentar `WebBlock::entityInside` (1:1 `0x00cdde89`: si es `Player` con `mAbilities.mFlying && mAbilities.mMayFly` —o `mInstabuild && mFlying` como en el código base— no frena; en otro caso llama `entity.makeStuckInWeb()`):
  ```cpp
  void WebBlock::entityInside(BlockSource& region, const BlockPos& pos, Entity& entity) const {
      if (entity.getEntityTypeId() == EntityType::Player) {
          Player& player = static_cast<Player&>(entity);
          if (player.mAbilities.mFlying && player.mAbilities.mMayFly) {
              return;
          }
      }
      entity.makeStuckInWeb();
  }
  ```
- **`CactusBlock.cpp:96-98`**: Descomentar `CactusBlock::entityInside` (1:1 `0x00c90325`):
  ```cpp
  void CactusBlock::entityInside(BlockSource& region, const BlockPos& pos, Entity& entity) const {
      entity.mInsideBlockId = region.getBlockID(pos);
  }
  ```
- **`SlimeBlock.cpp`**: `onFallOn` (`L21-29`), `onStepOn` (`L31-39`) y `updateEntityAfterFallOn` (`L41-50`) ya tienen la lógica 1:1 exacta (`mFriction = 0.8f`, `fallDistance = 0`, `scale = 0.4f + abs(vy) * 0.2f`, `vy *= -1`). Solo corregir un detalle sutil en `SlimeBlock.cpp:22-28`: si `entity->isSneaking()` NO debe poner `fallDistance = 0.0f` (`0x00cd33c1`: solo anula `fallDistance` cuando `!entity->isSneaking()`):
  ```cpp
  void SlimeBlock::onFallOn(BlockSource& region, const BlockPos& pos, Entity* entity, float fallDistance) const {
      if (entity && !entity->isSneaking()) {
          entity->mFallDistance = 0.0f;
          fallDistance = 0.0f;
      }
      Block::onFallOn(region, pos, entity, fallDistance);
  }
  ```

#### 1.1.4 `handheld/src-client/win/renderer.cpp` — Invocar Hooks Físicos 1:1 en el Jugador
En `Camera` (`renderer.cpp`):
1. **`renderer.cpp:374`**: Cambiar `float mMaxAutoStep = 0.5f;` a **`float mMaxAutoStep = 0.5625f;`** (`9/16`, 1:1 `Mob::Mob` `0x00b7e0b9`).
2. **`renderer.cpp:775-797` (`checkTileCollisions()`)**:
   - Invocar `entityInside` real para `Web`, `SoulSand`, `Cactus` (sincronizando `mPlayer` si existe, y manteniendo `mIsStuckInWeb` / `mFallDistance = 0` / `mPosDelta` / `mInsideBlockId` en `Camera`):
     - Si `bid == Block::mWeb->mID`: omitir si `mIsFlying && gGuiContext.isCreative` (1:1 `WebBlock::entityInside` `0x00cdde89`); si no, `mIsStuckInWeb = true; mFallDistance = 0.0f;` (y si `mPlayer`, llamar `Block::mWeb->entityInside(reg, BlockPos(x, y, z), *mPlayer)`).
     - Si `bid == Block::mSoulSand->mID` (en `minY..maxY` de `mBB`, dado que `SoulSandBlock::getAABB` tiene altura `0.875f`, el pie del jugador penetra el bloque `y`): aplicar `mPosDelta.x *= 0.4f; mPosDelta.z *= 0.4f;` (Nota: para evitar duplicar con `renderer.cpp:1476-1482`, mover/unificar el `0.4f` de SoulSand en `checkTileCollisions()` o mantenerlo una sola vez por tick — **no aplicar dos veces `0.4f * 0.4f = 0.16f`**!).
     - Si `bid == Block::mCactus->mID` y `mPlayer`: llamar `Block::mCactus->entityInside(reg, BlockPos(x, y, z), *mPlayer)`.
3. **`renderer.cpp:800-849` (`checkFallDamage(float fdChange, bool onGroundNow)`)**:
   - Al aterrizar (`onGroundNow && mFallDistance > 0.0f`):
     - Obtener `BlockPos landingPos(x, y, z)` y `const Block* landingBlk = (tileID > 0) ? Block::mBlocks[tileID] : nullptr;`.
     - **SlimeBlock (`onFallOn`)**: Si `Block::mSlimeBlock && tileID == Block::mSlimeBlock->mID && !isSneaking()`:
       - Poner `mFallDistance = 0.0f;` ANTES de calcular `v3 = ceil(mFallDistance - 3.0f)` → cero daño de caída al caer sobre Slime sin agacharse (`0x00cd33c1`). Si hace sneak, sufre daño normal.
       - Si `mPlayer`, invocar `landingBlk->onFallOn(reg, landingPos, mPlayer.get(), mFallDistance);`.
     - **Farmland (`FarmBlock::onFallOn`)**: Ya está en `L818-823` (`nextFloat() < mFallDistance - 0.5f` → convierte a `Block::mDirt`); preservar tal cual (1:1 `0x00cbab01`).
4. **`renderer.cpp:1649-1660` (después de `checkFallDamage(v36, mOnGround)` en `move()`)**:
   - **SlimeBlock (`updateEntityAfterFallOn` `0x00cd3469`)**: En `L1654-1656`, antes de poner `mPosDelta.y = 0.0f` cuando `movY != v36`:
     - Si `mOnGround && !isSneaking()` y el bloque bajo los pies (`BlockPos(Math::floor(mCurrPos.x), Math::floor(mCurrPos.y - 0.2f - mHeightOffset), Math::floor(mCurrPos.z))`) es `Block::mSlimeBlock` y `mPosDelta.y < 0.0f`:
       - Rebotar: `mPosDelta.y = -mPosDelta.y;` (si `mPlayer`, también sincronizar `mPlayer->mPosDelta.y = mPosDelta.y;`), y emitir sonido `SoundEngine::playInteractiveSound("fall", "player", "slime", mCurrPos.x, mCurrPos.y - mHeightOffset, mCurrPos.z);` (si `std::abs(mPosDelta.y) > 0.08f`).
     - En caso contrario (`isSneaking()` o no es slime): `mPosDelta.y = 0.0f;`.
   - **SlimeBlock (`onStepOn` `0x00cd33f5`)**: Cuando `mOnGround && !mIsFlying` y el bloque bajo los pies (`v90` / `landingPos`) es `Block::mSlimeBlock`:
     - Si `std::abs(mPosDelta.y) < 0.1f && !isSneaking()`:
       ```cpp
       float slimeScale = 0.4f + std::abs(mPosDelta.y) * 0.2f;
       mPosDelta.x *= slimeScale;
       mPosDelta.z *= slimeScale;
       ```

---

### Paso 1.2 — Ítems: Fixes 1:1, Cooldowns (`Player`/`ItemInstance`/`ChorusFruit`) y Registro Base de Fase 1

#### 1.2.1 `handheld/src/common/world/entity/player/Player.h` y `Player.cpp`, `ItemInstance.cpp`
Activar el sistema nativo de cooldowns ya presente (comentado) en el código base:
- **`Player.h:501-503, 532, 679`**: Descomentar:
  ```cpp
  virtual void startCooldown(Item* item);
  virtual int getItemCooldownLeft(CooldownType type) const;
  virtual bool isItemInCooldown(CooldownType type) const;
  void _tickCooldowns();
  std::vector<int> mCooldowns;
  ```
- **`Player.cpp:93-101`** (constructor activo): Inicializar `, mCooldowns(enum_cast(CooldownType::Count), 0)`.
- **`Player.cpp:551-563` (`Player::normalTick()`)**: Llamar `_tickCooldowns();` en cada tick.
- **`Player.cpp:676-682` y `2862-2877`**: Descomentar `Player::_tickCooldowns()`, `Player::startCooldown(Item*)`, `Player::getItemCooldownLeft(CooldownType)`, `Player::isItemInCooldown(CooldownType)` (asegurar chequeo `if (!item) return;` y bounds check en `mCooldowns`).
- **`ItemInstance.cpp:275-279` (`ItemInstance::startCoolDown(Player*)`)**: Descomentar:
  ```cpp
  void ItemInstance::startCoolDown(Player* player) {
      if (mItem != nullptr && player != nullptr) {
          player->startCooldown(mItem);
      }
  }
  ```

#### 1.2.2 `handheld/src/common/world/item/ChorusFruit.h` y `ChorusFruit.cpp`
Completar paridad 1:1 (`0x00bd5381`, `0x00bd5385`, `0x00bd51f9`):
- **`ChorusFruit.h`**: Añadir overrides:
  ```cpp
  CooldownType getCooldownType() const override;
  int getCooldownTime() const override;
  ```
- **`ChorusFruit.cpp`**:
  - Incluir `"world/level/block/LevelEvent.h"`.
  - Implementar:
    ```cpp
    CooldownType ChorusFruit::getCooldownType() const { return CooldownType::ChorusFruit; }
    int ChorusFruit::getCooldownTime() const { return 20; }
    ```
  - En `ChorusFruit::use(ItemInstance& instance, Player& player)`: si `player.isItemInCooldown(getCooldownType())` retornar `instance;` sin iniciar `startUsingItem`.
  - En `ChorusFruit::useTimeDepleted(...)`:
    - Llamar `inoutInstance->startCoolDown(player);` (inicia cooldown de 20 ticks = 1.0s).
    - Al encontrar destino válido y llamar `player->teleportTo(...)`: emitir **`level->broadcastLevelEvent(LevelEvent::SoundEndermanTeleport, orig, 0);`** y **`level->broadcastLevelEvent(LevelEvent::SoundEndermanTeleport, destPos, 0);`** (`LevelEvent 1018` = `0x3fa`). *(Nota: `renderer.cpp:568-575` ya reproduce `"mob.endermen.portal"` en origen y destino al detectar el cambio de `mPlayer->mPos`, manteniendo audio activo en cliente además del evento 1018 en `Level`).*

#### 1.2.3 `handheld/src/common/world/crafting/CraftingRecipes.cpp` — Fixes 1:1 y Registro Limpio de Ítems Fase 1
En `ensureCraftingItemsRegistered()` (`L223-360`) y la tabla de nombres/sprites (`L837-935`):
1. **Fix `DoorItem` (`L237` y `L241`)**:
   - Cambiar `ensureItem(Item::mDoor_wood, "door_wood", 68, 1);` → **`ensureItem(Item::mDoor_wood, "wooden_door", 68, 64);`** (`0x00c10d12`, `0x00c01241`).
   - Cambiar `ensureItem(Item::mDoor_iron, "door_iron", 74, 1);` → **`ensureItem(Item::mDoor_iron, "iron_door", 74, 64);`** (`0x00c10d8e`, `0x00c01241`).
   - Verificar que `mDoor_spruce..mDoor_darkoak` (`L278-282`) ya tienen `maxStack = 64` (default).
2. **Fix `FishingRodItem` (`L265`)**:
   - Cambiar `ensureItem(Item::mFishingRod, "fishing_rod", 90, 1, true, true);` → **`ensureItem(Item::mFishingRod, "fishing_rod", 90, 1, true, true)->setMaxDamage(384);`** (`0x00c0a99a`: `0x180 = 384`, NO `64`).
3. **Registrar ítems faltantes requeridos por Fase 1 (drops de Spider/PigZombie y proyectiles lanzables)** con IDs, `maxStackSize`, flags y sprites 1:1 (`items.md` §3):
   - `ensureItem(Item::mString, "string", 31, 64);` (ID 287) — sprite `"textures/items/string.png"`, nombre `"String"`. *(Esto además activa automáticamente las recetas de `Bow` en `L546` y `Wool` en `L643` que ya comprobaban `if (Item::mString)`!)*
   - `ensureItem(Item::mEnderpearl, "ender_pearl", 112, 16);` (ID 368) — sprite `"textures/items/ender_pearl.png"`, nombre `"Ender Pearl"`.
   - `ensureItem(Item::mGold_nugget, "gold_nugget", 115, 64);` (ID 371) — sprite `"textures/items/gold_nugget.png"`, nombre `"Gold Nugget"`.
   - `ensureItem(Item::mPotion, "potion", 117, 1)->setStackedByData(true);` (ID 373) — sprite `"textures/items/potion_bottle_drinkable.png"`, nombre `"Potion"`.
   - `ensureItem(Item::mExperiencePotionItem, "experience_bottle", 128, 64)->setIsGlint(true);` (ID 384) — sprite `"textures/items/experience_bottle.png"`, nombre `"Bottle o' Enchanting"`.
   - `ensureItem(Item::mSplash_potion, "splash_potion", 182, 1)->setStackedByData(true);` (ID 438) — sprite `"textures/items/potion_bottle_splash.png"`, nombre `"Splash Potion"`.
   - `ensureItem(Item::mLingering_potion, "lingering_potion", 185, 1)->setStackedByData(true);` (ID 441) — sprite `"textures/items/potion_bottle_lingering.png"`, nombre `"Lingering Potion"`.
   - `if (Item::mRabbitStew) const_cast<Item*>(Item::mRabbitStew)->setMaxStackSize(1);` (junto a `L359-360`, 1:1 `items.md` §3).
   - Nota: verificar en `CraftingRecipes.cpp` si `regItem` se usa en `GuiComponent::getItemSpritePathAndTint()` para que todos los sprites anteriores se muestren en hotbar/inventario.

---

### Paso 1.3 — Mobs: Paridad 1:1 en los 9 Mobs Existentes y Física Base (`MobSystem.h`, `MobSystem.cpp`)

#### 1.3.1 `handheld/src/common/client/game/MobSystem.h`
1. En `struct WorldMobEntity` (alrededor de `L82-88`): añadir campos de estado 1:1:
   ```cpp
   bool isPowered = false;       // Creeper charged (EntityFlags::POWERED = 9)
   bool isSaddled = false;       // Pig saddled (EntityFlags::SADDLED = 8)
   bool isClimbing = false;      // Spider wall climbing (EntityFlags::WALLCLIMBING = 18)
   bool inLava = false;          // Entity::isInLava()
   int airSupply = 300;          // BreathableComponent totalSupply = 15s (300 ticks)
   float airTickAccum = 0.0f;    // 20Hz accumulator for BreathableComponent::tick
   std::string nameTag;          // e.g. "jeb_" for rainbow Sheep
   ```
2. En `MobManager::spawnMobAt`: añadir parámetro opcional `bool isBaby = false`:
   ```cpp
   bool spawnMobAt(MobType type, float x, float y, float z, bool isBaby = false);
   ```

#### 1.3.2 `handheld/src/common/client/game/MobSystem.cpp` — Modelos, Renderizado y Variantes 1:1
1. **Reparar `Spider` (`SpiderModelData`, `getMobTexturePath`, `getFlipDegrees`, `MobManager::render`)**:
   - **`getMobTexturePath` (`L573`)**: Cambiar `"textures/entity/spider/spider.png"` → **`"textures/entity/spider/spider.tga"`** (verificado en `assets/resource_packs/vanilla/textures/entity/spider/spider.tga`).
   - **Añadir `struct SpiderModelData`** (justo tras `CreeperModelData` en `L471`), basado 1:1 en `geometry.spider` (`assets/resource_packs/vanilla/models/mobs.json`, textura `64×32`, conversión `yModel = 24 - yJson` como el resto de modelos en `MobSystem.cpp`):
     - `head` uv `(32, 4)`: `addBox(-4.0f, -4.0f, -8.0f, 8, 8, 8).setPos(0.0f, 15.0f, -3.0f)` (en JSON: piv `[0,9,-3]`, orig `[-4,5,-11]`, sz `[8,8,8]`)
     - `body0` uv `(0, 0)`: `addBox(-3.0f, -3.0f, -3.0f, 6, 6, 6).setPos(0.0f, 15.0f, 0.0f)`
     - `body1` uv `(0, 12)`: `addBox(-5.0f, -4.0f, -6.0f, 10, 8, 12).setPos(0.0f, 15.0f, 9.0f)`
     - `leg0`..`leg7` uv `(18, 0)` (4 pares de patas `16×2×2`):
       - `leg0`: `addBox(-15.0f, -1.0f, -1.0f, 16, 2, 2).setPos(-4.0f, 15.0f, 2.0f)`
       - `leg1`: `addBox(-1.0f, -1.0f, -1.0f, 16, 2, 2).setPos(4.0f, 15.0f, 2.0f)`
       - `leg2`: `addBox(-15.0f, -1.0f, -1.0f, 16, 2, 2).setPos(-4.0f, 15.0f, 1.0f)`
       - `leg3`: `addBox(-1.0f, -1.0f, -1.0f, 16, 2, 2).setPos(4.0f, 15.0f, 1.0f)`
       - `leg4`: `addBox(-15.0f, -1.0f, -1.0f, 16, 2, 2).setPos(-4.0f, 15.0f, 0.0f)`
       - `leg5`: `addBox(-1.0f, -1.0f, -1.0f, 16, 2, 2).setPos(4.0f, 15.0f, 0.0f)`
       - `leg6`: `addBox(-15.0f, -1.0f, -1.0f, 16, 2, 2).setPos(-4.0f, 15.0f, -1.0f)`
       - `leg7`: `addBox(-1.0f, -1.0f, -1.0f, 16, 2, 2).setPos(4.0f, 15.0f, -1.0f)`
   - **Animación 1:1 `SpiderModel::setupAnim` (`0x0121d171`)** en `case MobType::Spider:` dentro de `MobManager::render()` (`L2582`):
     ```cpp
     spiderModel.head.yRot = netHeadYawRad;
     spiderModel.head.xRot = headPitchRad;

     constexpr float sr = kPi * 0.25f;      // PI/4 = 0.785398f
     constexpr float srMid = kPi * 0.185f;  // 0.185*PI = 0.581195f (0x3e3d70a4 en 0x121d474)
     constexpr float yrOuter = kPi * 0.25f; // PI/4
     constexpr float yrInner = kPi * 0.125f;// PI/8

     float c0 = -std::cos(walkPos * 1.3324f) * 0.4f * walkSpd;                 // 0x3faa8c15 = 2*0.6662
     float c1 = -std::cos(walkPos * 1.3324f + kPi) * 0.4f * walkSpd;
     float c2 = -std::cos(walkPos * 1.3324f + kPi * 0.5f) * 0.4f * walkSpd;
     float c3 = -std::cos(walkPos * 1.3324f + kPi * 1.5f) * 0.4f * walkSpd;
     float s0 = std::abs(std::sin(walkPos * 0.6662f) * 0.4f) * walkSpd;
     float s1 = std::abs(std::sin(walkPos * 0.6662f + kPi) * 0.4f) * walkSpd;
     float s2 = std::abs(std::sin(walkPos * 0.6662f + kPi * 0.5f) * 0.4f) * walkSpd;
     float s3 = std::abs(std::sin(walkPos * 0.6662f + kPi * 1.5f) * 0.4f) * walkSpd;

     spiderModel.leg0.zRot = -sr + s0;    spiderModel.leg1.zRot =  sr - s0;
     spiderModel.leg2.zRot = -srMid + s1; spiderModel.leg3.zRot =  srMid - s1;
     spiderModel.leg4.zRot = -srMid + s2; spiderModel.leg5.zRot =  srMid - s2;
     spiderModel.leg6.zRot = -sr + s3;    spiderModel.leg7.zRot =  sr - s3;

     spiderModel.leg0.yRot =  yrOuter + c0; spiderModel.leg1.yRot = -yrOuter - c0;
     spiderModel.leg2.yRot =  yrInner + c1; spiderModel.leg3.yRot = -yrInner - c1;
     spiderModel.leg4.yRot = -yrInner + c2; spiderModel.leg5.yRot =  yrInner - c2;
     spiderModel.leg6.yRot = -yrOuter + c3; spiderModel.leg7.yRot =  yrOuter - c3;
     ```
     Renderizar `head`, `body0`, `body1` y `leg0..leg7`. Declarar `static SpiderModelData spiderModel;` en `L2257`.
     *(Nota importante sobre `spider.tga`: en MCPE `spider.tga` usa canal alfa = `0` para partes normales opacas y `>0` para ojos emisivos, igual que `sheep.tga` — desactivar `GL_ALPHA_TEST` durante el pase texturizado de `Spider` si `spider.tga` tiene píxeles con alfa bajo en el cuerpo, exactamente como hace `Sheep` en `L2431-2433`!)*
   - **Ángulo de muerte 1:1 (`SpiderRenderer::getFlipDegrees` `0x0123b565`)** en `L2325-2330`:
     ```cpp
     float flipDeg = (m.type == MobType::Spider) ? 180.0f : 90.0f;
     glRotatef(v8 * flipDeg, 0.0f, 0.0f, 1.0f);
     ```
2. **Reparar `Sheep` — 16 colores `Palette::getColor()` 1:1 (`0x008032c0`) + `jeb_` (25 ticks, `0x0123761d`)**:
   - Reemplazar `getSheepFleeceRGB` (`L473-482`) con la tabla exacta extraída de `libminecraftpe.so`:
     ```cpp
     static constexpr float kPaletteRGB[16][3] = {
         { 1.00f, 1.00f, 1.00f }, // 0  White
         { 0.85f, 0.50f, 0.20f }, // 1  Orange
         { 0.70f, 0.30f, 0.85f }, // 2  Magenta
         { 0.40f, 0.60f, 0.85f }, // 3  Light Blue
         { 0.90f, 0.90f, 0.20f }, // 4  Yellow
         { 0.50f, 0.80f, 0.10f }, // 5  Lime (Light Green)
         { 0.95f, 0.50f, 0.65f }, // 6  Pink
         { 0.30f, 0.30f, 0.30f }, // 7  Gray
         { 0.60f, 0.60f, 0.60f }, // 8  Light Gray (Silver)
         { 0.30f, 0.50f, 0.60f }, // 9  Cyan
         { 0.50f, 0.25f, 0.70f }, // 10 Purple
         { 0.20f, 0.30f, 0.70f }, // 11 Blue
         { 0.40f, 0.30f, 0.20f }, // 12 Brown
         { 0.40f, 0.50f, 0.20f }, // 13 Green
         { 0.60f, 0.20f, 0.20f }, // 14 Red
         { 0.10f, 0.10f, 0.10f }  // 15 Black
     };
     ```
   - En `case MobType::Sheep:` (`L2436-2437`): si `!flatOverlay && m.nameTag == "jeb_"`:
     ```cpp
     float ticks = m.age * 20.0f;
     int n = static_cast<int>(ticks) / 25 + m.id;
     int c0 = ((n % 16) + 16) % 16;
     int c1 = (c0 + 1) % 16;
     float frac = std::fmod(ticks, 25.0f) * 0.04f; // 1/25 = 0.04f
     fr = kPaletteRGB[c0][0] * (1.0f - frac) + kPaletteRGB[c1][0] * frac;
     fg = kPaletteRGB[c0][1] * (1.0f - frac) + kPaletteRGB[c1][1] * frac;
     fb = kPaletteRGB[c0][2] * (1.0f - frac) + kPaletteRGB[c1][2] * frac;
     ```
3. **Reparar `Creeper` — Capa `isPowered` (`geometry.creeper.charged` + `creeper_armor.png`, `0x0121217d`)**:
   - Añadir `CreeperModelData(float inflate = 0.0f)` pasando `inflate` a cada `addBox(...)` y crear `static CreeperModelData creeperChargedModel(2.0f);` (1:1 `geometry.creeper.charged` en `mobs.json`: `inflate: 2.0`).
   - Tras el Pass 1 del `Creeper` (si `m.type == MobType::Creeper && m.isPowered`), si `GuiComponent::bindTexture("textures/entity/creeper/creeper_armor.png")`:
     - Sincronizar rotaciones (`head.yRot/xRot`, `leg0..3.xRot`) en `creeperChargedModel`.
     - Configurar `GL_TEXTURE` matrix con traslación UV `(uvOff, uvOff)` donde `uvOff = (m.age * 20.0f) * 0.01f`, habilitar `GL_BLEND` aditivo (`GL_ONE, GL_ONE`), `glDepthMask(GL_FALSE)`, `glDisable(GL_ALPHA_TEST)`, renderizar `creeperChargedModel` con `(0.5f, 0.5f, 0.5f, 1.0f)`, y restaurar `GL_TEXTURE` a identidad (`glLoadIdentity()`, volver a `GL_MODELVIEW`), `glDepthMask(GL_TRUE)`, `glDisable(GL_BLEND)`, `glEnable(GL_ALPHA_TEST)`, e invalidar `lastBoundMobType = -1`.
   - En la explosión del Creeper (`L1863`): usar `const float R = m.isPowered ? 6.0f : 3.0f;` (`creeper.json`: powered `power = 6`).
4. **Reparar `Pig` — Textura `pig_saddle.png` (`0x012358d1`)**:
   - En `MobManager::render()` (`L2304-2309`): en vez de cachear solo por `mTypeInt`, elegir textura `const char* texPath = (m.type == MobType::Pig && m.isSaddled) ? "textures/entity/pig/pig_saddle.png" : getMobTexturePath(m.type);` y cachear por `texPath` (`const char* lastBoundTex = nullptr;`).

#### 1.3.3 `MobManager::spawnMobAt()`, `trySpawnMobs()`, Drops 1:1 y Física `Mob::travel`
1. **`MobManager::spawnMobAt` (`L2685-2699`)**:
   - Asignar **`m.maxHealth = getMaxHealthForType(type); m.health = m.maxHealth;`** (estaba dejando `maxHealth = 10` por defecto!).
   - Inicializar `m.lastStuckPos = m.pos; m.isBaby = isBaby; if (isBaby) m.babyTimer = 1200.0f; if (type == MobType::Sheep) m.woolColor = pickRandomSheepColor(eggRng);`.
2. **`MobManager::trySpawnMobs` (`L1480-1481`)**:
   - Añadir `MobType::Spider` a `hostiles[]`:
     ```cpp
     static const MobType hostiles[] = { MobType::Zombie, MobType::Creeper, MobType::Skeleton, MobType::Spider };
     MobType chosen = hostiles[rng.nextInt(4)];
     ```
3. **`MobManager::spawnDropsForMob` (`L1123-1164`)** — Revisión 1:1 de los 9 mobs contra `assets/behavior_packs/vanilla/loot_tables/entities/*.json`:
   - `bool onFire = (mob.isBurning || mob.onFireTicks > 0);`
   - `bool killedByPlayer = (mob.lastHurtByPlayerTimer > 0.0f);`
   - **`Pig`**: `onFire ? Item::mPorkChop_cooked : Item::mPorkChop_raw`, `1 + rng.nextInt(3)` (`1..3`); si `mob.isSaddled`: `drop(Item::mSaddle, 1)`.
   - **`Cow`**: `Item::mLeather`, `rng.nextInt(3)` (`0..2`); `onFire ? Item::mBeef_cooked : Item::mBeef_raw`, `1 + rng.nextInt(3)` (`1..3`).
   - **`Sheep`**: si `!mob.isSheared && Block::mWool`: `ItemInstance(Block::mWool, 1, mob.woolColor)`; `onFire ? Item::mMutton_cooked : Item::mMutton_raw`, `1 + rng.nextInt(2)` (`1..2`).
   - **`Chicken`**: `Item::mFeather`, `rng.nextInt(3)` (`0..2`); `onFire ? Item::mChicken_cooked : Item::mChicken_raw`, `1`.
   - **`Zombie`**: `Item::mRotten_flesh`, `rng.nextInt(3)` (`0..2`); si `killedByPlayer && rng.nextFloat() < 0.025f`: elegir equiprobable (`rng.nextInt(3)`) entre `Item::mIronIngot`, `Item::mCarrot`, `Item::mPotato` (`1`).
   - **`Creeper`**: `Item::mSulphur`, `rng.nextInt(3)` (`0..2`).
   - **`Skeleton`**: `Item::mBone`, `rng.nextInt(3)` (`0..2`); `Item::mArrow`, `rng.nextInt(3)` (`0..2`).
   - **`Spider`** *(nuevo)*: `Item::mString`, `rng.nextInt(3)` (`0..2`); si `killedByPlayer`: `Item::mSpider_eye`, `rng.nextInt(2)` (`0..1`).
   - **`PigZombie`** *(nuevo)*: `Item::mRotten_flesh`, `rng.nextInt(2)` (`0..1`); `Item::mGold_nugget`, `rng.nextInt(2)` (`0..1`); si `killedByPlayer && rng.nextFloat() < 0.025f`: `Item::mGoldIngot`, `1`.
4. **Constantes 1:1 de `Mob::travel`, `Spider::onLadder`/`makeStuckInWeb`, lava y ahogamiento (`MobSystem.cpp:787-1025`, `1640-1709`)**:
   - **Detección de lava (`Entity::isInLava` `0x00b23a15`)**: en `moveMobWithPhysics`, probar `MaterialType::Lava` en `bbOrg.grow(-0.1f, -0.4f, -0.1f)` → guardar en `mob.inLava`.
   - **Detección de telaraña (`WebBlock::entityInside` + `Spider::makeStuckInWeb` `0x00b96823`)**: comprobar si `bbOrg` intersecta `Block::mWeb`; si `inWeb && mob.type != MobType::Spider`, aplicar `mob.vel.x *= 0.25f; mob.vel.y *= 0.05f; mob.vel.z *= 0.25f; mob.fallDistance = 0.0f;`. `MobType::Spider` es completamente inmune.
   - **Gravedad y drag vertical (`Mob::travel` `0x00b822e9`)**:
     - `float tickScale = dt * 20.0f;`
     - En agua (`mob.inWater`): gravedad `-0.02f` b/tick² (`mob.vel.y -= 0.02f * 20.0f * tickScale;` si `!submerged`, o flotación si `submerged`), drag vertical **`0.80f`** (`std::pow(0.80f, tickScale)`), drag horizontal **`0.80f`** (`Mob::getWaterSlowDown() = 0.8f`).
     - En lava (`mob.inLava`): gravedad `-0.02f` b/tick² (`mob.vel.y -= 0.02f * 20.0f * tickScale;`), drag X/Y/Z **`0.50f`** (`std::pow(0.50f, tickScale)`).
     - En aire/tierra: gravedad **`-0.08f` b/tick²** (`mob.vel.y -= 0.08f * 20.0f * tickScale;`, equivalente a `32.0f * dt`), luego drag vertical aire **`0.98f`** (`mob.vel.y *= std::pow(0.98f, tickScale);` — terminal `~-78.4 b/s` = `-3.92 b/tick`). Para `Chicken` cayendo (`!mob.onGround && mob.vel.y < 0.0f`): `mob.vel.y *= std::pow(0.60f, tickScale);`.
   - **Drag horizontal 1:1 en suelo (`block->getFriction() * 0.91f`)**:
     ```cpp
     float dragBase = 0.91f;
     if (mob.inWater) {
         dragBase = 0.80f;
     } else if (mob.inLava) {
         dragBase = 0.50f;
     } else if (mob.onGround) {
         BlockID underId = region.getBlockID(Math::floor(mob.pos.x), Math::floor(mob.pos.y - 0.5f), Math::floor(mob.pos.z));
         const Block* underBlk = (underId > 0) ? Block::mBlocks[underId] : nullptr;
         dragBase = underBlk ? (underBlk->getFriction() * 0.91f) : 0.546f; // 0.6f * 0.91f = 0.546f
     }
     ```
   - **Auto-step (`Mob::mMaxAutoStep` `0x00b7e0b9`)**: en `L867`, cambiar `0.55f` → **`0.5625f`** (`9/16`).
   - **Spider escalada de muros (`Spider::onLadder` `0x00b96817`)**: tras colisión horizontal (`hitHoriz`), para `mob.type == MobType::Spider && !mob.isDying`:
     - `mob.isClimbing = hitHoriz;`
     - Si `mob.isClimbing`: `mob.fallDistance = 0.0f; mob.vel.y = 4.0f;` (`0.2f` b/tick = `4.0f` b/s), y limitar `mob.vel.x`/`mob.vel.z` a `[-3.0f, 3.0f]` (`±0.15` b/tick).
   - **Ahogamiento 1:1 (`BreathableComponent::tick` `0x00b06bf9`)** en `MobManager::update` (`L1674-1698`):
     - `m.airTickAccum += dt;` mientras `m.airTickAccum >= 0.05f`: decrementar `0.05f`.
     - Si `m.headInWater`: `--m.airSupply;`; si `m.airSupply <= -20`: `m.airSupply = 0; m.health -= 2; m.hurtTimer = 0.50f; tookHazardDamage = true;`.
     - Si `!m.headInWater`: `m.airSupply = 300;`.
   - **Daño lava (`Entity::lavaHurt` `0x00b2952d`)**: Ya aplica `4` de daño cada `0.5s` excepto a `PigZombie` (`fire_immune: true`), y al usar `m.inLava` (de `bb.grow(-0.1f, -0.4f, -0.1f)`) coincide 1:1 con `Entity::isInLava()`.

---

### Paso 1.4 — Partículas: Alineación 1:1 de `ParticleType.h`, `ParticleSystem.h` y `renderer.cpp`

#### 1.4.1 `handheld/src/common/world/entity/ParticleType.h`
Alinear todos los valores 1:1 con el `tbh` switch verificado de `ParticleEngine::_create(ParticleType)` (`0x01161d0d` en `libminecraftpe.so`):
```cpp
enum class ParticleType : int {
	None = 0,
	Bubble = 1,
	Crit = 2,
	BlockForceField = 3,
	Smoke = 4,
	Explode = 5,
	Evaporation = 6,
	Flame = 7,
	Lava = 8,
	LargeSmoke = 9,
	RedDust = 10,
	RisingRedDust = 11,
	ItemBreak = 12,
	IconCrack = 12,
	SnowballPoof = 13,
	LargeExplode = 14,
	HugeExplosion = 15,
	MobFlame = 16,
	Heart = 17,
	Terrain = 18,
	TownAura = 19,
	Portal = 20,
	WaterSplash = 21,
	WaterWake = 22,
	DripWater = 23,
	DripLava = 24,
	FallingDust = 25,
	MobSpell = 26,
	MobSpellAmbient = 27,
	MobSpellInstantaneous = 28,
	Ink = 29,
	Slime = 30,
	RainSplash = 31,
	VillagerAngry = 32,
	VillagerHappy = 33,
	EnchantmentTable = 34,
	TrackingEmitter = 35,
	Note = 36,
	WitchSpell = 37,
	Carrot = 38,
	MobAppearance = 39,
	EndRod = 40,
	DragonBreath = 41
};
```
*(Nota: `IconCrack = 12` se mantiene como alias de `ItemBreak = 12` para preservar compatibilidad con `Entity.cpp:2460` y `renderer.cpp:519`.)*

#### 1.4.2 `handheld/src-client/win/ParticleSystem.h` y `renderer.cpp:485-549`
- En `ParticleSystem.h`: añadir helper `spawnItemBreak(float x, float y, float z, const std::string& itemTexPath, int count = 8, BlockSource* region = nullptr)` (usado por `SnowballPoof` / `ThrownEgg` / `ThrownPotion` / `ThrownExpBottle`), y `spawnPortal(float x, float y, float z, int count = 16)` (para `ChorusFruit` y `ThrownEnderpearl`, partículas moradas `r=0.6..0.9, g=0.1..0.3, b=0.8..1.0` usando sprite smoke/portal en `particles.png`), además de `spawnBubble(float x, float y, float z, float vx, float vy, float vz)` (sprite burbuja `(0, 2/16)` en `particles.png` para proyectiles en agua).
- En `renderer.cpp:485-549` (`Level::setParticleCallback`): soportar también `ParticleType::Smoke`, `ParticleType::Explode`, `ParticleType::Flame`, `ParticleType::Heart`, `ParticleType::SnowballPoof`, `ParticleType::Bubble`, `ParticleType::Portal`, `ParticleType::LargeSmoke`, `ParticleType::RedDust` despachando a `ParticleSystem::spawn*`.

---

### Paso 1.5 — Audio: Verificación de `.fsb` Reales y Paridad en `SoundEngine.h`

Verificado directamente contra `assets/sounds/sounds.json`, `assets/resource_packs/vanilla/sounds.json` y los archivos `.fsb` físicos en `assets/sounds/`:
- **`SoundEngine.h` ya carga dinámicamente `assets/sounds/sounds.json` y `assets/resource_packs/vanilla/sounds.json`**, por lo que `playBlockSound`, `playInteractiveSound`, `playEntitySound` y `playIndividualEvent` ya tienen acceso a los `.fsb` reales existentes (`dig.snow` 4/4, `step.snow` 4/4, `jump.snow` 4/4, `mob.slime.big` 4/4, `step.slime` 5/5, `jump.slime` 5/5, `step.ladder` 5/5, `random.anvil_land`/`use`/`break` 1/1, `tile.piston.out`/`in` 1/1, `random.chestopen`/`closed` 1/1, `fire.fire`/`ignite` 1/1, `liquid.water`/`lava`/`lavapop` 1/1, `bucket.fill_water`/`empty_water`/`fill_lava`/`empty_lava` 3/3, `random.door_close` 1/1, `random.glass` 3/3, `mob.endermen.portal` 2/2, `random.bowhit` 4/4, `random.pop` 1/1, `random.fuse` 1/1, `jump.{stone,wood,grass,gravel,sand,cloth}` 4/4, `mob.spider.{say,death,step}`, `mob.zombiepig.*`, `mob.creeper.*`).
- **3 claves ausentes en `assets/sounds/sounds.json`** (pero referenciadas en `vanilla/sounds.json`): `jump.ladder`, `step.anvil`, `jump.anvil`.
  - **Fix en `SoundEngine.h`**: en `SoundRepository::get()` (`L316-324`), si `events.find(key)` falla o `loadedIndices.empty()`, aplicar fallback verificado 1:1 a claves con `.fsb` existentes:
    - `"jump.ladder"` → `"step.ladder"`
    - `"step.anvil"` → `"step.stone"`
    - `"jump.anvil"` → `"jump.stone"`
- **Completar `enum SoundId` (`L25-56`) y `detail::legacySoundName()` (`L136-169`) en `SoundEngine.h`** con los sonidos faltantes de Fase 1 (todos respaldados por `.fsb` verificados en `assets/sounds/`):
  - Bloques: `SND_STEP_SNOW` (`"step.snow"`), `SND_DIG_SNOW` (`"dig.snow"`), `SND_JUMP_SNOW` (`"jump.snow"`), `SND_STEP_SLIME` (`"step.slime"`), `SND_DIG_SLIME` (`"mob.slime.big"`), `SND_JUMP_SLIME` (`"jump.slime"`), `SND_STEP_LADDER` (`"step.ladder"`), `SND_ANVIL_LAND` (`"random.anvil_land"`), `SND_ANVIL_USE` (`"random.anvil_use"`), `SND_ANVIL_BREAK` (`"random.anvil_break"`), `SND_JUMP_STONE` (`"jump.stone"`), `SND_JUMP_WOOD` (`"jump.wood"`), `SND_JUMP_GRASS` (`"jump.grass"`), `SND_JUMP_GRAVEL` (`"jump.gravel"`), `SND_JUMP_SAND` (`"jump.sand"`), `SND_JUMP_CLOTH` (`"jump.cloth"`), `SND_PISTON_OUT` (`"tile.piston.out"`), `SND_PISTON_IN` (`"tile.piston.in"`), `SND_CHEST_OPEN` (`"random.chestopen"`), `SND_CHEST_CLOSED` (`"random.chestclosed"`), `SND_DOOR_CLOSE` (`"random.door_close"`), `SND_FIRE` (`"fire.fire"`), `SND_IGNITE` (`"fire.ignite"`), `SND_LIQUID_WATER` (`"liquid.water"`), `SND_LIQUID_LAVA` (`"liquid.lava"`), `SND_LIQUID_LAVAPOP` (`"liquid.lavapop"`), `SND_BUCKET_FILL_WATER` (`"bucket.fill_water"`), `SND_BUCKET_EMPTY_WATER` (`"bucket.empty_water"`), `SND_BUCKET_FILL_LAVA` (`"bucket.fill_lava"`), `SND_BUCKET_EMPTY_LAVA` (`"bucket.empty_lava"`).
  - Ítems y Proyectiles: `SND_BOW_HIT` (`"random.bowhit"`), `SND_POP` (`"random.pop"`), `SND_GLASS` (`"random.glass"`), `SND_ENDERMAN_PORTAL` (`"mob.endermen.portal"`), `SND_FUSE` (`"random.fuse"`), `SND_ITEM_BREAK` (`"random.break"`).
  - Mobs: `SND_SPIDER_SAY` (`"mob.spider.say"`), `SND_SPIDER_DEATH` (`"mob.spider.death"`), `SND_SPIDER_STEP` (`"mob.spider.step"`), `SND_PIGZOMBIE_SAY` (`"mob.zombiepig.zpig"`), `SND_PIGZOMBIE_HURT` (`"mob.zombiepig.zpighurt"`), `SND_PIGZOMBIE_DEATH` (`"mob.zombiepig.zpigdeath"`), `SND_PIGZOMBIE_ANGRY` (`"mob.zombiepig.zpigangry"`), `SND_CREEPER_SAY` (`"mob.creeper.say"`), `SND_CREEPER_DEATH` (`"mob.creeper.death"`).

---

### Paso 1.6 — Proyectiles Reales 1:1 (`ProjectileTntSystem.h` + `renderer.cpp`)

Reemplazar el hack de `renderer.cpp:6302-6315` (`Snowball`/`Egg` disparados como `spawnArrow`) y corregir `Arrow` water drag:

#### 1.6.1 `handheld/src-client/win/ProjectileTntSystem.h`
1. Añadir `enum class ThrownType { Snowball, Egg, EnderPearl, SplashPotion, LingeringPotion, ExpBottle };` y `struct ThrownProjectileEntity`:
   ```cpp
   struct ThrownProjectileEntity {
       ThrownType type = ThrownType::Snowball;
       float x = 0.0f, y = 0.0f, z = 0.0f;
       float vx = 0.0f, vy = 0.0f, vz = 0.0f; // blocks/sec (MCPE b/tick * 20)
       float gravity = 12.0f;                 // b/s² (MCPE b/tick² * 400)
       float airDrag = 0.99f;                 // per 20Hz tick
       float waterDrag = 0.60f;               // per 20Hz tick
       int auxValue = 0;                      // potion auxValue
       bool fromPlayer = true;
       float age = 0.0f;
   };
   ```
2. Añadir `getThrownProjectiles()`, limpiarlo en `clear()`, y `spawnThrown(ThrownType type, const Vec3& pos, const Vec3& lookDir, float pitchDeg, float yawDeg, int auxValue = 0, bool fromPlayer = true)` con constantes 1:1 exactas (`items.md` §8.2):
   | `ThrownType` | Velocidad (`b/t` → `b/s`) | Gravedad (`b/t²` → `b/s²`) | `airDrag` | `waterDrag` | `angleOffset` |
   | :--- | :---: | :---: | :---: | :---: | :---: |
   | `Snowball` | `1.5` → `30.0f` | `0.03` → `12.0f` | `0.99f` | `0.60f` | `0.0°` |
   | `Egg` | `1.5` → `30.0f` | `0.03` → `12.0f` | `0.99f` | `0.60f` | `0.0°` |
   | `EnderPearl` | `1.5` → `30.0f` | **`0.025` → `10.0f`** | **`1.00f`** | **`1.00f`** | `0.0°` |
   | `SplashPotion` | `0.5` → `10.0f` | `0.05` → `20.0f` | `0.99f` | `0.60f` | **`-20.0°`** |
   | `LingeringPotion` | `0.5` → `10.0f` | `0.05` → `20.0f` | `0.99f` | `0.60f` | **`-20.0°`** |
   | `ExpBottle` | `0.5` → `10.0f` | `0.05` → `20.0f` | `0.99f` | `0.60f` | **`-20.0°`** |
   *(Para `angleOffset = -20.0°`, elevar el pitch de lanzamiento `+20.0°` hacia arriba respecto a la dirección de mirada — en MCPE pitch negativo mira hacia arriba, por eso `angleOffset = -20.0°` equivale a sumar `+20°` al pitch en coordenadas de cámara de `renderer.cpp`, clamped a `[-89°, +89°]`!)*
3. Añadir `renderThrownProjectiles(float yawDeg, float pitchDeg)` — billboard orientado a cámara (1:1 `ItemSpriteRenderer` `0x0122d481`, misma base `rx/ry/rz`, `ux/uy/uz` que `ParticleSystem::render`, semiancho `0.25f`), mapeando textura:
   - `Snowball` → `"textures/items/snowball.png"`
   - `Egg` → `"textures/items/egg.png"`
   - `EnderPearl` → `"textures/items/ender_pearl.png"`
   - `SplashPotion` → `"textures/items/potion_bottle_splash.png"`
   - `LingeringPotion` → `"textures/items/potion_bottle_lingering.png"`
   - `ExpBottle` → `"textures/items/experience_bottle.png"`

#### 1.6.2 `handheld/src-client/win/renderer.cpp`
1. **Fix `Arrow` water drag (`L7091`)**: cambiar `float dragPerTick = inWater ? 0.80f : 0.99f;` → **`float dragPerTick = inWater ? 0.60f : 0.99f;`** (`0x3f19999a`, 1:1 `ProjectileComponent` `0x00b11dfe`). Si `inWater`, emitir partículas de burbuja (`ParticleSystem::spawnBubble`).
2. **Reemplazar el bloque `Snowball & Egg throw` (`L6301-6317`)**:
   - Soportar `Item::mSnowBall`, `Item::mEgg`, `Item::mEnderpearl` (verificando `!c.mPlayer->isItemInCooldown(CooldownType::EnderPearl)` y disparando cooldown de `20` ticks con `c.mPlayer->startCooldown` o `held.startCoolDown` — para `Enderpearl` sin subclase dedicada aún, podemos añadir `Player::startCooldown(CooldownType, int)` o sobrecarga limpia para `CooldownType::EnderPearl, 20`!), `Item::mSplash_potion`, `Item::mLingering_potion`, `Item::mExperiencePotionItem`.
   - Llamar `ProjectileTntSystem::spawnThrown(...)` + `SoundEngine::playEntitySound("throw", "player", spawnPos.x, spawnPos.y, spawnPos.z);`.
3. **Loop de actualización de `ThrownProjectileEntity`** (justo después de `// Update arrows` en `L7161`):
   - Integrar drag por tick `std::pow(inWater ? p.waterDrag : p.airDrag, clampedDt * 20.0f)` y gravedad `p.vy -= p.gravity * clampedDt`. Si `inWater`, emitir burbujas ocasionales.
   - Raycast contra mobs (`mobManager.raycastMob`) y bloques (`reg.clip` + `isSolidBlockingBlock`), con edad máxima `20.0f`.
   - Efectos al impactar (1:1 `items.md` §8.2):
     - **`Snowball`**: 8 partículas `ParticleSystem::spawnItemBreak(..., "textures/items/snowball.png", 8, &reg)`. Si golpea mob: aplicar knockback (sin daño real: `0` daño — o knockback directo en `mob.vel` + `hurtTimer` visual si aplica; cuidado: `MobManager::damageMob` hace `std::max(1, damage)`, así que para `0` daño de Snowball/Egg aplicar knockback directamente sobre `mobManager.mobs[hitMob]` o añadir guardia en `damageMob`!).
     - **`Egg`**: 8 partículas `ParticleSystem::spawnItemBreak(..., "textures/items/egg.png", 8, &reg)`. Knockback `0` daño si golpea mob. Probabilidad `1/8` (`std::rand() % 8 == 0`) de generar `1` pollo bebé (`mobManager.spawnMobAt(MobType::Chicken, hx, hy, hz, true)`), y dentro de ese `1/8`, probabilidad `1/32` (`std::rand() % 32 == 0`) de generar `4` pollos bebés (`1/256` total).
     - **`EnderPearl`**: Teletransportar jugador `c.teleportTo(hx, hy + c.mHeightOffset, hz)` (reseteando `c.mFallDistance = 0.0f`), emitir sonido `SoundEngine::playEvent("mob.endermen.portal", hx, hy, hz, 1.0f, 1.0f)`, partículas `ParticleSystem::spawnPortal(hx, hy, hz, 16)`, y si `!gGuiContext.isCreative`: aplicar **`5` HP** de daño (`damagePlayer(5, Vec3::ZERO, EntityDamageCause::Fall, false)`).
     - **`SplashPotion` / `LingeringPotion`**: Sonido `SoundEngine::playEvent("random.glass", hx, hy, hz, 1.0f, 0.9f + ParticleSystem::rand01() * 0.1f)` (`LevelEvent 2002`), partículas `spawnItemBreak`. Si `auxValue == 0` (agua): apagar bloques `Block::mFire` en `±1` alrededor del impacto (con sonido `fizz`). *(Los 37 efectos de poción completos y `AreaEffectCloud` persistente se conectan con la clase `Potion` en Fase 2.)*
     - **`ExpBottle`**: Sonido `SoundEngine::playEvent("random.glass", hx, hy, hz, 1.0f, 0.9f + ParticleSystem::rand01() * 0.1f)` (`LevelEvent 2002`), partículas `spawnItemBreak`, y **`ExperienceOrb::spawnOrbs(reg, Vec3(hx, hy, hz), 3 + (std::rand() % 9), nullptr)`** (`3..11` XP).
4. **Render (`renderer.cpp:8018-8019`)**: Añadir `ProjectileTntSystem::renderThrownProjectiles(static_cast<float>(c.yaw), static_cast<float>(c.pitch));` junto a `renderArrows()` y `renderTnts()`.

---

## Criterios de Validación de Fase 1 (Auditoría `@investigador`)
Antes de cerrar Fase 1, se verificará:
1. `cmake --build build -j$(nproc)` termina con exit code `0` sin warnings graves ni errores de enlazado.
2. `git diff --stat` restringido estrictamente a los archivos de Fase 1 (`Block.cpp`, `SlimeBlock.cpp`, `WebBlock.cpp`, `CactusBlock.cpp`, `Entity.{h,cpp}`, `Player.{h,cpp}`, `ItemInstance.cpp`, `ChorusFruit.{h,cpp}`, `CraftingRecipes.cpp`, `ParticleType.h`, `MobSystem.{h,cpp}`, `ParticleSystem.h`, `SoundEngine.h`, `ProjectileTntSystem.h`, `renderer.cpp`).
3. Auditoría línea por línea de cada constante y fórmula del `git diff` contra `docs/extraction/*.md` y `libminecraftpe.so`.
