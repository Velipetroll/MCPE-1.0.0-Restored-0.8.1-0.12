# Fase 3A — Fundación Data-Driven, IA (`GoalSelector` + `PathNavigation`), Loot Tables, `Spawner` 1:1 y Fix `BlockEntity::initBlockEntities()`

> **Base 1:1 verificada**: `reference/1.0.2.1/libminecraftpe.so`, `docs/extraction/mobs-ai.md`, `assets/behavior_packs/vanilla/entities/*.json` (70 archivos), `assets/behavior_packs/vanilla/loot_tables/entities/*.json` (49 archivos).
> **Objetivo**: construir los cimientos data-driven reales de MCPE 1.0.2.1 y conectarlos en vivo al juego (`main.cpp`, `Dimension`, `MobManager` en `MobSystem.{h,cpp}`) dejando compilación, Test A y Test B 100% en verde y el terreno listo para añadir los mobs de Fase 3B y 3C sin duplicar lógica.

---

## 1. Fixes Previos Obligatorios (Startup + Lookup de Ítems)

### 1.1 `BlockEntity::initBlockEntities()` en `handheld/src-client/win/main.cpp`
- **Problema actual**: en Test B aparecen warnings `TileEntityType 2/5 is missing a mapping!` porque `BlockEntity::initBlockEntities()` (`BlockEntity.cpp:113-139`) nunca se invoca al iniciar el proceso.
- **Cambio exacto** en `handheld/src-client/win/main.cpp`:
  - Añadir `#include "world/level/block/entity/BlockEntity.h"`.
  - En `main()` (L935-941), llamar `BlockEntity::initBlockEntities();` inmediatamente después de `Block::initBlocks();`:
    ```cpp
    Block::initBlocks();
    BlockEntity::initBlockEntities();
    Item::addBlockItems();
    Item::registerItems();
    PotionBrewing::initPotionBrewing();
    Item::initServerData();
    EntityDefinitionRegistry::getInstance().init();
    LootTableManager::getInstance().init();
    Biome::initBiomes();
    ```

### 1.2 Resolución `minecraft:` + case-insensitive en `Item::lookupByName` (`handheld/src/common/world/item/Item.cpp:2184-2215`)
- **Problema actual**: en `Item.cpp:2206-2212`, cuando llega `"minecraft:muttonRaw"`, `"minecraft:netherStar"` o `"minecraft:wool"`, `lookupByName` recorta `"minecraft:"` sobre `name` **sin pasar a minúsculas** y **sin probar** `"item." + bare` / `"tile." + bare`, devolviendo `nullptr`.
- **Verificación**: los 53 ítems usados en los 49 JSON de `loot_tables/entities/` existen todos en `Block::initBlocks()` / `Item::registerItems()` en minúsculas (`muttonraw`, `netherstar`, `wool`, `red_flower`, `sponge`, `gunpowder`, `porkchop`, `beef`, `chicken`, `rabbit`, etc.).
- **Cambio exacto**:
  ```cpp
  if (testName.rfind("minecraft:", 0) == 0) {
      std::string bare = testName.substr(10); // ya en minúsculas si caseInsensitive
      auto tryFind = [&](const std::string& key) -> Item* {
          auto it = mItemLookupMap.find(key);
          return (it != mItemLookupMap.end()) ? it->second.get() : nullptr;
      };
      if (Item* r = tryFind(bare)) return r;
      if (Item* r = tryFind("item." + bare)) return r;
      if (Item* r = tryFind("tile." + bare)) return r;
      if (const Block* blk = Block::lookupByName(bare, caseInsensitive)) {
          return Item::mItems[blk->mID];
      }
  }
  ```
  *(También probar `Block::lookupByName(testName, caseInsensitive)` como fallback para nombres de bloque sin prefijo.)*

---

## 2. Sistema Data-Driven de Entidades (`EntityDefinitionRegistry`)

### 2.1 Archivos nuevos
- `handheld/src/common/world/entity/data/EntityDefinitionRegistry.h`
- `handheld/src/common/world/entity/data/EntityDefinitionRegistry.cpp`

### 2.2 Utilidad de saneamiento JSON (común para entidades y loot tables)
- Los 70 archivos de `assets/behavior_packs/vanilla/entities/*.json` y 49 de `loot_tables/entities/*.json` contienen comentarios `// ...` y `/* ... */` (ej. `zombie.json`), y ocasionalmente comas colgantes antes de `}` o `]`.
- Implementar un helper `sanitizeJsonString(const std::string& raw)` que elimine comentarios `//` y `/* */` respetando strings entre comillas `"..."` y elimine comas colgantes `,` antes de `}`/`]`, y luego parsear con `Json::Reader`.
- **Resolución de rutas (null-safe para `build/` y headless)**: probar en orden:
  1. `"./behavior_packs/vanilla/"`
  2. `"../assets/behavior_packs/vanilla/"`
  3. `"assets/behavior_packs/vanilla/"`

### 2.3 Estructuras a parsear de `entities/*.json`
- `GoalDefinition`:
  ```cpp
  struct GoalDefinition {
      std::string name;         // sin prefijo "minecraft:behavior.", ej. "melee_attack", "float", "nearest_attackable_target"
      int priority = 0;
      Json::Value params;       // objeto JSON completo del behavior para que cada Goal lea sus campos exactos
  };
  ```
