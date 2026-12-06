# MCPE 1.0.2.1 — Comportamientos e IA de Mobs (Extracción 1:1)
> **Fuentes verificadas 1:1**:
> - Binario: `reference/1.0.2.1/libminecraftpe.so` (ELF 32-bit ARM EABI5 Thumb-2, 57,913 símbolos dinámicos en `.dynsym`).
> - Behavior Packs: `assets/behavior_packs/vanilla/entities/*.json` (70 archivos, 44 mobs jugables + 26 proyectiles/vehículos/utilidades).
> - Loot Tables: `assets/behavior_packs/vanilla/loot_tables/entities/*.json` (49 tablas).
> - Referencia cruzada de combate: `reference/1.0.2.1/combat_entities_system.md`.
> - Código actual auditado: `handheld/src/common/client/game/MobSystem.h`, `handheld/src/common/client/game/MobSystem.cpp`, `handheld/src/common/world/entity/`, `handheld/src/common/world/level/biome/`.
> - **Convención**: Direcciones de funciones con bit Thumb (`addr | 1`) según `nm -D -C`. Todo valor no verificado explícitamente se marca `[PENDIENTE]`.

---

## 1. Auditoría: Estado Actual del Repositorio vs MCPE 1.0.2.1
### 1.1 Resumen Cuantitativo
| Subsistema | MCPE 1.0.2.1 (`.so` + `behavior_packs`) | Repo actual (`retry`) | Brecha |
|---|---|---|---|
| **Mobs jugables** | **44** (42 supervivencia + `Npc` + `Agent`) | **9** ad-hoc en `MobManager` (`Pig, Cow, Sheep, Chicken, Zombie, Creeper, Skeleton, Spider, PigZombie`) | **35 mobs faltantes**, **9 incompletos** |
| **Clases C++ de Entidad** | 65 `::getEntityTypeId()` (36 clases `Mob` + proyectiles/vehículos) | 4 (`Entity`, `Mob`, `Player`, `ExperienceOrb`) | Faltan `PathfinderMob`, `Animal`, `Monster`, `WaterAnimal`, `TamableAnimal` y todas las subclases |
| **Sistema de AI Goals** | **77** clases `*Goal` + `GoalSelector` (`mGoalSelector`/`mTargetSelector`) + `GoalDefinition` (76 claves `minecraft:behavior.*`) | **0** (máquina de estados ad-hoc en `MobManager::update`) | 100% faltante |
| **Pathfinding / Navegación** | 3 clases (`PathNavigation`, `WallClimberPathNavigation`, `WaterBoundPathNavigation`) | Pathing A* simplificado en `MobManager` | Faltan `PathNavigation`, escalado de arañas, navegación acuática, apertura de puertas y evitación de agua/sol |
| **Componentes Data-Driven** | 78 claves JSON + `EntityDefinitionDescriptor` + `Component`s (`Breedable`, `Tameable`, `MountTaming`, `Interact`, `Ageable`, `Explode`, `Shooter`, `Teleport`, `Transformation`, `DamageSensor`, etc.) | **0** (no carga `assets/behavior_packs/vanilla/entities/*.json`) | 100% faltante |
| **Loot Tables** | **49** JSON en `loot_tables/entities/` | Hardcoded para 7 de 9 mobs (`Spider` y `PigZombie` **no tienen drops** en `MobSystem.cpp:1123-1164`, sin `furnace_smelt`, sin `Looting`) | 100% faltante |
| **Spawning (`Spawner`)** | `Spawner` con anillo 24–54m + exterior, PopCaps superficie/cueva por `Dimension`, 14 `checkSpawnRules`, `BaseMobSpawner`, biomas y estructuras | Biomas ya tienen `MobSpawnerData` en `handheld/src/common/world/level/biome/`, **pero** `MobManager::trySpawnMobs` los ignora y solo genera 7 mobs (caps fijos 12 pasivos / 10 hostiles) | `Spawner` y `BaseMobSpawner` faltantes |
| **Villager Trading** | **Stubbed en 1.0.2.1** (`MerchantRecipeList` y `Villager::*Trade*` son `bx lr` de 2 bytes; `trading/` vacío) | No implementado | Paridad 1:1 (trading se introdujo en MCPE 1.0.4) |

### 1.2 Deficiencias Específicas en los 9 Mobs Existentes (`MobSystem.cpp`)
- **Pig**: sin montura (`rideable`/`is_saddled`), sin `carrotOnAStick` (`boostable`/`controlled_by_player`), sin conversión a `PigZombie` por rayo, sin drops cocinados al morir ardiendo ni `Looting`.
- **Cow**: sin drops cocinados ni `Looting`, sin `follow_parent`, sin `AvoidWater`.
- **Sheep**: sin `follow_parent`, sin tabla `sheep_shear.json` ni `furnace_smelt`, sin probabilidades de color de spawn del JSON (`adult` events).
- **Chicken**: sin puesta de huevos (`6000 + rand()%6000`t en `Chicken::aiStep` `0x00af2a71`), sin Chicken Jockey (`find_mount`), sin drops cocinados.
- **Zombie**: sin bebés (`is_baby`, vel `0.35`, 12 XP), sin equipamiento (`zombie_equipment.json`), sin `break_door` en Hard, sin ataque a aldeanos/Iron Golems, sin conversión de aldeanos ni variantes Husk/ZombieVillager.
- **Creeper**: sin estado Charged por rayo (`power=6`), sin encender con mechero (`flint_and_steel`), sin huir de Ocelotes (`avoid_mob_type`), sin drop de disco musical por flecha de Skeleton (`Creeper::die` `0x00b89635`).
- **Skeleton**: sin `flee_sun`/`restrict_sun`, sin huir de lobos (`avoid_mob_type` 6m), sin equipamiento/encantamiento (`skeleton_gear.json`), sin variantes Stray/WitherSkeleton.
- **Spider**: **no spawnea en `trySpawnMobs`**, **no suelta drops en `spawnDropsForMob`**, sin `WallClimberPathNavigation`, sin neutralidad diurna (`environment_sensor` luz > 0.49), sin `leap_at_target`, sin Spider Jockey (1%).
- **PigZombie**: **no spawnea**, **no suelta drops en `spawnDropsForMob`**, sin propagación grupal de ira (`PigZombie::_hurt` `0x00b923d9` / `broadcastAnger` radio 20), sin bebés ni espada de oro (`zombie_pigman_gear.json`).

---

## 2. Arquitectura de IA, Atributos, Navegación y Estados (`libminecraftpe.so`)
### 2.1 Pipeline de Carga de IA (`Mob::createAIGoals` `0x00b7f737`)
En MCPE 1.0.2.1 **ninguna subclase de `Mob` llama directamente a `GoalSelector::addGoal()` en su constructor**. El único llamador en todo el binario es `Mob::createAIGoals()` (`0x00b7f737`):
```cpp
// Mob::createAIGoals() @ 0x00b7f737
// mGoalSelector   = this + 0xe24
// mTargetSelector = this + 0xe30
mGoalSelector.clearGoals();   // 0x00adbe4b
mTargetSelector.clearGoals(); // 0x00adbe4b
for (const GoalDefinition& def : mEntityDefinition->mGoals /* +0x1c, stride 0x1b4 */) {
    std::unique_ptr<Goal> goal = GoalDefinition::CreateGoal(*this, def); // 0x00ad0d0d
    if (!goal) continue;
    if (goal->isTargetGoal()) // vtable +0x24: TargetGoal::isTargetGoal() @ 0x00aca109
        mTargetSelector.addGoal(def.mPriority /* +0x4 */, std::move(goal));
    else
        mGoalSelector.addGoal(def.mPriority /* +0x4 */, std::move(goal));
}
```
- **`GoalSelector::_canCoExist`** (`0x00adbfe5`) y **`Goal::setRequiredControlFlags(int)`** (`0x00acf2e5`): dos goals simultáneos no pueden compartir bits de control (`(a.flags & b.flags) == 0`). Máscara de bits: **`0x1` = MOVE**, **`0x2` = LOOK**, **`0x4` = JUMP** (`0x3` = MOVE|LOOK, `0x5` = MOVE|JUMP, `0x7` = MOVE|LOOK|JUMP).
- **Eventos dinámicos**: `EntityDefinitionDescriptor::executeEvent` (`0x00b5368f`) añade/remueve `component_groups` y reconstruye goals/componentes en caliente (ej. crecer de bebé a adulto, domesticar, enfadarse, cambiar de fase).

### 2.2 Atributos Base Registrados en C++
Solo existen **3** métodos `::registerAttributes()` en `libminecraftpe.so`; todos los demás valores provienen de `entities/*.json` vía `Mob::initializeComponents()` (`0x00b7ef71`):
| Clase / Símbolo | Atributo (`SharedAttributes::*`) | Rango / Default Exacto (C++) |
|---|---|---|
| `Mob::registerAttributes()` (`0x00b7e74d`) | `HEALTH` | `HealthAttributeDelegate`, default/max `20.0f` (`0x41a00000`) |
| `Mob::registerAttributes()` (`0x00b7e74d`) | `ABSORPTION` | `setMaxValue(16.0f)` (`0x41800000`) |
| `Mob::registerAttributes()` (`0x00b7e74d`) | `KNOCKBACK_RESISTANCE` | max `1.0f` (`0x3f800000`), default `0.0f` |
| `Mob::registerAttributes()` (`0x00b7e74d`) | `MOVEMENT_SPEED` | default `0.7f` (`0x3f333333`) |
| `Mob::registerAttributes()` (`0x00b7e74d`) | `LUCK` | `setRange(-1024.0f, 0.0f, 1024.0f)` (`0xc4800000..0x44800000`) |
| `Mob::registerAttributes()` (`0x00b7e74d`) | `FALL_DAMAGE` | default `1.0f` (`0x3f800000`) |
| `Mob::registerAttributes()` (`0x00b7e74d`) | `FOLLOW_RANGE` | `setRange(0.0f, 16.0f, 2048.0f)` (`0x41800000..0x45000000`) |
| `Horse::registerAttributes()` (`0x00af34d9`) | `Horse::JUMP_STRENGTH` | `setRange(0.0f, 0.7f, 2.0f)` (`0x3f333333..0x40000000`) |
| `Player::registerAttributes()` (`0x00ba01a1`) | `ATTACK_DAMAGE`, `HEALTH`, etc. | `ATTACK_DAMAGE=2.0f`, `HEALTH=20.0f` (ver `combat_entities_system.md`) |

### 2.3 Pathfinding y Navegación (`PathNavigation`)
- **`PathNavigation::PathNavigation(Mob&, float)`** (`0x00ae856d`): creado en `Mob::Mob` (`0x00b7e39a`) en `[mob + 0xe1c]` con `maxDist = 16.0f` (`0x41800000`). Setters: `setAvoidWater` (`0x00ae8611`), `setCanOpenDoors` (`0x00ae861d`), `setCanPassDoors` (`0x00ae8629`), `setAvoidSun` (`0x00ae8635`), `setCanFloat` (`0x00ae863d`), `setAvoidPortals` (`0x00ae8643`).
- **`WallClimberPathNavigation`** (`0x00ae9451..0x00ae9697`): instanciada con `16.0f` por **`Spider`** (`0x00b96762`) y **`CaveSpider`** (`0x00b96926`). Permite avanzar hacia el target escalando paredes.
- **`WaterBoundPathNavigation`** (`0x00ae969d..0x00ae9afd`): instanciada por **`Guardian`** / **`ElderGuardian`** (`0x00b8f8b2`). Navegación 3D exclusiva en agua.
- **Flags configurados en constructores C++ (verificados por llamada PLT)**:
  - `setAvoidWater(true)`: `Cow` (`0x00af2f66`), `MushroomCow` (`0x00af2fe6`), `Horse` (`0x00af3312`), `IronGolem` (`0x00af5792`), `Ocelot` (`0x00af5d3e`), `Pig` (`0x00af61de`), `Rabbit` (`0x00af671c`), `Sheep` (`0x00af91c0`), `SnowGolem` (`0x00af93fc`), `Blaze` (`0x00b88ce0`), `EnderMan` (`0x00b8ce6c`), `Witch` (`0x00b96aca`, dinámico en `Witch::aiStep` `0x00b96b3c`), `Villager` (`0x00b99e62`).
  - `setCanOpenDoors(true)`: `Zombie` (`0x00b98322`, aplica a `ZombieVillager`/`Husk`), `Villager` (`0x00b99e56`). Modulado dinámicamente por `MoveThroughVillageGoal` (`0x00ae090c`) y `RestrictOpenDoorGoal` (`0x00ae3e66`).
  - `setCanFloat(true)`: activado automáticamente por `FloatGoal::FloatGoal` (`0x00ace80c`), `SlimeFloatGoal::SlimeFloatGoal` (`0x00b96624`) y `WitherBoss::reloadHardcoded` (`0x00aff7c2`).
  - `setCanFloat(false)`: explícito en `EnderMan::EnderMan` (`0x00b8ce76`).
  - `FollowOwnerGoal` (`0x00acea90`/`0x00aceade`) y `TemptGoal` (`0x00ae7b58`/`0x00ae7baa`) desactivan `AvoidWater` temporalmente mientras siguen al jugador y lo restauran en `stop()`.

### 2.4 Registro Completo de Goals (`GoalDefinition::_initMap` `0x00ad0d55`, `.rodata` `0x1c81fd4..0x1c829db`)
| Clave JSON (`minecraft:behavior.*`) | Clase C++ | Constructor | Selector | Control Flags | Descripción |
|---|---|---|---|---|---|
| `avoid_mob_type` | `AvoidMobTypeGoal` | `0x00ac6ca5 (base `AvoidMobGoal`)` | Goal | `0x1` (MOVE) | Huye de entidades que cumplan `entity_types` (`max_dist`, `walk_speed_multiplier`, `sprint_speed_multiplier`) |
| `beg` | `BegGoal` | `0x00ac8395` | Goal | `0x2` (LOOK) | Lobo mira e inclina cabeza si jugador sostiene comida (`items`, `look_distance`, `look_time`) |
| `break_door` | `BreakDoorGoal` | `0x00ac8871` | Goal | `0x1` (MOVE) | Zombie rompe puertas de madera en dificultad Hard (`DoorInteractGoal` base) |
| `breed` | `BreedGoal` | `0x00ac8b7d` | Goal | `0x3` (MOVE|LOOK) | Busca pareja en `INLOVE` y genera cría (`speed_multiplier`) |
| `controlled_by_player` | `ControlledByPlayerGoal` | `0x00ac9465` | Goal | `0x7` (MOVE|LOOK|JUMP) | Cerdo dirigido por `carrotOnAStick` (`fractional_rotation`, `fractional_rotation_limit`) |
| `defend_village_target` | `DefendVillageTargetGoal` | `0x00ac9a89` | **Target** | `0x1` (MOVE) | Iron Golem selecciona agresores de aldea/aldeanos |
| `door_interact` | `DoorInteractGoal` | `0x00aca10d` | Goal | `0x1` | Interacción base con puertas (no usada directo en JSON vanilla) |
| `dragonchargeplayer` | `DragonChargePlayerGoal` | `0x00aca3bd` | Goal | `0x1` (MOVE) | EnderDragon embiste al jugador (`CHARGE_RECOVERY_TIME=10t`) |
| `dragondeath` | `DragonDeathGoal` | `0x00aca5b1` | Goal | `0x0` | Fase de muerte del EnderDragon (vuela hacia portal central) |
| `dragonflaming` | `DragonFlamingGoal` | `0x00aca89d` | Goal | `0x0` | EnderDragon posado exhala aliento (`WARMUP=10t`, `ROAR=40t`, `FLAME=200t`, max 4) |
| `dragonholdingpattern` | `DragonHoldingPatternGoal` | `0x00acb49d` | Goal | `0x1` (MOVE) | EnderDragon orbita los pilares de obsidiana |
| `dragonlanding` | `DragonLandingGoal` | `0x00acbab1` | Goal | `0x1` (MOVE) | EnderDragon desciende al portal de salida |
| `dragonscanning` | `DragonScanningGoal` | `0x00acbf79` | Goal | `0x1` (MOVE) | EnderDragon posado escanea jugadores (`IDLE=100t`, `ATTACK=20m`, `CHARGE=150m`) |
| `dragonstrafeplayer` | `DragonStrafePlayerGoal` | `0x00acc56d` | Goal | `0x1` (MOVE) | EnderDragon rodea al jugador y dispara `DragonFireball` (`FIREBALL_CHARGE_AMOUNT=5`) |
| `dragontakeoff` | `DragonTakeoffGoal` | `0x00accca9` | Goal | `0x1` (MOVE) | EnderDragon despega del portal tras 4 ataques o >=25% HP de daño |
| `eat_block` | `EatBlockGoal` | `0x00accfb5` | Goal | `0x7` (MOVE|LOOK|JUMP) | Oveja come pasto/hierba (40t) y dispara `on_eat` |
| `enderman_leave_block` | `EndermanLeaveBlockGoal` | `0x00b8d82d` | Goal | `0x0` | Enderman coloca el bloque que carga en una posición válida |
| `enderman_take_block` | `EndermanTakeBlockGoal` | `0x00b8dac5` | Goal | `0x0` | Enderman toma un bloque de `EnderMan::mMayTake` (14 bloques) |
| `execute_command` | `AgentCommandExecutionGoal` | `0x00ac6bd9` | Goal | `0x2` (LOOK) | Ejecuta cola de comandos del `Agent` |
| `find_mount` | `FindMountGoal` | `0x00acdf2d` | Goal | `0x3` (MOVE|LOOK) | Zombie/Pigman bebé busca montura (`within_radius`, `avoid_water`, `start_delay`, `target_needed`, `mount_distance`) |
| `flee_sun` | `FleeSunGoal` | `0x00ace521` | Goal | `0x1` (MOVE) | Skeleton/Stray busca sombra durante el día (`speed_multiplier`) |
| `float` | `FloatGoal` | `0x00ace7e5` | Goal | `0x4` (JUMP) | Llama `PathNavigation::setCanFloat(true)` (`0x00ace80c`) y salta en agua/lava |
| `follow_owner` | `FollowOwnerGoal` | `0x00ace8f1` | Goal | `0x3` (MOVE|LOOK) | Mascota domada sigue al dueño (`speed_multiplier`, `start_distance`, `stop_distance`); teletransporta si >12m; desactiva `AvoidWater` temporalmente (`0x00acea90`) |
| `follow_parent` | `FollowParentGoal` | `0x00aceed9` | Goal | `0x0` | Cría sigue al adulto más cercano de su especie (`speed_multiplier`) |
| `guardian_attack` | `GuardianAttackGoal` | `0x00adc175` | Goal | `0x3` (MOVE|LOOK) | Guardian/ElderGuardian carga y dispara rayo láser (`80t`/`60t`) |
| `harvest_farm_block` | `HarvestFarmBlockGoal` | `0x00adc40d` | Goal | `0x5` (MOVE|JUMP) | Aldeano granjero cosecha y replanta cultivos (`MoveToBlockGoal`) |
| `hurt_by_target` | `HurtByTargetGoal` | `0x00ae605d` | **Target** | `0x1` (MOVE) | Fija como objetivo al atacante; opcionalmente alerta aliados (`alert_same_type`, `entity_types`) |
| `leap_at_target` | `LeapAtTargetGoal` | `0x00adca4d` | Goal | `0x5` (MOVE|JUMP) | Salta hacia el target en rango corto (`yd`, `must_be_on_ground`) |
| `look_at_entity` | `LookAtEntityGoal` | `0x00adcd99` | Goal | `0x2` (LOOK) | Gira cabeza hacia entidad filtrada (`filters`, `look_distance`, `probability`, `angle_of_view_*`) |
| `look_at_player` | `LookAtEntityGoal (player)` | `0x00adcd99` | Goal | `0x2` (LOOK) | Alias especializado de `LookAtEntityGoal` filtrado a jugadores (`look_distance`, `probability`) |
| `look_at_target` | `LookAtEntityGoal (target)` | `0x00adcd99` | Goal | `0x2` (LOOK) | Mira al objetivo de ataque actual |
| `make_love` | `MakeLoveGoal` | `0x00addff1` | Goal | `0x3` (MOVE|LOOK) | Aldeano inicia reproducción si aldea tiene puertas suficientes y comida |
| `melee_attack` | `MeleeAttackGoal` | `0x00aded89` | Goal | `0x3` (MOVE|LOOK) | Persigue y golpea cuerpo a cuerpo (cooldown `20t`, `speed_multiplier`, `track_target`, `reach_multiplier`) |
| `mount_pathing` | `MountPathingGoal` | `0x00adfb91` | Goal | `0x3` (MOVE|LOOK) | Controla movimiento de montura hacia target del jinete (`speed_multiplier`, `target_dist`, `track_target`) |
| `move_indoors` | `MoveIndoorsGoal` | `0x00ae0109` | Goal | `0x1` (MOVE) | Aldeano busca puerta de casa durante noche o lluvia (`speed_multiplier`) |
| `move_through_village` | `MoveThroughVillageGoal` | `0x00ae064d` | Goal | `0x1` (MOVE) | Patrulla entre puertas de aldea (`speed_multiplier`, `only_at_night`, `pois_within_distance`) |
| `move_towards_restriction` | `MoveTowardsRestrictionGoal` | `0x00ae12cd` | Goal | `0x1` (MOVE) | Vuelve hacia el centro de restricción (aldea/monumento) (`speed_multiplier`) |
| `move_towards_target` | `MoveTowardsTargetGoal` | `0x00ae140d` | Goal | `0x1` (MOVE) | Iron Golem avanza hacia target dentro de `within_radius` (`speed_multiplier`) |
| `nearest_attackable_target` | `NearestAttackableTargetGoal` | `0x00ae61c5` | **Target** | `0x1` (MOVE) | Escanea entidades en `FOLLOW_RANGE`/`max_dist` según `entity_types`, `must_see`, `reselect_targets`, `attack_interval` |
| `ocelot_sit_on_block` | `OcelotSitOnBlockGoal` | `0x00ae19d1` | Goal | `0x5` (MOVE|JUMP) | Gato domado salta sobre cofres, camas o hornos encendidos (`speed_multiplier`) |
| `ocelotattack` | `OcelotAttackGoal` | `0x00ae1751` | Goal | `0x3` (MOVE|LOOK) | Ocelote acecha y salta sobre presas (`speed_multiplier`, daño 3) |
| `offer_flower` | `OfferFlowerGoal` | `0x00ae1b99` | Goal | `0x3` (MOVE|LOOK) | Iron Golem ofrece flor a bebés aldeanos (400t) |
| `open_door` | `OpenDoorGoal` | `0x00ae1f81` | Goal | `0x1` (MOVE) | Abre puerta al atravesarla (`close_door_after`) |
| `owner_hurt_by_target` | `OwnerHurtByTargetGoal` | `0x00ae2065` | **Target** | `0x1` (MOVE) | Mascota ataca a quien hirió a su dueño |
| `owner_hurt_target` | `OwnerHurtTargetGoal` | `0x00ae236d` | **Target** | `0x1` (MOVE) | Mascota ataca al blanco golpeado por su dueño |
| `panic` | `PanicGoal` | `0x00ae2691` | Goal | `0x1` (MOVE) | Corre aleatoriamente al recibir daño (`speed_multiplier`, `force`) |
| `peek` | `ShulkerPeekGoal` | `0x00ae40a5` | Goal | `0x0` | Shulker abre/cierra caparazón periódicamente |
| `pickup_items` | `PickupItemsGoal (JSON key)` | `N/A (no en `_initMap` 1.0.2.1?)` | Goal | - | Aparece en `villager.json`; sin clase `PickupItemsGoal` en `.dynsym` (Villager usa `aiStep`/inventario interno) |
| `play` | `PlayGoal` | `0x00ae2885` | Goal | `0x1` (MOVE) | Aldeano bebé corre jugando con otros bebés (`speed_multiplier`) |
| `player_ride_tamed` | `PlayerRideTamedGoal` | `0x00ae27ed` | Goal | `0x3` (MOVE|LOOK) | Permite control por jugador en monturas domadas (Horse/Donkey/Mule) |
| `rabbit_panic` | `PanicGoal (rabbit alias)` | `0x00ae2691` | Goal | `0x1` (MOVE) | Alias en `_initMap` (`0x1c8239f`) |
| `raid_garden` | `RaidGardenGoal` | `0x00ae2d15` | Goal | `0x5` (MOVE|JUMP) | Conejo busca y come zanahorias maduras (`blocks`, `speed_multiplier`, `search_range`, `max_to_eat`, `eat_delay`, `full_delay`) |
| `random_look_around` | `RandomLookAroundGoal` | `0x00ae3339` | Goal | `0x3` (MOVE|LOOK) | Mira en dirección horizontal aleatoria brevemente |
| `random_stroll` | `RandomStrollGoal` | `0x00ae3505` | Goal | `0x3` (MOVE|LOOK) | Deambula a posición aleatoria (`speed_multiplier`, `xz_dist`, `y_dist`, `interval`) |
| `ranged_attack` | `RangedAttackGoal` | `0x00ae361d` | Goal | `0x3` (MOVE|LOOK) | Dispara proyectiles (`attack_interval_min/max`, `attack_radius`, `burst_shots`, `burst_interval`, `charge_charged_trigger`, `charge_shoot_trigger`) |
| `receive_love` | `ReceiveLoveGoal` | `0x00adeb85` | Goal | `0x7` (MOVE|LOOK|JUMP) | Aldeano pareja responde a `MakeLoveGoal` |
| `restrict_open_door` | `RestrictOpenDoorGoal` | `0x00ae3b7d` | Goal | `0x0` | Desactiva `setCanOpenDoors` de noche/interior (`0x00ae3e66`) |
| `restrict_sun` | `RestrictSunGoal` | `0x00ae3edd` | Goal | `0x0` | Activa `PathNavigation::setAvoidSun(true)` durante el día |
| `run_around_like_crazy` | `RunAroundLikeCrazyGoal` | `0x00ae3f8d` | Goal | `0x1` (MOVE) | Caballo/Burro/Mula sin domar corcovea con jinete (`speed_multiplier`) |
| `share_items` | `ShareItemsGoal (JSON key)` | `N/A (no en `_initMap` 1.0.2.1?)` | Goal | - | Aparece en `villager.json`; sin clase `ShareItemsGoal` en `.dynsym` |
| `silverfish_merge_with_stone` | `SilverfishMergeWithStoneGoal` | `0x00b942f9` | Goal | `0x3` (hereda `RandomStrollGoal`) | Silverfish entra en piedra/adoquín/ladrillo de piedra adyacente (10% prob.) |
| `silverfish_wake_up_friends` | `SilverfishWakeUpFriendsGoal` | `0x00b9417d` | Goal | `0x0` | Silverfish herido rompe bloques `monster_egg` en ±10×±5×±10 |
| `skeleton_horse_trap` | `SkeletonHorseTrapGoal` | `0x00ae4291` | Goal | `0x0` | Activa trampa de 4 jinetes esqueleto si jugador < `within_radius` (`10`) |
| `slime_attack` | `SlimeAttackGoal` | `0x00b964ed` | Goal | `0x2` (LOOK) | Slime/MagmaCube gira hacia su target y reduce `jumpDelay` |
| `slime_float` | `SlimeFloatGoal` | `0x00b965fd` | Goal | `0x5` (MOVE|JUMP) | Slime flota y salta en agua/lava (`setCanFloat(true)` `0x00b96624`) |
| `slime_keep_on_jumping` | `SlimeKeepOnJumpingGoal` | `0x00b96375` | Goal | `0x5` (MOVE|JUMP) | Slime salta continuamente (`jumpDelay`) |
| `slime_random_direction` | `SlimeRandomDirectionGoal` | `0x00b963e5` | Goal | `0x2` (LOOK) | Slime cambia dirección aleatoria periódicamente |
| `squid_dive` | `SquidDiveGoal` | `inline en `_initMap`` | Goal | `0x0` | Calamar bucea hacia abajo |
| `squid_flee` | `SquidFleeGoal` | `inline en `_initMap`` | Goal | `0x0` | Calamar huye tras recibir daño |
| `squid_idle` | `SquidIdleGoal` | `inline en `_initMap`` | Goal | `0x0` | Calamar nada en dirección aleatoria en reposo |
| `squid_move_away_from_ground` | `SquidMoveAwayFromGroundGoal` | `inline en `_initMap`` | Goal | `0x0` | Calamar se aleja del fondo sólido |
| `squid_out_of_water` | `SquidOutOfWaterGoal` | `inline en `_initMap`` | Goal | `0x0` | Calamar fuera del agua pierde impulso |
| `stay_while_sitting` | `SitGoal` | `0x00ae420d` | Goal | `0x5` (MOVE|JUMP) | Mascota sentada (`SITTING` flag 20) detiene movimiento |
| `stomp_attack` | `StompAttackGoal` | `0x00ae533d` | Goal | `0x3` (MOVE|LOOK) | PolarBear se yergue (`STANDING` flag 34) y golpea (cooldown `20t`) |
| `swell` | `SwellGoal` | `0x00ae590d` | Goal | `0x1` (MOVE) | Creeper infla fuse si dist < `start_distance` (`2.0`), cancela si > `stop_distance` (`6.0`) |
| `take_flower` | `TakeFlowerGoal` | `0x00ae5bd9` | Goal | `0x3` (MOVE|LOOK) | Aldeano bebé toma flor ofrecida por Iron Golem |
| `tempt` | `TemptGoal` | `0x00ae7549` | Goal | `0x3` (MOVE|LOOK) | Sigue a jugador con ítems en `items` (`speed_multiplier`, `within_radius`, `can_get_scared`) |
| `wither_random_attack_pos_goal` | `WitherRandomAttackPosGoal` | `0x00ae8349` | Goal | `0x3` (MOVE|LOOK) | Wither elige nueva posición aleatoria de ataque aéreo |
| `wither_target_highest_damage` | `WitherTargetHighestDamage` | `0x00ae7219` | **Target** | `0x1` (MOVE) | Wither prioriza objetivo que le infligió más daño (configurado como `minecraft:wither_target_highest_damage`) |

