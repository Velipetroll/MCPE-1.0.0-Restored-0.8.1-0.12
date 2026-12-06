# Fase 2A — Integración 1:1 de Ítems, `SeedItemComponent`, `BlockItem`, `Potion` (37) e Inicialización Completa

> **Fuentes verificadas 1:1 (cero aproximaciones):**
> - `docs/extraction/items.md` (extracción completa de `reference/1.0.2.1/libminecraftpe.so`)
> - Desensamblados adicionales verificados en `reference/1.0.2.1/libminecraftpe.so`:
>   - `SeedItemComponent::init` (`0x00c4d399`), `SeedItemComponent::useOn` (`0x00c4d6cd`)
>   - `ShearsItem::canDestroySpecial` (`0x00c39195`), `getEnchantSlot` (`0x00c391b5`), `getDestroySpeed` (`0x00c391b9`), `mineBlock` (`0x00c39251`)
>   - `ShovelItem::ShovelItem` (`0x00c4d768`), `PickaxeItem::PickaxeItem` (`0x00c4b18c`), `HatchetItem::HatchetItem` (`0x00c0c704`)
>   - `MobEffectInstance::getSplashDuration` (`0x00abe96f`), `getLingerDuration` (`0x00abe98b`), `getSplashEffect` (`0x00abe9a5`)
>   - `Potion::initPotions` (`0x00bbf67d`), `Potion::addPotion` (`0x00bbf20d`)
> - Datos oficiales en repo: `assets/behavior_packs/vanilla/items.json`, `assets/resource_packs/vanilla/items_client.json`, `assets/resource_packs/vanilla/items_offsets_client.json`, `assets/resource_packs/vanilla/textures/item_texture.json`.

---

## Objetivo de la Sub-fase 2A

Migrar el sistema de ítems de `retry` desde los 93 stubs genéricos en `CraftingRecipes.cpp` a la jerarquía real 1:1 de MCPE 1.0.2.1:
1. `MobEffectInstance` helpers de pociones (splash ×0.75, lingering ×0.25, tipped arrow ×0.125) + catálogo completo de **37 `Potion`** (`0..36`).
2. `SeedItemComponent` funcional (`crop_result` + `plant_at`) conectado a `Item::initServer()` y `Item::useOn()`.
3. Jerarquía completa de `BlockItem` (**8 subclases** + `WoodSlabBlock::Item`) y activación de `Item::addBlockItems()`.
4. Todas las subclases de `Item` y activación completa de los **182 ítems vanilla** en `Item::registerItems()`.
5. Activación segura (null-safe para headless/console) de `Item::initClientData()` (incluyendo carga de `item_texture.json`, `items_client.json`, `items_offsets_client.json`) y `Item::initCreativeItems()`.
6. Limpieza de stubs duplicados en `CraftingRecipes.cpp` (preservando intactos los nombres/sprites de UI y recetas) y conexión en `renderer.cpp` (`evaluateBlockMining`, bebidas de `PotionItem`, plantado de semillas y aplicación de efectos de `ThrownPotion`).

**Criterio de salida**: `cmake --build build -j$(nproc)` verde sin errores ni warnings nuevos críticos, tanto en build GUI (`USEGUI=ON`) como compatible con `--console`.

---

## Paso 1: `MobEffectInstance` + Catálogo de 37 `Potion`

### 1.1 `handheld/src/common/world/effect/MobEffectInstance.{h,cpp}`
Añadir los métodos verificados en `0x00abe96f..0x00abe9db` y `0x00bcf196`:
```cpp
int getSplashDuration() const;   // static_cast<int>(static_cast<float>(mDuration) * 0.75f)
int getLingerDuration() const;   // static_cast<int>(static_cast<double>(mDuration) * 0.25)
int getArrowDuration() const;    // static_cast<int>(static_cast<float>(mDuration) * 0.125f)
MobEffectInstance getSplashEffect() const; // MobEffectInstance(mId, getSplashDuration(), mAmplifier, mAmbient, mEffectVisible)
MobEffectInstance getLingerEffect() const; // MobEffectInstance(mId, getLingerDuration(), mAmplifier, mAmbient, mEffectVisible)
MobEffectInstance getArrowEffect() const;  // MobEffectInstance(mId, getArrowDuration(), mAmplifier, mAmbient, mEffectVisible)
```
*(Nota: para efectos instantáneos `mId == 6` (HEAL) o `mId == 7` (HARM) donde `mDuration == 1`, conservar duración `1` en `getSplashEffect()`/`getLingerEffect()`/`getArrowEffect()` para que `tick()` o la aplicación inmediata los reconozca como válidos).*

### 1.2 Crear `handheld/src/common/world/item/alchemy/Potion.{h,cpp}`
Clase `Potion` 1:1 con MCPE 1.0.2.1 (`Potion::initPotions()` `0x00bbf67d`):
- `enum class PotionType { Normal = 0, Regular = 0, Splash = 1, Lingering = 2 };`
- Miembros privados: `int mId`, `std::string mName`, `std::string mPrefix`, `MobEffectInstance mEffect`.
- Estáticos públicos (`static std::shared_ptr<const Potion>`):
  - `Water`, `Mundane`, `LongMundane`, `Thick`, `Awkward`, `Nightvision`, `LongNightvision`, `Invisibility`, `LongInvisibility`, `Leaping`, `LongLeaping`, `StrongLeaping`, `FireResistance`, `LongFireResistance`, `Swiftness`, `LongSwiftness`, `StrongSwiftness`, `Slowness`, `LongSlowness`, `WaterBreathing`, `LongWaterBreathing`, `Healing`, `StrongHealing`, `Harming`, `StrongHarming`, `Poison`, `LongPoison`, `StrongPoison`, `Regeneration`, `LongRegeneration`, `StrongRegeneration`, `Strength`, `LongStrength`, `StrongStrength`, `Weakness`, `LongWeakness`, `Wither`.
- `static std::shared_ptr<const Potion> mPotions[37];` y `static int mLastId;`
- API pública:
  - `static void initPotions();` (idempotente: si `mLastId > 0` retorna; llama `MobEffect::initEffects()` primero por seguridad)
  - `static void shutdownPotions();`
  - `static void addPotion(std::shared_ptr<const Potion> potion);`
  - `static std::shared_ptr<const Potion> getPotion(int id);` (retorna `nullptr` si `< 0 || >= mLastId`)
  - `static std::shared_ptr<const Potion> getBasePotion(int id);`
  - `static int getPotionCount();` (retorna `mLastId` == `37`)
  - `int getPotionId() const`
  - `const MobEffectInstance& getMobEffect() const`
  - `int getMobEffectId() const` (`mEffect.getId()`)
  - `const std::string& getDescriptionId() const` (`mName`)
  - `const std::string& getPrefix() const` (`mPrefix`)
  - `std::string getName(PotionType type = PotionType::Normal) const`
  - `void appendFormattedPotionText(std::string& out, PotionType type, float durationScale = 1.0f) const`
  - `static std::string effectDurationToString(PotionType type, float scale, const MobEffectInstance& inst)`
  - `static std::string effectPotencyToString(const MobEffectInstance& inst)`

**Tabla exacta de registro en `Potion::initPotions()` (IDs `0..36`):**