- `EntityComponentSet` (tanto para `"components"` base como para cada entrada de `"component_groups"`):
  - `std::string identifier;` (`minecraft:identifier.id`)
  - `std::vector<std::string> typeFamilies;` (`minecraft:type_family.family`)
  - `bool hasHealth = false; float healthValue = 20.0f; float healthMax = 20.0f;`
  - `bool hasMovement = false; float movementSpeed = 0.25f; float movementMax = 0.5f;`
  - `bool hasAttack = false; int attackDamage = 2; int attackDamageMin = 2; int attackDamageMax = 2;`
  - `bool hasCollisionBox = false; float width = 0.6f; float height = 1.8f;`
  - `bool hasScale = false; float scale = 1.0f;`
  - `bool isBaby = false; bool isSaddled = false; bool isCharged = false; bool isTamed = false; bool isSheared = false;`
  - `bool burnsInDaylight = false;`
  - `bool hasBreathable = false; int totalSupply = 15; int suffocateTime = 0; bool breathesWater = false; bool breathesAir = true;`
  - `std::string lootTable;` (`minecraft:loot.table`)
  - `std::string equipmentTable;` (`minecraft:equipment.table`)
  - `std::vector<std::string> breedItems;` (`minecraft:breedable.breedItems`)
  - `std::vector<std::string> tameItems;` (`minecraft:tameable.tameItems`)
  - `float tameProbability = 0.33f;`
  - `int ageableDuration = 1200;` (`duration` o `threshold`)
  - `std::vector<std::string> ageableFeedItems;`
  - `bool hasExplode = false; float fuseLength = 1.5f; float explodePower = 3.0f; bool causesFire = false;`
  - `bool hasLeashable = false; float leashSoftDist = 4.0f; float leashHardDist = 6.0f; float leashMaxDist = 10.0f;`
  - `bool hasRideable = false; int seatCount = 0; Vec3 seatOffset = Vec3::ZERO;`
  - `std::vector<GoalDefinition> goals;` (todos los `minecraft:behavior.*` ordenados por `priority`)
- `EntityEventAction` (para `"events"`):
  - `std::vector<std::string> addGroups;` (`add.component_groups`)
  - `std::vector<std::string> removeGroups;` (`remove.component_groups`)
  - `struct WeightedBranch { int weight = 1; std::vector<std::string> addGroups; std::vector<std::string> removeGroups; };`
  - `std::vector<WeightedBranch> randomize;`
- `EntityDefinitionData`:
  - `std::string id;` (ej. `"minecraft:zombie"`)
  - `EntityType entityType = EntityType::Undefined;`
  - `EntityComponentSet baseComponents;`
  - `std::unordered_map<std::string, EntityComponentSet> componentGroups;`
  - `std::unordered_map<std::string, EntityEventAction> events;`
- API de `EntityDefinitionRegistry`:
  - `static EntityDefinitionRegistry& getInstance();`
  - `void init();` — escanea y carga todos los `*.json` en `behavior_packs/vanilla/entities/` (los 70 archivos; no falla si el directorio falta en pruebas headless).
  - `const EntityDefinitionData* getDefinition(const std::string& canonicalId) const;`
  - `const EntityDefinitionData* getDefinition(EntityType type) const;` (mapeo 1:1 `EntityType` ↔ `minecraft:*`, ej. `EntityType::PigZombie` → `"minecraft:zombie_pigman"`, `EntityType::MushroomCow` → `"minecraft:mooshroom"`, `EntityType::LavaSlime` → `"minecraft:magma_cube"`, `EntityType::SnowGolem` → `"minecraft:snow_golem"`, `EntityType::IronGolem` → `"minecraft:iron_golem"`, `EntityType::CaveSpider` → `"minecraft:cave_spider"`, `EntityType::WitherSkeleton` → `"minecraft:wither_skeleton"`, `EntityType::ZombieVillager` → `"minecraft:zombie_villager"`, `EntityType::PolarBear` → `"minecraft:polar_bear"`, `EntityType::SkeletonHorse` → `"minecraft:skeleton_horse"`, `EntityType::ZombieHorse` → `"minecraft:zombie_horse"`, `EntityType::EnderMan` → `"minecraft:enderman"`).
  - `void executeEvent(const EntityDefinitionData& def, const std::string& eventName, std::vector<std::string>& activeGroups, Random& rng) const;`
  - `EntityComponentSet buildEffectiveComponents(const EntityDefinitionData& def, const std::vector<std::string>& activeGroups) const;` (mezcla `baseComponents` + cada grupo activo en orden; concatena `goals` y los ordena establemente por `priority`).

---

## 3. Sistema de Loot Tables 1:1 (`LootTable` + `LootTableManager`)

### 3.1 Archivos nuevos
- `handheld/src/common/world/level/storage/loot/LootTable.h`
- `handheld/src/common/world/level/storage/loot/LootTable.cpp`
- `handheld/src/common/world/level/storage/loot/LootTableManager.h`
- `handheld/src/common/world/level/storage/loot/LootTableManager.cpp`

