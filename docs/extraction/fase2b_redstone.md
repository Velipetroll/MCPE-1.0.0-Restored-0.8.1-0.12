# Fase 2B — Motor Redstone 1:1 (`CircuitSystem`, 14 Clases) y Reactivación de los 26 Bloques del Grupo A

> **Fuentes verificadas 1:1 (cero aproximaciones):**
> - `docs/extraction/blocks.md` (§6.2 y §7 Grupo A)
> - Desensamblado verificado en `reference/1.0.2.1/libminecraftpe.so`:
>   - `CircuitSystem` (`0x00dc75c0..0x00dc7ba0`): `evaluate`, `cacheValues`, `evaluateComponents`, `checkLocks`, `updateBlocks`, `updateIndividualBlock`, `createComponent`, `removeComponents`, `setStrength`, `getStrength`, `getDirection`, `hasDirectPower`, `isAvailableAt`, `invalidatePos`, `updateDependencies`.
>   - `CircuitSceneGraph` (`0x00dc347c..0x00dc62c0`): `update`, `add`, `remove`, `removeComponent`, `processPendingRemoves`, `processPendingAdds`, `processPendingUpdates`, `removeStaleRelationships`, `findRelationships`, `addIfPoweredBlockAt`, `invalidatePos`.
>   - 12 clases de componentes (`0x00dc7c68..0x00dcaef0`): `BaseCircuitComponent`, `ProducerComponent`, `ConsumerComponent`, `TransporterComponent`, `CapacitorComponent`, `RepeaterCapacitor`, `ComparatorCapacitor`, `RedstoneTorchCapacitor`, `PulseCapacitor`, `PistonConsumer`, `PoweredBlockComponent`, `BaseRailTransporter` — incluyendo todos los FourCC exactos de `getBaseType()` / `getInstanceType()`.
>   - Hooks exactos en bloques: `RedStoneWireBlock::onLoaded` (`0x00ccf1b8`), `RedstoneTorchBlock::installCircuit` (`0x00ccec00`), `RedstoneBlock::onLoaded` (`0x00cce38c`).
> - Código base MCPE 1.0.2.0 ya presente (comentado) en `Dimension.{h,cpp}`, `Level.cpp`, `Block.cpp:1316` y los 26 archivos de bloque del Grupo A.

---

## Objetivo de la Sub-fase 2B

1. Implementar las **14 clases** del motor de redstone `world/redstone/circuit/` con fidelidad 1:1 a MCPE 1.0.2.1.
2. Integrar `CircuitSystem` en `Dimension.{h,cpp}`, `Level.cpp`, `Block.cpp:1316` y en el bucle de ticks del juego (`renderer.cpp:6765-6796`, cada 2 game ticks = 1 redstone tick, `CIRCUIT_TICK_RATE = 2`).
3. Reactivar los **26 archivos de bloque del Grupo A** (`docs/extraction/blocks.md` §7), manteniendo guardas limpias donde algún bloque también interactúa con un `BlockEntity` que llega en 2C (`ComparatorBlockEntity`, `PistonBlockEntity`, `MusicBlockEntity`, `DaylightDetectorBlockEntity`, `ChestBlockEntity`, `DispenserBlockEntity`, `HopperBlockEntity`, `SkullBlockEntity`, `StructureBlockEntity`).
4. Mantener `cmake --build build -j$(nproc)` 100% verde.

---

## Paso 1: Estructura de Archivos bajo `handheld/src/common/world/redstone/circuit/`

Respetar las rutas exactas de `#include` que ya esperan los bloques del repo:
- `common/world/redstone/circuit/CircuitSystem.{h,cpp}`
- `common/world/redstone/circuit/components/CircuitComponentList.h`
- `common/world/redstone/circuit/components/CircuitTrackingInfo.h`
- `common/world/redstone/circuit/components/CircuitSceneGraph.{h,cpp}`
- `common/world/redstone/circuit/components/BaseCircuitComponent.{h,cpp}`
- `common/world/redstone/circuit/components/ProducerComponent.{h,cpp}`
- `common/world/redstone/circuit/components/ConsumerComponent.{h,cpp}`
- `common/world/redstone/circuit/components/TransporterComponent.{h,cpp}`
- `common/world/redstone/circuit/components/CapacitorComponent.{h,cpp}`
- `common/world/redstone/circuit/components/RepeaterCapacitor.{h,cpp}`
- `common/world/redstone/circuit/components/ComparatorCapacitor.{h,cpp}`
- `common/world/redstone/circuit/components/RedstoneTorchCapacitor.{h,cpp}`
- `common/world/redstone/circuit/components/PulseComponent.h` *(nombre de include usado en `ObserverBlock.cpp:16`!)* + `PulseCapacitor.{h,cpp}` *(hacer que `PulseComponent.h` incluya `PulseCapacitor.h` o defina `PulseCapacitor` directamente)*
- `common/world/redstone/circuit/components/PistonConsumer.{h,cpp}`
- `common/world/redstone/circuit/components/PoweredBlockComponent.{h,cpp}`
- `common/world/redstone/circuit/components/BaseRailTransporter.{h,cpp}`