| ID | Estático | `mName` (prefix/key) | `MobEffect` ID | Duración (ticks) | Amplifier |
|---:|---|---|---:|---:|---:|
| 0 | `Water` | `"water"` | `0` (NO_EFFECT) | 0 | 0 |
| 1 | `Mundane` | `"mundane"` | `0` | 0 | 0 |
| 2 | `LongMundane` | `"mundane.extended"` | `0` | 0 | 0 |
| 3 | `Thick` | `"thick"` | `0` | 0 | 0 |
| 4 | `Awkward` | `"awkward"` | `0` | 0 | 0 |
| 5 | `Nightvision` | `"nightVision"` | `MobEffect::NIGHT_VISION` (16) | `3600` | `0` |
| 6 | `LongNightvision` | `"nightVision"` | `16` | `9600` | `0` |
| 7 | `Invisibility` | `"invisibility"` | `MobEffect::INVISIBILITY` (14) | `3600` | `0` |
| 8 | `LongInvisibility` | `"invisibility"` | `14` | `9600` | `0` |
| 9 | `Leaping` | `"jump"` | `MobEffect::JUMP` (8) | `3600` | `0` |
| 10 | `LongLeaping` | `"jump"` | `8` | `9600` | `0` |
| 11 | `StrongLeaping` | `"jump"` | `8` | `1800` | `1` |
| 12 | `FireResistance` | `"fireResistance"` | `MobEffect::FIRE_RESISTANCE` (12) | `3600` | `0` |
| 13 | `LongFireResistance` | `"fireResistance"` | `12` | `9600` | `0` |
| 14 | `Swiftness` | `"moveSpeed"` | `MobEffect::MOVEMENT_SPEED` (1) | `3600` | `0` |
| 15 | `LongSwiftness` | `"moveSpeed"` | `1` | `9600` | `0` |
| 16 | `StrongSwiftness` | `"moveSpeed"` | `1` | `1800` | `1` |
| 17 | `Slowness` | `"moveSlowdown"` | `MobEffect::MOVEMENT_SLOWDOWN` (2) | `1800` | `0` |
| 18 | `LongSlowness` | `"moveSlowdown"` | `2` | `4800` | `0` |
| 19 | `WaterBreathing` | `"waterBreathing"` | `MobEffect::WATER_BREATHING` (13) | `3600` | `0` |
| 20 | `LongWaterBreathing` | `"waterBreathing"` | `13` | `9600` | `0` |
| 21 | `Healing` | `"heal"` | `MobEffect::HEAL` (6) | `1` | `0` |
| 22 | `StrongHealing` | `"heal"` | `6` | `1` | `1` |
| 23 | `Harming` | `"harm"` | `MobEffect::HARM` (7) | `1` | `0` |
| 24 | `StrongHarming` | `"harm"` | `7` | `1` | `1` |
| 25 | `Poison` | `"poison"` | `MobEffect::POISON` (19) | `900` | `0` |
| 26 | `LongPoison` | `"poison"` | `19` | `2400` | `0` |
| 27 | `StrongPoison` | `"poison"` | `19` | `450` | `1` |
| 28 | `Regeneration` | `"regeneration"` | `MobEffect::REGENERATION` (10) | `900` | `0` |
| 29 | `LongRegeneration` | `"regeneration"` | `10` | `2400` | `0` |
| 30 | `StrongRegeneration` | `"regeneration"` | `10` | `450` | `1` |
| 31 | `Strength` | `"damageBoost"` | `MobEffect::DAMAGE_BOOST` (5) | `3600` | `0` |
| 32 | `LongStrength` | `"damageBoost"` | `5` | `9600` | `0` |
| 33 | `StrongStrength` | `"damageBoost"` | `5` | `1800` | `1` |
| 34 | `Weakness` | `"weakness"` | `MobEffect::WEAKNESS` (18) | `1800` | `0` |
| 35 | `LongWeakness` | `"weakness"` | `18` | `4800` | `0` |
| 36 | `Wither` | `"wither"` | `MobEffect::WITHER` (20) | `800` | `1` |

---

## Paso 2: `SeedItemComponent`

### 2.1 Crear `handheld/src/common/world/item/SeedItemComponent.{h,cpp}`
Verificado 1:1 en `0x00c4d37d`, `0x00c4d399`, `0x00c4d6cd`:
- Miembros: `Item& mOwner;`, `BlockID mResult = BlockID::AIR;`, `BlockID mTargetLand = BlockID::AIR;`
- `bool init(Json::Value& data)`:
  - Lee `std::string cropName = data["crop_result"].asString("");`
  - Lee `std::string landName = data["plant_at"].asString("");`
  - Resuelve `const Block* crop = Block::lookupByName(cropName, true);` y `const Block* land = Block::lookupByName(landName, true);`
  - Si ambos no son `nullptr`: `mResult = crop->mID; mTargetLand = land->mID; return true;`
  - Si alguno falta: `return false;`
- `bool useOn(ItemInstance& instance, Entity& entity, const BlockPos& pos, FacingID face, const Vec3& clickPos)`:
  - Si `face != Facing::UP || mResult == BlockID::AIR` retorna `false`.
  - `BlockSource& region = entity.getRegion();`
  - `BlockPos above = pos.above();`
  - Si `region.getBlockID(pos) == mTargetLand && region.isEmptyBlock(above)`:
    - `region.setBlockAndData(above, FullBlock(mResult, 0), Block::UPDATE_ALL, &entity);`
    - `entity.useItem(instance);`
    - `return true;`
  - Retorna `false`.

### 2.2 Conectar en `Item.h` y `Item.cpp`
- `Item.h`: descomentar `#include "world/item/SeedItemComponent.h"`, `isSeed()`, `getSeed()`, y `std::unique_ptr<SeedItemComponent> mSeedComponent;`.
- `Item.cpp`:
  - En `Item::initServer(Json::Value& data)` (`L492`): descomentar `mSeedComponent = registerComponent<SeedItemComponent>(*this, data, "seed");`.
  - En `Item::useOn(...)` (`L1934`): si `mSeedComponent && mSeedComponent->useOn(instance, entity, BlockPos(x, y, z), face, Vec3(clickX, clickY, clickZ))` retornar `true`.

---

## Paso 3: Jerarquía `BlockItem` + `Item::addBlockItems()`

Crear los siguientes archivos bajo `handheld/src/common/world/item/` (todos en el target común de `CMakeLists.txt`):