### 3.2 `LootTableContext`
```cpp
struct LootTableContext {
    bool killedByPlayer = false;
    bool onFire = false;
    int lootingLevel = 0;
    int difficulty = 2;              // 0=Peaceful, 1=Easy, 2=Normal, 3=Hard
    float regionalDifficulty = 0.5f; // 0.0..1.0 (para equipment tables)
    int colorIndex = 0;              // para minecraft:set_data_from_color_index (Sheep)
};
```

### 3.3 Cobertura 100% del esquema verificado en los 49 JSON vanilla 1.0.2.1
- **Tipos de entrada (`entry.type`)**:
  1. `"item"`: resuelve vía `Item::lookupByName(name, true)`.
  2. `"loot_table"`: invoca recursivamente `LootTableManager::getLootTable(name)->getRandomItems(rng, ctx)` (con límite de profundidad `<= 8` contra ciclos).
  3. `"empty"`: no genera ítem (ocupa peso en la selección).
- **Pools**:
  - `rolls`: entero fijo o `{ "min": a, "max": b }` (inclusivo: `a + rng.nextInt(b - a + 1)`).
  - `tiers` (usado en `zombie_equipment.json`, `skeleton_gear.json`): `initial_range`, `bonus_rolls`, `bonus_chance`: elige índice `idx = rng.nextInt(initial_range)` y por cada `bonus_rolls` si `rng.nextFloat() < bonus_chance` incrementa `idx = std::min(idx + 1, entries.size() - 1)`, evaluando `entries[idx]`.
  - Selección ponderada por `weight` (default `1`) entre entradas cuyas `conditions` pasen.
- **Las 5 condiciones verificadas**:
  1. `"killed_by_player"`: retorna `ctx.killedByPlayer`.
  2. `"random_chance_with_looting"`: `prob = chance + looting_multiplier * ctx.lootingLevel`; retorna `rng.nextFloat() < prob`.
  3. `"entity_properties"`: si `properties.on_fire` es `true`, retorna `ctx.onFire`.
  4. `"random_difficulty_chance"`: lee probabilidad según `ctx.difficulty` (`"peaceful"`, `"easy"`, `"normal"`, `"hard"`, fallback `"default_chance"`), retorna `rng.nextFloat() < prob`.
  5. `"random_regional_difficulty_chance"`: retorna `rng.nextFloat() < (max_chance * ctx.regionalDifficulty)`.
- **Las 7 funciones verificadas**:
  1. `"set_count"`: fija `stackSize` a entero fijo o rango `{min, max}` inclusivo.
  2. `"set_data"` y `"minecraft:set_data"`: fija `auxValue` a entero fijo o rango `{min, max}` inclusivo.
  3. `"minecraft:set_data_from_color_index"`: fija `auxValue = static_cast<short>(ctx.colorIndex)`.
  4. `"looting_enchant"`: si `ctx.lootingLevel > 0`, añade `round(rng.nextFloat() * (max - min) + min) * ctx.lootingLevel` (o `std::floor` entero inclusivo por nivel, respetando `limit` si existe).
  5. `"furnace_smelt"`: comprueba las `conditions` de la función (ej. `on_fire == true`); si pasa, transforma el ítem según tabla de cocción 1:1:
     - `Item::mBeef_raw` → `Item::mBeef_cooked`
     - `Item::mChicken_raw` → `Item::mChicken_cooked`
     - `Item::mMutton_raw` → `Item::mMutton_cooked`
     - `Item::mPorkChop_raw` → `Item::mPorkChop_cooked`
     - `Item::mRabbitRaw` → `Item::mRabbitCooked`
     - `Item::mFish_raw_cod` → `Item::mFish_cooked_cod`
     - `Item::mFish_raw_salmon` → `Item::mFish_cooked_salmon`
     - `Item::mPotato` → `Item::mPotatoBaked`
  6. `"enchant_random_gear"`: con probabilidad `chance` (default `0.25f`), marca un tag `"ench"` válido en `ItemInstance` (CompoundTag/ListTag con encantamiento apropiado de bajo nivel si el ítem es herramienta/arma/armadura).
- **Integración en `MobSystem.cpp`**:
  - `MobManager::spawnDropsForMob()` usa `LootTableManager::getInstance().getLootTable(tablePath)` (obteniendo `tablePath` desde `EntityDefinitionRegistry::buildEffectiveComponents(...)` para el mob, ej. `pig_saddled.json` cuando `isSaddled`, `pig.json` cuando adulto sin silla, `sheep.json`, `cow.json`, `chicken.json`, `zombie.json`, `creeper.json`, `skeleton.json`, `spider.json`, `zombie_pigman.json`), pasando `LootTableContext{ killedByPlayer, onFire, lootingLevel, difficulty, 0.5f, mob.woolColor }`.
  - `MobManager::shearSheep()` usa `loot_tables/entities/sheep_shear.json` con `ctx.colorIndex = mob.woolColor` (genera `1..3` lanas del color exacto de la oveja).

---

## 4. Arquitectura de IA (`Goal`, `GoalSelector`, `PathNavigation` y `*Goal`s)

