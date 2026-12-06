# Fase 4 — Diagnóstico 1:1 y Especificación de Fixes (Dimensión, End Gateway y Respawn de la Dragona)

> **Alcance**: Bugs 1, 2 y 3 reportados en gameplay real sobre la rama `retry`.
> **Autor**: `@investigador` (solo lectura sobre C++). Destinatario: `@integrador` y `@verificador`.
> **Regla de fidelidad**: Todas las rutas, números de línea y causas raíz fueron verificadas directamente en el código activo (`handheld/src-client/win/renderer.cpp`, `handheld/src/common/client/gui/ProgressScreen.cpp`, `handheld/src/common/world/level/dimension/end/EndDragonFight.{h,cpp}`, `handheld/src/common/world/level/block/entity/EndGatewayBlockEntity.{h,cpp}`, `handheld/src/common/world/level/levelgen/feature/EndPodiumFeature.cpp`).

---

## BUG 1 (CRÍTICO): Congelamiento total de ticks al cambiar de dimensión desde el Overworld (Nether o The End)

### Causa raíz verificada (100% confirmada)
1. En `handheld/src-client/win/renderer.cpp:5489-5490`, la función `switchDimension(...)` marca la carga de chunks así:
   ```cpp
   gGuiContext.loadingChunks = true;
   gGuiContext.loadingProgress = 0.0f;
   ```
   **Sin** cambiar `gGuiContext.state` a `GameState::LoadingWorld` (permanece en `GameState::InGame`) y **sin** abrir `ProgressScreen`.
2. En todo el repositorio, el **único** lugar donde `loadingChunks` vuelve a `false` está dentro de `handheld/src/common/client/gui/ProgressScreen.cpp:11,26` (`~ProgressScreen()` y `ProgressScreen::tick()`).
3. En `handheld/src-client/win/renderer.cpp:10663-10665`, cuando el pipeline de chunks termina (`allLoadedAndLit && allMeshed && innerPending == 0`), únicamente hace:
   ```cpp
   if (allLoadedAndLit && allMeshed && innerPending == 0) {
       gGuiContext.loadingProgress = 1.0f;
   }
   ```
   **Nunca limpia `gGuiContext.loadingChunks = false;` cuando `gGuiContext.state == GameState::InGame`!**
4. Como resultado, **`gGuiContext.loadingChunks` queda en `true` para siempre** tras cualquier llamada a `switchDimension()`.
5. En `renderer.cpp:8017` toda la simulación está protegida por `if (!gGuiContext.loadingChunks)` (ticks de mundo, `mobManager.update`, proyectiles, TNT, `BlockEntity::tick`, redstone, `gEndDragonFight`, detección de portales L5932, input L5734/5769, tercera persona L10535, FPS HUD L10738). Por eso el mundo se renderiza pero **el 100% de los ticks se congelan permanentemente**.

### Fix exacto paso a paso

#### 1.1 `handheld/src-client/win/renderer.cpp` — Temporizador failsafe de carga de dimensión
1. Junto a `switchDimension` (justo antes de `auto switchDimension = ...`, alrededor de L5370), declarar una variable local de duración de carga de dimensión:
   ```cpp
   float dimSwitchLoadElapsed = 0.0f;
   ```
2. Dentro de `switchDimension(...)` (alrededor de L5489-5490), resetear el temporizador y los acumuladores de ticks:
   ```cpp
   gGuiContext.loadingChunks = true;
   gGuiContext.loadingProgress = 0.0f;
   dimSwitchLoadElapsed = 0.0f;
   ```
   *(También resetear `worldTickAccum = 0.0f;` si es accesible en ese scope; si `worldTickAccum` es `static` más abajo en L8130, limpiarlo en el momento en que `loadingChunks` pasa de `true` a `false`.)*