1. **`BlockItem.{h,cpp}`**:
   - `BlockItem(const std::string& name, int id)` → `Item(name, static_cast<short>(id))` y `mBlockId = static_cast<BlockID>(mId);`.
   - `bool isValidAuxValue(int auxValue) const override`: delega a `Block::mBlocks[mBlockId]->isValidAuxValue(auxValue)` si existe.
   - `BlockShape getBlockShape() const override`: delega a `Block::mBlocks[mBlockId]->getRenderShape()`.
   - `std::string buildDescriptionName(const ItemInstance& instance) const override`: si `Block::mBlocks[mBlockId]` existe, llama `block->buildDescriptionName(static_cast<DataID>(instance.getAuxValue()))`, si no `Item::buildDescriptionName(instance)`.
   - `bool useOn(ItemInstance& instance, Entity& entity, int x, int y, int z, FacingID face, float clickX, float clickY, float clickZ) override`:
     - Obtiene `BlockSource& region = entity.getRegion()` y `const Block* block = Block::mBlocks[mBlockId]`.
     - Si `!block || instance.isEmptyStack()` retorna `false`.
     - Calcula posición destino: si el bloque en `(x,y,z)` no es `canBeBuiltOver(region, pos)`, desplaza por `Facing::STEP_X/Y/Z[face]`.
     - Valida `block->mayPlace(region, placePos, face)` (o `mayPlace(region, placePos)`).
     - Obtiene `DataID data = static_cast<DataID>(block->getPlacementDataValue(entity, placePos, face, Vec3(clickX, clickY, clickZ), getLevelDataForAuxValue(instance.getAuxValue())))`.
     - Verifica `region.isUnobstructedByEntities(aabb)` si el bloque tiene colisión.
     - Llama `region.setBlockAndData(placePos, FullBlock(mBlockId, data), Block::UPDATE_ALL, &entity)` y `entity.useItem(instance)`.
     - Retorna `true`.

2. **`AuxDataBlockItem.{h,cpp}`** (hereda de `BlockItem`):
   - `AuxDataBlockItem(const std::string& name, int id, const Block* parentBlock)`: llama `setStackedByData(true);` y guarda `mParentBlock = parentBlock;`.
   - `int getLevelDataForAuxValue(int auxValue) const override { return auxValue; }`
   - `std::string buildDescriptionName(const ItemInstance& instance) const override`: delega a `mParentBlock->buildDescriptionName(static_cast<DataID>(instance.getAuxValue()))`.

3. **`ClothBlockItem.{h,cpp}`** (hereda de `AuxDataBlockItem` o `BlockItem`):
   - `ClothBlockItem(const std::string& name, int id, const Block* block)` (`setStackedByData(true)`).
   - `int getLevelDataForAuxValue(int auxValue) const override`: retorna `ClothBlock::getBlockDataForItemAuxValue(auxValue)` (`15 - (auxValue & 15)`).
   - `std::string buildDescriptionName(const ItemInstance& instance) const override`: `I18n::get(mDescriptionId + "." + DyePowderItem::COLOR_DESCS[ClothBlock::getBlockDataForItemAuxValue(instance.getAuxValue()) & 15] + ".name")`.

4. **`StoneSlabBlockItem.{h,cpp}`** (hereda de `AuxDataBlockItem`):
   - `StoneSlabBlockItem(const std::string& name, int id)`: pasa `Block::mBlocks[id + 256]` al padre.
   - `useOn(...)`: si se hace clic sobre una media losa del mismo tipo (`Block::mStoneSlab` → `Block::mDoubleStoneSlab`, `Block::mStoneSlab2` → `Block::mDoubleStoneSlab2`) en cara `UP` (losa inferior) o `DOWN` (losa superior), verifica `isUnobstructedByEntities` y fusiona en doble losa + `entity.useItem(instance)`; si no, delega a `BlockItem::useOn(...)`.

5. **`WoodSlabBlock::Item`** (`handheld/src/common/world/level/block/WoodSlabBlock.{h,cpp}`):
   - Descomentar `#include "world/item/AuxDataBlockItem.h"`, la clase `WoodSlabBlock::Item`, y su implementación en `WoodSlabBlock.cpp` (`L17-54`).
   - *(Nota sobre `L45`: `region.getLevel().broadcastSoundEvent(...)` está comentado en `Level.h:339`; o bien activar `Level::broadcastSoundEvent` despachando a `mListeners->levelSoundEvent(...)` en `Level.{h,cpp}`, o dejar la línea de sonido comentada hasta 2B/2C — activar `Level::broadcastSoundEvent` en `Level.{h,cpp}` es limpio y útil para todas las subclases).*

6. **`SaplingBlockItem.{h,cpp}`** (hereda de `AuxDataBlockItem`):
   - `SaplingBlockItem(const std::string& name, int id)` → `AuxDataBlockItem(name, id, Block::mSapling)`.

7. **`LeafBlockItem.{h,cpp}`** (hereda de `AuxDataBlockItem`):
   - `LeafBlockItem(const std::string& name, int id, const Block* parentBlock)` → `AuxDataBlockItem(name, id, parentBlock)`.
   - `int getLevelDataForAuxValue(int auxValue) const override`: retorna `auxValue | 4` (`0x00c3bc8f`, bit de persistencia no-decay).

8. **`WaterlilyBlockItem.{h,cpp}`** (hereda de `BlockItem`):
   - `WaterLilyBlockItem(const std::string& name, int id)` → `BlockItem(name, id)`.
   - `bool isLiquidClipItem(int auxValue) const override { return true; }` (`0x00c3c34f`).
   - `bool useOn(...) override`: si el bloque clicado tiene `MaterialType::Water` (y `data == 0`) y `pos.above()` es aire, coloca `Block::mWaterlily` en `pos.above()`, llama `entity.useItem(instance)` y retorna `true`.

9. **`TopSnowBlockItem.{h,cpp}`** (hereda de `BlockItem`):
   - `TopSnowBlockItem(const std::string& name, int id)` → `BlockItem(name, id)`.
   - `bool useOn(...) override`: si el bloque clicado es `Block::mTopSnow` y su altura `TopSnowBlock::dataIDToHeight(data) < TopSnowBlock::MAX_HEIGHT` (`7`), incrementa en 1 capa verificando `isUnobstructedByEntities` y llama `entity.useItem(instance)`; si no, delega a `BlockItem::useOn(...)`.

10. **Activar `Item::addBlockItems()` en `Item.cpp:1136-1200`**:
    - Descomentar todos los 40 registros especializados + el bucle `for (int i = 1; i < 256; i++)`.
    - Hacerla idempotente (verificar `if (Item::mItems[Block::mStone->mID] != nullptr) return;` al inicio).

---

## Paso 4: Subclases de `Item` y Activación de `Item::registerItems()` (182 ítems)

### 4.1 Constantes `EnchantSlot` compartidas
Definir un header ligero `handheld/src/common/world/item/ItemEnums.h` (o directamente en sus headers respectivos) con los valores exactos verificados del binario (`docs/extraction/items.md` §2.4):
```cpp
enum class ArmorSlot : int {
    Head = 0,
    Torso = 1,
    Legs = 2,
    Feet = 3,
    _count = 4
};

enum class MinecartType : int {
    Rideable = 0,
    Chest = 1,
    Furnace = 2,
    TNT = 3,
    Hopper = 4
};

namespace EnchantSlot {
    static constexpr int NONE          = 0x0000;
    static constexpr int ArmorHead     = 0x0001;
    static constexpr int ArmorTorso    = 0x0002;
    static constexpr int ArmorLegs     = 0x0004;
    static constexpr int ArmorFeet     = 0x0008;
    static constexpr int Sword         = 0x0010;
    static constexpr int Bow           = 0x0020;
    static constexpr int Hoe           = 0x0040;
    static constexpr int Shears        = 0x0080;
    static constexpr int FlintAndSteel = 0x0100;
    static constexpr int Axe           = 0x0200;
    static constexpr int Pickaxe       = 0x0400;
    static constexpr int Shovel        = 0x0800;
    static constexpr int FishingRod    = 0x1000;
    static constexpr int CarrotStick   = 0x2000;
    static constexpr int Elytra        = 0x4000;
    static constexpr int All           = 0x7FFF;
}
```
*(Nota: `SkullItem.h` define `enum class SkullType : int { SKELETON = 0, WITHER = 1, ZOMBIE = 2, CHAR = 3, CREEPER = 4, DRAGON = 5, _count = 6 };`, compatible 1:1 con `SkullBlockEntity::SkullType` que se unificará en 2C).*