### 2.5 Estados Sincronizados (`EntityFlags` y `EntityDataIDs` relevantes para IA)
Verificados 1:1 entre `handheld/src/common/world/entity/Entity.h` y `libminecraftpe.so`:
- **`EntityFlags` (bitmask en `EntityDataIDs::FLAGS = 0`)**: `0=ONFIRE`, `6=TEMPTED`, `7=INLOVE`, `8=SADDLED`, `9=POWERED` (Creeper charged / Wither armor), `10=IGNITED`, `11=BABY`, `12=CONVERTING` (ZombieVillager), `16=NOAI`, `18=WALLCLIMBING` (Spider), `19=RESTING` (Bat), `20=SITTING` (Wolf/Ocelot), `21=ANGRY`, `22=INTERESTED` (Wolf beg), `23=CHARGED` (Blaze/Ghast), `24=TAMED`, `25=LEASHED`, `26=SHEARED`, `28=ELDER` (ElderGuardian), `29=MOVING` (Guardian spikes retracted), `30=BREATHING`, `31=CHESTED`, `32=STACKABLE`, `34=STANDING` (PolarBear stomp / Horse rear), `35=SHAKING` (ZombieVillager curing), `36=IDLING`.
- **`EntityDataIDs` clave**: `2=VARIANT` (Slime size / Villager profession / Horse color / Rabbit type / Skeleton type), `3=COLOR_INDEX` (Sheep wool / Wolf collar), `5=OWNER`, `6=TARGET` (Guardian beam target / mob target), `19=SWELL`, `20=OLD_SWELL`, `21=SWELL_DIR` (Creeper), `23=CARRY_BLOCK`, `24=CARRY_DATA` (Enderman), `39=SCALE`, `45=MARK_VARIANT` (Horse markings), `49=INV` (Wither invulnerable ticks), `50=TARGET_A`, `51=TARGET_B`, `52=TARGET_C` (Wither 3 heads), `53=AERIAL_ATTACK` (Wither), `64=PEEK_ID`, `65=ATTACH_FACE`, `66=ATTACH_POS` (Shulker).

---

## 3. Sistema de Spawning (`Spawner`, `Dimension`, Biomas y `checkSpawnRules`)
### 3.1 Algoritmo de `Spawner::tick(Player&)` (`0x00da0b95`) y PopCaps (`0x00d9f8e5`)
1. Comprueba `Level::getSpawnEntities()` (`0x00da0ba6`).
2. Ejecuta `Spawner::_updateBaseTypeCount(Player&)` (`0x00da0a6d`) sobre los chunks en `Spawner::SPAWN_RING_OFFSETS` (`0x01ecc1e8`), contando entidades por categoría `MobSpawnInfo::categoryID(EntityType)` (`0x00d87cc1`) y separando superficie vs cueva.
3. **Anillo interior**: `Spawner::_getRingPosition(player, 24.0f, 54.0f, ...)` (`0x00d9f999`, constantes `0x41c00000 = 24.0f`, `0x42580000 = 54.0f`).
   - Rechaza **bottom slabs** (`SlabBlock::isBottomSlab`).
   - Intenta spawn en **superficie** (`Spawner::_spawnMobCluster(player, pos, isSurface=true)` `0x00d9faad`).
   - Desciende en bucle con `BlockSource::findNextSpawnBlockUnder(pos)` intentando spawns de **cueva** (`isSurface=false`).
4. **Anillo exterior**: rango `54.0f` hasta `player.getChunkRadius() * 16.0f` (`0x00da0c46..66`).
5. **`Spawner::popCapAllows`** (`0x00d9f8e5`): `effectiveCap = (int)(Dimension::getPopCap(catID, isSurface) * (1.0f / 150.0f) * ringChunkCount)` (`0x00d9f92e`: `0.0066666668f`). Si `count < effectiveCap`, permite con probabilidad `(effectiveCap - count) / effectiveCap` (`(rand() % effectiveCap) > count`).
6. **`Spawner::isSpawnPositionOk`** (`0x00da09a9`): si es `WaterAnimal (0x2300)` o `Guardian (0x0b31)`, requiere `getMaterial(pos).isLiquid()` y `!isSolidBlockingBlock(pos.above())`; para mobs terrestres, bloque sólido debajo y bloques de spawn no sólidos ni líquidos.

### 3.2 PopCaps por Dimensión (`Dimension::Dimension` `0x00cf4678..0x00cf4718`)
| Categoría (`MobSpawnInfo::categoryID` `0x00d87cc1`) | `EntityType` Mask | Superficie (`+0x4c`) | Cueva (`+0x60`) | Override por Dimensión |
|---|---|---|---|---|
| `0` = Animal | `0x1300` | **`10.0f`** (`0x41200000`) | `0.0f` | — |
| `1` = Monster | `0x0b00` | **`20.0f`** (`0x41a00000`) | **`30.0f`** (`0x41f00000`) | **`TheEndDimension` (`0x00cfa5b2`)**: añade `+60.0f` a superficie → **`80.0f`** |
| `2` = WaterAnimal | `0x2300` | **`3.0f`** (`0x40400000`) | `0.0f` | — |
| `3` = Villager | `0x030f` | `0.0f` | `0.0f` | Solo generación de aldea / crianza |
| `4` = Ambient (Bat) | `0x8100` | `0.0f` | **`9.0f`** (`0x41100000`) | Solo cuevas |

### 3.3 Todos los `::checkSpawnRules(bool)` Disensamblados (14/14)
| Clase y Dirección | Regla Exacta 1:1 |
|---|---|
| `Mob::checkSpawnRules` (`0x00b859fb`) | `!region.containsAnySolidBlocking(mBB) && !region.containsAnyLiquid(mBB)` |
| `PathfinderMob::checkSpawnRules` (`0x00b9cff1`) | `Mob::checkSpawnRules()` y `getWalkTargetValue(feetPos) >= 0.0f` |
| `Monster::isDarkEnoughToSpawn` (`0x00b91f45`) | `region.getRawBrightness(pos, true) < 8` (luz `0..7`; durante tormenta eléctrica usa skyDarken reducido) |
| `Monster::checkSpawnRules` (`0x00b91fd7`) | `region.getBrightness(SkyLight, pos) <= (rand() & 31)` && `isDarkEnoughToSpawn()` && `PathfinderMob::checkSpawnRules()` |
| `Blaze::isDarkEnoughToSpawn` (`0x00b88fef`) / `Guardian` (`0x00b909db`) / `Silverfish` (`0x00b93e1d`) | Retornan siempre **`true`** (ignoran restricción de oscuridad) |
| `Bat::checkSpawnRules` (`0x00af2941`) | Si `!fromSpawner`: `floor(bb.minY) < dimension.seaLevel` && `rawBrightness <= (rand() & 3)` && `Mob::checkSpawnRules()` |
| `Squid::checkSpawnRules` (`0x00afb097`) | `pos.y <= seaLevel && pos.y > seaLevel - 20` && `region.isUnobstructedByEntities(mBB)` |
| `Horse::checkSpawnRules` (`0x00af3df5`) | Si `!fromSpawner`: `checkSpawningBiome()` (`0x00af3913`) && `PathfinderMob::checkSpawnRules()` |
| `EnderMan::checkSpawnRules` (`0x00b8d6ab`) | Si `dimension.getId() == 2` (The End) retorna **`true`**; si no, `Monster::checkSpawnRules()` |
| `Endermite::checkSpawnRules` (`0x00b8e037`) | `Monster::checkSpawnRules()` && ningún jugador en radio **`5.0f`** (`0x40a00000`) |
| `Silverfish::checkSpawnRules` (`0x00b9413d`) | Ningún jugador en radio **`5.0f`** (`0x40a00000`) && `Monster::checkSpawnRules()` |
| `Ghast::checkSpawnRules` (`0x00b8f3a1`) | `(rand() % 20 == 0)` && `Mob::checkSpawnRules()` (y dificultad > Peaceful) |
| `Guardian::checkSpawnRules` (`0x00b90a27`) | `(rand() % 5 == 0)` **OR** `region.canSeeSkyFromBelowWater(pos)` |
| `LavaSlime::checkSpawnRules` (`0x00b9188f`) | `difficulty != 0` && `isUnobstructedByEntities(mBB)` && `!containsAnyLiquid(mBB)` |
| `PigZombie::checkSpawnRules` (`0x00b92175`) | `difficulty >= 1` && `isUnobstructedByEntities(mBB)` && `fetchAABBs(mBB, true).empty()` |
| `Slime::checkSpawnRules` (`0x00b95f51`) | En mundo Flat (`generator == 2`): `rand() % 4 == 1`. Requiere `difficulty != 0`. Si `fromSpawner`: `randFloat < moonBrightness && randFloat < 0.5f`. Si natural: (1) en `SwampBiome` con `50.0f < y < 70.0f`, `randFloat < 0.5f`, `randFloat < moonBrightness`, luz <= `rand%8`; O (2) **Slime Chunk** (`y < 40.0f` `0x42200000`, PRNG determinista por chunk `(cx, cz)` con `rand() % 10 == 0`). Luego `PathfinderMob::checkSpawnRules()` |

### 3.4 `MobSpawnUtils`, `BaseMobSpawner` (Jaulas) y Spawns de Bioma / Estructura
- **`MobSpawnUtils::spawnZombie(Random&)`** (`0x00c6100d`): `rand() % 5 == 0` (**20%**) genera `ZombieVillager` (`0x30b2c`), si no `Zombie` (`0x30b20`).
- **`MobSpawnUtils::spawnHorseHerd`** (`0x00c60c8d`): asigna mismo color `variant = rand() % 7` a toda la manada y `mark_variant = rand() % 5` individual.
- **`MobSpawnUtils::spawnPolarBearHerd`** (`0x00c60d11`): genera grupo de osos polares con cría asociada.
- **`BaseMobSpawner`** (`0x00c50b81`, `_delay` `0x00c50d55`, `tick` `0x00c50e21`): `mDelay=20`, `mMinSpawnDelay=200`, `mMaxSpawnDelay=200` (o NBT `MaxSpawnDelay`, default 800 al cargar), `mSpawnCount=4`, `mMaxNearbyEntities=6`, `mRequiredPlayerRange=16`, `mSpawnRange=4`.
- **Estructuras (verificados en `.so`)**:
  - **`NetherBridgeFeature`** (`0x00d282b1`): `Blaze` (peso `10`, `2–3`), `PigZombie` (peso `5`, `4–4`), `LavaSlime` (peso `3`, `4–4`), `Skeleton/WitherSkeleton` (peso `10`, `4–4`).
  - **`OceanMonumentFeature`** (`0x00d33815`): `Guardian` (peso `1`, `2–4`) en `deepOcean`, `frozenOcean`, `frozenRiver`, `ocean`, `river`.
  - **`RandomScatteredLargeFeature::getEnemiesAt`** (`0x00d4b98d`): Witch Hut → `Witch` (peso `1`, `1–1`).
- **Biomas (ya portados en `handheld/src/common/world/level/biome/*.cpp`)**:
  - **Base (`Biome.cpp`)**: Pasivos: `Sheep(12, 2–3)`, `Pig(10, 1–3)`, `Chicken(10, 2–4)`, `Cow(8, 2–3)`. Hostiles: `Spider(100, 1–1)`, `Zombie(80, 2–4, spawnZombie)`, `Skeleton(100, 1–2)`, `Creeper(100, 1–2)`, `Slime(100, 1–1)`, `EnderMan(10, 1–2)`, `Witch(5, 1–1)`, `Bat(10, 2–2)`.
  - **Overrides por bioma**: `Plains` (+`Horse 5, 2–6`), `Savanna` (+`Horse 1, 2–6`), `Taiga` (+`Wolf 8, 4–4`, `Rabbit 4, 2–3`), `Jungle` (+`Ocelot 2, 1–1`, `Chicken 10, 4–4`), `Desert` (clear friendlies; +`Rabbit(in_desert) 4, 2–3`, +`Husk 240, 2–4`), `Ice` (clear friendlies; +`Stray(change_to_skeleton) 120, 1–2`, `PolarBear 1, 1–2`, `Rabbit(in_snow) 4, 1–2`), `Swamp` (+`Slime 1, 1–1`), `Forest` (+`Sheep 5, 4–4`; FlowerForest `Rabbit 20, 2–4`), `MushroomIsland` (solo `MushroomCow 8, 4–8`), `Ocean` (`Squid 10, 1–2`), `Hell` (`Ghast 50, 4–4`, `PigZombie 100, 4–4`, `LavaSlime 10, 1–4`, `EnderMan 6, 1–1`), `TheEnd` (`EnderMan 10, 4–4`), `Beach`/`StoneBeach`/`Mesa`/`River` (sin friendlies).

---

## 4. Recompensas de XP (`getExperienceReward`) y Loot Tables
### 4.1 Todas las Implementaciones de `::getExperienceReward() const` (18/18)
Todas comprueban `lastHurtByPlayerTime ([mob + 0xccc]) > 0` salvo las marcadas como fijas:
| Clase | Dirección | Fórmula Exacta 1:1 |
|---|---|---|
| `Mob` | `0x00b86f67` | `0` (aplica a `Villager`, `IronGolem`, `SnowGolem`, `Npc`, `Agent`) |
| `Bat` | `0x00af216f` | `0` |
| `Animal` / `Chicken` / `Squid` | `0x00af20b9` / `0x00af2ef5` / `0x00afb0ed` | Si `isBaby()`: `0`; si adulto: **`1 + (rand() & 1)`** (`1–2` XP) |
| `Endermite` | `0x00b8e60d` | **`3`** |
| `Monster` / `Ghast` | `0x00b91e21` / `0x00b8ec9d` | **`5 + equipCount * (1 + (rand() & 1))`** (`equipCount` vía vtable `+0x370`) |
| `HumanoidMonster` / `Zombie` | `0x00b91555` / `0x00b986c1` | Base **`12` si `isBaby()`, `5` si adulto**, `+ sum_{i=0..equipCount-1}(1 + (rand()&1))` |
| `PigZombie` | `0x00b920fd` | Si `isBaby()`: **`12`**; si adulto: delega a `Zombie`/`Monster` (`5 + equipo`) |
| `Slime` / `LavaSlime` | `0x00b961bf` | **`getSlimeSize()`** (`SynchedEntityData::getInt(2)`: `4`, `2` o `1`) |
| `Shulker` | `0x00b93939` | **`5`** (fijo, sin comprobar `lastHurtByPlayerTime`) |
| `Blaze` / `Guardian` / `ElderGuardian` | `0x00b88fe1` / `0x00b909cd` | **`10`** |
| `WitherBoss` | `0x00b03991` | **`50`** (fijo) |
| `EnderDragon` | `0x00b8b741` / `0x00b8c459` | `getExperienceReward()` = `0`; `tickDeath()` (`0x00b8c459`) suelta **`12,000` XP** (1ª vez) o **`500` XP** (siguientes) |
| `Player` | `0x00ba9a8d` | `min(100, level * 7)` |

### 4.2 Tablas de Equipamiento (`loot_tables/entities/*gear* / *equipment* / armor_set_*`)
- **`zombie_equipment.json`**: Pool1(rolls=1, random_regional_difficulty_chance): `minecraft:iron_sword`(w=1)[+loot(0..1),enchant_random_gear] / `minecraft:iron_shovel`(w=3)[+loot(0..1),enchant_random_gear] ; Pool2(rolls=1, random_difficulty_chance; random_regional_difficulty_chance): `loot_tables/entities/armor_set_leather.json` / `loot_tables/entities/armor_set_gold.json` / `loot_tables/entities/armor_set_chain.json` / `loot_tables/entities/armor_set_iron.json` / `loot_tables/entities/armor_set_diamond.json`
- **`skeleton_gear.json`**: Pool1(rolls=1): `minecraft:bow`(w=1) ; Pool2(rolls=1, random_difficulty_chance; random_regional_difficulty_chance): `loot_tables/entities/armor_set_leather.json` / `loot_tables/entities/armor_set_gold.json` / `loot_tables/entities/armor_set_chain.json` / `loot_tables/entities/armor_set_iron.json` / `loot_tables/entities/armor_set_diamond.json`
- **`wither_skeleton_gear.json`**: Pool1(rolls=1): `minecraft:stone_sword`(w=1)
- **`zombie_pigman_gear.json`**: Pool1(rolls=1): `minecraft:golden_sword`(w=1)
- **`armor_set_leather.json`**: Pool1(rolls=1): `minecraft:leather_helmet`(w=1)[enchant_random_gear]
- **`armor_set_gold.json`**: Pool1(rolls=1): `minecraft:golden_helmet`(w=1)[enchant_random_gear]
- **`armor_set_chain.json`**: Pool1(rolls=1): `minecraft:chainmail_helmet`(w=1)[enchant_random_gear]
- **`armor_set_iron.json`**: Pool1(rolls=1): `minecraft:iron_helmet`(w=1)[enchant_random_gear]
- **`armor_set_diamond.json`**: Pool1(rolls=1): `minecraft:diamond_helmet`(w=1)[enchant_random_gear]
- **`sheep_shear.json`**: Pool1(rolls=1): `minecraft:wool`(w=1)[minecraft:set_data_from_color_index,cnt=1..3]
- **`pig_saddled.json`**: Pool1(rolls=1): `minecraft:porkchop`(w=1)[cnt=1..3,smelt_if_on_fire,+loot(0..1)] ; Pool2(rolls=1): `minecraft:saddle`(w=1)[cnt=1..1]