### 4.1 Archivos nuevos (`handheld/src/common/world/entity/ai/`)
- `goal/Goal.h`
- `goal/GoalSelector.h` / `goal/GoalSelector.cpp`
- `goal/MobAIContext.h`
- `goal/CoreGoals.h` / `goal/CoreGoals.cpp`
- `goal/TargetGoals.h` / `goal/TargetGoals.cpp`
- `goal/SpecialMobGoals.h` / `goal/SpecialMobGoals.cpp`
- `goal/GoalFactory.h` / `goal/GoalFactory.cpp`
- `navigation/PathNavigation.h` / `navigation/PathNavigation.cpp`
- `navigation/WallClimberPathNavigation.h` / `navigation/WallClimberPathNavigation.cpp`
- `navigation/WaterBoundPathNavigation.h` / `navigation/WaterBoundPathNavigation.cpp`

### 4.2 `Goal` y `GoalSelector` 1:1 (verificados en Thumb-2 `0x00adbe76..0x00adc004`)
- **`Goal`** (`goal/Goal.h`):
  ```cpp
  class Goal {
  public:
      static constexpr int MOVE_CONTROL = 0x1;
      static constexpr int LOOK_CONTROL = 0x2;
      static constexpr int JUMP_CONTROL = 0x4;

      virtual ~Goal() = default;
      virtual bool canUse() = 0;
      virtual bool canContinueToUse() { return canUse(); }
      virtual bool canInterrupt() { return true; }
      virtual void start() {}
      virtual void stop() {}
      virtual void tick() {}
      virtual bool isTargetGoal() const { return false; }

      int getRequiredControlFlags() const { return mRequiredControlFlags; }
      void setRequiredControlFlags(int flags) { mRequiredControlFlags = flags; }
  private:
      int mRequiredControlFlags = 0;
  };
  ```
- **`GoalSelector`** (`goal/GoalSelector.{h,cpp}`):
  - `InternalGoal { Unique<Goal> mGoal; int mPriority = 0; bool mUsed = false; bool mToStart = false; }`.
  - `_canCoExist(a, b)` (`0x00adbfe4`): `(a.mGoal->getRequiredControlFlags() & b.mGoal->getRequiredControlFlags()) == 0`.
  - `_canUseInSystem(g)` (`0x00adbf6e`): para cada `other` en `mGoals` con `&other != &g && other.mUsed`:
    - Si `g.mPriority < other.mPriority` (mayor prioridad = número menor): si `!other.mGoal->canInterrupt()` retorna `false`.
    - Si no (`g.mPriority >= other.mPriority`): si `!_canCoExist(g, other)` retorna `false`.
    - Retorna `true`.
  - `tick()` (`0x00adbe76`):
    - **Pasada 1**: para cada `g` en `mGoals`:
      - Si `g.mUsed`: si `!_canUseInSystem(g) || !g.mGoal->canContinueToUse()` → `g.mGoal->stop(); g.mUsed = false;`.
      - Si `!g.mUsed`: si `_canUseInSystem(g) && g.mGoal->canUse()` → `g.mUsed = true; g.mToStart = true;`.
    - **Pasada 2**: para cada `g` en `mGoals`:
      - Si `g.mToStart`: `g.mGoal->start(); g.mToStart = false;`.
      - Si `g.mUsed`: `g.mGoal->tick();`.
  - `stopGoals()` (`0x00adbfc0`): para cada `g` con `g.mUsed`, llama `g.mGoal->stop(); g.mUsed = false;`.
  - `clearGoals()`: llama `stopGoals()` y `mGoals.clear()`.

### 4.3 `PathNavigation`, `WallClimberPathNavigation` y `WaterBoundPathNavigation`
- **`PathNavigation`** (`0x00ae856d`):
  - Miembros y setters 1:1:
    - `float mMaxDist = 16.0f;`
    - `bool mAvoidWater = false;` (`setAvoidWater` / `getAvoidWater`)
    - `bool mCanOpenDoors = false;` (`setCanOpenDoors` / `getCanOpenDoors`)
    - `bool mCanPassDoors = true;` (`setCanPassDoors` / `getCanPassDoors`)
    - `bool mAvoidSun = false;` (`setAvoidSun` / `getAvoidSun`)
    - `bool mCanFloat = false;` (`setCanFloat` / `getCanFloat`)
    - `bool mAvoidPortals = false;` (`setAvoidPortals`)
    - `std::vector<Vec3> mPath; size_t mPathIndex = 0; float mSpeedMultiplier = 1.0f; float mRecomputeCooldown = 0.0f;`
  - Métodos:
    - `virtual bool moveTo(BlockSource& region, const Vec3& from, const Vec3& target, float mobHeight, float speedMultiplier);`
    - `virtual void tick(BlockSource& region, Vec3& outMoveDir, bool& outWantsJump, float& outSpeed, const Vec3& curPos, float mobHeight, float dt);`
    - `void stop(); bool isDone() const;`
  - Pathfinding A* en grilla 3D (radio acotado a `mMaxDist`, límite de nodos expandidos `<= 180` para 0 lag por frame):
    - Respeta `mAvoidWater` (penaliza/rechaza nodos con agua), `mAvoidSun` (rechaza nodos con `canSeeSky` de día), `mCanOpenDoors`/`mCanPassDoors` (permite cruzar puertas de madera y las abre al pasar), `mCanFloat` (habilita salto en agua/lava).
    - Permite atajo directo cuando hay línea recta caminable sin obstáculos ni agua/sol prohibidos.
