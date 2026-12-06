# Verificación QA Independiente — Fase 4 (4A + 4B + 4C: End, Océano, Jefes, Proyectiles Especiales, HUD y Efectos)

**Rama:** `retry`  
**Especificaciones:** `docs/extraction/fase4a_end_ocean_mobs.md`, `docs/extraction/fase4b_bosses_dragonfight.md`  
**Estado:** **APROBADO (100% VERIFICADO EN CÓDIGO, ASSETS Y EJECUCIÓN EN VIVO)**

---

## 1. Compilación, Assets y Pruebas Obligatorias en Vivo (Post-Fixes Finales)

| Prueba | Comando / Alcance | Resultado | Estado |
| :--- | :--- | :--- | :--- |
| Compilación | `cmake --build build -j$(nproc)` | `BUILD_EXIT=0` (`[100%] Built target minecraftpe`) | PASS |
| Test A (Arranque / menú) | `(cd build && timeout 6s ./minecraftpe)` | `TEST_A_EXIT=124` (sin `SIGSEGV`/`SIGABRT`) | PASS |
| Test B (Generación + 30 frames) | `(cd build && timeout 45s ./minecraftpe --bench-chunks --bench-world worlds/_smoke_test --bench-seed 12345 --bench-frames 30) && rm -rf build/worlds/_smoke_test` | `TEST_B_EXIT=0` (0 errores `TileEntityType`/`AABB`/`Unknown category`/crashes) | PASS |
| Auditoría física de texturas | 156 rutas `textures/*.png|.tga` en `MobSystem.{h,cpp}`, `renderer.cpp`, `ProjectileTntSystem.h`, `InventoryScreens.cpp`, `GuiContext.h` | `156/156` presentes (`MISSING: []`) | PASS |
| Auditoría de eventos de sonido | 23 eventos `playEvent("...")` referenciados | `23/23` presentes en `assets/sounds/sounds.json` | PASS |
| CMake | `handheld/src/CMakeLists.txt` | `EndDragonFight.cpp` (L516) y `EndDragonFight.h` (L1100) registrados | PASS |

---

## 2. Cobertura Auditada 1:1

### Sub-fase 4A — Mobs del End y Océano
- **`EnderMan`** (`MobSystem.{h,cpp}`, `renderer.cpp`, `Spawner.cpp`): `mMaxAutoStep = 1.0625f`, `avoidWater`/`!canFloat`, 2 `Portal`/tick, stare aggro `64m` con bypass por casco `Block::mPumpkin`, mandíbula `-19.0f` + jitter `±0.02f` + vel `0.45`, teletransporte (`±32`/`±16`) por agua/lluvia/luz/combate/25% melee + `tryDodgeProjectile` (64 intentos, 0 daño), 14 bloques `mMayTake` (`TakeBlock`/`LeaveBlock` + bloque 3D en brazos), aggro hacia `Endermite` y spawn sin restricción de luz en `DimensionId::TheEnd`.
- **`Endermite`** (`MobSystem.cpp`, `renderer.cpp`): `8 HP`, `2 dmg`, vel `0.25`, `flipDeg = 180°`, XP `3`, 2 `Portal`/tick, despawn a `2400` ticks sin `nameTag`, y `5%` spawn al impactar `ThrownType::EnderPearl`.
- **`Shulker` + `ShulkerBullet`** (`MobSystem.cpp`, `ProjectileTntSystem.h`, `renderer.cpp`): `30 HP`, `fire_immune`, unpushable, XP `5`, 16 texturas `shulker_*.png` + teñido con `DyePowderItem`, anclaje por cara (`DOWN..EAST`) con rotación en `render()`, estados `shulkerPeek` (`0/0.3/1.0`) + sonidos `open`/`close`/`shoot`, armadura `+20` (`* 0.2f`) + `hurt_closed` + rebote de flechas cerrado, teletransporte `±8` (5 intentos); `ShulkerBullet` (`spark.png`, homing por ejes `3.0 m/s`, destruible en `4.5m` con `Explode` + `mob.shulker.bullet.hit`, `4` daño + `MobEffect::LEVITATION` `200t`).
- **`Guardian` & `ElderGuardian`** (`MobSystem.cpp`, `OceanBiome.h`, `Spawner.cpp`, `renderer.cpp`): loot table corregida a `loot_tables/entities/elder_guardian.json`, nado 3D / `flop` en tierra, seguimiento de ojo `±1.5px X / ±1.0px Y`, Thorns `2` daño melee con púas extendidas, láser `80t`/`60t` con cancelación por LOS/`>16m` + `renderGuardianBeams` (`guardian_beam.png`), maldición `ElderGuardian` cada `1200t` en `50m` (`DIG_SLOWDOWN III` `6000t` + `mob.elderguardian.curse` + fantasma HUD 3s), y spawn en `Biome::deepOcean` (`id == 24`).
- **Huevos de spawn**: `38`, `49`, `50`, `54`, `55` verificados en `renderer.cpp`.

