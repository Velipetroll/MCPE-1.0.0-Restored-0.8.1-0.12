# Auditoría Técnica de Gameplay — MCPE 1.0.0-Restored (Rama `retry`)

Auditoría exhaustiva de las 4 áreas de gameplay reportadas en pruebas reales, contrastada contra el código activo (`handheld/src-client/win/renderer.cpp`, `handheld/src/common/client/game/MobSystem.cpp`, `handheld/src/common/world/item/`, `handheld/src/common/world/level/block/`, `handheld/src/common/world/level/dimension/`, `handheld/src/common/world/entity/`) y el binario de referencia 1:1 `reference/1.0.2.1/libminecraftpe.so`.

---

## Diagnóstico Sistémico Común

Gran parte de los fallos en las áreas 1 y 2 comparten **4 causas raíz arquitectónicas** en `handheld/src-client/win/renderer.cpp` y `handheld/src/common/world/entity/player/Player.cpp`:

1. **Despacho monolítico estilo 0.8.1 en `renderer.cpp:5802-6765`**: el handler de click derecho (`GLFW_MOUSE_BUTTON_RIGHT`) usa una cadena `if / else if` hardcodeada en lugar de despachar a `Block::use(*c.mPlayer, hitPos)`, `ItemInstance::useOn(...)` y `ItemInstance::use(...)`. Como consecuencia, casi todos los ítems y bloques añadidos en Fase 2A/2B/2C tienen lógica implementada en `world/item/` y `world/level/block/` que **nunca se ejecuta**.
2. **`Player::getSelectedItem()` retorna siempre `nullptr`** (`handheld/src/common/world/entity/player/Player.cpp:2282-2285`). Todos los bloques que inspeccionan la mano del jugador en `Block::use()` (`CauldronBlock`, `FlowerPotBlock`, `ItemFrameBlock`, `EndPortalFrameBlock`, `TntBlock`, `TallGrass`, `VineBlock`, `TripWireBlock`, `IceBlock`, `LeafBlock`) fallan silenciosamente si se invocan sin enlazar el slot activo de `gGuiContext.inventorySlots[selectedHotbarSlot]` con `Player`.
3. **Raycast siempre ignora líquidos** (`renderer.cpp:5402`: `region.clip(rayStart, rayEnd, false, false, 32, false)`). Con `checkAgainstLiquid = false`, ningún ítem con `isLiquidClipItem()` (`BucketItem` vacío, `BottleItem`, `WaterLilyBlockItem`, `BoatItem`, `MonsterPlacerItem` acuáticos) puede apuntar a la superficie del agua o lava.
4. **Orden de prioridad roto entre bloques, comida y plantación** (`renderer.cpp:6073-6095` antes de `6429-6463`): sostener comida/poción/leche intercepta el click derecho antes de bloques no listados y antes de `SeedItemComponent::useOn` (ej.: click derecho con Zanahoria o Patata sobre tierra arada empieza a comerla en vez de plantarla).

---

## PRIORIDAD 1A — Élitros (`Elytra`): Boca Abajo + Planeo 1:1

### Bugs Encontrados

#### Bug E1 (CRÍTICO): Élitros renderizados boca abajo y desplazados en 3ª persona
- **Archivos / Líneas**:
  - `handheld/src-client/win/renderer.cpp:4308-4312` y `4326-4333` (`renderWorldSteve3D`)
  - `handheld/src/common/client/game/MobSystem.cpp:920-927` (`ElytraModelData`) y `5755-5793` (`MobManager::renderElytra`)
- **Causa raíz exacta** (verificada 1:1 contra `ElytraModel::ElytraModel()` `0x0112cd98` y `ElytraModel::render()` `0x0112ce7c` en `reference/1.0.2.1/libminecraftpe.so`):
  - En `renderWorldSteve3D` (`renderer.cpp:4309-4312`), la matriz MODELVIEW de Steve **ya aplica** la transformación completa de `MobRenderer::render`:
    ```cpp
    glTranslatef(c.mPos.x, c.mPos.y - c.mHeightOffset, c.mPos.z);
    glRotatef(180.0f - bodyYawMcpe, 0.0f, 1.0f, 0.0f);
    glScalef(-1.0f, -1.0f, 1.0f);
    glTranslatef(0.0f, (kPxScale * -24.0f) - 0.0078125f, 0.0f);
    ```
    En ese espacio de modelo, `Y=0` ya está en los hombros de Steve y `+Y` apunta **hacia abajo**.
  - Sin embargo, `renderer.cpp:4327-4331` vuelve a aplicar la inversión y traslación **una segunda vez**:
    ```cpp
    glPushMatrix();
    glScalef(-0.9375f, -0.9375f, 0.9375f);
    glTranslatef(0.0f, -24.0f * kPxScale, 0.0f);
    MobManager::renderElytra(steveModel.sneaking, false, bobTicks, lightShade, armorItem.isEnchanted());
    glPopMatrix();
    ```
  - Multiplicar `(-1, -1, 1) * (-0.9375, -0.9375, 0.9375)` da `(+0.9375, +0.9375, +0.9375)`: **invierte el eje Y de vuelta hacia arriba (boca abajo)**, espeja el eje X y traslada `-24*kPxScale` hacia abajo (hasta los pies de Steve), haciendo que las alas apunten hacia arriba invertidas desde la espalda baja.
  - En el binario 1.0.2.1 (`ElytraModel::render` `0x0112ce7c`), `ElytraModel` NO aplica ningún `scale(-1,-1,1)` ni `translate(0,-24*scale,0)`: únicamente hace `push()`, traslada `(0.0f, 0.0f, 0.125f)` (`0x3e000000`), y dibuja `mLeftWing` y `mRightWing` directamente en el espacio del modelo del jugador (`HumanoidModel`). `MobManager::renderElytra` (`MobSystem.cpp:5783`) ya tiene ese `glTranslatef(0.0f, 0.0f, 0.125f)` exacto.

#### Bug E2 (ALTO): Animación de `ElytraModel` hardcodeada (`gliding = false`) y sin interpolación 1:1
- **Archivos / Líneas**:
  - `renderer.cpp:4330` pasa `gliding = false` fijo.
  - `MobSystem.cpp:5755-5780` usa ángulos fijos para planeo (`zRot = -80°`) en vez de la interpolación física de `ElytraModel::prepareMobModel` (`0x0112cefc` en `libminecraftpe.so`).
- **Paridad 1:1 desensamblada de `ElytraModel::prepareMobModel` (`0x0112cefc..0x0112d0c4`)**:
  - Reposo (de pie): `xRot = +15°` (`0.2617994f`), `yRot = 0`, `zRot = -15°` (`-0.2617994f`), `yOff = 0.0f`.
  - Agachado (`sneaking`): `yOff = 3.0f`, `xRot = +40°` (`0.6981317f`), `yRot = +5°` (`0.0872665f`), `zRot = -45°` (`-0.785398f`).
  - Planeando (`isGliding()`):
    - Si `vel.y < 0`: `v = normalize(vel)`, `k = 1.0f - powf(-v.y, 1.5f)`; si no, `k = 1.0f`.
    - `targetX = k * 20° + (1 - k) * 15°` (radianes), `targetY = 0`, `targetZ = k * (-90°) + (1 - k) * (-15°)` (radianes).
    - Amortiguación exponencial por frame: `curRot += (targetRot - curRot) * 0.1f` (`0x3dcccccd`).
  - Ala izquierda (`leftWing`): `pos = (5.0f, yOff, 0.0f)`, `rot = (curX, curY, curZ)`.
  - Ala derecha (`rightWing`, mirrored): `pos = (-5.0f, yOff, 0.0f)`, `rot = (curX, -curY, -curZ)`.
  - Además, en 3ª persona cuando el jugador está planeando (`c.mIsGliding`), el cuerpo de Steve debe rotarse horizontalmente alineado con la dirección de vuelo (pitch + roll de planeo) igual que `PlayerRenderer::setupRotations` 1.0.2.1.

#### Bug E3 (ALTO): Mecánica completa de planeo de Élitros desactivada / comentada
- **Archivos / Líneas**:
  - `handheld/src/common/world/entity/player/Player.h:490-491`, `Player.cpp:153, 186, 1013-1023, 1568-1576, 1708-1710, 2765-2795` (todo comentado).
  - `handheld/src/common/world/entity/Mob.cpp:1101-1154` (`Mob::travel` rama `isGliding()`) y `2708-2733` (`Mob::updateGliding()`) — todo comentado.
  - `handheld/src-client/win/renderer.cpp:1140-1350` (`Camera::tick`): no existe estado `mIsGliding`, ni activación con Espacio en el aire, ni física aerodinámica, ni reducción de hitbox (`0.6 x 0.6`, `eyeHeight = 0.4f`), ni desgaste de durabilidad (1 punto/segundo hasta `damage == 431`), ni daño `FlyIntoWall` por colisión horizontal.
  - Tampoco existe quick-equip de `Elytra` / armaduras con click derecho en la mano (ver Bug U1).