- **`WallClimberPathNavigation`** (`0x00ae9451`):
  - Heredada por `Spider` y `CaveSpider` (`maxDist = 16.0f`).
  - Almacena `Vec3 mClimbTarget` y `bool mHasClimbTarget`; cuando el path horizontal queda bloqueado o no encuentra ruta plana hacia el objetivo, guía hacia el objetivo permitiendo trepar muros verticales (`isClimbing = true` cuando hay colisión horizontal hacia `mClimbTarget`).
- **`WaterBoundPathNavigation`** (`0x00ae969d`):
  - Heredada por `Squid` / `Guardian` / `ElderGuardian`.
  - Navega en 3D exclusivamente por bloques de agua (`getMaterial(pos).isLiquid()`), línea directa o A* 3D acuático con velocidad vertical (`moveDirY`).

### 4.4 `MobAIContext` y Conjunto de `*Goal`s (Fase 3 completa)
Para que los `*Goal` reales funcionen en vivo con `MobManager` (`WorldMobEntity`) **y** queden listos para todos los mobs de 3B y 3C sin reescribir código:
- `MobAIContext` expone punteros/referencias al `WorldMobEntity* mob`, `BlockSource* region`, `PathNavigation* nav`, `const std::vector<WorldMobEntity>* allMobs`, `int selfIndex`, `Vec3 playerFeet`, `Vec3 playerEyePos`, `float sunFactor`, `bool isCreative`, `bool allowCombat`, `int difficulty`, `const ItemInstance* playerHeld`, `Random* rng`, `float dt`, y salidas por tick (`desiredSpeed`, `moveDirX`, `moveDirY`, `moveDirZ`, `targetBodyYaw`, `targetHeadYaw`, `targetHeadPitch`, `wantsJump`, `attackTriggered`, `rangedShotTriggered`, `explodeTriggered`, `ateGrassBlockPos`, `breedPartnerIndex`, `alertSameTypeRequested`).
- **Control flags 1:1 verificados en `docs/extraction/mobs-ai.md` §2.4** para todos los goals construidos por `GoalFactory::createGoal(const GoalDefinition&, MobAIContext&)`:
  - **Core / Movimiento / Supervivencia**:
    - `float` → `FloatGoal` (`0x4`, llama `nav->setCanFloat(true)` en constructor/start; activa `wantsJump` en agua/lava).
    - `panic` / `rabbit_panic` → `PanicGoal` (`0x1`, huye en dirección segura cuando `panicTimer > 0` o está ardiendo; `speed_multiplier`).
    - `random_stroll` → `RandomStrollGoal` (`0x3`, elige destino aleatorio en `xz_dist`×`y_dist` cada `interval` ticks y navega con `PathNavigation`).
    - `flee_sun` → `FleeSunGoal` (`0x1`, si `burnsInDaylight && sunFactor > 0.68f && canSeeSky`, busca sombra en radio `10×3×10`).
    - `restrict_sun` → `RestrictSunGoal` (`0x0`, activa `nav->setAvoidSun(sunFactor > 0.68f)`).
    - `look_at_player` / `look_at_entity` / `look_at_target` → `LookAtEntityGoal` (`0x2`, gira `targetHeadYaw`/`targetHeadPitch` dentro de `look_distance` con `probability`).
    - `random_look_around` → `RandomLookAroundGoal` (`0x3`, mirada aleatoria 20..40 ticks).
    - `tempt` → `TemptGoal` (`0x3`, sigue al jugador si sostiene un ítem de `items` en `within_radius`; guarda/restaura `nav->setAvoidWater(false)` en `start()`/`stop()`).
    - `breed` → `BreedGoal` (`0x3`, busca pareja del mismo tipo en `inLoveTimer > 0` en radio `8m`, avanza hacia ella y dispara crianza a `< 1.8m`).
    - `follow_parent` → `FollowParentGoal` (`0x0`, si `isBaby`, sigue al adulto más cercano de su tipo entre `3.0m` y `8.0m`).
    - `eat_block` → `EatBlockGoal` (`0x7`, 40 ticks comiendo pasto/tallgrass, restaura lana en oveja y convierte grass→dirt).
    - `open_door` → `OpenDoorGoal` (`0x1`) / `break_door` → `BreakDoorGoal` (`0x1`, solo `difficulty >= 3` Hard) / `restrict_open_door` → `RestrictOpenDoorGoal` (`0x0`).
    - `move_towards_restriction` (`0x1`), `move_towards_target` (`0x1`), `move_indoors` (`0x1`), `move_through_village` (`0x1`).
    - `avoid_mob_type` → `AvoidMobTypeGoal` (`0x1`, huye de `entity_types` en `max_dist`, ej. Creeper de Ocelot, Skeleton de Wolf, Rabbit/Ocelot de Player).
  - **Combate / Especiales**:
    - `melee_attack` → `MeleeAttackGoal` (`0x3`, navega hacia target, cooldown `20t`, `reach_multiplier`).
    - `ranged_attack` → `RangedAttackGoal` (`0x3`, `attack_interval_min/max`, `attack_radius`, `burst_shots`, `burst_interval`, mantiene distancia y dispara proyectil).
    - `swell` → `SwellGoal` (`0x1`, Creeper infla fuse si dist `< start_distance (2.0)` / cancela si `> stop_distance (6.0)` o pierde LoS).
    - `leap_at_target` → `LeapAtTargetGoal` (`0x5`, salta hacia target entre `2.0m` y `4.0m` con `yd`, `must_be_on_ground`).
    - `beg` (`0x2`), `stay_while_sitting` (`SitGoal`, `0x5`), `follow_owner` (`FollowOwnerGoal`, `0x3`, `start_distance`/`stop_distance`, TP si `> 12m`, guarda/restaura `AvoidWater`), `ocelot_sit_on_block` (`0x5`), `ocelotattack` (`0x3`), `raid_garden` (`0x5`), `stomp_attack` (`0x3`, PolarBear `STANDING`), `offer_flower` (`0x3`), `take_flower` (`0x3`), `play` (`0x1`), `harvest_farm_block` (`0x5`), `make_love` (`0x3`), `receive_love` (`0x7`), `controlled_by_player` (`0x7`), `player_ride_tamed` (`0x3`), `run_around_like_crazy` (`0x1`), `mount_pathing` (`0x3`), `find_mount` (`0x3`).
    - `slime_float` (`0x5`), `slime_attack` (`0x2`), `slime_random_direction` (`0x2`), `slime_keep_on_jumping` (`0x5`).
    - `squid_idle`, `squid_dive`, `squid_flee`, `squid_move_away_from_ground`, `squid_out_of_water` (`0x0`).
    - `silverfish_wake_up_friends` (`0x0`), `silverfish_merge_with_stone` (`0x3`), `skeleton_horse_trap` (`0x0`).
  - **Target Selectors (`isTargetGoal() == true`, `0x1`)**:
    - `nearest_attackable_target` → `NearestAttackableTargetGoal` (`entity_types`, `must_see`, `max_dist`, respeta neutralidad diurna de `Spider` si luz `>= 0.5f` y `!hasTarget`).
    - `hurt_by_target` → `HurtByTargetGoal` (fija atacante como target; si `alert_same_type == true`, propaga ira en radio `20m` a mobs del mismo tipo — ej. `PigZombie`, `Wolf`, `PolarBear`).
    - `owner_hurt_by_target`, `owner_hurt_target`, `defend_village_target`.