### 4.2 Subclases de Herramientas, Armas y Armaduras (`handheld/src/common/world/item/`)

1. **`DiggerItem.{h,cpp}`**:
   - Miembros: `float mSpeed`, `std::vector<const Block*> mBlocks`, `int mAttackDamage`, `const Item::Tier& mTier`.
   - Ctor: `DiggerItem(const std::string& name, int id, int attackDamage, const Tier& tier, const std::vector<const Block*>& blocks)`:
     - `setMaxStackSize(1)`, `setMaxDamage(tier.getUses())`, `setHandEquipped()`, `mSpeed = tier.getSpeed()`, `mAttackDamage = attackDamage + tier.getAttackDamageBonus()`.
   - `getDestroySpeed(ItemInstance* inst, const Block* block)`: si `block` está en `mBlocks`, retorna `mSpeed + destroySpeedBonus(inst)`; si no, `1.0f`.
   - `getAttackDamage()`: retorna `mAttackDamage`.
   - `isHandEquipped() const`: `true`.
   - `getEnchantValue() const`: `mTier.getEnchantmentValue()`.
   - `isValidRepairItem(source, repairItem)`: compara con `mTier.getTierItem()`.
   - `hurtEnemy(inst, mob, attacker)`: `if (inst) inst->hurtAndBreak(2, attacker);`.
   - `mineBlock(inst, blockId, x, y, z, owner)`: si `Block::mBlocks[blockId] && Block::mBlocks[blockId]->getDestroySpeed() != 0.0f`, llama `inst->hurtAndBreak(1, owner);`.

2. **`ShovelItem.{h,cpp}`** (hereda `DiggerItem`):
   - `ShovelItem(const std::string& name, int id, const Tier& tier)`: `attackDamage = 1` (`1 + tier.mDamage`).
   - Lista exacta de **12 bloques** (`0x00c4d768`):
     `{ Block::mGrass, Block::mDirt, Block::mSand, Block::mGravel, Block::mTopSnow, Block::mSnow, Block::mClay, Block::mFarmland, Block::mMycelium, Block::mPodzol, Block::mSoulSand, Block::mGrassPathBlock }`.
   - `canDestroySpecial(const Block* block) const`: `block && block->hasProperty(BlockProperty::Snow)`.
   - `getEnchantSlot() const`: `EnchantSlot::Shovel` (`0x800`).
   - `useOn(...)`: si `face != Facing::DOWN`, el bloque es `Block::mGrass` y `pos.above()` es aire → reemplaza con `Block::mGrassPathBlock`, `instance.hurtAndBreak(1, &entity)`, retorna `true`.

3. **`PickaxeItem.{h,cpp}`** (hereda `DiggerItem`):
   - `PickaxeItem(const std::string& name, int id, const Tier& tier)`: `attackDamage = 2` (`2 + tier.mDamage`).
   - Lista exacta de **22 bloques** (`0x00c4b18c`):
     `{ Block::mCobblestone, Block::mDoubleStoneSlab, Block::mStoneSlab, Block::mStone, Block::mSandStone, Block::mMossyCobblestone, Block::mIronOre, Block::mIronBlock, Block::mCoalOre, Block::mGoldBlock, Block::mGoldOre, Block::mDiamondOre, Block::mDiamondBlock, Block::mIce, Block::mLapisOre, Block::mLapisBlock, Block::mRedStoneOre, Block::mLitRedStoneOre, Block::mRail, Block::mDetectorRail, Block::mGoldenRail, Block::mActivatorRail }`.
   - `canDestroySpecial(const Block* block) const` (`0x00c4bd09`):
     - `mObsidian`, `mGlowingObsidian`: `mTier.getLevel() >= 3`
     - `mDiamondBlock`, `mDiamondOre`, `mEmeraldBlock`, `mEmeraldOre`, `mGoldBlock`, `mGoldOre`, `mRedStoneOre`, `mLitRedStoneOre`: `mTier.getLevel() >= 2`
     - `mIronBlock`, `mIronOre`, `mLapisBlock`, `mLapisOre`: `mTier.getLevel() >= 1`
     - `block->getMaterial().isType(MaterialType::Stone) || block->getMaterial().isType(MaterialType::Metal)`: `true`.
   - `getDestroySpeed(inst, block)` (`0x00c4be51`): si `block && (mat.isType(MaterialType::Metal) || mat.isType(MaterialType::Stone))` retorna `mSpeed + destroySpeedBonus(inst)`; si no, `DiggerItem::getDestroySpeed(inst, block)`.
   - `getEnchantSlot() const`: `EnchantSlot::Pickaxe` (`0x400`).

4. **`HatchetItem.{h,cpp}`** (hereda `DiggerItem`):
   - `HatchetItem(const std::string& name, int id, const Tier& tier)`: `attackDamage = 3` (`3 + tier.mDamage`).
   - Lista exacta de **13 bloques** (`0x00c0c704`):
     `{ Block::mWoodPlanks, Block::mBookshelf, Block::mLog, Block::mLog2, Block::mChest, Block::mDoubleWoodenSlab, Block::mWoodenSlab, Block::mPumpkin, Block::mLitPumpkin, Block::mMelon, Block::mLadder, Block::mWoodButton, Block::mWoodPressurePlate }`.
   - `getDestroySpeed(inst, block)` (`0x00c0ccc9`): si `block && (mat.isType(MaterialType::Wood) || mat.isType(MaterialType::Plant) || mat.isType(MaterialType::ReplaceablePlant))` retorna `mSpeed + destroySpeedBonus(inst)`; si no, `DiggerItem::getDestroySpeed(inst, block)`.
   - `getEnchantSlot() const`: `EnchantSlot::Axe` (`0x200`).

5. **`WeaponItem.{h,cpp}`**:
   - `WeaponItem(const std::string& name, int id, const Tier& tier)`: `setMaxStackSize(1)`, `setMaxDamage(tier.getUses())`, `setHandEquipped()`, `setMaxUseDuration(72000)`, `mDamage = 4 + tier.getAttackDamageBonus()`.
   - `getAttackDamage()`: `mDamage`.
   - `getDestroySpeed(inst, block)`: `15.0f` si `block == Block::mWeb`, `1.5f` si `mat` es `Plant`/`ReplaceablePlant`/`Coral`/`Leaves`/`Vegetable`, else `1.0f`.
   - `canDestroySpecial(block)`: `block == Block::mWeb`.
   - `canDestroyInCreative() const`: `false`.
   - `hurtEnemy(inst, mob, attacker)`: `if (inst) inst->hurtAndBreak(1, attacker);`.
   - `mineBlock(inst, blockId, x, y, z, owner)`: si `Block::mBlocks[blockId] && Block::mBlocks[blockId]->getDestroySpeed() != 0.0f` → `inst->hurtAndBreak(2, owner);`.
   - `getEnchantSlot() const`: `EnchantSlot::Sword` (`0x10`), `getEnchantValue() const`: `mTier.getEnchantmentValue()`, `isValidRepairItem`: `mTier.getTierItem()`.

