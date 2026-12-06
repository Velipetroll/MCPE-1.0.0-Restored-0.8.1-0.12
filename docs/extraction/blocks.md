# Extracción 1:1 de Bloques — MCPE 1.0.2.1 (`libminecraftpe.so`) vs Repositorio Actual (`retry`)

> **Fuentes verificadas**:
> - Binario de referencia: `reference/1.0.2.1/libminecraftpe.so` (ELF 32-bit ARM EABI5 Thumb-2, `.dynsym` completo con 53,044 símbolos).
> - Audio y assets de referencia: `reference/1.0.2.1/vanilla_sounds.json`, `reference/1.0.2.1/sounds.json`, `assets/resource_packs/vanilla/blocks.json`, `assets/resource_packs/vanilla/textures/terrain_texture.json`.
> - Código actual inspeccionado (solo lectura): `handheld/src/common/world/level/block/`, `handheld/src/common/world/level/block/entity/`, `handheld/src/common/world/level/material/`, `handheld/src/common/client/renderer/block/`, `handheld/src-client/win/`.
> - Nota de arquitectura: El código base proviene del leak de MCPE 1.0.2.0 incluido en *Minecraft Dungeons*, donde las definiciones de bloques existen en su mayoría pero los subsistemas de **Redstone (`CircuitSystem`)**, **21 de 25 `BlockEntity`**, **12 `BlockEntityRenderer`**, partículas y múltiples llamadas de física/sonido/comportamiento fueron eliminados o comentados (`// TODO: rherlitz`).

---

## 1. Resumen Ejecutivo y Estadísticas

| Categoría | Referencia 1.0.2.1 (`libminecraftpe.so`) | Estado Actual (`retry`) | Brecha / Hallazgo |
| :--- | :---: | :---: | :--- |
| Bloques nombrados en `Block::initBlocks()` (`0x00c67481`, 14,408 B) | **207** (+ loop placeholder IDs 1–255 = 208 `registerBlock`) | **206** retail (+ 5 EDU bajo `#ifdef MCPE_EDU`) | **1 clase faltante (`MovingBlock`, ID 250)**; **1 propiedad errónea (`obsidian`, ID 49: `10.0f` vs `35.0f`)** |
| Subclases `Block` instanciadas | **131** clases únicas | **130** (+EDU) | Falta `MovingBlock` (`0x00cb012d`) |
| Archivos `block/*.cpp` con lógica deshabilitada/comentada | — | **86 / 153** archivos (`76+` con métodos comentados) | Redstone, `BlockEntity`, partículas, spawns de mobs/ítems, interacciones `use()` |
| `Material::_setupSurfaceMaterials()` (`0x00d873a1`, 1,104 B) | **35** materiales (`MaterialType::Air`..`Deny`) | **35** materiales | Paridad en `Material.cpp` |
| `BlockGraphics::initBlocks()` (`0x011d0b51`, 48,036 B) | **207** registros | **207** retail (+5 EDU, +2 comentados) | `end_portal` y `end_gateway` no están en `vanilla/blocks.json` (se fijan por código) |
| `BlockTessellator::tessellate*` | **72** métodos | **72** presentes | `FlowerPot`, `Cauldron`, `StructureVoid` tienen lookups a `BlockEntity` comentados; `getMeshForBlock*`/`renderGuiBlock` comentados |
| `BlockEntity` (`BlockEntity::initBlockEntities()` `0x00c9ecb5`) | **25** tipos (`BlockEntityFactory::createBlockEntity` `0x00c9e531`) | **4** cableados (stubs reducidos) | **21 faltantes** + los 4 existentes muy incompletos (`Chest`: 8 vs 58 métodos; `Furnace`: 12 vs 38) |
| `BlockEntityRenderer` (`BlockEntityRenderDispatcher::init` `0x0120050d`) | **12** renderers + dispatcher | **0** completos en `common/client` | Faltan todos (`Beacon`, `Chest`/`EnderChest`, `Sign`, `Skull`, `Piston`, `MovingBlock`, `EnchantingTable`, `ItemFrame`, `MobSpawner`, `EndGateway`, `Chalkboard`, `StructureBlock`) |
| Sistema Redstone (`CircuitSystem`) | **14** clases (`0x00dc347d`–`0x00dcaeec`) | **0** clases | **100% ausente**; bloquea ~26 bloques de redstone/mecánicos |
| Audio de bloques (`BlockSoundType` / `vanilla_sounds.json`) | **13** `block_sounds` + **13** `interactive` + **23+** eventos | Parcial en `SoundEngine.h` (6 `dig.*`, 6 `step.*`, pocos `random.*`) | Faltan `snow`, `slime`, `ladder`, `anvil`, `jump.*`, `piston`, `chest`, `note.*`, `portal.*`, `fire.*`, `liquid.*`, `bucket.*` |
| Integración cliente activo (`handheld/src-client/win/renderer.cpp`) | Pipeline completo | `onStepOn`, `onFallOn`, `updateEntityAfterFallOn`, `CircuitSystem` = **0 llamadas** | Física especial de bloques (slime, farmland, redstone ore) no se invoca en el loop activo |

---

## 2. Comparación 1:1 de `Block::initBlocks()` (`0x00c67481`)

### 2.1 Tabla de Vtable de `Block` (`vtable for Block` @ `0x01d965d4`, 113 slots)
Símbolos base citados en las invocaciones virtuales de `Block::initBlocks()` y subclases:

| Offset vtable | Dirección | Símbolo exacto |
| :--- | :--- | :--- |
| `+0x008` | `0x00c7afa9` | `Block::tick(BlockSource&, BlockPos const&, Random&) const` |
| `+0x00c` | `0x00c7c75d` | `Block::getCollisionShape(AABB&, BlockSource&, BlockPos const&, Entity*) const` |
| `+0x01c` | `0x00c7be45` | `Block::addAABBs(BlockSource&, BlockPos const&, AABB const*, std::vector<AABB>&) const` |
| `+0x020` | `0x00c7bf9d` | `Block::getAABB(BlockSource&, BlockPos const&, AABB&, int, bool, int) const` |
| `+0x024` | `0x00c7bcfd` | `Block::addCollisionShapes(BlockSource&, BlockPos const&, AABB const*, std::vector<AABB>&, Entity*) const` |
| `+0x07c` | `0x00c7c457` | `Block::onPlace(BlockSource&, BlockPos const&) const` |
| `+0x080` | `0x00c7c459` | `Block::onRemove(BlockSource&, BlockPos const&) const` |
| `+0x08c` | `0x00c7c489` | `Block::onFallOn(BlockSource&, BlockPos const&, Entity*, float) const` |
| `+0x090` | `0x00c63615` | `Block::onRedstoneUpdate(BlockSource&, BlockPos const&, int, bool) const` |
| `+0x094` | `0x00c634e1` | `Block::onMove(BlockSource&, BlockPos const&, BlockPos const&) const` |
| `+0x09c` | `0x00c63617` | `Block::onLoaded(BlockSource&, BlockPos const&) const` |
| `+0x0a4` | `0x00c7c4c9` | `Block::updateEntityAfterFallOn(Entity&) const` |
| `+0x0d4` | `0x00c7c3f5` | `Block::neighborChanged(BlockSource&, BlockPos const&, BlockPos const&) const` |
| `+0x0dc` | `0x00c7c001` | `Block::getResource(Random&, int, int) const` |
| `+0x0e0` | `0x00c7bff1` | `Block::getResourceCount(Random&, int, int) const` |
| `+0x0e8` | `0x00c7b839` | `Block::spawnResources(BlockSource&, BlockPos const&, int, float, int) const` |
| `+0x0f8` | `0x00c7c009` | `Block::use(Player&, BlockPos const&) const` |
| `+0x110` | `0x00c7c04d` | `Block::entityInside(BlockSource&, BlockPos const&, Entity&) const` |
| `+0x11c` | `0x00c7c145` | `Block::getExperienceDrop(Random&) const` |
| `+0x144` | `0x00c7c7bb` | `Block::getComparatorSignal(BlockSource&, BlockPos const&, signed char, int) const` |
| `+0x16c` | `0x00c7c70b` | `Block::getRenderLayer(BlockSource&, BlockPos const&) const` |
| `+0x174` | `0x00c7c735` | `Block::getVisualShape(BlockSource&, BlockPos const&, AABB&, bool) const` |
| `+0x178` | `0x00c7c759` | `Block::getVisualShape(unsigned char, AABB&, bool) const` |
| `+0x184` | `0x00c7afab` | `Block::animateTick(BlockSource&, BlockPos const&, Random&) const` |
| `+0x188` | `0x00c7affd` | `Block::init()` |
| `+0x18c` | `0x00c7c55d` | `Block::canBeSilkTouched() const` |
| `+0x190` | `0x00c7c121` | `Block::getSilkTouchItemInstance(unsigned char) const` |
| `+0x19c` | `0x00c7c281` | `Block::setLightBlock(Brightness)` |
| `+0x1a0` | `0x00c7afb9` | `Block::setLightEmission(float)` (almacena `(uint8_t)(Brightness::MAX * val)`) |
| `+0x1a4` | `0x00c7c29d` | `Block::setExplodeable(float)` (almacena `mExplosionResistance = val * 3.0f` en `[this+0x54]`) |
| `+0x1a8` | `0x00c7c2af` | `Block::setDestroyTime(float)` (almacena `mDestroySpeed = val` en `[this+0x50]`; si `mExplosionResistance < val * 5.0f`, sube `mExplosionResistance = val * 5.0f`) |
| `+0x1ac` | `0x00c7c2d1` | `Block::setFriction(float)` (almacena `mFriction` en `[this+0x48]`) |
| `+0x1b0` | `0x00c7c2d5` | `Block::setBlockProperty(BlockProperty)` |
| `+0x1b4` | `0x00c7c2dd` | `Block::setTicking(bool)` |
| `+0x1b8` | `0x00c7c2f5` | `Block::setMapColor(Color const&)` |
| `+0x1bc` | `0x00c7c303` | `Block::addProperty(BlockProperty)` |