*(Nota: en `ButtonBlock.cpp:18` hay un doble slash `#include "world/redstone//circuit/CircuitSystem.h"` → normalizar a `world/redstone/circuit/CircuitSystem.h` al descomentarlo).*

---

## Paso 2: Constantes FourCC Exactas (`getBaseType()` / `getInstanceType()`)

Verificadas instrucción por instrucción en `libminecraftpe.so`:

| Clase | `getBaseType()` (`uint64_t`) | `getInstanceType()` (`uint64_t`) | FourCC ASCII |
| :--- | :---: | :---: | :---: |
| `BaseCircuitComponent` | `0x43535343ULL` | `0x43535343ULL` | `'CSSC'` |
| `PoweredBlockComponent` | `0x43535042ULL` | `0x43535042ULL` | `'BPSC'` |
| `ProducerComponent` | `0x43535043ULL` | `0x43535043ULL` | `'CPSC'` |
| `ConsumerComponent` | `0x43534343ULL` | `0x43534343ULL` | `'CCSC'` |
| `TransporterComponent` | `0x43535452ULL` | `0x43535452ULL` | `'RTSC'` |
| `CapacitorComponent` | `0x43534341ULL` | `0x43534341ULL` | `'ACSC'` |
| `BaseRailTransporter` | `0x4D435052ULL` | `0x4D435052ULL` | `'RPCM'` |
| `PistonConsumer` | `0x43534343ULL` *(Consumer)* | `0x4D435049ULL` | `'IPCM'` |
| `PulseCapacitor` | `0x43534341ULL` *(Capacitor)* | `0x4D435043ULL` | `'CPCM'` |
| `RepeaterCapacitor` | `0x43534341ULL` *(Capacitor)* | `0x4D435252ULL` | `'RRCM'` |
| `ComparatorCapacitor` | `0x43534341ULL` *(Capacitor)* | `0x4D434352ULL` | `'RCCM'` |
| `RedstoneTorchCapacitor` | `0x43534341ULL` *(Capacitor)* | `0x4D435443ULL` | `'CTCM'` |

---

## Paso 3: Especificación 1:1 de Cada Clase del Motor Redstone

### 3.1 `CircuitComponentList` y `CircuitTrackingInfo`
- **`CircuitComponentList::Item`**:
  ```cpp
  struct Item {
      BaseCircuitComponent* mComponent = nullptr;
      int mDampening = 0;
      BlockPos mPos;
      FacingID mDirection = Facing::NOT_DEFINED;
      bool mDirectlyPowered = false;
      int mData = 0;
  };
  ```
  - Envuelve `std::vector<Item> mComponents;` con `add`, `push_back`, `removeSource(const BlockPos&, const BaseCircuitComponent*)`, `size`, `begin`, `end`, `clear`.
- **`CircuitTrackingInfo`**:
  ```cpp
  struct Entry {
      BaseCircuitComponent* mComponent = nullptr;
      BlockPos mPos;
      FacingID mDirection = Facing::NOT_DEFINED;
      uint64_t mTypeID = 0;
  };
  class CircuitTrackingInfo {
  public:
      Entry mCurrent;
      Entry mPower;
      Entry mNearest;
      Entry m2ndNearest;
      int mDampening = 0;
      bool mDirectlyPowered = false;
      int mData = 0;
  };
  ```

### 3.2 `BaseCircuitComponent` (`0x00dc7c69`)
- Miembros:
  - `CircuitComponentList mSources;`
  - `bool mIgnoreFirstUpdate = false;`
  - `bool mIsFirstTime = true;`
  - `bool mNeedsUpdate = false;`
  - `BlockPos mChunkPosition;`
  - `bool mShouldEvaluate = true;`
  - `int mStrength = 0;`
  - `FacingID mDirection = Facing::NOT_DEFINED;`
  - `bool mAllowPowerUp = false;`
  - `bool mAllowPowerDown = true;`
  - `bool mRemoved = false;`