6. **`HoeItem.{h,cpp}`**:
   - `HoeItem(const std::string& name, int id, const Tier& tier)`: `setMaxStackSize(1)`, `setMaxDamage(tier.getUses())`, `setHandEquipped()`.
   - `getEnchantSlot() const`: `EnchantSlot::Hoe` (`0x40`), `getEnchantValue() const`: `mTier.getEnchantmentValue()`.
   - `useOn(...)`: si `face != Facing::DOWN`, `pos.above()` es aire y bloque es `mGrass`, `mDirt` o `mGrassPathBlock` → coloca `Block::mFarmland`, `instance.hurtAndBreak(1, &entity)`, retorna `true`.

7. **`ShearsItem.{h,cpp}`** (100% verificado en `0x00c39194..0x00c392f4`):
   - `ShearsItem(const std::string& name, int id)`: `setMaxStackSize(1)`, `setMaxDamage(238)`.
   - `canDestroySpecial(const Block* block) const`: `block && block->mID == Block::mWeb->mID`.
   - `getEnchantSlot() const`: `EnchantSlot::Shears` (`0x80`).
   - `getDestroySpeed(ItemInstance* inst, const Block* block)`:
     - `float bonus = destroySpeedBonus(inst);`
     - Si `block && (block->mID == Block::mWeb->mID || block->hasProperty(BlockProperty::Leaf))` → `15.0f + bonus`.
     - Si `block && block->mID == Block::mWool->mID` → `5.0f + bonus`.
     - Else → `1.0f`.
   - `mineBlock(ItemInstance* inst, BlockID blockId, int x, int y, int z, Entity* owner)`:
     - Si `blockId.hasProperty(BlockProperty::Leaf) || blockId == Block::mWeb->mID || blockId == Block::mTallgrass->mID || blockId == Block::mDoublePlant->mID || blockId == Block::mVine->mID`: `inst->hurtAndBreak(1, owner); return true;`
     - Else: `return Item::mineBlock(inst, blockId, x, y, z, owner);`.

8. **`FlintAndSteelItem.{h,cpp}`**:
   - `FlintAndSteelItem(const std::string& name, int id)`: `setMaxStackSize(1)`, `setMaxDamage(64)`.
   - `getEnchantSlot() const`: `EnchantSlot::FlintAndSteel` (`0x100`).
   - `useOn(...)`: calcula `placePos = pos.relative(face)`; si `region.getBlockID(placePos) == BlockID::AIR`: si `region.getBlockID(pos) == Block::mObsidian->mID` intentar `PortalBlock::trySpawnPortal(region, placePos)`; si no se creó portal, colocar `Block::mFire` en `placePos`; llamar `instance.hurtAndBreak(1, &entity)`; retornar `true`.

9. **`ArmorItem.{h,cpp}`**:
   - `class ArmorMaterial`: `mDurabilityMultiplier`, `mDefense[4]`, `mEnchantValue`; `getHealthForSlot(ArmorSlot)` = `mDurabilityMultiplier * mHealthPerSlot[enum_cast(slot)]`; `getDefenseForSlot(ArmorSlot)` = `mDefense[enum_cast(slot)]`.
   - `static const int mHealthPerSlot[4];` → `{ 11, 16, 15, 13 }`.
   - `static const int TIER_ELYTRA = 5;`
   - `static const ArmorMaterial CLOTH` (`5, {1,3,2,1}, 15`), `CHAIN` (`15, {2,5,4,1}, 12`), `IRON` (`15, {2,6,5,2}, 9`), `GOLD` (`7, {2,5,3,1}, 25`), `DIAMOND` (`33, {3,8,6,3}, 10`), `ELYTRA` (`27, {0,0,0,0}, 0`).
   - Ctor: `ArmorItem(const std::string& name, int id, const ArmorMaterial& armorType, int modelIndex, ArmorSlot slot)`: `setMaxStackSize(1)`, `setMaxDamage(armorType.getHealthForSlot(slot))`, `mDefense = armorType.getDefenseForSlot(slot)`.
   - `isArmor() const override { return true; }`
   - `getDamageChance(int unbreaking) const override`: si `this == Item::mElytra` retorna `Item::getDamageChance(unbreaking)` (`100/(u+1)`), si no `60 + 40 / (unbreaking + 1)`.
   - `getEnchantSlot() const override`: si `this == Item::mElytra` → `EnchantSlot::Elytra (0x4000)`; si no `1 << enum_cast(mSlot)` (`Head=1, Torso=2, Legs=4, Feet=8`).
   - `getEnchantValue() const override`: `mArmorType.getEnchantValue()`.
   - `isValidRepairItem(...)`: compara contra `getTierItem()` (`CLOTH`/`ELYTRA`→`mLeather`, `CHAIN`/`IRON`→`mIronIngot`, `GOLD`→`mGoldIngot`, `DIAMOND`→`mDiamond`).
   - `static bool isElytra(const ItemInstance& inst)`, `static bool isElytraBroken(int damage)` (`damage >= 431`), `static bool isFlyEnabled(const ItemInstance& inst)` (`isElytra(inst) && !isElytraBroken(inst.getDamageValue())`), `static ArmorSlot getSlotForItem(const ItemInstance& item)`.
   - `Color getColor(const ItemInstance& instance) const override`: lee NBT `"customColor"` si existe (canales RGB / `255.0f`), si no color cuero default (`0xA06540` para `CLOTH`, `Color::WHITE` resto).
   - `getIcon(int auxValue, int frame, bool inInventoryPane) const override`: si `this == Item::mElytra && isElytraBroken(auxValue)` retorna icono índice `1` de `"elytra"` (si `mItemTextureAtlas` no es null); si no, `Item::getIcon(...)`.

10. **`HorseArmorItem.{h,cpp}`**:
    - `enum class HorseArmorTier : int { TIER_NONE = 0, TIER_LEATHER = 1, TIER_IRON = 2, TIER_GOLD = 3, TIER_DIAMOND = 4 };`
    - `static const int mHealthPerTier[5];` → `{ 0, 3, 5, 7, 11 }`.
    - Ctor: `HorseArmorItem(const std::string& name, int id, int modelIndex, HorseArmorTier tier)` (`setMaxStackSize(1)`).
    - `getTier()`, `getDefense()` (`mHealthPerTier[enum_cast(mTier)]`), `getColor(const ItemInstance&)` (lee `"customColor"` en NBT para `TIER_LEATHER`).

### 4.3 Subclases de Distancia, Proyectiles y Pociones (`handheld/src/common/world/item/`)