### 2.2 Diferencias Directas en `Block::initBlocks()` (`0x00c67481`) vs `handheld/src/common/world/level/block/Block.cpp`

| ID | Nombre interno | En `libminecraftpe.so` 1.0.2.1 (símbolo + dirección) | En Repo actual (`Block.cpp`) | Severidad |
| :---: | :--- | :--- | :--- | :--- |
| **49** | `obsidian` | `ObsidianBlock` (`0x00c6828a`), **`setDestroyTime(35.0f)`** (`0x420c0000`), `setExplodeable(2000.0f)` | `setDestroyTime(10.0f)` (`Block.cpp:428`) | **BUG** — 3.5× más blanda que en 1.0.2.1 |
| **250** | `movingBlock` | **`MovingBlock`** (`0x00c6a7a4`), hereda `EntityBlock`, `MaterialType::Stone`, `setSolid(false)`, `destroyTime=-1.0f`, `explodeable=6000000.0f` | Stub `Block` con `MaterialType::Dirt` (`Block.cpp:643`), línea `MovingBlock` comentada | **FALTANTE** — bloquea movimiento de pistones |
| **160 / 241** | `stained_glass_pane` / `stained_glass` | En 1.0.2.1 retail también usan `ThinFenceBlock` (ID 160) y `GlassBlock` (ID 241), `destroyTime=0.3f`, `MaterialType::Glass` | Igual (`Block.cpp:573-574`) | Paridad 1.0.2.1 |
| **210, 211, 212, 230, 242** | `allow`, `deny`, `border_block`, `chalkboard`, `camera` | **No registrados** en `Block::initBlocks()` retail Android 1.0.2.1 (compilado sin `MCPE_EDU`), aunque los símbolos de clase existen en el binario | Protegidos bajo `#ifdef MCPE_EDU` (`Block.cpp:388-396`) | Paridad retail |
| **217, 252** | `structure_void`, `structure_block` | **No registrados** en `Block::initBlocks()` retail 1.0.2.1 (`StructureBlockEntity` sí existe en `BlockEntityFactory` `0x00c9e7c2`) | Comentados en `Block.cpp:629-630` | Paridad retail |
| *Notas BlockState* | Todos | En 1.0.2.1 `Block::initBlocks()` NO llama `addBlockState(...)` (es un refactor posterior del árbol Dungeons/1.1; 1.0.2.1 usa `DataID` raw de 4 bits) | `Block.cpp` llama `addBlockState(...)` | Compatible si mapea al mismo `DataID` |

### 2.3 Especificación 1:1 de la Clase Faltante `MovingBlock` (ID 250)

| Símbolo en `libminecraftpe.so` | Dirección | Tamaño | Comportamiento extraído |
| :--- | :--- | :---: | :--- |
| `MovingBlock::MovingBlock(std::string const&, int)` | `0x00cb012d` | 116 B | Llama `EntityBlock::EntityBlock(name, id, Material::getMaterial(MaterialType::Stone))` (`#3`), `Block::setSolid(false)`, `setLightBlock(Brightness::MIN)`, `mPushesOutItems = false`, `mBlockEntityType = BlockEntityType::MovingBlock (19)`. |
| `MovingBlock::canBeSilkTouched() const` | `0x00cb01a1` | 4 B | Retorna `false` (`movs r0, #0`). |
| `MovingBlock::asItemInstance(BlockSource&, BlockPos const&, int) const` | `0x00cb01a5` | 8 B | Retorna `ItemInstance()` vacío (`ItemInstance::ItemInstance()`). |
| `MovingBlock::getVisualShape(BlockSource&, BlockPos const&, AABB&, bool) const` | `0x00cb01ad` | 172 B | Consulta `MovingBlockEntity` en `pos`; si existe delega a la forma visual del bloque movido (`mMovingBlock`), desplazada por el progreso de interpolación del `PistonBlockEntity`, o devuelve cubo `[0,0,0]..[1,1,1]`. |
| `MovingBlock::~MovingBlock()` | `0x00cb0259` | 14 B | Destructor virtual. |

### 2.4 Herramientas Requeridas y Niveles de Minado (1:1 desde `libminecraftpe.so`)

Los materiales `Stone` (`#3`), `Metal` (`#4`), `TopSnow` (`#20`), `Snow` (`#21`) y `Web` (`#27`) tienen `mAlwaysDestroyable = false` en `Material::_setupSurfaceMaterials()` (`0x00d873a1`), por lo que requieren herramienta válida para soltar drops y minar a velocidad normal (`Player::getDestroySpeed` `0x00ba3b99`, 340 B):

| Herramienta | Símbolo + Dirección | Regla exacta extraída del desensamblado |
| :--- | :--- | :--- |
| **Pickaxe** (`canDestroySpecial`) | `PickaxeItem::canDestroySpecial(Block const*) const` @ `0x00c4bd09` (328 B) | • `Block::mObsidian`: requiere **tier == 3 (Diamante)** (`cmp r1, #3; moveq r0, #1`).<br>• `mDiamondBlock`, `mDiamondOre`, `mEmeraldBlock`, `mEmeraldOre`, `mGoldBlock`, `mGoldOre`, `mRedStoneOre`, `mLitRedStoneOre`: requiere **tier >= 2 (Hierro+)** (`cmp r1, #1; movgt r0, #1`).<br>• `mIronBlock`, `mIronOre`, `mLapisBlock`, `mLapisOre`: requiere **tier >= 1 (Piedra+)** (`cmp r1, #0; movgt r0, #1`).<br>• Cualquier otro bloque con `MaterialType::Stone (3)` o `MaterialType::Metal (4)`: **tier >= 0 (Madera+)**. |
| **Pickaxe** (`getDestroySpeed`) | `PickaxeItem::getDestroySpeed(ItemInstance*, Block const*)` @ `0x00c4be51` (100 B) | Aplica velocidad del tier sobre `MaterialType::Metal (4)` y `MaterialType::Stone (3)`; delega a `DiggerItem::getDestroySpeed` (`0x00c0cd35`). |
| **Shovel** (`canDestroySpecial`) | `ShovelItem::canDestroySpecial(Block const*) const` @ `0x00c4dc8d` (34 B) | Retorna `true` para `Block::mTopSnow` (`snow_layer`, ID 78) y `Block::mSnow` (`snow`, ID 80). |
| **Shears** (`canDestroySpecial` / `getDestroySpeed`) | `ShearsItem::canDestroySpecial` @ `0x00c39195` (32 B)<br>`ShearsItem::getDestroySpeed` @ `0x00c391b9` (152 B) | `canDestroySpecial`: `Block::mWeb` (`30`) y `Block::mLeaves`/`mLeaves2`/`mRedStoneWire` (ver `[PENDIENTE]` en detalles de hojas). `getDestroySpeed`: velocidad aumentada en `Block::mWeb`, `Block::mLeaves*`, `Block::mWool`. |
| **Sword / Weapon** (`canDestroySpecial` / `getDestroySpeed`) | `WeaponItem::canDestroySpecial` @ `0x00c34e85` (32 B)<br>`WeaponItem::getDestroySpeed` @ `0x00c35751` (44 B) | `canDestroySpecial`: `Block::mWeb` (`30`). |
| **Axe / Hatchet** (`getDestroySpeed`) | `HatchetItem::getDestroySpeed` @ `0x00c0ccc9` (108 B) | Acelera bloques con `MaterialType::Wood (2)`, `MaterialType::Plant (8)`, `MaterialType::ReplaceablePlant (9)`. |

### 2.5 Drops, Silk Touch y Experiencia (`libminecraftpe.so`)