- Métodos virtuales y helpers:
  - `virtual int getStrength() const { return mStrength; }`
  - `virtual FacingID getDirection() const { return mDirection; }`
  - `virtual void setStrength(int strength) { mStrength = strength; }`
  - `virtual void setDirection(FacingID direction) { mDirection = direction; }`
  - `virtual bool consumePowerAnyDirection() { return false; }`
  - `virtual bool canSourcePower() { return false; }`
  - `virtual bool canConsumerPower() { return false; }`
  - `virtual bool canStopPower() { return false; }`
  - `virtual void setStopPower(bool) {}`
  - `virtual uint64_t getBaseType() const { return 0x43535343ULL; }`
  - `virtual uint64_t getInstanceType() const { return 0x43535343ULL; }`
  - `virtual void removeSource(const BlockPos& posSource, const BaseCircuitComponent* pComponent);`
  - `virtual bool addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered);`
  - `virtual bool allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered);`
  - `virtual void checkLock(CircuitSystem& system, const BlockPos& pos) {}`
  - `virtual bool evaluate(CircuitSystem& system, const BlockPos& pos) { return false; }`
  - `virtual void cacheValues(CircuitSystem& system, const BlockPos& pos) {}`
  - `virtual void updateDependencies(CircuitSceneGraph& graph, const BlockPos& pos) {}`
  - `virtual bool allowIndirect() { return false; }`
  - `virtual bool isHalfPulse() { return false; }`
  - `virtual bool hasSource(BaseCircuitComponent& source);`
  - `virtual bool hasChildrenSource() { return false; }`
  - `virtual bool isSecondaryPowered() { return false; }`
  - Helpers: `calculateValue(CircuitSystem&)`, `trackPowerSource(const CircuitTrackingInfo&, int dampening, bool directlyPowered, int data = 0)`, `hasDirectPower()`, `setAllowPowerUp(bool)`, `setAllowPowerDown(bool)`, `setRemoved()`, `isRemoved()`, `clearFirstTimeFlag()`, `isFirstTime()`.
- **`calculateValue()`** (`0x00dc7f21`): recorre `mSources`, calcula `val = std::max(0, src.mComponent->getStrength() - src.mDampening)` y toma el máximo (`0..15`).

### 3.3 Los 11 Componentes Derivados
1. **`ProducerComponent`** (`'CPSC'`):
   - Miembros: `int mNextStrength = 0`, `bool mAttachedAllowed = false`, `bool mStopPower = false`.
   - `setStrength(int strength)`: guarda `mNextStrength = strength` (y `mStrength = strength` si `isFirstTime()`).
   - `allowAttachments(bool b)` (`0x00dc8f91`): `mAttachedAllowed = b`.
   - `allowConnection(...)` (`0x00dc8f97`): retorna `true` si `mAttachedAllowed` o destino es `Transporter`/`Consumer`/`Capacitor`/`PoweredBlock` conectado en dirección válida.
   - `evaluate(...)` (`0x00dc8fbf`): `bool changed = (mStrength != mNextStrength); mStrength = mNextStrength; return changed;`.
   - `canSourcePower() { return true; }`.

2. **`ConsumerComponent`** (`'CCSC'`):
   - Miembros: `bool mSecondaryPowered = false`, `bool mPropagatePower = false`, `bool mPromotedToProducer = false`, `bool mAcceptHalfPulse = false`.
   - `setPropagatePower(bool b)` (usado por `RedstoneLampBlock`, `NoteBlock`).
   - `setAcceptHalfPulse(bool b)` (usado por `DoorBlock`, `TrapDoorBlock`).
   - `isSecondaryPowered() { return mSecondaryPowered; }`, `canConsumerPower() { return true; }`, `canSourcePower() { return mPropagatePower; }`.
   - `addSource(...)` (`0x00dc8abd`): registra fuentes (`Producer`, `Capacitor`, `Transporter`, `PoweredBlock` con `bDirectlyPowered` o propagación); llama `trackPowerSource(...)`.
   - `evaluate(...)` (`0x00dc8a47`): calcula fuerza máxima de `mSources` (respetando `isHalfPulse()` si `!mAcceptHalfPulse`), actualiza `mSecondaryPowered` si la fuente ganadora no es `mDirectlyPowered`, retorna `true` si `mStrength` cambió.

3. **`PistonConsumer`** (hereda `ConsumerComponent`, instance `'IPCM'`):
   - Miembro: `FacingID mBlockedFace = Facing::NOT_DEFINED;`.
   - `setBlockPowerFace(FacingID blockFace)` (`0x00dc8ce1`): `mBlockedFace = blockFace`.
   - `consumePowerAnyDirection() { return true; }`.
   - `allowConnection(...) { return false; }` (`0x00dc8cff`: pistones no propagan energía).
   - `addSource(...)` (`0x00dc8d05`): ignora fuentes provenientes desde la cara frontal `mBlockedFace` (evita que un pistón se auto-alimente por su cabeza extendida) y acepta el resto vía `ConsumerComponent::addSource`.