11. **`BowItem.{h,cpp}`**:
    - `BowItem(const std::string& name, int id)`: `setMaxStackSize(1)`, `setMaxDamage(384)`, `setUseAnimation(UseAnimation::Bow)`, `setMaxUseDuration(72000)`.
    - `getEnchantSlot() const`: `EnchantSlot::Bow` (`0x20`), `getEnchantValue() const`: `1`.
    - `getAnimationFrameFor(Mob& holder) const` (curva `f = timeUsed * 0.05f; f = (f*f + 2*f) / 3.0f`: `0`, `1` si `>0`, `2` si `>=0.65`, `3` si `>=0.90`).
    - `setIcon` / `getIcon`: soporta `bow_standby` (frame 0) y `bow_pulling[0..2]` (frames 1..3) con null-guard de `mItemTextureAtlas`.

12. **`ArrowItem.{h,cpp}`**:
    - `ArrowItem(const std::string& name, int id)`: `setStackedByData(true)`.
    - `isValidAuxValue(int auxValue) const override`: `auxValue == 0 || (auxValue > 0 && Potion::getPotion(auxValue - 1) != nullptr)`.
    - `std::shared_ptr<const Potion> getPotion(int auxValue) const`: `auxValue > 0 ? Potion::getPotion(auxValue - 1) : nullptr`.
    - `appendFormattedHovertext(...)`: si `aux > 0`, usa `potion->appendFormattedPotionText(hovertext, Potion::PotionType::Normal, 0.125f)`.

13. **Lanzables (`SnowballItem.{h,cpp}`, `EggItem.{h,cpp}`, `EnderpearlItem.{h,cpp}`, `ExperiencePotionItem.{h,cpp}`, `EnderEyeItem.{h,cpp}`, `FireChargeItem.{h,cpp}`)**:
    - `SnowballItem`: `setMaxStackSize(16)`, `isThrowable() = true`.
    - `EggItem`: `setMaxStackSize(16)`, `isThrowable() = true`.
    - `EnderpearlItem`: `setMaxStackSize(16)`, `isThrowable() = true`, `getCooldownType() = CooldownType::EnderPearl`, `getCooldownTime() = 20`.
    - `ExperiencePotionItem`: `setMaxStackSize(64)`, `isThrowable() = true`, `isGlint() = true`.
    - `EnderEyeItem`: `setMaxStackSize(64)`, `isThrowable() = true`.
    - `FireChargeItem`: `setMaxStackSize(64)`, `useOn(...)`: enciende aire con `Block::mFire` (o `PortalBlock::trySpawnPortal` en `mObsidian`), consume 1 vía `entity.useItem(instance)` y emite `LevelEvent::SoundGhastFireball` (`1008`).

14. **`FishingRodItem.{h,cpp}`**:
    - `FishingRodItem(const std::string& name, int id)`: `setMaxStackSize(1)`, **`setMaxDamage(384)`**, `setHandEquipped()`, `setIsMirroredArt(true)`.
    - `requiresInteract() const`: `true`, `getInteractText(const Player&) const`: `"action.interact.fishing"`.
    - `getEnchantSlot() const`: `EnchantSlot::FishingRod` (`0x1000`), `getEnchantValue() const`: `1`.

15. **`PotionItem.{h,cpp}`**, **`SplashPotionItem.{h,cpp}`**, **`LingeringPotionItem.{h,cpp}`**, **`BottleItem.{h,cpp}`**:
    - `PotionItem`: `setMaxStackSize(1)`, `setStackedByData(true)`, `setUseAnimation(UseAnimation::Drink)`, `setMaxUseDuration(32)`.
      - `uniqueAuxValues() const override { return true; }`
      - `isValidAuxValue(int aux) const override { return Potion::getPotion(aux) != nullptr; }`
      - `isGlint(const ItemInstance* inst) const override`: `true` si `inst && Potion::getPotion(inst->getAuxValue()) && Potion::getPotion(inst->getAuxValue())->getMobEffectId() != 0` (o `Item::isGlint(inst)`).
      - `use(ItemInstance& inst, Player& player) override`: `player.startUsingItem(inst, getMaxUseDuration()); return inst;`.
      - `useTimeDepleted(ItemInstance* inoutInstance, Level* level, Player* player) override`:
        - Obtiene `auto pot = Potion::getPotion(inoutInstance->getAuxValue());`
        - Si `pot && pot->getMobEffectId() != 0`:
          - Si es `HEAL` (6): `player->heal(4 << pot->getMobEffect().getAmplifier());`
          - Si es `HARM` (7): `EntityDamageSource src(EntityDamageCause::Magic); player->hurt(src, 6 << pot->getMobEffect().getAmplifier(), false, false);`
          - Else: `player->addEffect(pot->getMobEffect());`
        - En survival (`!player->isCreative()`), reemplaza `*inoutInstance = ItemInstance(Item::mGlass_bottle, 1, 0);`.
      - `buildDescriptionName(const ItemInstance& inst) const override`: usa `Potion::getPotion(inst.getAuxValue())->getName(getPotionType())`.
    - `SplashPotionItem` (hereda `PotionItem`): `isThrowable() const override { return true; }`, `getPotionType() const override { return Potion::PotionType::Splash; }`, `use(...)` no inicia bebida (el lanzamiento se gestiona en `renderer.cpp` / `Spawner`).
    - `LingeringPotionItem` (hereda `PotionItem`): `isThrowable() const override { return true; }`, `getPotionType() const override { return Potion::PotionType::Lingering; }`.
    - `BottleItem`: `isLiquidClipItem(int) const override { return true; }`, `useOn(...)`: si el bloque objetivo o vecino es agua (`mStillWater`/`mFlowingWater`), consume 1 botella y da `ItemInstance(Item::mPotion, 1, 0)`.

### 4.4 Subclases de Utilidad, Colocación y Especiales (`handheld/src/common/world/item/`)

16. **`BucketItem.{h,cpp}`**:
    - `setStackedByData(true)`, `setMaxUseDuration(32)`.
    - `getMaxStackSize(const ItemInstance* item) override`: `(item && item->getAuxValue() != 0) ? 1 : 16`.
    - `isLiquidClipItem(int auxValue) const override`: `auxValue == 0`.
    - `isEmissive(int auxValue) const override`: `Block::mFlowingLava && auxValue == Block::mFlowingLava->mID` (`10`).
    - `isValidAuxValue(int auxValue) const override`: `auxValue == 0 || auxValue == 1 || auxValue == 8 || auxValue == 10`.
    - `use(ItemInstance& inst, Player& player) override`: si `inst.getAuxValue() == 1` (leche), `player.startUsingItem(inst, 32)`.
    - `useTimeDepleted(...)`: si `aux == 1`, `player->removeAllEffects()` y devuelve cubo vacío (`aux=0`) en survival.
    - `useOn(...)`: recoge/coloca `mFlowingWater`/`mFlowingLava` según `aux` (`0` vs `8`/`10`), respetando evaporación de agua en el Nether.