- **`getResource(Random&, int, int)`**: **71 subclases** sobrescriben `Block::getResource` (`0x00c7c001`). En el repo, los bloques con drops comentados o rotos son:
  - `BeetrootBlock::spawnResources` (`0x00c66fe1`) — **4 líneas comentadas** (falta `Spawner`/`ItemEntity`).
  - `CocoaBlock::spawnResources` (`0x00c94a31`) — **comentado** (`DyePowderItem.h` deshabilitado).
  - `DeadBush::playerDestroy` (`0x00c965e9`) — drop con tijeras comentado.
  - `DoublePlantBlock::playerDestroy` — drop de girasol/flores comentado (`3L`).
  - `ItemFrameBlock::spawnResources` (`0x00cc1409`) — drop de ítem contenido bloqueado por ausencia de `ItemFrameBlockEntity`.
  - `MonsterEggBlock::spawnResources` (`0x00cc7171`) — spawn de Silverfish comentado (`3L`).
  - `OreBlock::getSpawnResourcesAuxValue` — `DyePowderItem::BLUE` para Lapislázuli comentado (`2L`).
  - `SkullBlock::spawnResources` (`0x00cd222d`) — drop de calavera con tipo/metadata bloqueado por ausencia de `SkullBlockEntity`.
  - `TopSnowBlock::playerDestroy` — drop de bolas de nieve según altura comentado (`2L`).
  - `IceBlock::playerWillDestroy` — conversión a agua al romper sin Silk Touch comentada (`1L`).
- **`getExperienceDrop(Random&)`** (únicamente **3** subclases en 1.0.2.1):
  - `MobSpawnerBlock::getExperienceDrop(Random&) const` @ `0x00cc7001`
  - `OreBlock::getExperienceDrop(Random&) const` @ `0x00cca881` (Carbón, Diamante, Esmeralda, Lapislázuli, Cuarzo)
  - `RedStoneOreBlock::getExperienceDrop(Random&) const` @ `0x00ccead3`
- **`getSilkTouchItemInstance(unsigned char)`** (**15** overrides): `BedrockBlock` (`0x00c66f41`), `CauldronBlock` (`0x00c91c31`), `DaylightDetectorBlock` (`0x00c96511`), `DispenserBlock` (`0x00c9796d`), `DoorBlock` (`0x00c98bd9`), `DropperBlock` (`0x00c9a0e5`), `EndPortalFrameBlock` (`0x00c9b4f1`), `GlassBlock` (`0x00cbeec5`), `MonsterEggBlock` (`0x00cc7091`), `RedStoneOreBlock` (`0x00cceae5`), `RedStoneWireBlock` (`0x00ccf435`), `RedstoneLampBlock` (`0x00cce46d`), `RedstoneTorchBlock` (`0x00ccef8d`), `ThinFenceBlock` (`0x00cd8829`), `TripWireBlock` (`0x00cdb501`).

---

## 3. Físicas y Colisiones (1:1 desde `libminecraftpe.so`)

### 3.1 Fricción y Modificadores de Movimiento/Caída

| Bloque / Método | Símbolo + Dirección | Valores y Fórmula Exacta (1.0.2.1) | Estado en Repo (`retry`) |
| :--- | :--- | :--- | :--- |
| **Bloque base** | `Block::Block` @ `0x00c7ab61`<br>`Block::setFriction(float)` @ `0x00c7c2d1` | `mFriction = 0.6f` (`[this+0x48]`). | OK en `Block`, usado parcialmente en `renderer.cpp` |
| **Hielo / Hielo Compactado** (`ice` 79, `packed_ice` 174) | `IceBlock::IceBlock` @ `0x00cc0e99` (112 B) | **`mFriction = 0.98f`** (`setFriction(0.98f)`). | OK en `IceBlock.cpp`; falta derretimiento en `tick()` (`2L` comentadas) |
| **Bloque de Slime** (`slime` 165) — fricción | `SlimeBlock::SlimeBlock` @ `0x00cd3329` (152 B) | **`mFriction = 0.8f`**. | OK en ctor |
| **Bloque de Slime** — amortiguación de caída | `SlimeBlock::onFallOn` @ `0x00cd33c1` (52 B) | Si `!entity->isSneaking()` (vtable `+0x128`): pone `entity->mFallDistance = 0.0f` (`[entity+0xc8] = 0`) y llama `Block::onFallOn(..., 0.0f)` (cero daño de caída). Si hace sneak, daño normal. | **NO INVOCADO** en `renderer.cpp` (`0` llamadas a `onFallOn`) |
| **Bloque de Slime** — rebote | `SlimeBlock::updateEntityAfterFallOn` @ `0x00cd3469` (104 B) | Si `entity->isSneaking()` llama `Block::updateEntityAfterFallOn` (`vy = 0`). Si no y `entity->mPosDelta.y < 0.0f`: invierte **`mPosDelta.y = -mPosDelta.y`** (`vneg.f32`, offset `+104`), y dispara evento/sonido de rebote. | **Parcialmente comentado** en `SlimeBlock.cpp` (`1L`) y **NO INVOCADO** en `renderer.cpp` |
| **Bloque de Slime** — desaceleración al caminar | `SlimeBlock::onStepOn` @ `0x00cd33f5` (116 B) | Si `abs(vy) < 0.1f` y `!entity->isSneaking()`: `scale = 0.4f + abs(vy) * 0.2f`; `vx *= scale`; `vz *= scale`. | **NO INVOCADO** en `renderer.cpp` (`0` llamadas a `onStepOn`) |
| **Arena de Almas** (`soul_sand` 88) — AABB y ralentización | `SoulSandBlock::getAABB` @ `0x00cd35e9` (88 B)<br>`SoulSandBlock::entityInside` @ `0x00cd3641` (36 B) | `getAABB`: `[x, y, z]` a `[x+1.0f, y+0.875f, z+1.0f]` (hundimiento de `2/16 = 0.125f`).<br>`entityInside`: **`vx *= 0.4f`**, **`vz *= 0.4f`** (`0x3ecccccd`). | Implementado en `SoulSandBlock.cpp`; verificar que `renderer.cpp` use `getAABB` exacto y `entityInside` |
| **Telaraña** (`web` 30) | `WebBlock::entityInside` @ `0x00cdde89` (54 B) | Si `entity->getEntityTypeId() == Player (0x13f)` y `mAbilities.mFlying` (`+0xec3`) y `mAbilities.mMayFly` (`+0xec1`): no frena. En cualquier otro caso llama `entity.makeStuckInWeb()` (vtable `+0xd8`). | **COMENTADO** en `WebBlock.cpp` (`4L` comentadas) |
| **Cactus** (`cactus` 81) | `CactusBlock::entityInside` @ `0x00c90325` (24 B) | Asigna `entity->mInsideBlockId = region.getBlockID(pos)` (`[entity+0xc7]`) para aplicar daño por contacto (`1` daño / 0.5 corazón en `Entity::baseTick`). | **COMENTADO** en `CactusBlock.cpp` (`1L`) |
| **Nieve / Capa de Nieve** (`snow` 80, `snow_layer` 78) | `SnowBlock::calcGroundFriction` @ `0x00cd3599` (10 B)<br>`TopSnowBlock::calcGroundFriction` @ `0x00cda1a7` (10 B) | Retorna `0.6f` (`0x3f19999a`). | OK en clases |
| **Tierra de Cultivo** (`farmland` 60) | `FarmBlock::onFallOn` @ `0x00cbab01` (176 B) | Si la caída supera `random.nextFloat() < fallDistance - 0.5f` y la entidad es `Mob`/`Player` (y no demasiado pequeña), convierte `farmland` a `Block::mDirt`. | **NO INVOCADO** en `renderer.cpp` |
| **Caldero** (`cauldron` 118) | `CauldronBlock::handleEntityInside` @ `0x00c90889` (240 B) | Si `entity` está en llamas y el caldero tiene agua (`fillLevel > 0`) y `entity.y` dentro del agua, apaga el fuego y decrementa `fillLevel`. | Falta invocar `handleEntityInside` y soporte de `CauldronBlockEntity` |
| **Fluidos** (`water` 8/9, `lava` 10/11) | `LiquidBlock::handleEntityInside` @ `0x00cc5365` (86 B) | Suma `_getFlow(region, pos) * 0.5f` al vector de empuje `current` de la entidad. | Verificar en física de agua/lava del cliente |
| **Nenúfar** (`waterlily` 111) | `WaterlilyBlock::entityInside` @ `0x00cddd45` (152 B) | Si la entidad que entra es `Boat`, rompe el nenúfar sin drop / con sonido. | **COMENTADO** en `WaterlilyBlock.cpp` (`3L`) |
| **End Portal** (`end_portal` 119) | `EndPortalBlock::entityInside` @ `0x00c9ab85`<br>`EndPortalBlock::onFallOn` @ `0x00c9acf1` (230 B) | Teletransporta entidades a `DimensionId::TheEnd` (o créditos/spawn si ya está en The End). | **COMENTADO** en `EndPortalBlock.cpp` (`4L` + `3L`) |
| **Nether Portal** (`portal` 90) | `PortalBlock::entityInside` @ `0x00ccba3d` | Inicia temporizador de portal en la entidad (`entity.handleInsidePortal(pos)`). | **COMENTADO** en `PortalBlock.cpp` (`2L`) |