3. En el bloque `if (gGuiContext.loadingChunks)` (`renderer.cpp:10615-10675`), justo en L10663-10665:
   ```cpp
   if (gGuiContext.state == GameState::InGame) {
       dimSwitchLoadElapsed += std::min(std::max(deltaTime, 0.0f), 0.1f);
   } else {
       dimSwitchLoadElapsed = 0.0f;
   }

   bool dimInnerReady = (innerPending == 0 && dimSwitchLoadElapsed >= 1.25f);
   bool dimTimedOut   = (dimSwitchLoadElapsed >= 3.0f);

   if (allLoadedAndLit && allMeshed && innerPending == 0) {
       gGuiContext.loadingProgress = 1.0f;
       if (gGuiContext.state == GameState::InGame) {
           gGuiContext.loadingChunks = false;
           dimSwitchLoadElapsed = 0.0f;
       }
   } else if (gGuiContext.state == GameState::InGame && (dimInnerReady || dimTimedOut)) {
       // Failsafe para dimensiones con chunks vacíos o carga lenta (Nether/The End):
       // nunca bloquear la simulación indefinidamente.
       gGuiContext.loadingProgress = 1.0f;
       gGuiContext.loadingChunks = false;
       dimSwitchLoadElapsed = 0.0f;
   }
   ```
4. En `renderer.cpp:8130` (donde está `static float worldTickAccum = 0.0f;`), asegurarse de que `clampedDt` ya limita el delta a `<= 0.05f` por frame (ya lo hace), por lo que al volver `loadingChunks = false` los ticks reanudan limpiamente a 20 Hz sin ráfagas acumuladas.

### Verificación esperada (Bug 1)
- Overworld → Nether (portal o comando/switch) → mobs, fuego, lava, proyectiles y portal de retorno siguen tickeando normalmente tras <1.5 s.
- Overworld → The End → Dragona, Endermen, cristales, proyectiles, partículas y `EndDragonFight` tickean normalmente.
- The End → Overworld y Nether → Overworld → ticks continúan activos sin congelarse nunca.

---

## BUG 2: `End Gateway` no funciona

### Causas raíz verificadas
1. **`EndGatewayBlockEntity::teleportEntity()` jamás se llama en todo el código** (`grep` = 0 callers).
2. **`EnderPearl` atraviesa `Block::mEndGateway` sin activarlo**:
   - En `EndGatewayBlock.cpp:28-40`, `addCollisionShapes` devuelve `false` cuando `canTeleport` es `true` (el bloque no es sólido).
   - En `renderer.cpp:9141-9153`, el loop de `ThrownType::EnderPearl` solo usa `reg.clip(..., false, true, ...)` e `isSolidBlockingBlock(...)`, por lo que la perla cruza el `Block::mEndGateway`, impacta en la bedrock trasera y hace un teleport normal de `EnderPearl` (con 5 HP de daño) dentro de la cápsula.
3. **El jugador tampoco activa el gateway al entrar en él** (Elytra, agua, trampilla o creativo): no hay comprobación de intersección de `c.mBB` con `Block::mEndGateway` en el loop principal (`renderer.cpp:5932-5965`).
4. **Colocación en chunks no cargados al matar la Dragona (`EndDragonFight.cpp:95-133`)**:
   - `onDragonKilled()` coloca el gateway a radio `R = 96` (`gx, 75, gz`, a 6 chunks del origen). Si esos chunks no estaban cargados en `ChunkSource`, `region.setBlockAndData(...)` falla silenciosamente y no se crea el bloque ni su `EndGatewayBlockEntity`.
   - Además, en `renderer.cpp:8769` solo se llamaba `updateLightingAndRebuildChunks` sobre `gEndDragonFight.podiumPos`, pero **no** sobre la posición del nuevo `EndGateway`.
5. **Destino seguro, plataforma en vacío y gateway de retorno**:
   - `EndGatewayBlockEntity::teleportEntity()` (`EndGatewayBlockEntity.cpp:77-84`) solo llamaba `entity.teleportTo(...)`, lo cual no mueve la cámara `Camera c` de `renderer.cpp`, no carga los chunks en `(±1024, 75, ±1024)`, no genera plataforma si el destino cae en el vacío, y no coloca el gateway de retorno a la isla principal.

### Fix exacto paso a paso

#### 2.1 `handheld/src/common/world/level/dimension/end/EndDragonFight.{h,cpp}` — Exponer posición del último gateway generado y asegurar que siempre crea `EndGatewayBlockEntity`
1. En `EndDragonFight.h`, añadir campo público:
   ```cpp
   BlockPos lastGatewayPos = BlockPos::ZERO;
   bool hasLastGateway = false;
   ```
   y un helper público para calcular la posición del próximo gateway sin depender de que el chunk ya esté cargado:
   ```cpp
   BlockPos peekNextGatewayPos() const;
   ```