### Especificación de Cambios — Prioridad 1A (`@integrador`)
1. **`renderer.cpp:4326-4333`**: eliminar `glScalef(-0.9375f, -0.9375f, 0.9375f);` y `glTranslatef(0.0f, -24.0f * kPxScale, 0.0f);`. Llamar directamente a `MobManager::renderElytra(steveModel.sneaking, c.mIsGliding, c.mPosDelta, bobTicks, lightShade, armorItem.isEnchanted())` dentro del frame ya invertido de Steve.
2. **`MobSystem.h/.cpp`**: actualizar firma de `renderElytra` para aceptar `const Vec3& vel` (o `gliding`) e implementar la interpolación `0.1f` + `k = 1 - powf(-v.y, 1.5f)` hacia `xRot=20°`, `zRot=-90°` de `ElytraModel::prepareMobModel`.
3. **`renderer.cpp` (`Camera`) + `Player.h/.cpp`**:
   - Añadir `bool mIsGliding = false; int mFallFlyTicks = 0;` a `Camera` (sincronizado con `EntityFlags::GLIDING` en `mPlayer`).
   - Activación (1:1 `LocalPlayer::aiStep`): al pulsar Espacio (`!prevJumpHeld && jumpHeld`) estando en el aire (`!mOnGround && !mIsFlying && mPosDelta.y < 0.0f && !isInWater() && !isInLava() && ridingMinecartId == 0 && ridingMobId == 0`) con `ArmorItem::isFlyEnabled(gGuiContext.armorSlots[1])`, activar `mIsGliding = true` y `mFallFlyTicks = 0`.
   - Desactivación: si `mOnGround || isInWater() || isInLava() || mIsFlying || !ArmorItem::isFlyEnabled(gGuiContext.armorSlots[1])`, poner `mIsGliding = false` y restaurar `mBB` (`1.8f`) y `mHeightOffset = 1.62f`.
   - Física exacta 1:1 en `runMobTravel` (copiar literal de `Mob.cpp:1101-1153`):
     - `if (mPosDelta.y > -0.5f) mFallDistance = 1.0f;`
     - `lookAngle = cameraFront`, `leanAngle = (-pitch) * DEGRAD`, `liftForce = cos^2(leanAngle) * min(1, len/0.4)`.
     - `mPosDelta.y += -0.08f + liftForce * 0.06f`, conversión caída->avance (`-0.1f * liftForce`), conversión avance->subida si `leanAngle < 0` (`* 0.04f`, `y += convert * 3.2f`), alineamiento horizontal (`* 0.1f`), drag `x *= 0.99f, y *= 0.98f, z *= 0.99f`, `move(mPosDelta)`.
     - Daño de choque horizontal (`FlyIntoWall`): si `mHorizontalCollision`, `dmg = (int)((moveHorLength - newMoveHorLength) * 10 - 3); if (dmg > 0) damagePlayer(...)`.
     - Desgaste (`Mob.cpp:2719-2722`): cada 20 ticks (`(mFallFlyTicks + 1) % 20 == 0`), en Survival incrementar daño de `gGuiContext.armorSlots[1]` en 1 (respetando `Unbreaking` y deteniéndose en `431` sin destruir el ítem, cambiando al ícono de élitro roto via `ArmorItem::getIcon`).
   - En `renderWorldSteve3D`: si `c.mIsGliding`, aplicar rotación horizontal de vuelo alrededor del eje del cuerpo (`glRotatef(acos(clamp(dot, -1, 1)), ...)` / pitch `+90° + pitch`) proporcional a `clamp((mFallFlyTicks + alpha)^2 / 100.0f, 0, 1)`.

---

## PRIORIDAD 1B — Portal del Nether, Portal del End y Cambio de Dimensión

### Estado Actual Verificado
- **Lo que SÍ existe y compila**:
  - `HellDimension` (`handheld/src/common/world/level/dimension/HellDimension.cpp`) + `HellRandomLevelSource` (generador del Nether 128 de alto, bedrock arriba y abajo, lava a Y=31, netherrack, soul sand, glowstone, fortresses).
  - `TheEndDimension` (`handheld/src/common/world/level/dimension/end/TheEndDimension.cpp`) + `TheEndRandomLevelSource` (isla principal, pilares de obsidiana, End Cities).
  - `Dimension::createNew(DimensionId::Nether / Overworld / TheEnd)` (`Dimension.cpp:98-109`) y `Level::createDimension(DimensionId)` (`Level.cpp:340-355`).
  - `DBChunkStorage` (`DBChunkStorage.cpp:50-62`) **ya persiste chunks separados por `DimensionId`** en LevelDB (`ChunkKey(pos, dimId)`).
  - `PortalBlock::trySpawnPortal` (`PortalBlock.cpp:202-224`) y `PortalShape` (`236-375`) funcionan al encender obsidiana con `FlintAndSteel`.

### Bugs Encontrados

#### Bug P1 (CRÍTICO): Entrar en `PortalBlock` no hace absolutamente nada
- **Archivos / Líneas**:
  - `handheld/src/common/world/level/block/PortalBlock.cpp:176-180` (`PortalBlock::entityInside` completamente comentado).
  - `handheld/src/common/world/entity/Entity.h:390-394, 796-804`, `Entity.cpp:3501-3530, 3649-3685` (`mPortalCooldown`, `mInsidePortalTime`, `handleInsidePortal`, `updateInsideBlock`, `changeDimension` comentados).
  - `handheld/src/common/world/entity/player/Player.cpp:2474-2480` (`getPortalCooldown() = 10 ticks`, `getPortalWaitTime() = mInvulnerable ? 0 : 80 ticks` comentados).
  - `handheld/src-client/win/renderer.cpp`: `Camera::tick()` nunca comprueba solapamiento de `mBB` con `Block::mPortal` ni lleva temporizador/cooldown ni efecto de pantalla morada ni cambia de dimensión.

#### Bug P2 (CRÍTICO): `PortalForcer` no existe en el proyecto
- **Archivos / Líneas**:
  - Referencias comentadas en `Level.h:58, 201, 522`, `Level.cpp:90, 148, 191, 244-245, 368-370, 462, 557`, `Dimension.cpp:28`, `PortalBlock.cpp:12, 64, 212, 219`.
- **Causa raíz**: sin `PortalForcer`, al cambiar de dimensión no hay búsqueda de portales existentes en radio de 128 bloques (`PORTAL_SEARCH_RADIUS = 128`), ni creación de un marco 4x5 de obsidiana + bloques `PortalBlock` en una ubicación segura (evitando lava/aire con plataforma 3x2 de obsidiana y hueco 3x3 de aire cuando no se halla suelo firme), ni registro de coordenadas de portales (`addPortalRecord` / `removePortalRecord`).

#### Bug P3 (CRÍTICO): `renderer.cpp` está acoplado a una única `Dimension` (`Overworld`) y destruiría al `Player` al cambiar
- **Archivos / Líneas**:
  - `renderer.cpp:4865`: `commandContext.dim = &level->createDimension(Overworld);`
  - `renderer.cpp:474-490`: `Camera::setWorld(level, dim)` hace `mPlayer.reset()` y crea un `Player` nuevo (borrando vida, hambre, XP, efectos, cooldowns). No existe `Camera::setDimension(Dimension* dim)` que conserve `mPlayer` y solo actualice `mRegion = &dim->getBlockSourceDEPRECATEDUSEPLAYERREGIONINSTEAD()` y `mPlayer->setRegion(*mRegion)`.
  - `renderer.cpp:4815-4835` / `4884-4890`: al cambiar de dimensión hay que vaciar/limpiar `rc` (RenderChunks), `loadedChunkSet`, `litChunks`, `lastUnloadCamChunkPos`, `mobManager`, `worldItems`, `xpOrbs`, `PaintingSystem`, `MinecartSystem`, `sFallingBlocks`, `ProjectileTntSystem`, y recrear `chunkBuilder` + `asyncBuilderPool` apuntando al `ChunkSource` de la nueva `Dimension`, además de activar `gGuiContext.loadingChunks = true` mientras se cargan los chunks alrededor del destino.

#### Bug P4 (ALTO): Cielo, niebla y lightmap hardcodeados al Overworld (el Nether se vería azul o totalmente negro)
- **Archivos / Líneas**:
  - `renderer.cpp:3025-3115` (`computeSkyInfo`, `updateLightmapTexture`), `5162-5171`, `8459-8495` (`fogCol`, `renderSkyAndCelestials`).
- **Causa raíz**:
  - `computeSkyInfo` nunca consulta `commandContext.dim->getId()` / `showSky()` / `getFogColor()` / `getFogDistanceScale()`.
  - En el Nether (`DimensionId::Nether`), la luz de cielo (`sky`) es `0` en todos los bloques. En `updateLightmapTexture` (`renderer.cpp:3071-3085`), si `block == 0 && sky == 0`, sin el `ambientLight = 0.10f` de `HellDimension::updateLightRamp()` (`HellDimension.cpp:32-40`), las cuevas del Nether quedarían casi negras. Además, la niebla debe ser rojo oscuro `(0.2f, 0.03f, 0.03f)` con escala `0.4f` y sin cielo/sol/nubes (`!dim->showSky()`).
  - En El End (`DimensionId::TheEnd`), `!dim->showSky()`, fondo morado/negro oscuro `(0.09f, 0.06f, 0.13f)` y sin sol/luna/nubes.