### 3.2 Colisiones Especiales (`getCollisionShape` y `addAABBs`)

- **9 clases sobrescriben `getCollisionShape`** (`vtable +0x00c`):
  - `AirBlock` (`0x00c635b5`), `EndPortalBlock` (`0x00c9accf`), `PistonArmBlock` (`0x00ccaa99`), `BasePressurePlateBlock` (`PressurePlateBlock`/`WeightedPressurePlateBlock`, `0x00c63b8f`), `SnowBlock` (`0x00cd3545`), `ButtonBlock` (`StoneButtonBlock`/`WoodButtonBlock`, `0x00c8f6c9`), `TopSnowBlock` (`0x00cd99b7`).
- **8 clases sobrescriben `addAABBs`** (`vtable +0x01c`) para colisiones multi-caja:
  - `AirBlock` (`0x00c635d5`), `BrewingStandBlock` (`0x00c8ec41`), `CauldronBlock` (`0x00c906f9` — base + 4 paredes de grosor `2/16`), `EndPortalFrameBlock` (`0x00c9aedd` — base `13/16` + ojo `16/16` si `hasEye`), `EndRodBlock` (`0x00c9c72b`), `HopperBlock` (`0x00cc0c19` — base `10/16` + 4 paredes laterales), `StairBlock` (`0x00cd5f49` — 2 o 3 cajas según esquina), `ThinFenceBlock` (`0x00cd7f2d` — barrotes/paneles en cruz según vecinos).
- **Incompletos en colisión en el repo**:
  - `PistonArmBlock::addCollisionShapes` (`10L` comentadas — depende de `PistonBlockEntity`).
  - `EndGatewayBlock::addCollisionShapes` (`2L` comentadas).
  - `ChalkboardBlock::getAABB` (`6L` comentadas — depende de `ChalkboardBlockEntity`).
  - `MovingBlock` (ID 250) no existe como clase (`MovingBlock::getVisualShape` `0x00cb01ad`).

---

## 4. Gráficos: `BlockGraphics`, `BlockTessellator` y `BlockEntityRenderer`

### 4.1 `BlockGraphics::initBlocks()` (`0x011d0b51`, 48,036 B) y JSON de Texturas
- **Paridad de nombres**: Los **207 bloques** registrados en `BlockGraphics::initBlocks()` (`0x011d0b51`) coinciden 1:1 con los bloques retail de `handheld/src/common/client/renderer/block/BlockGraphics.cpp`.
- **Diferencia en `assets/resource_packs/vanilla/blocks.json`** (207 claves) y `terrain_texture.json` (296 claves):
  - `end_portal` y `end_gateway` NO tienen entrada en `blocks.json`; `BlockGraphics::initBlocks()` les asigna `setBlockShape(BlockShape::END_PORTAL)` y `setBlockShape(BlockShape::END_GATEWAY)` por código (igual en 1.0.2.1 y en repo).
  - **Bug/Pendiente en `BlockGraphics.cpp:881-891`**: `BlockGraphics::getRenderLayer()` todavía delega a `getBlock()->getRenderLayer()` con el comentario `// REFACTOR TODO: Replace with line below when BlockGraphics BlockRenderLayer handling is finished`.
  - **Hacks de `setVisualShape` en `BlockGraphics.cpp`** (presentes también en 1.0.2.0): placas de presión, botones y alfombras usan `Vec3(0.4), Vec3(0.6)` y `cake` usa `(0,0,0)..(1,0.5,1)`.
- **`BlockRenderLayer`** (11 capas en `BlockGraphics.h`): `DOUBLE_SIDED (0)`, `BLEND (1)`, `WATER (2)`, `OPAQUE (3)`, `LAVA (4)`, `ENDPORTAL (5)`, `OPTIONAL_ALPHATEST (6)`, `ALPHATEST (7)`, `SEASONS_OPAQUE (8)`, `SEASONS_OPTIONAL_ALPHATEST (9)`, `ALPHATEST_SINGLE_SIDE (10)`.

### 4.2 `BlockTessellator` (`0x011df7b5`–`0x0120d331`)
Todos los **72 métodos** `BlockTessellator::tessellate*` de 1.0.2.1 existen en `handheld/src/common/client/renderer/block/BlockTessellator.cpp`, pero tienen brechas críticas por falta de `BlockEntity` y renderers:

| Método / Área | Símbolo + Dirección (1.0.2.1) | Problema en el Repo Actual (`BlockTessellator.cpp` / `.h`) |
| :--- | :--- | :--- |
| **FlowerPot** | `BlockTessellator::tessellateFlowerPotInWorld` @ `0x011edec5` (632 B) | Líneas 36 y 824–828 comentadas (`// #include "FlowerPotBlockEntity.h"`, `//TODO: rherlitz`) → **nunca renderiza la planta dentro de la maceta**. |
| **Cauldron** | `BlockTessellator::tessellateCauldronInWorld` @ `0x011f3261` (2,868 B) | Línea 43 comentada (`// #include "CauldronBlockEntity.h"`) → **no renderiza tintes ni colores de poción en el agua del caldero**. |
| **StructureVoid / StructureBlock** | `BlockTessellator::tessellateStructureVoidInWorld` @ `0x011ee17d` (304 B) | Línea 33 comentada (`// #include "StructureBlockEntity.h"`). |
| **Mesh standalone / GUI / MovingBlock** | `BlockTessellator::getMeshForBlock` @ `0x011f8de7`<br>`BlockTessellator::getMeshForBlockInWorld` @ `0x011f8bf1`<br>`BlockTessellator::renderGuiBlock` @ `0x011f8f75` | **Comentados** en `BlockTessellator.h:98-99, 109` (requeridos por `MovingBlockEntityRenderer` y `FallingBlock`). |

### 4.3 `BlockEntityRenderer` Faltantes (12 Renderers + Dispatcher)
En 1.0.2.1, `BlockEntityRenderDispatcher::init` (`0x0120050d`, 668 B) instancia **12 renderers dedicados** (mapeados por `BlockEntityRendererId` en `BlockEntityRendererId.h`), ninguno completamente restaurado en el motor común:

| `BlockEntityRendererId` | Clase en 1.0.2.1 | Constructor (`0x...`) | `render()` (`0x...`) | Tamaño `render` | Qué renderiza |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `TR_CHEST_RENDERER` / `TR_ENDERCHEST_RENDERER` | `ChestRenderer` | `0x01201dc1` | `0x01202919` | 888 B | Cofre simple, cofre doble, cofre trampa, Ender Chest y animación de tapa (`mOpenness`). |
| `TR_SIGN_RENDERER` | `SignRenderer` | `0x01205b81` | `0x01205f71` | 848 B | Cartel de pie / pared + texto de 4 líneas con `Font`. |
| `TR_MOBSPAWNER_RENDERER` | `MobSpawnerRenderer` | *(vtable)* | `0x01203f91` | 688 B | Mob giratorio en miniatura dentro de la jaula. |
| `TR_SKULL_RENDERER` | `SkullBlockRenderer` | `0x01206729` | `0x01207401` | 240 B | Calaveras (Skeleton, Wither, Zombie, Steve, Creeper, Ender Dragon con boca animada). |
| `TR_ENCHANTER_RENDERER` | `EnchantingTableRenderer` | `0x01202dc5` | `0x01203009` | 944 B | Libro flotante giratorio que abre páginas al acercarse un jugador. |
| `TR_PISTONARM_RENDERER` | `PistonBlockEntityRenderer` | `0x012051c1` | `0x01205591` | 1,316 B | Brazo de pistón interpolado durante extensión/retracción. |
| `TR_ITEMFRAME_RENDERER` | `ItemFrameRenderer` | `0x01228909` | `0x01228e1d` | 500 B | Marco + ítem/mapa rotado (8 pasos de 45°). |
| `TR_MOVINGBLOCK_RENDERER` | `MovingBlockEntityRenderer` | `0x01204251` | `0x01204ded` | 724 B | Bloque desplazándose por pistón mediante `BlockTessellator`. |
| `TR_CHALKBOARD_RENDERER` | `ChalkboardRenderer` | `0x01200cb9` | `0x01201721` | 860 B | Pizarrón EDU (1x1, 2x1, 2x3) + texto. |
| `TR_BEACON_RENDERER` | `BeaconRenderer` | `0x011ff819` | `0x011ffc31` | 300 B | Haz de luz vertical coloreado + glow alpha (`hasAlphaLayer() == true`). |
| `TR_ENDGATEWAY_RENDERER` | `EndGatewayRenderer` | `0x012034b5` | `0x01203855` | 440 B | Efecto shader de galaxia + haz magenta/morado de cooldown. |
| `TR_STRUCTUREBLOCK_RENDERER` | `StructureBlockRenderer` | `0x012079bd` | `0x01207c51` | 756 B | Caja wireframe de límites y preview de estructura. |