17. **`BoatItem.{h,cpp}`**: `setMaxStackSize(1)`, `setStackedByData(true)`, `isLiquidClipItem() = true`, `isValidAuxValue(aux)` (`0..5`).
18. **`MinecartItem.{h,cpp}`**: `MinecartItem(const std::string& name, int id, MinecartType type)`, `setMaxStackSize(1)`, guarda `MinecartType mType`.
19. **`MobPlacerItem.{h,cpp}`** (clase `MonsterPlacerItem`): `setStackedByData(true)`, `isLiquidClipItem(int aux)`: `true` para `Squid`/`Guardian`/`ElderGuardian`.
20. **`DyePowderItem.{h,cpp}`**: `static const std::string COLOR_DESCS[16];` (`black, red, green, brown, blue, purple, cyan, silver, gray, pink, lime, yellow, lightBlue, magenta, orange, white`), `isDye() = true`, `setStackedByData(true)`, `isValidAuxValue(0..15)`, `useOn(...)`: `aux == 15` llama `block->onFertilized(region, pos, &entity)` + consume 1; `aux == 3` planta `Block::mCocoa` en laterales de `Jungle Log`.
21. **`SkullItem.{h,cpp}`**: `enum class SkullType`, `setStackedByData(true)`, `isValidAuxValue(aux)` (`aux >= 0 && aux < 6`).
22. **`BedItem.{h,cpp}`**: `setMaxStackSize(1)`, `useOn(...)` coloca pie + cabeza (`Block::mBed`, bit `8` en cabeza) en orientación yaw `floor(yaw * 4/360 + 0.5) & 3`.
23. **`DoorItem.{h,cpp}`**: `DoorItem(const std::string& name, int id, const Material& mat, DoorBlock::DoorType type)`, **`setMaxStackSize(64)`**, `static bool place(BlockSource* region, int x, int y, int z, int dir, Block* block)` + `useOn(...)`.
24. **`SignItem.{h,cpp}`**: `setMaxStackSize(16)`, `useOn(...)` coloca `Block::mSign` (cara `UP`, 16 ángulos) o `Block::mWallSign` (caras laterales).
25. **`HangingEntityItem.{h,cpp}`**: `HangingEntityItem(const std::string& name, int id, EntityType type)`.
26. **`EndCrystalItem.{h,cpp}`**: `useOn(...)` valida `Block::mObsidian`/`Block::mBedrock` con 2 bloques de aire arriba.
27. **`LeadItem.{h,cpp}`**: base `Item` con `useOn` stub limpio hasta Fase 3 (entidad `LeashFenceKnot`).
28. **`RedStoneDustItem.{h,cpp}`**: `useOn(...)` coloca `Block::mRedStoneDust` sobre soporte válido (`mayPlace`).
29. **`BlockPlanterItem.{h,cpp}`**: `BlockPlanterItem(const std::string& name, int id, Block* block, bool usePlacementData = false)`, `useOn(...)` coloca `mBlock` en `pos` (o `pos.relative(face)` si no es reemplazable), verificando `mayPlace`.
30. **`CarrotOnAStickItem.{h,cpp}`**: `setMaxStackSize(1)`, `setMaxDamage(26)`, `setHandEquipped()`, `setIsMirroredArt(true)`, `requiresInteract() = true`, `getEnchantSlot() = EnchantSlot::CarrotStick (0x2000)`.
31. **`EnchantedBookItem.{h,cpp}`**: `setMaxStackSize(1)`, `isGlint() = true`, `getEnchantSlot() = EnchantSlot::All (0x7fff)`.
32. **`CompassItem.{h,cpp}`**: `m_animatesInToolbar = true; m_frameCount = 32;`.
33. **`ClockItem.{h,cpp}`**: `m_animatesInToolbar = true; m_frameCount = 64;`.
34. **`MapItem.{h,cpp}`**: `MapItem()` → `Item("map", 102)` (ID `358`), `isComplex() = true`, `setStackedByData(true)`.
35. **`EmptyMapItem.{h,cpp}`**: `EmptyMapItem()` → `Item("emptyMap", 139)` (ID `395`), `isComplex() = true`, `requiresInteract() = true`.
36. **`CoalItem.{h,cpp}`**: `static const int STONE_COAL = 0; static const int CHAR_COAL = 1;`, `setStackedByData(true)`, `isValidAuxValue(aux)` (`aux == 0 || aux == 1`), `buildDescriptionName` (`item.coal.name` vs `item.charcoal.name`).

### 4.5 Activar `Item::registerItems()`, `Item::initClientData()` y `Item::initCreativeItems()` en `Item.cpp`
- **`Item::registerItems()`**:
  - Guard idempotente al inicio: `if (Item::mApple != nullptr) return;`.
  - Llamar `Potion::initPotions();` antes de `initCreativeItems();`.
  - Descomentar TODOS los registros vanilla (`L631-822`).
  - **Importante**: `Item::mNetherStar` debe tener `.setExplodable(false).setIsGlint(true).setShouldDespawn(false)` también si `initClientData` no se ha llamado aún (en `initClientData` está en `L1030`, asegúralo allí y/o en `registerItems`).
- **`Item::setIcon()` (`L1907`) y `Item::initClient()` (`L499`)**:
  - **CRÍTICO (null-safety headless)**: comprobar `if (mItemTextureAtlas)` antes de hacer `mItemTextureAtlas->getTextureItem(...)` en `setIcon()`, `initClient()`, `getTextureUVCoordinateSet()` y `getTextureItem()`!
  - En `Item::initClientData()`:
    - Descomentar toda la configuración de iconos y categorías (`L883-1077`) — con el guard `if (mItemTextureAtlas)` dentro de `setIcon()`, las categorías creativas y flags (`setMaxStackSize(1)` en cake/bed, `netherStar`, etc.) se aplican siempre, y los iconos se enlazan en cuanto `mItemTextureAtlas` esté cargado.
    - Para la carga de `items_client.json` y `items_offsets_client.json` (`L1087-1117`): usar el mismo patrón de fallback de rutas que `Item::initServerData()` (`L840-857`):
      - `Resource::load(ResourceLocation("items_client.json"), fileContent)` + fallbacks `./resource_packs/vanilla/items_client.json`, `./assets/resource_packs/vanilla/items_client.json`, `../assets/resource_packs/vanilla/items_client.json` (e igual para `items_offsets_client.json`).
    - Permitir re-ejecución si inicialmente se llamó sin `mItemTextureAtlas` y luego se vuelve a llamar tras `Item::setTextureAtlas(itemAtlas)`.
- **`Item::initCreativeItems()` (`L1202-1791`)**:
  - Descomentar toda la lista creativa vanilla (`L1203-1782`), incluyendo `CoalItem::STONE_COAL`/`CHAR_COAL`, las 6 calaveras (`SkullType::*`), las 32 tipped arrows (`i = 5..36`), los 38 huevos de spawn (`EntityClassTree::getEntityTypeIdLegacy`), y las 37×3 pociones (`mPotion`, `mSplash_potion`, `mLingering_potion`).
  - Mantener comentado únicamente el bloque `#ifdef MCPE_EDU` y el bucle de `Enchant::mEnchants` (`L1748-1752`) ya que el subsistema de encantamientos no está en el árbol actual.
  - Verificar que todos los bloques referenciados en `initCreativeItems()` existen y no son `nullptr` (guardar `if (block)` dentro de `addCreativeItem(const Block*, short)` y `if (item)` dentro de `addCreativeItem(Item*, short)` para blindar contra cualquier bloque todavía null antes de 2B/2C!).