#### Bug P5 (ALTO): `WorldPersistence` no guarda ni restaura `DimensionId` del jugador
- **Archivos / Líneas**:
  - `handheld/src/common/client/gui/WorldPersistence.h:7-42`, `WorldPersistence.cpp:110-300`, `renderer.cpp:4733-4750` y `4849-4895`.
- **Causa raíz**: `WorldMetadata` guarda `playerX/Y/Z/Yaw/Pitch`, pero NO `playerDimension` (`int`, default `0` = Overworld). Si el jugador sale del mundo estando en el Nether y vuelve a entrar, reaparecería en el Overworld en las coordenadas 1/8 del Nether (frecuentemente enterrado en piedra).

#### Bug P6 (MEDIO): Portal del End (`EndPortalFrameBlock` + `EndPortalBlock`) no funcional
- **Archivos / Líneas**:
  - `EndPortalFrameBlock.cpp:63-67`: bug en `addAABBs` — el AABB del ojo (`shape.set(5/16, 13/16, 5/16, 11/16, 1, 11/16)`) **olvida `.move(Vec3(pos))`** (se añade en coordenadas de origen `(0,0,0)` en vez de `pos`).
  - `EndPortalFrameBlock.cpp:105-125`: `EndPortalFrameBlock::use` nunca se invoca desde `renderer.cpp`, tiene `player.useItem(*instance)` comentado en línea 120 (no consume el Ojo de Ender), y depende de `Player::getSelectedItem()` (que devuelve `nullptr`).
  - `renderer.cpp:6653-6710`: `Block::mEndPortalFrame` no está en la tabla de orientación de colocación, así que al colocarlo en Creativo siempre queda mirando a `dir = 0` (impidiendo formar un marco válido porque `EndPortalShape` exige las 4 direcciones apuntando hacia dentro).
  - `EndPortalBlock.cpp:47-62, 86-101`: `entityInside` y `onFallOn` comentados; entrar en el portal del End no transporta a `DimensionId::TheEnd` (ni crea la plataforma de obsidiana `5x5` en `(100, 48, 0)` con el jugador en `(100.5, 49, 0.5)` como en MCPE 1.0.2.1 `TheEndDimension`, ni devuelve al spawn del Overworld al volver a entrar en un `EndPortalBlock` en El End).
  - `renderer.cpp:6115, 6164, 6201, 6298, 6557`: límites de altura `y < 128` hardcodeados en vez de `dim->getHeight()` (en Overworld/End es 256, en Nether 128).
  - `renderer.cpp:6297-6313` (FlintAndSteel): si un portal del Nether cruza frontera de chunk, `updateLightingAndRebuildChunks(region, placePos, ...)` solo reconstruye el chunk de `placePos` y no los chunks adyacentes donde `PortalShape::createPortalBlocks()` colocó bloques de portal.

### Especificación de Cambios — Prioridad 1B (`@integrador`)
1. **Crear `handheld/src/common/world/level/PortalForcer.h` y `.cpp`** (y añadir a `handheld/src/CMakeLists.txt`), paridad 1:1 con `PortalForcer` en `libminecraftpe.so`:
   - Constantes: `PORTAL_SEARCH_RADIUS = 128`, `PORTAL_CREATION_RADIUS = 16`.
   - `findPortal(BlockSource& region, DimensionId dimId, const BlockPos& targetPos, int radius, BlockPos& outPos)`: busca en registros guardados primero y, si no, escanea bloques `Block::mPortal` en el radio buscando el más cercano por distancia euclidiana al cuadrado.
   - `createPortal(BlockSource& region, const BlockPos& targetPos, DimensionId dimId)`:
     - Rango Y seguro: Nether `[10..118]` (`maxHeight - 10`), Overworld `[10..dimHeight-10]`.
     - Busca en espiral/caja `[-16..+16]` un espacio sólido de `4x5x3` (primera pasada: 3 bloques de profundidad libres; segunda pasada: 1 bloque de profundidad libre). Si no encuentra sitio (sobre océano de lava o aire), usa `clamp(targetY, 70, maxHeight-10)` y construye una **plataforma de obsidiana `4x3`** con aire `4x3x3` encima para que el jugador no caiga en lava.
     - Construye marco de obsidiana `4x5` y rellena los `2x3` interiores con `Block::mPortal` (`axis = AXIS_X` o `AXIS_Z`).
   - `createEndSpawnPlatform(BlockSource& region)`: crea plataforma `5x5` de obsidiana en `Y=48` centrada en `(100, 48, 0)` con 3 bloques de aire encima (`Y=49..51`) y posiciona al jugador en `(100.5, 49.05, 0.5)`.
2. **Habilitar `Camera::setDimension(Dimension* dim)` y `switchDimension(DimensionId toDim, bool viaEndPortal)` en `renderer.cpp`**:
   - Guardar chunks sucios de la dimensión saliente (`fromDim->getChunkSource().saveLiveChunk(...)` / flush).
   - Obtener/crear destino: `Dimension* toDimPtr = &commandContext.level->createDimension(toDim)`.
   - Calcular posición destino:
     - Nether <-> Overworld: `Vec3 translated = toDimPtr->translatePosAcrossDimension(feetPos, fromId)` (Overworld->Nether divide X/Z por 8; Nether->Overworld multiplica X/Z por 8; clamp a `[-MAX_LEVEL_SIZE+128, MAX_LEVEL_SIZE-128]`).
     - Overworld -> TheEnd: `(100.5f, 49.05f, 0.5f)`.
     - TheEnd -> Overworld: cama del jugador (`bedSpawnX/Y/Z`) o `spawnAtSurface()`.
   - Limpiar estado visual/entidades de la dimensión anterior (`rc`, `loadedChunkSet`, `litChunks`, `lastUnloadCamChunkPos`, `mobManager.clear()`, `worldItems.clear()`, `xpOrbs.clear()`, `PaintingSystem::clear()`, `MinecartSystem::clear()`, `sFallingBlocks.clear()`, `ProjectileTntSystem::clear()`).
   - Asignar `commandContext.dim = toDimPtr`, llamar `c.setDimension(toDimPtr)` (preservando `mPlayer` intacto), recrear `chunkBuilder` y `asyncBuilderPool` sobre `toDimPtr->getChunkSource()`.
   - Cargar síncronamente los chunks en radio 2 alrededor del `ChunkPos(translated)` (p.ej. `5x5` chunks), ejecutar `PortalForcer::findPortal` -> si no existe, `PortalForcer::createPortal` (o `createEndSpawnPlatform` para TheEnd), teletransportar `c.teleportTo(portalExitX, portalExitY + c.mHeightOffset, portalExitZ)`, poner `c.mPortalCooldown = 20` (se mantiene reiniciado mientras siga tocando bloques de portal, 1:1 `Entity.cpp:3504-3506` para evitar bucle infinito de re-teletransporte!), y activar `gGuiContext.loadingChunks = true` + sonido `portal.travel`.
3. **Detección de portal en `Camera::tick()` (`renderer.cpp`)**:
   - Comprobar si algún bloque dentro de `mBB` (contraído `0.001f`) es `Block::mPortal` o `Block::mEndPortal`.
   - **`Block::mPortal`**:
     - Si `mPortalCooldown > 0`: mantener `mPortalCooldown = 10` (no teleportar hasta salir completamente del portal y esperar 10 ticks).
     - Si `mPortalCooldown == 0`: incrementar `mInsidePortalTime++`; reproducir `portal.trigger` al iniciar; `waitTime = gGuiContext.isCreative ? 1 : 80` (4 s en Survival, inmediato en Creative, 1:1 `Player.cpp:2478-2480`). Al llegar a `waitTime`, disparar `pendingDimensionSwitch = (curDim == Overworld ? Nether : Overworld)`.
     - Renderizar tinte/overlay morado suave en pantalla proporcional a `mInsidePortalTime / 80.0f` cuando `mInsidePortalTime > 0`.
     - Fuera del portal: `mInsidePortalTime = std::max(0, mInsidePortalTime - 4); if (mPortalCooldown > 0) --mPortalCooldown;`.
   - **`Block::mEndPortal`**: cambio inmediato (`pendingDimensionSwitch = (curDim == TheEnd ? Overworld : TheEnd)` con `viaEndPortal = true`) si `mPortalCooldown == 0`.
4. **Cielo/Niebla/Lightmap por dimensión (`renderer.cpp`)**:
   - Pasar `DimensionId` a `computeSkyInfo` y `updateLightmapTexture`:
     - `Nether`: `showSky = false`, `fogColor = (0.20f, 0.03f, 0.03f)`, `fogEnd *= 0.4f`, `ambientLight = 0.10f` en la curva de luz (`HellDimension::updateLightRamp`).
     - `TheEnd`: `showSky = false`, `fogColor = (0.09f, 0.06f, 0.13f)`, `fogEnd *= 0.4f`, `ambientLight = 0.06f`.
   - Omitir `renderSkyAndCelestials` cuando `!commandContext.dim->showSky()`.