---

## 5. Audios de Bloques (`BlockSoundType`, `vanilla_sounds.json` y Eventos)

### 5.1 Símbolos de Sistema de Audio de Bloques en `libminecraftpe.so`
- `BlockSoundTypeFromString(std::string const&)` @ `0x011cb7d9` (1,068 B)
- `BlockSoundTypeToString(BlockSoundType)` @ `0x011cbca9` (1,116 B)
- `BlockGraphics::setSoundType(BlockGraphics&, Json::Value const&)` @ `0x011d081d` (416 B)
- `BlockGraphics::getSoundType() const` @ `0x011dda2f` (4 B)
- `EventToSoundListMap::getSound(LevelSoundEvent, BlockSoundType)` @ `0x01334ac9` (500 B)
- `SoundMapping::_getBlockSound(...)` @ `0x01336465` (1,040 B)
- `LevelRenderer::levelSoundEvent(LevelSoundEvent, Vec3 const&, int, EntityType, bool, bool)` @ `0x01269d15` (2,660 B)
- `LevelRenderer::levelEvent(LevelEvent, Vec3 const&, int)` @ `0x0126a779` (16,872 B)

### 5.2 Tabla Completa de `BlockSoundType` (`reference/1.0.2.1/vanilla_sounds.json`)

| `BlockSoundType` | Vol / Pitch base | `break` | `place` | `hit` | `step` / `fall` | `jump` | `item.use.on` | Estado en `SoundEngine.h` |
| :--- | :---: | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| `normal` | 1.0 / 1.0 | `dig.stone` (p:0.8) | `dig.stone` (p:0.8) | `step.stone` (v:0.25, p:0.5) | `step.stone` | `jump.stone` | `step.stone` (p:0.8) | Parcial (falta `jump`, `hit`) |
| `stone` | 1.0 / 1.0 | `dig.stone` (p:0.8) | `dig.stone` (p:0.8) | `step.stone` (v:0.25, p:0.5) | `step.stone` | `jump.stone` | `step.stone` (p:0.8) | Parcial |
| `wood` | 1.0 / 1.0 | `dig.wood` (p:0.8) | `dig.wood` (p:0.8) | `step.wood` (v:0.25, p:0.5) | `step.wood` | `jump.wood` | `step.wood` (p:0.8) | Parcial |
| `grass` | 1.0 / 1.0 | `dig.grass` (p:0.8) | `dig.grass` (p:0.8) | `step.grass` (v:0.25, p:0.5) | `step.grass` | `jump.grass` | `step.grass` (p:0.8) | Parcial |
| `gravel` | 1.0 / 1.0 | `dig.gravel` (p:0.8) | `dig.gravel` (p:0.8) | `step.gravel` (v:0.25, p:0.5) | `step.gravel` | `jump.gravel` | `step.gravel` (p:0.8) | Parcial |
| `sand` | 1.0 / 1.0 | `dig.sand` (p:0.8) | `dig.sand` (p:0.8) | `step.sand` (v:0.25, p:0.5) | `step.sand` | `jump.sand` | `step.sand` (p:0.8) | Parcial |
| `cloth` | 1.0 / 1.0 | `dig.cloth` (p:0.8) | `dig.cloth` (p:0.8) | `step.cloth` (v:0.25, p:0.5) | `step.cloth` | `jump.cloth` | `step.cloth` (p:0.8) | Parcial |
| `glass` | 1.0 / 1.0 | `random.glass` (p:0.8) | `step.stone` (p:0.8) | `step.stone` (v:0.25, p:0.5) | `step.stone` | `jump.stone` | `step.stone` (p:0.8) | Parcial |
| `metal` | **1.0 / 1.5** | `dig.stone` (**p:1.2**) | `dig.stone` (**p:1.2**) | `step.stone` (v:0.25, **p:0.75**) | `step.stone` | `jump.stone` | `step.anvil` (p:1.2) | **Pitch 1.5x/1.2x ausente** |
| `snow` | 1.0 / 1.0 | `dig.snow` (p:0.8) | `dig.snow` (p:0.8) | `step.snow` (v:0.25, p:0.5) | `step.snow` | `jump.snow` | `step.snow` (p:0.8) | **FALTANTE** en `SoundEngine.h` |
| `ladder` | 1.0 / 1.0 | `dig.wood` (p:0.8) | `dig.wood` (p:0.8) | `step.ladder` (v:0.25, p:0.5) | `step.ladder` | `jump.ladder` | `step.ladder` (p:0.8) | **FALTANTE** en `SoundEngine.h` |
| `slime` | 1.0 / 1.0 | `mob.slime.big` (p:0.8) | `mob.slime.big` (p:0.8) | `step.slime` (v:0.25, p:0.5) | `step.slime` | `jump.slime` | `step.slime` (p:0.8) | **FALTANTE** en `SoundEngine.h` |
| `anvil` | **0.35 / 1.0** | `dig.stone` (v:0.68, p:0.8) | `random.anvil_land` (v:0.68, p:0.8) | `step.anvil` (v:0.17, p:0.5) | `step.anvil` | `jump.anvil` | `step.stone` (v:0.68, p:0.8) | **FALTANTE** en `SoundEngine.h` |

*(Los tipos restantes del enum `BlockSoundType` son `Silent`, `Default`, `Undefined`.)*

### 5.3 Eventos de Sonido Individuales de Bloques (`vanilla_sounds.json` → `individual_event_sounds`)
Faltantes en `handheld/src-client/win/SoundEngine.h` salvo los marcados como presentes:

| Evento (`vanilla_sounds.json`) | Sonido (`sounds.json`) | Volumen | Pitch | En `SoundEngine.h` |
| :--- | :--- | :---: | :---: | :---: |
| `piston.out` / `piston.in` | `tile.piston.out` / `tile.piston.in` | `0.5` | `[0.6, 0.75]` | **FALTANTE** |
| `chest.open` / `chest.closed` | `random.chestopen` / `random.chestclosed` | `0.5` | `[0.9, 1.0]` | **FALTANTE** |
| `power.on` / `power.off` | `random.click` | `0.4` | `0.6` / `0.5` | Parcial (`random.click`) |
| `door_open` / `door_close` | `random.door_open` / `random.door_close` | — | — | Falta `door_close` |
| `anvil_land` / `anvil_use` / `anvil_break` | `random.anvil_land` / `anvil_use` / `anvil_break` | — | — | **FALTANTE** |
| `note` | `note.harp`, `note.bd`, `note.snare`, `note.hat`, `note.bassattack`, `note.bass`, `note.pling` | `3.0` | `2^((note-12)/12)` | **FALTANTE** |
| `fire` / `ignite` | `fire.fire` / `fire.ignite` | `[1.0,2.0]` / `1.0` | `[0.3,1.0]` / `[0.8,1.2]` | **FALTANTE** |
| `fizz` / `extinguish.fire` | `random.fizz` | `0.5` | `[1.8, 2.4]` | Presente (`random.fizz`) |
| `water` / `lava` / `lava.pop` | `liquid.water` / `liquid.lava` / `liquid.lavapop` | `[0.75,1.0]` / `[0.2,0.4]` | `[0.5,1.5]` / `[0.9,1.05]` | **FALTANTE** |
| `bucket.fill.*` / `bucket.empty.*` | `bucket.fill_water`, `bucket.empty_water`, `bucket.fill_lava`, `bucket.empty_lava` | `1.0` | `1.0` | **FALTANTE** |
| `portal` | `portal.portal` / `portal.trigger` | `0.5` | `[0.8, 1.2]` | **FALTANTE** |
| `explode` | `random.explode` | `4.0` | `[0.84, 1.56]` | Presente |

---

## 6. Comportamientos: Fluidos, Redstone (`CircuitSystem`), Bloques Incompletos y `BlockEntity`

### 6.1 Fluidos (`LiquidBlock`, `LiquidBlockDynamic`, `LiquidBlockStatic`)