2. En `EndDragonFight.cpp`:
   - Implementar `peekNextGatewayPos()`: usa la misma fórmula que `onDragonKilled()` (`int idx = static_cast<int>(gateways.size()); float angle = 2.0f * PI * (idx / 20.0f); int gx = (int)std::round(96.0f * std::cos(angle)); int gz = (int)std::round(96.0f * std::sin(angle)); return BlockPos(gx, 75, gz);`).
   - En `onDragonKilled()`: guardar `lastGatewayPos = gwCenter; hasLastGateway = true;`.
   - Tras colocar `Block::mEndGateway->mID` en `gwCenter`, verificar `if (BlockEntity* be = region.getBlockEntity(gwCenter))` y fijar `gw->setExitPosition(BlockPos(destX, 75, destZ), false);` (con `destX = (int)std::round(1024.0f * std::cos(angle))`, `destZ = (int)std::round(1024.0f * std::sin(angle))`).

#### 2.2 `handheld/src-client/win/renderer.cpp` — Cargar chunks del gateway al morir la Dragona
En `renderer.cpp:8766-8770` (callback de muerte de la Dragona):
```cpp
[&](const Vec3&) {
    // Pre-cargar el 3x3 de chunks alrededor del próximo EndGateway (R = 96) para que setBlockAndData no falle silenciosamente
    BlockPos nextGw = gEndDragonFight.peekNextGatewayPos();
    ChunkPos gwCp(nextGw.x >> 4, nextGw.z >> 4);
    for (int dx = -1; dx <= 1; ++dx) {
        for (int dz = -1; dz <= 1; ++dz) {
            acquireHeldChunk(chunkSrc, ChunkPos(gwCp.x + dx, gwCp.z + dz));
        }
    }
    WorkerPool::pumpMainThreadCallbacks(SIZE_MAX);

    gEndDragonFight.onDragonKilled(c.getRegion());
    mobManager.dragonPreviouslyKilled = gEndDragonFight.previouslyKilled;
    updateLightingAndRebuildChunks(c.getRegion(), gEndDragonFight.podiumPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
    if (gEndDragonFight.hasLastGateway) {
        updateLightingAndRebuildChunks(c.getRegion(), gEndDragonFight.lastGatewayPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
    }
}
```

#### 2.3 `handheld/src-client/win/renderer.cpp` — Helper unificado `tryUseEndGateway(BlockSource& reg, const BlockPos& gwPos)`
Definir un lambda `tryUseEndGateway` cerca de `switchDimension` (o antes del loop principal de `InGame`, con acceso a `c`, `chunkSrc`, `rc`, `chunkBuilder`, `gEndDragonFight`, `curDimId`):
1. Comprobar `Block::mEndGateway && reg.getBlockID(gwPos) == Block::mEndGateway->mID`.
2. Obtener `auto* gw = dynamic_cast<EndGatewayBlockEntity*>(reg.getBlockEntity(gwPos));`.
   - Si `gw && gw->isCoolingDown()` → retornar `false` (enfriamiento activo de 40 ticks = 2.0 s).
3. Determinar destino `(destX, destY, destZ)` y si es exacto (`exact`):
   - Si `gw && gw->getExitPosition() != BlockPos::ZERO`:
     - `BlockPos ep = gw->getExitPosition();`
     - `bool isReturnToMain = (ep.x * ep.x + ep.z * ep.z < 64 * 64);`
     - `dest = ep; exact = isReturnToMain;`
   - Si no (gateway colocado manualmente en creativo o sin exit configurado):
     - Si el gateway está en la isla principal (`gwPos.x * gwPos.x + gwPos.z * gwPos.z < 256 * 256`):
       - Calcular vector unitario desde `(0, 0)` hacia `(gwPos.x, gwPos.z)` (si longitud < 1, usar `(1, 0)`), proyectar a `1024` bloques (`dest = BlockPos(round(dx * 1024), 75, round(dz * 1024))`, `exact = false`).
     - Si el gateway está en islas exteriores (`>= 256` bloques del origen):
       - Retornar a la isla principal: `dest = BlockPos(0, gEndDragonFight.podiumPos.y + 2, 0)`, `exact = true`.
4. **Cargar chunks síncronamente en el destino (3×3 alrededor de `dest`)**:
   ```cpp
   ChunkPos dcp(dest.x >> 4, dest.z >> 4);
   for (int dx = -1; dx <= 1; ++dx) {
       for (int dz = -1; dz <= 1; ++dz) {
           acquireHeldChunk(chunkSrc, ChunkPos(dcp.x + dx, dcp.z + dz));
       }
   }
   WorkerPool::pumpMainThreadCallbacks(SIZE_MAX);
   ```