5. **Persistencia (`WorldPersistence.h/.cpp`, `renderer.cpp`)**: añadir `int playerDimension = 0;` a `WorldMetadata` (guardar/cargar `"playerDimension"` y pasar `static_cast<DimensionId>(meta.playerDimension)` a `level->createDimension(...)` al abrir el mundo).
6. **Fixes End Portal Frame & Bed en Nether/End**:
   - `EndPortalFrameBlock.cpp:66`: añadir `.move(Vec3(pos))` al AABB del ojo.
   - `EndPortalFrameBlock.cpp:120`: descomentar consumo de `EyeOfEnder` (`player.useItem(*instance)`) y usar `Block::UPDATE_ALL`.
   - `renderer.cpp`: orientar `Block::mEndPortalFrame` al colocar (`BlockState::Direction` = `mcDir`), usar `dim->getHeight()` en lugar de `128`, y en `openInteractiveBlockScreen` para `Block::mBed`, si `!region.getDimension().mayRespawn()` (Nether o End), explotar la cama (radio 5.0, con fuego) igual que MCPE 1.0.2.1 `BedBlock::use`.

---

## PRIORIDAD 2 — Click Derecho en el Aire (`Item::use`)

### Inventario Completo de Bugs en `Item::use`

| # | Ítem(s) | Archivo / Líneas Actuales | Qué falla hoy | Causa raíz exacta |
|---|---|---|---|---|
| **U1** | **Armaduras (Casco/Peto/Pantalón/Botas) y `Elytra`** | `ArmorItem.cpp` (sin `use()`), `renderer.cpp:5802-6765` | Click derecho con cualquier armadura o Elytra en la mano no hace nada. | `ArmorItem` no implementa `use()`, ni `renderer.cpp` equipa/intercambia `gGuiContext.armorSlots[slot]` al hacer click derecho con `ArmorItem`. |
| **U2** | **`MilkBucket`** (`Item::mBucket`, `aux == 1`) | `renderer.cpp:6073-6083`, `BucketItem.cpp:36-54` | En Creativo no hace nada; en Supervivencia se bebe instantáneamente sin animación de 32 ticks ni sonido continuo, y se activa antes que bloques interactivos no listados. | `renderer.cpp:6073-6083` hardcodea consumo instantáneo con `!gGuiContext.isCreative` en vez de delegar a `BucketItem::use` (32 ticks `UseAnimation::Drink`) + `BucketItem::useTimeDepleted` (que ya existen en `BucketItem.cpp:36-54`!). |
| **U3** | **`EnderEyeItem`** (`Item::mEnderEye`) | `EnderEyeItem.cpp:1-15` (vacío), `renderer.cpp:6467-6517` | Click derecho en el aire no lanza el Ojo de Ender hacia la Stronghold. | `EnderEyeItem` no implementa `use()` y no está en la lista de proyectiles lanzables de `renderer.cpp`. |
| **U4** | **`FishingRodItem`** (`Item::mFishingRod`) | `FishingRodItem.cpp:1-25` (sin `use()`), `renderer.cpp` | Click derecho no lanza ni recoge anzuelo, ni pesca ni atrae mobs. | No existe `FishingHook` en `ProjectileTntSystem` ni `FishingRodItem::use()`. |
| **U5** | **`EmptyMapItem`** (`Item::mEmptyMap`) | `EmptyMapItem.cpp:1-13` (vacío) | Click derecho no crea un `FilledMap` (`Item::mFilledMap`). | `EmptyMapItem` no implementa `use()` ni `renderer.cpp` lo convierte en `Item::mFilledMap` (aux nuevo / consumo de 1 unidad). |
| **U6** | **`CarrotOnAStickItem`** (`Item::mCarrotOnAStick`) | `CarrotOnAStickItem.cpp:1-22` (sin `use()`), `MobSystem.cpp:3648` | Montando un cerdo ensillado, el click derecho no da el impulso de velocidad ni desgasta la caña (+7 daño, al romperse devuelve `FishingRod`). | Solo existe la detección pasiva de seguimiento en `MobSystem.cpp:3648`; falta el boost al hacer click derecho mientras `c.ridingMobId != 0` y es `MobType::Pig`. |
| **U7** | **`BowItem` + Tipped Arrows + Encantamientos** | `renderer.cpp:5738-5799` | 1) Las **Tipped Arrows** (`Item::mArrow`, `auxValue > 0`) se disparan como flechas normales sin efecto de poción ni partículas.<br>2) Ignora `Power`, `Punch`, `Flame`, `Infinity`, `Unbreaking` en el arco. | `renderer.cpp:5781` llama `spawnArrow(..., dmg, true)` descartando `aSlot.getAuxValue()` (potionId = `auxValue - 1`) y no lee encantamientos de `held`. |
| **U8** | **`Potion`, `ChorusFruit`, `Food` — prioridad invertida** | `renderer.cpp:6085-6095, 6766-6785` | 1) Con Zanahoria/Patata en mano y hambre, click derecho sobre tierra arada **empieza a comer en vez de plantar**.<br>2) Con cualquier comida/poción, click derecho sobre bloques interactivos (Botón, Repetidor, Comparador, NoteBlock, Cauldron, etc.) come/bebe en vez de usar el bloque.<br>3) `mOnCompleteUsingItem` (`renderer.cpp:587`) reemplaza el slot completo por `completedItem`, lo que en `PotionItem` con stacks o `MushroomStew`/`Soup` debe verificar `stackSize <= 0`. | La sección de comer/beber (`6085-6095`) se ejecuta **antes** de `Item::useOn` (`6292-6464`) y antes de los bloques no listados en `5940-6070`. En MCPE 1.0.2.1 el orden estricto es: **1) Entidad/Mob -> 2) `Block::use` (si `!sneaking`) -> 3) `Item::useOn` (si hay bloque) -> 4) `Item::use` (aire / consumibles / lanzables / armadura)**. |
| **U9** | **`LingeringPotion` nube persistente** | `renderer.cpp:7650-7715` | `LingeringPotion` se lanza pero al impactar actúa igual que una `SplashPotion` instantánea sin crear `AreaEffectCloud` (nube persistente de 30s con radio decreciente 3.0 -> 0.5). | `renderer.cpp:7650-7651` agrupa `case SplashPotion:` y `case LingeringPotion:` con el mismo código instantáneo. |
| **U10** | **`Item::mSnowBall`, `mEgg`, `mEnderpearl`, `mSplash_potion`, `mLingering_potion`, `mExperiencePotionItem`** | `renderer.cpp:6467-6517` vs `world/item/*.cpp` | Funcionan en `renderer.cpp` (con click derecho), PERO si el jugador apunta a un bloque interactivo no listado (ej. Botón/Repetidor) **lanza el proyectil en vez de accionar el bloque**; además `SplashPotion`/`LingeringPotion` en `7673-7715` conviene verificar que aplican efectos tanto a jugador como a mobs (incl. `Weakness` en `ZombieVillager` para curarlo!). | Falta mover todos los lanzables DESPUÉS del despacho completo de `Block::use` e `Item::useOn`, y verificar que `SplashPotion` de Debilidad ponga `mob.hasWeakness = true` en `WorldMobEntity` (revisar `renderer.cpp:7680-7740`). |