| Símbolo en `libminecraftpe.so` | Dirección | Regla 1:1 verificada | Estado en Repo |
| :--- | :--- | :--- | :--- |
| `LiquidBlock::getTickDelay(BlockSource&) const` | `0x00cc577d` (58 B) | `MaterialType::Water (5)` → **`5` ticks**. `MaterialType::Lava (6)` → **`10` ticks** si `Dimension::isUltraWarm()` (Nether), **`30` ticks** en Overworld. Otro → `0`. | OK en `LiquidBlock.cpp` |
| `LiquidBlock::getHeightFromData(int)` | `0x00cc52dd` (36 B) | Si `data > 7`: `1.0f / 9.0f` (`0.11111111f`). Si no: `(data + 1) / 9.0f`. | OK |
| `LiquidBlockDynamic::tick(...)` | `0x00cc64e9` (1,048 B) | Profundidad máx `7`; caída por paso: `1` para agua y lava en Nether (`isUltraWarm`), `2` para lava en Overworld (`cmp r8, #2`). Si lava cae sobre agua, convierte en `Block::mStone`. | OK en clase; falta scheduling completo de `BlockTickingQueue` en cliente |
| `LiquidBlock::solidify(...)` | `0x00cc5eb1` (180 B) | Lava tocando agua lateral/arriba: si `data == 0` (fuente) → `Block::mObsidian`, si `data <= 4` → `Block::mCobblestone`, y llama `emitFizzParticle`. | `emitFizzParticle` (`7L`) y `animateTick` (`30L`) **comentados** en `LiquidBlock.cpp` |
| `LiquidBlock::trySpreadFire(...)` | `0x00cc4fd1` (780 B) | Lava estática prende bloques inflamables cercanos al azar en `tick()`. | OK en clase |
| `LiquidBlock::handleEntityInside(...)` | `0x00cc5365` (86 B) | Aplica `_getFlow(region, pos) * 0.5f` a la velocidad/corriente de la entidad. | Verificar en física del jugador/ítems |

### 6.2 Sistema Redstone / `CircuitSystem` (**100% Faltante en el Repo**)

En `libminecraftpe.so` 1.0.2.1 existe un motor completo basado en grafo de circuitos (14 clases) que reemplaza el redstone clásico basado en vecinos recursivos. Todos los bloques redstone del repo tienen `#include "world/redstone/circuit/..."` comentado:

| Clase (100% ausente en repo) | Vtable (`0x...`) | Métodos clave + Dirección | Rol en el sistema |
| :--- | :---: | :--- | :--- |
| `CircuitSystem` | *(sin vtable)* | `CircuitSystem()` `0x00dc75c1`, `evaluate()` `0x00dc75f3` (288 B), `evaluateComponents(bool)` `0x00dc774f`, `cacheValues()` `0x00dc7713`, `checkLocks()` `0x00dc77d1`, `createComponent(...)` `0x00dc7a5d`, `setStrength(...)`, `removeComponents(...)` | Dueño de la simulación redstone por `Dimension`; actualiza todos los circuitos cada tick. |
| `CircuitSceneGraph` | *(sin vtable)* | `CircuitSceneGraph()` `0x00dc347d` (678 B), `add(...)` `0x00dc436b` (360 B), `addIfPoweredBlockAt(...)` `0x00dc5e2d` (224 B) | Grafo de dependencias entre componentes (pending adds, removals, chunk unload/load). |
| `BaseCircuitComponent` | `0x01daab68` | ctor `0x00dc7c69`, `calculateValue` `0x00dc7f21` (122 B), `addSource` `0x00dc7d83`, `allowConnection` `0x00dc805b` | Clase base con fuerza (`mStrength`), dirección (`mDirection`), fuentes (`mSources`). |
| `ProducerComponent` | `0x01daae48` | ctor `0x00dc8f69`, `evaluate` `0x00dc8fbf`, `allowConnection` `0x00dc8f97`, `allowAttachments` `0x00dc8f91` | Fuentes: `Lever`, `Button`, `PressurePlate`, `RedstoneBlock`, `DetectorRail`, `DaylightDetector`, `TripWireHook`, `TrappedChest`. |
| `ConsumerComponent` | `0x01daad10` | ctor `0x00dc89c5`, `addSource` `0x00dc8abd` (346 B), `evaluate` `0x00dc8a47` (118 B), `isSecondaryPowered` `0x00dc8c61` | Consumidores: `RedstoneLamp`, `Door`, `TrapDoor`, `FenceGate`, `Dispenser`, `Dropper`, `Hopper`, `NoteBlock`, `TNT`, `Skull`, `StructureBlock`. |
| `TransporterComponent` | `0x01daaff4` | ctor `0x00dca865`, `allowConnection` `0x00dca885` (728 B), `addSource` `0x00dcad75` (228 B), `cacheValues` `0x00dcae59`, `evaluate` `0x00dcae93` | `RedStoneWireBlock` (transporte con atenuación -1 por bloque, máx 15). |
| `CapacitorComponent` | `0x01daac38` | ctor `0x00dc83a1`, `getBaseType` `0x00dc83f5` | Base para elementos con retardo/memoria (torches, repeaters, comparators, observers). |
| `RepeaterCapacitor` | *(subclase Capacitor)* | ctor `0x00dca08d` (76 B) — 21 símbolos | `RepeaterBlock`: retardo 1–4 redstone ticks (2–8 game ticks) + bloqueo lateral (`checkLocks`). |
| `ComparatorCapacitor` | *(subclase Capacitor)* | ctor `0x00dc8411` (60 B) — 21 símbolos | `ComparatorBlock`: modos Compare y Subtract + lectura de `getComparatorSignal` de contenedores. |
| `RedstoneTorchCapacitor` | *(subclase Capacitor)* | ctor `0x00dc90dd` (48 B) — 17 símbolos | `RedstoneTorchBlock`: inversor con retardo de 1 redstone tick y burnout. |
| `PulseCapacitor` | *(subclase Capacitor)* | ctor `0x00dc9019` (36 B) — 11 símbolos | `ObserverBlock`: pulso de 1 tick al detectar cambio de bloque enfrente. |
| `PistonConsumer` | *(subclase Consumer)* | ctor `0x00dc8c69` (36 B) — 10 símbolos | `PistonBlock`: consumidor especial que ignora señal desde su cara frontal (`mBlockedFace`). |
| `PoweredBlockComponent` | *(subclase Base)* | `hasChildrenSource` `0x00dc8f65` — 10 símbolos | Bloques sólidos opacos energizados fuerte/débilmente que transmiten señal. |
| `BaseRailTransporter` | `0x01daabd0` | `addSource` `0x00dc80d9` (566 B), `allowConnection` `0x00dc8079`, `evaluate` `0x00dc830f` | `PoweredRailBlock` y `ActivatorRailBlock` (propagan energía hasta 8 raíles). |

### 6.3 Catálogo Completo de las 25 `BlockEntity` (`BlockEntity::initBlockEntities()` `0x00c9ecb5` y `BlockEntityFactory::createBlockEntity()` `0x00c9e531`)

Solo **4** están instanciadas en el `switch` de `handheld/src/common/world/level/block/entity/BlockEntity.cpp:50-63` (`Furnace`, `Chest`, `Sign`, `NetherReactor`), y las 4 están incompletas. **21 tipos están ausentes**:

| ID Enum | String NBT (`setId`) | Clase C++ (1.0.2.1) | Estado Repo | Métodos (1.0.2.1) | Claves NBT verificadas (`load`/`save`) | Símbolos clave + Constantes verificadas |
| :---: | :--- | :--- | :--- | :---: | :--- | :--- |
| `1` | `"Furnace"` | `FurnaceBlockEntity` | **INCOMPLETO** (128 L) | 38 | `Items`, `Slot`, `BurnTime`, `CookTime`, `BurnDuration`, `CustomName` | `load` `0x00cacb55`, `save` `0x00cad185`, `tick` `0x00cad745`. Falta `getRedstoneSignalFromContainer`, hopper push/pull (`canPullOutItem`/`canPushInItem`). |
| `2` | `"Chest"` | `ChestBlockEntity` | **INCOMPLETO** (91 L) | 58 | `pairx`, `pairz`, `Items`, `CustomName` | `load` `0x00ca57d1`, `save` `0x00ca5ead`, `tick` `0x00ca6529`, `triggerEvent` `0x00ca6a89`. Faltan: cofres dobles (`pairWith`/`unpair`), animación de tapa, `TrappedChest` signal, `unpackLootTable`, `getRedstoneSignalFromContainer`. |
| `3` | `"NetherReactor"` | `NetherReactorBlockEntity` | Presente (293 L) | 3 | `IsInitialized`, `Progress`, `HasFinished` | `load` `0x00cb1e49`, `save` `0x00cb20a1`. |
| `4` | `"Sign"` | `SignBlockEntity` | **INCOMPLETO** (64 L) | 12 | `Text1`, `Text2`, `Text3`, `Text4`, `text` | `load` `0x00cb5981`, `save` `0x00cb5665`, `setMessage` `0x00cb5f91`. Falta `SignRenderer` y paquetes update. |
| `5` | `"MobSpawner"` | `MobSpawnerBlockEntity` + `BaseMobSpawner` | **FALTANTE** | 7 (+`BaseMobSpawner`) | *(delegado a `BaseMobSpawner`)* `[PENDIENTE]` | ctor `0x00cafe59`, `load` `0x00caff99`, `save` `0x00caffb1`, `tick` `0x00caffd1`; `BaseMobSpawner::tick` `0x00c50e21` (2,032 B; rango 16, delay min 200, max 800, spin 1000). |
| `6` | `"Skull"` | `SkullBlockEntity` | **FALTANTE** | 13 | `SkullType`, `Rot`, `MouthMoving` | `load` `0x00cb64a5`, `save` `0x00cb6239`, `tick` `0x00cb6813` (anima boca de Dragon Head con señal redstone). |
| `7` | `"FlowerPot"` | `FlowerPotBlockEntity` | **FALTANTE** | 8 | `item`, `mData` | `load` `0x00cabf65`, `save` `0x00cabda9`. Requerido por `FlowerPotBlock::use` y `BlockTessellator::tessellateFlowerPotInWorld`. |
| `8` | `"BrewingStand"` | `BrewingStandBlockEntity` | **FALTANTE** | 30 | `Items`, `Slot`, `CookTime`, `CustomName` | ctor `0x00ca1991`, `load` `0x00ca1f21`, `save` `0x00ca23ad`, `tick` `0x00ca27c3` (**`brewTime = 400` ticks** = 20 s), `brew` `0x00ca28c5`. 4 slots en 1.0.2.1 (1 ingrediente + 3 botellas; sin blaze powder en 1.0). |
| `9` | `"EnchantTable"` | `EnchantingTableEntity` | **FALTANTE** | 7 | `CustomName` | ctor `0x00ca9da9`, `load` `0x00caa22d`, `save` `0x00caa3ed`, `tick` `0x00ca9ee1` (688 B; anima `mOpen`/`mRot`/`mFlip` del libro hacia el jugador cercano con floats `0.1`, `0.02`, `0.2`, `0.4`). |
| `10` | `"DaylightDetector"` | `DaylightDetectorBlockEntity` | **FALTANTE** | 2 | *(sin NBT propio)* | `tick` `0x00ca8719` (140 B; llama `DaylightDetectorBlock::updateSignalStrength` cada 20 ticks). |
| `11` | `"Music"` | `MusicBlockEntity` | **FALTANTE** | 5 | `note` | `load` `0x00cb1b6d`, `save` `0x00cb1a7d`, `playNote` `0x00cb1c89` (164 B; nota `0..24`, instrumento según material del bloque inferior). |
| `12` | `"Comparator"` | `ComparatorBlockEntity` | **FALTANTE** | 6 | `OutputSignal` | `load` `0x00ca83c5`, `save` `0x00ca82d9`, `tick` `0x00ca84ad` (344 B; sincroniza señal con `ComparatorCapacitor`). |
| `13` | `"Dispenser"` | `DispenserBlockEntity` | **FALTANTE** | 17 | `Items`, `Slot`, `CustomName` | ctor `0x00ca87b5`, `load` `0x00ca8f6d`, `save` `0x00ca9331` (9 slots, selección aleatoria de slot no vacío). |
| `14` | `"Dropper"` | `DropperBlockEntity` | **FALTANTE** | 10 | *(hereda de `DispenserBlockEntity`)* | ctor `0x00ca97c9`, `pushOutItems` `0x00ca98b5` (inserta en contenedor frontal o suelta `ItemEntity`). |
| `15` | `"Hopper"` | `HopperBlockEntity` | **FALTANTE** | 21 | `Items`, `Slot`, `CustomName`, `TransferCooldown` | ctor `0x00cade0d`, `load` `0x00cae14d`, `save` `0x00cae5f1`, `tick` `0x00cae0b1` (5 slots; `TransferCooldown = 8` ticks; `pullInItems`/`pushOutItems` vía `Hopper` base). |
| `16` | `"Cauldron"` | `CauldronBlockEntity` | **FALTANTE** | 30 | `Items`, `Slot`, `PotionId`, `IsSplash`, `PotionType`, `CustomColor`, `CustomName` | ctor `0x00ca2ac5`, `load` `0x00ca3071`, `save` `0x00ca3869`, `tick` `0x00ca3e21`. Soporta agua teñida (armadura de cuero) y pociones almacenadas (flechas con efecto). |
| `17` | `"ItemFrame"` | `ItemFrameBlockEntity` | **FALTANTE** | 17 | `Item`, `ItemRotation`, `ItemDropChance` | ctor `0x00caeef9`, `load` `0x00caf2a5`, `save` `0x00caf62d`, `tick` `0x00caf165` (8 rotaciones; señal comparador `1..8`). |
| `18` | `"PistonArm"` | `PistonBlockEntity` | **FALTANTE** | 31 | `Progress`, `LastProgress`, `State`, `NewState`, `Sticky`, `AttachedBlocks`, `BreakBlocks` | ctor `0x00cb230d` (toma `bool isSticky` en `BlockEntityFactory` `0x00c9e72c`), `load` `0x00cb243d`, `save` `0x00cb2abd`, `tick` `0x00cb36c9` (1,924 B), `_attachedBlockWalker` `0x00cb44b5` (900 B; límite de empuje 12 bloques + slime blocks). |
| `19` | `"MovingBlock"` | `MovingBlockEntity` | **FALTANTE** | 15 | `movingBlockId`, `movingBlockData`, `pistonPosX`, `pistonPosY`, `pistonPosZ`, `movingEntity` | ctor `0x00cb0269`, `load` `0x00cb03e9`, `save` `0x00cb09b1`, `tick` `0x00cb18c1`, `moveCollidedEntities` `0x00cb1155` (1,900 B; empuja entidades y lanza en slime). |
| `20` | `"ChalkboardBlock"` | `ChalkboardBlockEntity` | **FALTANTE** | 23 | `[PENDIENTE]` (EDU) | `load` `0x00ca4769`, `save` `0x00ca46a1`. |
| `21` | `"Beacon"` | `BeaconBlockEntity` | **FALTANTE** | 33 | `[PENDIENTE]` (`primary`, `secondary`, `levels` a verificar en `load`/`save`) | ctor `0x00c9c82d`, `load` `0x00c9d481`, `save` `0x00c9d29d`, `tick` `0x00c9ca91` (536 B), `_checkShape` `0x00c9cca9` (456 B; pirámide niveles 1–4 de hierro/oro/diamante/esmeralda), `_applyEffects` `0x00c9ce81` (864 B). |
| `22` | `"EndPortal"` | `EndPortalBlockEntity` | **FALTANTE** | 1 | *(sin NBT propio)* | ctor `0x00c9e774` (usado para disparar render del shader de End Portal). |
| `23` | `"EnderChest"` | `ChestBlockEntity` (instanciado con `BlockEntityType::EnderChest`, `"EnderChest"`, `TR_ENDERCHEST_RENDERER`) | **FALTANTE** en `createBlockEntity` | *(usa `ChestBlockEntity`)* | *(inventario reside en `Player::mEnderChestInventory`)* | `BlockEntityFactory::createBlockEntity` @ `0x00c9e794`. |
| `24` | `"EndGateway"` | `EndGatewayBlockEntity` | **FALTANTE** | 26 | `Age`, `ExitPortal`, `ExactTeleport` | `load` `0x00caa74d`, `save` `0x00caa9d5`, `tick` `0x00caacb7` (344 B), `triggerCooldown` `0x00cab1a5`, `triggerEvent` `0x00cab1db`. |
| `32` | `"StructureBlock"` | `StructureBlockEntity` | **STUB VACÍO** (9 L en `.h`, sin `.cpp`) | 37 | `data`, `x/y/zStructureOffset`, `x/y/zStructureSize`, `structureName`, `metadata`, `ignoreEntities`, `showAir`, `settingsIntegrity`, `settingsMirror`, `settingsRotation`, `settingsSeed`, `showBoundingBox`, `isPowered` | `load` `0x00cb7c01`, `save` `0x00cb8ad9`, `tick` `0x00cb98ed`. |

---

## 7. Inventario Completo de Bloques con Métodos Deshabilitados en `handheld/src/common/world/level/block/`

Resumen exhaustivo de los **76 archivos** de bloque en el repo actual cuyas funciones contienen lógica comentada por dependencias faltantes (`CircuitSystem`, `BlockEntity`, `ParticleType`, `Spawner`, `EntityFactory`, `BlockTickingQueue`):