5. **Buscar bloque seguro de aterrizaje o generar plataforma en islas exteriores**:
   - Si `exact`:
     - Buscar primer `y >= dest.y` donde `reg.isEmptyBlock(BlockPos(dest.x, y, dest.z)) && reg.isEmptyBlock(BlockPos(dest.x, y + 1, dest.z))` (clamp `y` a `[60, 120]`).
     - `safePos = BlockPos(dest.x, y, dest.z);`
   - Si `!exact` (hacia islas exteriores):
     - Escanear en espiral `r = 0..16` alrededor de `(dest.x, dest.z)` buscando la columna más alta con `y` en `[120..20]` tal que `reg.getBlockID(x, y, z) != 0 && reg.getBlockID(x, y, z) != Block::mBedrock->mID` y `isEmptyBlock(y+1) && isEmptyBlock(y+2)`.
     - **Si NO se encuentra terreno sólido (vacío)**:
       - Generar una plataforma segura `5×5` de `Block::mEndStone->mID` en `y = 64` centrada en `(dest.x, 64, dest.z)` (limpiando `y = 65..68` a aire).
       - `safePos = BlockPos(dest.x, 65, dest.z);`
     - **Colocar gateway de retorno (si no existe ninguno en radio ±8 de `safePos`)**:
       - Construir cápsula de bedrock 1:1 en `retPos = BlockPos(safePos.x + 2, safePos.y + 4, safePos.z)` (bedrock arriba/abajo `±1, ±2` y anillo lateral en `±1`, centro `Block::mEndGateway->mID`), con `retGw->setExitPosition(BlockPos(0, gEndDragonFight.podiumPos.y + 2, 0), true)`.
     - Guardar `if (gw) gw->setExitPosition(safePos, true);` para teleports posteriores instantáneos.
6. **Ejecutar el teleport y efectos 1:1**:
   ```cpp
   c.teleportTo(safePos.x + 0.5f, static_cast<float>(safePos.y) + c.mHeightOffset + 0.05f, safePos.z + 0.5f);
   c.mFallDistance = 0.0f;
   if (gw) gw->triggerCooldown(reg); // 40 ticks (2.0s) -> activa el rayo vertical magenta en EndGatewayRenderer::renderAlpha
   SoundEngine::playEvent("portal.travel", c.mPos.x, c.mPos.y, c.mPos.z, 0.7f, 1.0f);
   ParticleSystem::spawnPortal(c.mPos.x, c.mPos.y, c.mPos.z, 24);
   updateLightingAndRebuildChunks(reg, safePos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
   return true;
   ```
   *(Nota: `EndGatewayBlockEntity::hasAlphaLayer()` ya devuelve `true` en `EndGatewayBlockEntity.h:19`, y `EndGatewayRenderer::renderAlpha` ya dibuja el rayo vertical magenta cuando `isCoolingDown()` o `isSpawning()` son `true`.)*

#### 2.4 `handheld/src-client/win/renderer.cpp` — Los 2 puntos de entrada (EnderPearl + Jugador)
1. **Intercepción de `ThrownType::EnderPearl`** (en `renderer.cpp:9090-9155`, ANTES del `reg.clip()` de bloques):
   ```cpp
   if (p.type == ProjectileTntSystem::ThrownType::EnderPearl && Block::mEndGateway) {
       int subSteps = std::max(1, static_cast<int>(std::ceil(stepLen * 4.0f)));
       bool usedGateway = false;
       for (int s = 0; s <= subSteps; ++s) {
           float t = static_cast<float>(s) / static_cast<float>(subSteps);
           BlockPos probe(Math::floor(p.x + (nx - p.x) * t),
                          Math::floor(p.y + (ny - p.y) * t),
                          Math::floor(p.z + (nz - p.z) * t));
           if (reg.getBlockID(probe) == Block::mEndGateway->mID) {
               if (tryUseEndGateway(reg, probe)) {
                   usedGateway = true;
               }
               break;
           }
       }
       if (usedGateway) {
           thrown[pi] = thrown.back();
           thrown.pop_back();
           continue; // Sin daño de caída de 5 HP!
       }
   }
   ```