---

## 5. Catálogo Completo 1:1 de Comportamientos e IA por Mob (44 Mobs)
> Cada sección combina los datos exactos de `assets/behavior_packs/vanilla/entities/<mob>.json` (atributos, goals en orden de prioridad, parámetros, grupos de componentes, crianza/doma/interacciones, loot tables) con la lógica C++ verificada en `reference/1.0.2.1/libminecraftpe.so`.

### 5.1 Pig (`pig.json`)
- **Identidad**: `EntityType::12 | Animal (`0x130c`)` | Clase C++: `Pig` (`0x00af61b1`) | Categoría: Pasivo | Estado repo: Incompleto (`MobType::Pig`)
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (`0x00af61de`)
- **XP**: `Animal::getExperienceReward()` (`0x00af20b9`): adulto `1–2` XP (`(rand&1)+1`), bebé `0`
- **Atributos base**: `health`=10 (max 10), `movement`=0.25 (max 0.5), `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["pig"]}
- **Drops (`minecraft:loot`)**: **minecraft:pig_adult** (`pig.json`): Pool1(rolls=1): `minecraft:porkchop`(w=1)[cnt=1..3,smelt_if_on_fire,+loot(0..1)] | **minecraft:pig_saddled** (`pig_saddled.json`): Pool1(rolls=1): `minecraft:porkchop`(w=1)[cnt=1..3,smelt_if_on_fire,+loot(0..1)] ; Pool2(rolls=1): `minecraft:saddle`(w=1)[cnt=1..1]
- **Componentes / Interacción (base)**: `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}; `damage_sensor`={"on_damage": {"filters": {"other_with_families": "lightning"}, "event": "become_zombie"}, "deals_damage": false}
- **AI Goals (base)**:
  - `[Goal P=1]` **`mount_pathing`**: `speed_multiplier`=1.25, `target_dist`=0.0, `track_target`=True
  - `[Goal P=2]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=3]` **`panic`**: `speed_multiplier`=1.25
  - `[Goal P=5]` **`tempt`**: `speed_multiplier`=1.2, `items`=["potato", "carrot", "beetroot", "carrotOnAStick"]
  - `[Goal P=7]` **`random_stroll`**: `speed_multiplier`=1.0
  - `[Goal P=8]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=9]` **`random_look_around`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:pig_baby`**: flags=[`is_baby`] | attrs: `scale`=0.5 | comps: `ageable`={"duration": 1200, "feedItems": ["carrot", "beetroot", "potato"], "grow_up": {"event": "minecraft:ageable_grow_up", "target": "self"}}
    - `[Goal P=6]` **`follow_parent`**: `speed_multiplier`=1.1
  - **`minecraft:pig_transform`**: comps: `transformation`={"into": "minecraft:pig_zombie", "delay": 0.5}
  - **`minecraft:pig_adult`**: comps: `breedable`={"requireTame": false, "breedsWith": {"mateType": "minecraft:pig", "babyType": "minecraft:pig", "breed_event": {"event": "minecraft:entity_born", "target": "baby"}}, "breedItems": ["carrot", "beetroot", "potato"]}
    - `[Goal P=4]` **`breed`**: `speed_multiplier`=1.0
  - **`minecraft:pig_unsaddled`**: comps: `interact`=[{"on_interact": {"filters": {"other_with_item": "saddle"}, "event": "minecraft:on_saddled"}, "use_item": true, "play_sounds": "saddle", "interact_text": "action.interact.saddle"}]; `rideable`={"seat_count": 1, "family_types": ["zombie"], "seats": {"position": [0.0, 0.63, 0.0]}}
  - **`minecraft:pig_saddled`**: flags=[`is_saddled`] | comps: `rideable`={"seat_count": 1, "interact_text": "action.interact.mount", "seats": {"position": [0.0, 0.63, 0.0]}}; `boostable`={"speed_multiplier": 2.0, "duration": 3.0, "boost_items": [{"item": "carrotOnAStick", "item_damage": 2, "replaceItem": "fishing_rod"}]}; `item_controllable`={"control_items": "carrotOnAStick"}
    - `[Goal P=0]` **`controlled_by_player`**: *(sin parámetros extra)*
  - **`minecraft:pig_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - *Eventos*: `become_zombie`, `minecraft:entity_spawned`, `minecraft:entity_born`, `minecraft:ageable_grow_up`, `minecraft:on_saddled`, `minecraft:on_leash`, `minecraft:on_unleash`
- **Mecánicas C++ verificadas**: Montable con silla (`is_saddled`) + `boostable` con `carrotOnAStick` (`duration=3.0`, `speed_multiplier=1.35`, `max_use=2`). Rayo (`damage_sensor` `lightning`) → `transformation` a `minecraft:zombie_pigman` (event `become_zombie`).

### 5.2 Cow (`cow.json`)
- **Identidad**: `EntityType::11 | Animal (`0x130b`)` | Clase C++: `Cow` (`0x00af2f31`) | Categoría: Pasivo | Estado repo: Incompleto (`MobType::Cow`)
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (`0x00af2f66`)
- **XP**: `Animal::getExperienceReward()` (`0x00af20b9`): adulto `1–2` XP, bebé `0`
- **Atributos base**: `health`=10 (max 10), `movement`=0.25 (max 0.5), `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["cow"]}
- **Drops (`minecraft:loot`)**: **minecraft:cow_adult** (`cow.json`): Pool1(rolls=1): `minecraft:leather`(w=1)[cnt=0..2,+loot(0..1)] ; Pool2(rolls=1): `minecraft:beef`(w=1)[cnt=1..3,smelt_if_on_fire,+loot(0..1)]
- **Componentes / Interacción (base)**: `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}; `rideable`={"seat_count": 1, "family_types": ["zombie"], "seats": {"position": [0.0, 1.105, 0.0]}}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`panic`**: `speed_multiplier`=1.25
  - `[Goal P=2]` **`mount_pathing`**: `speed_multiplier`=1.5, `target_dist`=0.0, `track_target`=True
  - `[Goal P=3]` **`breed`**: `speed_multiplier`=1.0
  - `[Goal P=4]` **`tempt`**: `speed_multiplier`=1.25, `items`=["wheat"]
  - `[Goal P=5]` **`follow_parent`**: `speed_multiplier`=1.1
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=0.8
  - `[Goal P=7]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=9]` **`random_look_around`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:cow_baby`**: flags=[`is_baby`] | attrs: `scale`=0.5 | comps: `ageable`={"duration": 1200, "feedItems": "wheat", "grow_up": {"event": "minecraft:ageable_grow_up", "target": "self"}}
    - `[Goal P=6]` **`follow_parent`**: `speed_multiplier`=1.1
  - **`minecraft:cow_adult`**: comps: `breedable`={"requireTame": false, "breedItems": "wheat", "breedsWith": {"mateType": "minecraft:cow", "babyType": "minecraft:cow", "breed_event": {"event": "minecraft:entity_born", "target": "baby"}}}; `interact`=[{"on_interact": {"filters": {"other_with_item": "bucket:0", "other_with_families": "player"}}, "use_item": "true", "transform_to_item": "bucket:1", "play_sounds": "milk", "interact_text": "action.interact.milk"}]
    - `[Goal P=3]` **`breed`**: `speed_multiplier`=1.0
  - **`minecraft:cow_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:entity_born`, `minecraft:entity_transformed`, `minecraft:ageable_grow_up`, `minecraft:on_leash`, `minecraft:on_unleash`
- **Mecánicas C++ verificadas**: `interact` con `bucket:0` → `bucket:1` (leche), `cooldown=0` en JSON (`MobSystem` tiene 1.0s).

### 5.3 Mooshroom (MushroomCow) (`mushroom_cow.json`)
- **Identidad**: `EntityType::16 | Animal (`0x1310`)` | Clase C++: `MushroomCow` (`0x00af2fb1`) | Categoría: Pasivo | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (`0x00af2fe6`)
- **XP**: `Animal::getExperienceReward()` (`0x00af20b9`): adulto `1–2` XP, bebé `0`
- **Atributos base**: `health`=10 (max 10), `movement`=0.25 (max 0.5), `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["mushroomcow"]}
- **Drops (`minecraft:loot`)**: **minecraft:cow_adult** (`cow.json`): Pool1(rolls=1): `minecraft:leather`(w=1)[cnt=0..2,+loot(0..1)] ; Pool2(rolls=1): `minecraft:beef`(w=1)[cnt=1..3,smelt_if_on_fire,+loot(0..1)]
- **Componentes / Interacción (base)**: `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}; `rideable`={"seat_count": 1, "family_types": ["zombie"], "seats": {"position": [0.0, 1.105, 0.0]}}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`panic`**: `speed_multiplier`=1.25
  - `[Goal P=2]` **`mount_pathing`**: `speed_multiplier`=1.5, `target_dist`=0.0, `track_target`=True
  - `[Goal P=3]` **`breed`**: `speed_multiplier`=1.0
  - `[Goal P=4]` **`tempt`**: `speed_multiplier`=1.25, `items`=["wheat"]
  - `[Goal P=5]` **`follow_parent`**: `speed_multiplier`=1.1
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=0.8
  - `[Goal P=7]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=9]` **`random_look_around`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:mooshroom_become_cow`**: comps: `transformation`={"into": "minecraft:cow"}
  - **`minecraft:cow_baby`**: flags=[`is_baby`] | attrs: `scale`=0.5 | comps: `ageable`={"threshold": 1200, "feedItems": "wheat", "grow_up": {"event": "minecraft:ageable_grow_up", "target": "self"}}
    - `[Goal P=6]` **`follow_parent`**: `speed_multiplier`=1.1
  - **`minecraft:cow_adult`**: comps: `breedable`={"requireTame": false, "breedItems": "wheat", "breedsWith": {"mateType": "minecraft:mushroomcow", "babyType": "minecraft:mushroomcow", "breed_event": {"event": "minecraft:entity_born", "target": "baby"}}}; `interact`=[{"on_interact": {"filters": {"other_with_item": "bowl", "other_with_families": "player", "without_components": "minecraft:transformation"}}, "use_item": "true", "transform_to_item": "mushroom_stew:0", "interact_text": "action.interact.moostew"}, {"on_interact": {"filters": {"other_with_item": "shears", "without_components": "minecraft:transformation"}, "event": "become_cow", "target": "self"}, "use_item": false, "hurt_item": 1, "play_sounds": "shear", "spawn_items": ["red_mushroom", "red_mushroom", "red_mushroom", "red_mushroom", "red_mushroom"], "interact_text": "action.interact.mooshear"}, {"on_interact": {"filters": {"other_with_item": "bucket:0", "other_with_families": "player"}}, "use_item": "true", "transform_to_item": "bucket:1", "play_sounds": "milk", "interact_text": "action.interact.milk"}]
    - `[Goal P=3]` **`breed`**: `speed_multiplier`=1.0
  - **`minecraft:cow_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - *Eventos*: `become_cow`, `minecraft:entity_spawned`, `minecraft:entity_born`, `minecraft:ageable_grow_up`, `minecraft:on_leash`, `minecraft:on_unleash`
- **Mecánicas C++ verificadas**: Hereda de `Cow`. `interact`: `bowl` → `mushroom_stew`; `bucket:0` → `bucket:1`; `shears` → suelta 5 `red_mushroom`, `hurt_item=1`, y `transformation` a `minecraft:cow` (`become_cow`).

### 5.4 Sheep (`sheep.json`)
- **Identidad**: `EntityType::13 | Animal (`0x130d`)` | Clase C++: `Sheep` (`0x00af9199`) | Categoría: Pasivo | Estado repo: Incompleto (`MobType::Sheep`)
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (`0x00af91c0`)
- **XP**: `Animal::getExperienceReward()` (`0x00af20b9`): adulto `1–2` XP, bebé `0`
- **Atributos base**: `health`=8 (max 8), `movement`=0.25 (max 0.5), `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["sheep"]}
- **Drops (`minecraft:loot`)**: **minecraft:sheep_adult** (`sheep.json`): Pool1(rolls=1): `minecraft:wool`(w=1)[minecraft:set_data_from_color_index] ; Pool2(rolls=1): `minecraft:muttonRaw`(w=1)[cnt=1..2,smelt_if_on_fire,+loot(0..1)]
- **Componentes / Interacción (base)**: `interact`=[{"cooldown": 2.5, "use_item": false, "hurt_item": 1, "spawn_items": {"table": "loot_tables/entities/sheep_shear.json"}, "play_sounds": "shear", "interact_text": "action.interact.shear", "on_interact": {"filters": {"other_with_item": "shears", "other_with_families": "player", "with_components": "minecraft:is_dyeable", "without_components": "minecraft:is_baby"}, "event": "minecraft:on_sheared", "target": "self"}}]; `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`panic`**: `speed_multiplier`=1.25
  - `[Goal P=2]` **`mount_pathing`**: `speed_multiplier`=1.5, `target_dist`=0.0, `track_target`=True
  - `[Goal P=4]` **`tempt`**: `speed_multiplier`=1.25, `items`=["wheat"]
  - `[Goal P=5]` **`follow_parent`**: `speed_multiplier`=1.1
  - `[Goal P=6]` **`eat_block`**: `on_eat`={"event": "minecraft:on_eat_block", "target": "self"}
  - `[Goal P=7]` **`random_stroll`**: `speed_multiplier`=0.8
  - `[Goal P=8]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=9]` **`random_look_around`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:rideable_sheared`**: comps: `rideable`={"seat_count": 1, "family_types": ["zombie"], "seats": {"position": [0.0, 0.9, 0.0]}}
  - **`minecraft:rideable_wooly`**: comps: `rideable`={"seat_count": 1, "family_types": ["zombie"], "seats": {"position": [0.0, 0.975, 0.0]}}
  - **`minecraft:sheep_baby`**: flags=[`is_baby`] | attrs: `scale`=0.5 | comps: `ageable`={"duration": 1200, "feedItems": "wheat", "grow_up": {"event": "minecraft:ageable_grow_up", "target": "self"}}
    - `[Goal P=6]` **`follow_parent`**: `speed_multiplier`=1.1
  - **`minecraft:sheep_adult`**: comps: `breedable`={"requireTame": false, "breedsWith": {"mateType": "minecraft:sheep", "babyType": "minecraft:sheep"}, "breedItems": "wheat"}
    - `[Goal P=3]` **`breed`**: `speed_multiplier`=1.0
  - **`minecraft:sheep_dyeable`**: comps: `is_dyeable`={"interact_text": "action.interact.dye"}
  - **`minecraft:sheep_sheared`**: flags=[`is_sheared`]
  - **`minecraft:sheep_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - **`minecraft:sheep_white`**: attrs: `color`=0
  - **`minecraft:sheep_brown`**: attrs: `color`=12
  - **`minecraft:sheep_black`**: attrs: `color`=15
  - **`minecraft:sheep_gray`**: attrs: `color`=8
  - **`minecraft:sheep_light_gray`**: attrs: `color`=7
  - **`minecraft:sheep_pink`**: attrs: `color`=6
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:entity_born`, `minecraft:ageable_grow_up`, `minecraft:on_sheared`, `minecraft:on_eat_block`, `minecraft:on_leash`, `minecraft:on_unleash`
- **Mecánicas C++ verificadas**: `Sheep::EAT_ANIMATION_TICKS = 40` (`0x1cbbb68`). `eat_block` dispara `minecraft:on_eat_block` (regenera lana). `interact` con `shears` usa loot table `sheep_shear.json` (1–3 lana). `is_dyeable` + 16 colores (`color` 0..15). `spawn_adult` probabilidades de color en JSON events.

### 5.5 Chicken (`chicken.json`)
- **Identidad**: `EntityType::10 | Animal (`0x130a`)` | Clase C++: `Chicken` (`0x00af29fd`) | Categoría: Pasivo | Estado repo: Incompleto (`MobType::Chicken`)
- **Navegación**: `PathNavigation(16.0f)` (default, no `setAvoidWater`)
- **XP**: `Chicken::getExperienceReward()` (`0x00af2ef5`): adulto `1–2` XP, bebé `0`
- **Atributos base**: `health`=4 (max 4), `movement`=0.25, `fall_damage`=0.0, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["chicken"]}
- **Drops (`minecraft:loot`)**: **minecraft:chicken_adult** (`chicken.json`): Pool1(rolls=1): `minecraft:feather`(w=1)[cnt=0..2,+loot(0..1)] ; Pool2(rolls=1): `minecraft:chicken`(w=1)[smelt_if_on_fire,+loot(0..1)]
- **Componentes / Interacción (base)**: `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`panic`**: `speed_multiplier`=1.5
  - `[Goal P=2]` **`mount_pathing`**: `speed_multiplier`=1.0, `target_dist`=0.0, `track_target`=True
  - `[Goal P=4]` **`tempt`**: `speed_multiplier`=1.0, `items`=["wheat_seeds", "beetroot_seeds", "melon_seeds", "pumpkin_seeds"]
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=1.0
  - `[Goal P=7]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=8]` **`random_look_around`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:chicken_baby`**: flags=[`is_baby`] | attrs: `scale`=0.5 | comps: `ageable`={"duration": 1200, "feedItems": ["wheat_seeds", "beetroot_seeds", "melon_seeds", "pumpkin_seeds"], "grow_up": {"event": "minecraft:ageable_grow_up", "target": "self"}}
    - `[Goal P=5]` **`follow_parent`**: `speed_multiplier`=1.1
  - **`minecraft:chicken_adult`**: comps: `breedable`={"requireTame": false, "breedsWith": {"mateType": "minecraft:chicken", "babyType": "minecraft:chicken", "breed_event": {"event": "minecraft:entity_born", "target": "baby"}}, "breedItems": ["wheat_seeds", "beetroot_seeds", "melon_seeds", "pumpkin_seeds"]}; `rideable`={"seat_count": 1, "family_types": ["zombie"], "seats": {"position": [0.0, 0.4, 0.0]}}
    - `[Goal P=3]` **`breed`**: `speed_multiplier`=1.0
  - **`minecraft:chicken_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - *Eventos*: `from_egg`, `minecraft:entity_spawned`, `minecraft:entity_born`, `minecraft:ageable_grow_up`, `minecraft:on_leash`, `minecraft:on_unleash`
- **Mecánicas C++ verificadas**: `Chicken::aiStep()` (`0x00af2a71`): caída lenta (`vel.y *= 0.6` / flap) y temporizador de huevo (`eggTime = 6000 + rand()%6000` ticks, 5–10 min, si adulto y no jockey). Puede llevar `Zombie` bebé como Chicken Jockey.

### 5.6 Rabbit (`rabbit.json`)
- **Identidad**: `EntityType::18 | Animal (`0x1312`)` | Clase C++: `Rabbit` (`0x00af6619`) | Categoría: Pasivo | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (`0x00af671c`)
- **XP**: `Animal::getExperienceReward()` (`0x00af20b9`): adulto `1–2` XP, bebé `0`
- **Atributos base**: `health`=3 (max 3), `movement`=0.3 (max 0.3), `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["rabbit"]}
- **Drops (`minecraft:loot`)**: **adult** (`rabbit.json`): Pool1(rolls=1): `minecraft:rabbit_hide`(w=1)[cnt=0..1,+loot(0..1)] ; Pool2(rolls=1): `minecraft:rabbit`(w=1)[cnt=0..1,smelt_if_on_fire] ; Pool3(rolls=1, killed_by_player; chance=0.1+looting*0.03): `minecraft:rabbit_foot`(w=1)
- **Componentes / Interacción (base)**: `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "leash", "target": "self"}, "on_unleash": {"event": "unleash", "target": "self"}}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`panic`**: `speed_multiplier`=2.2
  - `[Goal P=2]` **`breed`**: `speed_multiplier`=0.8
  - `[Goal P=3]` **`tempt`**: `speed_multiplier`=1, `items`=["golden_carrot", "carrot", "yellow_flower"]
  - `[Goal P=4]` **`avoid_mob_type`**: entity_types=[target={"other_with_families": "player"}(max_dist=8,walk_speed_multiplier=2.2,sprint_speed_multiplier=2.2); target={"other_with_families": "wolf"}(max_dist=4,walk_speed_multiplier=2.2,sprint_speed_multiplier=2.2); target={"other_with_families": "monster"}(max_dist=4,walk_speed_multiplier=1.5,sprint_speed_multiplier=1.5)]
  - `[Goal P=5]` **`raid_garden`**: `blocks`=["carrots"], `search_range`=16, `goal_radius`=0.8
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=0.6, `xz_dist`=2, `y_dist`=1
  - `[Goal P=11]` **`look_at_player`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`baby`**: flags=[`is_baby`] | attrs: `scale`=0.4 | comps: `ageable`={"duration": 1200, "feedItems": ["golden_carrot", "carrot", "yellow_flower"], "grow_up": {"event": "grow_up", "target": "self"}}
    - `[Goal P=6]` **`follow_parent`**: `speed_multiplier`=1.1
  - **`adult`**: attrs: `scale`=0.6 | comps: `breedable`={"breedItems": ["golden_carrot", "carrot", "yellow_flower"], "breedsWith": {"mateType": "minecraft:rabbit", "babyType": "minecraft:rabbit"}, "requireTame": false, "mutation_factor": {"variant": 0.2}}
    - `[Goal P=2]` **`breed`**: `speed_multiplier`=1.0
  - **`minecraft:rabbit_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - **`coat_brown`**: attrs: `variant`=0
  - **`coat_white`**: attrs: `variant`=1
  - **`coat_black`**: attrs: `variant`=2
  - **`coat_splotched`**: attrs: `variant`=3
  - **`coat_desert`**: attrs: `variant`=4
  - **`coat_salt`**: attrs: `variant`=5
  - *Eventos*: `in_desert`, `in_snow`, `minecraft:entity_spawned`, `minecraft:entity_born`, `grow_up`, `leash`, `unleash`
- **Mecánicas C++ verificadas**: `Rabbit` (`0x00af6618`): modificadores `SNEAK=0.6f`, `WALK=0.8f`, `FOLLOW=1.0f`, `JUMP=1.5f`, `SPRINT=2.2f` (`0x1cbbb54..64`). 6 variantes de pelaje (`variant` 0..5) según bioma (`in_desert`, `in_snow`, normal). `raid_garden` come zanahorias plantadas.