4. **`PoweredBlockComponent`** (`'BPSC'`):
   - Ctor `PoweredBlockComponent(unsigned char allowAsPowerSource)` (`0x00dc8da5`): `mPromotedToProducer = (allowAsPowerSource != 0)`.
   - `canConsumerPower() { return true; }`, `hasChildrenSource() { return true; }`, `evaluate(...) { return false; }`.
   - `allowConnection(...)` (`0x00dc8dcd`): permite conectar a `Transporter`/`Consumer`/`Capacitor`/`BaseRailTransporter` (pero no de `PoweredBlock` a otro `PoweredBlock` directamente — evita propagación infinita entre bloques sólidos!).
   - `addSource(...)` (`0x00dc8dfd`): si la fuente es `Producer`/`Capacitor` con conexión directa, marca `bDirectlyPowered = true` (bloque fuertemente energizado, puede alimentar polvo de redstone); si viene de `Transporter` (polvo apuntando al bloque), marca `bDirectlyPowered = false` (bloque débilmente energizado: puede activar consumidores/repetidores/comparadores pero NO polvo de redstone).

5. **`TransporterComponent`** (`'RTSC'` — `RedStoneWireBlock`):
   - Miembro: `int mNextStrength = 0;`.
   - `canConsumerPower() { return true; }`.
   - `cacheValues(...)` (`0x00dcae59`): calcula `mNextStrength = max(0, src.strength - src.dampening)` sobre `mSources`.
   - `evaluate(...)` (`0x00dcae93`): `bool changed = (mStrength != mNextStrength); mStrength = mNextStrength; return changed;`.
   - `addSource(...)` (`0x00dcad75`): añade fuentes directas (`Producer`, `Capacitor`, `PoweredBlock` fuertemente energizado) o `Transporter` vecino con `dampening += 1` (atenuación -1 por bloque, hasta máximo 15 bloques!).
   - `allowConnection(...)` (`0x00dca885`): conecta con `Transporter`, `Consumer`, `Capacitor`, `PistonConsumer`, `PoweredBlock`, `BaseRailTransporter`.

6. **`BaseRailTransporter`** (`'RPCM'` — `PoweredRailBlock` / `ActivatorRailBlock`):
   - `enum class RailType { Activator = 0, Power = 1 };` (usado en `BaseRailBlock.cpp:238,241`).
   - `void setType(RailType type) { mRailType = type; }`, `RailType getType() const { return mRailType; }`.
   - `allowConnection(...)` (`0x00dc8079`): solo conecta con otro `BaseRailTransporter` del MISMO `RailType`.
   - `addSource(...)` (`0x00dc80d9`): acepta energía de fuentes directas (`Producer`, `Capacitor`, `PoweredBlock`, `Transporter`) y propaga a lo largo de raíles del mismo tipo hasta distancia **`9`** (`0x00dc82c6`: `cmp r1, #9` → 8 raíles adicionales + origen = 9 bloques!).
   - `evaluate(...)` (`0x00dc830f`): si alguna fuente tiene `strength > dampening`, enciende con `mData` / `SIGNAL_MAX` (`15`), si no `0`; retorna `changed`.

7. **`CapacitorComponent`** (`'ACSC'`):
   - Base de todos los capacitores; `virtual FacingID getPoweroutDirection() const { return Facing::NOT_DEFINED; }`.

8. **`RepeaterCapacitor`** (hereda `CapacitorComponent`, instance `'RRCM'`):
   - `enum class States { OFF = 0, ON = 1, OFF_LOCKED = 2, ON_LOCKED = 3 };`
   - Miembros: `States mOnStates[5]` (buffer de delay 1..4 redstone ticks), `int mInsertAt = 0`, `bool mPowered = false`, `bool mNextPower = false`, `bool mLocked = false`, `bool mPulse = false`, `bool mNextPulse = false`, `int mPulseCount = 0`, `int mDelay = 0` (0..3 → 1..4 redstone ticks), `CircuitComponentList mSideComponents`.
   - `setDelay(int delay)` (`0x00dca24c`): `delay` clamp `0..3` (1..4 redstone ticks = 2..8 game ticks; nota: `RepeaterBlock.cpp:43` pasa `delay` en `0..3` y el binario en `0xdca24c` ajusta rango `0..3` si se pasa `1..4` o `0..3`: soportar `mDelay = Math::clamp(delay, 0, 3)`).
   - `getPoweroutDirection() const`: `Facing::OPPOSITE_FACING[mDirection]`.
   - `allowConnection(...)`: solo permite salida en dirección `getPoweroutDirection()`.
   - `addSource(...)`: si la fuente entra por detrás (`mDirection`) → añade a `mSources`; si entra por los laterales y es otro `RepeaterCapacitor` o `ComparatorCapacitor` → añade a `mSideComponents` (para bloqueo lateral!).
   - `checkLock(...)` (`0x00dca598`): si algún componente en `mSideComponents` tiene `getStrength() > dampening`, `mLocked = true` y congela `mOnStates[]` al estado actual.
   - `cacheValues(...)` (`0x00dca5d1`): evalúa entrada trasera `mNextPower = (calculateValue() > 0)`.
   - `evaluate(...)` (`0x00dca261`): si `!mLocked`, desplaza buffer de retardo según `mDelay` (con `delayPulse`/`extendPulse`/`alternatePulse`), actualiza `mPowered` y `mStrength = mPowered ? 15 : 0`; retorna `changed`.