### Especificación de Cambios — Prioridad 2 (`@integrador`)
1. **Reordenar el pipeline de click derecho en `renderer.cpp:5802-6785`** al orden exacto 1:1 de MCPE 1.0.2.1 (`GameMode::useItemOn` -> `GameMode::useItem`):
   - **Paso 1**: Montar/desmontar `Minecart` o interactuar con `Mob` (`mobInFront` — incluye Creeper+mechero, NameTag, doma, alimentación, etc.).
   - **Paso 2**: Si `hasTargetHit && !c.isSneaking()`: intentar `Block::use` (bloques interactivos + pantallas GUI + bloques de redstone/entidades). Si devuelve `true`, reconstruir chunks afectados, swing y **terminar (`handledRightClick = true`)**.
   - **Paso 3**: Si `!handledRightClick && hasTargetHit && !held.isNull()`: intentar `Item::useOn` (incl. `BlockPlanterItem`, `SeedItemComponent` para Zanahoria/Patata/Semillas/NetherWart, `SpawnEgg`, `FlintAndSteel`, `FireCharge`, `Hoe`, `Shovel`, `Bucket`, `Bottle`, `BoneMeal`/Tintes, `Door`, `Bed`, `Sign`, `Painting`, `Skull`, `Boat`, `Minecart`, `EndCrystal`, `BlockItem`).
   - **Paso 4**: Si `!handledRightClick && !held.isNull()`: intentar `Item::use` en el aire:
     - **Quick-equip de `ArmorItem` / `Elytra`**: si `const ArmorItem* arm = dynamic_cast<const ArmorItem*>(held.getItem())`, equipar en `gGuiContext.armorSlots[enum_cast(arm->mSlot)]` (intercambiando si ya había algo equipado), sonido `armor.equip_*` y swing.
     - **Consumibles (`UseAnimation::Eat` / `Drink`)**: comida (`isFood()`), `ChorusFruit`, `Potion`, y **`MilkBucket`** (`BucketItem` con `aux == 1` usando `held.use(*c.mPlayer)` con 32 ticks tanto en Survival como Creative; en `BucketItem::useTimeDepleted` limpiar efectos y, si `!isCreative`, dejar cubeta vacía).
     - **Proyectiles lanzables**: `Snowball`, `Egg`, `EnderPearl` (con cooldown 20 ticks), `SplashPotion`, `LingeringPotion` (con nube persistente `AreaEffectCloud` en `ProjectileTntSystem`), `ExperiencePotionItem`, y **`EnderEyeItem`** (nuevo `ThrownType::EyeOfEnder` que vuela hacia la dirección de la stronghold más cercana o hacia adelante-arriba ~12 bloques durante 4s y luego cae como ítem o se rompe con 20% prob.).
     - **`FishingRodItem`**: añadir estado `FishingHook` (1 por jugador) en `ProjectileTntSystem` (lanzar flotador con física de agua + línea 3D al jugador, picada aleatoria 5-30s con burbujas, al volver a hacer click derecho recoger y dar pescado/tesoro/basura o jalar mob enganchado, desgastando caña).
     - **`CarrotOnAStickItem`**: si `c.ridingMobId != 0` y el mob montado es `MobType::Pig`, activar boost de velocidad 7s y aplicar +7 de daño (al llegar a `> 25`, reemplazar por `Item::mFishingRod`).
     - **`EmptyMapItem`**: convertir 1 `EmptyMap` en 1 `Item::mFilledMap` (aux nuevo) en el inventario + swing.
2. **Tipped Arrows y Encantamientos de Arco (`renderer.cpp:5738-5799` y `ProjectileTntSystem`)**:
   - Añadir `int potionAux = 0; int punchLevel = 0; bool flaming = false;` a `ArrowEntity` en `ProjectileTntSystem`.
   - En `findArrowSlot`, capturar `aSlot.getAuxValue()` (si `> 0`, `potionAux = aSlot.getAuxValue()`), leer `Power`/`Punch`/`Flame`/`Infinity`/`Unbreaking` del arco `held`, no consumir flechas normales con `Infinity`, y al impactar mob/jugador aplicar el efecto de `Potion::getPotion(potionAux - 1)` (con duración `×0.125f` 1:1 MCPE 1.0.2.1) y partículas de color en vuelo.

---

## PRIORIDAD 3 — Click Derecho sobre Bloques, BlockEntities y Mobs (`Block::use` / `Item::useOn` / `MobSystem`)

### Prerrequisitos Fundamentales (ANTES de tocar bloques/ítems individuales)

1. **Fix `Player::getSelectedItem()` (`Player.h/.cpp` + `renderer.cpp`)**:
   - Añadir `ItemInstance* mSelectedItemOverride = nullptr;` en `Player` (o setter `setSelectedItemPtr(ItemInstance* ptr)`).
   - En `Player::getSelectedItem()` (`Player.cpp:2282-2285`), devolver `mSelectedItemOverride` (si es no-nulo y `!isNull() && getStackSize() > 0`).
   - En `renderer.cpp`, antes de cada tick/click derecho/izquierdo, llamar `c.mPlayer->setSelectedItemPtr(&held)`. Así TODOS los `Block::use()` y `Block::playerDestroy()` (`CauldronBlock`, `FlowerPotBlock`, `ItemFrameBlock`, `EndPortalFrameBlock`, `TntBlock`, `TallGrass`, `VineBlock`, `TripWireBlock`, `IceBlock`, `LeafBlock`) ven y modifican el ítem real en la mano del jugador.
2. **Fix Raycast de Líquidos (`renderer.cpp:5402`)**:
   - Calcular `bool clipLiquids = !held.isNull() && held.getItem() && held.getItem()->isLiquidClipItem(held.getAuxValue());` (asegurando que `BucketItem` con `aux == 0`, `BottleItem`, `WaterLilyBlockItem`, `BoatItem` y `MonsterPlacerItem` acuáticos devuelvan `true` en `isLiquidClipItem`).
   - Para el uso de esos ítems (click derecho), hacer un `HitResult liquidHit = region.clip(rayStart, rayEnd, true, false, 32, false);` y usarlo cuando el ítem tenga `isLiquidClipItem(held.getAuxValue())`.
3. **Capturar cambios de bloques tras `Block::use` / `Item::useOn`**:
   - Conectar un `BlockSourceListener` temporal (o reutilizar `sWorldTickChangedBlocks`) durante la llamada a `Block::use` / `Item::useOn` para llamar `updateLightingAndRebuildChunks` sobre **todos** los `BlockPos` modificados (arregla portales multi-chunk, puertas de 2 bloques, camas, `EndPortalFrame` + 9 bloques `EndPortal`, `DragonEgg` destino + origen, `DaylightDetector`, `Repeater`/`Comparator`, etc.).
4. **Conectar eventos de sonido locales en `Level::broadcastLevelEvent` / `BlockSource::fireBlockEvent` (`renderer.cpp` / `Level.cpp`)**:
   - `Level::broadcastLevelEvent` (`Level.cpp:1309-1321`) está comentado (no hace nada en singleplayer!). Como consecuencia, `ButtonBlock`, `ComparatorBlock`, `FireChargeItem`, `ItemFrameBlock`, `CauldronBlock`, `NoteBlock::triggerEvent` (`NoteBlock.cpp:103-107`) no emiten sonido al ejecutarse.
   - Registrar un `LevelListener` (o callback estático en `Level` igual que `Level::setParticleCallback`) que reenvíe `LevelEvent::ActivateBlock`, `SoundClick`, `SoundGhastFireball`, `SoundItemFrameAddItem/RemoveItem/RotateItem`, `CauldronFillWater/TakeWater/DyeArmor/...`, y `NoteBlock::triggerEvent` (`SoundEngine::playEvent(getSoundName(instrument), ..., getPitch(note))`) a `SoundEngine`.

---

### Tabla Exhaustiva A — Bloques Interactivos (`Block::use`)

