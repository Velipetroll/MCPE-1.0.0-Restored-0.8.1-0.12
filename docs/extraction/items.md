# Extracción 1:1 de Ítems — MCPE 1.0.2.1 vs Código Actual (`retry`)

> **Fuentes verificadas (cero aproximaciones):**
> - Binario ARMv7 Thumb-2: `reference/1.0.2.1/libminecraftpe.so` (símbolos `.dynsym` + relocalizaciones `.rel.dyn`/`.rel.plt` + desensamblado `llvm-objdump --triple=thumbv7-none-linux-androideabi`).
> - Datos JSON oficiales: `reference/1.0.2.1/items.json`, `reference/1.0.2.1/sounds.json`, `reference/1.0.2.1/vanilla_sounds.json`, `reference/1.0.2.1/sounds_system.md`, `assets/resource_packs/vanilla/items_client.json`, `assets/resource_packs/vanilla/items_offsets_client.json`, `assets/resource_packs/vanilla/textures/item_texture.json`, `assets/behavior_packs/vanilla/entities/*.json`.
> - Código base inspeccionado: `handheld/src/common/world/item/Item.h`, `Item.cpp`, `ChorusFruit.cpp`, `FoodItemComponent.cpp`, `handheld/src/common/world/crafting/CraftingRecipes.cpp`, `handheld/src-client/win/ProjectileTntSystem.h`, `handheld/src-client/win/renderer.cpp`.

---

## 1. Resumen Ejecutivo y Brecha Respecto al Código Actual