9. **`ComparatorCapacitor`** (hereda `CapacitorComponent`, instance `'RCCM'`):
   - `enum class Mode { COMPARE_MODE = 0, SUBTRACT_MODE = 1 };` (usado en `ComparatorBlock.cpp:65,187`).
   - Miembros: `int mRearAnalogStrength = -1`, `int mSideAnalogStrengthRight = -1`, `int mSideAnalogStrengthLeft = -1`, `int mOldStrength = 0`, `Mode mMode = Mode::COMPARE_MODE`, `int mRearStrength = 0`, `int mSideStrengths = 0`, `CircuitComponentList mSideComponents`.
   - Métodos requeridos por `ComparatorBlock.cpp`:
     - `setMode(Mode mode)`, `isSubtractMode() const`, `getOldStrength() const`, `setCachedStrength(int strength)` (`mStrength = mOldStrength = strength;`), `setAnalogStrength(int strength, FacingID dir)`, `clearAnalogStrength(FacingID dir)`, `GetRearStrength()`, `GetSideStrength()`.
   - `cacheValues(...)` (`0x00dc88c4`): calcula `mRearStrength = max(mSources)` y `mSideStrengths = max(mSideComponents)`.
   - `evaluate(...)` (`0x00dc8818`):
     - `mOldStrength = mStrength;`
     - `rear = (mRearAnalogStrength != -1) ? mRearAnalogStrength : mRearStrength;` (si ambos existen, el mayor cuando hay señal directa o analog según `ComparatorBlockEntity` en 2C).
     - `side = std::max(mSideStrengths, std::max(mSideAnalogStrengthRight, mSideAnalogStrengthLeft))` (cuando >= 0).
     - En `SUBTRACT_MODE`: `mStrength = std::max(0, rear - side)`.
     - En `COMPARE_MODE`: `mStrength = (side > rear) ? 0 : rear`.
     - Retorna `mStrength != mOldStrength`.

10. **`RedstoneTorchCapacitor`** (hereda `CapacitorComponent`, instance `'CTCM'`):
    - Miembros: `struct State { bool mOn; bool mHalfFrame; bool mChanged; } mState[2];` (`mState[0]` actual, `mState[1]` siguiente), `int mSelfPowerCount = 0`, `bool mCanReigniteFromBurnout = false`, `int mBurnoutTimer = 0`.
    - `setOn(bool bOn, bool bLoading)` (`0x00dc9694`): inicializa estado encendido/apagado (`mState[0].mOn = bOn`).
    - `getStrength() const` (`0x00dc96b6`): `mState[0].mOn ? Redstone::SIGNAL_MAX : Redstone::SIGNAL_NONE`.
    - `isHalfPulse()` (`0x00dc9325`): `mState[0].mHalfFrame`.
    - `allowConnection(...)`: no retroalimenta el bloque al que está anclada (`mDirection`), alimenta todas las demás direcciones y el bloque sólido encima (`Facing::UP`).
    - `cacheValues(...)` (`0x00dc932b`): consulta señal entrante del bloque de soporte (inversión: `nextOn = (inputStrength == 0)`), con control de burnout (`mSelfPowerCount >= 16` → apaga temporalmente).
    - `evaluate(...)` (`0x00dc9674`): promueve `mState[1]` → `mState[0]`, retorna `mState[0].mChanged`.

11. **`PulseCapacitor`** (hereda `CapacitorComponent`, instance `'CPCM'` — `ObserverBlock`):
    - Miembros: `bool mPowered = false`, `bool mNewPowered = false`.
    - `setStrength(int strength)` (`0x00dc9083`): `mNewPowered = (strength != 0)`.
    - `getStrength() const` (`0x00dc908f`): `mPowered ? Redstone::SIGNAL_MAX : Redstone::SIGNAL_NONE`.
    - `getPoweroutDirection() const` (`0x00dc9065`): `Facing::OPPOSITE_FACING[mDirection]`.
    - `allowConnection(...)` (`0x00dc903d`): solo permite salida por `getPoweroutDirection()`.
    - `evaluate(...)` (`0x00dc9071`): `bool changed = (mPowered != mNewPowered); mPowered = mNewPowered; mNewPowered = false; return changed;` *(emite pulso exacto de 1 redstone tick!)*.