| Bloque | Estado en `renderer.cpp` | Estado en `world/level/block/` | Qué falta / Bug exacto |
|---|---|---|---|
| **Puertas (`DoorBlock`)** | Hardcoded `5999-6012` | `DoorBlock::use` existe | Funciona para madera; bien que bloquee hierro. Verificar que no duplique si se delega a `Block::use`. |
| **Trampillas (`TrapDoorBlock`)** | Hardcoded `6013-6022` | `TrapDoorBlock::use` existe | Funciona para madera; bien que bloquee hierro. |
| **Puertas de valla (`FenceGateBlock`)** | Hardcoded `6023-6047` | `FenceGateBlock::use` existe | Funciona. |
| **Palanca (`LeverBlock`)** | Hardcoded `6048-6066` | `LeverBlock::use` existe | **BUG**: `renderer.cpp:6048-6066` solo cambia `BlockState::OpenBit` y llama `updateNeighborsAt`, pero **NO llama `LeverBlock::use()` que actualiza el `ProducerComponent` en `CircuitSystem`**! Redstone conectada a palancas puede no actualizar su `CircuitSystem` hasta el siguiente cambio. Delegar a `LeverBlock::use`! |
| **Botones (`ButtonBlock`: piedra y madera)** | **NO MANEJADO** | `ButtonBlock::use` (`125-137`) **LISTO** (incl. tick queue + `CircuitSystem`) | Nunca llamado desde `renderer.cpp`. Al delegar a `Block::use()`, funcionará 1:1 (activar sonido click via callback). |
| **Repetidor (`RepeaterBlock`)** | **NO MANEJADO** | `RepeaterBlock::use` (`51-57`) **LISTO** | Nunca llamado desde `renderer.cpp`. Delegar a `Block::use()` + sonido click + rebuild chunk. |
| **Comparador (`ComparatorBlock`)** | **NO MANEJADO** | `ComparatorBlock::use` (`48-75`) **LISTO** | Nunca llamado desde `renderer.cpp`. Delegar a `Block::use()` + sonido click + rebuild chunk. |
| **Note Block (`NoteBlock`)** | **NO MANEJADO** | `NoteBlock::use` (`62-76`) + `MusicBlockEntity::playNote` **LISTOS**, pero `NoteBlock::triggerEvent` (`103-107`) tiene el sonido comentado! | Delegar a `Block::use()` (click derecho afina + toca) y `NoteBlock::attack` (click izquierdo toca sin romper en Survival) + habilitar reproducción de sonido `"note." + instrument` con pitch `powf(2, (note - 12) / 12.0f)` y partícula de nota en `NoteBlock::triggerEvent`. |
| **Daylight Detector (`DaylightDetectorBlock`)** | **NO MANEJADO** | `DaylightDetectorBlock::use` (`95-115`) **LISTO** | Nunca llamado desde `renderer.cpp`. Delegar a `Block::use()` + rebuild chunk. |
| **Cauldron (`CauldronBlock`)** | **NO MANEJADO** | `CauldronBlock::use` (`88-374`) **COMPLETO** (agua, pociones, tintes, teñir/lavar armadura de cuero, botellas, flechas) | Nunca llamado desde `renderer.cpp` + fallaba por `Player::getSelectedItem() == nullptr`. Al arreglar `getSelectedItem()` + delegar a `Block::use()`, **funciona todo el caldero 1:1** (solo verificar que `_useInventory` agregue el ítem devuelto al inventario del jugador o sincronice `held`). |
| **Flower Pot (`FlowerPotBlock`)** | **NO MANEJADO** | `FlowerPotBlock::use` (`40-115`) **LISTO** | Nunca llamado + dependía de `Player::getSelectedItem()`. Delegar a `Block::use()` + consumir 1 en Survival + rebuild chunk. |
| **Item Frame (`ItemFrameBlock`)** | **NO MANEJADO** | `ItemFrameBlock::use` (`208-260`) **LISTO** (colocar ítem y rotar 45°) | Nunca llamado + dependía de `Player::getSelectedItem()`. Delegar a `Block::use()` + rebuild/render `ItemFrameBlockEntity` + sonido. |
| **End Portal Frame (`EndPortalFrameBlock`)** | **NO MANEJADO** | `EndPortalFrameBlock::use` (`105-125`) listo salvo línea 120 comentada | Delegar a `Block::use()`, descomentar `player.useItem(*instance)`, usar `UPDATE_ALL`, corregir `addAABBs` línea 66. |
| **Dragon Egg (`DragonEggBlock`)** | **NO MANEJADO** | `DragonEggBlock::use` (`33-37`) y `attack` (`27-31`) **LISTOS** | Delegar click derecho/izquierdo a `DragonEggBlock::use`/`attack` + rebuild chunks origen/destino + partículas portal. |
| **TNT (`TntBlock`)** | Solo `FlintAndSteel` (`5944-5961`) | `TntBlock::use` (`63-80`) acepta `FlintAndSteel` Y `FireCharge` | **BUG**: `renderer.cpp:5944` NO acepta `Item::mFireCharge` (ni espada con Fire Aspect). Añadir `Item::mFireCharge` (consumiendo 1) en el handler de TNT. |
| **Mob Spawner (`MobSpawnerBlock`)** | **NO MANEJADO** | `MobSpawnerBlockEntity` existe (`MobSpawnerBlockEntity.cpp`) | **BUG**: usar `SpawnEgg` (`Item::mMobPlacer`) sobre `Block::mMobSpawner` debe cambiar el `EntityType` del `BaseMobSpawner` (y consumir 1 en Survival) en vez de spawnear un mob encima. |
| **Ender Chest (`Block::mEnderChest`)** | `renderer.cpp:2366-2370` | Abre `ChestScreen(BlockCoordKey{pos}, false)` | **BUG**: usa la coordenada `pos` del cofre como clave, ¡así que cada Ender Chest tiene inventario **separado** en vez de un inventario **compartido global del jugador**! Usar una clave fija compartida (ej. `BlockCoordKey{INT_MIN, 0, INT_MIN}` o `gGuiContext.enderChestSlots`). |
| **Bed (`Block::mBed`)** | `renderer.cpp:2371-2413` | `BedBlock::use` | **BUG**: no comprueba `!region.getDimension().mayRespawn()` -> en el Nether o El End permite dormir en vez de explotar! |
| **Cake (`Block::mCake`)** | `renderer.cpp:5974-5982` | `CakeBlock::use` | Funciona; solo verificar que en Creativo también se pueda comer si se desea o respetar `!mInstabuild && isHungry()` (1:1). |
| **Sign (`Block::mSign` / `mWallSign`)** | `renderer.cpp:6224-6226` | Abre `TextEditScreen` al colocar | OK al colocar (en 1.0.2.1 los carteles no son editables tras colocarse). |
| **Dispenser / Dropper / Hopper / Brewing Stand / Enchanting Table / Anvil / Beacon** | **NO MANEJADOS** en `openInteractiveBlockScreen` (`renderer.cpp:2328-2415`) | Sus `Block::use()` tienen `player.openDispenser / openHopper / openBrewingStand / openEnchanter / openAnvil / openBeacon` **comentados** porque **NO existen sus clases `*Screen` en `InventoryScreens.h`**! | **FALTA UI DE CONTENEDOR**: actualmente solo existen `WorkbenchScreen`, `StonecutterScreen`, `FurnaceScreen`, `ChestScreen`, `InBedScreen`, `TextEditScreen`. `@integrador` debe añadir pantallas funcionales mínimas (siguiendo el patrón de `ChestScreen`/`FurnaceScreen` en `InventoryScreens.h/.cpp` conectadas directamente al `BlockEntity` real en `region.getBlockEntity(pos)`):<br>1. `ContainerBlockEntityScreen` reutilizable para **Dispenser** (3x3), **Dropper** (3x3) y **Hopper** (5 slots) ligada al `Container` del `BlockEntity`.<br>2. `BrewingStandScreen` (3 slots botella + 1 ingrediente + 1 blaze powder, usando `BrewingStandBlockEntity` + `PotionBrewing` ya implementados en Fase 2C!).<br>3. `AnvilScreen` (2 slots entrada + 1 salida + renombrado para **`NameTag`** y reparación/libros encantados).<br>4. `EnchantingScreen` (slot ítem + lapislázuli + 3 opciones de nivel XP usando `EnchantUtils`).<br>5. `BeaconScreen` (slot mineral + selector de efecto de `BeaconBlockEntity`). |

---

### Tabla Exhaustiva B — Ítems Aplicados sobre Bloques (`Item::useOn`)