| Métrica | MCPE 1.0.2.1 (Binario) | Código Actual (`retry`) | Brecha |
| :--- | ---: | ---: | :--- |
| Ítems no-bloque en `Item::registerItems()` (`0x00c101f1`) | **182** | **46** activos en `Item.cpp` + **93** stubs base `Item` en `CraftingRecipes.cpp` | **43 completamente faltantes**, **93 stubs sin subclase**, **45 incompletos** (solo `clay_ball` tiene `initClientData`) |
| Ítems EDU (`#ifdef MCPE_EDU`) | **3** clases compiladas (`ChalkboardItem`, `PortfolioBookItem`, `CameraItemComponent`), no registradas en build vanilla | Comentadas en `Item.cpp` (`#ifdef MCPE_EDU`) | Opcional EDU (`board`=454, `portfolio`=456, `camera`=498) |
| Ítems de bloques especiales en `Item::addBlockItems()` (`0x00c2f2b1`) | **41** registros explícitos + bucle `1..255` (`BlockItem`) | **0** (`Item::addBlockItems()` 100% comentado; `CraftingRecipes.cpp` usa `CraftingBlockItem` genérico) | **41** registros especiales y **8** subclases `BlockItem` faltantes |
| Subclases de `Item` (vtables `0x01d90c94..0x01d9495c` + `WoodSlabBlock::Item`) | **57** subclases | **1** (`ChorusFruit`, incompleta: sin cooldown ni `LevelEvent 1018`) | **56 subclases faltantes** |
| Componentes de ítems (`FoodItemComponent`, `SeedItemComponent`, `CameraItemComponent`) | **3** | **1** (`FoodItemComponent`) | Faltan `SeedItemComponent` (comentado en `Item.h`) y `CameraItemComponent` |
| `Item::initClientData()` (`0x00c26095`) | Configura iconos/categorías/flags + carga `items_client.json` y `items_offsets_client.json` | Solo `Item::mClay->setIcon("clay_ball")` activo; el resto comentado | **181 ítems** sin `initClientData` ni offsets JSON |
| `Item::initCreativeItems()` (`0x00c18d15`) | Población completa de `mCreativeList` | 100% comentado en `Item.cpp` | Pendiente restaurar lista creativa completa |
| Catálogo de Pociones (`Potion::initPotions()` `0x00bbf67d`) | **37** pociones (IDs `0..36`, incluida `Wither` #36) | Sin clase `Potion` ni `PotionItem` | **37 pociones faltantes** |
| Proyectiles y entidades lanzables | Sistema data-driven `ProjectileComponent` (`0x00b11ced`) + 15+ clases y JSONs en `entities/*.json` | `ProjectileTntSystem.h` solo implementa `ArrowEntity` (usado como hack incluso para `Snowball` y `Egg` a velocidad `30.0f` en `renderer.cpp:6308`) y `PrimedTntEntity` | Faltan **todos** los proyectiles reales salvo flecha/TNT aproximados |

### Discrepancias críticas detectadas en el código actual (`CraftingRecipes.cpp` / `Item.cpp` / `renderer.cpp`)
1. **Nombres internos erróneos en `CraftingRecipes.cpp`**: `Item::mDoor_wood` se registra como `"door_wood"` (`maxStackSize=1`) y `Item::mDoor_iron` como `"door_iron"` (`maxStackSize=1`), mientras en 1.0.2.1 (`0x00c10d12`, `0x00c10d8e`, `DoorItem::DoorItem` `0x00c01241`) son `"wooden_door"` e `"iron_door"` con `maxStackSize = 64` (`0x40`).
2. **Durabilidad de caña de pescar (`FishingRodItem`)**: En MCPE 1.0.2.1 (`0x00c0a99a`, `mov.w r1, #0x180`), `maxDamage = 384` (no `64` como en Java).
3. **`ChorusFruit` incompleto**: `handheld/src/common/world/item/ChorusFruit.cpp` no sobreescribe `getCooldownType()` (`CooldownType::ChorusFruit = 0`, `0x00bd5381`), `getCooldownTime()` (`20` ticks, `0x00bd5385`), ni emite `LevelEvent 1018` (`0x3fa` `mob.endermen.portal`, `0x00bd51f9`).
4. **Semillas inoperantes**: `wheat_seeds`, `pumpkin_seeds`, `melon_seeds`, `nether_wart`, `beetroot_seeds`, `carrot`, `potato` definen bloque `"seed"` en `items.json`, pero `SeedItemComponent` está comentado en `Item.h:15,33,386,543`.
5. **Proyectiles en `renderer.cpp`**: `Snowball` y `Egg` llaman `ProjectileTntSystem::spawnArrow(..., 30.0f, 0, true)` (`renderer.cpp:6308`), y `ArrowEntity` usa drag en agua `0.80f` en lugar de `0.60f` (`ProjectileComponent` `0x00b11dfe`: `0x3f19999a`).

---

## 2. Constantes Base de `Item`, `Tier`, `ArmorMaterial` y `EnchantSlot`

### 2.1 Valores por defecto de `Item::Item(std::string const&, short)` (`0x00c31a59`)
- `mId = id + 256` (almacenado en `+0x12`), `m_maxStackSize = 64` (`0x40` en `+0x04`), `m_textureAtlasFile = "atlas.items"`, `m_frameCount = 1` (`+0x0c`), `m_animatesInToolbar = false` (`+0x10`).
- `mIsMirroredArt = false`, `mMaxDamage = 0` (`+0x1e`), `mIsGlint = false`, `mHandEquipped = false`, `mIsStackedByData = false`, `mMaxUseDuration = 0` (`+0x24`), `mExplodable = true`, `mShouldDespawn = true` (`0x0101` en `+0x28`), `mBlockId = BlockID::AIR`, `mUseAnim = None (0)`, `mCreativeCategory = Miscellaneous (4)` (`+0x2c`), `mRenderingAdjScale = 1.0f` (`0x3f800000`).
- `Item::getDamageChance(int unbreaking)` (`0x00c32d89`): `100 / (unbreaking + 1)`.
- `Item::destroySpeedBonus(ItemInstance const*)` (`0x00c31a1d`): Si `inst == nullptr` retorna `1.0f`; si `EnchantUtils::getEnchantLevel(15 /*Digging/Efficiency*/, *inst) >= 1` retorna `lvl * lvl + 1.0f`; en caso contrario `0.0f`.
- `Item::getEnchantSlot()` (`0x00c32d25`): Retorna `0x7fff` (`All`) para `Item::mBook` y `Item::mEnchanted_book`, `0` para el resto. `Item::getEnchantValue()` (`0x00c32d65`): Retorna `1` para `Item::mBook`, `0` para el resto.

### 2.2 `Item::Tier` (Inicializador estático en `0x00762a20..0x00762aa0`, BSS `0x01e9b770..0x01e9b7c0`)

| Tier | Símbolo (BSS) | `mLevel` | `mUses` (`maxDamage`) | `mSpeed` | `mDamage` (bonus) | `mEnchantmentValue` | Repair Item (`Item::Tier::getTierItem` `0x00c0e369`) |
| :--- | :--- | ---: | ---: | ---: | ---: | ---: | :--- |
| `WOOD` | `Item::Tier::WOOD` (`0x01e9b770`) | `0` | `59` (`0x3b`) | `2.0f` | `0` | `15` (`0xf`) | `Block::mWoodPlanks` (check `mLevel==0 && mSpeed==2.0f`) |
| `STONE` | `Item::Tier::STONE` (`0x01e9b784`) | `1` | `131` (`0x83`) | `4.0f` (`0x40800000`) | `1` | `5` | `Block::mStone` (`0x00c0e39e`, GOT `Block::mStone`) |
| `IRON` | `Item::Tier::IRON` (`0x01e9b798`) | `2` | `250` (`0xfa`) | `6.0f` (`0x40c00000`) | `2` | `14` (`0xe`) | `Item::mIronIngot` |
| `DIAMOND` | `Item::Tier::DIAMOND` (`0x01e9b7ac`) | `3` | `1561` (`0x619`) | `8.0f` (`0x41000000`) | `3` | `10` (`0xa`) | `Item::mDiamond` |
| `GOLD` | `Item::Tier::GOLD` (`0x01e9b7c0`) | `0` | `32` (`0x20`) | `12.0f` (`0x41400000`) | `0` | `22` (`0x16`) | `Item::mGoldIngot` (`mLevel==0 && mSpeed!=2.0f`) |

### 2.3 `ArmorItem::ArmorMaterial` (Inicializador NEON en `0x0075f8ea..0x0075f9de`, `ArmorItem::mHealthPerSlot` en `0x01cbbe84`)
- `ArmorItem::mHealthPerSlot[4]` (`0x01cbbe84`): `[11, 16, 15, 13]` (`Head=0`, `Torso=1`, `Legs=2`, `Feet=3`).
- `ArmorItem::ArmorMaterial::getHealthForSlot(slot)` (`0x00bcd729`): `mDurabilityMultiplier * mHealthPerSlot[slot]`.
- `ArmorItem::ArmorMaterial::getDefenseForSlot(slot)` (`0x00bcd745`): `mDefense[slot]`.

| Material | Símbolo (BSS) | Pool NEON | Mult. Durab. | Durabilidad (H / C / L / B) | Defensa (H / C / L / B) | `mEnchantValue` | Repair Item (`ArmorItem::getTierItem` `0x00bcd74d`) |
| :--- | :--- | :--- | ---: | :--- | :--- | ---: | :--- |
| `CLOTH` | `ArmorItem::CLOTH` (`0x01e97430`) | `0x0075f9d0` | `5` | `55 / 80 / 75 / 65` | `1 / 3 / 2 / 1` (tot 7) | `15` (`0xf`) | `Item::mLeather` |
| `CHAIN` | `ArmorItem::CHAIN` (`0x01e97450`) | `0x0075f990` | `15` | `165 / 240 / 225 / 195` | `2 / 5 / 4 / 1` (tot 12) | `12` (`0xc`) | `Item::mIronIngot` |
| `IRON` | `ArmorItem::IRON` (`0x01e97470`) | `0x0075f9a0` | `15` | `165 / 240 / 225 / 195` | `2 / 6 / 5 / 2` (tot 15) | `9` | `Item::mIronIngot` |
| `GOLD` | `ArmorItem::GOLD` (`0x01e97490`) | `0x0075f9b0` | `7` | `77 / 112 / 105 / 91` | `2 / 5 / 3 / 1` (tot 11) | `25` (`0x19`) | `Item::mGoldIngot` |
| `DIAMOND` | `ArmorItem::DIAMOND` (`0x01e974b0`) | `0x0075f9c0` | `33` | `363 / 528 / 495 / 429` | `3 / 8 / 6 / 3` (tot 20) | `10` (`0xa`) | `Item::mDiamond` |
| `ELYTRA` | `ArmorItem::ELYTRA` (`0x01e974c8`) | `0x0075f978` | `27` (`0x1b`) | Torso: **`432`** (`27 * 16`) | `0 / 0 / 0 / 0` | `0` | `Item::mLeather` (tier 5 / case `0`) |

- `HorseArmorItem::mHealthPerTier[5]` (`0x01cbc0cc`): `[0, 3, 5, 7, 11]` (`None=0`, `TIER_LEATHER=3`, `TIER_IRON=5`, `TIER_GOLD=7`, `TIER_DIAMOND=11`).

### 2.4 Máscaras `Enchant::Slot` verificadas en `getEnchantSlot()`
| Clase | Símbolo + Dirección | Valor retornado |
| :--- | :--- | :--- |
| `ArmorItem` (Head/Torso/Legs/Feet/Elytra) | `ArmorItem::getEnchantSlot()` `0x00bcde2d` | Head=`0x1`, Torso=`0x2`, Legs=`0x4`, Feet=`0x8`, **Elytra=`0x4000`** (`0x00bcde54`: `moveq.w r0, #0x4000`) |
| `WeaponItem` | `WeaponItem::getEnchantSlot()` `0x00c35741` | `0x10` (Sword) |
| `BowItem` | `BowItem::getEnchantSlot()` `0x00bd28b1` | `0x20` (Bow) |
| `HoeItem` | `HoeItem::getEnchantSlot()` `0x00c0d88d` | `0x40` (Hoe) |
| `ShearsItem` | `ShearsItem::getEnchantSlot()` `0x00c391b5` | `0x80` (Shears) |
| `FlintAndSteelItem` | `FlintAndSteelItem::getEnchantSlot()` `0x00c0b725` | `0x100` (FlintAndSteel) |
| `HatchetItem` | `HatchetItem::getEnchantSlot()` `0x00c0cd6d` | `0x200` (Axe) |
| `PickaxeItem` | `PickaxeItem::getEnchantSlot()` `0x00c4beb5` | `0x400` (Pickaxe) |
| `ShovelItem` | `ShovelItem::getEnchantSlot()` `0x00c4def1` | `0x800` (Shovel) |
| `FishingRodItem` | `FishingRodItem::getEnchantSlot()` `0x00c0b101` | `0x1000` (FishingRod) |
| `CarrotOnAStickItem` | `CarrotOnAStickItem::getEnchantSlot()` `0x00bd4859` | `0x2000` (CarrotStick) |
| `EnchantedBookItem` / `Item::mBook` | `0x00c0253d` / `0x00c32d25` | `0x7fff` (All) |

---

## 3. Tabla Maestra de Ítems (182 Ítems en `Item::registerItems()` `0x00c101f1`)

Todos los IDs, nombres internos (`rawNameId`), subclases, iconos (`Item::initClientData()` `0x00c26095` y `items_client.json`), categorías creativas, durabilidades y stack sizes verificados 1:1 contra el binario y `reference/1.0.2.1/items.json`.

| ID | Nombre interno | Clase C++ 1.0.2.1 | `maxDamage` | `maxStack` | Categoría | Icono (`setIcon`) | Flags / Componentes | Estado vs Código Actual | PC `registerItems` |
| ---: | :--- | :--- | ---: | :--- | :--- | :--- | :--- | :--- | :--- |
| `256` | `iron_shovel` | `ShovelItem` | `250` | `1` | `Tools` | `shovel` (`2`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `ShovelItem`) | `0x00c105be` |
| `257` | `iron_pickaxe` | `PickaxeItem` | `250` | `1` | `Tools` | `pickaxe` (`2`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `PickaxeItem`) | `0x00c105d8` |
| `258` | `iron_axe` | `HatchetItem` | `250` | `1` | `Tools` | `axe` (`2`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `HatchetItem`) | `0x00c105f6` |
| `259` | `flint_and_steel` | `FlintAndSteelItem` | `64` | `1` | `Tools` | `flint_and_steel` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `FlintAndSteelItem`) | `0x00c10612` |
| `260` | `apple` | `Item` | `0` | `64` | `Miscellaneous` | `apple` | food(nut=4,sat=low) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c1020a` |
| `261` | `bow` | `BowItem` | `384` | `1` | `Tools` | `bow_standby` | useAnim=Bow(4), maxUseDuration=72000 | Stub (`CraftingRecipes.cpp`, `Item` base sin `BowItem`) | `0x00c1062a` |
| `262` | `arrow` | `ArrowItem` | `0` | `64` | `Miscellaneous` | `arrow` | stackedByData | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArrowItem`) | `0x00c10642` |
| `263` | `coal` | `CoalItem` | `0` | `64` | `Miscellaneous` | `coal` | stackedByData | Stub (`CraftingRecipes.cpp`, `Item` base sin `CoalItem`) | `0x00c1065a` |
| `264` | `diamond` | `Item` | `0` | `64` | `Miscellaneous` | `diamond` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c10672` |
| `265` | `iron_ingot` | `Item` | `0` | `64` | `Miscellaneous` | `iron_ingot` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c1068a` |
| `266` | `gold_ingot` | `Item` | `0` | `64` | `Miscellaneous` | `gold_ingot` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c106a2` |
| `267` | `iron_sword` | `WeaponItem` | `250` | `1` | `Tools` | `sword` (`2`) | handEquipped, maxUseDuration=72000, !canDestroyInCreative | Stub (`CraftingRecipes.cpp`, `Item` base sin `WeaponItem`) | `0x00c106bc` |
| `268` | `wooden_sword` | `WeaponItem` | `59` | `1` | `Tools` | `sword` | handEquipped, maxUseDuration=72000, !canDestroyInCreative | Stub (`CraftingRecipes.cpp`, `Item` base sin `WeaponItem`) | `0x00c106de` |
| `269` | `wooden_shovel` | `ShovelItem` | `59` | `1` | `Tools` | `shovel` | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `ShovelItem`) | `0x00c106f8` |
| `270` | `wooden_pickaxe` | `PickaxeItem` | `59` | `1` | `Tools` | `pickaxe` | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `PickaxeItem`) | `0x00c10712` |
| `271` | `wooden_axe` | `HatchetItem` | `59` | `1` | `Tools` | `axe` | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `HatchetItem`) | `0x00c1072c` |
| `272` | `stone_sword` | `WeaponItem` | `131` | `1` | `Tools` | `sword` (`1`) | handEquipped, maxUseDuration=72000, !canDestroyInCreative | Stub (`CraftingRecipes.cpp`, `Item` base sin `WeaponItem`) | `0x00c1074c` |
| `273` | `stone_shovel` | `ShovelItem` | `131` | `1` | `Tools` | `shovel` (`1`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `ShovelItem`) | `0x00c10766` |
| `274` | `stone_pickaxe` | `PickaxeItem` | `131` | `1` | `Tools` | `pickaxe` (`1`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `PickaxeItem`) | `0x00c10780` |
| `275` | `stone_axe` | `HatchetItem` | `131` | `1` | `Tools` | `axe` (`1`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `HatchetItem`) | `0x00c1079a` |
| `276` | `diamond_sword` | `WeaponItem` | `1561` | `1` | `Tools` | `sword` (`4`) | handEquipped, maxUseDuration=72000, !canDestroyInCreative | Stub (`CraftingRecipes.cpp`, `Item` base sin `WeaponItem`) | `0x00c107ba` |
| `277` | `diamond_shovel` | `ShovelItem` | `1561` | `1` | `Tools` | `shovel` (`4`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `ShovelItem`) | `0x00c107d4` |
| `278` | `diamond_pickaxe` | `PickaxeItem` | `1561` | `1` | `Tools` | `pickaxe` (`4`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `PickaxeItem`) | `0x00c107ee` |
| `279` | `diamond_axe` | `HatchetItem` | `1561` | `1` | `Tools` | `axe` (`4`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `HatchetItem`) | `0x00c10808` |
| `280` | `stick` | `Item` | `0` | `64` | `Miscellaneous` | `stick` | handEquipped | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c10820` |
| `281` | `bowl` | `Item` | `0` | `64` | `Miscellaneous` | `bowl` | - | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c1083e` |
| `282` | `mushroom_stew` | `Item` | `0` | `1` | `Miscellaneous` | `mushroom_stew` | food(nut=6,sat=normal) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c10252` |
| `283` | `golden_sword` | `WeaponItem` | `32` | `1` | `Tools` | `sword` (`3`) | handEquipped, maxUseDuration=72000, !canDestroyInCreative | Stub (`CraftingRecipes.cpp`, `Item` base sin `WeaponItem`) | `0x00c1085e` |
| `284` | `golden_shovel` | `ShovelItem` | `32` | `1` | `Tools` | `shovel` (`3`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `ShovelItem`) | `0x00c10878` |
| `285` | `golden_pickaxe` | `PickaxeItem` | `32` | `1` | `Tools` | `pickaxe` (`3`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `PickaxeItem`) | `0x00c10892` |
| `286` | `golden_axe` | `HatchetItem` | `32` | `1` | `Tools` | `axe` (`3`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `HatchetItem`) | `0x00c108ac` |
| `287` | `string` | `BlockPlanterItem` | `0` | `64` | `Miscellaneous` | `string` | - | **FALTANTE** (sin registro ni `BlockPlanterItem`) | `0x00c108ca` |
| `288` | `feather` | `Item` | `0` | `64` | `Miscellaneous` | `feather` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c108e2` |
| `289` | `gunpowder` | `Item` | `0` | `64` | `Miscellaneous` | `gunpowder` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c108fa` |
| `290` | `wooden_hoe` | `HoeItem` | `59` | `1` | `Tools` | `hoe` | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `HoeItem`) | `0x00c10914` |
| `291` | `stone_hoe` | `HoeItem` | `131` | `1` | `Tools` | `hoe` (`1`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `HoeItem`) | `0x00c1092e` |
| `292` | `iron_hoe` | `HoeItem` | `250` | `1` | `Tools` | `hoe` (`2`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `HoeItem`) | `0x00c10948` |
| `293` | `diamond_hoe` | `HoeItem` | `1561` | `1` | `Tools` | `hoe` (`4`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `HoeItem`) | `0x00c10962` |
| `294` | `golden_hoe` | `HoeItem` | `32` | `1` | `Tools` | `hoe` (`3`) | handEquipped | Stub (`CraftingRecipes.cpp`, `Item` base sin `HoeItem`) | `0x00c1097c` |
| `295` | `wheat_seeds` | `Item` | `0` | `64` | `Miscellaneous` | `seeds_wheat` | seed(wheat@farmland) | Incompleto (`SeedItemComponent` ausente, sin `initClientData`) | `0x00c1053a` |
| `296` | `wheat` | `Item` | `0` | `64` | `Miscellaneous` | `wheat` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c10994` |
| `297` | `bread` | `Item` | `0` | `64` | `Miscellaneous` | `bread` | food(nut=5,sat=normal) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c1026a` |
| `298` | `leather_helmet` | `ArmorItem` | `55` | `1` | `Tools` | `helmet` | armor, dyeable | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c109c4` |
| `299` | `leather_chestplate` | `ArmorItem` | `80` | `1` | `Tools` | `chestplate` | armor, dyeable | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c109ea` |
| `300` | `leather_leggings` | `ArmorItem` | `75` | `1` | `Tools` | `leggings` | armor, dyeable | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10a0e` |
| `301` | `leather_boots` | `ArmorItem` | `65` | `1` | `Tools` | `boots` | armor, dyeable | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10a32` |
| `302` | `chainmail_helmet` | `ArmorItem` | `165` | `1` | `Tools` | `helmet` (`1`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10a5c` |
| `303` | `chainmail_chestplate` | `ArmorItem` | `240` | `1` | `Tools` | `chestplate` (`1`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10a84` |
| `304` | `chainmail_leggings` | `ArmorItem` | `225` | `1` | `Tools` | `leggings` (`1`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10aa8` |
| `305` | `chainmail_boots` | `ArmorItem` | `195` | `1` | `Tools` | `boots` (`1`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10acc` |
| `306` | `iron_helmet` | `ArmorItem` | `165` | `1` | `Tools` | `helmet` (`2`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10af6` |
| `307` | `iron_chestplate` | `ArmorItem` | `240` | `1` | `Tools` | `chestplate` (`2`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10b1a` |
| `308` | `iron_leggings` | `ArmorItem` | `225` | `1` | `Tools` | `leggings` (`2`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10b44` |
| `309` | `iron_boots` | `ArmorItem` | `195` | `1` | `Tools` | `boots` (`2`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10b68` |
| `310` | `diamond_helmet` | `ArmorItem` | `363` | `1` | `Tools` | `helmet` (`4`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10b92` |
| `311` | `diamond_chestplate` | `ArmorItem` | `528` | `1` | `Tools` | `chestplate` (`4`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10bb6` |
| `312` | `diamond_leggings` | `ArmorItem` | `495` | `1` | `Tools` | `leggings` (`4`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10bda` |
| `313` | `diamond_boots` | `ArmorItem` | `429` | `1` | `Tools` | `boots` (`4`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10c04` |
| `314` | `golden_helmet` | `ArmorItem` | `77` | `1` | `Tools` | `helmet` (`3`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10c30` |
| `315` | `golden_chestplate` | `ArmorItem` | `112` | `1` | `Tools` | `chestplate` (`3`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10c56` |
| `316` | `golden_leggings` | `ArmorItem` | `105` | `1` | `Tools` | `leggings` (`3`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10c7a` |
| `317` | `golden_boots` | `ArmorItem` | `91` | `1` | `Tools` | `boots` (`3`) | armor | Stub (`CraftingRecipes.cpp`, `Item` base sin `ArmorItem`) | `0x00c10c9e` |
| `318` | `flint` | `Item` | `0` | `64` | `Miscellaneous` | `flint` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c10cb6` |
| `319` | `porkchop` | `Item` | `0` | `64` | `Miscellaneous` | `porkchop_raw` | food(nut=3,sat=low) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c10282` |
| `320` | `cooked_porkchop` | `Item` | `0` | `64` | `Miscellaneous` | `porkchop_cooked` | food(nut=8,sat=good) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c1029a` |
| `321` | `painting` | `HangingEntityItem` | `0` | `64` | `Decorations` | `painting` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `HangingEntityItem`) | `0x00c10cd4` |
| `322` | `golden_apple` | `Item` | `0` | `64` | `Miscellaneous` | `apple_golden` | food(nut=4,sat=supernatural), stackedByData, hoverColor=aqua | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c10222` |
| `323` | `sign` | `SignItem` | `0` | `16` | `Decorations` | `sign` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `SignItem`) | `0x00c10cec` |
| `324` | `wooden_door` | `DoorItem` | `0` | `64` | `Decorations` | `wooden_door` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `DoorItem`; `rawNameId` erróneo `door_wood`) | `0x00c10d12` |
| `325` | `bucket` | `BucketItem` | `0` | `16 (vacío) / 1 (lleno)` | `Tools` | `bucket` | stackedByData, liquidClip(aux=0), emissive(lava), useAnim=Drink(2,32t milk) | Stub (`CraftingRecipes.cpp`, `Item` base sin `BucketItem`) | `0x00c10d2a` |
| `328` | `minecart` | `MinecartItem` | `0` | `1` | `Tools` | `minecart_normal` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `MinecartItem`) | `0x00c10d48` |
| `329` | `saddle` | `Item` | `0` | `1` | `Tools` | `saddle` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c10d60` |
| `330` | `iron_door` | `DoorItem` | `0` | `64` | `Decorations` | `iron_door` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `DoorItem`; `rawNameId` erróneo `door_iron`) | `0x00c10d8e` |
| `331` | `redstone` | `RedStoneDustItem` | `0` | `64` | `Tools` | `redstone_dust` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `RedStoneDustItem`) | `0x00c10da6` |
| `332` | `snowball` | `SnowballItem` | `0` | `16` | `Tools` | `snowball` | throwable | Stub (`CraftingRecipes.cpp`, `Item` base sin `SnowballItem`) | `0x00c10dbe` |
| `333` | `boat` | `BoatItem` | `0` | `1` | `Tools` | `boat` | stackedByData, liquidClip | Stub (`CraftingRecipes.cpp`, `Item` base sin `BoatItem`) | `0x00c10dd6` |
| `334` | `leather` | `Item` | `0` | `64` | `Miscellaneous` | `leather` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c10dee` |
| `336` | `brick` | `Item` | `0` | `64` | `Miscellaneous` | `brick` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c10e06` |
| `337` | `clay_ball` | `Item` | `0` | `64` | `Miscellaneous` | `clay_ball` | - | Activo (completo en `Item.cpp` + `initClientData`) | `0x00c10e1e` |
| `338` | `reeds` | `BlockPlanterItem` | `0` | `64` | `Miscellaneous` | `reeds` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `BlockPlanterItem`) | `0x00c10e3c` |
| `339` | `paper` | `Item` | `0` | `64` | `Miscellaneous` | `paper` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c10e52` |
| `340` | `book` | `Item` | `0` | `64` | `Miscellaneous` | `book_normal` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c10e6a` |
| `341` | `slime_ball` | `Item` | `0` | `64` | `Miscellaneous` | `slimeball` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c10e82` |
| `342` | `chest_minecart` | `MinecartItem` | `0` | `1` | `Tools` | `minecart_chest` | - | **FALTANTE** (sin registro ni `MinecartItem`) | `0x00c10e9e` |
| `344` | `egg` | `EggItem` | `0` | `16` | `Miscellaneous` | `egg` | throwable | Stub (`CraftingRecipes.cpp`, `Item` base sin `EggItem`) | `0x00c10eb6` |
| `345` | `compass` | `CompassItem` | `0` | `64` | `Tools` | `compass_item` | animatedInToolbar(32f) | Stub (`CraftingRecipes.cpp`, `Item` base sin `CompassItem`) | `0x00c10ece` |
| `346` | `fishing_rod` | `FishingRodItem` | `384` | `1` | `Tools` | `fishing_rod` | handEquipped, mirroredArt, requiresInteract | Stub (`CraftingRecipes.cpp`, `Item` base sin `FishingRodItem`) | `0x00c10ee6` |
| `347` | `clock` | `ClockItem` | `0` | `64` | `Tools` | `clock_item` | animatedInToolbar(64f) | Stub (`CraftingRecipes.cpp`, `Item` base sin `ClockItem`) | `0x00c10efe` |
| `348` | `glowstone_dust` | `Item` | `0` | `64` | `Miscellaneous` | `glowstone_dust` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c10f16` |
| `349` | `fish` | `Item` | `0` | `64` | `Miscellaneous` | `fish` | food(nut=2,sat=poor), stackedByData | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c102b2` |
| `350` | `cooked_fish` | `Item` | `0` | `64` | `Miscellaneous` | `cooked_fish` | food(nut=5,sat=normal), stackedByData | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c10312` |
| `351` | `dye` | `DyePowderItem` | `0` | `64` | `Miscellaneous` | `dye_powder` | stackedByData | Stub (`CraftingRecipes.cpp`, `Item` base sin `DyePowderItem`) | `0x00c10f2e` |
| `352` | `bone` | `Item` | `0` | `64` | `Miscellaneous` | `bone` | handEquipped | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c10f46` |
| `353` | `sugar` | `Item` | `0` | `64` | `Miscellaneous` | `sugar` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c10f64` |
| `354` | `cake` | `BlockPlanterItem` | `0` | `1` | `Decorations` | `cake` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `BlockPlanterItem`) | `0x00c10f82` |
| `355` | `bed` | `BedItem` | `0` | `1` | `Decorations` | `bed` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `BedItem`) | `0x00c10fa2` |
| `356` | `repeater` | `BlockPlanterItem` | `0` | `64` | `Tools` | `repeater` | - | **FALTANTE** (sin registro ni `BlockPlanterItem`) | `0x00c10fc8` |
| `357` | `cookie` | `Item` | `0` | `64` | `Miscellaneous` | `cookie` | food(nut=2,sat=poor) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c10342` |
| `358` | `map` | `MapItem` | `0` | `64` | `None` | `map_filled` | complex, stackedByData | **FALTANTE** (sin registro ni `MapItem`) | `0x00c10fda` |
| `359` | `shears` | `ShearsItem` | `238` | `1` | `Tools` | `shears` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `ShearsItem`) | `0x00c10fec` |
| `360` | `melon` | `Item` | `0` | `64` | `Miscellaneous` | `melon` | food(nut=2,sat=low) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c1035a` |
| `361` | `pumpkin_seeds` | `Item` | `0` | `64` | `Miscellaneous` | `seeds_pumpkin` | seed(pumpkin_stem@farmland) | Incompleto (`SeedItemComponent` ausente, sin `initClientData`) | `0x00c10552` |
| `362` | `melon_seeds` | `Item` | `0` | `64` | `Miscellaneous` | `seeds_melon` | seed(melon_stem@farmland) | Incompleto (`SeedItemComponent` ausente, sin `initClientData`) | `0x00c1056a` |
| `363` | `beef` | `Item` | `0` | `64` | `Miscellaneous` | `beef_raw` | food(nut=3,sat=low) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c10372` |
| `364` | `cooked_beef` | `Item` | `0` | `64` | `Miscellaneous` | `beef_cooked` | food(nut=8,sat=good) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c1038a` |
| `365` | `chicken` | `Item` | `0` | `64` | `Miscellaneous` | `chicken_raw` | food(nut=2,sat=low) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c103a2` |
| `366` | `cooked_chicken` | `Item` | `0` | `64` | `Miscellaneous` | `chicken_cooked` | food(nut=6,sat=normal) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c103ba` |
| `367` | `rotten_flesh` | `Item` | `0` | `64` | `Miscellaneous` | `rotten_flesh` | food(nut=4,sat=poor) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c10402` |
| `368` | `ender_pearl` | `EnderpearlItem` | `0` | `16` | `Tools` | `ender_pearl` | throwable, cooldown=20t | **FALTANTE** (sin registro ni `EnderpearlItem`) | `0x00c11004` |
| `369` | `blaze_rod` | `Item` | `0` | `64` | `Miscellaneous` | `blaze_rod` | - | **FALTANTE** (sin registro ni `Item`) | `0x00c1101c` |
| `370` | `ghast_tear` | `Item` | `0` | `64` | `Miscellaneous` | `ghast_tear` | - | **FALTANTE** (sin registro ni `Item`) | `0x00c11034` |
| `371` | `gold_nugget` | `Item` | `0` | `64` | `Miscellaneous` | `gold_nugget` | - | **FALTANTE** (sin registro ni `Item`) | `0x00c1104c` |
| `372` | `nether_wart` | `Item` | `0` | `64` | `Miscellaneous` | `nether_wart` | seed(nether_wart@soul_sand) | Incompleto (`SeedItemComponent` ausente, sin `initClientData`) | `0x00c10582` |
| `373` | `potion` | `PotionItem` | `0` | `1` | `Miscellaneous` | `potion_overlay` | stackedByData, uniqueAuxValues, useAnim=Drink(2,32t), glint(if effect) | **FALTANTE** (sin registro ni `PotionItem`) | `0x00c11064` |
| `374` | `glass_bottle` | `BottleItem` | `0` | `64` | `Miscellaneous` | `potion_bottle_empty` | liquidClip | **FALTANTE** (sin registro ni `BottleItem`) | `0x00c1107c` |
| `375` | `spider_eye` | `Item` | `0` | `64` | `Miscellaneous` | `spider_eye` | food(nut=2,sat=good) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c1041a` |
| `376` | `fermented_spider_eye` | `Item` | `0` | `64` | `Miscellaneous` | `spider_eye_fermented` | - | **FALTANTE** (sin registro ni `Item`) | `0x00c11094` |
| `377` | `blaze_powder` | `Item` | `0` | `64` | `Miscellaneous` | `blaze_powder` | - | **FALTANTE** (sin registro ni `Item`) | `0x00c110ac` |
| `378` | `magma_cream` | `Item` | `0` | `64` | `Miscellaneous` | `magma_cream` | - | **FALTANTE** (sin registro ni `Item`) | `0x00c110c4` |
| `379` | `brewing_stand` | `BlockPlanterItem` | `0` | `64` | `Decorations` | `brewing_stand` | - | **FALTANTE** (sin registro ni `BlockPlanterItem`) | `0x00c110e2` |
| `380` | `cauldron` | `BlockPlanterItem` | `0` | `64` | `Decorations` | `cauldron` | - | **FALTANTE** (sin registro ni `BlockPlanterItem`) | `0x00c11100` |
| `381` | `ender_eye` | `EnderEyeItem` | `0` | `64` | `Tools` | `ender_eye` | throwable | **FALTANTE** (sin registro ni `EnderEyeItem`) | `0x00c11118` |
| `382` | `speckled_melon` | `Item` | `0` | `64` | `Miscellaneous` | `melon_speckled` | - | **FALTANTE** (sin registro ni `Item`) | `0x00c11130` |
| `383` | `spawn_egg` | `MonsterPlacerItem` | `0` | `64` | `Tools` | `spawn_egg` | stackedByData, liquidClip(squid/guardian) | Stub (`CraftingRecipes.cpp`, `Item` base sin `MonsterPlacerItem`) | `0x00c11148` |
| `384` | `experience_bottle` | `ExperiencePotionItem` | `0` | `64` | `Miscellaneous` | `experience_bottle` | glint, throwable | **FALTANTE** (sin registro ni `ExperiencePotionItem`) | `0x00c11160` |
| `385` | `fireball` | `FireChargeItem` | `0` | `64` | `Tools` | `fireball` | - | **FALTANTE** (sin registro ni `FireChargeItem`) | `0x00c11178` |
| `388` | `emerald` | `Item` | `0` | `64` | `Miscellaneous` | `emerald` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c11190` |
| `389` | `frame` | `BlockPlanterItem` | `0` | `64` | `Decorations` | `item_frame` | - | **FALTANTE** (sin registro ni `BlockPlanterItem`) | `0x00c111ae` |
| `390` | `flower_pot` | `BlockPlanterItem` | `0` | `64` | `Decorations` | `flower_pot` | - | **FALTANTE** (sin registro ni `BlockPlanterItem`) | `0x00c111cc` |
| `391` | `carrot` | `Item` | `0` | `64` | `Miscellaneous` | `carrot` | food(nut=3,sat=normal), seed(carrots@farmland) | Incompleto (`SeedItemComponent` ausente, sin `initClientData`) | `0x00c10432` |
| `392` | `potato` | `Item` | `0` | `64` | `Miscellaneous` | `potato` | food(nut=1,sat=low), seed(potatoes@farmland) | Incompleto (`SeedItemComponent` ausente, sin `initClientData`) | `0x00c1044a` |
| `393` | `baked_potato` | `Item` | `0` | `64` | `Miscellaneous` | `potato_baked` | food(nut=5,sat=normal) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c10462` |
| `394` | `poisonous_potato` | `Item` | `0` | `64` | `Miscellaneous` | `potato_poisonous` | food(nut=2,sat=low) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c1047a` |
| `395` | `emptyMap` | `EmptyMapItem` | `0` | `64` | `Miscellaneous` | `map_empty` | complex, requiresInteract | **FALTANTE** (sin registro ni `EmptyMapItem`) | `0x00c111de` |
| `396` | `golden_carrot` | `Item` | `0` | `64` | `Miscellaneous` | `carrot_golden` | food(nut=6,sat=supernatural) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c10492` |
| `397` | `skull` | `SkullItem` | `0` | `64` | `Decorations` | `skull_skeleton` | stackedByData | **FALTANTE** (sin registro ni `SkullItem`) | `0x00c113d0` |
| `398` | `carrotOnAStick` | `CarrotOnAStickItem` | `26` | `1` | `Miscellaneous` | `carrot_on_a_stick` | handEquipped, mirroredArt, requiresInteract | **FALTANTE** (sin registro ni `CarrotOnAStickItem`) | `0x00c113e8` |
| `399` | `netherStar` | `Item` | `0` | `64` | `Miscellaneous` | `nether_star` | !explodable, glint, !shouldDespawn | **FALTANTE** (sin registro ni `Item`) | `0x00c11400` |
| `400` | `pumpkin_pie` | `Item` | `0` | `64` | `Miscellaneous` | `pumpkin_pie` | food(nut=8,sat=low) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c104aa` |
| `403` | `enchanted_book` | `EnchantedBookItem` | `0` | `1` | `Miscellaneous` | `book_enchanted` | glint | **FALTANTE** (sin registro ni `EnchantedBookItem`) | `0x00c11418` |
| `404` | `comparator` | `BlockPlanterItem` | `0` | `64` | `Tools` | `comparator` | - | **FALTANTE** (sin registro ni `BlockPlanterItem`) | `0x00c11436` |
| `405` | `netherbrick` | `Item` | `0` | `64` | `Miscellaneous` | `netherbrick` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c1144e` |
| `406` | `quartz` | `Item` | `0` | `64` | `Miscellaneous` | `quartz` | - | Stub (`CraftingRecipes.cpp`, sin `Item::registerItems`/`initClientData`) | `0x00c11466` |
| `407` | `tnt_minecart` | `MinecartItem` | `0` | `1` | `Tools` | `minecart_tnt` | - | **FALTANTE** (sin registro ni `MinecartItem`) | `0x00c11482` |
| `408` | `hopper_minecart` | `MinecartItem` | `0` | `1` | `Tools` | `minecart_hopper` | - | **FALTANTE** (sin registro ni `MinecartItem`) | `0x00c114a0` |
| `409` | `prismarine_shard` | `Item` | `0` | `64` | `Miscellaneous` | `prismarine_shard` | - | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c11750` |
| `410` | `hopper` | `BlockPlanterItem` | `0` | `64` | `Tools` | `hopper` | - | **FALTANTE** (sin registro ni `BlockPlanterItem`) | `0x00c114c6` |
| `411` | `rabbit` | `Item` | `0` | `64` | `Miscellaneous` | `rabbit` | food(nut=3,sat=low) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c104f2` |
| `412` | `cooked_rabbit` | `Item` | `0` | `64` | `Miscellaneous` | `rabbit_cooked` | food(nut=5,sat=normal) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c1050a` |
| `413` | `rabbit_stew` | `Item` | `0` | `1` | `Miscellaneous` | `rabbit_stew` | food(nut=10,sat=normal) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c10522` |
| `414` | `rabbit_foot` | `Item` | `0` | `64` | `Miscellaneous` | `rabbit_foot` | - | **FALTANTE** (sin registro ni `Item`) | `0x00c114de` |
| `415` | `rabbit_hide` | `Item` | `0` | `64` | `Miscellaneous` | `rabbit_hide` | - | **FALTANTE** (sin registro ni `Item`) | `0x00c114f6` |
| `416` | `horsearmorleather` | `HorseArmorItem` | `0` | `1` | `Tools` | `leather_horse_armor` | dyeable | **FALTANTE** (sin registro ni `HorseArmorItem`) | `0x00c11516` |
| `417` | `horsearmoriron` | `HorseArmorItem` | `0` | `1` | `Tools` | `iron_horse_armor` | - | **FALTANTE** (sin registro ni `HorseArmorItem`) | `0x00c1153e` |
| `418` | `horsearmorgold` | `HorseArmorItem` | `0` | `1` | `Tools` | `gold_horse_armor` | - | **FALTANTE** (sin registro ni `HorseArmorItem`) | `0x00c11566` |
| `419` | `horsearmordiamond` | `HorseArmorItem` | `0` | `1` | `Tools` | `diamond_horse_armor` | - | **FALTANTE** (sin registro ni `HorseArmorItem`) | `0x00c1158e` |
| `420` | `lead` | `LeadItem` | `0` | `64` | `Tools` | `lead` | - | **FALTANTE** (sin registro ni `LeadItem`) | `0x00c115ae` |
| `421` | `nameTag` | `Item` | `0` | `64` | `Tools` | `name_tag` | - | **FALTANTE** (sin registro ni `Item`) | `0x00c115c6` |
| `422` | `prismarine_crystals` | `Item` | `0` | `64` | `Miscellaneous` | `prismarine_crystals` | - | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c11768` |
| `423` | `muttonRaw` | `Item` | `0` | `64` | `Miscellaneous` | `mutton_raw` | food(nut=2,sat=low) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c103d2` |
| `424` | `muttonCooked` | `Item` | `0` | `64` | `Miscellaneous` | `mutton_cooked` | food(nut=6,sat=good) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c103ea` |
| `426` | `end_crystal` | `EndCrystalItem` | `0` | `64` | `Decorations` | `end_crystal` | - | **FALTANTE** (sin registro ni `EndCrystalItem`) | `0x00c115de` |
| `427` | `spruce_door` | `DoorItem` | `0` | `64` | `Decorations` | `spruce_door` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `DoorItem`) | `0x00c11602` |
| `428` | `birch_door` | `DoorItem` | `0` | `64` | `Decorations` | `birch_door` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `DoorItem`) | `0x00c11628` |
| `429` | `jungle_door` | `DoorItem` | `0` | `64` | `Decorations` | `jungle_door` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `DoorItem`) | `0x00c1164e` |
| `430` | `acacia_door` | `DoorItem` | `0` | `64` | `Decorations` | `acacia_door` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `DoorItem`) | `0x00c11672` |
| `431` | `dark_oak_door` | `DoorItem` | `0` | `64` | `Decorations` | `dark_oak_door` | - | Stub (`CraftingRecipes.cpp`, `Item` base sin `DoorItem`) | `0x00c11698` |
| `432` | `chorus_fruit` | `ChorusFruit` | `0` | `64` | `Miscellaneous` | `chorus_fruit` | useAnim=Eat(1,32t), cooldown=20t | Incompleto (sin cooldown 20t, sin `LevelEvent 1018`, sin `initClientData`) | `0x00c116b0` |
| `433` | `chorus_fruit_popped` | `Item` | `0` | `64` | `Miscellaneous` | `chorus_fruit_popped` | - | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c116c8` |
| `437` | `dragon_breath` | `Item` | `0` | `64` | `Miscellaneous` | `dragon_breath` | - | **FALTANTE** (sin registro ni `Item`) | `0x00c116e0` |
| `438` | `splash_potion` | `SplashPotionItem` | `0` | `1` | `Miscellaneous` | `potion_bottle_splash` | stackedByData, uniqueAuxValues, throwable, glint(if effect) | **FALTANTE** (sin registro ni `SplashPotionItem`) | `0x00c116f8` |
| `441` | `lingering_potion` | `LingeringPotionItem` | `0` | `1` | `Miscellaneous` | `potion_bottle_lingering` | stackedByData, uniqueAuxValues, throwable, glint(if effect) | **FALTANTE** (sin registro ni `LingeringPotionItem`) | `0x00c11710` |
| `444` | `elytra` | `ArmorItem` | `432` | `1` | `Tools` | `elytra` | armor, elytra | **FALTANTE** (sin registro ni `ArmorItem`) | `0x00c11738` |
| `445` | `shulker_shell` | `Item` | `0` | `64` | `Miscellaneous` | `shulker_shell` | - | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c11780` |
| `457` | `beetroot` | `Item` | `0` | `64` | `Miscellaneous` | `beetroot` | food(nut=1,sat=normal) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c104c2` |
| `458` | `beetroot_seeds` | `Item` | `0` | `64` | `Miscellaneous` | `seeds_beetroot` | seed(beetroot@farmland) | Incompleto (`SeedItemComponent` ausente, sin `initClientData`) | `0x00c1059a` |
| `459` | `beetroot_soup` | `Item` | `0` | `1` | `Miscellaneous` | `beetroot_soup` | food(nut=6,sat=normal) | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c104da` |
| `460` | `salmon` | `Item` | `0` | `64` | `Miscellaneous` | `salmon` | food(nut=2,sat=poor), stackedByData | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c102ca` |
| `461` | `clownfish` | `Item` | `0` | `64` | `Miscellaneous` | `clownfish` | food(nut=1,sat=poor), stackedByData | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c102e2` |
| `462` | `pufferfish` | `Item` | `0` | `64` | `Miscellaneous` | `pufferfish` | food(nut=1,sat=poor), stackedByData | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c102fa` |
| `463` | `cooked_salmon` | `Item` | `0` | `64` | `Miscellaneous` | `cooked_salmon` | food(nut=6,sat=good), stackedByData | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c1032a` |
| `466` | `appleEnchanted` | `Item` | `0` | `64` | `Miscellaneous` | `apple_golden` | food(nut=4,sat=supernatural), foil/glint, stackedByData, hoverColor=light_purple | Incompleto (activo en `Item.cpp`, sin `initClientData`) | `0x00c1023a` |


### Ítems EDU compilados en el binario (fuera de `Item::registerItems()` en build vanilla Android)
| ID | Nombre interno | Clase C++ | `maxStack` | Icono | Categoría | Notas / Símbolos |
| ---: | :--- | :--- | ---: | :--- | :--- | :--- |
| `454` (arg `198`) | `board` | `ChalkboardItem` | `16` (`0x10`, `0x00bd48b2`) | `chalkboard` (3 variantes: 1x1, 2x1, 3x2) | `Decorations` | `ChalkboardItem::useOn` (`0x00bd4d29`), `stackedByData=true` |
| `456` (arg `200`) | `portfolio` | `PortfolioBookItem` | `64` | `book_portfolio` | `Tools` | `PortfolioBookItem::use` (`0x00c4bf15`) |
| `498` (arg `242`) | `camera` | `Item` + `CameraItemComponent` | `64` | `camera` (`items_client.json`) | `Tools` | `items.json`: `use_duration=100000`, `block="camera"`, `isMirroredArt=true`, timings `0.2 / 0.08 / 0.2 / 1.0 / 0.2` |

### Datos de Comida (`reference/1.0.2.1/items.json` — procesado por `Item::initServerData()` `0x00c25d65` → `FoodItemComponent`)
Los 34 ítems de comida ya se cargan desde `items.json` en `Item::initServerData()`, pero **requieren** restaurar `Item::initClientData()` para iconos, categorías y `render_offsets`, así como `SeedItemComponent` para los 2 ítems duales comida+semilla (`carrot` → `carrots@farmland`, `potato` → `potatoes@farmland`) y las 5 semillas puras (`wheat_seeds`, `pumpkin_seeds`, `melon_seeds`, `nether_wart@soul_sand`, `beetroot_seeds`). Destacan:
- `golden_apple` (`322`): `nutrition=4`, `saturation=supernatural`, efectos `regeneration(amp=1, 5s, 100%)` + `absorption(amp=0, 120s, 100%)` (y bloque legacy `enchanted_effects` al 66%).
- `appleEnchanted` (`466`): `foil=true`, `hover_text_color="light_purple"`, `nutrition=4`, `saturation=supernatural`, `regeneration(amp=4, 30s)`, `absorption(amp=3, 120s)`, `resistance(amp=0, 300s)`, `fire_resistance(amp=0, 300s)`.
- `pufferfish` (`462`): `nutrition=1`, `poor`, `poison(amp=3, 60s)`, `nausea(amp=1, 15s)`, `hunger(amp=2, 15s)`.
- `chicken` (`365`): `hunger(amp=0, 30s, 30%)`; `rotten_flesh` (`367`): `hunger(amp=0, 30s, 80%)`; `spider_eye` (`375`): `poison(amp=0, 5s, 100%)`; `poisonous_potato` (`394`): `poison(amp=0, 5s, 60%)`.
- `mushroom_stew` (`282`), `beetroot_soup` (`459`), `rabbit_stew` (`413`): `max_stack_size=1`, `using_converts_to="bowl"`.

---

## 4. Ítems de Bloques Especiales (`Item::addBlockItems()` `0x00c2f2b1`) y Catálogo de 37 Pociones

### 4.1 `Item::addBlockItems()` (`0x00c2f2b1..0x00c2f9d0`)
Actualmente 100% comentado en `Item.cpp:1136-1200`. En 1.0.2.1 registra **40** ítems de bloque especializados (más el bucle `for (int i = 1; i < 256; ++i)` con `BlockItem`):
- **`AuxDataBlockItem`** (vtable `0x01d90e9c`, 26 bloques): `stone`, `dirt`, `sand`, `stained_hardened_clay`, `log`, `fence`, `stonebrick`, `sandstone`, `red_sandstone`, `yellow_flower`, `red_flower`, `double_plant`, `sponge`, `planks`, `quartz_block`, `purpur_block`, `cobblestone_wall`, `tallgrass`, `brown_mushroom_block`, `red_mushroom_block`, `log2`, `end_portal_frame`, `anvil`, `monster_egg`, `prismarine`, `stained_glass`, `stained_glass_pane` (27 en total).
- **`ClothBlockItem`** (vtable `0x01d937b4`, 2 bloques): `wool`, `carpet` (invierte aux `15 - data` vía `ClothBlock::getBlockDataForItemAuxValue` y prefija color de `DyePowderItem::COLOR_DESCS`).
- **`StoneSlabBlockItem`** (vtable `0x01d938b8`, 2 bloques): `double_stone_slab`, `double_stone_slab2` (`useOn` `0x00c3b75d` fusiona dos medias losas en `mDoubleStoneSlab`/`mDoubleStoneSlab2` y emite sonido de colocación).
- **`WoodSlabBlock::Item`** (vtable `0x01da726c`, 1 bloque): `wooden_slab` (`useOn` `0x00cde549` fusiona en `mDoubleWoodenSlab`).
- **`SaplingBlockItem`** (`0x01d939bc`, 1): `sapling`.
- **`LeafBlockItem`** (`0x01d93ac0`, 2): `leaves`, `leaves2` (en `getLevelDataForAuxValue` `0x00c3bc8f` añade bit `0x4` de no-decay).
- **`WaterLilyBlockItem`** (`0x01d93bc4`, 1): `waterlily` (`isLiquidClipItem=true` `0x00c3c34f`, `useOn` `0x00c3c355` coloca sobre bloque de agua `MaterialType::Water` con aire encima).
- **`TopSnowBlockItem`** (`0x01d93cc8`, 1): `snow_layer` (`useOn` `0x00c3c649` apila capas hasta `TopSnowBlock::MAX_HEIGHT` verificando `isUnobstructedByEntities`).
- **`BlockItem` explícitos** (`0x01d910a4`, 3): `brewingStandBlock`, `beacon`, `seaLantern` (más el bucle automático `1..255`).

### 4.2 Catálogo de las 37 Pociones (`Potion::initPotions()` `0x00bbf67d` e init estático `0x00758401..0x0075f791`)
Aux values válidos para `PotionItem` (`373`), `SplashPotionItem` (`438`), `LingeringPotionItem` (`441`), y `ArrowItem` (`262` con aux `> 0`, `aux - 1` → potion ID en tipped arrows):

| Aux ID | Símbolo estático | Clave efecto | Duración bebida (ticks / seg) | Amplificador (`0`=I, `1`=II) | Splash (`×0.75` `0x00abe9a5`) | Lingering (`×0.25`) | Tipped Arrow (`×0.125` `0x00bcf196`) |
| ---: | :--- | :--- | :--- | ---: | :--- | :--- | :--- |
| `0` | `Potion::Water` | *(sin efecto)* | — | — | Apaga fuego | Apaga fuego | Flecha normal (`aux=0`) |
| `1` | `Potion::Mundane` | `mundane` | — | — | — | — | — |
| `2` | `Potion::LongMundane` | `mundane.extended` | — | — | — | — | — |
| `3` | `Potion::Thick` | `thick` | — | — | — | — | — |
| `4` | `Potion::Awkward` | `awkward` | — | — | — | — | — |
| `5` | `Potion::Nightvision` | `nightVision` | `3600` (3:00) | `0` (I) | `2700` (2:15) | `900` (0:45) | `450` (0:22) |
| `6` | `Potion::LongNightvision` | `nightVision` | `9600` (8:00) | `0` (I) | `7200` (6:00) | `2400` (2:00) | `1200` (1:00) |
| `7` | `Potion::Invisibility` | `invisibility` | `3600` (3:00) | `0` (I) | `2700` (2:15) | `900` (0:45) | `450` (0:22) |
| `8` | `Potion::LongInvisibility` | `invisibility` | `9600` (8:00) | `0` (I) | `7200` (6:00) | `2400` (2:00) | `1200` (1:00) |
| `9` | `Potion::Leaping` | `jump` | `3600` (3:00) | `0` (I) | `2700` (2:15) | `900` (0:45) | `450` (0:22) |
| `10` | `Potion::LongLeaping` | `jump` | `9600` (8:00) | `0` (I) | `7200` (6:00) | `2400` (2:00) | `1200` (1:00) |
| `11` | `Potion::StrongLeaping` | `jump` | `1800` (1:30) | `1` (II) | `1350` (1:07) | `450` (0:22) | `225` (0:11) |
| `12` | `Potion::FireResistance` | `fireResistance` | `3600` (3:00) | `0` (I) | `2700` (2:15) | `900` (0:45) | `450` (0:22) |
| `13` | `Potion::LongFireResistance` | `fireResistance` | `9600` (8:00) | `0` (I) | `7200` (6:00) | `2400` (2:00) | `1200` (1:00) |
| `14` | `Potion::Swiftness` | `moveSpeed` | `3600` (3:00) | `0` (I) | `2700` (2:15) | `900` (0:45) | `450` (0:22) |
| `15` | `Potion::LongSwiftness` | `moveSpeed` | `9600` (8:00) | `0` (I) | `7200` (6:00) | `2400` (2:00) | `1200` (1:00) |
| `16` | `Potion::StrongSwiftness` | `moveSpeed` | `1800` (1:30) | `1` (II) | `1350` (1:07) | `450` (0:22) | `225` (0:11) |
| `17` | `Potion::Slowness` | `moveSlowdown` | `1800` (1:30) | `0` (I) | `1350` (1:07) | `450` (0:22) | `225` (0:11) |
| `18` | `Potion::LongSlowness` | `moveSlowdown` | `4800` (4:00) | `0` (I) | `3600` (3:00) | `1200` (1:00) | `600` (0:30) |
| `19` | `Potion::WaterBreathing` | `waterBreathing` | `3600` (3:00) | `0` (I) | `2700` (2:15) | `900` (0:45) | `450` (0:22) |
| `20` | `Potion::LongWaterBreathing` | `waterBreathing` | `9600` (8:00) | `0` (I) | `7200` (6:00) | `2400` (2:00) | `1200` (1:00) |
| `21` | `Potion::Healing` | `heal` | `1` (Instantáneo) | `0` (I) | Instantáneo | Instantáneo | Instantáneo |
| `22` | `Potion::StrongHealing` | `heal` | `1` (Instantáneo) | `1` (II) | Instantáneo | Instantáneo | Instantáneo |
| `23` | `Potion::Harming` | `harm` | `1` (Instantáneo) | `0` (I) | Instantáneo | Instantáneo | Instantáneo |
| `24` | `Potion::StrongHarming` | `harm` | `1` (Instantáneo) | `1` (II) | Instantáneo | Instantáneo | Instantáneo |
| `25` | `Potion::Poison` | `poison` | `900` (0:45) | `0` (I) | `675` (0:33) | `225` (0:11) | `112` (0:05) |
| `26` | `Potion::LongPoison` | `poison` | `2400` (2:00) | `0` (I) | `1800` (1:30) | `600` (0:30) | `300` (0:15) |
| `27` | `Potion::StrongPoison` | `poison` | `450` (0:22.5) | `1` (II) | `337` (0:16) | `112` (0:05) | `56` (0:02) |
| `28` | `Potion::Regeneration` | `regeneration` | `900` (0:45) | `0` (I) | `675` (0:33) | `225` (0:11) | `112` (0:05) |
| `29` | `Potion::LongRegeneration` | `regeneration` | `2400` (2:00) | `0` (I) | `1800` (1:30) | `600` (0:30) | `300` (0:15) |
| `30` | `Potion::StrongRegeneration` | `regeneration` | `450` (0:22.5) | `1` (II) | `337` (0:16) | `112` (0:05) | `56` (0:02) |
| `31` | `Potion::Strength` | `damageBoost` | `3600` (3:00) | `0` (I) | `2700` (2:15) | `900` (0:45) | `450` (0:22) |
| `32` | `Potion::LongStrength` | `damageBoost` | `9600` (8:00) | `0` (I) | `7200` (6:00) | `2400` (2:00) | `1200` (1:00) |
| `33` | `Potion::StrongStrength` | `damageBoost` | `1800` (1:30) | `1` (II) | `1350` (1:07) | `450` (0:22) | `225` (0:11) |
| `34` | `Potion::Weakness` | `weakness` | `1800` (1:30) | `0` (I) | `1350` (1:07) | `450` (0:22) | `225` (0:11) |
| `35` | `Potion::LongWeakness` | `weakness` | `4800` (4:00) | `0` (I) | `3600` (3:00) | `1200` (1:00) | `600` (0:30) |
| `36` | `Potion::Wither` | `wither` | `800` (0:40) | `1` (II) | `600` (0:30) | `200` (0:10) | `100` (0:05) |

---

## 5. Uso, Interacción y Mecánicas Exactas por Subclase (`use`, `useOn`, `mineBlock`, `getDestroySpeed`, `hurtEnemy`, `dispense`)

### 5.1 Armas, Herramientas y Armaduras

1. **`WeaponItem`** (vtable `0x01d932a0`, ctor inlined `0x00c34d5d`):
   - `mAttackDamage = 4 + tier.mDamage` (`WOOD/GOLD=4`, `STONE=5`, `IRON=6`, `DIAMOND=7`; `0x00c34db2`).
   - `getDestroySpeed()` (`0x00c35751`): `15.0f` en `Block::mWeb`, `1.5f` en materiales vegetales/hojas/lianas/calabaza, `1.0f` por defecto.
   - `canDestroySpecial()` (`0x00c34e85`): `true` únicamente para `Block::mWeb`. `canDestroyInCreative()` (`0x00c34ead`): `false`.
   - `hurtEnemy()` (`0x00c3577d`): `inst->hurtAndBreak(1, attacker)`.
   - `appendFormattedHovertext()` (`0x00c34eb1`): Muestra `+<dmg> attribute.name.generic.attackDamage` sumando `Sharpness * 1.25f`.
   - `isValidRepairItem()` (`0x00c356bd`): Compara contra `mTier.getTierItem()`.

2. **`DiggerItem`** (vtable `0x01d92d84`) y derivados (**`ShovelItem`**, **`PickaxeItem`**, **`HatchetItem`**):
   - **Daño de ataque (`getAttackDamage()` `0x00c0cda9`)**:
     - `ShovelItem` (`0x00c4d7c2`): `1 + tier.mDamage` (`WOOD/GOLD=1`, `STONE=2`, `IRON=3`, `DIAMOND=4`).
     - `PickaxeItem` (`0x00c4b1e0`): `2 + tier.mDamage` (`WOOD/GOLD=2`, `STONE=3`, `IRON=4`, `DIAMOND=5`).
     - `HatchetItem` (`0x00c0c758`): `3 + tier.mDamage` (`WOOD/GOLD=3`, `STONE=4`, `IRON=5`, `DIAMOND=6`).
   - **`DiggerItem::getDestroySpeed()`** (`0x00c0cd35`): Si el bloque pertenece al vector `mBlocks`, retorna `mSpeed + destroySpeedBonus(inst)`; si no, `1.0f`.
   - **`DiggerItem::mineBlock()`** (`0x00c0d649`): Si `block->getDestroySpeed() != 0.0f` (`destroyTime > 0`), llama `inst->hurtAndBreak(1, owner)`. *(Nota: en `Item::hurtEnemy` base, herramientas que golpean mobs gastan durabilidad vía `hurtAndBreak(2, attacker)` en `Item::hurtEnemy` `0x00c31f13`).*
   - **`PickaxeItem::canDestroySpecial()`** (`0x00c4bd09`):
     - `mObsidian`, `mGlowingObsidian`: requiere `tier.mLevel >= 3` (Diamante).
     - `mDiamondBlock`, `mDiamondOre`, `mEmeraldBlock`, `mEmeraldOre`, `mGoldBlock`, `mGoldOre`, `mRedStoneOre`, `mLitRedStoneOre`: requiere `tier.mLevel >= 2` (Hierro+).
     - `mIronBlock`, `mIronOre`, `mLapisBlock`, `mLapisOre`: requiere `tier.mLevel >= 1` (Piedra+).
     - Materiales `Stone` / `Metal`: `true` para cualquier pico (`level >= 0`).
   - **`PickaxeItem::getDestroySpeed()`** (`0x00c4be51`): Además de `mBlocks` (cobblestone, double_stone_slab, stone_slab, stone, sandstone, mossy_cobblestone, iron_ore, iron_block, coal_ore, gold_block, gold_ore, diamond_ore, diamond_block, ice, lapis_ore, lapis_block, redstone_ore, lit_redstone_ore, rail, detector_rail, golden_rail, activator_rail), aplica `mSpeed + destroySpeedBonus` a todo bloque con `MaterialType::Metal` o `MaterialType::Stone`.
   - **`ShovelItem::canDestroySpecial()`** (`0x00c4dc8d`): `block->hasProperty(BlockProperty::Snow)`.
   - **`ShovelItem::useOn()`** (`0x00c4dcb1`): Sobre `Block::mGrass` con aire encima (`face != 0`) convierte en `Block::mGrassPathBlock`, emite `LevelSoundEvent::ItemUseOn (0x00)` y aplica `hurtAndBreak(1, &entity)`. También recupera `TopSnowBlock` vía `dataIDToRecoverableFullBlock`.
   - **`HatchetItem::getDestroySpeed()`** (`0x00c0ccc9`): Aplica `mSpeed + destroySpeedBonus` a `mBlocks` y a materiales `Wood`, `Plant`, `ReplaceablePlant`.

3. **`HoeItem`** (vtable `0x01d92e88`, ctor `0x00c0d6dd`):
   - `maxStackSize = 1`, `maxDamage = tier.mUses`, `isHandEquipped() = true` (`0x00c0d889`).
   - `useOn()` (`0x00c0d72d`): Si `face != 0` y bloque superior es aire y objetivo es `mGrass`, `mDirt` o `mGrassPathBlock`, convierte en `Block::mFarmland`, emite `LevelSoundEvent::ItemUseOn (0x00)` y llama `hurtAndBreak(1, &entity)`.

4. **`ShearsItem`** (vtable `0x01d936b0`, ctor inlined `0x00c39089`):
   - `maxStackSize = 1`, `maxDamage = 238` (`0xee`).
   - `canDestroySpecial()` (`0x00c39195`): `Block::mWeb` (y hojas/redstone?).
   - `getDestroySpeed()` (`0x00c391b9`): `15.0f` para `Block::mWeb` y bloques con `BlockProperty::Leaf`, `5.0f` para `Block::mWool`, `1.0f` por defecto (sumando `Efficiency` si corresponde).
   - `mineBlock()` (`0x00c39251`): `hurtAndBreak(1, owner)` al minar `mWeb`, `mTallgrass`, `mDoublePlant`, `mVine`, `BlockProperty::Leaf` o `mWool`.
   - Interacción con ovejas/mooshrooms/snow golem gestionada por componentes `minecraft:interact` (sonido `LevelSoundEvent::Shear 0x2a`).

5. **`FlintAndSteelItem`** (vtable `0x01d92a78`, ctor `0x00c0b39d`):
   - `maxStackSize = 1`, `maxDamage = 64` (`0x40`).
   - `useOn()` (`0x00c0b3e1`): Si el bloque vecino es aire, en Overworld/Nether verifica `PortalBlock::trySpawnPortal()` sobre `mObsidian`; si no crea portal, coloca `Block::mFire`. Emite `LevelSoundEvent::Ignite (0x2f)` y `hurtAndBreak(1, &entity)`. (TNT se ignita vía `TNTBlock::use` / `minecarttnt.json`).
   - `dispense()` (`0x00c0b72d`): Enciende aire con `mFire` o detona `mTNT`, gasta `hurtAndBreak(1, nullptr)` y emite `LevelEvent 1000`.

6. **`ArmorItem`** (vtable `0x01d90c94`, ctor `0x00bcddc9`) & **`HorseArmorItem`** (vtable `0x01d92f8c`, ctor `0x00c0de39`):
   - `ArmorItem::getDamageChance(int unbreaking)` (`0x00bce169`): Para armadura normal retorna `60 + 40 / (unbreaking + 1)` (60% + 40%/(lvl+1)); para **Elytra** (`this == Item::mElytra`) salta a `Item::getDamageChance(unbreaking)` (`100 / (unbreaking + 1)`).
   - `ArmorItem::use()` (`0x00bce481`): Auto-equipa la armadura en el slot correspondiente del jugador si el slot está vacío.
   - `ArmorItem::dispense()` (`0x00bce031`): Busca entidades vivas/jugadores/armor stands en AABB `1×1×1` frente al dispenser con `canPickUpLoot()` y equipa en el slot libre.
   - `ArmorItem::isElytraBroken(int dmg)` (`0x00bce459`) y `ArmorItem::isFlyEnabled(ItemInstance const&)` (`0x00bce4ed`): Elytra funciona mientras `damage < maxDamage - 1` (`< 431`, es decir, se rompe al llegar a 1 de durabilidad restante sin desaparecer del inventario).
   - `ArmorItem::getColor()` (`0x00bcd941`) / `HorseArmorItem::getColor()` (`0x00c0d9b1`): Lee NBT `"customColor"` (int ARGB, divide canales por `255.0f` = `0.00392157f`) y añade línea `"item.dyed"` en `appendFormattedHovertext`.

### 5.2 Ítems a Distancia, Proyectiles y Pociones

7. **`BowItem`** (vtable `0x01d914b4`, ctor `0x00bd1f85`):
   - `maxStackSize = 1`, `maxDamage = 384` (`0x180`), `mUseAnim = UseAnimation::Bow (4)`, `mMaxUseDuration = 72000` (`0x11940`), `getEnchantValue() = 1` (`0x00bd28b5`).
   - `use()` (`0x00bd28b9`): Requiere `Creative`, encantamiento `Infinity` o al menos 1 `Item::mArrow` en inventario; llama `player.startUsingItem(instance, 72000)`.
   - `releaseUsing(inst, player, durationLeft)` (`0x00bd232d`):
     - `timeUsed = 72000 - durationLeft`
     - `f = timeUsed * 0.05f` (`timeUsed / 20.0f`)
     - `f = (f * f + f * 2.0f) * 0.333333f` (`(f² + 2f) / 3`)
     - Si `f < 0.1f` retorna sin disparar. Si `f > 1.0f`, `f = 1.0f`.
     - Velocidad de disparo: `speed = f * 3.0f` (máximo `3.0 b/tick` = `60 b/s`), dispersión `1.0f`.
     - Si `f == 1.0f` llama `arrow->setCritical(true)`.
     - Encantamientos: `Power` → `Arrow::setEnchantPower(lvl)` (`0x00bafcc5`, suma `lvl * 0.5 + 0.5` al daño base), `Punch` → `Arrow::setEnchantPunch(lvl)` (`0x00bafcf9`, knockback float), `Flame` → `Arrow::setEnchantFlame(lvl)` (`0x00bafd4d`, enciende 100s = `0x64`), `Infinity` → `Arrow::setEnchantInfinity(lvl)` (no consume flecha normal `aux == 0`, sí consume tipped arrows `aux > 0`).
     - Aplica efectos de flecha con punta vía `ArrowItem::applyEffect(arrow, arrowInst)`.
     - Emite `LevelSoundEvent::Bow (0x14)` y gasta `inst->hurtAndBreak(1, player)`.
   - `getAnimationFrameFor(Mob&)` (`0x00bd2835`): Usa la misma curva `f`: retorna frame `0` (standby), `1` (`> 0.0`), `2` (`>= 0.65`), `3` (`>= 0.90` / `0.99`).

8. **`ArrowItem`** (vtable `0x01d90d98`, ctor `0x00bce595`):
   - `stackedByData = true`, `isValidAuxValue(aux)` (`0x00bcf5d9`): `aux == 0` o `Potion::getPotion(aux - 1)` válido (`0..37`).
   - `dispense()` (`0x00bce8ed`): Genera entidad `Arrow` con velocidad `1.1f`, offset `0.1` en Y, aplica `ArrowItem::applyEffect()`, emite `LevelEvent 1002` (`random.bow`).
   - `appendFormattedHovertext()` (`0x00bcf169`): Muestra efecto con factor de duración `0.125f` (`0x3e000000` = 1/8 de poción bebible).

9. **`SnowballItem`** (`0x01d934a8`), **`EggItem`** (`0x01d935ac`), **`EnderpearlItem`** (`0x01d92668`), **`ExperiencePotionItem`** (`0x01d9276c`):
   - `isThrowable() = true`. `Snowball`/`Egg`/`Enderpearl`: `maxStackSize = 16` (`0x10`). `ExperiencePotion`: `maxStackSize = 64`, `isGlint = true` (`0x00c09b51`).
   - `use()`: Remueve 1 (si no es creativo), lanza proyectil vía `Spawner::spawnProjectile`, emite `LevelSoundEvent::Throw (0x26)` (`random.bow` pitch `0.33..0.5`).
   - **`EnderpearlItem`**: Activa cooldown `CooldownType::EnderPearl (1)` (`0x00c09b11`) de **`20` ticks** (`0x14`, 1.0 s, `0x00c09b15`) vía `ItemInstance::startCoolDown(player)`. Sin `dispense()` override.
   - `SnowballItem::dispense()` (`0x00c37e05`), `EggItem::dispense()` (`0x00c38741`), `ExperiencePotionItem::dispense()` (`0x00c09de1`): Disparan desde dispenser con `LevelEvent 1002`.

10. **`EnderEyeItem`** (vtable `0x01d92564`, ctor `0x00c094d1`):
    - `isThrowable() = true`. `use()` (`0x00c094f1`): Consulta ubicación de Stronghold al `ChunkSource` de la dimensión; si existe, crea entidad `EyeOfEnder` (`EntityFactory::createSpawnedEntity`), llama `EyeOfEnder::signalTo(player, strongholdPos)` (`0x00b776a1`), consume 1 en survival y emite `LevelSoundEvent::Throw (0x26)`. (Nota: la inserción en `EndPortalFrameBlock` ocurre en `EndPortalFrameBlock::use`).

11. **`FireChargeItem`** (vtable `0x01d92870`, ctor `0x00c0a0bd`):
    - `useOn()` (`0x00c0a65d`): Igual que `FlintAndSteelItem` (coloca `mFire` o abre portal del Nether en `mObsidian`), pero consume 1 unidad del stack y emite `LevelEvent 1008` (`0x3f0` → `mob.ghast.fireball`).
    - `dispense()` (`0x00c0a0e1`): Genera `SmallFireball` en dirección de la cara con ruido gaussiano `σ = 0.05` y emite `LevelEvent 1008`.

12. **`FishingRodItem`** (vtable `0x01d92974`, ctor `0x00c0a961`):
    - `maxStackSize = 1`, **`maxDamage = 384`** (`0x180`, `0x00c0a99a`), `isHandEquipped() = true`, `isMirroredArt() = true`, `requiresInteract() = true`, `getInteractText()` = `"action.interact.fishing"`, `getEnchantValue() = 1`.
    - `use()` (`0x00c0ad79`): Si el jugador tiene un `FishingHook` activo, llama `FishingHook::retrieve()` (`0x00b6ec95`) y aplica el daño retornado vía `hurtAndBreak(dmg, &player)` (`3` al enganchar entidad/mob, `1` al pescar pez/tesoro, `2` si está clavado en bloque, `0` en agua libre); si no hay anzuelo, lanza `FishingHook` con `Spawner::spawnProjectile` y sonido `Throw (0x26)`.

13. **`PotionItem`** (`0x01d94548`), **`SplashPotionItem`** (`0x01d9495c`), **`LingeringPotionItem`** (`0x01d93efc`), **`BottleItem`** (`0x01d913b0`):
    - `PotionItem::PotionItem` (`0x00c4bf3d`): `maxStackSize = 1`, `stackedByData = true`, `uniqueAuxValues = true`, `useAnim = Drink (2)`, `maxUseDuration = 32` (`0x20`). `isGlint()` (`0x00c4d145`): `true` si `getEffectId() != 0` (cualquier poción con `MobEffect`).
    - `PotionItem::useTimeDepleted()` (`0x00c4cd6d`): Aplica `Potion::getMobEffect()` con `Mob::addEffect()`, devuelve `Item::mGlass_bottle` al inventario.
    - `SplashPotionItem::use()` (`0x00c4f319`) & `dispense()` (`0x00c4f5e1`): Lanza `ThrownPotion` (`isLinger = false`) aplicando aux con `PotionItem::applyEffect()`.
    - `LingeringPotionItem::use()` (`0x00c42821`) & `dispense()` (`0x00c42af5`): Lanza `ThrownPotion` con `ThrownPotion::setLinger(true)`.
    - `BottleItem::useOn()` (`0x00bd1dfd`, `isLiquidClipItem=true`): Primero busca `AreaEffectCloud` en AABB expandido `+2.0`; si es nube de dragón (`ParticleType::DragonBreath`), reduce radio en `-0.5f` y entrega `Item::mDragon_breath` (`437`). Si apunta a `Block::mStillWater`, entrega `Item::mPotion` (`aux=0`, Water Bottle).

14. **`ChorusFruit`** (vtable `0x01d918d4`, ctor `0x00bd5191`):
    - `useAnim = Eat (1)`, `maxUseDuration = 32` (`0x20`).
    - `getCooldownType() = CooldownType::ChorusFruit (0)` (`0x00bd5381`), `getCooldownTime() = 20` ticks (`0x00bd5385`).
    - `useTimeDepleted()` (`0x00bd51f9`): Restaura `nutrition=4`, `FoodConstants::FOOD_SATURATION_LOW`; intenta hasta 16 teletransportes aleatorios en rango `[-8, +8]` (`x, y, z`); emite `LevelEvent 1018` (`0x3fa` `mob.endermen.portal`) en origen y destino.

### 5.3 Ítems de Utilidad, Colocación y Especiales

15. **`BucketItem`** (vtable `0x01d915b8`, ctor `0x00bd2b79`):
    - `auxValue` válidos (`0x00bd3f99`): `0` (vacío), `1` (leche), `8` (`Block::mFlowingWater->mID`), `10` (`Block::mFlowingLava->mID`).
    - `getMaxStackSize()` (`0x00bd2ee9`): `16` (`0x10`) si `aux == 0`, `1` si está lleno (`aux != 0`).
    - `isLiquidClipItem(aux)` (`0x00bd3f6d`): `true` solo si `aux == 0`. `isEmissive(aux)` (`0x00bd3f79`): `true` si `aux == 10` (lava).
    - `use()` (`0x00bd2f01`): Si `aux == 1` (leche), inicia animación `Drink (2)` durante `32` ticks; `useTimeDepleted()` (`0x00bd2f51`) limpia todos los efectos (`removeAllEffects`) y devuelve cubo vacío (`aux=0`).
    - `useOn()` (`0x00bd2fcd`): Vacío (`aux=0`) recoge agua/lava (`_takeLiquid` → sonidos `0x4f`/`0x50`). Lleno coloca agua/lava (`_emptyBucket` → sonidos `0x51`/`0x52`; agua en el Nether se evapora con sonido `0x1a` `fizz`).
    - `dispense()` (`0x00bd36e5`): Vacía o recoge líquido frente al dispenser y emite `LevelEvent 1000`.

16. **`BoatItem`** (vtable `0x01d912ac`, ctor `0x00bd0bf1`):
    - `maxStackSize = 1`, `stackedByData = true`, `isLiquidClipItem = true`. Aux `0..5` (Oak, Spruce, Birch, Jungle, Acacia, Dark Oak).
    - `useOn()` (`0x00bd0e05`) & `dispense()` (`0x00bd1425`): Crea entidad `Boat` (`setVariant(aux)`), rotación jugador `-90°` en `useOn`.

17. **`MinecartItem`** (vtable `0x01d94138`, ctor `0x00c45f81`):
    - `maxStackSize = 1`. Soporta `MinecartType`: `Rideable (0)`, `Chest (1)`, `TNT (3)`, `Hopper (4)` (`Furnace` no registrado en 1.0.2.1).
    - `useOn()` (`0x00c45fbd`): Requiere `BaseRailBlock::isRail(blockId)` y ausencia de colisión. `dispense()` (`0x00c47045`): Coloca en rail frontal o rail 1 bloque debajo.

18. **`MonsterPlacerItem`** (vtable `0x01d9423c`, ctor `0x00c47191`):
    - `stackedByData = true`, 39 iconos (`spawn_egg`), `auxValue` = legacy `EntityType` ID (`isValidAuxValue` `0x00c4a191`). `isLiquidClipItem` (`0x00c49d29`) `true` para mobs acuáticos (Squid/Guardian).
    - `useOn()` (`0x00c48d31`): Si el objetivo es `Block::mMobSpawner`, cambia su `BaseMobSpawner::setEntityId()`; en otro caso llama `spawnMobAt()` (con +0.5 Y extra sobre vallas `mFence`/`mNetherFence`). `dispense()` (`0x00c49d41`): Invoca el mob frente al dispenser.

19. **`DyePowderItem`** (vtable `0x01d91f90`, ctor `0x00c015dd`):
    - `isDye() = true`, `stackedByData = true`, 16 colores (`aux 0..15`, `COLOR_DESCS`).
    - `useOn()` (`0x00c01bb9`): `aux == 15` (Bone Meal) fertiliza bloques (`Block::onFertilized` + partículas `LevelEvent 2005`); `aux == 3` (Cocoa Beans) planta `Block::mCocoa` en laterales de `Jungle Log` (`RotatedPillarBlock::getType == 3`).
    - `dispense()` (`0x00c01ae9`): Fertiliza con `aux == 15`.

20. **`SkullItem`** (vtable `0x01d94858`, ctor `0x00c4df2d`):
    - `isValidAuxValue(aux)` (`0x00c4e725`): `aux < 6` (`0`=Skeleton, `1`=Wither Skeleton, `2`=Zombie, `3`=Steve/Player, `4`=Creeper, `5`=Dragon).
    - `useOn()` (`0x00c4df69`) & `dispense()` (`0x00c4e731`): Coloca `Block::mSkull`, configura `SkullBlockEntity` (tipo y rotación en 16 pasos `floor(yaw * 16/360 + 0.5) & 15`, factor `0.0444444f = 16/360`) y ejecuta `SkullBlock::checkMobSpawn()` (invocación del Wither).

21. **`BedItem`** (`0x00bcf9ad`), **`DoorItem`** (`0x00c0126d`), **`SignItem`** (`0x00c37409`), **`HangingEntityItem`** (`0x00c0c3bd`), **`EndCrystalItem`** (`0x00c09091`), **`LeadItem`** (`0x00c41f95`), **`RedStoneDustItem`** (`0x00c4d27d`), **`BlockPlanterItem`** (`0x00bd09c1`):
    - `BedItem`: `maxStackSize = 1`; coloca pie + cabeza (`BedBlock::HEAD_PIECE_DATA`) según yaw (`0.0111111f = 4/360`), requiere soporte sólido en ambos bloques, emite sonido `place`.
    - `DoorItem`: `maxStackSize = 64`; coloca puerta de 2 bloques con bisagra automática (`DoorItem::place`).
    - `SignItem`: `maxStackSize = 16`; coloca `mSign` (16 ángulos `0.0444444f`) o `mWallSign` en caras laterales.
    - `HangingEntityItem` (`painting`): Crea entidad `Painting` en cara lateral válida.
    - `EndCrystalItem`: `useOn` (`0x00c09091`) solo permite colocar sobre `Block::mObsidian` o `Block::mBedrock` con 2 bloques de aire libres y sin entidades en AABB `1×2×1`; invoca `EndDragonFight::tryRespawn()` en The End.
    - `LeadItem`: `useOn` (`0x00c41f95`) ata mobs con correa a vallas (`LeadItem::bindPlayerMobs`).
    - `CarrotOnAStickItem` (`0x00bd4811`): `maxStackSize = 1`, `maxDamage = 26` (`0x1a`), `isHandEquipped = true`, `isMirroredArt = true`, `requiresInteract = true`.
    - `MapItem` (`358`, `0x00c42ff1`) & `EmptyMapItem` (`395`, `0x00c01f5d`): `isComplex() = true`. `EmptyMapItem::use()` (`0x00c02069`) crea `MapItemSavedData` (con marcador de jugador si `aux == 2`), convierte en `Item::mFilledMap`. `MapItem::inventoryTick()` (`0x00c43ce1`) actualiza exploración y envía `ClientboundMapItemDataPacket`.
    - `CompassItem` (`345`, `0x00bd5add`) & `ClockItem` (`347`, `0x00bd5399`): `m_animatesInToolbar = true`; `Compass` tiene **32 frames** (`0x20`), `Clock` tiene **64 frames** (`0x40`).
    - `CoalItem` (`263`, `0x00c34759`): `stackedByData = true`; `aux=0` (`coal`), `aux=1` (`charcoal`).

---

## 6. Gráficos, Iconos, Atlas y Renderers Especiales

### 6.1 Atlas de Ítems (`assets/resource_packs/vanilla/textures/item_texture.json`)
- Atlas: `atlas.items`, **180** claves en `texture_data`, de las cuales **21** son multi-frame/variante:
  - Herramientas/armaduras (`5` tiers: wood/leather=0, stone/chain=1, iron=2, gold=3, diamond=4): `sword`, `shovel`, `pickaxe`, `axe`, `hoe`, `helmet`, `chestplate`, `leggings`, `boots`.
  - Especiales: `bow_pulling` (3 frames), `fishing_rod` (2: uncast/cast), `elytra` (2: intacta/rota), `bucket` (4: empty/milk/water/lava), `boat` (6 maderas), `dye_powder` (16), `spawn_egg` (39), `chalkboard` (3), `potion_bottle_drinkable` (25), `potion_bottle_splash` (25), `potion_bottle_lingering` (25), `tipped_arrow` (25).
- **Offsets VR/mano (`items_client.json` + `items_offsets_client.json`)**: `Item::initClient(Json::Value&, Json::Value&)` (`0x00c0f265`) asigna `mRenderingAdjTrans`, `mRenderingAdjRot`, `mRenderingAdjScale` y `mHoverTextColorFormat`.

### 6.2 Renderers Especiales Verificados en el Binario

| Renderer / Modelo | Símbolos y Direcciones | Comportamiento Exacto |
| :--- | :--- | :--- |
| **`ItemInHandRenderer`** | `renderItem` `0x01253e51`, `_renderItemRepositionByJSON`, `rebuildItem`, `_getRenderCall` | Renderiza ítems 3D extruidos en mano (escala pixel `0.0625f = 1/16`), bloques 3D vía `EntityBlockRenderer`, calaveras vía `SkullBlockRenderer::renderSkull`, mapas en 1ra persona, y caña de pescar con línea usando `FishHookRenderer::BOBBER_SIZE`. Aplica transformaciones de arco tensado, animación de comer/beber y offsets JSON (`_renderItemRepositionByJSON`). |
| **`ItemRenderer`** / **`InventoryItemRenderer`** / **`FlyingItemRenderer`** | `InventoryItemRenderer::render` `0x00e2c039`, `_getRenderTypeFromItem` `0x00e2bfed`; `FlyingItemRenderer::render` `0x00e21cc5` | Renderiza slots GUI (2D sprite, bloque isométrico 3D, barra de durabilidad, overlay foil/glint si `item->isGlint()`, tinta `item->getColor()` para armaduras de cuero/caballo) y animación de ítem volando al transferir. |
| **`ItemSpriteRenderer`** | `render` `0x0122d481` | Billboard orientado a cámara (`buildQuad` + `renderQuad`) usado para `Snowball`, `ThrownEgg`, `ThrownEnderpearl`, `ThrownExpBottle`, `EyeOfEnder`. |
| **`ThrownPotionRenderer`** | `ThrownPotionRenderer::render` `0x0123c2ed` (hereda de `ItemSpriteRenderer`) | Renderiza sprite de `SplashPotionItem` / `LingeringPotionItem` según `ThrownPotion::getPotionId()` y `isLinger()`. |
| **`FireballRenderer`** | `FireballRenderer` `0x0122027d`, `render` `0x01220395` | Billboard con rotación de cámara `EntityRenderDispatcher::getCameraRot()` (`180°`), escala configurable en constructor (`SmallFireball` vs `LargeFireball` vs `DragonFireball`), material transparente (`getTransparentEntityMaterial`). |
| **`ArrowRenderer`** | `ArrowRenderer` `0x0120f5f5`, `render` `0x0120f911` | Textura `textures/entity/arrows.png`, 2 planos cruzados + aletas traseras, aplica sacudida `shakeTime` al clavarse y tinte de color de efecto para tipped arrows (`Arrow::getAuxValue() > 0`). |
| **`FishHookRenderer`** | `FishHookRenderer::render` `0x012209e9` | Dibuja flotador billboard (`BOBBER_SIZE`) + cuerda parabólica (`LineStrip`) desde la punta de la caña del dueño hasta el anzuelo. |
| **`ElytraModel`** | `ElytraModel::ElytraModel()` `0x0112cd99`, `prepareMobModel` `0x0112cefd`, `render` `0x0112ce7d` | Dos `ModelPart` (`leftWing`, `rightWing`), UV `(22, 0)` sobre textura `64×32` (`0x16, 0x0, 0x40, 0x20`). `addBox(Vec3(-10, 0, 0), Vec3(10, 20, 2), 1.0f)` (`0xc1200000=-10`, `0x41200000=10`, `0x41a00000=20`, `0x40000000=2`, inflate `1.0f`), ala derecha espejada (`mMirror=true` en `+0x1dc`). `prepareMobModel` interpola ángulos al volar/agacharse. |
| **`ArmorItem::getIcon`** (Elytra) | `ArmorItem::getIcon` `0x00bce411` | Si `isElytra()` y `isElytraBroken(auxValue)` (`damage >= 431`), retorna icono `elytra[1]` (alas rotas); si no, `elytra[0]`. |
| **`BowItem::getIcon`** | `BowItem::setIcon` `0x00bd2171`, `getIcon` `0x00bd2b65` | Frame `0` = `bow_standby`, frames `1..3` = `bow_pulling[0..2]`. |
| **`CompassSpriteCalculator`** & **`ClockSpriteCalculator`** | `CompassItem` `0x00bd5add` (`32` frames), `ClockItem` `0x00bd5399` (`64` frames) | Física de aguja amortiguada (`wobble`) que selecciona índice `0..31` (brújula hacia spawn, gira al azar en Nether/End) y `0..63` (reloj según tiempo del día, gira al azar en Nether/End). |
| **`ItemFrameRenderer`** | `ItemFrameRenderer` `0x01228909`, `drawItem` `0x01229141`, `buildFrameMesh` `0x01229b4d`, `buildMapFrameMesh` `0x01229e51` | Renderiza marco normal o expandido para mapas, ítem rotado en incrementos de 45° (`8` pasos) y etiqueta si tiene `CustomName`. |

---

## 7. Audios Asociados a Ítems (Binario + `sounds.json` / `vanilla_sounds.json`)

| Acción / Ítem | Símbolo + Dirección | Evento (`LevelSoundEvent` / `LevelEvent`) | Clave `sounds.json` | Volumen | Pitch |
| :--- | :--- | :--- | :--- | :--- | :--- |
| Disparo de arco (`BowItem`) | `BowItem::releaseUsing` `0x00bd232d` | `LevelSoundEvent::Bow` (`0x14`) | `random.bow` | `1.0` | `[0.83, 1.25]` |
| Impacto de flecha (`Arrow`) | `ProjectileComponent::onHit` `0x00b123f1` (`arrow.json`) | `LevelSoundEvent::BowHit` (`0x38`) | `random.bowhit` | `1.0` | `[1.09, 1.30]` |
| Recoger flecha | `Arrow::playerTouch` `0x00bb1a01` | `LevelEvent 1030` (`0x406`) | `random.pop` | `0.2` | `2.0 + (r1-r2)*1.4` (`[0.6, 3.4]`) |
| Lanzar Snowball / Egg / EnderPearl / Splash / Lingering / XP Bottle / EyeOfEnder / FishingRod | `SnowballItem::use` `0x00c37b75`, `EggItem::use` `0x00c384b9`, `EnderpearlItem::use` `0x00c09879`, `ExperiencePotionItem::use` `0x00c09b55`, `SplashPotionItem::use` `0x00c4f319`, `LingeringPotionItem::use` `0x00c42821`, `EnderEyeItem::use` `0x00c094f1`, `FishingRodItem::use` `0x00c0ad79` | `LevelSoundEvent::Throw` (`0x26`) | `random.bow` (player) | `0.5` | `[0.33, 0.50]` |
| Rotura de poción arrojadiza / XP Bottle | `LevelRenderer::levelEvent` `0x0126b16e` | `LevelEvent 2002` (`0x7d2`) | `random.glass` | `1.0` | `0.9 + r*0.1` |
| Rotura de herramienta / arma / armadura | `ItemInstance::hurtAndBreak` | `LevelSoundEvent::Break` (`0x04` / `break` en `vanilla_sounds.json`) | `random.break` | `1.0` | `0.9` |
| Comer / Beber / Eructo | `Player::completeUsingItem` / `FoodItemComponent` | `LevelSoundEvent::Eat` (`0x1e`), `Drink` (`0x1d`), `Burp` (`0x16`) | `random.eat`, `random.drink`, `random.burp` | `0.5` | `[0.9, 1.0]` |
| Teletransporte Chorus Fruit / Ender Pearl | `ChorusFruit::useTimeDepleted` `0x00bd51f9` | `LevelEvent 1018` (`0x3fa`) | `mob.endermen.portal` | `1.0` | `1.0` |
| Encender con Pedernal (`FlintAndSteelItem`) | `FlintAndSteelItem::useOn` `0x00c0b3e1` | `LevelSoundEvent::Ignite` (`0x2f`) | `fire.ignite` | `1.0` | `[0.8, 1.2]` |
| Encender / disparar Bola de Fuego (`FireChargeItem`) | `FireChargeItem::useOn` `0x00c0a65d`, `dispense` `0x00c0a0e1` | `LevelEvent 1008` (`0x3f0`) | `mob.ghast.fireball` | `10.0` | `1.0 + (r1-r2)*0.2` |
| Llenar cubo agua / lava (`BucketItem`) | `BucketItem::_takeLiquid` `0x00bd32d0` | `0x4f` (`bucket.fill.water`), `0x50` (`bucket.fill.lava`) | `bucket.fill_water`, `bucket.fill_lava` | `1.0` | `1.0` |
| Vaciar cubo agua / lava (`BucketItem`) | `BucketItem::useOn` `0x00bd2fcd` | `0x51` (`bucket.empty.water`), `0x52` (`bucket.empty.lava`) | `bucket.empty_water`, `bucket.empty_lava` | `1.0` | `1.0` |
| Agua evaporada en el Nether | `BucketItem::_emptyBucket` `0x00bd3448` | `LevelSoundEvent::Fizz` (`0x1a`) | `random.fizz` | `0.7` | `[1.2, 2.0]` |
| Ordeñar vaca (`BucketItem`) | `Cow` interact | `LevelSoundEvent::Milk` (`0x2b`) | `mob.cow.milk` | `1.0` | `1.0` |
| Esquilar oveja/mooshroom (`ShearsItem`) | `Sheep` interact | `LevelSoundEvent::Shear` (`0x2a`) | `mob.sheep.shear` | `1.0` | `1.0` |
| Arar tierra (`HoeItem`) / Camino (`ShovelItem`) | `HoeItem::useOn` `0x00c0d72d`, `ShovelItem::useOn` `0x00c4dcb1` | `LevelSoundEvent::ItemUseOn` (`0x00`) | `step.<blockSound>` | `1.0` | `0.8` |
| Colocar bloques / Cama / Losas / Planters | `BlockItem::useOn` `0x00bcfca5`, `BedItem::useOn` `0x00bcf9ad`, `BlockPlanterItem::useOn` `0x00bd09c1` | `LevelSoundEvent::Place` (`0x05`) / `ItemUseOn` (`0x00`) | `dig.<blockSound>` | `1.0` | `0.8` |
| Equipar silla / armadura caballo | `Horse` interact | `LevelSoundEvent::Saddle` (`0x23`), `Armor` (`0x24`) | `mob.horse.leather`, `mob.horse.armor` | `0.5` / `1.0` | `1.0` |
| Picada de anzuelo (`FishingHook`) | `FishingHook::_fishhookEvent` `0x00b6f8d5` | `LevelSoundEvent::Splash` (`0x19`) | `random.splash` | `1.0` | — |
| Ítem en lava (`ItemEntity`) | `ItemEntity::normalTick` `0x00b79549` | `LevelSoundEvent::Fizz` (`0x1a`) | `random.fizz` | `0.4` | `[2.0, 2.4]` |
| Dispensar ítems / flechas / huevos | `Item::dispense` overrides | `LevelEvent 1000` (`0x3e8` click) / `1002` (`0x3ea` bow) | `random.click`, `random.bow` | `1.0` | `1.0` |

---

## 8. Físicas de Proyectiles y Entidades Asociadas a Ítems

### 8.1 Motor Base de Proyectiles (`ProjectileComponent` `0x00b11ced` + `Throwable` `0x00bb5531`)
En MCPE 1.0.2.1 casi todos los proyectiles usan `ProjectileComponent`, inicializado por defecto en `0x00b11ced` y sobreescrito por `assets/behavior_packs/vanilla/entities/*.json` vía `ProjectileComponent::initFromDefinition()` (`0x00b11fc9`):
- **Defaults de `ProjectileComponent`** (`0x00b11ced`):
  - `mPower = 1.0f` (`+0x114`), `mSplashRange = 4.0f` (`+0x168`), **`mInertia` (air drag) = `0.99f`** (`0x3f7d70a4` en `+0x178`), **`mLiquidInertia` (water drag) = `0.60f`** (`0x3f19999a` en `+0x17c`).
- **Defaults de `Throwable`**:
  - `getThrowPower()` (`0x00bb5939`): `1.5f` (`0x3fc00000`).
  - `getThrowUpAngleOffset()` (`0x00bb593f`): `0.0f`.
  - `getGravity()` (`0x00bb5943`): `0.03f` (`0x3cf5c28f`).
- **Disparo (`ProjectileComponent::shoot` `0x00b12921` / `Throwable::shoot` `0x00bb5a89` / `Arrow::shoot` `0x00baf241`)**:
  - Normaliza dirección, añade dispersión gaussiana `gaussian() * 0.0075f * uncertainty` en cada eje, multiplica por `power` (`b/tick`) y actualiza `yaw/pitch = atan2(...) * RADDEG`.
- **Integración por tick (`ProjectileComponent::handleMovementGravity` `0x00b13e99` y `tick` `0x00b133c1`)**:
  1. Raycast bloque (`BlockSource::clip`) + búsqueda de entidades en `AABB::expanded(vel).grow(1.0)` (raycast `AABB::clip`).
  2. Actualiza posición `pos += vel`, orienta `yaw`/`pitch` suavizado (`lerp 0.2f`).
  3. Si está en agua: emite 4 partículas de burbuja (`ParticleType::Bubble`, retroceso `0.25f * vel`) y usa `drag = mLiquidInertia` (default `0.60f`); en aire usa `drag = mInertia` (default `0.99f`).
  4. Aplica `vel *= drag`, luego `vel.y -= mGravity`.

### 8.2 Tabla Completa de Proyectiles y Entidades Asociadas (Binario + `entities/*.json`)

| Entidad (Ítem) | AABB (`W × H`) | Velocidad inicial (`power`, b/tick) | Gravedad (`b/tick²`) | Drag Aire / Agua (`inertia` / `liquid_inertia`) | `angleOffset` / `offset` | Efecto / Daño al Impactar y Mecánicas Especiales | Fuentes (Símbolo / JSON) |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **`Arrow`** (`arrow` / `bow`) | `0.5 × 0.5` | Jugador: `f * 3.0` (máx `3.0`); Mob/JSON: `1.6` | `0.05` | `0.99` / `0.60` | `offset [0, -0.1, 0]` | Daño base `2.0` (`ProjectileComponent` + `Arrow::getBaseDamage` `0x00bafca1`; JSON mob `1` + semi-random); daño = `ceil(vel * baseDmg)` + crítico (`+rand(0..dmg/2+2)`), `Power` (`+0.5*lvl+0.5`), `Punch` (knockback), `Flame` (fuego `100s`); se clava en bloque (`stick_in_ground`), aplica efecto tipped (`ArrowEffectSubcomponent` `0x00b17b5d` × `0.125` dur). | `Arrow::normalTick` `0x00bafe49`, `BowItem::releaseUsing` `0x00bd232d`, `arrow.json` |
| **`Snowball`** (`snowball`) | `0.25 × 0.25` | `1.5` | `0.03` | `0.99` / `0.60` | `0.0°` | Partícula `snowballpoof`; daño **`3`** a `Blaze`, `0` + knockback al resto; se destruye al impactar. | `Snowball` `0x00bb53e1`, `snowball.json` |
| **`ThrownEgg`** (`egg`) | `0.25 × 0.25` | `1.5` | `0.03` | `0.99` / `0.60` | `0.0°` | Daño `0` + knockback; probabilidad `1/8` de generar `1` pollo bebé (`chicken`), y dentro de ese `1/8` otra prob `1/32` de generar `4` pollos bebés (`1/256` total). | `ThrownEgg` `0x00bb6d25`, `thrownegg.json` |
| **`ThrownEnderpearl`** (`ender_pearl`) | `0.25 × 0.25` | `1.5` | **`0.025`** | **`1.0`** / **`1.0`** | `0.0°` | Teletransporta al dueño (`teleport_owner`) causándole daño por caída (`5` HP en `TeleportOwnerSubcomponent`), `5.0%` de spawnear `1` `minecraft:endermite`. Cooldown ítem `20` ticks. | `ThrownEnderpearl` `0x00bb6e75`, `thrownenderpearl.json` |
| **`ThrownPotion`** (`splash_potion`) | `0.25 × 0.25` | `0.5` | `0.05` | `0.99` / `0.60` | **`-20.0°`** | Apaga fuego (`douse_fire`); radio splash `4.0` bloques (`+0x168`); escala efecto por distancia `1 - dist/4`; duración base `× 0.75` (`MobEffectInstance::getSplashEffect` `0x00abe9a5`); emite `LevelEvent 2002` (`random.glass`). | `ThrownPotion` `0x00bb72c9`, `SplashPotionEffectSubcomponent` `0x00b15389`, `thrownpotion.json` |
| **`ThrownPotion` Linger** (`lingering_potion`) | `0.25 × 0.25` | `0.5` | `0.05` | `0.99` / `0.60` | **`-20.0°`** | Apaga fuego y genera **`AreaEffectCloud`** (`0x00afbc29`): radio inicial `3.0`, `radius_on_use = -0.5`, duración `30s` (`600` ticks), `reapplication_delay = 40` ticks (`2s`), duración efecto `× 0.25`. | `AreaEffectCloud::normalTick` `0x00afc15d`, `lingeringpotion.json` |
| **`ThrownExpBottle`** (`experience_bottle`) | `0.25 × 0.25` | `0.5` | `0.05` | `0.99` / `0.60` | **`-20.0°`** | Libera `3..11` puntos de XP (`grant_xp: minXP=3, maxXP=11`) en orbes + `LevelEvent 2002` (`random.glass`). | `xppotion.json` |
| **`FishingHook`** (`fishing_rod`) | `0.15 × 0.15` | `1.5` (`0x00b6e791`) | `-0.04` en aire (`0x00b70321`) | Aire `0.92`, Agua `0.8` + flotación (`+0.035..0.15`) | dispersión `0.0075` | Se elimina si `distSqr > 1024` (`32` bloques, `0x00b70501`) o el dueño deja de sostener caña. `_pullCloser` (`0x00b6eb45`): aplica impulso `delta * 0.1` (`0x3dcccccd`) + `0.08` Y a entidad enganchada. `retrieve()` (`0x00b6ec95`) retorna coste de durabilidad (`3` entidad, `1` pez, `2` suelo). | `FishingHook` `0x00b6e159..0x00b70501`, `fishinghook.json` |
| **`SmallFireball`** (`fireball` dispenser / Blaze) | `0.31 × 0.31` | `1.3` | `0.0` | `1.0` (JSON) / `0.95` (`Fireball::getInertia` `0x00bb301f`) | `offset [0, 0.5, 0]` | Daño impacto **`5`** (sin knockback), prende fuego entidad y bloque (`catch_fire`), reflejable al golpear (`reflectOnHurt: true`). | `SmallFireball` `0x00bb5381`, `fireballsmall.json` |
| **`LargeFireball`** (Ghast) | `0.31 × 0.31` | `1.6` | `0.0` | `1.0` (JSON) / `0.95` (`0x00bb301f`) | `offset [0, -0.1, 0]` | Explota al impactar (`power=1`, `causesFire=true`), reflejable (`reflectOnHurt: true`). | `LargeFireball` `0x00bb304d`, `fireballlarge.json` |
| **`DragonFireball`** (Ender Dragon) | `0.31 × 0.31` | `1.3` | `0.0` | `1.0` / `0.95` | `offset [0, 0.5, 0]` | Crea `AreaEffectCloud` radio `6.0`, `potion=23` (Harming), partícula `dragonbreath`, duración `120s`, color RGB `[220, 0, 239]`, `affect_owner=false`. | `DragonFireball` `0x00bb1d89`, `dragonfireball.json` |
| **`WitherSkull`** (Normal / Dangerous) | `0.15 × 0.15` | `1.2` / `0.6` (blue) | `0.0` | `0.95` / **`0.73`** (`0x3f3ae148` si peligrosa, `0x00bb7ca3`) | `offset [0, -0.1, 0]` | Explota (`power=1`, `causesFire=false`, `maxResistance=4.0` en azul); aplica `Wither II` (`0t` Easy, `200t` Normal, `800t` Hard). | `WitherSkull::onHit` `0x00bb78a1`, `wither_skull*.json` |
| **`ShulkerBullet`** | `0.625 × 0.625` | `1.6` (homing) | `0.05` (homing sin caída normal) | Homing `handleMovementHoming` (`0x00b13ca1`, paso `0.15`) | `offset [0, -0.1, 0]` | Daño **`4`** + knockback + `Levitation` (`200t`, `amp=8` en JSON), destruible al golpear (`destroyOnHurt: true`), partícula `largeexplode`. | `ShulkerBullet` `0x00bb52e1`, `shulker_bullet.json` |
| **`EyeOfEnder`** (`ender_eye`) | `0.25 × 0.25` | Progresiva hacia objetivo (`12` horiz, `+8` Y en `signalTo` `0x00b776a1`) | Flota (`+0.015` hacia target, sin gravedad) | Suavizado `0.0025` / `0.2` (`0x00b77861`) | — | Vuela `80` ticks (`4s`) hacia el Stronghold emitiendo partículas de portal; al expirar tiene `80%` de caer como ítem `Item::mEnderEye` y `20%` de romperse (`LevelEvent 2003`). | `EyeOfEnder::normalTick` `0x00b77861`, `eyeofender.json` |
| **`EnderCrystal`** (`end_crystal`) | `0.98 × 0.98` | Estática | `0.0` | — | — | Al recibir daño (`_hurt` `0x00aff0d1`) explota (`power=6.0`) y notifica `EndDragonFight::onCrystalDestroyed()`. | `EnderCrystal` `0x00afe971`, `endercrystal.json` |
| **`ItemEntity`** (ítem dropeado) | `0.25 × 0.25` | Aleatoria | **`-0.04`** (`0x00b79549`) | Aire **`0.98`**, suelo **`0.588`** (`0.98 × 0.6`, o `block.friction * 0.98`) | — | Tiempo de vida **`6000` ticks** (`0x1770` = 5 min, `0x00b79190`), salud `5` (`0x00b791a8`), se quema en lava con salto `0.2` y sonido `fizz` (`0x1a`). | `ItemEntity` `0x00b79121`, `normalTick` `0x00b79549` |
| **`Boat`** (`boat`) | `1.4 × 0.455` | — | — | — | `2` asientos (`[0,0,0]` solo; `[0.2,0,0]` y `[-0.6,0,0]` con 2) | Apilable (`is_stackable`), `rotate_rider_by=-90`, loot `loot_tables/entities/boat.json`. | `boat.json` |
| **`Minecart*`** (`minecart`, `chest`, `hopper`, `tnt`) | `0.98 × 0.7` | — | — | `rail_movement` | — | Chest: `27` slots; Hopper: `5` slots + `item_hopper`; TNT: `fuseLength=4s`, `power=3`, ignitable con `flint_and_steel`, `fireball:0`, `fire_aspect` o activator rail. | `minecart*.json` |
| **`PrimedTnt`** | `0.98 × 0.98` | Horiz `0.02 b/t`, Vert `0.20 b/t` | `-0.04` | `0.98` | — | `fuseLength = 4s` (`80` ticks; `0.5..2.0s` por explosión en cadena), `power = 4`, `causesFire = false`. | `PrimedTnt` `0x00b7cd7d`, `tnt.json` |