### 3.4 `CircuitSceneGraph` (`0x00dc347d..0x00dc62c0`)
- Contenedores:
  - `std::unordered_map<BlockPos, Unique<BaseCircuitComponent>> mAllList;` (componentes activos por posición; usar `BlockPos` hash).
  - `std::unordered_map<BlockPos, PendingEntry> mPendingAdds;`
  - `std::unordered_map<BlockPos, PendingEntry> mPendingUpdates;`
  - `std::vector<PendingEntry> mPendingRemoves;`
  - `std::unordered_map<BlockPos, std::vector<BlockPos>> mActiveComponentsPerChunk;` (mapeado por `ChunkPos` / `BlockPos(cx<<4, 0, cz<<4)` para `updateBlocks`).
- `update(BlockSource* region)` (`0x00dc4d34`):
  1. `processPendingRemoves()`
  2. `processPendingAdds()`
  3. Si `!mPendingUpdates.empty()`:
     - `removeStaleRelationships()`
     - Para cada `PendingEntry` en `mPendingUpdates`: si `entry.mComponent`, ejecutar `findRelationships(entry.mPos, entry.mComponent, region)`
     - Limpiar `mPendingUpdates`
     - Para cada `(pos, comp)` en `mAllList`: `comp->updateDependencies(*this, pos)`.
- **`findRelationships(const BlockPos& pos, BaseCircuitComponent* producerTarget, BlockSource* region)`** (`0x00dc4fc1`):
  - BFS/DFS desde cada fuente (`Producer`, `Capacitor`) propagando a vecinos en las 6 direcciones (`Facing::DIRECTION[0..5]`):
    - Para polvo (`TransporterComponent`): además de los 4 vecinos horizontales, sube/baja en escalón `±1 Y` si no está bloqueado por bloque sólido arriba (`region->isSolidBlockingBlock`).
    - Para bloques sólidos adyacentes a fuentes/polvo: llama `addIfPoweredBlockAt(*region, neighborPos)` (`0x00dc5e2d`) si es `isSolid()` y no tiene `BlockProperty::Power_NO`.
    - Para cada vecino con componente `target`: consulta `current->allowConnection(*this, info, directlyPowered)` y luego `target->addSource(*this, info, dampening, directlyPowered)`. Si retorna `true` y `dampening < 15`, continúa recorriendo desde `target` (con guarda contra ciclos / mejor `dampening`).

### 3.5 `CircuitSystem` (`0x00dc75c0..0x00dc7ba0`)
- Miembros:
  - `bool mLockGraph = false;`
  - `CircuitSceneGraph mSceneGraph;`
  - `bool mHasBeenEvaluated = false;`
- API pública exacta (verificada contra binary + 26 bloques):
  - `void evaluate();` (`cacheValues()` → `evaluateComponents(true)` → `evaluateComponents(false)` → `checkLocks()` → `mHasBeenEvaluated = true;`)
  - `void updateDependencies(BlockSource* region);` (`mSceneGraph.update(region);`)
  - `void updateBlocks(BlockSource& region, const BlockPos& chunkPos);` (recorre componentes del chunk — o todos si se llama globalmente — y cuando `bStrengthChanged || isFirstTime`, llama `block->onRedstoneUpdate(region, pos, comp->getStrength(), isFirstTime)` y limpia `isFirstTime`/`bNeedsUpdate`).
  - `void lockGraph(bool bLock) { mLockGraph = bLock; }`
  - `template<typename T> T* create(const BlockPos& pos, BlockSource* pSource, FacingID direction = Facing::NOT_DEFINED);`
  - `template<typename T> T* getComponent(const BlockPos& pos);`
  - `void removeComponents(const BlockPos& pos);` (ignora si `mLockGraph`)
  - `void setStrength(const BlockPos& pos, int strength);`
  - `int getStrength(const BlockPos& pos);`
  - `FacingID getDirection(const BlockPos& pos);`
  - `bool hasDirectPower(const BlockPos& pos);`
  - `bool isAvailableAt(const BlockPos& pos);`
  - `void invalidatePos(const BlockPos& pos);`

---

## Paso 4: Integración en `Dimension`, `Level`, `Block.cpp` y `renderer.cpp`