- **`Item::getEnchantSlot()` (`L2147`)**: restaurar `(mId == Item::mBook->getId() || mId == Item::mEnchanted_book->getId()) ? EnchantSlot::All : EnchantSlot::NONE`.
- **`Item::hurtEnemy()` (`L1989`)**: restaurar `if (itemInstance) itemInstance->hurtAndBreak(2, attacker);`.
- **`Item::initServerData()`**: verificar que `items.json` solo contiene comidas, semillas y `camera` (no sobrescribe `mMaxDamage`/`m_maxStackSize` de herramientas/armaduras/puertas/pociones).

---

## Paso 5: Orden de Inicialización, `CraftingRecipes.cpp` y `renderer.cpp`

### 5.1 `handheld/src-client/win/main.cpp` (`L930-936`)
Orden exacto:
```cpp
MobEffect::initEffects();
Potion::initPotions();
Material::initMaterials();
Block::initBlocks();
Item::addBlockItems();
Item::registerItems();
Item::initServerData();
Biome::initBiomes();
```

### 5.2 `handheld/src/common/world/crafting/CraftingRecipes.cpp` (`L223-376`)
- En `ensureCraftingItemsRegistered()`:
  - Llamar `MobEffect::initEffects(); Potion::initPotions(); Block::initBlocks(); Item::addBlockItems(); Item::registerItems(); Item::initServerData();`.
  - Eliminar los ~93 `ensureItem(...)` y `ensureBlockItem(...)` redundantes (ya registrados con sus subclases reales en `Item::registerItems()` y `Item::addBlockItems()`), y eliminar la clase auxiliar `CraftingBlockItem` si ya no se usa.
  - **NO tocar** `regItem(...)`, `regBlock(...)`, las rutas de sprites GUI ni las recetas en `Recipes::init()`.
  - Actualizar `getArmorSlotForItem(const ItemInstance& item)` (`L1321`) para usar `dynamic_cast<const ArmorItem*>(item.getItem())` (retornando `enum_cast(armor->mSlot)`, cubriendo automáticamente Elytra y todas las armaduras).

### 5.3 `handheld/src-client/win/renderer.cpp`
1. **Atlas de ítems e `Item::initClientData()`** (justo tras `BlockGraphics::initBlocks();` en `L4483`):
   ```cpp
   ResourceLocation itemMetaFile("textures/item_texture.json");
   auto itemAtlas = make_shared<TextureAtlas>(itemMetaFile, resourcePackManager, &texgroup);
   Item::setTextureAtlas(itemAtlas);
   itemAtlas->loadMetaFile();
   Item::initClientData();
   ```
   *(Verificar que `itemAtlas->loadMetaFile()` no falla si algún PNG opcional falta; `TextureAtlas` ya tiene fallback `mMissingTextureItem`).*
2. **`evaluateBlockMining()` (`L2242-2315`)**:
   - Usar directamente `held.getDestroySpeed(block)` y `held.canDestroySpecial(block)` de las nuevas subclases reales (`PickaxeItem`, `ShovelItem`, `HatchetItem`, `WeaponItem`, `ShearsItem`)!
   - Regla 1:1 de `canHarvest`: `mat.isAlwaysDestroyable() || held.canDestroySpecial(block)`.
   - Fórmula exacta: `breakTime = std::max(0.05f, hardness * (canHarvest ? 1.5f : 5.0f) / speedMult)` (y `0.0f` si `hardness <= 0.0001f`).
   - Verificar que no se rompe `getToolInfo()` donde todavía se use para daño melee (o delegar el daño melee al `held.getItem()->getAttackDamage()`).
3. **Semillas (`SeedItemComponent`) y Pociones bebibles (`PotionItem`) en click derecho (`L6012`, `L6627`)**:
   - En click derecho sobre bloque (`hasTargetHit`), si `!handledRightClick && held.getItem()->isSeed()`, llamar `held.useOn(*c.mPlayer, hitPos.x, hitPos.y, hitPos.z, face, ...)` y si retorna `true`, actualizar iluminación/chunks (`updateLightingAndRebuildChunks`) y reproducir sonido de colocación (`dig.grass`/`dig.stone`).
   - En inicio/mantenimiento de uso (`L6013`, `L6628`), incluir `(Item::mPotion && held.getItem() == Item::mPotion)` junto a `isFood()` y `mChorusFruit` para que el jugador pueda beber pociones en 32 ticks y ejecutar `PotionItem::useTimeDepleted()`.
4. **Efectos reales de `ThrownPotion` al impactar (`L7397-7421`)**:
   - Consultar `auto potion = Potion::getPotion(p.auxValue);`.
   - Si `potion && potion->getMobEffectId() != 0`:
     - Radio splash = `4.0f` (`mSplashRange`).
     - Factor duración: `SplashPotion` usa `getSplashEffect()` (`×0.75`), `LingeringPotion` usa `getLingerEffect()` (`×0.25`).
     - Para el jugador (`c.mPlayer`) si distancia `d < 4.0f`: escala `s = std::max(0.25f, 1.0f - d / 4.0f)` (en impacto directo `1.0f`).
       - `HEAL` (6): `c.mPlayer->heal(std::max(1, static_cast<int>((4 << amp) * s + 0.5f)))`.
       - `HARM` (7): `damagePlayer(std::max(1, static_cast<int>((6 << amp) * s + 0.5f)), Vec3::ZERO, EntityDamageCause::Magic, false)`.
       - Resto: `c.mPlayer->addEffect(MobEffectInstance(eff.getId(), std::max(1, static_cast<int>(eff.getDuration() * s)), eff.getAmplifier()))`.
     - *(Opcional limpio si `MobManager` expone daño/curación por radio: aplicar también instant Heal/Harm a mobs dentro de 4.0 bloques, invirtiendo efecto en no-muertos Zombie/Skeleton/PigZombie)*.

### 5.4 `handheld/src/CMakeLists.txt`
- Añadir TODOS los `.cpp` y `.h` nuevos bajo `common/world/item/` y `common/world/item/alchemy/Potion.{cpp,h}` en el bloque principal de `minecraftpe` (fuera de `if(USEGUI)` para que compilen en todos los perfiles).

---

## Checklist de Verificación para Auditoría 2A
1. `cmake --build build -j$(nproc)` compila con código `0` y sin warnings graves.
2. `Potion::getPotionCount() == 37`, IDs `0..36` exactos incluyendo `Wither` (#36, 800t, amp 1), splash ×0.75 / linger ×0.25 / arrow ×0.125.
3. `Item::mItems[]` tiene registrados los 182 ítems vanilla con sus subclases exactas (sin stubs en `CraftingRecipes.cpp`), más los 40 block-items especiales + bucle `1..255`.
4. `DoorItem` (`wooden_door`, `iron_door`, stack 64), `FishingRodItem` (384), `ArmorItem::ELYTRA` (`432`, `isElytraBroken(431)`, `EnchantSlot::Elytra = 0x4000`), `ShearsItem` (`238`, web/leaf 15.0f, wool 5.0f), `ShovelItem` (12 bloques), `PickaxeItem` (22 bloques), `HatchetItem` (13 bloques).
5. `SeedItemComponent` funciona en las 7 semillas/cultivos de `items.json`.
6. `Item::initClientData()` es null-safe sin `mItemTextureAtlas` y carga `item_texture.json` + `items_client.json` + `items_offsets_client.json` en `renderer.cpp`.
7. `Item::initCreativeItems()` puebla `mCreativeList` con guarda contra bloques/ítems nulos.
