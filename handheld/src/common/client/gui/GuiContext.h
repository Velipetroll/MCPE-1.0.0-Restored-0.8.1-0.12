#pragma once

#include "world/entity/EntityDamageSource.h"
#include "world/item/ItemInstance.h"
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

class BlockSource;
class Font;
class Options;
class Player;
class Screen;

enum class GameState {
	StartMenu,
	InGame,
	Paused
};

struct BlockCoordKey {
	int x = 0;
	int y = 0;
	int z = 0;
	bool operator==(const BlockCoordKey& o) const { return x == o.x && y == o.y && z == o.z; }
};

struct BlockCoordHash {
	size_t operator()(const BlockCoordKey& k) const {
		size_t h = std::hash<int>()(k.x);
		h ^= std::hash<int>()(k.y) + 0x9e3779b9 + (h << 6) + (h >> 2);
		h ^= std::hash<int>()(k.z) + 0x9e3779b9 + (h << 6) + (h >> 2);
		return h;
	}
};

struct ChestData {
	std::array<ItemInstance, 27> slots;
};

struct FurnaceData {
	ItemInstance input;
	ItemInstance fuel;
	ItemInstance output;
	float burnTime = 0.0f;
	float burnDuration = 0.0f;
	float cookTime = 0.0f;
};

struct GuiContext {
	Font* font = nullptr;
	Options* options = nullptr;
	GameState state = GameState::StartMenu;
	Screen* currentScreen = nullptr;
	bool shouldQuit = false;
	bool loadingChunks = false;
	float loadingProgress = 0.0f;
	struct ChatMessage {
		std::string sender;
		std::string rawText;
		std::string formattedText;
		int age = 0;
		int maxAge = 200;
	};
	std::vector<ChatMessage> chatMessages;
	std::vector<std::string> chatHistory;
	void tickChatMessages();
	int windowWidth = 854;
	int windowHeight = 480;
	int guiWidth = 427;
	int guiHeight = 240;
	int guiScale = 2;
	float deltaTime = 0.016f;
	bool shiftDown = false;

	std::array<ItemInstance, 36> inventorySlots;
	std::array<ItemInstance, 4> armorSlots;
	int selectedHotbarSlot = 0;
	bool inventoryInitialized = false;
	bool isCreative = false;
	int health = 20;
	int xpLevel = 0;
	float xpProgress = 0.0f;
	int xpTotal = 0;
	uint32_t enchantSeed = 0x1337BEEF;
	Player* localPlayer = nullptr;
	int hudTickCount = 0;
	float hurtFlashTimer = 0.0f;
	int invulnerableTime = 0;
	int lastHurt = 0;
	int dmgSpill = 0;
	bool respawnRequested = false;
	bool sleepCompleteRequested = false;
	bool isSleeping = false;
	bool sleepEnterRequested = false;
	float sleepCamX = 0.0f;
	float sleepCamY = 0.0f;
	float sleepCamZ = 0.0f;
	float sleepCamYaw = 0.0f;
	int sleepStandX = 0;
	int sleepStandY = 0;
	int sleepStandZ = 0;
	std::vector<ItemInstance> pendingWorldDrops;

	int64_t worldTime = 1000;
	float worldTimeSubTick = 0.0f;
	bool hasBedSpawn = false;
	int bedSpawnX = 0;
	int bedSpawnY = 80;
	int bedSpawnZ = 0;
	std::string statusBannerText;
	float statusBannerTimer = 0.0f;
	bool hasBossBar = false;
	std::string bossName;
	float bossHealthFrac = 0.0f;
	bool playerHasWither = false;
	bool playerHasPoison = false;
	bool isRidingMount = false;
	bool isRidingJumpableMount = false;
	int riddenMobHealth = 0;
	int riddenMobMaxHealth = 0;
	float horseJumpCharge = 0.0f;

	std::string activeWorldDir = "./restore";
	std::string activeWorldName = "My World";
	int64_t activeWorldSeed = 0;
	bool worldOpenRequested = false;
	bool worldSaveAndCloseRequested = false;
	bool hasWorldLoaded = false;

	bool hasPlayerTransform = false;
	float playerX = 0.5f;
	float playerY = 80.0f;
	float playerZ = 0.5f;
	double playerYaw = 0.0;
	double playerPitch = 0.0;
	int playerDimension = 0;

	std::unordered_map<BlockCoordKey, ChestData, BlockCoordHash> chests;
	std::unordered_map<BlockCoordKey, FurnaceData, BlockCoordHash> furnaces;
	BlockSource* activeRegion = nullptr;
	int nextMapId = 1;

	bool pendingTeleport = false;
	float pendingTpX = 0.0f;
	float pendingTpY = 0.0f;
	float pendingTpZ = 0.0f;
	struct PendingMobSpawn { std::string type; float x = 0.0f; float y = 0.0f; float z = 0.0f; };
	std::vector<PendingMobSpawn> pendingMobSpawns;
	struct PendingSetBlock { int x = 0; int y = 0; int z = 0; int blockId = 0; int aux = 0; };
	std::vector<PendingSetBlock> pendingSetBlocks;

	void ensureInventoryInitialized();
	ItemInstance addItemToInventoryRemainder(const ItemInstance& item);
	bool addItemToInventory(const ItemInstance& item);
	void resetSurvivalStats();
	void syncXpFromPlayer();
	void resetXp();
	int applyDamage(int rawDamage, bool ignoreArmor = false, EntityDamageCause cause = EntityDamageCause::Override, bool isMobSource = false, int difficulty = 2);
	void addChatMessage(const std::string& msg);
	void executeCommand(const std::string& cmdLine);

	void setScreen(Screen* screen);
	void startGame();
	void pauseGame();
	void resumeGame();
	void quitToTitle();
	void requestQuit();

	std::function<void(const std::string& name, float volume, float pitch)> onPlayUISound;
	std::function<void(const std::string& eventName, float x, float y, float z)> onPlayIndividualSound;
	void playUISound(const std::string& name, float volume = 1.0f, float pitch = 1.0f) const {
		if (onPlayUISound) onPlayUISound(name, volume, pitch);
	}
	void playIndividualSound(const std::string& eventName, float x, float y, float z) const {
		if (onPlayIndividualSound) onPlayIndividualSound(eventName, x, y, z);
	}
};