### 5.7 Squid (`squid.json`)
- **Identidad**: `EntityType::17 | WaterAnimal (`0x2311`)` | Clase C++: `Squid` (`0x00afa759`) | Categoría: Acuático | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)` (movimiento custom en `Squid::aiStep` + 5 `Squid*Goal`)
- **XP**: `Squid::getExperienceReward()` (`0x00afb0ed`): adulto `1–2` XP, bebé `0`
- **Atributos base**: `health`=10 (max 10), `movement`=0.2 (max 0.5), `breathable`={"totalSupply": 15, "suffocateTime": 0, "breathesAir": false, "breathesWater": true}, `type_family`={"family": ["squid"]}
- **Drops (`minecraft:loot`)**: **base** (`squid.json`): Pool1(rolls=1): `minecraft:dye`(w=1)[cnt=1..3,aux=0,+loot(0..1)]
- **Componentes / Interacción (base)**: `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}
- **AI Goals (base)**:
  - `[Goal P=1]` **`squid_move_away_from_ground`**: *(sin parámetros extra)*
  - `[Goal P=2]` **`squid_dive`**: *(sin parámetros extra)*
  - `[Goal P=2]` **`squid_flee`**: *(sin parámetros extra)*
  - `[Goal P=2]` **`squid_idle`**: *(sin parámetros extra)*
  - `[Goal P=2]` **`squid_out_of_water`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:squid_baby`**: flags=[`is_baby`] | attrs: `scale`=0.5
  - **`minecraft:squid_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:on_leash`, `minecraft:on_unleash`
- **Mecánicas C++ verificadas**: `Squid::aiStep()` (`0x00afaa11`): `breathable` solo agua (`breathesWater=true`, `breathesAir=false`, `totalSupply=15`, `suffocateTime=0`), emite tinta y huye al recibir daño (`squid_flee`). 5% bebé.

### 5.8 Bat (`bat.json`)
- **Identidad**: `EntityType::19 | Ambient (`0x8113`)` | Clase C++: `Bat` (`0x00af20f5`) | Categoría: Ambiente | Estado repo: **FALTANTE**
- **Navegación**: Vuelo libre en `Bat::newServerAiStep()` (`0x00af2221`), sin `Goal`s de movimiento
- **XP**: `Bat::getExperienceReward()` (`0x00af216f`): **`0` XP**
- **Atributos base**: `health`=6 (max 6), `movement`=0.1 (max 0.1), `fall_damage`=0.0, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["bat"]}
- **Drops (`minecraft:loot`)**: Ninguno en JSON
- **Mecánicas C++ verificadas**: `Bat::newServerAiStep()` (`0x00af2221`): flag `RESTING (19)` boca abajo en techo sólido; despierta si jugador a `< 4.0` bloques (`getNearestPlayer`) o `rand%200==0`; vuela hacia objetivo aleatorio y vuelve a colgarse si techo sólido arriba (`rand%100==0`). Inmune a daño de caída (`checkFallDamage` `0x00af2709`).

### 5.9 Ocelot / Cat (`ocelot.json`)
- **Identidad**: `EntityType::22 | TamableAnimal (`0x5316`)` | Clase C++: `Ocelot` (`0x00af5d1d`) | Categoría: Domable | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (`0x00af5d3e`)
- **XP**: `Animal::getExperienceReward()` (`0x00af20b9`): adulto `1–2` XP, bebé `0`
- **Atributos base**: `health`=10 (max 10), `movement`=0.3 (max 0.3), `fall_damage`=0.0, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["ocelot"]}
- **Drops (`minecraft:loot`)**: **minecraft:ocelot_adult** (`ocelot.json`): `ocelot.json` (no encontrado en entities/)
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`mount_pathing`**: `speed_multiplier`=1.25, `target_dist`=0, `track_target`=True
  - `[Goal P=2]` **`ocelot_sit_on_block`**: `speed_multiplier`=0.8
  - `[Goal P=3]` **`leap_at_target`**: `target_dist`=0.3
  - `[Goal P=4]` **`ocelotattack`**: `walk_speed_multiplier`=0.8, `sprint_speed_multiplier`=1.33, `sneak_speed_multiplier`=0.6
  - `[Goal P=4]` **`tempt`**: `speed_multiplier`=0.5, `within_radius`=16, `can_get_scared`=True, `items`=["fish", "salmon"]
  - `[Goal P=8]` **`random_stroll`**: `speed_multiplier`=0.8
  - `[Goal P=9]` **`look_at_player`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:ocelot_baby`**: flags=[`is_baby`] | attrs: `scale`=0.5 | comps: `ageable`={"duration": 1200, "feedItems": ["fish", "salmon"], "grow_up": {"event": "minecraft:ageable_grow_up", "target": "self"}}
  - **`minecraft:ocelot_adult`**: attrs: `scale`=1 | comps: `breedable`={"requireTame": true, "allowSitting": true, "breedsWith": {"mateType": "minecraft:ocelot", "babyType": "minecraft:ocelot", "breed_event": {"event": "minecraft:entity_born", "target": "baby"}}, "breedItems": ["fish", "salmon"]}
    - `[Goal P=3]` **`breed`**: `speed_multiplier`=1.0
  - **`minecraft:ocelot_wild`**: attrs: `variant`=0 | comps: `tameable`={"probability": 0.33, "tameItems": ["fish", "salmon"], "tame_event": {"event": "minecraft:on_tame", "target": "self"}}; `rideable`={"seat_count": 1, "family_types": ["zombie"], "seats": {"position": [0.0, 0.35, 0.0]}}
    - `[Goal P=5]` **`avoid_mob_type`**: entity_types=[target={"other_with_families": "player"}(max_dist=10,walk_speed_multiplier=0.8,sprint_speed_multiplier=1.33)]
    - `[Target P=1]` **`nearest_attackable_target`**: `attack_interval`=10, entity_types=[target={"other_with_families": "chicken"}(max_dist=8)]
  - **`minecraft:ocelot_tame`**: flags=[`is_tamed`] | attrs: `health`=20 (max 20) | comps: `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}; `sittable`={}
    - `[Goal P=3]` **`stay_while_sitting`**: *(sin parámetros extra)*
    - `[Goal P=4]` **`follow_owner`**: `speed_multiplier`=1.0, `start_distance`=10, `stop_distance`=2
    - `[Goal P=6]` **`ocelot_sit_on_block`**: `speed_multiplier`=1.0
  - **`minecraft:ocelot_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - **`minecraft:ocelot_tuxedo`**: attrs: `variant`=1
  - **`minecraft:ocelot_tabby`**: attrs: `variant`=2
  - **`minecraft:ocelot_siamese`**: attrs: `variant`=3
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:entity_born`, `minecraft:ageable_grow_up`, `minecraft:on_tame`, `minecraft:on_leash`, `minecraft:on_unleash`
- **Mecánicas C++ verificadas**: `Ocelot` (`0x00af5d1d`): `SNEAK=0.6f`, `WALK=0.8f`, `FOLLOW=1.0f`, `SPRINT=1.33f` (`0x1cbbb40..4c`). Salvaje huye del jugador (`avoid_mob_type` 16m); domado con `fish`/`salmon` (`chance=0.33`) se convierte en gato (`variant` 1..3), `sittable`, `ocelot_sit_on_block`, ahuyenta Creepers. Ataca gallinas (`ocelotattack`).

### 5.10 Wolf (`wolf.json`)
- **Identidad**: `EntityType::14 | TamableAnimal (`0x530e`)` | Clase C++: `Wolf` (`0x00afb31d`) | Categoría: Neutral / Domable | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)` (default)
- **XP**: `Animal::getExperienceReward()` (`0x00af20b9`): adulto `1–2` XP, bebé `0`
- **Atributos base**: `health`=8 (max 8), `movement`=0.3, `attack`={"damage": 3}, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["wolf"]}
- **Drops (`minecraft:loot`)**: **minecraft:wolf_adult** (`wolf.json`): `wolf.json` (no encontrado en entities/)
- **Componentes / Interacción (base)**: `healable`={"items": ["porkchop", "cooked_porkchop", "fish", "salmon", "clownfish", "pufferfish", "cooked_fish", "cooked_salmon", "beef", "cooked_beef", "chicken", "cooked_chicken", "muttonRaw", "muttonCooked", "rotten_flesh", "rabbit", "cooked_rabbit", "rabbit_stew"]}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`mount_pathing`**: `speed_multiplier`=1.25, `target_dist`=0, `track_target`=True
  - `[Goal P=3]` **`stay_while_sitting`**: *(sin parámetros extra)*
  - `[Goal P=4]` **`leap_at_target`**: `target_dist`=0.4
  - `[Goal P=5]` **`melee_attack`**: `target_dist`=1.2, `track_target`=True, `reach_multiplier`=1.0
  - `[Goal P=8]` **`random_stroll`**: `speed_multiplier`=1.0
  - `[Goal P=9]` **`beg`**: `look_distance`=8, `look_time`=[2, 4], `items`=["bone"]
  - `[Target P=3]` **`hurt_by_target`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:wolf_baby`**: flags=[`is_baby`] | attrs: `scale`=0.5 | comps: `ageable`={"duration": 1200, "feedItems": ["chicken", "cooked_chicken", "beef", "cooked_beef", "muttonRaw", "muttonCooked", "porkchop", "cooked_porkchop", "rabbit", "cooked_rabbit", "rotten_flesh"], "grow_up": {"event": "minecraft:ageable_grow_up", "target": "self"}}
  - **`minecraft:wolf_adult`**: comps: `breedable`={"requireTame": true, "breedsWith": {"mateType": "minecraft:wolf", "babyType": "minecraft:wolf", "breed_event": {"event": "minecraft:entity_born", "target": "baby"}}, "breedItems": ["chicken", "cooked_chicken", "beef", "cooked_beef", "muttonRaw", "muttonCooked", "porkchop", "cooked_porkchop", "rabbit", "cooked_rabbit", "rotten_flesh"]}
  - **`minecraft:wolf_angry`**: comps: `angry`={"duration": 25, "broadcastAnger": true, "broadcastRange": 20, "calm_event": {"event": "minecraft:on_calm", "target": "self"}}; `on_target_acquired`={}
  - **`minecraft:wolf_wild`**: comps: `tameable`={"probability": 0.33, "tameItems": "bone", "tame_event": {"event": "minecraft:on_tame", "target": "self"}}; `rideable`={"seat_count": 1, "family_types": ["zombie"], "seats": {"position": [0.0, 0.675, -0.1]}}; `on_target_acquired`={"event": "minecraft:become_angry", "target": "self"}
    - `[Target P=4]` **`nearest_attackable_target`**: `attack_interval`=10, entity_types=[target={"other_with_families": ["skeleton", "sheep", "rabbit"]}(max_dist=16)], `must_see`=True
  - **`minecraft:wolf_tame`**: flags=[`is_tamed`] | attrs: `health`=20 (max 20), `attack`={"damage": 4}, `color`=14 | comps: `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}; `sittable`={}; `is_dyeable`={"interact_text": "action.interact.dye"}
    - `[Goal P=6]` **`follow_owner`**: `speed_multiplier`=1.0, `start_distance`=10, `stop_distance`=2
    - `[Goal P=7]` **`breed`**: *(sin parámetros extra)*
    - `[Target P=1]` **`owner_hurt_by_target`**: *(sin parámetros extra)*
    - `[Target P=2]` **`owner_hurt_target`**: *(sin parámetros extra)*
    - `[Target P=5]` **`nearest_attackable_target`**: `attack_interval`=10, entity_types=[target={"other_with_families": "skeleton"}(max_dist=16)], `must_see`=True
  - **`minecraft:wolf_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:entity_born`, `minecraft:ageable_grow_up`, `minecraft:ageable_set_baby`, `minecraft:on_tame`, `minecraft:become_angry`, `minecraft:on_calm`, `minecraft:on_leash`, `minecraft:on_unleash`
- **Mecánicas C++ verificadas**: `Wolf::doHurtTarget` (`0x00afbb95`), `START_HEALTH=8.0f`, `TAME_HEALTH=20.0f`, `START_DAMAGE=2.0f`, `TAME_DAMAGE=4.0f` (`0x1cbbb6c..7c`). Salvaje: ataca ovejas/conejos; enfado grupal (`angry` 25s, `broadcastAnger=true`, radio 20). Domado con `bone` (`0.33`): `sittable`, collar `is_dyeable` (rojo por defecto), `owner_hurt_by_target`, `owner_hurt_target`, `beg`, `follow_owner`, curable con carnes.

### 5.11 Polar Bear (`polarbear.json`)
- **Identidad**: `EntityType::28 | Animal (`0x131c`)` | Clase C++: `PolarBear` (`0x00af653d`) | Categoría: Neutral | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`
- **XP**: `Animal::getExperienceReward()` (`0x00af20b9`): adulto `1–2` XP, bebé `0`
- **Atributos base**: `health`=30, `movement`=0.25, `follow_range`=48, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["polarbear"]}
- **Drops (`minecraft:loot`)**: **minecraft:adult** (`polar_bear.json`): Pool1(rolls=1): `minecraft:fish`(w=3)[cnt=0..2,+loot(0..1)] ; Pool2(rolls=1): `minecraft:salmon`(w=1)[cnt=0..2,+loot(0..1)]
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=5]` **`random_stroll`**: *(sin parámetros extra)*
  - `[Goal P=6]` **`look_at_player`**: `target_distance`=6.0, `probability`=0.02
  - `[Goal P=7]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`hurt_by_target`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:baby`**: flags=[`is_baby`] | attrs: `scale`=0.5 | comps: `ageable`={"duration": 1200, "grow_up": {"event": "minecraft:ageable_grow_up", "target": "self"}}
    - `[Goal P=4]` **`follow_parent`**: `speed_multiplier`=1.25
  - **`minecraft:baby_wild`**: comps: `on_target_acquired`={"event": "minecraft:on_scared", "target": "self"}; `on_hurt_by_player`={"event": "minecraft:on_scared", "target": "self"}
    - `[Goal P=1]` **`panic`**: `speed_multiplier`=2.0
    - `[Target P=4]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": "player"}(max_dist=16)], `must_see`=False
  - **`minecraft:baby_scared`**: comps: `angry`={"duration": 1, "broadcastAnger": true, "broadcastRange": 41, "calm_event": {"event": "minecraft:baby_on_calm", "target": "self"}}
  - **`minecraft:adult`**: *(solo goals)*
  - **`minecraft:adult_wild`**: comps: `on_friendly_anger`={"event": "minecraft:on_anger", "target": "self"}; `on_target_acquired`={"event": "minecraft:on_anger", "target": "self"}; `on_hurt_by_player`={"event": "minecraft:on_anger", "target": "self"}
  - **`minecraft:adult_hostile`**: attrs: `attack`={"damage": 6.0} | comps: `angry`={"duration": 500, "broadcastAnger": false, "broadcastRange": 20, "calm_event": {"event": "minecraft:on_calm", "target": "self"}}
    - `[Goal P=1]` **`stomp_attack`**: `track_target`=True
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:entity_born`, `minecraft:ageable_grow_up`, `minecraft:on_calm`, `minecraft:on_anger`, `minecraft:baby_on_calm`, `minecraft:on_scared`
- **Mecánicas C++ verificadas**: `StompAttackGoal` (`0x00ae533d`, `tick` `0x00ae53a9`): levanta patas (`STANDING` flag `0x22`), cooldown 20t, `damage=6`. Adulto se vuelve hostil (`on_anger`) si es atacado o si un jugador se acerca a un osezno (`on_friendly_anger` / `baby_wild`). `MobSpawnUtils::spawnPolarBearHerd` (`0x00c60d11`) genera adulto + cría.