| # | Ítem(s) | Archivo / Líneas Actuales | Qué falla hoy | Solución exacta |
|---|---|---|---|---|
| **B1** | **Los 8 `BlockPlanterItem` nuevos**: `mString` (Tripwire), `mRepeater`, `mComparator`, `mBrewing_stand`, `mCauldron`, `mItemFrame`, `mFlowerPot`, `mHopper` | `Item.cpp:650-768`, `BlockPlanterItem.cpp:21-60`, `renderer.cpp:6292-6464` | **NINGUNO SE PUEDE COLOCAR** (click derecho no hace nada). | En `renderer.cpp`, despachar cualquier `BlockPlanterItem` (o `Item::useOn` genérico) a `held.useOn(*c.mPlayer, hitPos.x, hitPos.y, hitPos.z, face, clickX, clickY, clickZ)`! Verificar que `BlockPlanterItem::useOn` coloca dirección correcta para `Repeater`, `Comparator`, `Hopper`, `ItemFrame` (usando `getPlacementDataValue` de cada bloque y `c.mPlayer->mRot.y` sincronizado). |
| **B2** | **`SpawnEgg` (`Item::mMobPlacer`)** | `renderer.cpp:6235-6289`, `Item.cpp:1588-1636`, `MobSystem.h:19-55` | 1) Solo tiene 35 de los 40 huevos creativos: **faltan `case 38` (Enderman), `case 49` (Guardian), `case 50` (ElderGuardian), `case 54` (Shulker), `case 55` (Endermite)** (estos 5 huevos no spawnean nada).<br>2) No cambia `MobSpawnerBlockEntity` al clicar un spawner.<br>3) `Squid`/`Guardian`/`ElderGuardian` no apuntan a la superficie del agua (`isLiquidClipItem`). | 1) Si `hitBlk == Block::mMobSpawner`, configurar el `MobSpawnerBlockEntity` con `held.getAuxValue()` y consumir 1 en Survival.<br>2) Usar `liquidHit` para `isLiquidClipItem`.<br>3) Mapear `case 38/49/50/54/55` en cuanto existan en `MobType` (o añadir soporte en `MobSystem` para Enderman, Guardian, ElderGuardian, Shulker, Endermite; como mínimo Enderman y Endermite/Shulker/Guardian que ya están en el inventario Creativo!). |
| **B3** | **`FireChargeItem` (`Item::mFireCharge`)** | `FireChargeItem.cpp:22-46` (**LISTO**), `renderer.cpp` (nunca llamado) | Click derecho no enciende bloques ni portales ni TNT. | Delegar a `held.useOn(*c.mPlayer, ...)` (coloca fuego o llama `PortalBlock::trySpawnPortal`, consume 1 y reproduce sonido fireball) + permitirlo en `TntBlock`. |
| **B4** | **`ShovelItem` (Grass Path)** | `ShovelItem.cpp:40-54` (**LISTO**), `renderer.cpp` (nunca llamado) | Click derecho con cualquier pala sobre césped (`Block::mGrass`) no crea `Block::mGrassPathBlock`. | Delegar a `held.useOn(*c.mPlayer, ...)` + sonido `flatten`/`step.grass` + rebuild chunk + durabilidad. |
| **B5** | **`BucketItem` (recoger/colocar agua y lava)** | `renderer.cpp:6314-6352`, `renderer.cpp:5402` | 1) `checkAgainstLiquid = false` impide recoger agua/lava directamente de la superficie de un lago/océano.<br>2) En el Nether (`dim->isUltraWarm()`), vaciar cubeta de agua coloca agua en vez de evaporarla con partículas de humo + sonido `random.fizz`!<br>3) No comprueba `dim->getHeight()` ni `mayPlace`. | 1) Usar `liquidHit` cuando `held.getAuxValue() == 0` y leer `hitPos` (el propio bloque líquido impactado, NO `placePos`!).<br>2) Si `baux == 8` y `region.getDimension().isUltraWarm()`, no colocar agua: emitir partículas humo + sonido `random.fizz` y vaciar cubeta en Survival. |
| **B6** | **`BottleItem` (`Item::mGlass_bottle`)** | `BottleItem.cpp:18-50` (**LISTO**), `renderer.cpp` (nunca llamado) | Click derecho con botella vacía sobre agua no la llena en `Water Bottle` (`Potion` aux 0). | Usar `liquidHit` (`BottleItem::isLiquidClipItem` = `true`), comprobar agua en `hitPos`, y dar `ItemInstance(Item::mPotion, 1, 0)` (consumiendo 1 botella en Survival) + sonido `random.splash`. |
| **B7** | **`WaterLilyBlockItem` (`Block::mWaterlily`)** | `WaterlilyBlockItem.cpp:23-50` (**LISTO**), `renderer.cpp:5402, 6519` | No se puede colocar Nenúfar sobre el agua porque el raycast atraviesa el agua y `renderer.cpp:6519` ignora `WaterLilyBlockItem::useOn`. | Usar `liquidHit` (`isLiquidClipItem` = `true`) y delegar a `held.useOn(...)` (coloca en `hitPos.above()` cuando `hitPos` es agua quieta `data == 0`). |
| **B8** | **`TopSnowBlockItem` (`Block::mTopSnow`)** | `TopSnowBlockItem.cpp:20-53` (**LISTO**), `renderer.cpp:6519` | Click derecho con capa de nieve sobre otra capa de nieve NO acumula capas (intenta colocar un bloque encima en vez de incrementar altura `data + 1`). | Delegar `TopSnowBlockItem` a `held.useOn(...)` (o añadir merge de capas antes de colocación genérica, igual que los slabs en `renderer.cpp:6527`). |
| **B9** | **`SeedItemComponent` (`NetherWart`, `Carrot`, `Potato`, `Seeds_*`) + `ChorusFlower` + `Cactus`** | `renderer.cpp:6085, 6429-6463`, `Item.cpp:616` | 1) `Carrot` y `Potato` son interceptadas antes por `isFood()` (Bug U8).<br>2) `Item::mNether_wart`: comprobar si `items.json` le asigna componente `seed` (`Block::mNetherWart` sobre `Block::mSoulSand`); en `renderer.cpp:6440-6447` NO está en el fallback manual.<br>3) `Block::mChorusFlowerBlock` y `Block::mCactus` usan `Block::mayPlace` en `renderer.cpp:6711` (OK si `mayPlace` funciona, verificar que `Block::mChorusFlowerBlock` permita colocarse sobre `EndStone` y `ChorusPlant`). | Al mover `Item::use` (comida) DESPUÉS de `Item::useOn` y añadir `Item::mNether_wart` (`Block::mNetherWart` sobre `Block::mSoulSand`) al fallback/SeedItemComponent, todas las plantas y semillas funcionan. |
| **B10** | **`DyePowderItem` (Bone Meal + Cocoa Beans)** | `renderer.cpp:6353-6363`, `DyePowderItem.cpp:34-90` | 1) Solo maneja `aux == 15` (Bone Meal); **Cacao (`aux == 3`) NO se puede plantar en troncos de jungla (`Block::mCocoa`)**!<br>2) No genera partículas verdes de `bonemeal` al fertilizar. | Delegar a `DyePowderItem::useOn(...)` (soporta Bone Meal + Cocoa Beans en caras laterales de Jungle Log) + partículas verdes + rebuild chunk. |
| **B11** | **`BoatItem` (6 tipos de madera, `aux 0..5`)** | `BoatItem.cpp` (sin `useOn`), `renderer.cpp` (sin `BoatSystem`) | **NO FUNCIONA**: click derecho con cualquier bote (Oak/Spruce/Birch/Jungle/Acacia/DarkOak) no hace nada. | Implementar un `BoatSystem` liviano (análogo a `MinecartSystem`) con spawn sobre agua/suelo (`liquidHit`, `aux 0..5`), flotabilidad en agua, entrada/salida click derecho, remado WASD y rotura droppeando el bote del mismo `aux`. |
| **B12** | **`MinecartItem` (Chest, Hopper, TNT)** | `renderer.cpp:6389-6398`, `MinecartItem.cpp` | Solo funciona `Item::mMinecart` (normal). **`mChestMinecart`, `mHopperMinecart`, `mTNTMinecart` NO hacen nada** al hacer click derecho sobre vías. | Aceptar los 4 `MinecartItem` (`mMinecart`, `mChestMinecart`, `mHopperMinecart`, `mTNTMinecart`), guardar `MinecartType` en `MinecartEntity`, renderizar el bloque contenido (cofre/tolva/TNT), abrir inventario en Chest/Hopper minecart y detonar TNT minecart en activator rail/caída. |
| **B13** | **`SkullItem` (6 cabezas `aux 0..5`)** | `SkullItem.cpp` (sin `useOn`), `renderer.cpp` (no manejado) | **NO FUNCIONA**: click derecho con cualquier calavera/cabeza (Skeleton, Wither, Zombie, Steve, Creeper, Dragon) no coloca `Block::mSkull` ni crea `SkullBlockEntity` (que SÍ tiene renderer 3D en Fase 2C!). | Implementar `SkullItem::useOn` (o handler en `renderer.cpp`): colocar `Block::mSkull` con `FacingDirection = face`, configurar `SkullBlockEntity::setSkullType(aux)` y `setRotation(rot16)` (si `face == UP`), y si es Wither Skull comprobar construcción de Wither (opcional). |
| **B14** | **`EndCrystalItem` (`Item::mEndCrystal`)** | `EndCrystalItem.cpp:19-35` (valida obsidiana/bedrock y consume ítem, pero **no spawnea ninguna entidad**), `renderer.cpp` (no llamado) | Click derecho sobre obsidiana o bedrock no coloca ningún Cristal del End. | Delegar a `EndCrystalItem::useOn` + crear entidad `EndCrystal` en `ProjectileTntSystem` / `MobSystem` (cubo rotatorio + explosión radio 6 al golpearlo). |
| **B15** | **`LeadItem` sobre valla** | `renderer.cpp:5962-5973` | Atar mobs con correa a una valla funciona SI el jugador ya trae un mob atado, y soltarlos también. OK. | Verificar que funcione con los 6 tipos de valla (`FenceBlock` — ya usa `dynamic_cast<const FenceBlock*>`). |
| **B16** | **`DoorItem`, `BedItem`, `SignItem`, `Painting`** | `renderer.cpp:6097-6233, 6364-6373` | Funcionan en Overworld `Y < 128`, pero fallan por encima de `Y >= 127` debido al límite `128` hardcodeado. | Cambiar `127`/`128` por `region.getDimension().getHeight()`. |

---

### Tabla Exhaustiva C — Interacciones sobre Mobs (`MobSystem::interactWithMob`)