### Sub-fase 4B — Jefes (`WitherBoss`, `EnderDragon`), `EndDragonFight` y Proyectiles Especiales
- **`WitherBoss` + `WitherSkull`**: invocación T de 4 `Block::mSoulSand` + 3 cráneos `SkullType::WITHER`; HP `300/450/600`, armadura `4`, `+1 HP/20t`, `200t` carga invulnerable (`wither_invulnerable.png` + swell) + explosión `R=7.0f` y `mob.wither.spawn`; 3 cabezas disparando `WitherSkull` negras/azules destructivas (`WITHER II` `200t`/`800t`); Fase 2 (`<= 50%` HP) con `isPowered = true`, escudo `wither_armor.png` (UV scroll `cos(ageTicks*0.02)*3, ageTicks*0.01`, inmune a flechas), 3 `WitherSkeleton` en Normal/Hard y dash destructivo; muerte `200t` + explosión `R=7.0f` + `mob.wither.death` + drop único `NetherStar` (`wither_boss.json`) + `50` XP.
- **`EnderDragon` + `DragonFireball` + `AreaEffectCloud`**: modelo articulado `256×256` (`dragon.png`/`dragon_eyes.png`/`dragon_exploding.png`, buffer de latencia `64`), daño multiparte (`damageDragonPart`: cabeza `1.0x` vs cuerpo `0.25x`), inmune a flechas posado, destrucción `checkWalls`, máquina de 8 estados (`0..7` + `8=Dying`), curación por `EndCrystal` en `32m` (`+1 HP/10t` + `renderDragonHealBeams` con `endercrystal_beam.png`, `10` daño vía `onCrystalExploded`), `DragonFireball` reflejable en `4.5m` y `AreaEffectCloud` `isDragonBreath` (`ParticleType::DragonBreath` `#DC00EF`, `6` daño mágico c/`10t`, recolección con `Item::mGlass_bottle` → `Item::mDragon_breath` mirando a bloque o al aire), muerte `200t` con haces prismáticos + `mob.enderdragon.end` + `12000`/`500` XP.
- **`EndDragonFight`** (`EndDragonFight.{h,cpp}`, `renderer.cpp`): generación de 10 pilares (`TheEndBiomeDecorator::getSpikesForLevel` + `SpikeFeature`), 10 `EndCrystal`, podio inactivo/activo (`EndPodiumFeature`), `Block::mDragonEgg` en `podiumPos.above(4)` la primera vez, `EndGateway` en radio `96m` con destino a islas exteriores, y respawn con 4 `EndCrystal` cardinales en el borde del podio (`100t`).

### Sub-fase 4C — HUD de Jefes, Cielo del Wither y Efectos
- **Barra de jefe** (`Gui.cpp:42-77`, `MobSystem.cpp:2967-2987`): `EventBars.png` (`182×5` centrada arriba) con nombre `"Wither"` / `"Ender Dragon"` y progreso de carga/vida.
- **Oscurecimiento de cielo con Wither** (`renderer.cpp:5747-5752`): reduce `skyColor`/`fogColor` y `sunFactor` dentro de `128m`.
- **Efectos**: `MobEffect::WITHER` letal cada `40 >> amp` ticks (`MobEffect.cpp:71-76`) + corazones negros (`0.18, 0.15, 0.18`) y `POISON` oliva (`0.52, 0.72, 0.18`) en `Gui::renderHearts`; `MobEffect::LEVITATION` en `Camera::runMobTravel` (`renderer.cpp:1582-1589`); `DIG_SLOWDOWN`/`DIG_SPEED` en `evaluateBlockMining` (`renderer.cpp:2538-2550`).

---

## 3. Defectos Detectados en QA y Verificados tras Corrección (#77 → #78)

1. **Preservación de estado de `EndDragonFight` al cambiar de dimensión (`renderer.cpp:5422` + `EndDragonFight.cpp:69`)**: cambiado `gEndDragonFight.reset()` en `switchDimension` a `gEndDragonFight.arenaInitialized = false;` (manteniendo `reset()` + `mobManager.dragonPreviouslyKilled = false` solo al cargar/crear mundo) y añadido `!dragonKilled &&` antes de spawnear cristales de pilares en `ensureEndArena`.
2. **Daño completo de `EndCrystal` destruido al Dragón (`MobSystem.cpp:2957-2958`)**: `onCrystalExploded` ahora pasa `headPos` a `damageDragonPart(..., 10, headPos, ...)` infligiendo exactamente `10` de daño (en lugar de `2` por golpe corporal).
3. **Rebuild de chunks tras modificación de bloques por mobs (`renderer.cpp:8769`)**: añadido `flushWorldChangedBlocks(c.getRegion());` tras `mobManager.update(...)` para reconstruir bloques rotos/colocados por `WitherBoss`/`EnderDragon`/`EnderMan`.
4. **Doble drop de `NetherStar` en `WitherBoss` (`MobSystem.cpp:2885`)**: añadido `if (mob.type != MobType::WitherBoss)` antes de `spawnDropsForMob` en `damageMob()`, dejando un único drop al completar `witherDeathTicks >= 200`.
5. **Recolección de `DragonBreath` mirando al aire (`renderer.cpp:6996-7020`)**: movida la comprobación de `Item::mGlass_bottle` + `isDragonBreath` fuera del gate `hasUseHit`.