### 5.12 Horse (`horse.json`)
- **Identidad**: `EntityType::23 | EquineAnimal (`0x205317`)` | Clase C++: `Horse` (`0x00af30c1`) | Categoría: Domable / Montura | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (`0x00af3312`)
- **XP**: `Animal::getExperienceReward()` (`0x00af20b9`): adulto `1–2` XP, bebé `0`
- **Atributos base**: `health`={'range_min': 15, 'range_max': 30}, `movement`={'range_min': 0.1125, 'range_max': 0.3375}, `horse.jump_strength`={'range_min': 0.4, 'range_max': 1.0}, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["horse"]}
- **Drops (`minecraft:loot`)**: **minecraft:horse_adult** (`horse.json`): Pool1(rolls=1): `minecraft:leather`[cnt=0..2,+loot(0..1)]
- **Componentes / Interacción (base)**: `healable`={"items": [{"item": "wheat", "heal_amount": 2}, {"item": "sugar", "heal_amount": 1}, {"item": "tile.hay_block", "heal_amount": 20}, {"item": "apple", "heal_amount": 3}, {"item": "golden_carrot", "heal_amount": 4}, {"item": "golden_apple", "heal_amount": 10}, {"item": "appleEnchanted", "heal_amount": 10}]}; `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}; `equippable`={"slots": [{"item": "saddle", "on_equip": {"event": "minecraft:horse_saddled"}, "on_unequip": {"event": "minecraft:horse_unsaddled"}}]}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=3]` **`panic`**: `speed_multiplier`=1.2
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=0.7
  - `[Goal P=7]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=8]` **`random_look_around`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:horse_baby`**: flags=[`is_baby`] | attrs: `scale_by_age`={"start_scale": 0.5, "end_scale": 1.0} | comps: `ageable`={"duration": 1200, "feedItems": [{"item": "wheat", "growth": 0.016667}, {"item": "sugar", "growth": 0.025}, {"item": "tile.hay_block", "growth": 0.15}, {"item": "apple", "growth": 0.05}, {"item": "golden_carrot", "growth": 0.05}, {"item": "golden_apple", "growth": 0.2}, {"item": "appleEnchanted", "growth": 0.2}], "grow_up": {"event": "minecraft:ageable_grow_up", "target": "self"}}
    - `[Goal P=4]` **`follow_parent`**: `speed_multiplier`=1.0
  - **`minecraft:horse_adult`**: *(solo goals)*
    - `[Goal P=1]` **`run_around_like_crazy`**: `speed_multiplier`=1.2
    - `[Goal P=2]` **`breed`**: `speed_multiplier`=1.0
  - **`minecraft:horse_wild`**: comps: `tamemount`={"minTemper": 0, "maxTemper": 100, "feed_text": "action.interact.feed", "ride_text": "action.interact.mount", "feedItems": [{"item": "wheat", "temperMod": 3}, {"item": "sugar", "temperMod": 3}, {"item": "apple", "temperMod": 3}, {"item": "golden_carrot", "temperMod": 5}, {"item": "golden_apple", "temperMod": 10}, {"item": "appleEnchanted", "temperMod": 10}], "autoRejectItems": [{"item": "horsearmorleather"}, {"item": "horsearmoriron"}, {"item": "horsearmorgold"}, {"item": "horsearmordiamond"}, {"item": "saddle"}], "tame_event": {"event": "minecraft:on_tame", "target": "self"}}; `rideable`={"seat_count": 1, "family_types": ["player", "zombie"], "interact_text": "action.interact.mount", "seats": {"position": [0.0, 1.1, -0.2]}}
    - `[Goal P=2]` **`mount_pathing`**: `speed_multiplier`=1.5, `target_dist`=0.0, `track_target`=True
  - **`minecraft:horse_tamed`**: flags=[`is_tamed`] | comps: `breedable`={"requireTame": true, "inheritTamed": false, "breedsWith": [{"mateType": "minecraft:horse", "babyType": "minecraft:horse", "breed_event": {"event": "minecraft:entity_born", "target": "baby"}}, {"mateType": "minecraft:donkey", "babyType": "minecraft:mule", "breed_event": {"event": "minecraft:entity_born", "target": "baby"}}], "breedItems": ["golden_carrot", "golden_apple", "appleEnchanted"]}; `rideable`={"priority": 0, "seat_count": 1, "crouching_skip_interact": true, "family_types": ["player"], "interact_text": "action.interact.ride.horse", "seats": {"position": [0.0, 1.1, -0.2]}}; `inventory`={"inventory_size": 2, "container_type": "horse"}
    - `[Goal P=0]` **`player_ride_tamed`**: *(sin parámetros extra)*
    - `[Goal P=5]` **`tempt`**: `speed_multiplier`=1.2, `items`=["apple", "carrot", "golden_apple", "appleEnchanted", "golden_carrot", "tile.hay_block", "sugar", "bread", "wheat"]
  - **`minecraft:horse_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - **`minecraft:horse_transformed`**: comps: `transformation`={"into": "minecraft:donkey"}
  - **`minecraft:horse_saddled`**: flags=[`is_saddled`]
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:entity_born`, `minecraft:on_tame`, `minecraft:ageable_grow_up`, `minecraft:on_leash`, `minecraft:on_unleash`, `minecraft:horse_saddled`, `minecraft:horse_unsaddled`
- **Mecánicas C++ verificadas**: `Horse::registerAttributes` (`0x00af34d9`): `Horse::JUMP_STRENGTH` (`0..0.7..2.0`). Stats aleatorios en C++: HP `15 + rand%8 + rand%9` (`15–30`, `0x00af507b`), Jump `0.4 + (r1+r2+r3)*0.2` (`0.4–1.0`, `0x00af50b9`), Speed `0.1125 + (r1+r2+r3)*0.075` (`0.1125–0.3375`, `0x00af5141`). `tamemount` (`minTemper=0, maxTemper=100`), `equippable` (silla + armadura hierro/oro/diamante). 7 colores (`variant` 0..6) × 5 marcas (`mark_variant` 0..4).

### 5.13 Donkey (`donkey.json`)
- **Identidad**: `EntityType::24 | EquineAnimal (`0x205318`)` | Clase C++: `Horse (variant/type)` (`0x00af30c1`) | Categoría: Domable / Montura | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (clase `Horse`)
- **XP**: `Animal::getExperienceReward()` (`0x00af20b9`): adulto `1–2` XP, bebé `0`
- **Atributos base**: `health`={'range_min': 15, 'range_max': 30}, `movement`=0.175, `horse.jump_strength`=0.5, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["donkey"]}
- **Drops (`minecraft:loot`)**: **minecraft:donkey_adult** (`horse.json`): Pool1(rolls=1): `minecraft:leather`[cnt=0..2,+loot(0..1)]
- **Componentes / Interacción (base)**: `healable`={"items": [{"item": "wheat", "heal_amount": 2}, {"item": "sugar", "heal_amount": 1}, {"item": "tile.hay_block", "heal_amount": 20}, {"item": "apple", "heal_amount": 3}, {"item": "golden_carrot", "heal_amount": 4}, {"item": "golden_apple", "heal_amount": 10}, {"item": "appleEnchanted", "heal_amount": 10}]}; `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`panic`**: `speed_multiplier`=1.2
  - `[Goal P=5]` **`tempt`**: `speed_multiplier`=1.2, `items`=["apple", "carrot", "golden_apple", "appleEnchanted", "golden_carrot", "carrotOnAStick", "tile.hay_block", "sugar", "bread", "wheat"]
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=0.7
  - `[Goal P=7]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=8]` **`random_look_around`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:donkey_baby`**: flags=[`is_baby`] | attrs: `scale_by_age`={"start_scale": 0.5, "end_scale": 1.0} | comps: `ageable`={"duration": 1200, "feedItems": [{"item": "wheat", "growth": 0.016667}, {"item": "sugar", "growth": 0.025}, {"item": "tile.hay_block", "growth": 0.15}, {"item": "apple", "growth": 0.05}, {"item": "golden_carrot", "growth": 0.05}, {"item": "golden_apple", "growth": 0.2}, {"item": "appleEnchanted", "growth": 0.2}], "grow_up": {"event": "minecraft:ageable_grow_up", "target": "self"}}
    - `[Goal P=4]` **`follow_parent`**: `speed_multiplier`=1.0
  - **`minecraft:donkey_adult`**: *(solo goals)*
    - `[Goal P=1]` **`run_around_like_crazy`**: `speed_multiplier`=1.2
    - `[Goal P=2]` **`breed`**: `speed_multiplier`=1.0
  - **`minecraft:donkey_wild`**: comps: `tamemount`={"minTemper": 0, "maxTemper": 100, "feed_text": "action.interact.feed", "ride_text": "action.interact.mount", "feedItems": [{"item": "wheat", "temperMod": 3}, {"item": "sugar", "temperMod": 3}, {"item": "apple", "temperMod": 3}, {"item": "golden_carrot", "temperMod": 5}, {"item": "golden_apple", "temperMod": 10}, {"item": "appleEnchanted", "temperMod": 10}], "autoRejectItems": [{"item": "horsearmorleather"}, {"item": "horsearmoriron"}, {"item": "horsearmorgold"}, {"item": "horsearmordiamond"}, {"item": "saddle"}], "tame_event": {"event": "minecraft:on_tame", "target": "self"}}; `rideable`={"seat_count": 1, "family_types": ["player", "zombie"], "interact_text": "action.interact.mount", "seats": {"position": [0.0, 0.925, -0.2]}}
    - `[Goal P=2]` **`mount_pathing`**: `speed_multiplier`=1.5, `target_dist`=0.0, `track_target`=True
  - **`minecraft:donkey_tamed`**: flags=[`is_tamed`] | comps: `breedable`={"requireTame": true, "inheritTamed": false, "breedsWith": [{"mateType": "minecraft:donkey", "babyType": "minecraft:donkey", "breed_event": {"event": "minecraft:entity_born", "target": "baby"}}, {"mateType": "minecraft:horse", "babyType": "minecraft:mule", "breed_event": {"event": "minecraft:entity_born", "target": "baby"}}], "breedItems": ["golden_carrot", "golden_apple", "appleEnchanted"]}; `rideable`={"priority": 0, "seat_count": 1, "crouching_skip_interact": true, "interact_text": "action.interact.ride.horse", "seats": {"position": [0.0, 0.925, -0.2]}}; `equippable`={"slots": [{"item": "saddle", "on_equip": {"event": "minecraft:donkey_saddled"}, "on_unequip": {"event": "minecraft:donkey_unsaddled"}}]}; `inventory`={"inventory_size": 17, "container_type": "horse"}
    - `[Goal P=0]` **`player_ride_tamed`**: *(sin parámetros extra)*
  - **`minecraft:donkey_unchested`**: comps: `interact`=[{"on_interact": {"filters": {"other_with_item": "chest:0", "other_with_families": "player"}, "event": "minecraft:on_chest", "target": "self"}, "use_item": "true", "interact_text": "action.interact.attachchest"}]
  - **`minecraft:donkey_chested`**: flags=[`is_chested`]
  - **`minecraft:donkey_saddled`**: flags=[`is_saddled`]
  - **`minecraft:donkey_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:entity_born`, `minecraft:on_tame`, `minecraft:ageable_grow_up`, `minecraft:on_leash`, `minecraft:on_unleash`, `minecraft:on_chest`, `minecraft:donkey_saddled`, `minecraft:donkey_unsaddled`
- **Mecánicas C++ verificadas**: Implementado por clase `Horse` + `donkey.json`. Puede equipar cofre (`interact` con `chest` → `is_chested`, `inventory` 16 slots), silla (`equippable`), NO armadura. Cría con Horse → Mule (`breedable` `breedsWith` `horse` → `mule`).

### 5.14 Mule (`mule.json`)
- **Identidad**: `EntityType::25 | EquineAnimal (`0x205319`)` | Clase C++: `Horse (variant/type)` (`0x00af30c1`) | Categoría: Domable / Montura | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (clase `Horse`)
- **XP**: `Animal::getExperienceReward()` (`0x00af20b9`): adulto `1–2` XP, bebé `0`
- **Atributos base**: `health`={'range_min': 15, 'range_max': 30}, `movement`=0.175, `horse.jump_strength`=0.5, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["mule"]}
- **Drops (`minecraft:loot`)**: **minecraft:mule_adult** (`horse.json`): Pool1(rolls=1): `minecraft:leather`[cnt=0..2,+loot(0..1)]
- **Componentes / Interacción (base)**: `healable`={"items": [{"item": "wheat", "heal_amount": 2}, {"item": "sugar", "heal_amount": 1}, {"item": "tile.hay_block", "heal_amount": 20}, {"item": "apple", "heal_amount": 3}, {"item": "golden_carrot", "heal_amount": 4}, {"item": "golden_apple", "heal_amount": 10}, {"item": "appleEnchanted", "heal_amount": 10}]}; `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`panic`**: `speed_multiplier`=1.2
  - `[Goal P=5]` **`tempt`**: `speed_multiplier`=1.2, `items`=["apple", "carrot", "golden_apple", "appleEnchanted", "golden_carrot", "carrotOnAStick", "tile.hay_block", "sugar", "bread", "wheat"]
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=0.7
  - `[Goal P=7]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=8]` **`random_look_around`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:mule_baby`**: flags=[`is_baby`] | attrs: `scale_by_age`={"start_scale": 0.5, "end_scale": 1.0} | comps: `ageable`={"duration": 1200, "feedItems": [{"item": "wheat", "growth": 0.016667}, {"item": "sugar", "growth": 0.025}, {"item": "tile.hay_block", "growth": 0.15}, {"item": "apple", "growth": 0.05}, {"item": "golden_carrot", "growth": 0.05}, {"item": "golden_apple", "growth": 0.2}, {"item": "appleEnchanted", "growth": 0.2}], "grow_up": {"event": "minecraft:ageable_grow_up", "target": "self"}}
    - `[Goal P=4]` **`follow_parent`**: `speed_multiplier`=1.0
  - **`minecraft:mule_adult`**: *(solo goals)*
    - `[Goal P=1]` **`run_around_like_crazy`**: `speed_multiplier`=1.2
  - **`minecraft:mule_wild`**: comps: `tamemount`={"minTemper": 0, "maxTemper": 100, "feed_text": "action.interact.feed", "ride_text": "action.interact.mount", "feedItems": [{"item": "wheat", "temperMod": 3}, {"item": "sugar", "temperMod": 3}, {"item": "apple", "temperMod": 3}, {"item": "golden_carrot", "temperMod": 5}, {"item": "golden_apple", "temperMod": 10}, {"item": "appleEnchanted", "temperMod": 10}], "autoRejectItems": [{"item": "horsearmorleather"}, {"item": "horsearmoriron"}, {"item": "horsearmorgold"}, {"item": "horsearmordiamond"}, {"item": "saddle"}], "tame_event": {"event": "minecraft:on_tame", "target": "self"}}; `rideable`={"seat_count": 1, "family_types": ["player", "zombie"], "interact_text": "action.interact.mount", "seats": {"position": [0.0, 0.975, -0.2]}}
    - `[Goal P=2]` **`mount_pathing`**: `speed_multiplier`=1.5, `target_dist`=0.0, `track_target`=True
  - **`minecraft:mule_tamed`**: flags=[`is_tamed`] | comps: `rideable`={"priority": 0, "seat_count": 1, "crouching_skip_interact": true, "interact_text": "action.interact.ride.horse", "seats": {"position": [0.0, 0.975, -0.2]}}; `equippable`={"slots": [{"item": "saddle", "on_equip": {"event": "minecraft:mule_saddled"}, "on_unequip": {"event": "minecraft:mule_unsaddled"}}]}; `inventory`={"inventory_size": 17, "container_type": "horse"}
    - `[Goal P=0]` **`player_ride_tamed`**: *(sin parámetros extra)*
  - **`minecraft:mule_unchested`**: comps: `interact`=[{"on_interact": {"filters": {"other_with_item": "chest:0", "other_with_families": "player"}, "event": "minecraft:on_chest", "target": "self"}, "use_item": "true", "interact_text": "action.interact.attachchest"}]
  - **`minecraft:mule_chested`**: flags=[`is_chested`]
  - **`minecraft:mule_saddled`**: flags=[`is_saddled`]
  - **`minecraft:mule_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:entity_born`, `minecraft:on_tame`, `minecraft:ageable_grow_up`, `minecraft:on_leash`, `minecraft:on_unleash`, `minecraft:on_chest`, `minecraft:mule_saddled`, `minecraft:mule_unsaddled`
- **Mecánicas C++ verificadas**: Implementado por clase `Horse` + `mule.json`. Estéril (no `breedable`). Equipable con silla y cofre (`inventory` 16 slots).

### 5.15 Skeleton Horse (`skeleton_horse.json`)
- **Identidad**: `EntityType::26 | EquineAnimal | Undead (`0x21531a`)` | Clase C++: `Horse (variant/type)` (`0x00af30c1`) | Categoría: No-muerto / Montura | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (clase `Horse`)
- **XP**: `Animal::getExperienceReward()` (`0x00af20b9`): adulto `1–2` XP, bebé `0`
- **Atributos base**: `health`=15 (max 15), `movement`=0.2, `horse.jump_strength`={'range_min': 0.4, 'range_max': 1.0}, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["skeletonhorse", "undead"]}
- **Drops (`minecraft:loot`)**: **minecraft:skeleton_horse_adult** (`skeleton_horse.json`): Pool1(rolls=1): `minecraft:bone`
- **Componentes / Interacción (base)**: `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}; `rideable`={"priority": 0, "seat_count": 1, "family_types": ["skeleton"], "interact_text": "action.interact.ride.horse", "seats": {"position": [0.0, 1.2, -0.2]}}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`panic`**: `speed_multiplier`=1.2
  - `[Goal P=2]` **`mount_pathing`**: `speed_multiplier`=1.5, `target_dist`=4.0, `track_target`=True
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=0.7
  - `[Goal P=7]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=8]` **`random_look_around`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:skeleton_horse_adult`**: *(solo goals)*
  - **`minecraft:skeleton_horse_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - **`minecraft:skeleton_trap`**: *(solo goals)*
    - `[Goal P=2]` **`skeleton_horse_trap`**: `within_radius`=10.0, `duration`=900.0
  - **`minecraft:lightning_immune`**: comps: `damage_sensor`=[{"on_damage": {"filters": {"other_with_families": "lightning"}}, "deals_damage": false}]
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:on_leash`, `minecraft:on_unleash`, `minecraft:set_trap`, `minecraft:spring_trap`
- **Mecánicas C++ verificadas**: `SkeletonHorseTrapGoal` (`0x00ae4291`): si es trampa (`skeleton_trap`), al acercarse jugador a `< 10` bloques dispara rayo, se vuelve domado y spawnea 4 Skeleton Horsemen con cascos encantados (`within_radius=10`, `duration=900s`).

### 5.16 Zombie Horse (`zombie_horse.json`)
- **Identidad**: `EntityType::27 | EquineAnimal | Undead (`0x21531b`)` | Clase C++: `Horse (variant/type)` (`0x00af30c1`) | Categoría: No-muerto | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (clase `Horse`)
- **XP**: `Animal::getExperienceReward()` (`0x00af20b9`): adulto `1–2` XP, bebé `0`
- **Atributos base**: `health`=15 (max 15), `movement`=0.2, `horse.jump_strength`={'range_min': 0.4, 'range_max': 1.0}, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["zombiehorse", "undead"]}
- **Drops (`minecraft:loot`)**: **base** (`zombie_horse.json`): Pool1(rolls=1): `minecraft:rotten_flesh`
- **Componentes / Interacción (base)**: `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}; `rideable`={"priority": 0, "seat_count": 1, "family_types": ["zombie"], "interact_text": "action.interact.ride.horse", "seats": {"position": [0.0, 1.2, -0.2]}}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=0]` **`player_ride_tamed`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`panic`**: `speed_multiplier`=1.2
  - `[Goal P=2]` **`mount_pathing`**: `speed_multiplier`=1.5, `target_dist`=0.0, `track_target`=True
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=0.7
  - `[Goal P=7]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=8]` **`random_look_around`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:zombie_horse_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - *Eventos*: `minecraft:on_leash`, `minecraft:on_unleash`
- **Mecánicas C++ verificadas**: Clase `Horse` + `zombie_horse.json`. Solo spawn huevo/comandos, `breathable` bajo agua, no domable en vanilla survival.

### 5.17 Villager (`villager.json`)
- **Identidad**: `EntityType::15 | PathfinderMob (`0x030f`)` | Clase C++: `Villager` (`0x00b99e11`) | Categoría: Aldea / Utilidad | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setCanOpenDoors(true)` (`0x00b99e56`), `setAvoidWater(true)` (`0x00b99e62`), `setPersistent()` (`0x00b99e4a`)
- **XP**: `Mob::getExperienceReward()` (`0x00b86f67`): **`0` XP**
- **Atributos base**: `health`=20 (max 20), `movement`=0.5 (max 0.5), `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": "villager"}
- **Drops (`minecraft:loot`)**: Ninguno en JSON
- **Componentes / Interacción (base)**: `inventory`={"inventory_size": 8}; `damage_sensor`=[{"on_damage": {"filters": {"other_with_families": "lightning"}, "event": "become_witch"}, "deals_damage": false}, {"on_damage": {"filters": {"other_with_families": ["zombie", "husk"], "with_damage_fatal": true}, "event": "become_zombie"}}]
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`avoid_mob_type`**: entity_types=[target={"other_with_families": ["zombie", "zombie_villager", "zombie_pigman"]}(max_dist=8,walk_speed_multiplier=0.6,sprint_speed_multiplier=0.6)]
  - `[Goal P=1]` **`panic`**: `speed_multiplier`=0.8
  - `[Goal P=2]` **`move_indoors`**: `speed_multiplier`=0.8
  - `[Goal P=3]` **`restrict_open_door`**: *(sin parámetros extra)*
  - `[Goal P=4]` **`open_door`**: `close_door_after`=True
  - `[Goal P=5]` **`move_towards_restriction`**: `speed_multiplier`=0.6
  - `[Goal P=7]` **`pickup_items`**: `items`=["minecraft:bread", "minecraft:carrots", "minecraft:potatoes", "minecraft:wheat", "minecraft:beetroot", "minecraft:beetroot_seeds"]
  - `[Goal P=9]` **`random_stroll`**: `speed_multiplier`=0.6
  - `[Goal P=10]` **`look_at_player`**: `look_distance`=8, `probability`=0.02
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`become_witch`**: comps: `transformation`={"into": "minecraft:witch", "delay": 0.5}
  - **`become_zombie`**: comps: `transformation`={"into": "minecraft:zombie_villager"}
  - **`behavior_peasant`**: *(solo goals)*
    - `[Goal P=6]` **`harvest_farm_block`**: `speed_multiplier`=0.32
    - `[Goal P=8]` **`share_items`**: `filters`={"other_with_families": "villager"}, `target_entity_items`=[{"max_count": 3, "item": "minecraft:bread"}, {"max_count": 12, "item": "minecraft:carrot"}, {"max_count": 12, "item": "minecraft:potato"}, {"max_count": 12, "item": "minecraft:beetroot"}], `items_filter`=[{"min_count": 6, "item": "minecraft:bread"}, {"min_count": 24, "item": "minecraft:carrot"}, {"min_count": 24, "item": "minecraft:potato"}, {"min_count": 24, "item": "minecraft:beetroot"}, {"min_count": 18, "item": "minecraft:wheat", "craft_into": "minecraft:bread"}]
  - **`behavior_non_peasant`**: *(solo goals)*
    - `[Goal P=8]` **`share_items`**: `filters`={"other_with_families": "villager"}, `target_entity_items`=[{"max_count": 3, "item": "minecraft:bread"}, {"max_count": 12, "item": "minecraft:carrot"}, {"max_count": 12, "item": "minecraft:potato"}, {"max_count": 12, "item": "minecraft:beetroot"}], `items_filter`=[{"min_count": 6, "item": "minecraft:bread"}, {"min_count": 24, "item": "minecraft:carrot"}, {"min_count": 24, "item": "minecraft:potato"}, {"min_count": 24, "item": "minecraft:beetroot"}]
  - **`farmer`**: attrs: `type_family`={"family": ["villager", "peasant", "farmer"]}, `variant`=0
  - **`fisherman`**: attrs: `type_family`={"family": ["villager", "peasant", "fisherman"]}, `variant`=0
  - **`shepherd`**: attrs: `type_family`={"family": ["villager", "peasant", "shepherd"]}, `variant`=0
  - **`fletcher`**: attrs: `type_family`={"family": ["villager", "peasant", "fletcher"]}, `variant`=0
  - **`librarian`**: attrs: `type_family`={"family": ["villager", "librarian"]}, `variant`=1
  - **`cleric`**: attrs: `type_family`={"family": ["villager", "priest", "cleric"]}, `variant`=2
  - **`armorer`**: attrs: `type_family`={"family": ["villager", "blacksmith", "armorer"]}, `variant`=3
  - **`weaponsmith`**: attrs: `type_family`={"family": ["villager", "blacksmith", "weaponsmith"]}, `variant`=3
  - **`toolsmith`**: attrs: `type_family`={"family": ["villager", "blacksmith", "toolsmith"]}, `variant`=3
  - **`butcher`**: attrs: `type_family`={"family": ["villager", "artisan", "butcher"]}, `variant`=4
  - **`leatherworker`**: attrs: `type_family`={"family": ["villager", "artisan", "leatherworker"]}, `variant`=4
  - **`baby`**: flags=[`is_baby`] | attrs: `scale`=0.5 | comps: `ageable`={"threshold": 1200, "event": {"type": "minecraft:ageable_grow_up", "target": "self"}}
    - `[Goal P=7]` **`take_flower`**: *(sin parámetros extra)*
    - `[Goal P=8]` **`play`**: `speed_multiplier`=0.32
  - **`adult`**: *(solo goals)*
    - `[Goal P=6]` **`make_love`**: *(sin parámetros extra)*
    - `[Goal P=7]` **`receive_love`**: *(sin parámetros extra)*
  - *Eventos*: `become_witch`, `become_zombie`, `minecraft:entity_spawned`, `minecraft:entity_transformed`, `minecraft:entity_born`, `minecraft:spawn_farmer`, `minecraft:spawn_librarian`, `minecraft:spawn_cleric`, `minecraft:spawn_armorer`, `minecraft:spawn_butcher`, `minecraft:ageable_grow_up`, `minecraft:become_cleric`
- **Mecánicas C++ verificadas**: 5 profesiones (`variant` 0..4: Farmer, Librarian, Priest, Blacksmith, Butcher). `Villager::newServerAiStep()` (`0x00b9a029`) vincula a `Village` y fija restricción `radius*0.6`. `VILLAGER_INVENTORY_SIZE=8` (`0x1cbbd50`), `FOOD_BREAD_COUNT=3`, `FOOD_OTHER_COUNT=12` (`0x1cbbd54..58`). **NOTA 1:1**: Trading (`MerchantRecipeList`, `Villager::notifyTrade` `0x00b9b249`, `_addItemForPurchase` `0x00b9b333`) son **stubs de 2 bytes (`bx lr`)** en 1.0.2.1 (trading llegó en 1.0.4). Rayo (`Villager::onLightningHit` `0x00b9bc7d` / `damage_sensor`) → `witch`. Muerto por zombie → `zombie_villager`.

### 5.18 Iron Golem (`irongolem.json`)
- **Identidad**: `EntityType::20 | PathfinderMob (`0x0314`)` | Clase C++: `IronGolem` (`0x00af5751`) | Categoría: Utilidad / Neutral | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (`0x00af5792`)
- **XP**: `Mob::getExperienceReward()` (`0x00b86f67`): **`0` XP**
- **Atributos base**: `health`=100 (max 100), `movement`=0.25, `attack`={"damage": {"range_min": 7, "range_max": 21}}, `knockback_resistance`=1.0, `fall_damage`=0.0, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["irongolem"]}
- **Drops (`minecraft:loot`)**: **base** (`iron_golem.json`): Pool1(rolls=1): `minecraft:red_flower`(w=1)[cnt=0..2] ; Pool2(rolls=1): `minecraft:iron_ingot`(w=1)[cnt=3..5]
- **Componentes / Interacción (base)**: `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}
- **AI Goals (base)**:
  - `[Goal P=1]` **`melee_attack`**: `target_dist`=1.0, `track_target`=True
  - `[Goal P=2]` **`move_towards_target`**: `speed_multiplier`=0.9, `within_radius`=32
  - `[Goal P=3]` **`move_through_village`**: `speed_multiplier`=0.6, `only_at_night`=True
  - `[Goal P=4]` **`move_towards_restriction`**: `speed_multiplier`=1
  - `[Goal P=5]` **`offer_flower`**: *(sin parámetros extra)*
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=1, `xz_dist`=0.6
  - `[Goal P=7]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=8]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=3]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": "monster", "other_without_families": "creeper"}(within_default=10)], `must_see`=True, `must_reach`=True
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:golem_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - **`minecraft:player_created`**: *(solo goals)*
    - `[Target P=2]` **`hurt_by_target`**: entity_types=[target={"other_without_families": ["creeper", "player"]}]
  - **`minecraft:village_created`**: *(solo goals)*
    - `[Target P=1]` **`defend_village_target`**: *(sin parámetros extra)*
    - `[Target P=2]` **`hurt_by_target`**: entity_types=[target={"other_without_families": ["creeper"]}]
  - *Eventos*: `minecraft:from_player`, `minecraft:from_village`, `minecraft:on_leash`, `minecraft:on_unleash`
- **Mecánicas C++ verificadas**: `IronGolem::doHurtTarget` (`0x00af5ab9`): `(rand()%15) + 7` daño (`7–21`) + lanza objetivo hacia arriba (`vel.y += 0.4f`). `IronGolem::push` (`0x00af5a31`): `1/20` fija target a `Monster` no-Creeper. `_serverAiMobStep` (`0x00af5801`) vincula a aldea (`radius*0.6`). `offer_flower` ofrece amapola a bebés aldeanos. `fall_damage=0`, no se ahoga (`breathesWater=true`). Diferencia `village_created` (defiende aldea, puede atacar jugador con baja reputación) vs `player_created`.

### 5.19 Snow Golem (`snowgolem.json`)
- **Identidad**: `EntityType::21 | PathfinderMob (`0x0315`)` | Clase C++: `SnowGolem` (`0x00af93cd`) | Categoría: Utilidad | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (`0x00af93fc`)
- **XP**: `Mob::getExperienceReward()` (`0x00b86f67`): **`0` XP**
- **Atributos base**: `health`=4 (max 4), `movement`=0.2, `attack`={"damage": 2}, `fall_damage`=0.0, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["snowgolem"]}
- **Drops (`minecraft:loot`)**: **base** (`snowman.json`): Pool1(rolls=1): `minecraft:snowball`(w=1)[cnt=0..15]
- **Componentes / Interacción (base)**: `interact`=[{"cooldown": 2.5, "use_item": false, "hurt_item": 1, "play_sounds": "shear", "interact_text": "action.interact.shear", "on_interact": {"filters": {"other_with_item": "shears", "other_with_families": "player", "without_components": "minecraft:is_sheared"}, "event": "minecraft:on_sheared", "target": "self"}}]; `leashable`={"soft_distance": 4.0, "hard_distance": 6.0, "max_distance": 10.0, "on_leash": {"event": "minecraft:on_leash", "target": "self"}, "on_unleash": {"event": "minecraft:on_unleash", "target": "self"}}
- **AI Goals (base)**:
  - `[Goal P=1]` **`ranged_attack`**: `speed_multiplier`=1.25, `attack_interval`=1, `attack_radius`=10
  - `[Goal P=2]` **`random_stroll`**: `speed_multiplier`=1
  - `[Goal P=3]` **`look_at_player`**: `look_distance`=6.0
  - `[Goal P=4]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": "monster"}(within_default=6)], `must_reach`=True
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:snowgolem_leashed`**: *(solo goals)*
    - `[Goal P=2]` **`move_towards_restriction`**: `speed_multiplier`=1.0
  - **`minecraft:snowman_sheared`**: flags=[`is_sheared`]
  - *Eventos*: `minecraft:on_sheared`, `minecraft:on_leash`, `minecraft:on_unleash`
- **Mecánicas C++ verificadas**: `SnowGolem::aiStep()` (`0x00af9429`): recibe daño en lluvia/agua (`hurt_when_wet`) o biomas cálidos (`temp > 0.81f`? verificar `f32=0.81` en `0x00af9429`!). Deja rastro de nieve (`snow_layer`) donde pisa si temp < 0.81. `interact` con `shears` quita calabaza (`minecraft:is_sheared`). Dispara `Snowball` (`shooter`, 0 dmg normal, 3 dmg a Blaze).

### 5.20 Zombie (`zombie.json`)
- **Identidad**: `EntityType::32 | ZombieMonster (`0x30b20`)` | Clase C++: `Zombie` (`0x00b98215`) | Categoría: Hostil | Estado repo: Incompleto (`MobType::Zombie`)
- **Navegación**: `PathNavigation(16.0f)`, `setCanOpenDoors(true)` (`0x00b98322`)
- **XP**: `Zombie::getExperienceReward()` (`0x00b986c1`): adulto `5`, bebé `12`, `+ (1..2) * equipo`
- **Atributos base**: `health`=20 (max 20), `attack`={"damage": 3}, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["zombie", "undead", "monster"]}, `equipment`={"table": "loot_tables/entities/zombie_equipment.json"}
- **Drops (`minecraft:loot`)**: **base** (`zombie.json`): Pool1(rolls=1): `minecraft:rotten_flesh`(w=1)[cnt=0..2,+loot(0..1)] ; Pool2(rolls=1, killed_by_player; chance=0.025+looting*0.01): `minecraft:iron_ingot`(w=1) / `minecraft:carrot`(w=1) / `minecraft:potato`(w=1)
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`break_door`**: *(sin parámetros extra)*
  - `[Goal P=3]` **`melee_attack`**: `speed_multiplier`=1, `track_target`=False
  - `[Goal P=4]` **`move_towards_restriction`**: `speed_multiplier`=1
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=1
  - `[Goal P=7]` **`look_at_player`**: `look_distance`=6, `probability`=0.02
  - `[Goal P=7]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`hurt_by_target`**: *(sin parámetros extra)*
  - `[Target P=2]` **`nearest_attackable_target`**: `within_radius`=25, entity_types=[target={"other_with_families": ["player", "irongolem", "snowgolem", "villager"]}(max_dist=35)]
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:zombie_baby`**: flags=[`is_baby`] | attrs: `movement`=0.35 (max 0.35), `scale`=0.5
  - **`minecraft:zombie_adult`**: attrs: `movement`=0.23 (max 0.23), `burns_in_daylight`={} | comps: `rideable`={"seat_count": 1, "family_types": ["zombie"], "seats": {"position": [0.0, 0.9, -0.25], "lock_rider_rotation": 0}}
    - `[Goal P=2]` **`mount_pathing`**: `speed_multiplier`=1.25, `target_dist`=0.0, `track_target`=True
  - **`minecraft:zombie_jockey`**: *(solo goals)*
    - `[Goal P=1]` **`find_mount`**: `within_radius`=16
  - *Eventos*: `minecraft:entity_spawned`
- **Mecánicas C++ verificadas**: `burns_in_daylight`, `break_door`, `equipment` (`zombie_equipment.json`), puede nacer bebé (5%, `scale=0.5`, más rápido `0.35`, puede montar gallinas/animales vía `find_mount`). Ataca jugador, aldeano y Iron Golem.

### 5.21 Zombie Villager (`zombie_villager.json`)
- **Identidad**: `EntityType::44 | ZombieMonster (`0x30b2c`)` | Clase C++: `ZombieVillager` (`0x00b98a99`) | Categoría: Hostil | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setCanOpenDoors(true)` (hereda de `Zombie`)
- **XP**: `Zombie::getExperienceReward()` (`0x00b986c1`): adulto `5`, bebé `12`, `+ (1..2) * equipo`
- **Atributos base**: `health`=20 (max 20), `attack`={"damage": 3}, `breathable`={"totalSupply": 15, "suffocateTime": 0}
- **Drops (`minecraft:loot`)**: **base** (`zombie.json`): Pool1(rolls=1): `minecraft:rotten_flesh`(w=1)[cnt=0..2,+loot(0..1)] ; Pool2(rolls=1, killed_by_player; chance=0.025+looting*0.01): `minecraft:iron_ingot`(w=1) / `minecraft:carrot`(w=1) / `minecraft:potato`(w=1)
- **Componentes / Interacción (base)**: `interact`={"on_interact": {"filters": {"other_with_item": "golden_apple", "with_components": "minecraft:effect.weakness"}, "event": "villager_converted", "target": "self"}, "use_item": "true"}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`break_door`**: *(sin parámetros extra)*
  - `[Goal P=6]` **`melee_attack`**: `speed_multiplier`=1, `track_target`=False
  - `[Goal P=7]` **`move_towards_restriction`**: `speed_multiplier`=1
  - `[Goal P=8]` **`random_stroll`**: `speed_multiplier`=1
  - `[Goal P=9]` **`look_at_player`**: `look_distance`=6, `probability`=0.02
  - `[Goal P=9]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`hurt_by_target`**: *(sin parámetros extra)*
  - `[Target P=2]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": ["player", "irongolem", "snowgolem", "villager"]}(max_dist=35)]
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`baby`**: flags=[`is_baby`] | attrs: `movement`=0.35 (max 0.35), `scale`=0.5
  - **`adult`**: attrs: `movement`=0.23 (max 0.23), `burns_in_daylight`={} | comps: `rideable`={"seat_count": 1, "family_types": ["zombie"], "seats": {"position": [0.0, 0.9, -0.25]}}
    - `[Goal P=5]` **`mount_pathing`**: `speed_multiplier`=1.25, `target_dist`=0.0, `track_target`=True
  - **`jockey`**: *(solo goals)*
    - `[Goal P=1]` **`find_mount`**: `within_radius`=16
  - **`from_abandoned_village`**: *(solo goals)*
    - `[Goal P=3]` **`restrict_sun`**: *(sin parámetros extra)*
    - `[Goal P=4]` **`flee_sun`**: `speed_multiplier`=1
  - **`to_villager`**: flags=[`is_shaking`] | comps: `transformation`={"into": "minecraft:villager", "begin_transform_sound": "remedy", "transformation_sound": "unfect", "delay": {"value": 100, "block_assist_chance": 0.01, "block_radius": 4, "block_chance": 0.3, "block_types": ["minecraft:bed", "minecraft:iron_bars"]}}; `spell_effects`={"add_effects": {"effect": "strength", "duration": 100}, "remove_effects": "weakness"}
  - **`farmer`**: attrs: `type_family`={"family": ["farmer", "zombie", "zombie_villager", "undead", "monster"]}, `variant`=0
  - **`fisherman`**: attrs: `type_family`={"family": ["fisherman", "zombie_villager", "zombie", "undead", "monster"]}, `variant`=0
  - **`shepherd`**: attrs: `type_family`={"family": ["shepherd", "zombie_villager", "zombie", "undead", "monster"]}, `variant`=0
  - **`fletcher`**: attrs: `type_family`={"family": ["fletcher", "zombie_villager", "zombie", "undead", "monster"]}, `variant`=0
  - **`librarian`**: attrs: `type_family`={"family": ["librarian", "zombie_villager", "zombie", "undead", "monster"]}, `variant`=1
  - **`cleric`**: attrs: `type_family`={"family": ["cleric", "zombie_villager", "zombie", "undead", "monster"]}, `variant`=2
  - **`armorer`**: attrs: `type_family`={"family": ["armorer", "zombie_villager", "zombie", "undead", "monster"]}, `variant`=3
  - **`weaponsmith`**: attrs: `type_family`={"family": ["weaponsmith", "zombie_villager", "zombie", "undead", "monster"]}, `variant`=3
  - **`toolsmith`**: attrs: `type_family`={"family": ["toolsmith", "zombie_villager", "zombie", "undead", "monster"]}, `variant`=3
  - **`butcher`**: attrs: `type_family`={"family": ["butcher", "zombie_villager", "zombie", "undead", "monster"]}, `variant`=4
  - **`leatherworker`**: attrs: `type_family`={"family": ["leatherworker", "zombie_villager", "zombie", "undead", "monster"]}, `variant`=4
  - *Eventos*: `villager_converted`, `minecraft:entity_spawned`, `minecraft:entity_transformed`, `minecraft:become_cleric`, `from_village`