2. **Entrada directa del jugador al `Block::mEndGateway`** (en `renderer.cpp:5936`, justo después de `if (c.mPendingDimSwitch && !gGuiContext.loadingChunks)`):
   ```cpp
   if (!gGuiContext.loadingChunks && Block::mEndGateway) {
       BlockSource& gwReg = c.getRegion();
       int gx0 = Math::floor(c.mBB.min.x);
       int gx1 = Math::floor(c.mBB.max.x);
       int gy0 = Math::floor(c.mBB.min.y);
       int gy1 = Math::floor(c.mBB.max.y);
       int gz0 = Math::floor(c.mBB.min.z);
       int gz1 = Math::floor(c.mBB.max.z);
       bool gwTriggered = false;
       for (int gx = gx0; gx <= gx1 && !gwTriggered; ++gx) {
           for (int gy = gy0; gy <= gy1 && !gwTriggered; ++gy) {
               for (int gz = gz0; gz <= gz1 && !gwTriggered; ++gz) {
                   BlockPos gbp(gx, gy, gz);
                   if (gwReg.getBlockID(gbp) == Block::mEndGateway->mID) {
                       gwTriggered = tryUseEndGateway(gwReg, gbp);
                   }
               }
           }
       }
   }
   ```

---

## BUG 3: No se puede respawnear la Dragona con 4 `EndCrystal` en el portal de salida

### Causas raíz verificadas (4 problemas encadenados)
1. **Bug 1 congelaba `gEndDragonFight.tickRespawn`** (`renderer.cpp:8599-8630`) en cuanto el jugador entraba al End desde el Overworld.
2. **Bug 3A — Deriva vertical (`+4/+5` bloques) de `podiumPos.y` al re-entrar al End**:
   - En `renderer.cpp:5423`, `switchDimension()` hacía `gEndDragonFight.arenaInitialized = false;` cada vez que se entraba a `DimensionId::TheEnd`.
   - Al volver al End, `EndDragonFight::ensureEndArena()` (`EndDragonFight.cpp:74-76`) ejecutaba `region.getAboveTopSolidBlock(0, 0, true, false)`. Como ya existía el pilar central de bedrock de 4 bloques de altura (y opcionalmente el `DragonEgg` en `py + 4`), `getAboveTopSolidBlock` devolvía **`py + 4` o `py + 5`**!
   - Eso desplazaba `podiumPos.y` hacia arriba y construía un **segundo podio flotante encima del original**, dejando `rimTargets` 4–5 bloques por encima del borde real donde el jugador coloca los 4 cristales.
3. **Bug 3B — Criterio de detección demasiado rígido en `tryStartRespawn` + estado `dragonKilled` desincronizado**:
   - En `EndDragonFight.cpp:139-156`, `tryStartRespawn` solo comprobaba los 4 puntos exactos `(±3, 0)` y `(0, ±3)`. En `EndPodiumFeature.cpp:48-50`, cada lado cardinal del borde del podio tiene **3 bloques de bedrock** (`(±3, -1..+1)` y `(-1..+1, ±3)`), por lo que colocar un cristal en cualquiera de los 3 bloques del lado cardinal (o con pequeña variación en `y`) fallaba.
   - Si el mundo se recargaba desde disco con la dragona ya muerta (portal activo, ningún `EnderDragon` vivo), `gEndDragonFight.dragonKilled` quedaba en `false` al reconstruir `gEndDragonFight`, haciendo que `if (!dragonKilled) return false;` rechazara siempre el respawn.
4. **Bug 3C — Chunks de pilares no cargados y actualización visual en `tickRespawn`**:
   - En `EndDragonFight.cpp:184-197` (`RespawnStage::SummoningPillars`), si un pilar en `R = 42` estaba en un chunk sin cargar, `region.getChunk(cp)` era `nullptr` y se omitía su reconstrucción.
   - Al cerrar el portal (`EndPodiumFeature(false)` en `RespawnStage::SummoningDragon`) y al reconstruir los pilares, faltaba refrescar `updateLightingAndRebuildChunks` sobre el podio y los pilares reconstruidos, y el radio de limpieza de cristales del borde (`3.5f`) era justo el límite de los bordes laterales `(±3, ±1)` (`sqrt(10) ≈ 3.16`, más `0.5` de centro → usar `4.8f`).

### Fix exacto paso a paso