| Interacción | Estado Actual (`MobSystem.cpp:2596-2864` y `renderer.cpp:5855-5939`) | Bug / Carencia Exacta |
|---|---|---|
| **Encender `Creeper` con `FlintAndSteel` / `FireCharge`** | **NO IMPLEMENTADO** | `MobManager::interactWithMob` no tiene caso para `MobType::Creeper`! Con `Item::mFlintAndSteel` o `Item::mFireCharge` debe forzar `mob.igniteForced = true; mob.fuseTimer = ...` + sonido `"ignite"` + `"random.fuse"` + desgastar mechero (+1 daño) o consumir 1 FireCharge. |
| **`NameTag` (`Item::mNameTag`)** | **NO IMPLEMENTADO** | `interactWithMob` no comprueba `Item::mNameTag`. Si el `NameTag` tiene nombre personalizado (`held.hasCustomHoverName()`), asignar `mob.customName = held.getHoverName()`, activar persistencia (`mob.persistent = true`), consumir 1 en Survival y renderizar placa de nombre sobre el mob (requiere `AnvilScreen` para renombrar el NameTag). |
| **Ordeñar `Cow` / `MushroomCow` en Creativo** | `MobSystem.cpp:2653`: `if (... && !isCreative)` | Bloqueado explícitamente en Creativo; quitar `!isCreative` (en Creativo debe dar `MilkBucket` igual que `MushroomStew` en líneas 2634-2638). |
| **Curar `ZombieVillager` (`SplashPotion` Debilidad + Golden Apple)** | `MobSystem.cpp:2777-2785` **IMPLEMENTADO** (`mob.hasWeakness && Item::mApple_gold`) | **VERIFICAR**: revisar si `renderer.cpp:7680-7745` (`SplashPotion` impacto en mobs) realmente asigna `mob.hasWeakness = true` cuando `pot->getMobEffectId() == MobEffect::WEAKNESS->getId()`! |
| **Doma `Wolf` (Hueso) y `Ocelot` (Pescado) + Sentar + Collar con tinte** | `MobSystem.cpp:2694-2775` **IMPLEMENTADO** | Funciona bien (1/3 prob. doma, corazones/humo, collar 16 colores, curar lobo con carne, sentar/levantar). |
| **Esquilar `Sheep`, `MushroomCow`, `SnowGolem`** | `MobSystem.cpp:2614-2674` **IMPLEMENTADO** | Funciona bien (drop lana/hongos, desgaste de tijeras en `renderer.cpp:5897-5907`). |
| **Tintes en `Sheep`** | `MobSystem.cpp:2618-2624` **IMPLEMENTADO** | Funciona bien (`(~held.getAuxValue()) & 0xF`). |
| **Alimentación / Crianza de animales** | `MobSystem.cpp:2625, 2660, 2687, 2736, 2769, 2808, 2859` **IMPLEMENTADO** | Funciona bien. |
| **Montura `Pig` y `Horse`/`Donkey`/`Mule` + Armadura de caballo + Cofre en Burro/Mula** | `MobSystem.cpp:2676-2692, 2807-2857` **IMPLEMENTADO** | Funciona bien. Nota: en caballo sin domar, falta domarlo también montándolo (intentos de derribo hasta `horseTameCounter >= 100`, actualmente solo sube `horseTameCounter` alimentándolo). |
| **`Lead` en mobs** | `MobSystem.cpp:2787-2805` **IMPLEMENTADO** | Funciona bien. **BUG menor**: si haces click derecho con un `Lead` en la mano sobre una Oveja/Vaca/Lobo/Cerdo/Caballo, el código de `Sheep`/`Cow`/`Pig`/`Wolf`/`Ocelot` retorna `false` en sus `if` (líneas `2629, 2664, 2691, 2716, 2744, 2767`) **ANTES de llegar al bloque de `Lead` en la línea 2787**!! Por eso **NO SE PUEDE ATAR CON CORREA A OVEJAS, VACAS, CERDOS, LOBOS NI OCELOTES** (solo a pollos/conejos/caballos/aldeanos/golems que caen hasta la línea 2787)! Mover el chequeo de `NameTag`, `Lead` y `Creeper+FlintAndSteel` al **PRINCIPIO** de `interactWithMob` (antes de los `if (mob.type == ...)`). |
| **Desmontar mob (`c.ridingMobId`)** | `renderer.cpp:5845-5853` | **BUG**: solo desmonta con Shift/click derecho si `held.isNull() && !hasTargetHit && !mobInFront` — pulsar Shift (agacharse) mientras montas un mob (`renderer.cpp:991-1010`) **NO desmonta** (a diferencia de Minecart en `1025`, `ridingMobId` nunca comprueba `isSneaking()`!). |

---

## Plan de Implementación Ordenado para `@integrador`

Dividir la implementación en **3 entregas incrementales** (compilando y pasando los 2 smoke tests obligatorios de `#33` después de cada entrega):

### Entrega 1 — Prioridad 1: Élitros (1A) + Portal del Nether / End y Dimensiones (1B)
1. **Élitros**:
   - Quitar la doble inversión `glScalef(-0.9375f, -0.9375f, 0.9375f)` + `glTranslatef(0.0f, -24.0f * kPxScale, 0.0f)` en `renderer.cpp:4328-4329`.
   - Implementar `ElytraModel::prepareMobModel` 1:1 en `MobManager::renderElytra` (`MobSystem.cpp:5755-5793`).
   - Implementar `mIsGliding` + activación Espacio en aire + física aerodinámica 1:1 (`Mob.cpp:1101-1154`) + desgaste 1/seg hasta 431 + pitch 3ª persona en `renderer.cpp`.
2. **Portales y Dimensiones**:
   - Crear `PortalForcer.h/.cpp` (búsqueda radio 128 + creación portal seguro 4x5 + plataforma End 5x5 en `(100,48,0)`).
   - Implementar `Camera::setDimension(Dimension*)`, `switchDimension(DimensionId, bool)`, detección de `Block::mPortal` (timer 80 ticks Survival / 1 Creative + overlay morado + cooldown 10 ticks) y `Block::mEndPortal` en `renderer.cpp`.
   - Adaptar `computeSkyInfo`, `updateLightmapTexture` (`ambientLight = 0.10f` Nether) y `renderSkyAndCelestials` según `DimensionId`.
   - Persistir `playerDimension` en `WorldPersistence.h/.cpp`.
   - Arreglar `EndPortalFrameBlock.cpp:66, 119-120`, orientación de `EndPortalFrame`, `dim->getHeight()` en vez de `128`, y explosión de `Bed` en Nether/End.

### Entrega 2 — Prioridad 2: Pipeline Click Derecho + `Item::use` en el Aire
1. Refactorizar el pipeline de `GLFW_MOUSE_BUTTON_RIGHT` en `renderer.cpp:5802-6785` al orden 1:1 (`Minecart/Mob` -> `Block::use` -> `Item::useOn` -> `Item::use`).
2. Añadir quick-equip de `ArmorItem`/`Elytra`, `MilkBucket` 32 ticks (Survival y Creative), `EnderEyeItem` lanzable, `FishingRodItem` + flotador, `EmptyMapItem`, `CarrotOnAStickItem` boost en cerdo, `LingeringPotion` nube persistente `AreaEffectCloud`, y `Bow` con Tipped Arrows + encantamientos (`Power`/`Punch`/`Flame`/`Infinity`/`Unbreaking`).

### Entrega 3 — Prioridad 3: `Block::use`, `Item::useOn`, `SpawnEggs`, BlockEntities UI y Mobs
1. Prerrequisitos: `Player::getSelectedItem()` enlazado a `&held`, `liquidHit` para `isLiquidClipItem()`, `BlockSourceListener` para rebuild automático multi-chunk tras `Block::use`/`useOn`, y callback local de sonidos en `Level::broadcastLevelEvent` + `NoteBlock::triggerEvent`.
2. Habilitar despacho genérico de `Block::use()` para: `Button`, `Lever` (via `CircuitSystem`), `Repeater`, `Comparator`, `NoteBlock`, `DaylightDetector`, `Cauldron`, `FlowerPot`, `ItemFrame`, `EndPortalFrame`, `DragonEgg`, `TntBlock` (+ `FireCharge`), `MobSpawner` (+ `SpawnEgg`), `EnderChest` (inventario compartido).
3. Añadir pantallas de contenedor en `InventoryScreens.h/.cpp` conectadas a sus `BlockEntity`: `Dispenser`/`Dropper`/`Hopper`, `BrewingStand`, `Anvil`, `EnchantingTable`, `Beacon`.
4. Despachar `Item::useOn()` para: los 8 `BlockPlanterItem` (`String`, `Repeater`, `Comparator`, `BrewingStand`, `Cauldron`, `ItemFrame`, `FlowerPot`, `Hopper`), `FireChargeItem`, `ShovelItem` (grass path), `BucketItem` (líquidos + evaporación Nether), `BottleItem`, `WaterLilyBlockItem`, `TopSnowBlockItem`, `DyePowderItem` (Bone Meal + Cocoa), `NetherWart`, `SkullItem`, `EndCrystalItem`, `BoatItem` (6 tipos), `MinecartItem` (4 tipos), y `SpawnEgg` (añadir `Enderman`, `Guardian`, `ElderGuardian`, `Shulker`, `Endermite` + spawner + agua).
5. Fixes en `MobSystem::interactWithMob` y `renderer.cpp`: mover `Lead`, `NameTag` y `Creeper`+`FlintAndSteel`/`FireCharge` al inicio de `interactWithMob` (arregla bug crítico de `Lead` en ovejas/vacas/cerdos/lobos/ocelotes), habilitar ordeño en Creativo, confirmar `SplashPotion` de Debilidad marcando `hasWeakness` en `ZombieVillager`, y permitir desmontar de mobs con Shift.

---

## Verificación Obligatoria (Post-Entrega)
Tras cada entrega, ejecutar desde `build/` las pruebas obligatorias de `#33`:
1. `cmake --build build -j$(nproc)` -> exit `0`
2. `(cd build && timeout 6s ./minecraftpe)` -> exit `124` (sin `SIGSEGV`/`SIGABRT`)
3. `(cd build && timeout 45s ./minecraftpe --bench-chunks --bench-world worlds/_smoke_test --bench-seed 12345 --bench-frames 30) && rm -rf build/worlds/_smoke_test` -> exit `0`