- **Mecánicas C++ verificadas**: Conversión 100% data-driven en 1.0.2.1: `interact` con `appleEnchanted` / `golden_apple` (si tiene efecto `weakness`!) → evento `villager_converted` añade `is_shaking` + `transformation` (`into: minecraft:villager`, `delay: 200.0`s — 180..240s o 200s exactos en JSON, `keep_level: true`, `drop_equipment: true`, preserva profesión).

### 5.22 Husk (`zombie_husk.json`)
- **Identidad**: `EntityType::47 | ZombieMonster (`0x30b2f`)` | Clase C++: `Zombie (variant/def)` (`0x00b98215`) | Categoría: Hostil | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setCanOpenDoors(true)` (hereda de `Zombie`)
- **XP**: `Zombie::getExperienceReward()` (`0x00b986c1`): adulto `5`, bebé `12`, `+ (1..2) * equipo`
- **Atributos base**: `health`=20 (max 20), `attack`={"damage": 3, "effect_name": "hunger", "effect_duration": 30}, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["husk", "undead", "monster"]}, `variant`=2, `equipment`={"table": "loot_tables/entities/zombie_equipment.json"}
- **Drops (`minecraft:loot`)**: **base** (`zombie.json`): Pool1(rolls=1): `minecraft:rotten_flesh`(w=1)[cnt=0..2,+loot(0..1)] ; Pool2(rolls=1, killed_by_player; chance=0.025+looting*0.01): `minecraft:iron_ingot`(w=1) / `minecraft:carrot`(w=1) / `minecraft:potato`(w=1)
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`break_door`**: *(sin parámetros extra)*
  - `[Goal P=3]` **`melee_attack`**: `speed_multiplier`=1, `track_target`=False
  - `[Goal P=4]` **`move_towards_restriction`**: `speed_multiplier`=1
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=1
  - `[Goal P=7]` **`look_at_player`**: `look_distance`=6, `probability`=0.02
  - `[Goal P=7]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`hurt_by_target`**: *(sin parámetros extra)*
  - `[Target P=2]` **`nearest_attackable_target`**: `within_radius`=25, entity_types=[target={"other_with_families": ["player", "irongolem", "snowgolem", "villager"]}(max_dist=35)]
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:zombie_husk_baby`**: flags=[`is_baby`] | attrs: `movement`=0.35 (max 0.35), `scale`=0.5
  - **`minecraft:zombie_husk_adult`**: attrs: `movement`=0.23 (max 0.23) | comps: `rideable`={"seat_count": 1, "family_types": ["zombie"], "seats": {"position": [0.0, 0.9, -0.25], "lock_rider_rotation": 0}}
    - `[Goal P=2]` **`mount_pathing`**: `speed_multiplier`=1.25, `target_dist`=0.0, `track_target`=True
  - **`minecraft:zombie_husk_jockey`**: *(solo goals)*
    - `[Goal P=1]` **`find_mount`**: `within_radius`=16
  - *Eventos*: `minecraft:entity_spawned`
- **Mecánicas C++ verificadas**: NO arde al sol (sin `burns_in_daylight`). Ataque aplica **Hunger I por 30s (`600t`)** en toda dificultad (`effect_name: hunger, effect_duration: 30`). Spawnea en `DesertBiome` (peso 240, 2–4).

### 5.23 Skeleton (`skeleton.json`)
- **Identidad**: `EntityType::34 | SkeletonMonster (`0x110b22`)` | Clase C++: `Skeleton` (`0x00b945c5`) | Categoría: Hostil | Estado repo: Incompleto (`MobType::Skeleton`)
- **Navegación**: `PathNavigation(16.0f)`
- **XP**: `HumanoidMonster::getExperienceReward()` (`0x00b91555`): `5` (`12` si bebé) `+ (1..2) * equipo`
- **Atributos base**: `health`=20 (max 20), `movement`=0.25 (max 0.25), `burns_in_daylight`={}, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["skeleton", "undead", "monster"]}, `equipment`={"table": "loot_tables/entities/skeleton_gear.json"}
- **Drops (`minecraft:loot`)**: **base** (`skeleton.json`): Pool1(rolls=1): `minecraft:arrow`(w=1)[cnt=0..2,+loot(0..1)] ; Pool2(rolls=1): `minecraft:bone`(w=1)[cnt=0..2,+loot(0..1)]
- **Componentes / Interacción (base)**: `shooter`={"type": "Arrow", "def": "minecraft:arrow.skeleton"}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=0]` **`ranged_attack`**: `attack_interval_min`=1, `attack_interval_max`=3, `attack_radius`=15
  - `[Goal P=1]` **`restrict_sun`**: *(sin parámetros extra)*
  - `[Goal P=2]` **`flee_sun`**: `speed_multiplier`=1
  - `[Goal P=5]` **`random_stroll`**: `speed_multiplier`=1
  - `[Goal P=6]` **`look_at_player`**: `look_distance`=8
  - `[Goal P=6]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`hurt_by_target`**: *(sin parámetros extra)*
  - `[Target P=2]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": "player"}(max_dist=16)], `must_see`=True
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:lightning_immune`**: comps: `damage_sensor`=[{"on_damage": {"filters": {"other_with_families": "lightning"}}, "deals_damage": false}]
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:spring_trap`
- **Mecánicas C++ verificadas**: `burns_in_daylight`, `flee_sun`, `restrict_sun`, `avoid_mob_type` (lobos a 6m). Dispara flechas (`ranged_attack`, `shooter` `minecraft:arrow`), `equipment` (`skeleton_gear.json`). `Skeleton::die` (`0x00b947b1`): cabeza si lo mata Creeper cargado.

### 5.24 Stray (`stray.json`)
- **Identidad**: `EntityType::46 | SkeletonMonster (`0x110b2e`)` | Clase C++: `Skeleton (type=2)` (`0x00b945c5`) | Categoría: Hostil | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)` (hereda de `Skeleton`)
- **XP**: `HumanoidMonster::getExperienceReward()` (`0x00b91555`): `5 + (1..2) * equipo`
- **Atributos base**: `health`=20 (max 20), `movement`=0.25 (max 0.25), `burns_in_daylight`={}, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["stray", "monster", "undead"]}, `equipment`={"table": "loot_tables/entities/skeleton_gear.json"}
- **Drops (`minecraft:loot`)**: **base** (`stray.json`): Pool1(rolls=1): `minecraft:arrow`(w=1)[cnt=0..2,+loot(0..1)] ; Pool2(rolls=1): `minecraft:bone`(w=1)[cnt=0..2,+loot(0..1)] ; Pool3(rolls=1, killed_by_player): `minecraft:arrow`(w=1)[cnt=0..1,+loot(0..1),minecraft:set_data]
- **Componentes / Interacción (base)**: `shooter`={"type": "Arrow", "def": "minecraft:arrow.skeleton", "auxVal": 19}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=0]` **`ranged_attack`**: `attack_interval_min`=1, `attack_interval_max`=3, `attack_radius`=15
  - `[Goal P=1]` **`restrict_sun`**: *(sin parámetros extra)*
  - `[Goal P=2]` **`flee_sun`**: `speed_multiplier`=1
  - `[Goal P=5]` **`random_stroll`**: `speed_multiplier`=1
  - `[Goal P=6]` **`look_at_player`**: `look_distance`=8
  - `[Goal P=6]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`hurt_by_target`**: *(sin parámetros extra)*
  - `[Target P=2]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": "player"}(max_dist=16)], `must_see`=True
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:revert_to_skeleton`**: comps: `transformation`={"into": "minecraft:skeleton", "delay": 0.5}
  - *Eventos*: `change_to_skeleton`
- **Mecánicas C++ verificadas**: Spawnea en `IceBiome` (peso 120, 1–2; si bajo techo evento `change_to_skeleton` lo convierte en Skeleton). `shooter` usa `minecraft:arrow` con `auxVal: 19` → **Slowness I, 30s (600t)**.

### 5.25 Creeper (`creeper.json`)
- **Identidad**: `EntityType::33 | Monster (`0x0b21`)` | Clase C++: `Creeper` (`0x00b891c1`) | Categoría: Hostil | Estado repo: Incompleto (`MobType::Creeper`)
- **Navegación**: `PathNavigation(16.0f)`
- **XP**: `Monster::getExperienceReward()` (`0x00b91e21`): `5 + (1..2) * equipo`
- **Atributos base**: `health`=20 (max 20), `movement`=0.2 (max 0.2), `attack`={"damage": 3}, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["creeper", "monster"]}
- **Drops (`minecraft:loot`)**: **base** (`creeper.json`): Pool1(rolls=1): `minecraft:gunpowder`(w=1)[cnt=0..2,+loot(0..1)]
- **Componentes / Interacción (base)**: `interact`={"on_interact": {"filters": {"other_with_item": "flint_and_steel", "other_with_families": "player", "without_components": "minecraft:explode"}, "event": "minecraft:start_exploding", "target": "self"}, "hurt_item": 1, "swing": true, "play_sounds": "ignite", "interact_text": "action.interact.creeper"}; `target_nearby_sensor`={"inside_range": 2.0, "outside_range": 6.0, "on_inside_range": {"event": "minecraft:start_exploding", "target": "self"}, "on_outside_range": {"event": "minecraft:stop_exploding", "target": "self"}}; `damage_sensor`=[{"on_damage": {"filters": {"other_with_families": "lightning"}, "event": "minecraft:become_charged"}, "deals_damage": false}]; `on_target_escape`={"event": "minecraft:stop_exploding", "target": "self"}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=2]` **`swell`**: `start_distance`=2.0, `stop_distance`=6.0
  - `[Goal P=3]` **`avoid_mob_type`**: entity_types=[target={"other_with_families": "ocelot"}(max_dist=6,walk_speed_multiplier=1,sprint_speed_multiplier=1.2)]
  - `[Goal P=4]` **`melee_attack`**: `speed_multiplier`=1.25, `track_target`=False
  - `[Goal P=5]` **`random_stroll`**: `speed_multiplier`=1
  - `[Goal P=6]` **`look_at_player`**: `look_distance`=8
  - `[Goal P=6]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": "player"}(max_dist=16)], `must_see`=True, `must_see_forget_duration`=0.0
  - `[Target P=2]` **`hurt_by_target`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:exploding`**: comps: `explode`={"fuseLength": 1.5, "fuseLit": true, "power": 3, "causesFire": false}
  - **`minecraft:hunting`**: *(solo goals)*
  - **`minecraft:charged_creeper`**: flags=[`is_charged`]
  - **`minecraft:charged_exploding`**: comps: `explode`={"fuseLength": 1.5, "fuseLit": true, "power": 6, "causesFire": false}
  - *Eventos*: `minecraft:start_exploding`, `minecraft:stop_exploding`, `minecraft:become_charged`
- **Mecánicas C++ verificadas**: `Creeper::normalTick` (`0x00b89335`) & `_explodeCreeper` (`0x00b895e9`): `swell` (`start=2.0`, `stop=6.0`), fuse `1.5s` (`30t`), `power=3` (normal) / `power=6` (charged tras rayo via `damage_sensor` → `minecraft:become_charged`). Huye de Ocelot (`avoid_mob_type` 6m). `interact` con `flint_and_steel` lo enciende (`is_ignited` → `forced_exploding`). `Creeper::die` (`0x00b89635`): suelta Music Disc si lo mata flecha de Skeleton.

### 5.26 Spider (`spider.json`)
- **Identidad**: `EntityType::35 | Arthropod (`0x40b23`)` | Clase C++: `Spider` (`0x00b9672d`) | Categoría: Hostil / Neutral día | Estado repo: Incompleto (`MobType::Spider`)
- **Navegación**: **`WallClimberPathNavigation(16.0f)`** (`0x00b96762`, `0x00ae9451`): escala bloques sólidos (`WALLCLIMBING` flag 18)
- **XP**: `Monster::getExperienceReward()` (`0x00b91e21`): `5`
- **Atributos base**: `health`=16 (max 16), `movement`=0.3, `attack`={"damage": 3}, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["spider", "monster"]}
- **Drops (`minecraft:loot`)**: **base** (`spider.json`): Pool1(rolls=1): `minecraft:string`(w=1)[cnt=0..2,+loot(0..1)] ; Pool2(rolls=1, killed_by_player): `minecraft:spider_eye`(w=1)[cnt=0..1,+loot(0..1)]
- **Componentes / Interacción (base)**: `rideable`={"seat_count": 1, "family_types": ["zombie"], "seats": {"position": [0.0, 0.54, -0.1]}}
- **AI Goals (base)**:
  - `[Goal P=1]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=5]` **`mount_pathing`**: `speed_multiplier`=1.25, `target_dist`=0.0, `track_target`=True
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=0.8
  - `[Goal P=7]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=7]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`hurt_by_target`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:spider_jockey`**: comps: `rideable`={"seat_count": 1, "family_types": ["skeleton"], "seats": {"position": [0.0, 0.54, 0.0]}}; `addrider`={"entity_type": "minecraft:skeleton"}
  - **`minecraft:spider_neutral`**: comps: `environment_sensor`={"on_environment": {"filters": {"with_environment_any": "brightness_less:0.49"}, "event": "minecraft:become_hostile"}}; `on_target_acquired`={"event": "minecraft:become_angry"}
  - **`minecraft:spider_hostile`**: comps: `environment_sensor`={"on_environment": {"filters": {"with_environment_any": "brightness_greater:0.49"}, "event": "minecraft:become_neutral"}}; `on_target_acquired`={"event": "minecraft:become_angry"}
    - `[Target P=2]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": ["player", "snowgolem", "irongolem"]}(max_dist=16)], `attack_interval`=10, `must_see`=True
  - **`minecraft:spider_angry`**: comps: `angry`={"duration": 250, "calm_event": {"event": "minecraft:become_calm", "target": "self"}}
    - `[Goal P=3]` **`melee_attack`**: `speed_multiplier`=1.0, `track_target`=True, `random_stop_interval`=100, `reach_multiplier`=1.4
    - `[Goal P=4]` **`leap_at_target`**: `yd`=0.4, `must_be_on_ground`=False
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:become_hostile`, `minecraft:become_neutral`, `minecraft:become_angry`, `minecraft:become_calm`
- **Mecánicas C++ verificadas**: Neutral con luz alta (`environment_sensor` luz > 0.49 → `become_neutral`, solo `hurt_by_target`); hostil en oscuridad (`become_hostile`). `leap_at_target` (`yd=0.4`). Inmune a telaraña (`makeStuckInWeb` no-op). 1% chance de Spider Jockey (`addrider` Skeleton).