1. **`handheld/src/common/world/level/dimension/Dimension.{h,cpp}`**:
   - Descomentar `CircuitSystem` forward decl/include, `Unique<CircuitSystem> mCircuitSystem`, `getCircuitSystem()`, inicialización `mCircuitSystem(make_unique<CircuitSystem>())`, y `mCircuitSystem->evaluate()` dentro de `Dimension::tickRedstone()` (`CIRCUIT_TICK_RATE = 2`).
2. **`handheld/src/common/world/level/Level.cpp`**:
   - Descomentar `#include "world/redstone/circuit/CircuitSystem.h"`.
3. **`handheld/src/common/world/level/block/Block.cpp`**:
   - Descomentar `#include "world/redstone/circuit/CircuitSystem.h"` (`L28`) y `region.getDimension().getCircuitSystem().removeComponents(pos);` en `Block::onRemove` (`L1316`).
   - En `BlockSource::setBlockAndData` / colocación de bloques sólidos vecinos a redstone: llamar `dimension.getCircuitSystem().invalidatePos(pos)` cuando cambia un bloque no-redstone para que `CircuitSceneGraph` recalcule bloques sólidos energizados (`PoweredBlockComponent`).
4. **`handheld/src-client/win/renderer.cpp` (`L6765-6796`, bucle de ticks 20 Hz)**:
   - Después de `lc->tickBlocks` / `tickPendingTicks`:
     ```cpp
     Dimension& dim = reg.getDimension();
     dim.getCircuitSystem().updateDependencies(&reg);
     dim.tickRedstone();
     for (int dx = -3; dx <= 3; ++dx) {
         for (int dz = -3; dz <= 3; ++dz) {
             LevelChunk* lc = reg.getChunk(ChunkPos(pcx + dx, pcz + dz));
             if (!lc || lc->getState() != ChunkState::Loaded) continue;
             dim.getCircuitSystem().updateBlocks(reg, BlockPos(lc->getPosition(), 0));
         }
     }
     ```
   - Como `WorldTickBlockListener` ya captura todos los cambios de `setBlockAndData` en `sWorldTickChangedBlocks`, las actualizaciones visuales de lámparas, polvo, puertas, repetidores y antorchas reconstruirán sus chunks automáticamente!

---

## Paso 5: Reactivación de los 26 Bloques del Grupo A (`docs/extraction/blocks.md` §7)

Reactivar los bloques del Grupo A en `handheld/src/common/world/level/block/`:

| Archivo | Qué reactivar en 2B | Notas / Dependencias 2C |
| :--- | :--- | :--- |
| `RedStoneWireBlock.cpp` | `onLoaded` → `circuit.create<TransporterComponent>(pos, &region, Facing::DOWN)`; `onPlace` llama `onLoaded`; `onRedstoneUpdate` actualiza data `strength & 0xF` con `circuit.lockGraph(true/false)`. Eliminar el hack ad-hoc `_updatePower` para evitar doble propagación conflictiva (o conservar `getSignal` leyendo `region.getData(pos)`). | — |
| `RedstoneTorchBlock.cpp` | `installCircuit(region, pos, bLoading)` 1:1 (`0x00ccec00`): `create<RedstoneTorchCapacitor>` + `setOn(isLit, bLoading)`; `onPlace` llama `installCircuit(region, pos, false)`; `onRedstoneUpdate` con `lockGraph(true/false)`. | Partículas `animateTick` en 2C/3 |
| `RedstoneBlock.cpp` | `onLoaded` 1:1 (`0x00cce38c`): `create<ProducerComponent>(pos, &region, Facing::NOT_DEFINED)` con `setStrength(15)`, `allowAttachments(true)`, `setAllowPowerUp(true)`. | — |
| `RepeaterBlock.cpp` | Descomentar `CircuitSystem`/`RepeaterCapacitor` en `updateDelay`, `onPlace`, `onLoaded`. | `animateTick` partículas opcional |
| `DiodeBlock.cpp` | Descomentar `CircuitSystem` en `onRedstoneUpdate` (`lockGraph`), `getInputSignal`, `checkTickOnNeighbor` (`BlockTickingQueue`). | — |
| `ComparatorBlock.cpp` | Descomentar `CircuitSystem`/`ComparatorCapacitor` en `use`, `_installCircuit`, `_refreshOutputState`. | Dejar comentado el cast a `ComparatorBlockEntity` (`L181`, `L211`) hasta 2C |
| `ObserverBlock.cpp` | Descomentar `CircuitSystem`/`PulseComponent.h` en `neighborChanged`, `onPlace`, `onLoaded`. | — |
| `LeverBlock.cpp` | Descomentar `CircuitSystem`/`ProducerComponent` en `use`, `onLoaded`, `onRemove`. | — |
| `ButtonBlock.cpp` | Descomentar `CircuitSystem`/`ProducerComponent`/`BlockTickingQueue` en `onLoaded`, `use`, `_checkPressed`, `_buttonPressed`, `_buttonUnpressed`. | — |
| `BasePressurePlateBlock.cpp` | Descomentar `CircuitSystem`/`ProducerComponent`/`BlockTickingQueue` en `entityInside`, `checkPressed`, `onLoaded`. | — |
| `RedstoneLampBlock.cpp` | Descomentar `CircuitSystem`/`ConsumerComponent`/`BlockTickingQueue` en `onRedstoneUpdate`, `onLoaded`, `tick`. | — |
| `DoorBlock.cpp` | Descomentar `CircuitSystem`/`ConsumerComponent` en `onRedstoneUpdate`, `onLoaded`. Quitar el hack `hasNeighborSignal` en `neighborChanged` si entra en conflicto con `CircuitSystem`. | — |
| `FenceGateBlock.cpp` | Descomentar `CircuitSystem`/`ConsumerComponent` en `onLoaded`. | — |
| `TrapDoorBlock.cpp` | Descomentar `CircuitSystem`/`ConsumerComponent` en `onLoaded`. | — |
| `TntBlock.cpp` | Descomentar `CircuitSystem`/`ConsumerComponent` en `onLoaded`. | `EntityFactory::createSpawnedEntity(PrimedTnt)` en 2C/3 (en `onRedstoneUpdate` puede emitir evento o usar callback) |
| `BaseRailBlock.cpp` | Descomentar `CircuitSystem`/`BaseRailTransporter`/`ConsumerComponent` en `_createCircuitComponent` y `onRedstoneUpdate`. | — |
| `PoweredRailBlock.cpp` / `ActivatorRailBlock.cpp` | Descomentar includes redstone/ticking si aplica. | — |
| `DetectorRailBlock.cpp` | Descomentar `CircuitSystem`/`ProducerComponent`/`BlockTickingQueue` en `onLoaded` y `handlePressed`. | `getComparatorSignal` con `ContainerComponent` en 3 |
| `DaylightDetectorBlock.cpp` | Descomentar `CircuitSystem`/`ProducerComponent` en `onLoaded`, `onRemove`, `updateSignalStrength` (si `LightLayer`/`SkyDarken` compila; si no, guardar limpio), `use`. | `DaylightDetectorBlockEntity` en 2C |
| `TripWireBlock.cpp` / `TripWireHookBlock.cpp` | Descomentar `CircuitSystem`/`ProducerComponent`/`BlockTickingQueue` en `onLoaded`, `calculateState` (`setStrength`). | `broadcastSoundEvent` opcional |
| `PistonBlock.cpp` / `PistonArmBlock.cpp` | Descomentar `CircuitSystem`/`PistonConsumer` en `PistonBlock::onLoaded` (creando `PistonConsumer` y llamando `setBlockPowerFace(facing)`). | Dejar `PistonBlockEntity` comentado hasta 2C |
| `NoteBlock.cpp` | Descomentar `CircuitSystem`/`ConsumerComponent` en `onLoaded` (`setPropagatePower(true)`). | `MusicBlockEntity` en 2C |
| `SlabBlock.cpp` / `StairBlock.cpp` | Descomentar includes `CircuitSystem`/`PoweredBlockComponent` si los necesitan. | — |

### `handheld/src/CMakeLists.txt`
- Añadir todos los `.cpp` y `.h` de `common/world/redstone/circuit/` y `common/world/redstone/circuit/components/` en el bloque común de `minecraftpe`.

---

## Checklist de Verificación para Auditoría 2B
1. `cmake --build build -j$(nproc)` verde con código `0`.
2. Los 12 FourCC de `getBaseType()`/`getInstanceType()` coinciden 1:1 con la tabla del Paso 2.
3. `CircuitSystem::evaluate()` ejecuta exactamente las 4 fases: `cacheValues` → `evaluateComponents(true)` (`Producer`+`Capacitor`) → `evaluateComponents(false)` (resto) → `checkLocks`.
4. `Dimension::tickRedstone()` evalúa cada `CIRCUIT_TICK_RATE` (2 ticks) y `renderer.cpp` llama `updateDependencies` + `tickRedstone` + `updateBlocks`.
5. `TransporterComponent` atenúa -1 por bloque (máx 15), `BaseRailTransporter` propaga hasta distancia 9 (8 raíles), `RepeaterCapacitor` soporta delay 1–4 + bloqueo lateral, `ComparatorCapacitor` soporta Compare/Subtract, `RedstoneTorchCapacitor` invierte con burnout, `PulseCapacitor` genera pulso de 1 tick, `PistonConsumer` bloquea su cara frontal.
6. Todos los 26 bloques del Grupo A tienen su cableado `CircuitSystem` activo y compilando sin regresiones.