### Grupo A — Dependientes de `CircuitSystem` (Redstone — 26 archivos)
- `ActivatorRailBlock.cpp` (includes redstone/ticking)
- `BasePressurePlateBlock.cpp`: `checkPressed`, `entityInside`, `onLoaded`
- `BaseRailBlock.cpp`: `_createCircuitComponent` (`17L`), `onRedstoneUpdate` (`6L`)
- `ButtonBlock.cpp`: `_buttonPressed`, `_buttonUnpressed`, `_checkPressed`, `onLoaded`, `use`
- `ComparatorBlock.cpp`: `_installCircuit` (`9L`), `_refreshOutputState` (`13L`), `use` (`8L`)
- `DaylightDetectorBlock.cpp`: `onLoaded`, `onRemove`, `updateSignalStrength` (`10L`), `use` (`6L`)
- `DetectorRailBlock.cpp`: `entityInside`, `getComparatorSignal`, `handlePressed`, `onLoaded`
- `DiodeBlock.cpp`: `checkTickOnNeighbor` (`7L`), `getInputSignal` (`8L`), `onRedstoneUpdate`
- `DoorBlock.cpp`: `neighborChanged`, `onLoaded` (`7L`), `onRedstoneUpdate`, `setOpen`, `tick`
- `FenceGateBlock.cpp`: `_onOpenChanged`, `onLoaded` (`6L`), `use`
- `LeverBlock.cpp`: `onLoaded`, `onRemove`, `use`
- `NoteBlock.cpp`: `attack`, `onLoaded`, `onRedstoneUpdate` (`6L`), `triggerEvent`, `use`
- `ObserverBlock.cpp`: `neighborChanged` (`7L`), `onLoaded`, `onPlace`
- `PistonBlock.cpp`: `getSecondPart`, `neighborChanged` (`9L`), `onLoaded`
- `PistonArmBlock.cpp`: `addCollisionShapes` (`10L`), `asItemInstance`, `neighborChanged` (`6L`)
- `PoweredRailBlock.cpp` (includes redstone)
- `RedstoneBlock.cpp` (includes `ProducerComponent`)
- `RedstoneLampBlock.cpp`: `onLoaded`, `onRedstoneUpdate` (`9L`), `tick` (`7L`)
- `RedstoneTorchBlock.cpp`: `animateTick` (`6L`), `onRedstoneUpdate`
- `RedStoneWireBlock.cpp`: `animateTick` (+ cableado de `TransporterComponent`)
- `RepeaterBlock.cpp`: `animateTick`, `onLoaded`, `onPlace`, `updateDelay`
- `SlabBlock.cpp` / `StairBlock.cpp` (includes `PoweredBlockComponent`)
- `TntBlock.cpp`: `destroy`, `dispense` (`7L`), `onExploded`, `onLoaded`, `use`
- `TrapDoorBlock.cpp`: `_toggleOpen`, `onLoaded` (`6L`)
- `TripWireBlock.cpp` (`checkPressed`) & `TripWireHookBlock.cpp`: `calculateState`, `onLoaded`, `playSound`

### Grupo B — Dependientes de `BlockEntity` (17 archivos)
- `BeaconBlock.cpp`: `use` (`3L`)
- `BrewingStandBlock.cpp`: `animateTick`, `getComparatorSignal`, `onRemove` (`10L`), `use`
- `CauldronBlock.cpp`: `use` (**`75L` comentadas** — tintes, pociones, botellas, cubos), `_useInventory` (`10L`), `handleRain`, `animateTick`, `_spawnCauldronEvent`, `spawn*Particles`
- `ChalkboardBlock.cpp`: `_getShape`, `asItemInstance`, `getAABB`, `getBlockEntity`, `getVisualShape`, `neighborChanged`, `playerWillDestroy`, `use`
- `ChestBlock.cpp`: `getComparatorSignal`, `getSecondPart`, `onLoaded`, `onMove`, `onRemove` (`12L`), `updateSignalStrength`, `use` (`7L`)
- `DispenserBlock.cpp`: `dispenseFrom` (`13L`), `ejectItem`, `getComparatorSignal`, `onLoaded`, `onRedstoneUpdate`, `onRemove` (`11L`), `use` (`6L`)
- `DropperBlock.cpp`: `dispenseFrom` (`11L`)
- `EnchantingTableBlock.cpp`: `use` (`// TODO: rherlitz`)
- `EndGatewayBlock.cpp`: `addCollisionShapes`, `animateTick` (`7L`)
- `EnderChestBlock.cpp`: `animateTick` (+ falta `BlockEntityType::EnderChest` en `createBlockEntity`)
- `FlowerPotBlock.cpp`: `getFlowerPotEntity`, `onRemove`, `playerWillDestroy`, `use` (`7L`)
- `FurnaceBlock.cpp`: `animateTick` (`13L`), `getComparatorSignal`, `onRemove` (`10L`), `use`
- `HopperBlock.cpp`: `_installCircuit`, `getComparatorSignal`, `isTurnedOn`, `onLoaded`, `onRedstoneUpdate`, `onRemove` (`17L`), `use`
- `ItemFrameBlock.cpp`: `_addMapCollection`, `_checkAchievements` (`22L`), `_getItemFrame`, `asItemInstance`, `attack`, `getComparatorSignal`, `playerWillDestroy`, `spawnResources`, `use` (`12L`)
- `SkullBlock.cpp`: `_updatedDragonCircuit`, `_witherSkullTester`, `asItemInstance`, `checkMobSpawn` (`12L` — invocación del Wither), `onRemove`, `playerWillDestroy`
- `StructureBlock.cpp`: `asItemInstance`, `onLoaded`, `onRedstoneUpdate`, `use`

### Grupo C — Interacciones, Partículas, Spawns y Físicas Deshabilitadas (33 archivos)
- `AnvilBlock.cpp`: `onLand`, `use` (UI de yunque)
- `BedBlock.cpp`: `neighborChanged`, `use` (`15L` — dormir, explosión en Nether/End)
- `BeetrootBlock.cpp`, `CocoaBlock.cpp`, `DeadBush.cpp`, `DoublePlantBlock.cpp`, `OreBlock.cpp`, `TopSnowBlock.cpp`: drops/spawnResources comentados
- `BorderBlock.cpp`: `animateTick` (`7L`)
- `BushBlock.cpp`: `checkAlive`
- `CactusBlock.cpp`: `entityInside` (daño contacto)
- `CakeBlock.cpp`: `getResourceCount`, `neighborChanged`
- `ChorusPlantBlock.cpp`: `neighborChanged`; `ChorusFlowerBlock.cpp`: sonidos comentados
- `DragonEggBlock.cpp`: `_teleport` (partículas de teletransporte)
- `EndPortalBlock.cpp`: `animateTick`, `entityInside`, `onFallOn`
- `EndPortalFrameBlock.cpp`: `use` (colocación de Eye of Ender / activación portal)
- `EndRodBlock.cpp`, `HeavyBlock.cpp`, `MyceliumBlock.cpp`, `ObsidianBlock.cpp` (`poofParticles` `11L`), `RedStoneOreBlock.cpp`, `TorchBlock.cpp`, `SpongeBlock.cpp`: partículas comentadas
- `FenceBlock.cpp`: `use` (atar correas / `LeashFenceKnotEntity`)
- `FireBlock.cpp`: `tick` (`1L`)
- `IceBlock.cpp`: `playerWillDestroy`, `tick`
- `LiquidBlock.cpp`: `animateTick` (`30L`), `emitFizzParticle` (`7L`)
- `MonsterEggBlock.cpp`: `spawnResources` (spawn Silverfish)
- `PortalBlock.cpp`: `animateTick`, `entityInside`, `onRemove`, `tick` (`17L` — spawn Zombie Pigman), `trySpawnPortal`
- `PumpkinBlock.cpp`: `_canSpawnGolem` (`13L` — Iron/Snow Golem), `dispense`
- `SlimeBlock.cpp`: `updateEntityAfterFallOn` (`1L`)
- `StonecutterBlock.cpp` / `WorkbenchBlock.cpp`: `use` (delegado hoy en `renderer.cpp`)
- `VineBlock.cpp`: `neighborChanged`
- `WaterlilyBlock.cpp`: `entityInside` (colisión con barco)
- `WebBlock.cpp`: `entityInside` (`4L` — `makeStuckInWeb`)

---

## 8. Elementos `[PENDIENTE]` para Desensamblado Fino Posterior

Los siguientes detalles internos de subrutinas extensas quedaron marcados explícitamente como `[PENDIENTE]` para su portado 1:1 en fase de implementación:
1. **`[PENDIENTE]`** Claves NBT exactas de `BeaconBlockEntity::load/save` (`0x00c9d481` / `0x00c9d29d`), `BaseMobSpawner::load/save` (`0x00c50d2d`) y `ChalkboardBlockEntity::load/save` (`0x00ca4769` / `0x00ca46a1`).
2. **`[PENDIENTE]`** Tabla completa de recetas de `BrewingStandBlockEntity::brew` (`0x00ca28c5`) y lógica interna de `PotionBrewing`.
3. **`[PENDIENTE]`** Desensamblado completo de las funciones de grafo `CircuitSceneGraph::update` y `PistonBlockEntity::_attachedBlockWalker` (`0x00cb44b5`, 900 B) / `PistonBlockEntity::tick` (`0x00cb36c9`, 1,924 B) al portar `world/redstone/`.
4. **`[PENDIENTE]`** Verificación de cada valor individual de `setLightBlock` en `Block::initBlocks()` (aunque el binario coincide con `Block.cpp` en los bloques verificados: agua=3, lava=15, hojas=1, telaraña=1, spawner=0, hielo=3, invisibleBedrock=15, brewing_stand=3, cauldron=3, anvil=3, hopper=3, slime=0, carpet=0).
5. **`[PENDIENTE]`** Detalles de `ShearsItem::canDestroySpecial` (`0x00c39195`) / `getDestroySpeed` (`0x00c391b9`) para hojas y enredaderas exactas.