### 5.27 Cave Spider (`cavespider.json`)
- **Identidad**: `EntityType::40 | Arthropod (`0x40b28`)` | Clase C++: `CaveSpider` (`0x00b968f1`) | Categoría: Hostil / Neutral día | Estado repo: **FALTANTE**
- **Navegación**: **`WallClimberPathNavigation(16.0f)`** (`0x00b96926`, `0x00ae9451`)
- **XP**: `Monster::getExperienceReward()` (`0x00b91e21`): `5`
- **Atributos base**: `health`=12 (max 12), `movement`=0.3, `attack`={"damage": 2, "effect_name": "poison", "effect_duration": 7}, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["cavespider", "monster"]}
- **Drops (`minecraft:loot`)**: **base** (`spider.json`): Pool1(rolls=1): `minecraft:string`(w=1)[cnt=0..2,+loot(0..1)] ; Pool2(rolls=1, killed_by_player): `minecraft:spider_eye`(w=1)[cnt=0..1,+loot(0..1)]
- **Componentes / Interacción (base)**: `rideable`={"seat_count": 1, "family_types": ["zombie"], "seats": {"position": [0.0, 0.3, 0.0]}}
- **AI Goals (base)**:
  - `[Goal P=1]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=5]` **`mount_pathing`**: `speed_multiplier`=1.25, `target_dist`=0.0, `track_target`=True
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=0.8
  - `[Goal P=7]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=7]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`hurt_by_target`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:spider_jockey`**: comps: `rideable`={"seat_count": 1, "family_types": ["skeleton"], "seats": {"position": [0.0, 0.3, -0.1]}}; `environment_sensor`={"on_environment": {"filters": {"with_environment_any": "brightness_less:0.49"}, "event": "minecraft:become_hostile"}}; `addrider`={"entity_type": "minecraft:skeleton"}; `on_target_acquired`={"event": "minecraft:become_angry"}
  - **`minecraft:spider_hostile`**: comps: `environment_sensor`={"on_environment": {"filters": {"with_environment_any": "brightness_greater:0.49"}, "event": "minecraft:become_neutral"}}
    - `[Goal P=3]` **`melee_attack`**: `speed_multiplier`=1.0, `track_target`=True, `random_stop_interval`=100, `reach_multiplier`=1.4
    - `[Goal P=4]` **`leap_at_target`**: `yd`=0.4, `must_be_on_ground`=False
    - `[Target P=2]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": ["player", "snowgolem", "irongolem"]}(max_dist=16)], `must_see`=True, `attack_interval`=10
  - **`minecraft:spider_neutral`**: comps: `environment_sensor`={"on_environment": {"filters": {"with_environment_any": "brightness_less:0.49"}, "event": "minecraft:become_hostile"}}; `on_target_acquired`={"event": "minecraft:become_angry"}
  - **`minecraft:spider_angry`**: comps: `angry`={"duration": 250, "calm_event": {"event": "minecraft:on_calm", "target": "self"}}
    - `[Goal P=3]` **`melee_attack`**: `speed_multiplier`=1.0, `track_target`=True, `random_stop_interval`=100, `reach_multiplier`=1.4
    - `[Goal P=4]` **`leap_at_target`**: `yd`=0.4, `must_be_on_ground`=False
    - `[Target P=2]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": ["player", "snowgolem", "irongolem"]}(max_dist=16)], `attack_interval`=10, `must_see`=True
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:become_hostile`, `minecraft:become_neutral`, `minecraft:become_angry`, `minecraft:on_calm`
- **Mecánicas C++ verificadas**: Hitbox `0.7×0.5`, 12 HP, `damage=2`, aplica **Poison I, 7s (140t)** en JSON (`effect_duration: 7`). Neutral a luz > 0.49.

### 5.28 Slime (`slime.json`)
- **Identidad**: `EntityType::37 | Monster (`0x0b25`)` | Clase C++: `Slime` (`0x00b94e95`) | Categoría: Hostil | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)` + `SlimeMoveControl` + 4 `Slime*Goal`
- **XP**: `Slime::getExperienceReward()` (`0x00b961bf`): **`size`** (`4`, `2`, o `1` XP)
- **Atributos base**: `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["slime", "monster"]}
- **Drops (`minecraft:loot`)**: **minecraft:slime_small** (`slime.json`): Pool1(rolls=1): `minecraft:slime_ball`(w=1)[cnt=0..2,+loot(0..1)]
- **AI Goals (base)**:
  - `[Goal P=1]` **`slime_float`**: *(sin parámetros extra)*
  - `[Goal P=3]` **`slime_attack`**: *(sin parámetros extra)*
  - `[Goal P=4]` **`slime_random_direction`**: *(sin parámetros extra)*
  - `[Goal P=5]` **`slime_keep_on_jumping`**: *(sin parámetros extra)*
  - `[Target P=2]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": ["player", "irongolem", "snowgolem"]}(max_dist=16)]
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:slime_large`**: attrs: `health`=16 (max 16), `movement`=0.25, `attack`={"damage": 4}
  - **`minecraft:slime_medium`**: attrs: `health`=4 (max 4), `movement`=0.22, `attack`={"damage": 2}
  - **`minecraft:slime_small`**: attrs: `health`=1 (max 1), `movement`=0.21, `attack`={"damage": 0}
- **Mecánicas C++ verificadas**: `Slime::setSlimeSize` (`0x00b951fd`), `Slime::getJumpDelay` (`0x00b95ed5`): `10 + rand()%20` ticks. `Slime::playerTouch` (`0x00b95a01`): daño si `size > 1`. `Slime::remove` (`0x00b95d1d`): al morir con `size >= 2` se divide en **`2–4` hijos** de tamaño `size/2`. Tamaños JSON: Large(4)=16HP/4dmg, Medium(2)=4HP/2dmg, Small(1)=1HP/0dmg.

### 5.29 Enderman (`enderman.json`)
- **Identidad**: `EntityType::38 | Monster (`0x0b26`)` | Clase C++: `EnderMan` (`0x00b8ccd1`) | Categoría: Neutral / Hostil | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (`0x00b8ce6c`), `setCanFloat(false)` (`0x00b8ce76`)
- **XP**: `Monster::getExperienceReward()` (`0x00b91e21`): `5`
- **Atributos base**: `health`=40 (max 40), `attack`={"damage": 7}, `follow_range`=32 (max 32), `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["enderman", "monster"]}
- **Drops (`minecraft:loot`)**: **base** (`enderman.json`): Pool1(rolls=1): `minecraft:ender_pearl`(w=1)[cnt=0..1,+loot(0..1)]
- **Componentes / Interacción (base)**: `teleport`={"randomTeleports": true, "maxRandomTeleportTime": 30, "randomTeleportCube": [32, 32, 32], "targetDistance": 16, "target_teleport_chance": 0.05, "lightTeleportChance": 0.01}; `lookat`={"searchRadius": 16.0, "setTarget": true, "look_cooldown": 5.0, "filters": {"other_with_families": "player", "other_without_armor": ["pumpkin"]}}
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=7]` **`random_stroll`**: `speed_multiplier`=1.0
  - `[Goal P=8]` **`look_at_player`**: `look_distance`=8.0, `probability`=8.0
  - `[Goal P=8]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Goal P=10]` **`enderman_leave_block`**: *(sin parámetros extra)*
  - `[Goal P=11]` **`enderman_take_block`**: *(sin parámetros extra)*
  - `[Target P=3]` **`hurt_by_target`**: *(sin parámetros extra)*
  - `[Target P=5]` **`nearest_attackable_target`**: `attack_interval`=10, entity_types=[target={"other_with_families": ["endermite"]}(max_dist=16)], `must_see`=True
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:enderman_calm`**: attrs: `movement`=0.3 | comps: `on_target_acquired`={"event": "minecraft:become_angry", "target": "self"}
  - **`minecraft:enderman_angry`**: attrs: `movement`=0.45 | comps: `angry`={"duration": 25, "calm_event": {"event": "minecraft:on_calm", "target": "self"}}
    - `[Goal P=2]` **`melee_attack`**: `speed_multiplier`=1.0, `track_target`=False
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:become_angry`, `minecraft:on_calm`
- **Mecánicas C++ verificadas**: `EnderMan::EnderMan` (`0x00b8ccd1`): lista blanca `mMayTake` (`0x1e94531`) de **14 bloques** (`Grass, Dirt, Sand, Gravel, YellowFlower, RedFlower, BrownMushroom, RedMushroom, TNT, Cactus, Clay, Pumpkin, Melon, Mycelium`). `lookat` (64m, mira a ojos → `angry`, ignorado si lleva calabaza). `hurt_when_wet` (daño en agua/lluvia + teletransporte). `teleport` (cubo `32×16×32`, `randomTeleportTime=30s`, `darkTeleportChance=0.01`, `lightTeleportChance=0.05`, esquiva proyectiles). `SPEED_MODIFIER_ATTACKING` (`0x1e94649`).

### 5.30 Silverfish (`silverfish.json`)
- **Identidad**: `EntityType::39 | Arthropod (`0x40b27`)` | Clase C++: `Silverfish` (`0x00b93d1d`) | Categoría: Hostil | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`
- **XP**: `Monster::getExperienceReward()` (`0x00b91e21`): `5`
- **Atributos base**: `health`=8 (max 8), `movement`=0.25, `attack`={"damage": 1}, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["silverfish", "monster"]}
- **Drops (`minecraft:loot`)**: **base** (`silverfish.json`): `silverfish.json` (no encontrado en entities/)
- **AI Goals (base)**:
  - `[Goal P=1]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=5]` **`silverfish_merge_with_stone`**: *(sin parámetros extra)*
  - `[Target P=1]` **`hurt_by_target`**: `alert_same_type`=True
  - `[Target P=2]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": ["player", "irongolem", "snowgolem"]}(max_dist=8,attack_interval=10)]
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:silverfish_calm`**: comps: `on_target_acquired`={"event": "minecraft:become_angry", "target": "self"}
  - **`minecraft:silverfish_angry`**: comps: `angry`={"duration": -1, "broadcastAnger": true, "broadcastRange": 20, "calm_event": {"event": "minecraft:on_calm", "target": "self"}}
    - `[Goal P=1]` **`silverfish_wake_up_friends`**: *(sin parámetros extra)*
    - `[Goal P=4]` **`melee_attack`**: `speed_multiplier`=1.0, `track_target`=True
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:become_angry`, `minecraft:on_calm`
- **Mecánicas C++ verificadas**: `SilverfishWakeUpFriendsGoal` (`0x00b9417d`): al ser herido despierta Monster Egg blocks en radio `±10×±5×±10`. `SilverfishMergeWithStoneGoal` (`0x00b942f9`): sin target, 10% por tick se funde en piedra/cobblestone/stonebrick adyacente convirtiéndola en `monster_egg`.

### 5.31 Endermite (`endermite.json`)
- **Identidad**: `EntityType::55 | Arthropod (`0x40b37`)` | Clase C++: `Endermite` (`0x00b8dff9`) | Categoría: Hostil | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`
- **XP**: `Endermite::getExperienceReward()` (`0x00b8e60d`): **`3` XP**
- **Atributos base**: `health`=8 (max 8), `movement`=0.25, `attack`={"damage": 2}, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["endermite", "arthropod", "monster"]}
- **Drops (`minecraft:loot`)**: Ninguno en JSON
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=3]` **`melee_attack`**: `speed_multiplier`=1, `track_target`=True
  - `[Goal P=6]` **`random_stroll`**: `speed_multiplier`=1
  - `[Goal P=7]` **`look_at_player`**: `look_distance`=6, `probability`=0.02
  - `[Goal P=7]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=5]` **`nearest_attackable_target`**: `within_radius`=8, entity_types=[target={"other_with_families": ["player", "enderman"]}(max_dist=8)]
- **Mecánicas C++ verificadas**: `Endermite::aiStep()` (`0x00b8e069`): contador de vida hasta **`2400` ticks (2 min)** tras lo cual despawnea automáticamente (salvo persistente/nombrado). Spawnea con 5% al usar Ender Pearl.

### 5.32 Witch (`witch.json`)
- **Identidad**: `EntityType::45 | Monster (`0x0b2d`)` | Clase C++: `Witch` (`0x00b96a49`) | Categoría: Hostil | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (`0x00b96aca`)
- **XP**: `Monster::getExperienceReward()` (`0x00b91e21`): `5`
- **Atributos base**: `health`=26 (max 26), `movement`=0.25, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["witch", "monster"]}
- **Drops (`minecraft:loot`)**: **base** (`witch.json`): Pool1(rolls=1–3): `minecraft:glowstone_dust`(w=1)[cnt=0..2,+loot(0..1)] / `minecraft:sugar`(w=1)[cnt=0..2,+loot(0..1)] / `minecraft:redstone`(w=1)[cnt=0..2,+loot(0..1)] / `minecraft:spider_eye`(w=1)[cnt=0..2,+loot(0..1)] / `minecraft:glass_bottle`(w=1)[cnt=0..2,+loot(0..1)] / `minecraft:gunpowder`(w=1)[cnt=0..2,+loot(0..1)] / `minecraft:stick`(w=2)[cnt=0..2,+loot(0..1)]
- **AI Goals (base)**:
  - `[Goal P=1]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=2]` **`random_stroll`**: `speed_multiplier`=1.0
  - `[Goal P=2]` **`ranged_attack`**: `speed_multiplier`=1.0, `attack_interval_min`=3, `attack_interval_max`=3, `attack_radius`=10.0
  - `[Goal P=3]` **`look_at_player`**: `look_distance`=8.0
  - `[Goal P=3]` **`random_look_around`**: `look_distance`=8.0
  - `[Target P=1]` **`hurt_by_target`**: *(sin parámetros extra)*
  - `[Target P=2]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": ["player", "irongolem", "snowgolem"]}(max_dist=10)], `must_reach`=True
- **Mecánicas C++ verificadas**: `Witch::getDamageAfterMagicAbsorb` (`0x00b97841`): inmune a sus propias pociones y **85% resistencia a daño mágico** (`* 0.15f`). `Witch::aiStep()` (`0x00b96b09`): bebe pociones (Water Breathing 15% si sumergida, Fire Resistance 15% si ardiendo, Healing 5% si HP < max, Swiftness 50% si target a > 11m); ralentización `SPEED_MODIFIER_DRINKING` (`0x1e94e51`) al beber. `Witch::performRangedAttack` (`0x00b978e9`): lanza Slowness I (si target > 8m y sin Slowness), Poison I (si target HP >= 8 y sin Poison), Weakness I (25% si target <= 3m y sin Weakness), sino Harming I (6 dmg).

### 5.33 Guardian (`guardian.json`)
- **Identidad**: `EntityType::49 | Monster (`0x0b31`)` | Clase C++: `Guardian` (`0x00b8f771`) | Categoría: Hostil Acuático | Estado repo: **FALTANTE**
- **Navegación**: **`WaterBoundPathNavigation(16.0f)`** (`0x00b8f8b2`, `0x00ae96e5`)
- **XP**: `Guardian::getExperienceReward()` (`0x00b909cd`): **`10` XP**
- **Atributos base**: `health`=30 (max 30), `movement`=0.5, `attack`={"damage": 6}, `follow_range`=16 (max 16), `breathable`={"breathesWater": true}, `type_family`={"family": ["guardian", "monster"]}
- **Drops (`minecraft:loot`)**: **base** (`guardian.json`): Pool1(rolls=1): `minecraft:prismarine_shard`(w=1)[cnt=0..2,+loot(0..1)] ; Pool2(rolls=1): `minecraft:fish`(w=2)[+loot(0..1)] / `minecraft:prismarine_crystals`(w=2)[+loot(0..1)] / `empty`(w=1) ; Pool3(rolls=1, killed_by_player; chance=0.025+looting*0.01): `loot_tables/gameplay/fishing/fish`(w=1)
- **Componentes / Interacción (base)**: `target_nearby_sensor`={"inside_range": 3.0, "outside_range": 4.0, "on_inside_range": {"event": "minecraft:target_too_close", "target": "self"}}
- **AI Goals (base)**:
  - `[Goal P=4]` **`guardian_attack`**: *(sin parámetros extra)*
  - `[Goal P=5]` **`move_towards_restriction`**: `speed_multiplier`=1.0, `control_flags`=["move", "look"]
  - `[Goal P=7]` **`random_stroll`**: `speed_multiplier`=1.0
  - `[Goal P=8]` **`look_at_player`**: `look_distance`=12.0, `probability`=0.01
  - `[Goal P=9]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": ["player", "squid"]}(max_dist=16)], `attack_interval_min`=1.0, `must_see`=True
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:guardian_aggressive`**: comps: `target_nearby_sensor`={"inside_range": 3.0, "outside_range": 4.0, "on_inside_range": {"event": "minecraft:target_too_close", "target": "self"}}
    - `[Goal P=4]` **`guardian_attack`**: *(sin parámetros extra)*
    - `[Target P=1]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": ["player", "squid"]}(max_dist=16)], `attack_interval_min`=1.0, `must_see`=True
  - **`minecraft:guardian_passive`**: comps: `timer`={"time": [1, 3], "looping": false, "time_down_event": {"event": "minecraft:target_far_enough", "target": "self"}}
    - `[Goal P=1]` **`avoid_mob_type`**: entity_types=[target={"other_with_families": "player"}(max_dist=8,walk_speed_multiplier=1,sprint_speed_multiplier=1)]
  - *Eventos*: `minecraft:target_too_close`, `minecraft:target_far_enough`
- **Mecánicas C++ verificadas**: `Guardian::ATTACK_TIME = 80`t (`0x1cbbd2c`), `FIRST_DAMAGE_TIME = 60`t (`0x1cbbd30`). `GuardianAttackGoal` (`0x00adc174`, `tick` `0x00adc311`): dispara láser tras 80t (`damage: 6` + daño mágico extra según dificultad). `Guardian::_hurt` (`0x00b90ae3`): **Espinas = 2 daño fijo** (`Thorns`) si `!getStatusFlag(MOVING 0x1d)`. `Guardian::aiStep` (`0x00b90011`): salta fuera del agua si queda en seco. Ataca jugadores y Squids.

### 5.34 Elder Guardian (`guardian_elder.json`)
- **Identidad**: `EntityType::50 | Monster (`0x0b32`)` | Clase C++: `Guardian (flag ELDER)` (`0x00b8f771`) | Categoría: Mini-Boss Acuático | Estado repo: **FALTANTE**
- **Navegación**: **`WaterBoundPathNavigation(16.0f)`** (clase `Guardian` + flag `ELDER` 28)
- **XP**: `Guardian::getExperienceReward()` (`0x00b909cd`): **`10` XP**
- **Atributos base**: `health`=80 (max 80), `movement`=0.3, `attack`={"damage": 8}, `follow_range`=16 (max 16), `breathable`={"breathesWater": true}, `type_family`={"family": ["guardian_elder", "monster"]}
- **Drops (`minecraft:loot`)**: **base** (`elder_guardian.json`): Pool1(rolls=1): `minecraft:prismarine_shard`(w=1)[cnt=0..2,+loot(0..1)] ; Pool2(rolls=1): `minecraft:fish`(w=3)[+loot(0..1)] / `minecraft:prismarine_crystals`(w=2)[+loot(0..1)] / `empty`(w=1) ; Pool3(rolls=1, killed_by_player): `minecraft:sponge`(w=1) ; Pool4(rolls=1, killed_by_player; chance=0.025+looting*0.01): `loot_tables/gameplay/fishing/fish`(w=1)
- **AI Goals (base)**:
  - `[Goal P=4]` **`guardian_attack`**: *(sin parámetros extra)*
  - `[Goal P=5]` **`move_towards_restriction`**: `speed_multiplier`=1.0, `control_flags`=["move", "look"]
  - `[Goal P=7]` **`random_stroll`**: `speed_multiplier`=0.5
  - `[Goal P=8]` **`look_at_player`**: `look_distance`=12.0, `probability`=0.01
  - `[Goal P=9]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": ["player", "squid"]}(max_dist=16)], `attack_interval_min`=1.0, `must_see`=True
- **Mecánicas C++ verificadas**: Clase `Guardian` con flag `ELDER (28)`. HP `80`, láser cada **`60` ticks** (`damage: 8`), espinas `2`. `Guardian::aiStep` (`0x00b90011`): cada **`1200` ticks (60s)** aplica **Mining Fatigue III (`amp=2`) por `6000` ticks (5 min)** a todos los jugadores en radio **50 bloques** (`distSqr < 2500.0f`).

### 5.35 Zombie Pigman (`zombie_pigman.json`)
- **Identidad**: `EntityType::36 | UndeadMob (`0x10b24`)` | Clase C++: `PigZombie` (`0x00b9209d`) | Categoría: Neutral (Nether) | Estado repo: Incompleto (`MobType::PigZombie`)
- **Navegación**: `PathNavigation(16.0f)`
- **XP**: `PigZombie::getExperienceReward()` (`0x00b920fd`): bebé `12`, adulto `5 + (1..2)*equipo`
- **Atributos base**: `health`=20 (max 20), `movement`=0.23 (max 0.5), `attack`={"damage": 5}, `burns_in_daylight`=False, `fire_immune`=True, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["zombie_pigman", "undead", "monster"]}, `equipment`={"table": "loot_tables/entities/zombie_pigman_gear.json"}
- **Drops (`minecraft:loot`)**: **base** (`zombie_pigman.json`): Pool1(rolls=1): `minecraft:rotten_flesh`(w=1)[cnt=0..1,+loot(0..1)] ; Pool2(rolls=1): `minecraft:gold_nugget`(w=1)[cnt=0..1,+loot(0..1)] ; Pool3(rolls=1, killed_by_player; chance=0.025+looting*0.01): `minecraft:gold_ingot`(w=1)
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=1]` **`break_door`**: *(sin parámetros extra)*
  - `[Goal P=2]` **`mount_pathing`**: `speed_multiplier`=1.25, `target_dist`=0, `track_target`=True
  - `[Goal P=3]` **`melee_attack`**: `speed_multiplier`=1, `track_target`=False
  - `[Goal P=4]` **`move_towards_restriction`**: *(sin parámetros extra)*
  - `[Goal P=7]` **`random_stroll`**: `speed_multiplier`=1.0
  - `[Goal P=8]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=9]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`hurt_by_target`**: *(sin parámetros extra)*
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:pig_zombie_baby`**: flags=[`is_baby`] | attrs: `scale`=0.5
  - **`minecraft:pig_zombie_adult`**: *(solo goals)*
  - **`minecraft:pig_zombie_angry`**: comps: `angry`={"duration": 25, "broadcastAnger": true, "broadcastRange": 20, "calm_event": {"event": "minecraft:on_calm", "target": "self"}}
  - **`minecraft:pig_zombie_calm`**: comps: `on_target_acquired`={"event": "minecraft:become_angry", "target": "self"}
  - *Eventos*: `minecraft:entity_transformed`, `minecraft:entity_spawned`, `minecraft:on_calm`, `minecraft:become_angry`
- **Mecánicas C++ verificadas**: `fire_immune`, `equipment` (`zombie_pigman_gear.json`: espada de oro). `PigZombie::_hurt` (`0x00b923d9`): alerta a otros PigZombies en AABB expandido (`grow(32,32,32)` / `angry` 25s `broadcastAnger=true`, radio 20 en JSON). Puede ser bebé (5%, velocidad 0.35).

### 5.36 Ghast (`ghast.json`)
- **Identidad**: `EntityType::41 | Monster (`0x0b29`)` | Clase C++: `Ghast` (`0x00b8e641`) | Categoría: Hostil (Nether) | Estado repo: **FALTANTE**
- **Navegación**: Vuelo libre (`Ghast` custom `newServerAiStep` / `flying_speed`), sin `PathNavigation` terrestre
- **XP**: `Ghast::getExperienceReward()` (`0x00b8ec9d`): `5 + (1..2)*equipo`
- **Atributos base**: `health`=10 (max 10), `follow_range`=64 (max 64), `fall_damage`=0.0, `fire_immune`=True, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["ghast", "monster"]}
- **Drops (`minecraft:loot`)**: **base** (`ghast.json`): Pool1(rolls=1): `minecraft:ghast_tear`(w=1)[cnt=0..1,+loot(0..1)] ; Pool2(rolls=1): `minecraft:gunpowder`(w=1)[cnt=0..2,+loot(0..1)]
- **Componentes / Interacción (base)**: `shooter`={"type": "largefireball", "def": "minecraft:fireball.large"}
- **AI Goals (base)**:
  - `[Goal P=0]` **`ranged_attack`**: `attack_radius`=64, `charge_shoot_trigger`=2, `charge_charged_trigger`=1
  - `[Target P=1]` **`hurt_by_target`**: *(sin parámetros extra)*
  - `[Target P=2]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": "player"}(max_dist=64)], `must_see`=True