#### 3.1 `handheld/src-client/win/renderer.cpp:5423` — No resetear `arenaInitialized` al re-entrar al End
En `switchDimension(...)` (`renderer.cpp:5421-5426`):
- **ELIMINAR** `gEndDragonFight.arenaInitialized = false;` cuando `targetDim == DimensionId::TheEnd`.
- En su lugar, únicamente resetear `gEndDragonFight = EndDragonFight();` cuando se inicia/carga un mundo completamente nuevo (donde se destruye el `Level` anterior).

#### 3.2 `handheld/src/common/world/level/dimension/end/EndDragonFight.{h,cpp}` — Detección robusta de podio existente, `tryStartRespawn` por los 4 lados cardinales y `tickRespawn` completo
1. **En `EndDragonFight::ensureEndArena(BlockSource& region)` (`EndDragonFight.cpp:70-89`)**:
   - Antes de calcular `py = region.getAboveTopSolidBlock(0, 0, true, false)`, buscar en la columna `(0, y, 0)` (de `y = 32` a `y = 120`) si ya existe un bloque de `Block::mBedrock->mID` cuyo borde cardinal `(3, y, 0)` también sea `Block::mBedrock->mID`:
     ```cpp
     int existingPodiumY = -1;
     if (Block::mBedrock) {
         for (int y = 32; y <= 120; ++y) {
             if (region.getBlockID(BlockPos(0, y, 0)) == Block::mBedrock->mID &&
                 region.getBlockID(BlockPos(3, y, 0)) == Block::mBedrock->mID &&
                 region.getBlockID(BlockPos(-3, y, 0)) == Block::mBedrock->mID) {
                 existingPodiumY = y;
                 break;
             }
         }
     }
     ```
   - Si `existingPodiumY >= 0`:
     - Fijar `podiumPos = BlockPos(0, existingPodiumY, 0);`
     - Comprobar si el portal ya está activo (`Block::mEndPortal && region.getBlockID(BlockPos(1, existingPodiumY, 0)) == Block::mEndPortal->mID`): si es así, marcar `dragonKilled = true; previouslyKilled = true;` y **NO** sobrescribir el podio ni spawnear otra dragona.
   - Si `existingPodiumY < 0`: construir el podio inactivo normal (`EndPodiumFeature(false)`) en `py = std::clamp(topY, 55, 80)`.

2. **En `EndDragonFight::tryStartRespawn(const std::vector<Vec3>& crystalPositions)` (`EndDragonFight.cpp:139-156`)**:
   - Aceptar cualquier cristal colocado en los 3 bloques de cada lado cardinal del borde del podio (`±3` en eje principal, `-1..+1` en eje perpendicular, `y` cerca de `podiumPos.y + 1.0f`):
     ```cpp
     bool EndDragonFight::tryStartRespawn(const std::vector<Vec3>& crystalPositions) {
         if (!dragonKilled || respawnStage != RespawnStage::None) return false;

         auto hasCrystalOnSide = [&](float cx, float cz, bool xAxis) -> bool {
             const float cy = static_cast<float>(podiumPos.y) + 1.0f;
             for (const Vec3& c : crystalPositions) {
                 const float dx = std::abs(c.x - cx);
                 const float dz = std::abs(c.z - cz);
                 const float dy = std::abs(c.y - cy);
                 const bool inPlane = xAxis ? (dx <= 1.25f && dz <= 1.75f)
                                            : (dz <= 1.25f && dx <= 1.75f);
                 if (inPlane && dy <= 1.5f) return true;
             }
             return false;
         };

         const float px = static_cast<float>(podiumPos.x) + 0.5f;
         const float pz = static_cast<float>(podiumPos.z) + 0.5f;
         if (hasCrystalOnSide(px + 3.0f, pz, true) &&
             hasCrystalOnSide(px - 3.0f, pz, true) &&
             hasCrystalOnSide(px, pz + 3.0f, false) &&
             hasCrystalOnSide(px, pz - 3.0f, false)) {
             respawnStage = RespawnStage::Start;
             respawnTime = 0;
             return true;
         }
         return false;
     }
     ```
3. **En `EndDragonFight::tickRespawn(...)` (`EndDragonFight.cpp:205-210`)**:
   - Aumentar el radio de `onRemoveCrystalsNear` alrededor del podio de `3.5f` a `4.8f` para garantizar que se eliminen los 4 cristales del borde sin importar en cuál de los 3 bloques de cada cara fueron colocados.