### 4.5 Integración en `WorldMobEntity` y `MobManager::update` (`MobSystem.{h,cpp}`)
- Añadir a `WorldMobEntity` (usando `std::shared_ptr` o `Unique` con moves habilitados — `std::unique_ptr` funciona limpio porque `MobManager::mobs` es `std::vector<WorldMobEntity>` que solo mueve en `push_back`/`erase`):
  - `std::vector<std::string> activeGroups;`
  - `Unique<GoalSelector> goalSelector;`
  - `Unique<GoalSelector> targetSelector;`
  - `Unique<PathNavigation> navigation;`
  - `Unique<MobAIContext> aiContext;`
  - `float baseMoveSpeed = 0.25f;`
  - `int attackDamage = 3;`
  - `bool burnsInDaylight = false;`
  - `int hurtByPlayerTicks = 0;` (para `HurtByTargetGoal`)
  - `float aiTickAccum = 0.0f;` (tick de IA a 20 Hz = `0.05s` exactos como `Mob::aiStep()`, mientras la física sigue fluida cada frame)
- `MobManager::initializeMobAI(WorldMobEntity& mob)`:
  - Consulta `EntityDefinitionRegistry::getInstance().getDefinition(mobTypeToEntityType(mob.type))`.
  - Aplica `minecraft:entity_spawned` (o `minecraft:entity_born` si `isBaby`) para poblar `mob.activeGroups`.
  - Construye `EntityComponentSet eff = buildEffectiveComponents(...)`.
  - Asigna `maxHealth`, `health`, `baseMoveSpeed`, `attackDamage`, `burnsInDaylight`.
  - Crea `navigation` (`WallClimberPathNavigation` para `Spider`/`CaveSpider`, `WaterBoundPathNavigation` para `Squid`/`Guardian`, `PathNavigation` para el resto) y aplica los flags exactos de constructor (`setAvoidWater(true)` en Cow/Pig/Sheep/etc., `setCanOpenDoors(true)` en Zombie/Villager).
  - Crea `goalSelector` y `targetSelector` llamando `GoalFactory::createGoal(def, *mob.aiContext)` para cada `GoalDefinition` en `eff.goals` (insertando en `mTargetSelector` si `goal->isTargetGoal()`, si no en `mGoalSelector` — **exacto a `Mob::createAIGoals` `0x00b7f737`**).
- En `MobManager::update()`:
  - Reemplazar la máquina de estados ad-hoc (L1873-2200) por el tick 20 Hz de `mob.targetSelector->tick()` + `mob.goalSelector->tick()`, aplicando las salidas de `MobAIContext` (`desiredSpeed`, `moveDirX/Y/Z`, `wantsJump`, `targetBodyYaw`, `targetHeadYaw`, `targetHeadPitch`, `attackTriggered`, `rangedShotTriggered`, `explodeTriggered`, `ateGrassBlockPos`, `breedPartnerIndex`, `alertSameTypeRequested`).
  - Mantener intactas la física 1:1 de Fase 1 (`stepMobPhysics`), el combate/knockback, las flechas, los sonidos `SoundEngine` y el renderizado.

---

## 5. `MobSpawnInfo`, `Dimension` PopCaps y `Spawner` 1:1