- **Mecánicas C++ verificadas**: `fire_immune`, `ranged_attack` (`attack_radius=64`, dispara `LargeFireball` `power=1, causesFire=true`, reflejable al golpearla). `Ghast::checkSpawnRules` (`0x00b8f3a1`): `1/20` de probabilidad extra.

### 5.37 Blaze (`blaze.json`)
- **Identidad**: `EntityType::43 | Monster (`0x0b2b`)` | Clase C++: `Blaze` (`0x00b88cb1`) | Categoría: Hostil (Nether) | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)`, `setAvoidWater(true)` (`0x00b88ce0`) + flotación en `Blaze::aiStep` (`0x00b88fe1`)
- **XP**: `Blaze::getExperienceReward()` (`0x00b88fe1`): **`10` XP**
- **Atributos base**: `health`=20 (max 20), `movement`=0.23 (max 0.23), `attack`={"damage": 6}, `follow_range`=48 (max 48), `fall_damage`=0.0, `fire_immune`=True, `hurt_when_wet`=True, `type_family`={"family": ["blaze", "monster"]}
- **Drops (`minecraft:loot`)**: **base** (`blaze.json`): Pool1(rolls=1, killed_by_player): `minecraft:blaze_rod`(w=1)[cnt=0..1,+loot(0..1)]
- **Componentes / Interacción (base)**: `shooter`={"type": "smallfireball", "def": "minecraft:fireball.small"}
- **AI Goals (base)**:
  - `[Goal P=0]` **`ranged_attack`**: `attack_interval_min`=3, `attack_interval_max`=5, `charge_charged_trigger`=0.0, `charge_shoot_trigger`=4.0, `attack_radius`=16, `burst_shots`=3, `burst_interval`=0.3
  - `[Goal P=2]` **`melee_attack`**: `max_dist`=3, `speed_multiplier`=1, `random_stop_interval`=2.0, `track_target`=True
  - `[Goal P=3]` **`random_stroll`**: `speed_multiplier`=1.0
  - `[Goal P=4]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": "player"}(max_dist=48)]
- **Mecánicas C++ verificadas**: `fire_immune`, `hurt_when_wet` (daño en agua/lluvia), vulnerable a `Snowball` (3 daño). Ráfaga de 3 `SmallFireball` (`burst_shots=3`, `burst_interval=0.3s`, `charge_charged_trigger=0.0`, `charge_shoot_trigger=4.0`, `attack_interval_min=3.0, max=5.0`). `Blaze::isDarkEnoughToSpawn` (`0x00b88fef`) siempre `true` (ignora luz).

### 5.38 Magma Cube (LavaSlime) (`magmacube.json`)
- **Identidad**: `EntityType::42 | Monster (`0x0b2a`)` | Clase C++: `LavaSlime` (`0x00b9163d`) | Categoría: Hostil (Nether) | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)` + `SlimeMoveControl` + 4 `Slime*Goal`
- **XP**: `Slime::getExperienceReward()` (`0x00b961bf`): **`size`** (`4`, `2`, `1` XP)
- **Atributos base**: `fall_damage`=0.0, `burns_in_daylight`=False, `fire_immune`=True, `type_family`={"family": ["magmacube", "monster"]}
- **Drops (`minecraft:loot`)**: **minecraft:slime_large** (`magma_cube.json`): Pool1(rolls=1): `minecraft:magma_cream`(w=1)[cnt=0..1,+loot(0..1)] | **minecraft:slime_medium** (`magma_cube.json`): Pool1(rolls=1): `minecraft:magma_cream`(w=1)[cnt=0..1,+loot(0..1)]
- **AI Goals (base)**:
  - `[Goal P=1]` **`slime_float`**: *(sin parámetros extra)*
  - `[Goal P=3]` **`slime_attack`**: *(sin parámetros extra)*
  - `[Goal P=4]` **`slime_random_direction`**: *(sin parámetros extra)*
  - `[Goal P=5]` **`slime_keep_on_jumping`**: *(sin parámetros extra)*
  - `[Target P=2]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": "player"}(max_dist=16)]
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:slime_large`**: attrs: `health`=16 (max 16), `movement`=0.25, `attack`={"damage": 6}
  - **`minecraft:slime_medium`**: attrs: `health`=4 (max 4), `movement`=0.22, `attack`={"damage": 4}
  - **`minecraft:slime_small`**: attrs: `health`=1 (max 1), `movement`=0.2, `attack`={"damage": 2}
- **Mecánicas C++ verificadas**: Hereda de `Slime`. `fire_immune`, `fall_damage=0`, `LavaSlime::canDealDamage` (`0x00b91b5d`) siempre **`true`** (incluso tamaño 1 hace daño!). `LavaSlime::getArmorValue` (`0x00b918cf`) = **`size * 3`** (L=12, M=6, S=3). `LavaSlime::getJumpDelay` (`0x00b91b05`) = `4 × Slime::getJumpDelay()` (`40–116`t). Split 2–4 hijos igual que Slime.

### 5.39 Wither Skeleton (`wither.json`)
- **Identidad**: `EntityType::48 | SkeletonMonster (`0x110b30`)` | Clase C++: `Skeleton (type=1)` (`0x00b945c5`) | Categoría: Hostil (Nether) | Estado repo: **FALTANTE**
- **Navegación**: `PathNavigation(16.0f)` (hereda de `Skeleton`)
- **XP**: `HumanoidMonster::getExperienceReward()` (`0x00b91555`): `5 + (1..2)*equipo`
- **Atributos base**: `health`=20 (max 20), `movement`=0.25 (max 0.25), `attack`={"damage": 4, "effect_name": "wither", "effect_duration": 10}, `fire_immune`=True, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `scale`=1.2, `type_family`={"family": ["wither", "monster", "undead"]}, `equipment`={"table": "loot_tables/entities/wither_skeleton_gear.json"}
- **Drops (`minecraft:loot`)**: **base** (`wither_skeleton.json`): Pool1(rolls=1): `minecraft:coal`(w=1)[cnt=0..1,+loot(0..1)] ; Pool2(rolls=1): `minecraft:bone`(w=1)[cnt=0..2,+loot(0..1)] ; Pool3(rolls=1, killed_by_player; chance=0.025+looting*0.01): `minecraft:skull`(w=1)[aux=1]
- **AI Goals (base)**:
  - `[Goal P=0]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=4]` **`melee_attack`**: `target_dist`=1.2, `speed_multiplier`=1.25, `track_target`=True
  - `[Goal P=5]` **`random_stroll`**: `speed_multiplier`=1
  - `[Goal P=6]` **`look_at_player`**: `look_distance`=8
  - `[Goal P=6]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`hurt_by_target`**: *(sin parámetros extra)*
  - `[Target P=2]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": "player"}(max_dist=16)], `must_see`=True
- **Mecánicas C++ verificadas**: `fire_immune`, `scale=1.2`, `equipment` (`wither_skeleton_gear.json`: espada de piedra). Ataque melee `damage=4` + **Wither I por 10s (200t)** (`Skeleton::doHurtTarget` `0x00b94751` y JSON). Drops: `wither_skeleton.json` (2.5% + 1%/looting cráneo de Wither Skeleton).

### 5.40 Shulker (`shulker.json`)
- **Identidad**: `EntityType::54 | Monster (`0x0b36`)` | Clase C++: `Shulker` (`0x00b9255d`) | Categoría: Hostil (The End) | Estado repo: **FALTANTE**
- **Navegación**: Estático adherido a bloque (`ATTACH_FACE` key 65, `ATTACH_POS` key 66), sin movimiento terrestre
- **XP**: `Shulker::getExperienceReward()` (`0x00b93939`): **`5` XP**
- **Atributos base**: `health`=30 (max 30), `movement`=0.0 (max 0.0), `fire_immune`=True, `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["shulker", "monster"]}
- **Drops (`minecraft:loot`)**: Ninguno en JSON
- **Componentes / Interacción (base)**: `interact`=[{"on_interact": {"filters": {"other_with_item": "dye:0", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_black"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:8", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_gray"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:7", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_silver"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:15", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_white"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:12", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_light_blue"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:14", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_orange"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:1", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_red"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:4", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_blue"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:5", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_purple"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:13", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_magenta"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:9", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_pink"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:3", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_brown"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:11", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_yellow"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:10", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_lime"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:2", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_green"}, "use_item": "true"}, {"on_interact": {"filters": {"other_with_item": "dye:6", "other_with_families": "player", "player_with_instabuild": true}, "event": "minecraft:turn_cyan"}, "use_item": "true"}]; `shooter`={"type": "ShulkerBullet", "def": "minecraft:shulker_bullet"}; `peek`={"on_open": {"event": "minecraft:on_open"}, "on_close": {"event": "minecraft:on_close"}, "on_target_open": {"event": "minecraft:on_open"}}
- **AI Goals (base)**:
  - `[Goal P=0]` **`ranged_attack`**: `attack_interval_min`=1, `attack_interval_max`=3, `attack_radius`=15
  - `[Goal P=1]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
  - `[Goal P=8]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=2]` **`hurt_by_target`**: *(sin parámetros extra)*
  - `[Target P=3]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": ["player"]}(max_dist=16)]
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`minecraft:shulker_open`**: *(solo goals)*
  - **`minecraft:shulker_close`**: *(solo goals)*
  - **`minecraft:shulker_purple`**: attrs: `variant`=0
  - **`minecraft:shulker_black`**: attrs: `variant`=1
  - **`minecraft:shulker_blue`**: attrs: `variant`=2
  - **`minecraft:shulker_brown`**: attrs: `variant`=3
  - **`minecraft:shulker_cyan`**: attrs: `variant`=4
  - **`minecraft:shulker_gray`**: attrs: `variant`=5
  - **`minecraft:shulker_green`**: attrs: `variant`=6
  - **`minecraft:shulker_light_blue`**: attrs: `variant`=7
  - **`minecraft:shulker_lime`**: attrs: `variant`=8
  - **`minecraft:shulker_magenta`**: attrs: `variant`=9
  - **`minecraft:shulker_orange`**: attrs: `variant`=10
  - **`minecraft:shulker_pink`**: attrs: `variant`=11
  - **`minecraft:shulker_red`**: attrs: `variant`=12
  - **`minecraft:shulker_silver`**: attrs: `variant`=13
  - **`minecraft:shulker_white`**: attrs: `variant`=14
  - **`minecraft:shulker_yellow`**: attrs: `variant`=15
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:on_open`, `minecraft:on_close`, `minecraft:turn_purple`, `minecraft:turn_black`, `minecraft:turn_blue`, `minecraft:turn_brown`, `minecraft:turn_cyan`, `minecraft:turn_gray`, `minecraft:turn_green`, `minecraft:turn_light_blue`, `minecraft:turn_lime`, `minecraft:turn_magenta`, `minecraft:turn_orange`, `minecraft:turn_pink`, `minecraft:turn_red`, `minecraft:turn_silver`, `minecraft:turn_white`, `minecraft:turn_yellow`
- **Mecánicas C++ verificadas**: `fire_immune`, `mCollidableMob=true` (hitbox sólida 1×1 expandible según `PEEK_ID` key 64). Cerrado gana `COVERED_ARMOR_MODIFIER` (`0x1e94b31`, +20 armadura) e inmunidad a flechas (`Shulker::_hurt` `0x00b93701`). `Shulker::teleportSomewhere` (`0x00b93308`): hasta 5 intentos en cubo `±8` para re-adherirse (si HP < 50% con 25% prob. al ser herido, o si bloque soporte se rompe). `ShulkerPeekGoal` (`0x00ae40a5`) abre caparazón y `ranged_attack` dispara `ShulkerBullet` (4 dmg + **Levitation IX, 10s**).

### 5.41 Ender Dragon (`enderdragon.json`)
- **Identidad**: `EntityType::53 | Monster (`0x0b35`)` | Clase C++: `EnderDragon` (`0x00b896cd`) | Categoría: Boss (The End) | Estado repo: **FALTANTE**
- **Navegación**: Grafo de 24 nodos de vuelo en `EnderDragon::findPath` (`0x00b8c699`), `findClosestNode` (`0x00b8bcf1`), `aiStep` (`0x00b89c89`)
- **XP**: `EnderDragon::getExperienceReward` = `0`, pero **`EnderDragon::tickDeath()` (`0x00b8c459`)** genera **`12,000` XP** (primera muerte) o **`500` XP** (muertes posteriores) entre ticks 151 y 200
- **Atributos base**: `health`=200 (max 200), `movement`=0.3, `attack`={"damage": 3}, `knockback_resistance`=100 (max 100), `flying_speed`=0.6, `fall_damage`=0.0, `type_family`={"family": ["dragon"]}
- **Drops (`minecraft:loot`)**: Ninguno en JSON
- **Componentes / Interacción (base)**: `on_death`={"event": "minecraft:start_death", "target": "self"}; `on_start_landing`={"event": "minecraft:start_land", "target": "self"}; `on_start_takeoff`={"event": "minecraft:start_fly", "target": "self"}
- **Grupos de Componentes (`component_groups`) y Eventos (`events`)**:
  - **`dragon_sitting`**: *(solo goals)*
    - `[Goal P=0]` **`dragonlanding`**: *(sin parámetros extra)*
    - `[Goal P=1]` **`dragonflaming`**: *(sin parámetros extra)*
    - `[Goal P=2]` **`dragonscanning`**: *(sin parámetros extra)*
  - **`dragon_flying`**: comps: `shooter`={"type": "dragonfireball", "def": "minecraft:fireball.dragon"}
    - `[Goal P=0]` **`dragontakeoff`**: *(sin parámetros extra)*
    - `[Goal P=1]` **`dragonchargeplayer`**: *(sin parámetros extra)*
    - `[Goal P=2]` **`dragonstrafeplayer`**: *(sin parámetros extra)*
    - `[Goal P=3]` **`dragonholdingpattern`**: *(sin parámetros extra)*
  - **`dragon_death`**: *(solo goals)*
    - `[Goal P=0]` **`dragondeath`**: *(sin parámetros extra)*
  - *Eventos*: `minecraft:entity_spawned`, `minecraft:start_land`, `minecraft:start_fly`, `minecraft:start_death`
- **Mecánicas C++ verificadas**: 8 goals de máquina de estados (`dragonholdingpattern`, `dragonlanding`, `dragonscanning`, `dragonflaming`, `dragontakeoff`, `dragonchargeplayer`, `dragonstrafeplayer`, `dragondeath`). `EnderDragon::checkCrystals` (`0x00b8ae09`): se cura con cristal más cercano (`32m`); `onCrystalDestroyed` (`0x00b8c181`): recibe `10` daño si el cristal destruido la curaba. `SITTING_ALLOWED_DAMAGE_PERCENTAGE = 0.25f` (`0x1e342b4`): despega tras recibir 25% HP (50 dmg) posada. `DragonFlamingGoal`: `WARMUP=10t`, `ROAR=40t`, `FLAME=200t`, máx `4` ataques por posada (`0x1e3427c..88`). `DragonScanningGoal`: `IDLE=100t`, `ATTACK_RANGE=20m`, `CHARGE_RANGE=150m` (`0x1e3428c..94`). `DragonStrafePlayerGoal`: `FIREBALL_CHARGE_AMOUNT=5` (`0x1e34298`). `checkWalls` (`0x00b8b459`) destruye bloques excepto obsidiana/end stone/bedrock. Inmune a efectos (`canBeAffected=false` `0x00b8c0c9`).

### 5.42 Wither Boss (`wither_boss.json`)
- **Identidad**: `EntityType::52 | UndeadMob (`0x10b34`)` | Clase C++: `WitherBoss` (`0x00aff391`) | Categoría: Boss | Estado repo: **FALTANTE**
- **Navegación**: Vuelo libre (`canFly=true` `0x00b03a69`), `setCanFloat(true)` (`0x00aff7c2`), `WitherRandomAttackPosGoal` (`0x00ae8349`)
- **XP**: `WitherBoss::getExperienceReward()` (`0x00b03991`): **`50` XP**
- **Atributos base**: `health`=600 (max 600), `movement`=0.25 (max 0.25), `breathable`={"totalSupply": 15, "suffocateTime": 0}, `type_family`={"family": ["skeleton", "undead", "monster"]}
- **Drops (`minecraft:loot`)**: **base** (`wither_boss.json`): Pool1(rolls=1): `minecraft:netherStar`(w=1)
- **AI Goals (base)**:
  - `[Goal P=1]` **`float`**: *(sin parámetros extra)*
  - `[Goal P=3]` **`wither_random_attack_pos_goal`**: *(sin parámetros extra)*
  - `[Goal P=5]` **`look_at_target`**: *(sin parámetros extra)*
  - `[Goal P=5]` **`random_stroll`**: `speed_multiplier`=1
  - `[Goal P=6]` **`look_at_player`**: `look_distance`=8
  - `[Goal P=7]` **`random_look_around`**: *(sin parámetros extra)*
  - `[Target P=1]` **`wither_target_highest_damage`**: *(sin parámetros extra)*
  - `[Target P=2]` **`hurt_by_target`**: *(sin parámetros extra)*
  - `[Target P=3]` **`nearest_attackable_target`**: entity_types=[target={"other_with_families": "player"}(max_dist=70); target={"other_without_families": "undead"}(max_dist=70)], `must_see`=True
- **Mecánicas C++ verificadas**: `WitherBoss::reloadHardcoded` (`0x00aff6e9`): HP escala por dificultad (**300 Easy / 450 Normal / 600 Hard**, `MAX_HEALTH_CAP_UUID` `0x1e910d9`). `WitherBoss::getArmorValue` (`0x00b03883`): **4 armadura innata**. `makeInvulnerable` (`0x00aff9b1`): `200` ticks invulnerable al aparecer (key `INV=49`), luego explosión `power=7.0`. `TIME_BEFORE_MOVING = 120`t (`0x1cbbb88`). **Fase 1 (HP > 50%)**: vuela, 3 cabezas (`TARGET_A/B/C` keys 50..52), dispara `WitherSkull` (y skull azul peligrosa que destruye bloques). **Fase 2 (`changePhase` `0x00b01da9`, HP <= 50%)**: armadura Wither (`isPowered` inmune a flechas), explosión `power=7.0`, en Normal/Hard invoca **Wither Skeletons** (`addSkeleton`/`canSummonSkeleton`), embestida destructiva (`canDestroy` `0x00aff2a9`). `WitherBoss::die` (`0x00b03947`): animación muerte `200` ticks, suelta `wither_boss.json` (Nether Star). Inmune a efectos (`canBeAffected=false` `0x00b01d55`).

### 5.43 NPC (Education) (`npc.json`)
- **Identidad**: `EntityType::51 | Mob (`0x0133`)` | Clase C++: `Npc` (`0x00b995c1`) | Categoría: Especial | Estado repo: **FALTANTE**
- **Navegación**: Estático (`isPushable=false`, `knockback` no-op)
- **XP**: `0` XP
- **Atributos base**: `health`=20 (max 20), `movement`=0.5, `type_family`={"family": ["npc"]}
- **Drops (`minecraft:loot`)**: **base** (`empty.json`): `empty.json` (no encontrado en entities/)
- **Componentes / Interacción (base)**: `damage_sensor`=[{"cause": "all", "deals_damage": false}]; `npc`={}
- **AI Goals (base)**:
  - `[Goal P=0]` **`look_at_player`**: `look_distance`=6.0, `probability`=0.02
- **Mecánicas C++ verificadas**: Entidad educativa con `NpcComponent` (`0x00b1111d`), diálogos/URLs/skins, invulnerable a daño normal.

### 5.44 Agent (LearnToCodeMascot) (`learntocodemascot.json`)
- **Identidad**: `EntityType::56 | Mob (`0x0138`)` | Clase C++: `Agent` (`0x00ac06f1`) | Categoría: Especial | Estado repo: **FALTANTE**
- **Navegación**: Controlado por `AgentCommandExecutionGoal` (`0x00ac6bd8`)
- **XP**: `0` XP
- **Atributos base**: `movement`=0.25 (max 0.5), `scale`=1.0
- **Drops (`minecraft:loot`)**: Ninguno en JSON
- **Componentes / Interacción (base)**: `inventory`={"inventory_size": 27, "container_type": "container", "private": true}; `damage_sensor`=[{"cause": "all", "deals_damage": false}]; `turtle_command`={}
- **AI Goals (base)**:
  - `[Goal P=1]` **`execute_command`**: *(sin parámetros extra)*
  - `[Goal P=2]` **`look_at_entity`**: `look_distance`=6.0, `probability`=1.0, `angle_of_view_vertical`=135, `angle_of_view_horizontal`=170, `filters`={"other_with_families": "player", "other_is_owner": true}
- **Mecánicas C++ verificadas**: Agente educativo (`AgentCommandComponent`, `turtle_command`, inventario propio).

---

## 6. Detalles Marcados `[PENDIENTE]` para Desensamblado Fino Posterior
Los siguientes métodos largos fueron catalogados por símbolo, dirección, llamadas y constantes clave, pero su lógica interna rama-por-rama queda marcada como `[PENDIENTE]` en caso de necesitar replicar micro-detalles exactos:
1. **`EnderDragon::aiStep()` (`0x00b89c89`, `sz=0x1180`) y `DragonFlamingGoal::tick()` (`0x00acab11`, `sz=0x960`)**: `[PENDIENTE]` cinemática exacta de giro del cuello/cola y geometría de colocación de la nube `AreaEffectCloud`.
2. **`WitherBoss::newServerAiStep()` (`0x00b00cf9`, `sz=0xbf8`) y `WitherBoss::aiStep()` (`0x00affa19`, `sz=0xd44`)**: `[PENDIENTE]` umbrales exactos de invocación de Wither Skeletons en fase 2, temporizadores de disparo de cabezas laterales (`TARGET_B`/`TARGET_C`) y algoritmo exacto de dash destructivo.
3. **`Witch::aiStep()` (`0x00b96b09`, `sz=0xa2c`)**: `[PENDIENTE]` duración exacta de animación de bebida (26t estándar) y orden exacto de chequeo de pociones defensivas.
4. **`Villager` (`MakeLoveGoal` `0x00addff1`, `HarvestFarmBlockGoal` `0x00adc459`, `Village::tick`)**: `[PENDIENTE]` fórmula de población máxima por puerta (`0.35 * doors`) y cooldown de crianza.
5. **`MobSpawnUtils::spawnPolarBearHerd` (`0x00c60d11`, `sz=0x2fc`)**: `[PENDIENTE]` probabilidad exacta de cría vs adulto dentro de la manada.
6. **`GoalDefinition::_initMap()` (`0x00ad0d55`, `sz=0x6064`)**: `[PENDIENTE]` verificar si las claves `pickup_items` y `share_items` de `villager.json` son ignoradas en 1.0.2.1 (no aparecen en `.rodata` ni en `.dynsym` como clases `*Goal`).
