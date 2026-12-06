#pragma once

#include "client/gui/GuiContext.h"
#include <string>

class Container;
class Screen;

namespace ui1021 {

// Phase 5: Extracted MCPE 1.0.2.1 JSON-UI Inventory & Container Screens (Classic + Pocket profiles)
Screen* createInventoryScene1021(bool isCreative);
Screen* createWorkbenchScene1021(bool is2x2, const BlockCoordKey& pos);
Screen* createChestScene1021(const BlockCoordKey& primaryPos, bool isDouble, const BlockCoordKey& secondaryPos);
Screen* createEnderChestScene1021(const BlockCoordKey& storagePos, const BlockCoordKey& visualPos);
Screen* createHorseScene1021(int mobId, const BlockCoordKey& storagePos, const BlockCoordKey& visualPos);
Screen* createFurnaceScene1021(const BlockCoordKey& pos);
Screen* createAnvilScene1021(const BlockCoordKey& pos);
Screen* createEnchantingScene1021(const BlockCoordKey& pos);
Screen* createBrewingStandScene1021(const BlockCoordKey& pos);
Screen* createBeaconScene1021(const BlockCoordKey& pos);
Screen* createRedstoneContainerScene1021(const BlockCoordKey& pos, const std::string& title, int cols, int rows, Container* directContainer = nullptr);

} // namespace ui1021