### 5.1 Archivos nuevos / modificados
- **Nuevo**: `handheld/src/common/world/level/MobSpawnInfo.h`
- **Nuevo**: `handheld/src/common/world/level/Spawner.h`
- **Nuevo**: `handheld/src/common/world/level/Spawner.cpp`
- **Modificados**:
  - `handheld/src/common/world/level/dimension/Dimension.h`
  - `handheld/src/common/world/level/dimension/Dimension.cpp`
  - `handheld/src/common/world/level/dimension/end/TheEndDimension.cpp`

### 5.2 `MobSpawnInfo` (`0x00d87cc0`)
```cpp
class MobSpawnInfo {
public:
    static constexpr int MOBCATEGORY_COUNT = 5;

    static int categoryID(EntityType category) {
        switch (category) {
        case EntityType::Animal:      return 0; // 0x1300
        case EntityType::Monster:     return 1; // 0x0b00
        case EntityType::WaterAnimal: return 2; // 0x2300
        case EntityType::Villager:    return 3; // 0x030f
        case EntityType::Ambient:     return 4; // 0x8100
        default:                      return -1;
        }
    }

    static EntityType baseCategoryFor(EntityType type) {
        if (type == EntityType::Villager) return EntityType::Villager;
        if (EntityClassTree::isTypeInstanceOf(type, EntityType::Monster)) return EntityType::Monster;
        if (EntityClassTree::isTypeInstanceOf(type, EntityType::WaterAnimal)) return EntityType::WaterAnimal;
        if (EntityClassTree::isTypeInstanceOf(type, EntityType::Ambient)) return EntityType::Ambient;
        if (EntityClassTree::isTypeInstanceOf(type, EntityType::Animal)) return EntityType::Animal;
        return EntityType::Undefined;
    }
};
```

### 5.3 PopCaps exactos en `Dimension` y `TheEndDimension`
- En `Dimension.h`: descomentar `#include "world/level/MobSpawnInfo.h"` y los arrays protegidos:
  ```cpp
  float mMobsPerChunkSurface[MobSpawnInfo::MOBCATEGORY_COUNT];
  float mMobsPerChunkUnderground[MobSpawnInfo::MOBCATEGORY_COUNT];
  ```
- En `Dimension.cpp`: descomentar la inicialización exacta (`0x00cf4678..0x00cf4718`):
  - Superficie: `Animal = 10.0f`, `Monster = 20.0f`, `WaterAnimal = 3.0f`, `Villager = 0.0f`, `Ambient = 0.0f`.
  - Cueva: `Animal = 0.0f`, `Monster = 30.0f`, `WaterAnimal = 0.0f`, `Villager = 0.0f`, `Ambient = 9.0f`.
  - Implementar `Dimension::getPopCap(int catID, bool surface) const` devolviendo `(catID >= 0 && catID < MOBCATEGORY_COUNT) ? (surface ? mMobsPerChunkSurface[catID] : mMobsPerChunkUnderground[catID]) : 0.0f`.
- En `TheEndDimension.cpp` constructor: añadir `mMobsPerChunkSurface[MobSpawnInfo::categoryID(EntityType::Monster)] += 60.0f;` (`80.0f` total, verificado en `0x00cfa5b2`).

### 5.4 Algoritmo 1:1 de `Spawner` (`0x00d9f8e5..0x00da0e21`)
- **`SPAWN_RING_OFFSETS`**: lista de offsets de chunk `(dx, dz)` en un anillo de radio `<= 6` chunks (`dx*dx + dz*dz <= 36`, excluyendo el chunk central si está dentro de 24m).
- **`popCapAllows(const Dimension& dim, int catID, bool isSurface, int currentCount, int ringChunkCount, Random& rng)`** (`0x00d9f8e5`):
  ```cpp
  float capF = dim.getPopCap(catID, isSurface) * (1.0f / 150.0f) * static_cast<float>(ringChunkCount);
  int effectiveCap = static_cast<int>(capF);
  if (effectiveCap <= 0 || currentCount >= effectiveCap) return false;
  return static_cast<int>(rng.nextInt(effectiveCap)) >= currentCount;
  ```
- **`getRingPosition(const Vec3& playerPos, float minR, float maxR, Random& rng)`** (`0x00d9f999`):
  - Anillo interior: `minR = 24.0f`, `maxR = 54.0f`.
  - Anillo exterior: `minR = 54.0f`, `maxR = std::max(64.0f, chunkRadius * 16.0f)`.
  - Escoge ángulo uniforme `[0, 2π)` y radio `sqrt(lerp(minR², maxR², u))` (distribución uniforme en área del anillo).
- **`isSpawnPositionOk(EntityType type, BlockSource& region, const BlockPos& pos)`** (`0x00da09a9`):
  - Si `WaterAnimal` o `Guardian`: `region.getMaterial(pos).isLiquid() && !region.isSolidBlockingBlock(pos.above())`.
  - Terrestre:
    - Bloque inferior (`pos.below()`): sólido, no líquido, no Bedrock, y **no bottom slab** (`const Block& below = region.getBlock(pos.below());` si es `SlabBlock` con `SlabBlock::isBottomSlab(belowData)` → `false`).
    - Bloques `pos` y `pos.above()`: no sólidos ni líquidos.