#### 3.3 `handheld/src-client/win/renderer.cpp` — Sincronización al colocar `EndCrystal` + rebuild visual durante `tickRespawn`
1. **En `renderer.cpp:7344-7356` (colocación de `Item::mEndCrystal`)**:
   - Antes de spawnear, evitar apilar dos cristales exactamente en la misma coordenada `(hitPos.x + 0.5f, hitPos.y + 1.0f, hitPos.z + 0.5f)` (comprobar `distSq < 0.25f` contra `ProjectileTntSystem::getEndCrystals()`).
   - Al comprobar `curDimId == DimensionId::TheEnd`:
     ```cpp
     if (curDimId == DimensionId::TheEnd) {
         // Si no hay ninguna Dragona viva y el portal del podio está activo, sincronizar dragonKilled
         bool anyDragonAlive = false;
         for (const auto& m : mobManager.mobs) {
             if (m.type == MobType::EnderDragon && !m.isDying) {
                 anyDragonAlive = true;
                 break;
             }
         }
         if (!anyDragonAlive && Block::mEndPortal &&
             region.getBlockID(BlockPos(gEndDragonFight.podiumPos.x + 1, gEndDragonFight.podiumPos.y, gEndDragonFight.podiumPos.z)) == Block::mEndPortal->mID) {
             gEndDragonFight.dragonKilled = true;
         }

         std::vector<Vec3> cPosList;
         for (const auto& ec : ProjectileTntSystem::getEndCrystals()) {
             cPosList.emplace_back(ec.x, ec.y, ec.z);
         }
         if (gEndDragonFight.tryStartRespawn(cPosList)) {
             SoundEngine::playEvent("mob.enderdragon.growl", gEndDragonFight.podiumPos.x + 0.5f, gEndDragonFight.podiumPos.y + 2.0f, gEndDragonFight.podiumPos.z + 0.5f, 2.0f, 1.0f);
         }
     }
     ```
2. **En `renderer.cpp:8599-8630` (loop de `gEndDragonFight.tickRespawn`)**:
   - Antes de `tickRespawn` cuando `gEndDragonFight.respawnStage == EndDragonFight::RespawnStage::Start` (en `respawnTime == 0`), pre-cargar los chunks de los 10 pilares (`R = 42`, `acquireHeldChunk`) para que `SummoningPillars` nunca salte un pilar por chunk no cargado.
   - Cuando `gEndDragonFight.respawnStage` pase de `SummoningPillars` a `SummoningDragon` (o al concluir `End`), invocar `updateLightingAndRebuildChunks(c.getRegion(), gEndDragonFight.podiumPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));` para que el portal de salida desaparezca visualmente al instante, y emitir efecto de explosión (`SoundEngine::playEvent("random.explode", ...)` + `ParticleSystem::spawnExplode(...)`) al destruir los 4 cristales del borde y spawnear la nueva Dragona.

---

## Resumen de archivos a tocar por `@integrador` (Bugs 1, 2 y 3)
1. `handheld/src-client/win/renderer.cpp`:
   - Bug 1: `dimSwitchLoadElapsed` + limpiar `gGuiContext.loadingChunks = false` en L10663-10665 cuando `gGuiContext.state == GameState::InGame` (+ failsafe).
   - Bug 2: `tryUseEndGateway`, pre-carga de chunks del gateway en `onDragonKilled` (L8766), intercepción de `ThrownType::EnderPearl` (L9090) y entrada directa del jugador (L5936).
   - Bug 3: quitar `gEndDragonFight.arenaInitialized = false;` en L5423, sincronizar `dragonKilled` + feedback sonoro en L7348-7354, pre-cargar chunks de pilares y `updateLightingAndRebuildChunks` del podio durante `tickRespawn` (L8599-8630).
2. `handheld/src/common/world/level/dimension/end/EndDragonFight.{h,cpp}`:
   - Bug 2: `lastGatewayPos`, `hasLastGateway`, `peekNextGatewayPos()`, configurar `setExitPosition` al colocar el gateway.
   - Bug 3: detección de podio existente en `ensureEndArena` (sin deriva `+4`), aceptación de los 3 bloques por cada lado cardinal en `tryStartRespawn`, radio `4.8f` en `onRemoveCrystalsNear`.