- **`checkSpawnRules(EntityType type, BlockSource& region, const BlockPos& pos, const AABB& bb, int difficulty, float sunFactor, bool fromSpawner, Random& rng)`**:
  - Implementa todas las reglas verificadas de `docs/extraction/mobs-ai.md` §3.3:
    - Base `Mob`: `!region.containsAnySolidBlocking(bb) && !region.containsAnyLiquid(bb)` (salvo `WaterAnimal`/`Guardian`).
    - `Monster`: `difficulty > 0`, `rawBrightness < 8` (combinando `blockLight` y `skyLight * sunFactor` para respetar día/noche real), y `skyLight <= (rng.nextInt(32))` (salvo `Blaze`, `Guardian`, `Silverfish`, `PigZombie`, `LavaSlime`, `Ghast` que tienen sus reglas propias).
    - `Animal`: superficie iluminada (`sunFactor >= 0.45f`), sobre `GrassBlock` (o `Mycelium` para `MushroomCow`, `Sand` para `Rabbit` en desierto, `Snow`/`Ice` para `PolarBear`).
    - `Squid`: `pos.y <= seaLevel && pos.y > seaLevel - 20`.
    - `Bat`: `pos.y < seaLevel && rawBrightness <= (rng.nextInt(4))`.
    - `Slime`: `difficulty > 0` y (`SwampBiome` con `50 < y < 70` y fase lunar, O **Slime Chunk** determinista `(cx, cz)` con `y < 40`).
    - `LavaSlime` / `PigZombie`: `difficulty > 0`, sin colisión sólida.
    - `Ghast`: `difficulty > 0 && rng.nextInt(20) == 0`.
- **`tickSpawnerForWorld(...)`**:
  1. Cuenta mobs actuales por `(categoryID, isSurface)` en torno al jugador (clasificando superficie si `region.canSeeSky(mobPos)`).
  2. Elige posición en anillo interior `24..54m` (y opcionalmente exterior `54..chunkRadius*16` cuando hay chunks cargados), rechaza bottom slabs, intenta `_spawnMobCluster(..., isSurface=true)` y luego desciende con `region.findNextSpawnBlockUnder(pos)` intentando `_spawnMobCluster(..., isSurface=false)` para cuevas.
  3. Dentro de `_spawnMobCluster`, consulta `region.getBiome(pos).getMobs(category)` y selecciona ponderadamente (`WeighedRandom`) una entrada `MobSpawnerData` soportada por el registro de mobs activos (aplicando `MobSpawnUtils::spawnZombie` cuando proceda), y genera un grupo de `minCount..maxCount` mobs respetando `popCapAllows`, `isSpawnPositionOk` y `checkSpawnRules`.
- **Integración en `MobManager::trySpawnMobs`**: delega directamente en `Spawner::tickForMobManager(...)` (eliminando el hardcode de 12 pasivos / 10 hostiles y conectando el spawning real por bioma, superficie y cuevas; además permite que `Spider` y `PigZombie` en Nether spawneen naturalmente según el bioma!).

---

## 6. Actualización de `handheld/src/CMakeLists.txt`

Añadir los nuevos archivos `.h`/`.cpp` en el bloque común (fuera de `if(USEGUI)` para mantener compatibilidad con `--console`/headless):
- `common/world/entity/data/EntityDefinitionRegistry.{h,cpp}`
- `common/world/level/storage/loot/LootTable.{h,cpp}`
- `common/world/level/storage/loot/LootTableManager.{h,cpp}`
- `common/world/entity/ai/goal/Goal.h`
- `common/world/entity/ai/goal/GoalSelector.{h,cpp}`
- `common/world/entity/ai/goal/MobAIContext.h`
- `common/world/entity/ai/goal/CoreGoals.{h,cpp}`
- `common/world/entity/ai/goal/TargetGoals.{h,cpp}`
- `common/world/entity/ai/goal/SpecialMobGoals.{h,cpp}`
- `common/world/entity/ai/goal/GoalFactory.{h,cpp}`
- `common/world/entity/ai/navigation/PathNavigation.{h,cpp}`
- `common/world/entity/ai/navigation/WallClimberPathNavigation.{h,cpp}`
- `common/world/entity/ai/navigation/WaterBoundPathNavigation.{h,cpp}`
- `common/world/level/MobSpawnInfo.h`
- `common/world/level/Spawner.{h,cpp}`

---

## 7. Checklist de Verificación Obligatoria para 3A (Regla #33 / #34)

Antes de reportar 3A terminada a `@investigador`:
1. Confirmar que los 70 JSON de `behavior_packs/vanilla/entities/` y los 49 de `loot_tables/entities/` se cargan sin errores ni crashes (log de conteo al arrancar).
2. `cmake --build build -j$(nproc)` → exit `0`.
3. **Test A**: `(cd build && timeout 6s ./minecraftpe)` → exit `124` (sin `SIGSEGV`/`SIGABRT`/asserts).
4. **Test B**: `(cd build && timeout 45s ./minecraftpe --bench-chunks --bench-world worlds/_smoke_test --bench-seed 12345 --bench-frames 30) && rm -rf build/worlds/_smoke_test` → exit `0`, y confirmar que **desapareció** `TileEntityType 2/5 is missing a mapping!`.
