//Thanks learnopengl.com (losely based of some of that code)

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <atomic>
#include <csignal>
#include <world/level/Level.h>
#include <renderer/chunks/RenderChunkBuilder.h>
#include "world/level/dimension/Dimension.h"
#include "world/level/dimension/end/EndDragonFight.h"
#include "world/level/block/entity/EndGatewayBlockEntity.h"
#include "world/level/block/entity/SkullBlockEntity.h"
#include <renderer/game/RenderChunkRenderParameters.h>
#include "renderer/chunks/RenderChunk.h"
#include "renderer/renderer/Tessellator.h"
#include "world/level/chunk/ChunkSource.h"
#include "world/level/chunk/LevelChunk.h"
#include "renderer/texture/TextureAtlas.h"
#include "Shader.h"
#include <world/level/FoliageColor.h>
#include "renderer/renderer/RenderMaterialGroup.h"
#include "client/gui/GuiContext.h"
#include "client/gui/Screen.h"
#include "client/gui/ScreenFactory.h"
#include "client/gui/Options.h"
#include "locale/I18n.h"
#include "client/gui/Font.h"
#include "client/gui/Gui.h"
#include "client/gui/ChatScreen.h"
#include "client/gui/InventoryScreens.h"
#include "client/gui/StartMenuScreen.h"
#include "client/gui/DeathScreen.h"
#include "client/gui/InBedScreen.h"
#include "client/gui/GuiComponent.h"
#include "client/gui/WorldPersistence.h"
#include "client/game/WorldLighting.h"
#include "client/game/MobSystem.h"
#include "client/renderer/blockentity/BlockEntityRenderDispatcher.h"
#include "world/level/block/entity/BlockEntity.h"
#include "world/crafting/CraftingRecipes.h"
#include "world/level/storage/DBStorage.h"
#include "platform/threading/WorkerPool.h"
#include "world/phys/HitResult.h"
#include "world/Facing.h"
#include "world/attribute/AttributeInstance.h"
#include "world/attribute/SharedAttributes.h"
#include "world/effect/MobEffect.h"
#include "world/item/ArmorItem.h"
#include "world/entity/EntityDamageSource.h"
#include "world/entity/ParticleType.h"
#include "world/entity/item/ExperienceOrb.h"
#include "world/entity/player/Player.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "world/food/FoodConstants.h"
#include "world/item/FoodItemComponent.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/item/UseAnim.h"
#include "world/item/alchemy/Potion.h"
#include "world/level/block/CakeBlock.h"
#include "SoundEngine.h"
#include "ParticleSystem.h"
#include "ProjectileTntSystem.h"
#include "PaintingSystem.h"
#include "MinecartSystem.h"
#include "BoatSystem.h"
#include "world/item/ArmorItem.h"
#include "world/item/BlockPlanterItem.h"
#include "world/item/MinecartItem.h"
#include "world/level/block/BaseRailBlock.h"
#include "world/level/block/DetectorRailBlock.h"
#include "world/level/block/FireBlock.h"
#include "world/level/PortalForcer.h"
#include "world/level/block/PortalBlock.h"
#include "world/level/block/LevelEvent.h"
#include "world/level/block/NoteBlock.h"
#include "world/level/block/entity/MobSpawnerBlockEntity.h"
#include "world/level/block/entity/ChestBlockEntity.h"
#include "world/level/block/entity/FurnaceBlockEntity.h"
#include "world/level/block/entity/ChalkboardBlockEntity.h"
#include "world/level/Weather.h"
#include "world/level/BlockSourceListener.h"
#include "world/level/block/Block.h"
#include "world/redstone/circuit/CircuitSystem.h"
#include "world/level/block/BedBlock.h"
#include "world/level/block/DoorBlock.h"
#include "world/level/block/FenceBlock.h"
#include "world/level/block/TrapDoorBlock.h"
#include "world/level/block/FenceGateBlock.h"
#include "world/level/block/TorchBlock.h"
#include "world/level/block/VineBlock.h"
#include "world/level/block/LeverBlock.h"
#include "world/level/block/RotatedPillarBlock.h"
#include "world/level/block/SlabBlock.h"
#include "world/level/block/NetherReactor.h"
#include "world/level/block/HeavyBlock.h"
#include "world/level/block/entity/NetherReactorBlockEntity.h"
#include "world/level/block/entity/SignBlockEntity.h"
#include "world/level/BlockTickingQueue.h"
#include "world/Direction.h"
#include "world/level/GameType.h"
#include "world/level/material/Material.h"
#include "util/Random.h"
#include "nbt/NbtIo.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "util/StringByteInput.h"
#include "util/StringByteOutput.h"
#include "client/gui/ProgressScreen.h"
#include "util/PerfTimer.h"
#include "Renderer/Mesh.h"
#include "stb_image.h"
#include <chrono>
#include <cstdio>
#include <numeric>
#include <unordered_map>
#include <unordered_set>

bool gBenchChunksMode = false;
std::string gBenchWorldDir = "./worlds/__bench_tmp";
int64_t gBenchWorldSeed = 12345;
int gBenchWalkFrames = 180;


int screenx = 1600;
int screeny = 900;

static bool rendererIsUndeadMob(MobType t) {
	return t == MobType::Zombie || t == MobType::Skeleton || t == MobType::Husk || t == MobType::Stray ||
	       t == MobType::WitherSkeleton || t == MobType::PigZombie || t == MobType::ZombieVillager ||
	       t == MobType::ZombieHorse || t == MobType::SkeletonHorse;
}

static bool rendererIsArthropodMob(MobType t) {
	return t == MobType::Spider || t == MobType::CaveSpider || t == MobType::Silverfish || t == MobType::Endermite;
}

static GuiContext gGuiContext;
static Options gGuiOptions;
static Font gGuiFont;
static Gui gGuiHud;
static bool gCursorLocked = true;
static float gElderGhostTimer = 0.0f;
static EndDragonFight gEndDragonFight;

static void persistEndDragonFight(Level* level) {
	if (!level) return;
	CompoundTag root;
	gEndDragonFight.saveData(root);
	level->getLevelStorage().saveData("TheEnd", root);
}

static void restoreEndDragonFight(Level* level) {
	gEndDragonFight.reset();
	if (!level) return;
	std::string raw = level->getLevelStorage().loadData("TheEnd");
	if (raw.empty()) return;
	StringByteInput in(raw);
	Unique<CompoundTag> root = NbtIo::read(in);
	if (root) {
		gEndDragonFight.loadData(*root);
	}
}

static void updateGuiScale()
{
	int autoScale = 1;
	if (screenx >= 1000) autoScale = 4;
	else if (screenx >= 800) autoScale = 3;
	else if (screenx >= 400) autoScale = 2;

	int scale = (gGuiOptions.guiScale > 0) ? gGuiOptions.guiScale : autoScale;
	gGuiContext.windowWidth = screenx;
	gGuiContext.windowHeight = screeny;
	gGuiContext.guiScale = scale;
	gGuiContext.guiWidth = std::max(1, static_cast<int>(screenx / static_cast<float>(scale)));
	gGuiContext.guiHeight = std::max(1, static_cast<int>(screeny / static_cast<float>(scale)));
}

//Shader* sptr;

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glViewport(0, 0, width, height);//Set the height again
	screenx = width;
	screeny = height;
	updateGuiScale();
	if (gGuiContext.currentScreen) {
		gGuiContext.currentScreen->init(&gGuiContext, gGuiContext.guiWidth, gGuiContext.guiHeight);
	}

	glm::mat4 projection = glm::perspective(glm::radians(85.0f),
		(float)screenx / (float)screeny,
		0.1f, 1000.0f);

	//sptr->setMatrix4("projection", glm::value_ptr(projection));

}

class GLInput
{
public:
	virtual bool KeyDown(int key);
	virtual bool KeyUp(int key);
	virtual bool MouseDown(int key);
	virtual bool MouseUp(int key);
	virtual bool NewKeyDown(int key);
	virtual bool NewKeyUp(int key);
	virtual bool NewMouseDown(int key);
	virtual bool NewMouseUp(int key);
	void Clear();

	bool lookup_table[GLFW_KEY_LAST];
	int last_table[GLFW_KEY_LAST];
	bool mlookup_table[GLFW_MOUSE_BUTTON_LAST];
	int mlast_table[GLFW_MOUSE_BUTTON_LAST];
	float mouseXPos;
	float mouseYPos;
} glinput;

bool GLInput::KeyDown(int key)
{
	return lookup_table[key] == GLFW_PRESS;
}

bool GLInput::KeyUp(int key)
{
	return lookup_table[key] == GLFW_RELEASE;
}

bool GLInput::NewKeyDown(int key)
{
	return last_table[key] == 1;
}

bool GLInput::NewKeyUp(int key)
{
	return last_table[key] == -1;
}

bool GLInput::MouseDown(int key)
{
	return mlookup_table[key] == GLFW_PRESS;
}

bool GLInput::MouseUp(int key)
{
	return mlookup_table[key] == GLFW_RELEASE;
}

bool GLInput::NewMouseDown(int key)
{
	return mlast_table[key] == 1;
}

bool GLInput::NewMouseUp(int key)
{
	return mlast_table[key] == -1;
}

void GLInput::Clear()
{
	memset(mlast_table, 0, GLFW_MOUSE_BUTTON_LAST * sizeof(int));
	memset(last_table, 0, GLFW_KEY_LAST * sizeof(int));
}



struct CCTX
{
	std::atomic<bool> running;
	Level* level;
	Dimension* dim;
};

extern CCTX commandContext;

void char_callback(GLFWwindow* window, unsigned int codepoint)
{
	if (gGuiContext.currentScreen) {
		gGuiContext.currentScreen->charTyped(codepoint);
	} else if (gGuiContext.state == GameState::InGame && codepoint == '/') {
		ScreenFactory::openChat(&gGuiContext, "/");
	}
}

static std::atomic<bool> gSignalQuitRequested{false};

static void handleTerminationSignal(int) {
	gSignalQuitRequested.store(true, std::memory_order_relaxed);
}

static void window_close_callback(GLFWwindow* win) {
	gGuiContext.shouldQuit = true;
	if (win) {
		glfwSetWindowShouldClose(win, GLFW_TRUE);
	}
}

void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
	if (key == GLFW_KEY_F4 && action == GLFW_PRESS && (mods & GLFW_MOD_ALT)) {
		gGuiContext.shouldQuit = true;
		if (window) {
			glfwSetWindowShouldClose(window, GLFW_TRUE);
		}
		return;
	}
	if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
		if (gGuiContext.currentScreen) {
			if (!gGuiContext.currentScreen->handleBackEvent(true)) {
				gGuiContext.currentScreen->keyPressed(key);
			}
		} else if (gGuiContext.state == GameState::InGame) {
			gGuiContext.pauseGame();
		} else if (gGuiContext.state == GameState::Paused) {
			gGuiContext.resumeGame();
		}
		return;
	}
	if (action == GLFW_PRESS && gGuiContext.state == GameState::InGame && !gGuiContext.currentScreen) {
		if (key >= GLFW_KEY_1 && key <= GLFW_KEY_9) {
			gGuiHud.selectedSlot = key - GLFW_KEY_1;
			gGuiContext.selectedHotbarSlot = key - GLFW_KEY_1;
		} else if (key == GLFW_KEY_V) {
			gGuiContext.isCreative = !gGuiContext.isCreative;
			if (commandContext.level) {
				commandContext.level->getLevelData().setGameType(gGuiContext.isCreative ? GameType::Creative : GameType::Survival);
			}
			if (gGuiContext.localPlayer) {
				gGuiContext.localPlayer->setPlayerGameType(gGuiContext.isCreative ? GameType::Creative : GameType::Survival);
			}
			const int curHealth = gGuiContext.localPlayer ? gGuiContext.localPlayer->getHealth() : gGuiContext.health;
			if (!gGuiContext.isCreative && curHealth <= 0) {
				gGuiContext.resetSurvivalStats();
			}
			gGuiContext.addChatMessage(gGuiContext.isCreative ? "Mode: Creative (Double-Space to Fly)" : "Mode: Survival");
			return;
		} else if (key == GLFW_KEY_T) {
			ScreenFactory::openChat(&gGuiContext, "");
			return;
		} else if (key == GLFW_KEY_SLASH) {
			ScreenFactory::openChat(&gGuiContext, "/");
			return;
		} else if (key == GLFW_KEY_E) {
			ScreenFactory::openInventory(&gGuiContext);
			return;
		} else if (key == GLFW_KEY_F5) {
			// Exact 1:1 MinecraftClient::_toggleThirdPersonView (0x00dd685e): 0=First -> 1=Back -> 2=Front -> 0
			gGuiOptions.cyclePlayerViewPerspective();
			return;
		} else if (key == GLFW_KEY_O) {
			gGuiOptions.greedyMeshing = !gGuiOptions.greedyMeshing;
			gGuiContext.addChatMessage(gGuiOptions.greedyMeshing ? "Greedy Meshing: ON" : "Greedy Meshing: OFF");
			return;
		}
	}
	gGuiContext.shiftDown = (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
	                         glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS);
	if ((action == GLFW_PRESS || action == GLFW_REPEAT) && gGuiContext.currentScreen) {
		gGuiContext.currentScreen->keyPressed(key);
	}
	if (key == GLFW_KEY_0 && action == GLFW_PRESS) {
		static bool sWireframe = false;
		sWireframe = !sWireframe;
		glPolygonMode(GL_FRONT_AND_BACK, sWireframe ? GL_LINE : GL_FILL);
	}

	bool pressed = (action != GLFW_RELEASE);

	if (pressed != glinput.lookup_table[key])
	{
		glinput.last_table[key] = pressed ? 1 : -1;
		glinput.lookup_table[key] = pressed;
	}
}

static float gBowPullTime = 0.0f;
static bool gBowPulling = false;
static int gPlayerFireTicks = 0;

static std::string getBlockSoundTypeStr(BlockID bid) {
	if (bid > 0 && bid < Block::NUM_BLOCK_TYPES && BlockGraphics::mBlocks[bid]) {
		BlockSoundType st = BlockGraphics::mBlocks[bid]->getSoundType();
		if (st == BlockSoundType::Silent) return "";
		return BlockSoundTypeToString(st);
	}
	return "normal";
}

static void playBlockSoundEvent(const char* eventType, BlockID bid, float x, float y, float z) {
	std::string bst = getBlockSoundTypeStr(bid);
	if (!bst.empty()) {
		SoundEngine::playBlockSound(eventType, bst, x, y, z);
	}
}

struct FallingBlockEnt {
	float x, y, z, vy, startY;
	BlockID id;
	DataID data;
	bool creative;
};
static std::vector<FallingBlockEnt> sFallingBlocks;

mce::TextureGroup texgroup;

class Camera
{
public:
	glm::vec3 mPos = glm::vec3(0, 100, 0);
	glm::vec3 cameraFront = glm::vec3(0, -1, 0);
	glm::vec3 cameraMoveFront = glm::vec3(1, 0, 0);
	glm::vec3 cameraUp = glm::vec3(0, 1, 0);



	double lastX;
	double lastY;
	bool firstMouse = true;
	int mIgnoreMouseFrames = 0;
	double yaw = 0;
	double pitch = 0;

	BlockSource* mRegion;//commandContext.dim->getChunkSource()
	Level* mLevel;
	Vec3 mPosDelta;
	float mMaxAutoStep = 0.5625f;
	bool mCollidableMobNear = false;
	float mLastPenetration = 0;
	bool mHorizontalCollision = false;
	bool mVerticalCollision = false;
	bool mCollision = false;
	bool mStuckInCollider = false;
	bool mOnGround = false;
	bool mIsStuckInWeb = false;
	bool mNoGravity = false;
	bool mIsFlying = false;
	float mFallDistance = 0.0f;
	float mWalkDist = 0.0f;
	float mSmoothBob = 0.0f;
	float mSwingProgress = 0.0f;
	double mLastSpacePressTime = -1.0;
	float mTickAccum = 0.0f;
	glm::vec3 mPrevPos = glm::vec3(0.0f, 99.62f, 0.0f);
	glm::vec3 mCurrPos = glm::vec3(0.0f, 99.62f, 0.0f);
	float mPrevFeetY = 98.0f;
	float mCurrFeetY = 98.0f;
	float mRenderFeetY = 98.0f;
	float mPrevWalkDist = 0.0f;
	float mCurrWalkDist = 0.0f;
	float mPrevSmoothBob = 0.0f;
	float mCurrSmoothBob = 0.0f;
	float mTilt = 0.0f;
	float mPrevTilt = 0.0f;
	float mCurrTilt = 0.0f;
	int mHurtTime = 0;
	int mHurtDuration = 10;
	float mHurtDir = 0.0f;
	int mDeathTime = 0;
	float mAlpha = 0.0f;
	float mWalkAnimPos = 0.0f;
	float mPrevWalkAnimPos = 0.0f;
	float mCurrWalkAnimPos = 0.0f;
	float mWalkAnimSpeed = 0.0f;
	float mPrevWalkAnimSpeed = 0.0f;
	float mCurrWalkAnimSpeed = 0.0f;
	float mBodyYaw = 0.0f;
	float mPrevBodyYaw = 0.0f;
	float mCurrBodyYaw = 0.0f;
	glm::vec3 mCapePos = glm::vec3(0.0f);
	glm::vec3 mPrevCapePos = glm::vec3(0.0f);
	glm::vec3 mCurrCapePos = glm::vec3(0.0f);
	int mNextStepSound = 1;
	bool mWasInWater = false;
	bool mWasJumpHeld = false;
	int mFlyToggleTicks = 0;
	int mSprintTriggerTime = 0;
	float mLastForwardInput = 0.0f;
	bool mWasSneaking = false;
	int mAutoJumpTime = 0;
	float mFov = 1.0f;
	float mFovOld = 1.0f;
	int mUsingSlot = -1;
	int mEatSoundTicks = 0;
	int ridingMinecartId = 0;
	int ridingMobId = 0;
	int ridingBoatId = 0;
	bool mIsGliding = false;
	int mFallFlyTicks = 0;
	int mPendingFlyWallDamage = 0;
	int mPortalCooldown = 0;
	int mInsidePortalTime = 0;
	bool mPendingDimSwitch = false;
	DimensionId mPendingTargetDim = DimensionId::Overworld;
	bool mPendingViaEndPortal = false;
	std::unique_ptr<Player> mPlayer;

	void triggerSwing() {
		mSwingProgress = 0.001f;
	}
	//AABB* mLastHitBB;
	AABB mBB;
	std::vector<AABB> mSubBBs;
	//Vec2 mBBDim = { 0.6f, 1.8f }; // *** Def ***
	float mHeightOffset = 1.62f;
	Vec3 mSlideOffset = Vec3(0,0,0);
	bool mNoPhysics = false;

	BlockSource& getRegion() { return *mRegion; };
	Level& getLevel() { return *mLevel; };
	bool isStackable() { return false; };
	void moveBBs(const Vec3& pos);

	void move(const Vec3& posIn);

	Camera() : mRegion(nullptr), mLevel(nullptr), mPosDelta(0, 0, 0)
	{
		mBB.set(-0.3f, 98.0f, -0.3f, 0.3f, 99.8f, 0.3f);
		mPos = glm::vec3(0.0f, 98.0f + mHeightOffset, 0.0f);
		mPrevPos = mCurrPos = mPos;
		mPrevFeetY = mCurrFeetY = mRenderFeetY = 98.0f;
	}

	Camera(Level* level, Dimension* dim) : mPosDelta(0, 0, 0)
	{
		setWorld(level, dim);
		mBB.set(-0.3f, 98.0f, -0.3f, 0.3f, 99.8f, 0.3f);
		mPos = glm::vec3(0.0f, 98.0f + mHeightOffset, 0.0f);
		mPrevPos = mCurrPos = mPos;
		mPrevFeetY = mCurrFeetY = mRenderFeetY = 98.0f;
	}

	void setWorld(Level* level, Dimension* dim)
	{
		if (mLevel && mPlayer) {
			mLevel->unregisterActivePlayer(mPlayer.get());
		}
		gGuiContext.localPlayer = nullptr;
		mPlayer.reset();
		Level::setParticleCallback(nullptr);
		Level::setSoundCallback(nullptr);
		mUsingSlot = -1;
		mEatSoundTicks = 0;
		mSprintTriggerTime = 0;
		mLastForwardInput = 0.0f;
		mWasSneaking = false;
		mAutoJumpTime = 0;
		mFov = 1.0f;
		mFovOld = 1.0f;

		mLevel = level;
		mRegion = dim ? &dim->getBlockSourceDEPRECATEDUSEPLAYERREGIONINSTEAD() : nullptr;

		if (mLevel && mRegion) {
			Level::setParticleCallback([](ParticleType type, const Vec3& pos, const Vec3& dir, int data) {
				auto& ps = ParticleSystem::getParticles();
				if (ps.size() > 800) return;

				if (type == ParticleType::Terrain) {
					FullBlock fb = FullBlock::fromInt(data);
					const Block* blk = fb.id > 0 ? Block::mBlocks[fb.id] : nullptr;
					if (!blk) return;
					ParticleSystem::Particle p;
					ParticleSystem::initParticleBase(p, pos.x, pos.y, pos.z, 0.0f, 0.0f, 0.0f);
					// TerrainParticle::init (0x01167800..0x0116784e): mVel += dir * 0.2f
					p.vx += dir.x * 0.2f;
					p.vy += dir.y * 0.2f;
					p.vz += dir.z * 0.2f;
					p.type = ParticleSystem::ParticleType::Terrain;
					p.scale *= 0.5f;
					p.initScale = p.scale;
					p.gravity = 1.0f;
					if (const BlockGraphics* bg = (fb.id > 0 && fb.id < 256) ? BlockGraphics::mBlocks[fb.id] : nullptr) {
						const TextureUVCoordinateSet& uv = bg->getTexture(2, fb.data);
						float du = (uv._u1 - uv._u0) * 0.25f;
						float dv = (uv._v1 - uv._v0) * 0.25f;
						p.u0 = uv._u0 + ParticleSystem::rand01() * 3.0f * du;
						p.v0 = uv._v0 + ParticleSystem::rand01() * 3.0f * dv;
						p.u1 = p.u0 + du;
						p.v1 = p.v0 + dv;
						p.hasTexture = true;
					}
					float shade = 0.65f + ParticleSystem::rand01() * 0.35f;
					p.r = shade;
					p.g = shade;
					p.b = shade;
					p.a = 1.0f;
					ps.push_back(p);
				} else if (type == ParticleType::IconCrack) {
					int itemId = (data >> 16) & 0xFFFF;
					int itemAux = data & 0xFFFF;
					if (itemId <= 0) return;
					ItemInstance itemInst(itemId, 1, itemAux);
					if (itemInst.isNull()) return;
					std::string tex;
					uint32_t tint = 0xFFFFFFu;
					GuiComponent::getItemSpritePathAndTint(itemInst, tex, tint);
					if (tex.empty()) return;

					ParticleSystem::Particle p;
					ParticleSystem::initParticleBase(p, pos.x, pos.y, pos.z, dir.x, dir.y, dir.z);
					p.type = ParticleSystem::ParticleType::ItemBreak;
					p.scale *= 0.5f;
					p.initScale = p.scale;
					p.gravity = 1.0f;
					p.itemTexPath = tex;
					p.u0 = ParticleSystem::rand01() * 0.75f;
					p.v0 = ParticleSystem::rand01() * 0.75f;
					p.u1 = p.u0 + 0.25f;
					p.v1 = p.v0 + 0.25f;
					p.hasTexture = true;
					float shade = 0.85f + ParticleSystem::rand01() * 0.15f;
					p.r = (static_cast<float>((tint >> 16) & 0xFF) / 255.0f) * shade;
					p.g = (static_cast<float>((tint >> 8) & 0xFF) / 255.0f) * shade;
					p.b = (static_cast<float>(tint & 0xFF) / 255.0f) * shade;
					p.a = 1.0f;
					ps.push_back(p);
				} else if (type == ParticleType::Smoke) {
					ParticleSystem::spawnSmoke(pos.x, pos.y, pos.z, dir.x, dir.y, dir.z, 100);
				} else if (type == ParticleType::LargeSmoke) {
					ParticleSystem::spawnSmoke(pos.x, pos.y, pos.z, dir.x, dir.y, dir.z, 250);
				} else if (type == ParticleType::Explode) {
					ParticleSystem::spawnExplode(pos.x, pos.y, pos.z, dir.x, dir.y, dir.z);
				} else if (type == ParticleType::Flame) {
					ParticleSystem::spawnFlame(pos.x, pos.y, pos.z, dir.x, dir.y, dir.z);
				} else if (type == ParticleType::Heart) {
					ParticleSystem::spawnHeart(pos.x, pos.y, pos.z, dir.x, dir.y, dir.z);
				} else if (type == ParticleType::SnowballPoof) {
					ParticleSystem::spawnItemBreak(pos.x, pos.y, pos.z, "textures/items/snowball.png", 1);
				} else if (type == ParticleType::Bubble) {
					ParticleSystem::spawnBubble(pos.x, pos.y, pos.z, dir.x, dir.y, dir.z);
				} else if (type == ParticleType::Portal) {
					ParticleSystem::spawnPortal(pos.x, pos.y, pos.z, 1);
				} else if (type == ParticleType::RedDust) {
					ParticleSystem::spawnRedDust(pos.x, pos.y, pos.z);
				}
			});

			mPlayer = std::make_unique<Player>(*mLevel, gGuiContext.isCreative ? GameType::Creative : GameType::Survival);
			mPlayer->setRegion(*mRegion);
			mPlayer->mOnLevelUpSound = [this](float volume) {
				SoundEngine::playIndividualEvent("levelup", mCurrPos.x, mCurrPos.y, mCurrPos.z, volume, 1.0f, true);
			};
			mPlayer->mOnAddItem = [](const ItemInstance& item) {
				return gGuiContext.addItemToInventory(item);
			};
			mPlayer->mOnCompleteUsingItem = [this](const ItemInstance& completedItem) {
				if (mUsingSlot >= 0 && mUsingSlot < 9) {
					ItemInstance& slot = gGuiContext.inventorySlots[static_cast<size_t>(mUsingSlot)];
					if (completedItem.isNull() || completedItem.getStackSize() <= 0) {
						slot.setNull();
					} else {
						slot = completedItem;
					}
				}
				if (completedItem.getUseAnimation() == UseAnimation::Eat) {
					SoundEngine::playIndividualEvent("burp", mCurrPos.x, mCurrPos.y, mCurrPos.z);
				}
				if (mPlayer) {
					if (std::abs(mPlayer->mPos.x - mCurrPos.x) > 0.01f ||
					    std::abs(mPlayer->mPos.y - mCurrPos.y) > 0.01f ||
					    std::abs(mPlayer->mPos.z - mCurrPos.z) > 0.01f) {
						SoundEngine::playEvent("mob.endermen.portal", mCurrPos.x, mCurrPos.y, mCurrPos.z, 1.0f, 1.0f);
						teleportTo(mPlayer->mPos.x, mPlayer->mPos.y, mPlayer->mPos.z);
						SoundEngine::playEvent("mob.endermen.portal", mPlayer->mPos.x, mPlayer->mPos.y, mPlayer->mPos.z, 1.0f, 1.0f);
					}
				}
				mUsingSlot = -1;
			};
			gGuiContext.localPlayer = mPlayer.get();
			mLevel->registerActivePlayer(mPlayer.get());
			Level::setSoundCallback([](const std::string& name, const Vec3& pos, float volume, float pitch) {
				SoundEngine::playEvent(name, pos.x, pos.y, pos.z, volume, pitch);
			});
		}
	}

	void setDimension(Dimension* dim)
	{
		mRegion = dim ? &dim->getBlockSourceDEPRECATEDUSEPLAYERREGIONINSTEAD() : nullptr;
		if (mPlayer && mRegion) {
			mPlayer->setRegion(*mRegion);
		}
		mPortalCooldown = 20;
		mInsidePortalTime = 0;
		mPendingDimSwitch = false;
	}

	void syncPlayerTransform()
	{
		if (!mPlayer) return;
		if (mRegion) mPlayer->mRegion = mRegion;
		mPlayer->mPos = Vec3(mCurrPos.x, mCurrPos.y, mCurrPos.z);
		mPlayer->mPosPrev = Vec3(mPrevPos.x, mPrevPos.y, mPrevPos.z);
		mPlayer->mBB = mBB;
		mPlayer->mHeightOffset = mHeightOffset;
		mPlayer->mOnGround = mOnGround;
		mPlayer->mWasInWater = mWasInWater;
		mPlayer->mHorizontalCollision = mHorizontalCollision;
		mPlayer->mVerticalCollision = mVerticalCollision;
		mPlayer->mRot.y = static_cast<float>(yaw - 90.0);
		mPlayer->mRot.x = static_cast<float>(-pitch);
		mPlayer->mPosDelta = mPosDelta;
		mPlayer->mAbilities.mFlying = mIsFlying;
	}

	void setPositionAndLook(float x, float feetY, float z, double yawIn, double pitchIn)
	{
		mBB.set(x - 0.3f, feetY, z - 0.3f, x + 0.3f, feetY + 1.8f, z + 0.3f);
		mPos = glm::vec3(x, feetY + mHeightOffset, z);
		mPrevPos = mCurrPos = mPos;
		mPrevCapePos = mCurrCapePos = mCapePos = mPos;
		mPrevFeetY = mCurrFeetY = mRenderFeetY = feetY;
		mPrevWalkDist = mCurrWalkDist = mWalkDist = 0.0f;
		mPrevSmoothBob = mCurrSmoothBob = mSmoothBob = 0.0f;
		mPrevWalkAnimPos = mCurrWalkAnimPos = mWalkAnimPos = 0.0f;
		mPrevWalkAnimSpeed = mCurrWalkAnimSpeed = mWalkAnimSpeed = 0.0f;
		mPrevBodyYaw = mCurrBodyYaw = mBodyYaw = static_cast<float>(yawIn);
		mNextStepSound = 1;
		mWasInWater = false;
		mWasJumpHeld = false;
		mFlyToggleTicks = 0;
		mSprintTriggerTime = 0;
		mLastForwardInput = 0.0f;
		mWasSneaking = false;
		mAutoJumpTime = 0;
		mUsingSlot = -1;
		mEatSoundTicks = 0;
		ridingMinecartId = 0;
		ridingMobId = 0;
		ridingBoatId = 0;
		mTickAccum = 0.0f;
		mPosDelta = Vec3(0.0f, 0.0f, 0.0f);
		mFallDistance = 0.0f;
		mOnGround = false;
		mIsFlying = false;
		mIsGliding = false;
		mFallFlyTicks = 0;
		mHurtTime = 0;
		mHurtDuration = 0;
		mInsidePortalTime = 0;
		mHeightOffset = 1.62f;
		mSlideOffset = Vec3(0.0f, 0.0f, 0.0f);
		yaw = yawIn;
		pitch = pitchIn;
		if (pitch > 89.0) pitch = 89.0;
		if (pitch < -89.0) pitch = -89.0;
		glm::vec3 direction;
		direction.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
		direction.y = sin(glm::radians(pitch));
		direction.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
		cameraFront = glm::normalize(direction);
		direction.x = cos(glm::radians(yaw));
		direction.y = 0;
		direction.z = sin(glm::radians(yaw));
		cameraMoveFront = glm::normalize(direction);
		firstMouse = true;
		if (mPlayer) {
			mPlayer->setSprinting(false);
			mPlayer->stopUsingItem();
			syncPlayerTransform();
		}
	}

	void spawnAt(int wx, int wz)
	{
		Height topY = getRegion().getAboveTopSolidBlock(wx, wz, true, false);
		int dimMaxY = static_cast<int>(getRegion().getDimension().getHeight());
		if (topY < 1 || topY >= dimMaxY - 2) topY = 80;
		float sx = static_cast<float>(wx) + 0.5f;
		float feetY = static_cast<float>(topY) + 0.05f;
		float sz = static_cast<float>(wz) + 0.5f;
		setPositionAndLook(sx, feetY, sz, yaw, 0.0);
		mPortalCooldown = 20;
	}

	void spawnAtSurface()
	{
		spawnAt(0, 0);
	}

	void teleportTo(float x, float eyeY, float z)
	{
		float feetY = eyeY - mHeightOffset;
		mBB.set(x - 0.3f, feetY, z - 0.3f, x + 0.3f, feetY + 1.8f, z + 0.3f);
		mPos = glm::vec3(x, eyeY, z);
		mPrevPos = mCurrPos = mPos;
		mPrevCapePos = mCurrCapePos = mCapePos = mPos;
		mPrevFeetY = mCurrFeetY = mRenderFeetY = feetY;
		mSlideOffset = Vec3(0.0f, 0.0f, 0.0f);
		mTickAccum = 0.0f;
		mPosDelta = Vec3(0.0f, 0.0f, 0.0f);
		mFallDistance = 0.0f;
		mIsGliding = false;
		mFallFlyTicks = 0;
		mHurtTime = 0;
		mHurtDuration = 0;
		mInsidePortalTime = 0;
		mHeightOffset = 1.62f;
		syncPlayerTransform();
	}

	// Exact 1:1 MCPE 0.8.1 Entity::isInWater() + Level::checkAndHandleWater() (Entity.cpp L1167-1189, Level.cpp L173-234)
	bool isInWater(bool applyFlow = true)
	{
		AABB v10(mBB.min.x, mBB.min.y + 0.4f, mBB.min.z,
		         mBB.max.x, mBB.max.y - 0.4f, mBB.max.z);
		BlockSource& reg = getRegion();
		int v7 = Math::floor(v10.min.x);
		int v21 = Math::floor(v10.max.x + 1.0f);
		int v8 = Math::floor(v10.min.y);
		int v20 = Math::floor(v10.max.y + 1.0f);
		int v22 = Math::floor(v10.min.z);
		int v23 = Math::floor(v10.max.z + 1.0f);
		bool v9 = false;
		Vec3 v25(0.0f, 0.0f, 0.0f);
		for (int x = v7; x < v21; ++x) {
			for (int i = v8; i < v20; ++i) {
				for (int j = v22; j < v23; ++j) {
					BlockID bid = reg.getBlockID(x, i, j);
					const Block* blk = (bid > 0) ? Block::mBlocks[bid] : nullptr;
					if (blk && blk->getMaterial().isType(MaterialType::Water)) {
						int v11 = reg.getData(x, i, j);
						if (v11 > 7) v11 = 0;
						if (static_cast<float>(v20) >= (static_cast<float>(i + 1) - (static_cast<float>(v11 + 1) / 9.0f))) {
							if (applyFlow) {
								blk->handleEntityInside(reg, BlockPos(x, i, j), nullptr, v25);
							}
							v9 = true;
						}
					}
				}
			}
		}
		if (applyFlow) {
			float v14 = std::sqrt(v25.x * v25.x + v25.y * v25.y + v25.z * v25.z);
			if (v14 > 0.0f) {
				float v15 = 0.004f / v14;
				mPosDelta.x += v15 * v25.x;
				mPosDelta.y += v15 * v25.y;
				mPosDelta.z += v15 * v25.z;
			}
		}
		return v9;
	}

	// Exact 1:1 MCPE 0.8.1 Entity::isInLava() + Level::containsMaterial() (Entity.cpp L1190-1214, Level.cpp L597-638)
	bool isInLava()
	{
		AABB v11(mBB.min.x + 0.1f, mBB.min.y + 0.4f, mBB.min.z + 0.1f,
		         mBB.max.x - 0.1f, mBB.max.y - 0.4f, mBB.max.z - 0.1f);
		return getRegion().containsMaterial(v11, MaterialType::Lava);
	}

	// Exact 1:1 MCPE 0.8.1 Mob::onLadder() (Mob.cpp L835-844)
	bool onLadder()
	{
		int v2 = Math::floor(mCurrPos.x);
		int v3 = Math::floor(mBB.min.y);
		int v4 = Math::floor(mCurrPos.z);
		BlockSource& reg = getRegion();
		BlockID ladderId = Block::mLadder ? Block::mLadder->mID : BlockID(65);
		return reg.getBlockID(v2, v3, v4) == ladderId || reg.getBlockID(v2, v3 + 1, v4) == ladderId;
	}

	// Exact 1:1 MCPE 0.8.1 Entity::isFree(x, y, z) (Entity.cpp L1122-1150)
	bool isFree(float dx, float dy, float dz)
	{
		AABB v17 = mBB.cloneMove(Vec3(dx, dy, dz));
		BlockSource& reg = getRegion();
		return reg.fetchCollisionShapes(reg, v17, nullptr, false, nullptr).empty() && !reg.containsAnyLiquid(v17);
	}

	// Exact 1:1 MCPE Entity::checkTileCollisions()
	void checkTileCollisions()
	{
		int minX = Math::floor(mBB.min.x);
		int minY = Math::floor(mBB.min.y);
		int minZ = Math::floor(mBB.min.z);
		int maxX = Math::floor(mBB.max.x);
		int maxY = Math::floor(mBB.max.y);
		int maxZ = Math::floor(mBB.max.z);
		BlockSource& reg = getRegion();
		BlockID webId = Block::mWeb ? Block::mWeb->mID : BlockID(30);
		BlockID soulSandId = Block::mSoulSand ? Block::mSoulSand->mID : BlockID(88);
		BlockID cactusId = Block::mCactus ? Block::mCactus->mID : BlockID(81);
		bool hitSoulSand = false;
		for (int x = minX; x <= maxX; ++x) {
			for (int y = minY; y <= maxY; ++y) {
				for (int z = minZ; z <= maxZ; ++z) {
					BlockID bid = reg.getBlockID(x, y, z);
					if (bid == webId) {
						if (!(mIsFlying && gGuiContext.isCreative)) {
							mIsStuckInWeb = true;
							mFallDistance = 0.0f;
						}
						if (mPlayer && Block::mWeb) {
							mPlayer->mAbilities.mInstabuild = gGuiContext.isCreative;
							mPlayer->mAbilities.mFlying = mIsFlying;
							Block::mWeb->entityInside(reg, BlockPos(x, y, z), *mPlayer);
						}
					} else if (bid == soulSandId) {
						if (!hitSoulSand) {
							mPosDelta.x *= 0.4f;
							mPosDelta.z *= 0.4f;
							hitSoulSand = true;
						}
					} else if (bid == cactusId) {
						if (mPlayer && Block::mCactus) {
							Block::mCactus->entityInside(reg, BlockPos(x, y, z), *mPlayer);
						}
					}
				}
			}
		}
	}

	// Exact 1:1 MCPE 0.8.1 Entity::checkFallDamage() + Mob::causeFallDamage() (Entity.cpp L1600-1634, Mob.cpp L749-776)
	void checkFallDamage(float fdChange, bool onGroundNow)
	{
		if (onGroundNow) {
			if (mFallDistance <= 0.0f) {
				return;
			}
			BlockSource& reg = getRegion();
			int x = Math::floor(mCurrPos.x);
			int y = Math::floor(mCurrPos.y - 0.2f - mHeightOffset);
			int z = Math::floor(mCurrPos.z);
			BlockID tileID = reg.getBlockID(x, y, z);
			BlockID fenceId = Block::mFence ? Block::mFence->mID : BlockID(85);
			if (tileID == 0) {
				if (reg.getBlockID(x, y - 1, z) == fenceId) {
					tileID = reg.getBlockID(x, y - 1, z);
				}
			}
			BlockPos landingPos(x, y, z);
			const Block* landingBlk = (tileID > 0) ? Block::mBlocks[tileID] : nullptr;
			// SlimeBlock::onFallOn (0x00cd33c1): annul fallDistance unless sneaking
			if (Block::mSlimeBlock && tileID == Block::mSlimeBlock->mID && !isSneaking()) {
				mFallDistance = 0.0f;
				if (mPlayer && landingBlk) {
					landingBlk->onFallOn(reg, landingPos, mPlayer.get(), 0.0f);
				}
			}
			// FarmTile::fallOn(level, x, y, z, this, fallDistance) (FarmTile.cpp L86-90)
			if (tileID > 0 && Block::mFarmland && tileID == Block::mFarmland->mID) {
				if (reg.getLevel().getRandom().nextFloat() < (mFallDistance - 0.5f)) {
					BlockID dirtId = Block::mDirt ? Block::mDirt->mID : BlockID(3);
					reg.setBlock(x, y, z, dirtId, Block::UPDATE_ALL);
				}
			}
			// Mob::causeFallDamage(fallDistance) (Mob.cpp L760-775)
			int v3 = static_cast<int>(std::ceil(mFallDistance - 3.0f));
			if (v3 > 0 && !gGuiContext.isCreative && !mIsFlying) {
				SoundEngine::playEntitySound(v3 > 4 ? "fall.big" : "fall.small", "player",
				                             mCurrPos.x, mCurrPos.y, mCurrPos.z);
				int dealt = gGuiContext.applyDamage(v3, false, EntityDamageCause::Fall, false, gGuiOptions.difficulty);
				if (dealt > 0) {
					mHurtTime = 10;
					mHurtDuration = 10;
					mHurtDir = static_cast<float>((std::rand() % 2) * 180);
					SoundEngine::playEntitySound(mWasInWater ? "hurt.in.water" : "hurt", "player",
					                             mCurrPos.x, mCurrPos.y, mCurrPos.z);
				}
				if (tileID > 0) {
					std::string bst = getBlockSoundTypeStr(tileID);
					if (!bst.empty()) {
						SoundEngine::playInteractiveSound("fall", "player", bst,
						                                  mCurrPos.x, mCurrPos.y - 0.2f - mHeightOffset, mCurrPos.z);
					}
				}
			}
			mFallDistance = 0.0f;
		} else if (fdChange < 0.0f) {
			mFallDistance -= fdChange;
		}
	}

	bool isSneaking()
	{
		return gGuiContext.currentScreen == nullptr && (glinput.KeyDown(GLFW_KEY_LEFT_SHIFT) || glinput.KeyDown(GLFW_KEY_RIGHT_SHIFT));
	}

	// Exact 1:1 MCPE 0.8.1 Entity::moveRelative(fw, sf, speed) (Entity.cpp L791-814)
	void moveRelative(float strafe, float forward, float speed)
	{
		float dist = std::sqrt(strafe * strafe + forward * forward);
		if (dist < 0.01f) return;
		if (dist < 1.0f) dist = 1.0f;
		float scale = speed / dist;
		float s = strafe * scale;
		float f = forward * scale;
		glm::vec3 right = glm::normalize(glm::cross(cameraMoveFront, cameraUp));
		mPosDelta.x += f * cameraMoveFront.x + s * right.x;
		mPosDelta.z += f * cameraMoveFront.z + s * right.z;
	}

	void stepPhysicsTick()
	{
		++gGuiContext.hudTickCount;
		if (gGuiContext.invulnerableTime > 0) --gGuiContext.invulnerableTime;
		mPrevPos = mCurrPos;
		mPrevFeetY = mCurrFeetY;
		mPrevWalkDist = mCurrWalkDist;
		mPrevSmoothBob = mCurrSmoothBob;
		mPrevTilt = mCurrTilt;
		if (mHurtTime > 0) --mHurtTime;
		const int curHealth = mPlayer ? mPlayer->getHealth() : gGuiContext.health;
		if (curHealth <= 0) ++mDeathTime;
		else mDeathTime = 0;
		mPrevWalkAnimPos = mCurrWalkAnimPos;
		mPrevWalkAnimSpeed = mCurrWalkAnimSpeed;
		mPrevBodyYaw = mCurrBodyYaw;

		if (mLevel) {
			mLevel->getLevelData().setGameDifficulty(static_cast<Difficulty>(gGuiOptions.difficulty));
		}
		if (mPlayer) {
			syncPlayerTransform();
			bool wasUsingFoodOrDrink = false;
			int prevUseDur = 0;
			UseAnimation usingAnim = UseAnimation::None;
			if (mPlayer->isUsingItem()) {
				int heldSlotIdx = std::max(0, std::min(8, gGuiContext.selectedHotbarSlot));
				if (mUsingSlot >= 0 && heldSlotIdx != mUsingSlot) {
					mPlayer->stopUsingItem();
					mUsingSlot = -1;
					mEatSoundTicks = 0;
				} else if (const ItemInstance* usingItem = mPlayer->getItemInUse()) {
					usingAnim = usingItem->getUseAnimation();
					if (usingAnim == UseAnimation::Eat || usingAnim == UseAnimation::Drink) {
						wasUsingFoodOrDrink = true;
						prevUseDur = mPlayer->getItemUseDuration();
					}
				}
			} else {
				mEatSoundTicks = 0;
				mUsingSlot = -1;
			}
			const int prevHurt = mPlayer->mHurtTime;
			mPlayer->normalTick();
			if (wasUsingFoodOrDrink && mPlayer->isUsingItem()) {
				const int curUseDur = mPlayer->getItemUseDuration();
				if (prevUseDur <= 26 && (curUseDur & 3) == 0 && curUseDur > 0) {
					if (usingAnim == UseAnimation::Drink) {
						SoundEngine::playEntitySound("drink", "player", mCurrPos.x, mCurrPos.y, mCurrPos.z);
					} else {
						SoundEngine::playEntitySound("eat", "player", mCurrPos.x, mCurrPos.y, mCurrPos.z);
					}
				}
			}
			gGuiContext.health = mPlayer->getHealth();
			gGuiContext.syncXpFromPlayer();
			if (mPlayer->mHurtTime > prevHurt) {
				mHurtTime = mPlayer->mHurtTime;
				mHurtDuration = mPlayer->mHurtDuration;
				mHurtDir = mPlayer->mHurtDir;
				SoundEngine::playEntitySound(mWasInWater ? "hurt.in.water" : "hurt", "player",
				                             mCurrPos.x, mCurrPos.y, mCurrPos.z);
			}
			syncPlayerTransform();
		}

		// Elytra gliding ticks + 1 dmg/sec durability (Mob::updateGliding 1:1)
		if (mIsGliding) {
			++mFallFlyTicks;
			if (!gGuiContext.isCreative) {
				ItemInstance& torso = gGuiContext.armorSlots[1];
				if (ArmorItem::isFlyEnabled(torso) && (mFallFlyTicks % 20 == 0)) {
					int unbLevel = 0;
					if (torso.isEnchanted() && torso.getUserData()) {
						if (const ListTag* ench = torso.getUserData()->getList(ItemInstance::TAG_ENCHANTS)) {
							for (int ei = 0; ei < ench->size(); ++ei) {
								const Tag* t = ench->get(ei);
								if (t && t->getId() == Tag::Type::Compound &&
								    static_cast<const CompoundTag*>(t)->getShort("id") == 17) {
									unbLevel = static_cast<const CompoundTag*>(t)->getShort("lvl");
								}
							}
						}
					}
					if (unbLevel <= 0 || (std::rand() % (unbLevel + 1)) == 0) {
						int nextDmg = std::min(431, static_cast<int>(torso.getAuxValue()) + 1);
						torso.setAuxValue(static_cast<short>(nextDmg));
					}
				}
			}
		} else {
			mFallFlyTicks = 0;
		}
		if (mPlayer) {
			mPlayer->setStatusFlag(EntityFlags::GLIDING, mIsGliding);
		}

		// Portal detection (Nether PortalBlock & EndPortalBlock)
		if (mRegion && mLevel && !mPendingDimSwitch) {
			AABB pbb = mBB.shrink(Vec3(0.001f, 0.001f, 0.001f));
			int px0 = Math::floor(pbb.min.x), px1 = Math::floor(pbb.max.x);
			int py0 = Math::floor(pbb.min.y), py1 = Math::floor(pbb.max.y);
			int pz0 = Math::floor(pbb.min.z), pz1 = Math::floor(pbb.max.z);
			bool inNetherPortal = false;
			bool inEndPortal = false;
			for (int bx = px0; bx <= px1 && !inEndPortal; ++bx) {
				for (int by = py0; by <= py1 && !inEndPortal; ++by) {
					for (int bz = pz0; bz <= pz1 && !inEndPortal; ++bz) {
						BlockID bid = mRegion->getBlockID(bx, by, bz);
						if (Block::mEndPortal && bid == Block::mEndPortal->mID) {
							inEndPortal = true;
						} else if (Block::mPortal && bid == Block::mPortal->mID) {
							inNetherPortal = true;
						}
					}
				}
			}
			const DimensionId curDim = mRegion->getDimensionId();
			if (inEndPortal && ridingMinecartId == 0 && ridingMobId == 0 && ridingBoatId == 0) {
				if (mPortalCooldown > 0) {
					mPortalCooldown = 10;
				} else {
					mPendingDimSwitch = true;
					mPendingViaEndPortal = true;
					mPendingTargetDim = (curDim == DimensionId::TheEnd) ? DimensionId::Overworld : DimensionId::TheEnd;
				}
			} else if (inNetherPortal && ridingMinecartId == 0 && ridingMobId == 0 && ridingBoatId == 0) {
				if (mPortalCooldown > 0) {
					mPortalCooldown = 10;
				} else {
					if (mInsidePortalTime == 0) {
						SoundEngine::playEvent("portal.portal", mCurrPos.x, mCurrPos.y, mCurrPos.z, 0.6f, 1.0f);
					}
					++mInsidePortalTime;
					int waitTime = gGuiContext.isCreative ? 1 : 80;
					if (mInsidePortalTime >= waitTime) {
						mInsidePortalTime = waitTime;
						mPendingDimSwitch = true;
						mPendingViaEndPortal = false;
						mPendingTargetDim = (curDim == DimensionId::Nether) ? DimensionId::Overworld : DimensionId::Nether;
					}
				}
			} else {
				mInsidePortalTime = std::max(0, mInsidePortalTime - 4);
				if (mPortalCooldown > 0) --mPortalCooldown;
			}
		}

		if (ridingMobId != 0) {
			if (mPlayer && mPlayer->isSprinting()) {
				mPlayer->setSprinting(false);
			}
			mFallDistance = 0.0f;
			mPosDelta = Vec3::ZERO;
			mIsFlying = false;
			mNoGravity = false;
			mSlideOffset = Vec3::ZERO;
			mCurrSmoothBob = 0.0f;
			mCurrTilt = 0.0f;
			mCurrWalkAnimSpeed = 0.0f;
			float headYawDeg = static_cast<float>(yaw);
			mCurrBodyYaw = headYawDeg;
			mPrevBodyYaw = headYawDeg;
			syncPlayerTransform();
			mFovOld = mFov;
			mFov += ((mPlayer ? mPlayer->getFieldOfViewModifier(false) : 1.0f) - mFov) * 0.5f;
			return;
		}

		if (ridingMinecartId != 0) {
			MinecartSystem::MinecartEntity* rmc = MinecartSystem::findById(ridingMinecartId);
			if (!rmc) {
				ridingMinecartId = 0;
		ridingMobId = 0;
			} else {
				if (mPlayer && mPlayer->isSprinting()) {
					mPlayer->setSprinting(false);
				}
				bool prevJumpHeld = mWasJumpHeld;
				bool jumpHeld = (gGuiContext.currentScreen == nullptr) && glinput.KeyDown(GLFW_KEY_SPACE);
				mWasJumpHeld = jumpHeld;
				bool sneaking = isSneaking();
				if (sneaking || (!prevJumpHeld && jumpHeld)) {
					rmc->riderIsPlayer = false;
					rmc->riderForward = false;
					ridingMinecartId = 0;
		ridingMobId = 0;
					teleportTo(rmc->posX, (rmc->posY + 0.35f) + mHeightOffset, rmc->posZ);
					mFovOld = mFov;
					mFov += ((mPlayer ? mPlayer->getFieldOfViewModifier(false) : 1.0f) - mFov) * 0.5f;
					return;
				}
				float moveForward = (gGuiContext.currentScreen == nullptr && glinput.KeyDown(GLFW_KEY_W)) ? 1.0f : 0.0f;
				rmc->riderIsPlayer = true;
				rmc->riderForward = (moveForward > 0.0f);
				rmc->riderFwdX = cameraMoveFront.x;
				rmc->riderFwdZ = cameraMoveFront.z;
				mFallDistance = 0.0f;
				mPosDelta = Vec3::ZERO;
				mIsFlying = false;
				mNoGravity = false;
				mSlideOffset = Vec3::ZERO;
				float eyeY = rmc->posY + rmc->getRideHeight() + (mHeightOffset - 0.5f);
				float feetY = eyeY - mHeightOffset;
				mBB.set(rmc->posX - 0.3f, feetY, rmc->posZ - 0.3f, rmc->posX + 0.3f, feetY + 1.8f, rmc->posZ + 0.3f);
				mCurrFeetY = feetY;
				mCurrPos = glm::vec3(rmc->posX, eyeY, rmc->posZ);
				mCurrSmoothBob = 0.0f;
				mCurrTilt = 0.0f;
				mCurrWalkAnimSpeed = 0.0f;

				auto wrapDeg = [](float d) {
					while (d < -180.0f) d += 360.0f;
					while (d >= 180.0f) d -= 360.0f;
					return d;
				};
				float headYawDeg = static_cast<float>(yaw);
				float targetBodyYaw = mCurrBodyYaw;
				if (mSwingProgress > 0.0f || gBowPulling) {
					targetBodyYaw = headYawDeg;
				}
				float j = wrapDeg(targetBodyYaw - mCurrBodyYaw);
				float newBodyYaw = mCurrBodyYaw + j * 0.3f;
				float k = wrapDeg(headYawDeg - newBodyYaw);
				if (k < -75.0f) k = -75.0f;
				if (k >= 75.0f) k = 75.0f;
				newBodyYaw = headYawDeg - k;
				if (k * k > 2500.0f) {
					newBodyYaw += k * 0.2f;
				}
				mCurrBodyYaw = newBodyYaw;
				while (mCurrBodyYaw - mPrevBodyYaw < -180.0f) mPrevBodyYaw -= 360.0f;
				while (mCurrBodyYaw - mPrevBodyYaw >= 180.0f) mPrevBodyYaw += 360.0f;
				syncPlayerTransform();
				mFovOld = mFov;
				mFov += ((mPlayer ? mPlayer->getFieldOfViewModifier(false) : 1.0f) - mFov) * 0.5f;
				return;
			}
		}

		if (ridingBoatId != 0) {
			BoatSystem::BoatEntity* rb = BoatSystem::findById(ridingBoatId);
			if (!rb) {
				ridingBoatId = 0;
			} else {
				if (mPlayer && mPlayer->isSprinting()) {
					mPlayer->setSprinting(false);
				}
				if (isSneaking()) {
					rb->riderIsPlayer = false;
					ridingBoatId = 0;
					teleportTo(rb->posX, rb->posY + 0.65f + mHeightOffset, rb->posZ);
					mFovOld = mFov;
					mFov += ((mPlayer ? mPlayer->getFieldOfViewModifier(false) : 1.0f) - mFov) * 0.5f;
					return;
				}
				rb->riderIsPlayer = true;
				mFallDistance = 0.0f;
				mPosDelta = Vec3::ZERO;
				mIsFlying = false;
				mNoGravity = false;
				mSlideOffset = Vec3::ZERO;
				float feetY = rb->posY + rb->getRideHeight();
				mBB.set(rb->posX - 0.3f, feetY, rb->posZ - 0.3f, rb->posX + 0.3f, feetY + 1.8f, rb->posZ + 0.3f);
				mCurrFeetY = feetY;
				mCurrPos = glm::vec3(rb->posX, feetY + mHeightOffset, rb->posZ);
				mCurrSmoothBob = 0.0f;
				mCurrTilt = 0.0f;
				mCurrWalkAnimSpeed = 0.0f;
				syncPlayerTransform();
				mFovOld = mFov;
				mFov += ((mPlayer ? mPlayer->getFieldOfViewModifier(false) : 1.0f) - mFov) * 0.5f;
				return;
			}
		}

		// Entity::baseTick() (Entity.cpp L893-929): check water, reset fallDistance
		bool prevInWater = mWasInWater;
		if (isInWater(true)) {
			if (!prevInWater) {
				float splashVol = std::min(1.0f, std::sqrt(mPosDelta.x * mPosDelta.x * 0.2f + mPosDelta.y * mPosDelta.y + mPosDelta.z * mPosDelta.z * 0.2f) * 0.2f);
				SoundEngine::playEntitySoundVolume("splash", "player",
				                                   mCurrPos.x, mCurrPos.y - mHeightOffset * 0.5f, mCurrPos.z,
				                                   splashVol);
			}
			mFallDistance = 0.0f;
			mWasInWater = true;
		} else {
			mWasInWater = false;
		}

		// LocalPlayer::aiStep() (1.0.2.1 sprinting + flight)
		if (mFlyToggleTicks > 0) --mFlyToggleTicks;
		if (mSprintTriggerTime > 0) --mSprintTriggerTime;
		if (mAutoJumpTime > 0) --mAutoJumpTime;
		bool prevJumpHeld = mWasJumpHeld;
		bool jumpHeld = (gGuiContext.currentScreen == nullptr) && glinput.KeyDown(GLFW_KEY_SPACE);
		mWasJumpHeld = jumpHeld;

		bool sneaking = isSneaking();
		if (sneaking && mSlideOffset.y < 0.2f) {
			mSlideOffset.y = 0.2f;
		}

		float moveStrafe = 0.0f;
		float moveForward = 0.0f;
		if (gGuiContext.currentScreen == nullptr) {
			if (glinput.KeyDown(GLFW_KEY_W)) moveForward += 1.0f;
			if (glinput.KeyDown(GLFW_KEY_S)) moveForward -= 1.0f;
			if (glinput.KeyDown(GLFW_KEY_A)) moveStrafe -= 1.0f;
			if (glinput.KeyDown(GLFW_KEY_D)) moveStrafe += 1.0f;
		}

		// MoveInputHandler::_updateXY() (0x011229e0): normalize non-zero digital input vector before sneak/item/sprint checks
		if (moveStrafe != 0.0f || moveForward != 0.0f) {
			float len = std::sqrt(moveStrafe * moveStrafe + moveForward * moveForward);
			if (len >= 0.0001f) {
				moveStrafe /= len;
				moveForward /= len;
			} else {
				moveStrafe = 0.0f;
				moveForward = 0.0f;
			}
		}

		// MoveInputHandler::tick(): sneaking multiplies strafe & forward by 0.3f when not flying
		if (sneaking && !(mPlayer && mPlayer->mAbilities.isFlying())) {
			moveStrafe *= 0.3f;
			moveForward *= 0.3f;
		}

		// LocalPlayer::aiStep(): fly toggle & flying vertical velocity
		float flyIdleMod = 1.0f;
		const bool canFly = mPlayer ? mPlayer->mAbilities.mMayfly : gGuiContext.isCreative;
		if (canFly) {
			if (!prevJumpHeld && jumpHeld) {
				if (mFlyToggleTicks > 0) {
					mIsFlying = !mIsFlying;
					mFlyToggleTicks = 0;
				} else {
					mFlyToggleTicks = 7;
				}
			}
			if (mIsFlying) {
				float maxIn = std::max(std::abs(moveStrafe), std::abs(moveForward));
				if (maxIn < 0.01f) {
					flyIdleMod = 0.75f;
				}
				if (jumpHeld) {
					mPosDelta.y += 0.15f;
				}
				if (sneaking) {
					mPosDelta.y -= 0.15f;
				}
			}
		} else {
			mIsFlying = false;
		}
		if (mPlayer) {
			mPlayer->mAbilities.mFlying = mIsFlying;
		}
		mNoGravity = mIsFlying;

		// Unified 1:1 Player::startGliding / stopGliding helper (restores hitbox & camera cleanly without 1-tick pop)
		auto setGliding = [&](bool enable) {
			if (mIsGliding == enable) return;
			mIsGliding = enable;
			mFallFlyTicks = 0;
			const float oldOffset = mHeightOffset;
			mHeightOffset = enable ? 0.4f : 1.62f;
			const float feetY = mBB.min.y;
			mBB.max.y = feetY + (enable ? 0.6f : 1.8f);
			mCurrPos.y = feetY + mHeightOffset;
			mPrevPos.y += (mHeightOffset - oldOffset);
		};

		// Elytra activation/deactivation (Exact 1:1 LocalPlayer::aiStep 0x0116b80e..0x0116b914 + Mob::updateGliding)
		bool elytraReady = ArmorItem::isFlyEnabled(gGuiContext.armorSlots[1]);
		if (!mIsGliding) {
			if (!prevJumpHeld && jumpHeld && !mOnGround && !mIsFlying && mPosDelta.y < 0.0f &&
			    !isInWater(false) && !isInLava() && ridingMinecartId == 0 && ridingMobId == 0 && ridingBoatId == 0 && elytraReady) {
				setGliding(true);
			}
		} else {
			// MCPE 1.0.2.1 LocalPlayer::aiStep (0x0116b8ec..0x0116b914): pressing Jump again after 10 ticks cancels glide mid-air
			bool jumpCancel = (!prevJumpHeld && jumpHeld && mFallFlyTicks > 10);
			if (mOnGround || isInWater(false) || isInLava() || mIsFlying || !elytraReady || jumpCancel ||
			    ridingMinecartId != 0 || ridingMobId != 0 || ridingBoatId != 0) {
				setGliding(false);
			}
		}

		// LocalPlayer::aiStep(): using item multiplies strafe & forward by 0.35f and resets sprint trigger timer
		bool usingItemSlow = (mPlayer && mPlayer->isUsingItem()) || gBowPulling;
		if (usingItemSlow) {
			moveStrafe *= 0.35f;
			moveForward *= 0.35f;
			mSprintTriggerTime = 0;
		}

		// 1:1 1.0.2.1 LocalPlayer::aiStep() sprint start/stop
		if (mPlayer) {
			// Keyboard sprint key ("button.sprint" -> CONTROL); gamepad sprint binding intentionally unbound (UNVERIFIED)
			bool sprintKeyDown = (gGuiContext.currentScreen == nullptr) &&
			                     (glinput.KeyDown(GLFW_KEY_LEFT_CONTROL) || glinput.KeyDown(GLFW_KEY_RIGHT_CONTROL));
			float hungerVal = mPlayer->getAttribute(Player::HUNGER).getCurrentValue();
			bool hasEnoughFood = (hungerVal > FoodConstants::FOOD_SPRINT_LEVEL) || mPlayer->mAbilities.mMayfly;
			bool blindness = MobEffect::BLINDNESS && mPlayer->hasEffect(*MobEffect::BLINDNESS);
			bool riding = (ridingMinecartId != 0);

			bool canDoubleTapStart = mOnGround
				? (!riding && !mWasSneaking && mLastForwardInput < 0.8f && moveForward >= 0.8f)
				: (mPlayer->mAbilities.mFlying && !riding && !mWasSneaking && mLastForwardInput < 0.8f && moveForward >= 0.8f);

			if (canDoubleTapStart && !mPlayer->isSprinting() && hasEnoughFood && !usingItemSlow && !blindness) {
				if (mSprintTriggerTime <= 0 && !sprintKeyDown) {
					mSprintTriggerTime = 7;
				} else {
					mPlayer->setSprinting(true);
				}
			}

			if (!mPlayer->isSprinting() && moveForward >= 0.8f && hasEnoughFood && !usingItemSlow && !blindness && !riding && sprintKeyDown) {
				mPlayer->setSprinting(true);
			}

			bool allowAutoJumpSprint = !mPlayer->mAbilities.mFlying &&
			                           (prevJumpHeld || jumpHeld || !mOnGround || mAutoJumpTime > 0);

			if (mPlayer->isSprinting()) {
				float moveLen = std::sqrt(moveForward * moveForward + moveStrafe * moveStrafe);
				if (moveLen < 0.8f || std::abs(moveStrafe) > 0.8f || riding || !hasEnoughFood ||
				    (mHorizontalCollision && !allowAutoJumpSprint)) {
					mPlayer->setSprinting(false);
				}
			}
		}
		mLastForwardInput = moveForward;
		mWasSneaking = sneaking;

		// Mob::aiStep()
		bool v7 = isInWater(true);
		bool v8 = isInLava();
		if (jumpHeld) {
			if (v7 || v8) {
				mPosDelta.y += 0.04f;
			} else if (mOnGround) {
				BlockPos jumpBlkPos(Math::floor(mCurrPos.x), Math::floor(mCurrPos.y - 0.2f - mHeightOffset), Math::floor(mCurrPos.z));
				BlockID jumpBlkId = getRegion().getBlockID(jumpBlkPos);
				if (jumpBlkId == 0) {
					BlockID belowId = getRegion().getBlockID(jumpBlkPos.below());
					BlockID fenceId = Block::mFence ? Block::mFence->mID : BlockID(85);
					BlockID gateId = Block::mFenceGateOak ? Block::mFenceGateOak->mID : BlockID(107);
					BlockID wallId = Block::mCobblestoneWall ? Block::mCobblestoneWall->mID : BlockID(139);
					if (belowId == fenceId || belowId == gateId || belowId == wallId) {
						jumpBlkId = belowId;
					}
				}
				if (jumpBlkId > 0) {
					std::string bst = getBlockSoundTypeStr(jumpBlkId);
					if (!bst.empty()) {
						SoundEngine::playInteractiveSound("jump", "player", bst,
						                                  mCurrPos.x, mCurrPos.y - mHeightOffset, mCurrPos.z);
					}
				}
				if (mPlayer) {
					mPlayer->mPosDelta = mPosDelta;
					mPlayer->mRot.y = static_cast<float>(yaw - 90.0);
					mPlayer->jumpFromGround();
					mPosDelta = mPlayer->mPosDelta;
				} else {
					mPosDelta.y = 0.42f;
				}
			}
		}
		moveStrafe *= 0.98f;
		moveForward *= 0.98f;

		float prevX = mCurrPos.x;
		float prevY = mCurrPos.y;
		float prevZ = mCurrPos.z;

		// Player::travel / Mob::travel (Player.cpp L789-800, Mob.cpp L930-1046)
		auto runMobTravel = [&](float jumpMovFactor) {
			if (mIsGliding) {
				// Exact 1:1 Mob::travel gliding physics (Mob.cpp:1101-1153)
				if (mPosDelta.y > -0.5f) {
					mFallDistance = 1.0f;
				}
				const Vec3 lookAngle(cameraFront.x, cameraFront.y, cameraFront.z);
				const float leanAngle = static_cast<float>(-pitch) * (3.14159265f / 180.0f);
				const float lookHorLength = std::sqrt(lookAngle.x * lookAngle.x + lookAngle.z * lookAngle.z);
				const float moveHorLength = std::sqrt(mPosDelta.x * mPosDelta.x + mPosDelta.z * mPosDelta.z);
				const float moveTotalLength = lookAngle.length();

				float liftForce = std::cos(leanAngle);
				liftForce *= liftForce * std::min(1.0f, moveTotalLength / 0.4f);
				mPosDelta.y += -0.08f + liftForce * 0.06f;

				if (mPosDelta.y < 0.0f && lookHorLength > 0.0f) {
					const float convert = mPosDelta.y * -0.1f * liftForce;
					mPosDelta.x += lookAngle.x * convert / lookHorLength;
					mPosDelta.y += convert;
					mPosDelta.z += lookAngle.z * convert / lookHorLength;
				}
				if (leanAngle < 0.0f && lookHorLength > 0.0f) {
					const float convert = moveHorLength * -std::sin(leanAngle) * 0.04f;
					mPosDelta.x += -lookAngle.x * convert / lookHorLength;
					mPosDelta.y += convert * 3.2f;
					mPosDelta.z += -lookAngle.z * convert / lookHorLength;
				}
				if (lookHorLength > 0.0f) {
					mPosDelta.x += ((lookAngle.x / lookHorLength * moveHorLength) - mPosDelta.x) * 0.1f;
					mPosDelta.z += ((lookAngle.z / lookHorLength * moveHorLength) - mPosDelta.z) * 0.1f;
				}

				mPosDelta.x *= 0.99f;
				mPosDelta.y *= 0.98f;
				mPosDelta.z *= 0.99f;
				move(mPosDelta);

				if (mHorizontalCollision) {
					const float newMoveHorLength = std::sqrt(mPosDelta.x * mPosDelta.x + mPosDelta.z * mPosDelta.z);
					const float diff = moveHorLength - newMoveHorLength;
					const int dmg = static_cast<int>(diff * 10.0f - 3.0f);
					if (dmg > 0) {
						if (!gGuiContext.isCreative) {
							SoundEngine::playEntitySound(dmg > 4 ? "fall.big" : "fall.small", "player", mCurrPos.x, mCurrPos.y, mCurrPos.z);
							mPendingFlyWallDamage += dmg;
						}
						// Exact 1:1 Player::_hurt (Player.cpp:1709): FlyIntoWall stops gliding
						setGliding(false);
					}
				}
				// Exact 1:1 Player::travel (0x00ba2bc0..0x00ba2bf8): stop gliding immediately on landing tick
				if (mOnGround) {
					setGliding(false);
				}
				return;
			}
			if (isInWater(true)) {
				float startPosY = mCurrPos.y;
				moveRelative(moveStrafe, moveForward, 0.02f);
				move(mPosDelta);
				mPosDelta.y = (mPosDelta.y * 0.8f) - 0.02f;
				mPosDelta.x *= 0.8f;
				mPosDelta.z *= 0.8f;
				if (mHorizontalCollision) {
					if (isFree(mPosDelta.x, ((mPosDelta.y + 0.6f) - mCurrPos.y) + startPosY, mPosDelta.z)) {
						mPosDelta.y = 0.3f;
					}
				}
				return;
			}
			if (isInLava()) {
				float startPosY = mCurrPos.y;
				moveRelative(moveStrafe, moveForward, 0.02f);
				move(mPosDelta);
				mPosDelta.y = (mPosDelta.y * 0.5f) - 0.02f;
				mPosDelta.x *= 0.5f;
				mPosDelta.z *= 0.5f;
				if (mHorizontalCollision) {
					if (isFree(mPosDelta.x, ((mPosDelta.y + 0.6f) - mCurrPos.y) + startPosY, mPosDelta.z)) {
						mPosDelta.y = 0.3f;
					}
				}
				return;
			}

			float friction = 0.91f;
			if (mOnGround) {
				BlockID v21 = getRegion().getBlockID(
					Math::floor(mCurrPos.x),
					Math::floor(mBB.min.y - 0.5f),
					Math::floor(mCurrPos.z)
				);
				if (v21 <= 0 || !Block::mBlocks[v21]) {
					friction = 0.546f;
				} else {
					friction = Block::mBlocks[v21]->getFriction() * 0.91f;
				}
			}

			float speed = mPlayer ? mPlayer->getAttribute(SharedAttributes::MOVEMENT_SPEED).getCurrentValue() : 0.1f;
			float modifier = 1.0f;
			float acc = mOnGround
				? ((speed * modifier) * (0.16277f / (friction * friction * friction)))
				: jumpMovFactor;
			moveRelative(moveStrafe, moveForward, acc);

			float v32 = 0.91f;
			if (mOnGround) {
				BlockID v31 = getRegion().getBlockID(
					Math::floor(mCurrPos.x),
					Math::floor(mBB.min.y - 0.5f),
					Math::floor(mCurrPos.z)
				);
				if (v31 <= 0 || !Block::mBlocks[v31]) {
					v32 = 0.546f;
				} else {
					v32 = Block::mBlocks[v31]->getFriction() * 0.91f;
				}
			}

			if (onLadder()) {
				mFallDistance = 0.0f;
				if (mPosDelta.y < -0.15f) {
					mPosDelta.y = -0.15f;
				}
				if (isSneaking() && mPosDelta.y < 0.0f) {
					mPosDelta.y = 0.0f;
				}
			}

			move(mPosDelta);

			if (mHorizontalCollision && onLadder()) {
				mPosDelta.y = 0.2f;
			}

			if (mPlayer && MobEffect::LEVITATION && mPlayer->hasEffect(*MobEffect::LEVITATION)) {
				const MobEffectInstance* lev = mPlayer->getEffect(*MobEffect::LEVITATION);
				const int amp = lev ? lev->getAmplifier() : 0;
				const float targetVy = 0.045f * static_cast<float>(amp + 1); // ~0.9 b/s at level I
				mPosDelta.y += (targetVy - mPosDelta.y) * 0.2f;
				mFallDistance = 0.0f;
			} else {
				mPosDelta.y = (mPosDelta.y - 0.08f) * 0.98f;
			}
			float v34 = v32 * flyIdleMod;
			mPosDelta.x *= v34;
			mPosDelta.z *= v34;
		};

		if (mIsFlying) {
			float savedMotionY = mPosDelta.y;
			float flyFactor = mPlayer ? (mPlayer->mAbilities.getFlyingSpeed() * (mPlayer->isSprinting() ? 2.0f : 1.0f)) : 0.05f;
			runMobTravel(flyFactor);
			mPosDelta.y = savedMotionY * 0.6f;
		} else {
			float airFactor = mPlayer ? mPlayer->getFlyingSpeed() : 0.02f;
			runMobTravel(airFactor);
		}

		float stepDx = mCurrPos.x - prevX;
		float stepDz = mCurrPos.z - prevZ;
		float horizStep = std::sqrt(stepDx * stepDx + stepDz * stepDz);
		if (mPlayer) {
			syncPlayerTransform();
			mPlayer->checkMovementStats(Vec3(stepDx, mCurrPos.y - prevY, stepDz));
		}
		// Player::aiStep() (Player.cpp L821-848)
		float v2 = std::sqrt(mPosDelta.x * mPosDelta.x + mPosDelta.z * mPosDelta.z);
		if (v2 > 0.1f) v2 = 0.1f;
		const int postHealth = mPlayer ? mPlayer->getHealth() : gGuiContext.health;
		if (!mOnGround || postHealth <= 0) v2 = 0.0f;
		mCurrSmoothBob += (v2 - mCurrSmoothBob) * 0.4f;
		float v3 = std::atan(-(mPosDelta.y * 0.2f));
		float v6 = (!mOnGround && postHealth > 0) ? (v3 * 15.0f) : 0.0f;
		mCurrTilt += (v6 - mCurrTilt) * 0.8f;

		// MCPE 0.8.1 Mob::tick (L358-406) body yaw tracking + Mob::updateWalkAnim (L1047-1088)
		auto wrapDeg = [](float d) {
			while (d < -180.0f) d += 360.0f;
			while (d >= 180.0f) d -= 360.0f;
			return d;
		};
		float headYawDeg = static_cast<float>(yaw);
		float targetBodyYaw = mCurrBodyYaw;
		if (horizStep > 0.05f) {
			targetBodyYaw = std::atan2(stepDz, stepDx) * (180.0f / 3.14159265f);
		}
		if (mSwingProgress > 0.0f || gBowPulling) {
			targetBodyYaw = headYawDeg;
		}
		float j = wrapDeg(targetBodyYaw - mCurrBodyYaw);
		float newBodyYaw = mCurrBodyYaw + j * 0.3f;
		float k = wrapDeg(headYawDeg - newBodyYaw);
		if (k < -75.0f) k = -75.0f;
		if (k >= 75.0f) k = 75.0f;
		newBodyYaw = headYawDeg - k;
		if (k * k > 2500.0f) {
			newBodyYaw += k * 0.2f;
		}
		mCurrBodyYaw = newBodyYaw;
		while (mCurrBodyYaw - mPrevBodyYaw < -180.0f) mPrevBodyYaw -= 360.0f;
		while (mCurrBodyYaw - mPrevBodyYaw >= 180.0f) mPrevBodyYaw += 360.0f;

		float walkMult = (mHurtTime > 0) ? 1.5f : 1.0f;
		if (!mOnGround && mPosDelta.y > 0.0f) {
			walkMult *= 0.35f;
		}
		float v9 = horizStep * 4.0f;
		if (v9 == 0.0f) {
			v9 = std::abs(wrapDeg(mCurrBodyYaw - mPrevBodyYaw)) * 0.15f;
			if (v9 > 0.5f) v9 = 0.5f;
		}
		if (v9 > 1.0f) v9 = 1.0f;
		mCurrWalkAnimSpeed += (v9 * walkMult - mCurrWalkAnimSpeed) * 0.4f;
		mCurrWalkAnimPos += mCurrWalkAnimSpeed;

		if (mCurrPos.y < 0.0f && mPlayer && !mPlayer->isCreative() && mPlayer->getHealth() > 0) {
			EntityDamageSource voidSrc(EntityDamageCause::Void);
			mPlayer->hurt(voidSrc, 4, true, false);
			gGuiContext.health = mPlayer->getHealth();
		}
		mFovOld = mFov;
		mFov += ((mPlayer ? mPlayer->getFieldOfViewModifier(false) : 1.0f) - mFov) * 0.5f;
	}

	void UpdateCam(float deltaTime)
	{
		float dt = std::min(std::max(deltaTime, 0.0001f), 0.1f);
		double xposIn = glinput.mouseXPos;
		double yposIn = glinput.mouseYPos;

		if (!gCursorLocked) {
			firstMouse = true;
		} else if (mIgnoreMouseFrames > 0) {
			lastX = xposIn;
			lastY = yposIn;
			firstMouse = false;
			--mIgnoreMouseFrames;
		} else {
			if (firstMouse)
			{
				lastX = xposIn;
				lastY = yposIn;
				firstMouse = false;
			}

			float xoffset = static_cast<float>(xposIn - lastX);
			float yoffset = static_cast<float>(lastY - yposIn);
			lastX = xposIn;
			lastY = yposIn;

			float sensitivity = 0.02f + gGuiOptions.sensitivity * 0.16f;
			xoffset *= sensitivity;
			yoffset *= sensitivity * (gGuiOptions.invertMouse ? -1.0f : 1.0f);

			yaw += xoffset;
			pitch += yoffset;

			if (pitch > 89.0)
				pitch = 89.0;
			if (pitch < -89.0)
				pitch = -89.0;
		}

		glm::vec3 direction;
		direction.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
		direction.y = sin(glm::radians(pitch));
		direction.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
		cameraFront = glm::normalize(direction);

		direction.x = cos(glm::radians(yaw));
		direction.y = 0;
		direction.z = sin(glm::radians(yaw));
		cameraMoveFront = glm::normalize(direction);

		if (!gGuiContext.isCreative) {
			mIsFlying = false;
		}

		if (mSwingProgress > 0.0f) {
			mSwingProgress += dt * 4.2f;
			if (mSwingProgress >= 1.0f) {
				mSwingProgress = 0.0f;
			}
		}

		constexpr float TICK_DT = 0.05f;
		mTickAccum += dt;
		if (mTickAccum > 0.25f) mTickAccum = 0.25f;
		while (mTickAccum >= TICK_DT) {
			mTickAccum -= TICK_DT;
			stepPhysicsTick();
			// Exact MCPE 1.0.2.1 Player::moveCape() (0x00ba2674 / Player::normalTick 0x00ba2058):
			// Runs once per 20Hz tick regardless of 1st/3rd person, snaps if |delta| > 10 blocks, blends 0.25 per tick.
			mPrevCapePos = mCurrCapePos;
			glm::vec3 capeDelta = mCurrPos - mCurrCapePos;
			if (capeDelta.x > 10.0f || capeDelta.x < -10.0f) { mCurrCapePos.x = mPrevCapePos.x = mCurrPos.x; capeDelta.x = 0.0f; }
			if (capeDelta.y > 10.0f || capeDelta.y < -10.0f) { mCurrCapePos.y = mPrevCapePos.y = mCurrPos.y; capeDelta.y = 0.0f; }
			if (capeDelta.z > 10.0f || capeDelta.z < -10.0f) { mCurrCapePos.z = mPrevCapePos.z = mCurrPos.z; capeDelta.z = 0.0f; }
			mCurrCapePos += capeDelta * 0.25f;
		}

		float alpha = mTickAccum / TICK_DT;
		mAlpha = alpha;
		mPos = glm::mix(mPrevPos, mCurrPos, alpha);
		mCapePos = glm::mix(mPrevCapePos, mCurrCapePos, alpha);
		mRenderFeetY = mPrevFeetY + (mCurrFeetY - mPrevFeetY) * alpha;
		mWalkDist = mPrevWalkDist + (mCurrWalkDist - mPrevWalkDist) * alpha;
		mSmoothBob = mPrevSmoothBob + (mCurrSmoothBob - mPrevSmoothBob) * alpha;
		mTilt = mPrevTilt + (mCurrTilt - mPrevTilt) * alpha;
		mWalkAnimSpeed = std::min(1.0f, mPrevWalkAnimSpeed + (mCurrWalkAnimSpeed - mPrevWalkAnimSpeed) * alpha);
		mWalkAnimPos = mCurrWalkAnimPos - (1.0f - alpha) * mCurrWalkAnimSpeed;
		float bodyDiff = mCurrBodyYaw - mPrevBodyYaw;
		while (bodyDiff < -180.0f) bodyDiff += 360.0f;
		while (bodyDiff >= 180.0f) bodyDiff -= 360.0f;
		mBodyYaw = mPrevBodyYaw + bodyDiff * alpha;
	}
};




void Camera::moveBBs(const Vec3& pos) {
	mBB.move(pos);
	for (auto& bb : mSubBBs) {
		bb.move(pos);
	}
}

// Exact 1:1 port of MCPE 0.8.1 Entity::move(dx, dy, dz) (Entity.cpp L425-771)
void Camera::move(const Vec3& posIn) {
	float movX = posIn.x;
	float movY = posIn.y;
	float movZ = posIn.z;

	if (std::abs(movX) > 500.0f || std::abs(movY) > 500.0f || std::abs(movZ) > 500.0f) {
		movX = movY = movZ = 0.0f;
	}

	if (mNoPhysics) {
		mBB.move(movX, movY, movZ);
		mCurrFeetY = mBB.min.y;
		mCurrPos.x = (mBB.min.x + mBB.max.x) * 0.5f;
		mCurrPos.y = (mBB.min.y + mHeightOffset) - mSlideOffset.y;
		mCurrPos.z = (mBB.min.z + mBB.max.z) * 0.5f;
		mPos = mCurrPos;
		mRenderFeetY = mCurrFeetY;
		return;
	}

	float startPosX = mCurrPos.x;
	float startPosY = mCurrPos.y;
	float startPosZ = mCurrPos.z;

	// Entity.cpp L518-526: web slow-down
	if (mIsStuckInWeb) {
		mIsStuckInWeb = false;
		mPosDelta.x = 0.0f;
		mPosDelta.y = 0.0f;
		mPosDelta.z = 0.0f;
		movX *= 0.25f;
		movY *= 0.05f;
		movZ *= 0.25f;
	}

	AABB boundingBox = mBB;
	BlockSource& reg = getRegion();

	// Entity.cpp L528-603: sneaking edge clamp (minY - 1.0f, maxY - 1.0f, step 0.05f)
	bool v34 = false;
	if (mOnGround && isSneaking() && !mIsFlying) {
		while (movX != 0.0f) {
			AABB testX(mBB.min.x + movX, mBB.min.y - 1.0f, mBB.min.z,
			           mBB.max.x + movX, mBB.max.y - 1.0f, mBB.max.z);
			if (!reg.fetchCollisionShapes(reg, testX, nullptr, false, nullptr).empty()) {
				break;
			}
			if (movX < 0.05f && movX >= -0.05f) {
				movX = 0.0f;
				break;
			}
			if (movX <= 0.0f) movX += 0.05f;
			else movX -= 0.05f;
		}
		while (movZ != 0.0f) {
			AABB testZ(mBB.min.x, mBB.min.y - 1.0f, mBB.min.z + movZ,
			           mBB.max.x, mBB.max.y - 1.0f, mBB.max.z + movZ);
			if (!reg.fetchCollisionShapes(reg, testZ, nullptr, false, nullptr).empty()) {
				break;
			}
			if (movZ < 0.05f && movZ >= -0.05f) {
				movZ = 0.0f;
				break;
			}
			if (movZ <= 0.0f) movZ += 0.05f;
			else movZ -= 0.05f;
		}
		while (movX != 0.0f && movZ != 0.0f) {
			AABB testXZ(mBB.min.x + movX, mBB.min.y - 1.0f, mBB.min.z + movZ,
			            mBB.max.x + movX, mBB.max.y - 1.0f, mBB.max.z + movZ);
			if (!reg.fetchCollisionShapes(reg, testXZ, nullptr, false, nullptr).empty()) {
				break;
			}
			if (movX < 0.05f && movX >= -0.05f) movX = 0.0f;
			else if (movX <= 0.0f) movX += 0.05f;
			else movX -= 0.05f;

			if (movZ < 0.05f && movZ >= -0.05f) movZ = 0.0f;
			else if (movZ <= 0.0f) movZ += 0.05f;
			else movZ -= 0.05f;
		}
		v34 = true;
	}

	// Exact 1:1 MCPE 0.8.1 AABB::clipYCollide / clipXCollide / clipZCollide (AABB.cpp L189-265)
	auto clipYCollide081 = [](const AABB& cube, const AABB& ent, float dy) -> float {
		if (ent.max.x > cube.min.x && ent.min.x < cube.max.x && ent.max.z > cube.min.z && ent.min.z < cube.max.z) {
			float v4 = dy;
			if (dy > 0.0f && ent.max.y <= cube.min.y) {
				float d = cube.min.y - ent.max.y;
				if (d < dy) v4 = d;
			}
			if (v4 < 0.0f && ent.min.y >= cube.max.y) {
				float d = cube.max.y - ent.min.y;
				if (d > v4) return d;
			}
			return v4;
		}
		return dy;
	};
	auto clipXCollide081 = [](const AABB& cube, const AABB& ent, float dx) -> float {
		if (ent.max.y > cube.min.y && ent.min.y < cube.max.y && ent.max.z > cube.min.z && ent.min.z < cube.max.z) {
			float v4 = dx;
			if (dx > 0.0f && ent.max.x <= cube.min.x) {
				float d = cube.min.x - ent.max.x;
				if (d < dx) v4 = d;
			}
			if (v4 < 0.0f && ent.min.x >= cube.max.x) {
				float d = cube.max.x - ent.min.x;
				if (d > v4) return d;
			}
			return v4;
		}
		return dx;
	};
	auto clipZCollide081 = [](const AABB& cube, const AABB& ent, float dz) -> float {
		if (ent.max.x > cube.min.x && ent.min.x < cube.max.x && ent.max.y > cube.min.y && ent.min.y < cube.max.y) {
			float v4 = dz;
			if (dz > 0.0f && ent.max.z <= cube.min.z) {
				float d = cube.min.z - ent.max.z;
				if (d < dz) v4 = d;
			}
			if (v4 < 0.0f && ent.min.z >= cube.max.z) {
				float d = cube.max.z - ent.min.z;
				if (d > v4) return d;
			}
			return v4;
		}
		return dz;
	};

	// Entity.cpp L604-653: resolve Y, then X, then Z
	float v36 = movY;
	float v43 = movX;
	float v42 = movZ;
	std::vector<AABB>& v38 = reg.fetchCollisionShapes(reg, mBB.expanded(Vec3(movX, movY, movZ)), nullptr, false, nullptr);
	for (const auto& cube : v38) {
		v36 = clipYCollide081(cube, mBB, v36);
	}
	mBB.move(0.0f, v36, 0.0f);

	bool fallingFlag = mOnGround || (movY != v36 && movY < 0.0f);

	for (const auto& cube : v38) {
		v43 = clipXCollide081(cube, mBB, v43);
	}
	mBB.move(v43, 0.0f, 0.0f);

	for (const auto& cube : v38) {
		v42 = clipZCollide081(cube, mBB, v42);
	}
	mBB.move(0.0f, 0.0f, v42);

	// Entity.cpp L654-717: stepHeight (0.5f) when fallingFlag && ySize < 0.05f && (movX != v43 || movZ != v42)
	float stepHeight = mMaxAutoStep;
	if (stepHeight > 0.0f && fallingFlag && mSlideOffset.y < 0.05f && (movX != v43 || movZ != v42)) {
		AABB v96 = mBB;
		mBB = boundingBox;
		std::vector<AABB>& stepCubes = reg.fetchCollisionShapes(reg, mBB.expanded(Vec3(movX, stepHeight, movZ)), nullptr, false, nullptr);
		for (const auto& cube : stepCubes) {
			stepHeight = clipYCollide081(cube, mBB, stepHeight);
		}
		mBB.move(0.0f, stepHeight, 0.0f);

		float v64 = movX;
		for (const auto& cube : stepCubes) {
			v64 = clipXCollide081(cube, mBB, v64);
		}
		mBB.move(v64, 0.0f, 0.0f);

		float v63 = movZ;
		for (const auto& cube : stepCubes) {
			v63 = clipZCollide081(cube, mBB, v63);
		}
		mBB.move(0.0f, 0.0f, v63);

		if ((v42 * v42 + v43 * v43) < (v63 * v63 + v64 * v64)) {
			v42 = v63;
			v43 = v64;
			v36 = stepHeight;
			mSlideOffset.y += 0.5f;
			mAutoJumpTime = 2;
		} else {
			mBB = v96;
		}
	}

	// Entity.cpp L718-770: update position, collision flags, fall damage, step sounds, ySize decay, tile collisions
	mCurrFeetY = mBB.min.y;
	mCurrPos.x = (mBB.min.x + mBB.max.x) * 0.5f;
	mCurrPos.y = (mBB.min.y + mHeightOffset) - mSlideOffset.y;
	mCurrPos.z = (mBB.min.z + mBB.max.z) * 0.5f;
	mPos = mCurrPos;
	mRenderFeetY = mCurrFeetY;

	mHorizontalCollision = (movX != v43) || (movZ != v42);
	mVerticalCollision = (movY != v36);
	mOnGround = (movY != v36 && movY < 0.0f);
	mCollision = mHorizontalCollision || mVerticalCollision;

	checkFallDamage(v36, mOnGround);

	BlockPos footPos(Math::floor(mCurrPos.x), Math::floor(mCurrPos.y - 0.2f - mHeightOffset), Math::floor(mCurrPos.z));
	const bool onSlimeBlock = (Block::mSlimeBlock && reg.getBlockID(footPos) == Block::mSlimeBlock->mID);

	if (movX != v43) {
		mPosDelta.x = 0.0f;
	}
	if (movY != v36) {
		if (mOnGround && !isSneaking() && onSlimeBlock && mPosDelta.y < 0.0f) {
			mPosDelta.y = -mPosDelta.y;
			if (mPlayer) {
				mPlayer->mPosDelta.y = mPosDelta.y;
			}
			if (std::abs(mPosDelta.y) > 0.08f) {
				SoundEngine::playInteractiveSound("fall", "player", "slime",
				                                  mCurrPos.x, mCurrPos.y - mHeightOffset, mCurrPos.z);
			}
		} else {
			mPosDelta.y = 0.0f;
		}
	}
	if (movZ != v42) {
		mPosDelta.z = 0.0f;
	}
	if (mOnGround && !mIsFlying && !isSneaking() && onSlimeBlock && std::abs(mPosDelta.y) < 0.1f) {
		float slimeScale = 0.4f + std::abs(mPosDelta.y) * 0.2f;
		mPosDelta.x *= slimeScale;
		mPosDelta.z *= slimeScale;
	}

	// Entity.cpp L744-767: walkDist (field_BC) accumulation & step/swim/ladder sounds
	if (!mIsFlying) {
		float dxMoved = mCurrPos.x - startPosX;
		float dyMoved = mCurrPos.y - startPosY;
		float dzMoved = mCurrPos.z - startPosZ;
		bool onLadderNow = onLadder();
		float v86 = onLadderNow
			? std::sqrt(dxMoved * dxMoved + dyMoved * dyMoved + dzMoved * dzMoved)
			: std::sqrt(dxMoved * dxMoved + dzMoved * dzMoved);
		if (!v34 || onLadderNow || mWasInWater) {
			mCurrWalkDist += v86 * 0.6f;
		}
		int v87 = Math::floor(mCurrPos.x);
		int v88 = Math::floor((mCurrPos.y - 0.2f) - mHeightOffset);
		int v89 = Math::floor(mCurrPos.z);
		BlockID v90 = reg.getBlockID(v87, v88, v89);
		if (v90 == 0) {
			BlockID belowId = reg.getBlockID(v87, v88 - 1, v89);
			BlockID fenceId = Block::mFence ? Block::mFence->mID : BlockID(85);
			BlockID gateId = Block::mFenceGateOak ? Block::mFenceGateOak->mID : BlockID(107);
			BlockID wallId = Block::mCobblestoneWall ? Block::mCobblestoneWall->mID : BlockID(139);
			if (belowId == fenceId || belowId == gateId || belowId == wallId) {
				v90 = belowId;
			}
		}
		if (mCurrWalkDist > static_cast<float>(mNextStepSound)) {
			mNextStepSound = static_cast<int>(mCurrWalkDist) + 1;
			if (onLadderNow) {
				SoundEngine::playInteractiveSound("step", "player", "ladder",
				                                  mCurrPos.x, mCurrPos.y - mHeightOffset, mCurrPos.z);
			} else if (mWasInWater) {
				float swimSpeed = std::min(1.0f, std::sqrt(dxMoved * dxMoved * 0.2f + dyMoved * dyMoved + dzMoved * dzMoved * 0.2f) * 0.35f);
				SoundEngine::playEntitySoundVolume("swim", "player",
				                                   mCurrPos.x, mCurrPos.y - mHeightOffset * 0.5f, mCurrPos.z,
				                                   swimSpeed);
			} else if (!v34 && mOnGround && v90 > 0) {
				const Block* stepBlk = Block::mBlocks[v90];
				if (stepBlk && !stepBlk->getMaterial().isLiquid()) {
					std::string bst = getBlockSoundTypeStr(v90);
					if (!bst.empty()) {
						SoundEngine::playInteractiveSound("step", "player", bst,
						                                  mCurrPos.x, mCurrPos.y - mHeightOffset, mCurrPos.z);
					}
				}
			}
		}
	}

	mSlideOffset.y *= 0.4f;
	checkTileCollisions();
}


















void mouse_callback(GLFWwindow* window, double xposIn, double yposIn)
{
	glinput.mouseXPos = xposIn;
	glinput.mouseYPos = yposIn;
}

void mouse_button_callback(GLFWwindow* window, int button, int action, int mods)
{
	if (gGuiContext.currentScreen) {
		int guiX = static_cast<int>(glinput.mouseXPos) * gGuiContext.guiWidth / std::max(1, screenx);
		int guiY = static_cast<int>(glinput.mouseYPos) * gGuiContext.guiHeight / std::max(1, screeny);
		if (action == GLFW_PRESS) {
			gGuiContext.currentScreen->mouseClicked(guiX, guiY, button);
		} else if (action == GLFW_RELEASE) {
			gGuiContext.currentScreen->mouseReleased(guiX, guiY, button);
		}
	} else if (action == GLFW_PRESS && button == GLFW_MOUSE_BUTTON_LEFT && gGuiContext.state == GameState::InGame && !gCursorLocked) {
		int guiX = static_cast<int>(glinput.mouseXPos) * gGuiContext.guiWidth / std::max(1, screenx);
		int guiY = static_cast<int>(glinput.mouseYPos) * gGuiContext.guiHeight / std::max(1, screeny);
		if (gGuiHud.handleHudClick(guiX, guiY, gGuiContext.guiWidth, gGuiContext.guiHeight, &gGuiContext)) {
			return;
		}
	}

	bool pressed = (action != GLFW_RELEASE);

	if (pressed != glinput.mlookup_table[button])
	{
		glinput.mlast_table[button] = pressed ? 1 : -1;
		glinput.mlookup_table[button] = pressed;
	}
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset)
{
	if (gGuiContext.currentScreen && yoffset != 0.0) {
		gGuiContext.currentScreen->mouseScrolled(yoffset);
		return;
	}
	if (gGuiContext.state == GameState::InGame && !gGuiContext.currentScreen && yoffset != 0.0) {
		int step = (yoffset > 0.0) ? -1 : 1;
		int next = (gGuiContext.selectedHotbarSlot + step) % 9;
		if (next < 0) next += 9;
		gGuiContext.selectedHotbarSlot = next;
		gGuiHud.selectedSlot = next;
	}
}
//todo move more stuff to renderer init
GLFWwindow* renderThreadInit()
{

	glfwInit();
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);//3.3 minimum version (thats what this is linked with)
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_COMPAT_PROFILE);//We need this for rendering
	glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_TRUE);
	//glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

	GLFWmonitor* monitor = glfwGetPrimaryMonitor();
	const GLFWvidmode* mode = monitor ? glfwGetVideoMode(monitor) : nullptr;
	if (mode && mode->width > 0 && mode->height > 0) {
		screenx = static_cast<int>(mode->width * 0.85f);
		screeny = static_cast<int>(mode->height * 0.85f);
	} else {
		screenx = 1280;
		screeny = 720;
	}

	GLFWwindow* window = glfwCreateWindow(screenx, screeny, "Minecraft PE 1.0.0 Restoration", NULL, NULL);
	if (window && mode) {
		glfwSetWindowPos(window, (mode->width - screenx) / 2, (mode->height - screeny) / 2);
	}
	if (window == NULL)
	{
		DEBUG_FAIL("Failed to make GLFW window");
		return nullptr;
	}
	glfwMakeContextCurrent(window);

	if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
	{
		DEBUG_FAIL("Failed to init GLAD");
		glfwTerminate();
		return nullptr;
	}

	glfwGetFramebufferSize(window, &screenx, &screeny);
	glViewport(0, 0, screenx, screeny);

	glViewport(0, 0, screenx, screeny); //this sets the screen size

	glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);//Oh no the user was annoying and changed the window size. FIX IT

	glEnable(GL_DEPTH_TEST);

	glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED); // hide + lock cursor
	//glLineWidth(5.0f);

	//glEnable(GL_CULL_FACE);
	//glCullFace(GL_BACK);
	//glFrontFace(GL_CW);
	//glEnable(GL_FRAMEBUFFER_SRGB);

	//glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_BLEND);
	//glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);


	glfwSetCursorPosCallback(window, mouse_callback);
	glfwSetKeyCallback(window, key_callback);
	glfwSetWindowCloseCallback(window, window_close_callback);
	std::signal(SIGINT, handleTerminationSignal);
	std::signal(SIGTERM, handleTerminationSignal);
	glfwSetCharCallback(window, char_callback);
	glfwSetMouseButtonCallback(window, mouse_button_callback);
	glfwSetScrollCallback(window, scroll_callback);

	gGuiFont.init("font/default8.png");
	gGuiContext.font = &gGuiFont;
	gGuiOptions.load("options.txt");
	gGuiContext.options = &gGuiOptions;
	I18n::loadLanguages();
	I18n::chooseLanguage(gGuiOptions.language);
	SoundEngine::init();
	SoundEngine::setMasterVolume(gGuiOptions.soundVolume);
	gGuiContext.onPlayUISound = [](const std::string& name, float volume, float pitch) {
		SoundEngine::playUI(name, volume, pitch);
	};
	gGuiContext.onPlayIndividualSound = [](const std::string& eventName, float x, float y, float z) {
		SoundEngine::playIndividualEvent(eventName, x, y, z);
	};
	updateGuiScale();
	ScreenFactory::openStartMenu(&gGuiContext);
	glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);

	return window;
}



//decompiled
void /*MinecraftClient::*/updateFoliageColors()
{
	mce::TextureGroup* textureGroup = &texgroup;//mTextures;

	auto foliage = textureGroup->getTexturePair(
		ResourceLocation("textures/colormap/foliage")
	);

	auto evergreen = textureGroup->getTexturePair(
		ResourceLocation("textures/colormap/evergreen")
	);

	auto birch = textureGroup->getTexturePair(
		ResourceLocation("textures/colormap/birch")
	);

	auto grass = textureGroup->getTexturePair(
		ResourceLocation("textures/colormap/grass")
	);

	FoliageColor::setFoliageColorPalette(*foliage.unwrap().getTextureData());

	FoliageColor::setFoliageEvergreenColorPalette(*evergreen.unwrap().getTextureData());

	FoliageColor::setFoliageBirchColorPalette(*birch.unwrap().getTextureData());

	FoliageColor::setGrassColorPalette(*grass.unwrap().getTextureData());
}

namespace {

struct SpiralOffset {
	int dx, dz, d2;
};

const std::vector<SpiralOffset>& getCachedSpiralOffsets(int radius) {
	static std::unordered_map<int, std::vector<SpiralOffset>> sCache;
	auto it = sCache.find(radius);
	if (it != sCache.end()) {
		return it->second;
	}
	std::vector<SpiralOffset> out;
	out.reserve(static_cast<size_t>((2 * radius + 1) * (2 * radius + 1)));
	for (int x = -radius; x <= radius; ++x) {
		for (int z = -radius; z <= radius; ++z) {
			out.push_back({x, z, x * x + z * z});
		}
	}
	std::sort(out.begin(), out.end(), [](const SpiralOffset& a, const SpiralOffset& b) {
		return a.d2 < b.d2;
	});
	return sCache.emplace(radius, std::move(out)).first->second;
}

struct FrustumPlanes {
	glm::vec4 planes[6]{};

	void extract(const glm::mat4& clip) {
		const glm::vec4 row0(clip[0][0], clip[1][0], clip[2][0], clip[3][0]);
		const glm::vec4 row1(clip[0][1], clip[1][1], clip[2][1], clip[3][1]);
		const glm::vec4 row2(clip[0][2], clip[1][2], clip[2][2], clip[3][2]);
		const glm::vec4 row3(clip[0][3], clip[1][3], clip[2][3], clip[3][3]);
		planes[0] = row3 + row0; // Left
		planes[1] = row3 - row0; // Right
		planes[2] = row3 + row1; // Bottom
		planes[3] = row3 - row1; // Top
		planes[4] = row3 + row2; // Near
		planes[5] = row3 - row2; // Far
		for (int i = 0; i < 6; ++i) {
			const float len = glm::length(glm::vec3(planes[i]));
			if (len > 1e-6f) {
				planes[i] /= len;
			}
		}
	}

	bool isBoxVisible(const BlockPos& minPos, float pad, const glm::vec3& camPos, float extentX = 16.0f, float extentZ = 16.0f) const {
		const float minX = static_cast<float>(minPos.x) - pad - camPos.x;
		const float minY = static_cast<float>(minPos.y) - pad - camPos.y;
		const float minZ = static_cast<float>(minPos.z) - pad - camPos.z;
		const float maxX = static_cast<float>(minPos.x) + extentX + pad - camPos.x;
		const float maxY = static_cast<float>(minPos.y + 16) + pad - camPos.y;
		const float maxZ = static_cast<float>(minPos.z) + extentZ + pad - camPos.z;
		for (int i = 0; i < 6; ++i) {
			const glm::vec4& p = planes[i];
			const float px = (p.x >= 0.0f) ? maxX : minX;
			const float py = (p.y >= 0.0f) ? maxY : minY;
			const float pz = (p.z >= 0.0f) ? maxZ : minZ;
			if (p.x * px + p.y * py + p.z * pz + p.w < 0.0f) {
				return false;
			}
		}
		return true;
	}
};

std::unordered_set<ChunkPos>* gActiveDirtyMeshChunks = nullptr;

void rebuildSubChunkAt(const ChunkPos& cp, int subY,
                       std::unordered_map<ChunkPos, RenderChunk*[8]>& rc,
                       std::unique_ptr<RenderChunkBuilder>& chunkBuilder,
                       const Vec3& camPos) {
	if (subY < 0 || subY >= 8) return;
	auto it = rc.find(cp);
	if (it == rc.end() || it->second[subY] == nullptr) return;
	RenderChunk* chunkPart = it->second[subY];
	chunkPart->setDirty(Tick(0), true);
	if (!chunkPart->isBuildState(RenderChunk::BuildState::Dirty)) {
		if (gActiveDirtyMeshChunks) {
			gActiveDirtyMeshChunks->insert(cp);
		}
		return;
	}
	chunkPart->startRebuild(std::move(chunkBuilder), false);
	chunkPart->rebuild(gGuiOptions.fancyGraphics, true, 0, gGuiOptions.greedyMeshing, false);
	chunkBuilder = chunkPart->endRebuild(camPos);
	ChunkPerfMetrics::instance.meshRebuilds.fetch_add(1, std::memory_order_relaxed);
}

void rebuildChunksForBlock(const BlockPos& pos,
                           std::unordered_map<ChunkPos, RenderChunk*[8]>& rc,
                           std::unique_ptr<RenderChunkBuilder>& chunkBuilder,
                           const Vec3& camPos) {
	ChunkPos baseCp(pos);
	int subY = pos.y >> 4;
	int lx = pos.x & 15;
	int ly = pos.y & 15;
	int lz = pos.z & 15;

	rebuildSubChunkAt(baseCp, subY, rc, chunkBuilder, camPos);
	if (lx == 0) rebuildSubChunkAt(ChunkPos(baseCp.x - 1, baseCp.z), subY, rc, chunkBuilder, camPos);
	if (lx == 15) rebuildSubChunkAt(ChunkPos(baseCp.x + 1, baseCp.z), subY, rc, chunkBuilder, camPos);
	if (lz == 0) rebuildSubChunkAt(ChunkPos(baseCp.x, baseCp.z - 1), subY, rc, chunkBuilder, camPos);
	if (lz == 15) rebuildSubChunkAt(ChunkPos(baseCp.x, baseCp.z + 1), subY, rc, chunkBuilder, camPos);
	if (ly == 0 && subY > 0) rebuildSubChunkAt(baseCp, subY - 1, rc, chunkBuilder, camPos);
	if (ly == 15 && subY < 7) rebuildSubChunkAt(baseCp, subY + 1, rc, chunkBuilder, camPos);
}

void updateLightingAndRebuildChunks(BlockSource& region,
                                    const BlockPos& pos,
                                    std::unordered_map<ChunkPos, RenderChunk*[8]>& rc,
                                    std::unique_ptr<RenderChunkBuilder>& chunkBuilder,
                                    const Vec3& camPos) {
	WorldLighting::TouchedSubChunkMap touchedSubChunks;
	WorldLighting::updateLocalLighting(region, pos, 15, nullptr, &touchedSubChunks);

	// Rebuild the edited block's subchunk & immediate touching seams immediately;
	// wider lighting spill updates are queued into DirtyChunkSorter via setDirty().
	rebuildChunksForBlock(pos, rc, chunkBuilder, camPos);

	ChunkPos baseCp(pos);
	int baseSubY = pos.y >> 4;
	int lx = pos.x & 15;
	int ly = pos.y & 15;
	int lz = pos.z & 15;
	for (const auto& kv : touchedSubChunks) {
		auto it = rc.find(kv.first);
		if (it == rc.end()) continue;
		for (int sy = 0; sy < 8; ++sy) {
			if ((kv.second & (1u << sy)) == 0) continue;
			const bool alreadyRebuilt =
				(kv.first == baseCp && (sy == baseSubY || (ly == 0 && sy == baseSubY - 1) || (ly == 15 && sy == baseSubY + 1))) ||
				(sy == baseSubY && ((lx == 0 && kv.first == ChunkPos(baseCp.x - 1, baseCp.z)) ||
				                    (lx == 15 && kv.first == ChunkPos(baseCp.x + 1, baseCp.z)) ||
				                    (lz == 0 && kv.first == ChunkPos(baseCp.x, baseCp.z - 1)) ||
				                    (lz == 15 && kv.first == ChunkPos(baseCp.x, baseCp.z + 1))));
			if (alreadyRebuilt) continue;
			if (it->second[sy]) {
				it->second[sy]->setDirty(Tick(0), false);
				if (gActiveDirtyMeshChunks) {
					gActiveDirtyMeshChunks->insert(kv.first);
				}
			}
		}
	}
}

void drawBlockSelectionOutline(const BlockPos& pos, const AABB& localShape,
                               const glm::mat4& projection, const glm::mat4& view) {
	const float eps = 0.0025f;
	float minX = pos.x + localShape.min.x - eps;
	float minY = pos.y + localShape.min.y - eps;
	float minZ = pos.z + localShape.min.z - eps;
	float maxX = pos.x + localShape.max.x + eps;
	float maxY = pos.y + localShape.max.y + eps;
	float maxZ = pos.z + localShape.max.z + eps;

	glUseProgram(0);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(projection));
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(view));

	glDisable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glLineWidth(2.0f);
	glColor4f(0.0f, 0.0f, 0.0f, 0.45f);

	glBegin(GL_LINES);
	// Bottom face
	glVertex3f(minX, minY, minZ); glVertex3f(maxX, minY, minZ);
	glVertex3f(maxX, minY, minZ); glVertex3f(maxX, minY, maxZ);
	glVertex3f(maxX, minY, maxZ); glVertex3f(minX, minY, maxZ);
	glVertex3f(minX, minY, maxZ); glVertex3f(minX, minY, minZ);
	// Top face
	glVertex3f(minX, maxY, minZ); glVertex3f(maxX, maxY, minZ);
	glVertex3f(maxX, maxY, minZ); glVertex3f(maxX, maxY, maxZ);
	glVertex3f(maxX, maxY, maxZ); glVertex3f(minX, maxY, maxZ);
	glVertex3f(minX, maxY, maxZ); glVertex3f(minX, maxY, minZ);
	// Vertical edges
	glVertex3f(minX, minY, minZ); glVertex3f(minX, maxY, minZ);
	glVertex3f(maxX, minY, minZ); glVertex3f(maxX, maxY, minZ);
	glVertex3f(maxX, minY, maxZ); glVertex3f(maxX, maxY, maxZ);
	glVertex3f(minX, minY, maxZ); glVertex3f(minX, maxY, maxZ);
	glEnd();

	glDisable(GL_BLEND);
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
}

void drawBlockBreakOverlay(const BlockPos& pos, const AABB& localShape, float progress,
                           const glm::mat4& projection, const glm::mat4& view) {
	if (progress <= 0.0f) return;
	float p = std::max(0.0f, std::min(1.0f, progress));
	int stage = std::max(0, std::min(9, static_cast<int>(p * 10.0f)));
	float minX = pos.x + localShape.min.x;
	float minY = pos.y + localShape.min.y;
	float minZ = pos.z + localShape.min.z;
	float maxX = pos.x + localShape.max.x;
	float maxY = pos.y + localShape.max.y;
	float maxZ = pos.z + localShape.max.z;

	glUseProgram(0);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(projection));
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(view));

	glActiveTexture(GL_TEXTURE0);
	glEnable(GL_TEXTURE_2D);
	GuiComponent::bindTexture("textures/environment/destroy_stage_" + std::to_string(stage) + ".png");
	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_DST_COLOR, GL_ZERO);
	glEnable(GL_POLYGON_OFFSET_FILL);
	glPolygonOffset(-1.0f, -1.0f);
	glDepthMask(GL_FALSE);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	glBegin(GL_QUADS);
	// Bottom (-Y) & Top (+Y)
	glTexCoord2f(0.0f, 0.0f); glVertex3f(minX, minY, minZ);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(maxX, minY, minZ);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(maxX, minY, maxZ);
	glTexCoord2f(0.0f, 1.0f); glVertex3f(minX, minY, maxZ);

	glTexCoord2f(0.0f, 0.0f); glVertex3f(minX, maxY, minZ);
	glTexCoord2f(0.0f, 1.0f); glVertex3f(minX, maxY, maxZ);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(maxX, maxY, maxZ);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(maxX, maxY, minZ);

	// North (-Z) & South (+Z)
	glTexCoord2f(1.0f, 1.0f); glVertex3f(minX, minY, minZ);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(minX, maxY, minZ);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(maxX, maxY, minZ);
	glTexCoord2f(0.0f, 1.0f); glVertex3f(maxX, minY, minZ);

	glTexCoord2f(0.0f, 1.0f); glVertex3f(minX, minY, maxZ);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(maxX, minY, maxZ);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(maxX, maxY, maxZ);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(minX, maxY, maxZ);

	// West (-X) & East (+X)
	glTexCoord2f(0.0f, 1.0f); glVertex3f(minX, minY, minZ);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(minX, minY, maxZ);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(minX, maxY, maxZ);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(minX, maxY, minZ);

	glTexCoord2f(1.0f, 1.0f); glVertex3f(maxX, minY, minZ);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(maxX, maxY, minZ);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(maxX, maxY, maxZ);
	glTexCoord2f(0.0f, 1.0f); glVertex3f(maxX, minY, maxZ);
	glEnd();

	glDisable(GL_POLYGON_OFFSET_FILL);
	glPolygonOffset(0.0f, 0.0f);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_BLEND);
	glDepthMask(GL_TRUE);
	glEnable(GL_CULL_FACE);
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
}

struct MiningTargetInfo {
	bool canBreak = false;
	bool canHarvest = false;
	float breakTime = 0.25f;
	bool effectiveTool = false;
};

MiningTargetInfo evaluateBlockMining(const Block* block, const ItemInstance& held, const Player* player = nullptr) {
	MiningTargetInfo out;
	if (!block) return out;
	float hardness = block->getDestroySpeed();
	if (hardness < 0.0f) return out;
	out.canBreak = true;

	const Material& mat = block->getMaterial();
	const bool hasHeld = !held.isNull() && held.getItem() != nullptr;
	float speedMult = hasHeld ? const_cast<ItemInstance&>(held).getDestroySpeed(block) : 1.0f;
	out.effectiveTool = (speedMult > 1.0f);
	out.canHarvest = mat.isAlwaysDestroyable() || (hasHeld && const_cast<ItemInstance&>(held).canDestroySpecial(block));

	float effSpeed = std::max(1.0f, speedMult);
	if (player) {
		if (MobEffect::DIG_SPEED && player->hasEffect(*MobEffect::DIG_SPEED)) {
			const MobEffectInstance* haste = player->getEffect(*MobEffect::DIG_SPEED);
			const int lvl = (haste ? haste->getAmplifier() : 0) + 1;
			effSpeed *= (1.0f + 0.2f * static_cast<float>(lvl));
		}
		if (MobEffect::DIG_SLOWDOWN && player->hasEffect(*MobEffect::DIG_SLOWDOWN)) {
			const MobEffectInstance* fatigue = player->getEffect(*MobEffect::DIG_SLOWDOWN);
			const int lvl = (fatigue ? fatigue->getAmplifier() : 0) + 1;
			effSpeed *= std::pow(0.3f, static_cast<float>(lvl));
		}
	}

	if (hardness <= 0.0001f) {
		out.breakTime = 0.0f;
	} else {
		float divisor = out.canHarvest ? 1.5f : 5.0f;
		out.breakTime = std::max(0.05f, hardness * divisor / std::max(0.0001f, effSpeed));
	}
	return out;
}

bool areChunkNeighborsLoaded(ChunkSource& cs, const ChunkPos& cp) {
	for (int dx = -1; dx <= 1; ++dx) {
		for (int dz = -1; dz <= 1; ++dz) {
			auto* lc = cs.getExistingChunk(ChunkPos(cp.x + dx, cp.z + dz));
			if (!lc || lc->getState() != ChunkState::Loaded) {
				return false;
			}
		}
	}
	return true;
}

bool isRedstoneLoadableBlock(BlockID id) {
	const Block* b = Block::mBlocks[id];
	if (!b) return false;
	return (b == Block::mUnpoweredRepeater || b == Block::mPoweredRepeater ||
	        b == Block::mUnpoweredComparator || b == Block::mPoweredComparator ||
	        b == Block::mRedStoneDust || b == Block::mLever ||
	        b == Block::mUnlitRedStoneTorch || b == Block::mLitRedStoneTorch ||
	        b == Block::mUnlitRedStoneLamp || b == Block::mLitRedStoneLamp ||
	        b == Block::mPiston || b == Block::mStickyPiston ||
	        b == Block::mStoneButton || b == Block::mWoodButton ||
	        b == Block::mStonePressurePlate || b == Block::mWoodPressurePlate ||
	        b == Block::mLightWeightedPressurePlate || b == Block::mHeavyWeightedPressurePlate ||
	        b == Block::mDaylightDetector || b == Block::mDaylightDetectorInverted ||
	        b == Block::mHopper || b == Block::mDispenser || b == Block::mDropper ||
	        b == Block::mObserver || b == Block::mTripwireHook ||
	        b == Block::mTNT || b == Block::mNote ||
	        b == Block::mWoodenDoor || b == Block::mWoodenDoorSpruce ||
	        b == Block::mWoodenDoorBirch || b == Block::mWoodenDoorJungle ||
	        b == Block::mWoodenDoorAcacia || b == Block::mWoodenDoorDarkOak ||
	        b == Block::mIronDoor || b == Block::mTrapdoor || b == Block::mIronTrapdoor ||
	        b == Block::mFenceGateOak || b == Block::mSpuceFenceGate ||
	        b == Block::mBirchFenceGate || b == Block::mJungleFenceGate ||
	        b == Block::mAcaciaFenceGate || b == Block::mDarkOakFenceGate ||
	        b == Block::mRail || b == Block::mGoldenRail ||
	        b == Block::mDetectorRail || b == Block::mActivatorRail ||
	        b == Block::mChest || b == Block::mTrappedChest);
}

void syncLoadedChunkRedstoneAndContainers(BlockSource& region, LevelChunk& lc, const GuiContext& ctx) {
	const ChunkPos cp = lc.getPosition();
	const int baseX = cp.x << 4;
	const int baseZ = cp.z << 4;
	region.setPlaceChunkPos(cp);
	const auto& subChunks = lc.getSubChunks();
	for (size_t scIdx = 0; scIdx < subChunks.size(); ++scIdx) {
		const auto& sc = subChunks[scIdx];
		if (!sc || !sc->hasBlocks()) continue;
		const int baseY = static_cast<int>(scIdx) << 4;
		for (uint8_t lx = 0; lx < 16; ++lx) {
			for (uint8_t lz = 0; lz < 16; ++lz) {
				for (uint8_t ly = 0; ly < 16; ++ly) {
					const BlockID id = sc->mBlocks[SubChunkBlockPos(lx, ly, lz).index()];
					if (id != 0 && isRedstoneLoadableBlock(id)) {
						Block::mBlocks[id]->onLoaded(region, BlockPos(baseX + lx, baseY + ly, baseZ + lz));
					}
				}
			}
		}
	}
	for (const auto& kv : ctx.chests) {
		if (kv.first.x == INT_MIN) continue;
		if ((kv.first.x >> 4) == cp.x && (kv.first.z >> 4) == cp.z) {
			BlockPos bp(kv.first.x, kv.first.y, kv.first.z);
			if (auto* chest = dynamic_cast<ChestBlockEntity*>(region.getBlockEntity(bp))) {
				// Legacy world_meta.json migration: only fill chests that LevelDB left empty.
				bool beEmpty = true;
				for (int i = 0; i < ChestBlockEntity::CONTAINER_SIZE && beEmpty; ++i) {
					const ItemInstance* cur = chest->getItem(i);
					if (cur && !cur->isNull() && cur->getStackSize() > 0) beEmpty = false;
				}
				if (beEmpty) {
					for (int i = 0; i < ChestBlockEntity::CONTAINER_SIZE; ++i) {
						chest->setItem(i, kv.second.slots[static_cast<size_t>(i)]);
					}
					chest->setChanged();
				}
			}
		}
	}
	for (const auto& kv : ctx.furnaces) {
		if ((kv.first.x >> 4) == cp.x && (kv.first.z >> 4) == cp.z) {
			BlockPos bp(kv.first.x, kv.first.y, kv.first.z);
			if (auto* furnace = dynamic_cast<FurnaceBlockEntity*>(region.getBlockEntity(bp))) {
				auto slotEmpty = [&](int slot) {
					const ItemInstance* cur = furnace->getItem(slot);
					return !cur || cur->isNull() || cur->getStackSize() <= 0;
				};
				if (slotEmpty(FurnaceBlockEntity::SLOT_INPUT) && slotEmpty(FurnaceBlockEntity::SLOT_FUEL) &&
				    slotEmpty(FurnaceBlockEntity::SLOT_RESULT)) {
					furnace->setItem(FurnaceBlockEntity::SLOT_INPUT, kv.second.input);
					furnace->setItem(FurnaceBlockEntity::SLOT_FUEL, kv.second.fuel);
					furnace->setItem(FurnaceBlockEntity::SLOT_RESULT, kv.second.output);
					furnace->setChanged();
				}
			}
		}
	}
}

bool openInteractiveBlockScreen(BlockSource& region, const BlockPos& pos, BlockID id, GuiContext& guiCtx,
                                const std::vector<WorldMobEntity>* mobs = nullptr, const glm::vec3* playerPos = nullptr) {
	const Block* block = Block::mBlocks[id];
	if (!block) return false;
	if (block == Block::mWorkBench) {
		ScreenFactory::openWorkbench(&guiCtx, false, BlockCoordKey{ pos.x, pos.y, pos.z });
		return true;
	}
	if (block == Block::mStonecutterBench) {
		// MCPE 1.0.2.1: Stonecutter is decorative (Player::startStonecutting is a no-op)
		return false;
	}
	if (block == Block::mFurnace || block == Block::mLitFurnace) {
		guiCtx.activeRegion = &region;
		ScreenFactory::openFurnace(&guiCtx, BlockCoordKey{ pos.x, pos.y, pos.z });
		return true;
	}
	if (block == Block::mChest || block == Block::mTrappedChest) {
		bool isDouble = false;
		BlockCoordKey primary{ pos.x, pos.y, pos.z };
		BlockCoordKey secondary{};
		const FacingID horiz[] = { Facing::NORTH, Facing::SOUTH, Facing::WEST, Facing::EAST };
		for (FacingID f : horiz) {
			BlockPos np = pos + Facing::DIRECTION[f];
			if (region.getBlockID(np) == id) {
				isDouble = true;
				BlockCoordKey neighbor{ np.x, np.y, np.z };
				if (neighbor.x < primary.x || (neighbor.x == primary.x && neighbor.z < primary.z)) {
					secondary = primary;
					primary = neighbor;
				} else {
					secondary = neighbor;
				}
				break;
			}
		}
		if (auto* pChest = dynamic_cast<ChestBlockEntity*>(region.getBlockEntity(BlockPos(primary.x, primary.y, primary.z)))) {
			if (!pChest->canOpen(region)) return true;
		}
		if (isDouble) {
			if (auto* sChest = dynamic_cast<ChestBlockEntity*>(region.getBlockEntity(BlockPos(secondary.x, secondary.y, secondary.z)))) {
				if (!sChest->canOpen(region)) return true;
			}
		}
		guiCtx.activeRegion = &region;
		SoundEngine::playIndividualEvent("chest.open", pos.x + 0.5f, pos.y + 0.5f, pos.z + 0.5f);
		ScreenFactory::openChest(&guiCtx, primary, isDouble, secondary);
		return true;
	}
	if (block == Block::mEnderChest) {
		if (region.isSolidBlockingBlock(pos.above())) return true;
		guiCtx.activeRegion = &region;
		SoundEngine::playIndividualEvent("chest.open", pos.x + 0.5f, pos.y + 0.5f, pos.z + 0.5f);
		ScreenFactory::openEnderChest(&guiCtx, BlockCoordKey{ INT_MIN, 0, INT_MIN }, BlockCoordKey{ pos.x, pos.y, pos.z });
		return true;
	}
	if (block == Block::mDispenser) {
		guiCtx.activeRegion = &region;
		auto* cont = dynamic_cast<Container*>(region.getBlockEntity(pos));
		std::string title = (cont && cont->hasCustomName()) ? cont->getName() : "Dispenser";
		ScreenFactory::openRedstoneContainer(&guiCtx, BlockCoordKey{ pos.x, pos.y, pos.z }, title, 3, 3);
		return true;
	}
	if (block == Block::mDropper) {
		guiCtx.activeRegion = &region;
		auto* cont = dynamic_cast<Container*>(region.getBlockEntity(pos));
		std::string title = (cont && cont->hasCustomName()) ? cont->getName() : "Dropper";
		ScreenFactory::openRedstoneContainer(&guiCtx, BlockCoordKey{ pos.x, pos.y, pos.z }, title, 3, 3);
		return true;
	}
	if (block == Block::mHopper) {
		guiCtx.activeRegion = &region;
		auto* cont = dynamic_cast<Container*>(region.getBlockEntity(pos));
		std::string title = (cont && cont->hasCustomName()) ? cont->getName() : "Item Hopper";
		ScreenFactory::openRedstoneContainer(&guiCtx, BlockCoordKey{ pos.x, pos.y, pos.z }, title, 5, 1);
		return true;
	}
	if (block == Block::mChalkboard) {
		guiCtx.activeRegion = &region;
		BlockPos basePos = pos;
		if (auto* cb = dynamic_cast<ChalkboardBlockEntity*>(region.getBlockEntity(pos))) {
			if (auto* base = cb->getBaseChalkboard(region)) {
				basePos = base->getPosition();
			}
		}
		ScreenFactory::openChalkboard(&guiCtx, BlockCoordKey{ basePos.x, basePos.y, basePos.z });
		return true;
	}
	if (block == Block::mBrewingStand) {
		guiCtx.activeRegion = &region;
		ScreenFactory::openBrewingStand(&guiCtx, BlockCoordKey{ pos.x, pos.y, pos.z });
		return true;
	}
	if (block == Block::mEnchantingTable) {
		guiCtx.activeRegion = &region;
		ScreenFactory::openEnchanting(&guiCtx, BlockCoordKey{ pos.x, pos.y, pos.z });
		return true;
	}
	if (block == Block::mAnvil) {
		guiCtx.activeRegion = &region;
		ScreenFactory::openAnvil(&guiCtx, BlockCoordKey{ pos.x, pos.y, pos.z });
		return true;
	}
	if (block == Block::mBeacon) {
		guiCtx.activeRegion = &region;
		ScreenFactory::openBeacon(&guiCtx, BlockCoordKey{ pos.x, pos.y, pos.z });
		return true;
	}
	if (block == Block::mBed) {
		if (!region.getDimension().mayRespawn()) {
			return false;
		}
		BlockPos headPos = pos;
		FullBlock fb = region.getBlockAndData(pos);
		if (!BedBlock::isHeadPiece(fb.data)) {
			int dir = Block::mBed->getBlockState(BlockState::Direction).get<int>(fb.data);
			BlockPos candidate(pos.x + BedBlock::HEAD_DIRECTION_OFFSETS[dir][0],
			                   pos.y,
			                   pos.z + BedBlock::HEAD_DIRECTION_OFFSETS[dir][1]);
			if (region.getBlockID(candidate) == Block::mBed->mID) {
				headPos = candidate;
			}
		}
		if (playerPos) {
			if (std::abs(playerPos->x - (pos.x + 0.5f)) > 3.5f ||
			    std::abs(playerPos->y - (pos.y + 0.5f)) > 2.5f ||
			    std::abs(playerPos->z - (pos.z + 0.5f)) > 3.5f) {
				guiCtx.statusBannerText = "You may not rest now, the bed is too far away";
				guiCtx.statusBannerTimer = 2.5f;
				return true;
			}
		}
		BlockPos standPos = headPos.above();
		BlockPos foundStand;
		if (BedBlock::findStandUpPosition(region, headPos, 0, foundStand)) {
			standPos = foundStand;
		}
		// MCPE 1.0.2.1 Player::setRespawnPosition(headPos, true): save bed head pos so checkBed() + findStandUpPosition() validate on respawn
		guiCtx.hasBedSpawn = true;
		guiCtx.bedSpawnX = headPos.x;
		guiCtx.bedSpawnY = headPos.y;
		guiCtx.bedSpawnZ = headPos.z;

		int64_t dayTime = guiCtx.worldTime % 24000;
		bool isNightOrStorm = (dayTime >= 12541 && dayTime < 23458) || region.getDimension().getWeather().isLightning();
		if (!isNightOrStorm) {
			guiCtx.statusBannerText = "You can only sleep at night";
			guiCtx.statusBannerTimer = 2.5f;
			return true;
		}
		if (mobs) {
			for (const auto& m : *mobs) {
				if (m.health <= 0 || !m.isHostile()) continue;
				if (std::abs(m.pos.x - (headPos.x + 0.5f)) <= 8.0f &&
				    std::abs(m.pos.y - static_cast<float>(headPos.y)) <= 5.0f &&
				    std::abs(m.pos.z - (headPos.z + 0.5f)) <= 8.0f) {
					guiCtx.statusBannerText = "You may not rest now, there are monsters nearby";
					guiCtx.statusBannerTimer = 2.5f;
					return true;
				}
			}
		}
		static const float BED_OFFS_X[4] = { 0.5f, 0.1f, 0.5f, 0.9f };
		static const float BED_OFFS_Z[4] = { 0.9f, 0.5f, 0.1f, 0.5f };
		FullBlock headFb = region.getBlockAndData(headPos);
		int headDir = Block::mBed->getBlockState(BlockState::Direction).get<int>(headFb.data) & 3;
		guiCtx.sleepEnterRequested = true;
		guiCtx.sleepCamX = static_cast<float>(headPos.x) + BED_OFFS_X[headDir];
		guiCtx.sleepCamY = static_cast<float>(headPos.y) + 0.9375f + 0.12f;
		guiCtx.sleepCamZ = static_cast<float>(headPos.z) + BED_OFFS_Z[headDir];
		guiCtx.sleepCamYaw = static_cast<float>(headDir * 90) - 90.0f;
		guiCtx.sleepStandX = standPos.x;
		guiCtx.sleepStandY = standPos.y;
		guiCtx.sleepStandZ = standPos.z;
		ScreenFactory::openInBed(&guiCtx);
		return true;
	}
	return false;
}

struct WorldItemEntity {
	ItemInstance item;
	Vec3 pos;
	Vec3 prevPos;
	Vec3 vel;
	int age = 0;
	int delayBeforePickup = 0;
	float hoverStart = 0.0f;
	bool onGround = false;
	int lifeTime = 6000;
	int health = 5;
	int onFireTicks = 0;
	bool wasInWater = false;
};

struct TakeItemAnim {
	ItemInstance item;
	Vec3 startPos;
	int age = 0;
	int maxAge = 3;
	float hoverStart = 0.0f;
	int itemAgeAtPickup = 0;
};

static std::vector<TakeItemAnim> gTakeItemAnims;
static MobManager* gMobManagerPtr = nullptr;

static void putPlayerItems(CompoundTag& tag, const char* key, const ItemInstance* items, int n) {
	auto list = make_unique<ListTag>();
	for (int i = 0; i < n; ++i) {
		ItemInstance it = items[i];
		if (it.isNull() || it.getStackSize() <= 0) continue;
		auto t = it.save();
		if (!t) continue;
		t->putByte("Slot", static_cast<char>(i));
		list->add(std::move(t));
	}
	tag.put(key, std::move(list));
}

static bool getPlayerItems(const CompoundTag& tag, const char* key, ItemInstance* items, int n) {
	const ListTag* list = tag.getList(key);
	if (!list) return false;
	for (int i = 0; i < n; ++i) items[i] = ItemInstance();
	for (size_t i = 0; i < list->size(); ++i) {
		const CompoundTag* t = list->getCompound(i);
		if (!t) continue;
		const int slot = static_cast<uint8_t>(t->getByte("Slot"));
		if (slot < 0 || slot >= n) continue;
		ItemInstance inst;
		inst.load(*t);
		if (!inst.isNull() && inst.isValid() && inst.getStackSize() > 0) items[slot] = inst;
	}
	return true;
}

// Native LevelDB player record (key "~local_player"): full item NBT, Ender Chest, effects, fire.
static void persistLocalPlayer(Level* level, Player* player) {
	if (!level) return;
	CompoundTag tag;
	putPlayerItems(tag, "Inventory", gGuiContext.inventorySlots.data(), 36);
	putPlayerItems(tag, "Armor", gGuiContext.armorSlots.data(), 4);
	auto ec = gGuiContext.chests.find(BlockCoordKey{ INT_MIN, 0, INT_MIN });
	if (ec != gGuiContext.chests.end()) {
		putPlayerItems(tag, "EnderChestInventory", ec->second.slots.data(), 27);
	}
	tag.putInt("SelectedInventorySlot", gGuiContext.selectedHotbarSlot);
	tag.putInt("DimensionId", gGuiContext.playerDimension);
	tag.putShort("Fire", static_cast<short>(std::max(0, std::min(gPlayerFireTicks, 32767))));
	tag.putBoolean("SpawnSet", gGuiContext.hasBedSpawn);
	tag.putInt("SpawnX", gGuiContext.bedSpawnX);
	tag.putInt("SpawnY", gGuiContext.bedSpawnY);
	tag.putInt("SpawnZ", gGuiContext.bedSpawnZ);
	tag.putInt("NextMapId", gGuiContext.nextMapId);
	if (player) {
		auto effects = make_unique<ListTag>();
		for (const MobEffectInstance& e : player->getAllEffects()) {
			auto et = make_unique<CompoundTag>();
			et->putByte("Id", static_cast<char>(e.getId()));
			et->putByte("Amplifier", static_cast<char>(e.getAmplifier()));
			et->putInt("Duration", e.getDuration());
			et->putBoolean("Ambient", e.isAmbient());
			et->putBoolean("ShowParticles", e.isVisible());
			effects->add(std::move(et));
		}
		tag.put("ActiveEffects", std::move(effects));
	}
	level->getLevelStorage().saveData("~local_player", tag);
}

static void restoreLocalPlayer(Level* level, Player* player) {
	if (!level) return;
	std::string raw = level->getLevelStorage().loadData("~local_player");
	if (raw.empty()) return;
	StringByteInput in(raw);
	Unique<CompoundTag> tag = NbtIo::read(in);
	if (!tag) return;
	if (tag->contains("Inventory")) {
		getPlayerItems(*tag, "Inventory", gGuiContext.inventorySlots.data(), 36);
		getPlayerItems(*tag, "Armor", gGuiContext.armorSlots.data(), 4);
		gGuiContext.inventoryInitialized = true;
	}
	if (tag->contains("EnderChestInventory")) {
		ChestData& cd = gGuiContext.chests[BlockCoordKey{ INT_MIN, 0, INT_MIN }];
		getPlayerItems(*tag, "EnderChestInventory", cd.slots.data(), 27);
	}
	gPlayerFireTicks = std::max(0, static_cast<int>(tag->getShort("Fire")));
	if (tag->contains("NextMapId")) {
		gGuiContext.nextMapId = std::max(gGuiContext.nextMapId, tag->getInt("NextMapId"));
	}
	if (player) {
		if (const ListTag* effects = tag->getList("ActiveEffects")) {
			for (size_t i = 0; i < effects->size(); ++i) {
				const CompoundTag* et = effects->getCompound(i);
				if (!et) continue;
				const int dur = et->getInt("Duration");
				if (dur <= 0) continue;
				player->addEffect(MobEffectInstance(static_cast<int>(static_cast<uint8_t>(et->getByte("Id"))), dur,
				                                    static_cast<int>(static_cast<uint8_t>(et->getByte("Amplifier"))),
				                                    et->getBoolean("Ambient"), et->getBoolean("ShowParticles")));
			}
		}
	}
}

static void serializeChunkWorldItems(const ChunkPos& cp,
                                     std::vector<WorldItemEntity>& items,
                                     LevelChunk& lc,
                                     bool removeFromList) {
	std::string encoded;
	StringByteOutput stream(encoded);
	bool anyWritten = false;

	for (size_t i = 0; i < items.size(); ) {
		const WorldItemEntity& e = items[i];
		ChunkPos itemCp(Math::floor(e.pos.x) >> 4, Math::floor(e.pos.z) >> 4);
		if (itemCp == cp) {
			if (!e.item.isNull() && e.item.getStackSize() > 0) {
				CompoundTag tag;
				tag.putInt("id", 64);
				tag.put("Pos", ListTagFloatAdder(e.pos.x)(e.pos.y)(e.pos.z).done());
				tag.put("Motion", ListTagFloatAdder(e.vel.x)(e.vel.y)(e.vel.z).done());
				tag.putShort("Age", static_cast<short>(std::max(0, std::min(e.age, 32767))));
				tag.putShort("PickupDelay", static_cast<short>(std::max(0, std::min(e.delayBeforePickup, 32767))));
				tag.putShort("Health", static_cast<short>(std::max(0, std::min(e.health, 32767))));
				tag.putShort("Fire", static_cast<short>(std::max(0, std::min(e.onFireTicks, 32767))));
				tag.putInt("LifeTime", e.lifeTime);

				auto itemTag = make_unique<CompoundTag>();
				itemTag->putShort("id", static_cast<short>(e.item.getId()));
				itemTag->putShort("Damage", static_cast<short>(e.item.getAuxValue()));
				itemTag->putByte("Count", static_cast<char>(e.item.getStackSize()));
				if (e.item.hasUserData() && e.item.getUserData()) {
					itemTag->putCompound("tag", e.item.getUserData()->clone());
				}
				tag.putCompound("Item", std::move(itemTag));

				NbtIo::write(&tag, stream);
				anyWritten = true;
			}
			if (removeFromList) {
				items[i] = std::move(items.back());
				items.pop_back();
				continue;
			}
		}
		++i;
	}

	auto& paintings = PaintingSystem::getPaintings();
	for (size_t i = 0; i < paintings.size(); ) {
		ChunkPos pCp(paintings[i].tileX >> 4, paintings[i].tileZ >> 4);
		if (pCp == cp) {
			if (auto pTag = PaintingSystem::savePaintingTag(paintings[i])) {
				NbtIo::write(pTag.get(), stream);
				anyWritten = true;
			}
			if (removeFromList) {
				paintings[i] = paintings.back();
				paintings.pop_back();
				continue;
			}
		}
		++i;
	}

	auto& minecarts = MinecartSystem::getMinecarts();
	for (size_t i = 0; i < minecarts.size(); ) {
		ChunkPos mCp(Math::floor(minecarts[i].posX) >> 4, Math::floor(minecarts[i].posZ) >> 4);
		if (mCp == cp) {
			if (auto mTag = MinecartSystem::saveMinecartTag(minecarts[i])) {
				NbtIo::write(mTag.get(), stream);
				anyWritten = true;
			}
			if (removeFromList) {
				minecarts[i] = minecarts.back();
				minecarts.pop_back();
				continue;
			}
		}
		++i;
	}

	// Mobs (id = 1000)
	if (gMobManagerPtr) {
		auto& mobList = gMobManagerPtr->mobs;
		for (size_t i = 0; i < mobList.size(); ) {
			const WorldMobEntity& wm = mobList[i];
			ChunkPos mobCp(Math::floor(wm.pos.x) >> 4, Math::floor(wm.pos.z) >> 4);
			if (mobCp == cp && wm.id != 0 && !(wm.riddenByPlayer && !removeFromList)) {
				CompoundTag mTag;
				if (MobManager::saveMobTag(wm, mTag)) {
					NbtIo::write(&mTag, stream);
					anyWritten = true;
				}
				if (removeFromList) {
					mobList[i] = std::move(mobList.back());
					mobList.pop_back();
					continue;
				}
			}
			++i;
		}
	}

	// Boats (id = 90)
	{
		auto& boats = BoatSystem::getBoats();
		for (size_t i = 0; i < boats.size(); ) {
			const auto& b = boats[i];
			ChunkPos bCp(Math::floor(b.posX) >> 4, Math::floor(b.posZ) >> 4);
			if (bCp == cp) {
				CompoundTag bTag;
				bTag.putInt("id", 90);
				bTag.put("Pos", ListTagFloatAdder(b.posX)(b.posY)(b.posZ).done());
				bTag.put("Motion", ListTagFloatAdder(b.motionX)(b.motionY)(b.motionZ).done());
				bTag.put("Rotation", ListTagFloatAdder(b.yaw)(0.0f).done());
				bTag.putInt("Variant", b.woodType);
				NbtIo::write(&bTag, stream);
				anyWritten = true;
				if (removeFromList) {
					boats[i] = boats.back();
					boats.pop_back();
					continue;
				}
			}
			++i;
		}
	}

	// End crystals (id = 71)
	{
		auto& crystals = ProjectileTntSystem::getEndCrystals();
		for (size_t i = 0; i < crystals.size(); ) {
			const auto& ec = crystals[i];
			ChunkPos cCp(Math::floor(ec.x) >> 4, Math::floor(ec.z) >> 4);
			if (cCp == cp) {
				CompoundTag cTag;
				cTag.putInt("id", 71);
				cTag.put("Pos", ListTagFloatAdder(ec.x)(ec.y)(ec.z).done());
				NbtIo::write(&cTag, stream);
				anyWritten = true;
				if (removeFromList) {
					crystals[i] = crystals.back();
					crystals.pop_back();
					continue;
				}
			}
			++i;
		}
	}

	// Arrows (id = 80)
	{
		auto& arrows = ProjectileTntSystem::getArrows();
		for (size_t i = 0; i < arrows.size(); ) {
			const auto& a = arrows[i];
			ChunkPos aCp(Math::floor(a.x) >> 4, Math::floor(a.z) >> 4);
			if (aCp == cp) {
				CompoundTag aTag;
				aTag.putInt("id", 80);
				aTag.put("Pos", ListTagFloatAdder(a.x)(a.y)(a.z).done());
				aTag.put("Motion", ListTagFloatAdder(a.vx)(a.vy)(a.vz).done());
				aTag.putInt("damage", a.damage);
				aTag.putBoolean("player", a.fromPlayer);
				aTag.putBoolean("inGround", a.inGround);
				aTag.putFloat("age", a.age);
				aTag.putInt("auxValue", a.potionAux);
				aTag.putInt("Punch", a.punchLevel);
				aTag.putBoolean("Fire", a.flaming);
				aTag.putBoolean("Infinite", a.infinite);
				NbtIo::write(&aTag, stream);
				anyWritten = true;
				if (removeFromList) {
					arrows[i] = arrows.back();
					arrows.pop_back();
					continue;
				}
			}
			++i;
		}
	}

	if (anyWritten) {
		lc.setSerializedEntitiesBuffer(std::move(encoded), true);
		lc.setHadSerializedEntities(true);
	} else if (lc.hadSerializedEntities()) {
		// Entities previously on disk were picked up/despawned; mark Entity field dirty so DB removes stale Tag::Entity
		lc.setSerializedEntitiesBuffer(std::string(), true);
		lc.setHadSerializedEntities(false);
	}
}

static void deserializeChunkWorldItems(LevelChunk& lc, std::vector<WorldItemEntity>& items) {
	if (!lc.hasSerializedEntities()) {
		return;
	}
	std::string encoded = lc.takeSerializedEntitiesBuffer();
	StringByteInput input(encoded);
	static Random loadItemRng;

	while (input.numBytesLeft() > 0) {
		auto tag = NbtIo::read(input);
		if (!tag) {
			break;
		}
		{
			const int eid = tag->getInt("id");
			if (eid == 1000) {
				if (gMobManagerPtr) gMobManagerPtr->loadMobTag(*tag);
				continue;
			}
			if (eid == 90) {
				if (const ListTag* bp = tag->getList("Pos"); bp && bp->size() >= 3) {
					float byaw = 0.0f;
					if (const ListTag* br = tag->getList("Rotation"); br && br->size() >= 1) byaw = br->getFloat(0);
					auto& b = BoatSystem::spawnBoat(bp->getFloat(0), bp->getFloat(1), bp->getFloat(2), tag->getInt("Variant"), byaw);
					if (const ListTag* bm = tag->getList("Motion"); bm && bm->size() >= 3) {
						b.motionX = bm->getFloat(0); b.motionY = bm->getFloat(1); b.motionZ = bm->getFloat(2);
					}
				}
				continue;
			}
			if (eid == 71) {
				if (const ListTag* cp2 = tag->getList("Pos"); cp2 && cp2->size() >= 3) {
					ProjectileTntSystem::spawnEndCrystal(cp2->getFloat(0), cp2->getFloat(1), cp2->getFloat(2));
				}
				continue;
			}
			if (eid == 80) {
				const ListTag* ap = tag->getList("Pos");
				const ListTag* av = tag->getList("Motion");
				if (ap && ap->size() >= 3 && av && av->size() >= 3) {
					ProjectileTntSystem::ArrowEntity a;
					a.x = ap->getFloat(0); a.y = ap->getFloat(1); a.z = ap->getFloat(2);
					a.vx = av->getFloat(0); a.vy = av->getFloat(1); a.vz = av->getFloat(2);
					a.damage = tag->getInt("damage");
					a.fromPlayer = tag->getBoolean("player");
					a.inGround = tag->getBoolean("inGround");
					a.age = tag->getFloat("age");
					a.potionAux = tag->getInt("auxValue");
					a.punchLevel = tag->getInt("Punch");
					a.flaming = tag->getBoolean("Fire");
					a.infinite = tag->getBoolean("Infinite");
					ProjectileTntSystem::updateArrowOrientation(a);
					ProjectileTntSystem::getArrows().push_back(a);
				}
				continue;
			}
		}
		if (tag->getInt("id") == 83) {
			PaintingSystem::loadPaintingTag(*tag);
			continue;
		}
		{
			const int mcId = tag->getInt("id");
			if (mcId == 84 || mcId == 96 || mcId == 97 || mcId == 98) {
				MinecartSystem::loadMinecartTag(*tag);
				continue;
			}
		}
		if (false) {
			MinecartSystem::loadMinecartTag(*tag);
			continue;
		}
		if (tag->getInt("id") != 64) {
			continue;
		}
		const ListTag* posList = tag->getList("Pos");
		const CompoundTag* itemTag = tag->getCompound("Item");
		if (!posList || posList->size() < 3 || !itemTag) {
			continue;
		}
		int itemId = static_cast<int>(itemTag->getShort("id"));
		int count = static_cast<int>(static_cast<uint8_t>(itemTag->getByte("Count")));
		if (itemId <= 0 || count <= 0) {
			continue;
		}
		ItemInstance inst;
		inst.load(*itemTag);
		if (inst.isNull() || !inst.isValid() || inst.getStackSize() <= 0) {
			continue;
		}

		WorldItemEntity ent;
		ent.item = inst;
		ent.pos = Vec3(posList->getFloat(0), posList->getFloat(1), posList->getFloat(2));
		ent.prevPos = ent.pos;
		const ListTag* velList = tag->getList("Motion");
		if (velList && velList->size() >= 3) {
			ent.vel = Vec3(velList->getFloat(0), velList->getFloat(1), velList->getFloat(2));
		}
		ent.age = static_cast<int>(tag->getShort("Age"));
		ent.delayBeforePickup = static_cast<int>(tag->getShort("PickupDelay"));
		if (tag->contains("Health")) {
			ent.health = std::max(1, static_cast<int>(tag->getShort("Health")));
		}
		if (tag->contains("Fire")) {
			ent.onFireTicks = std::max(0, static_cast<int>(tag->getShort("Fire")));
		}
		int lt = tag->getInt("LifeTime");
		if (lt > 0) {
			ent.lifeTime = lt;
		}
		ent.hoverStart = loadItemRng.nextFloat() * 3.14159265f * 2.0f;
		items.push_back(std::move(ent));
	}
}

void spawnWorldItem(std::vector<WorldItemEntity>& items,
                    const ItemInstance& item,
                    const Vec3& pos,
                    const Vec3& vel,
                    float pickupDelay) {
	if (item.isNull() || item.getStackSize() <= 0) return;
	static Random itemRng;
	WorldItemEntity ent;
	ent.item = item;
	ent.pos = pos;
	ent.prevPos = pos;
	ent.vel = vel * 0.05f;
	ent.delayBeforePickup = static_cast<int>(std::round(pickupDelay * 20.0f));
	ent.hoverStart = itemRng.nextFloat() * 3.14159265f * 2.0f;
	items.push_back(std::move(ent));
}

// MCPE 1.0.2.1 Entity::pushOutOfBlocks / ExperienceOrb::_pushOutOfBlocks
static void checkWorldItemInTile(WorldItemEntity& e, BlockSource& region, Random& rng) {
	BlockPos pos(Math::floor(e.pos.x), Math::floor(e.pos.y), Math::floor(e.pos.z));
	BlockID withinId = region.getBlockID(pos);
	if (!Block::mPushesOutItems[withinId]) {
		return;
	}

	float xDiff = e.pos.x - static_cast<float>(pos.x);
	float yDiff = e.pos.y - static_cast<float>(pos.y);
	float zDiff = e.pos.z - static_cast<float>(pos.z);

	bool west  = !Block::mPushesOutItems[region.getBlockID(pos.west())];
	bool east  = !Block::mPushesOutItems[region.getBlockID(pos.east())];
	bool down  = !Block::mPushesOutItems[region.getBlockID(pos.below())];
	bool up    = !Block::mPushesOutItems[region.getBlockID(pos.above())];
	bool north = !Block::mPushesOutItems[region.getBlockID(pos.north())];
	bool south = !Block::mPushesOutItems[region.getBlockID(pos.south())];

	float bestDist = 9999.0f;
	int bestDir = -1;
	if (west  && xDiff < bestDist) {
		bestDist = xDiff;
		bestDir = 0;
	}
	if (east  && (1.0f - xDiff) < bestDist) {
		bestDist = 1.0f - xDiff;
		bestDir = 1;
	}
	if (down  && yDiff < bestDist) {
		bestDist = yDiff;
		bestDir = 2;
	}
	if (up    && (1.0f - yDiff) < bestDist) {
		bestDist = 1.0f - yDiff;
		bestDir = 3;
	}
	if (north && zDiff < bestDist) {
		bestDist = zDiff;
		bestDir = 4;
	}
	if (south && (1.0f - zDiff) < bestDist) {
		bestDir = 5;
	}

	float push = rng.nextFloat() * 0.2f + 0.1f;
	if (bestDir == 3 && Block::mBlocks[withinId] != nullptr) {
		AABB box;
		if (Block::mBlocks[withinId]->getCollisionShape(box, region, pos, nullptr)) {
			Vec3 bounds = box.getBounds();
			float dy = bounds.y - yDiff;
			if (bounds.y > 0.0f) {
				push *= dy;
			}
		}
	}

	if (bestDir == 0) e.vel.x = -push;
	else if (bestDir == 1) e.vel.x = push;
	else if (bestDir == 2) e.vel.y = -push;
	else if (bestDir == 3) e.vel.y = push;
	else if (bestDir == 4) e.vel.z = -push;
	else if (bestDir == 5) e.vel.z = push;
}

void updateWorldItemEntities(std::vector<WorldItemEntity>& items,
                             float& tickAccum,
                             float dt,
                             BlockSource& region,
                             const AABB& playerBB,
                             GuiContext& guiCtx,
                             bool allowPickup) {
	constexpr float TICK_DT = 0.05f;
	constexpr float HALF_W = 0.125f;
	constexpr float HEIGHT = 0.25f;
	constexpr float RIDING_HEIGHT = HEIGHT * 0.5f; // MCPE 1.0.2.1 ItemEntity: 0.125f

	static Random itemTickRng;
	dt = std::min(std::max(dt, 0.0001f), 0.1f);
	tickAccum += dt;
	if (tickAccum > 0.25f) tickAccum = 0.25f;

	while (tickAccum >= TICK_DT) {
		tickAccum -= TICK_DT;

		// Advance active TakeAnimationParticle entries (20 Hz, 3 ticks maxAge)
		for (size_t ai = 0; ai < gTakeItemAnims.size(); ) {
			++gTakeItemAnims[ai].age;
			if (gTakeItemAnims[ai].age >= gTakeItemAnims[ai].maxAge) {
				gTakeItemAnims[ai] = std::move(gTakeItemAnims.back());
				gTakeItemAnims.pop_back();
				continue;
			}
			++ai;
		}

		for (size_t i = 0; i < items.size(); ) {
			WorldItemEntity& e = items[i];
			// 1. Skip items in unloaded chunks
			LevelChunk* itemLc = region.getChunk(ChunkPos(Math::floor(e.pos.x) >> 4, Math::floor(e.pos.z) >> 4));
			if (!itemLc || itemLc->getState() != ChunkState::Loaded) {
				++i;
				continue;
			}

			// 2. prevPos & delayBeforePickup
			e.prevPos = e.pos;
			if (e.delayBeforePickup > 0) {
				--e.delayBeforePickup;
			}

			AABB itemBB(e.pos.x - HALF_W, e.pos.y - RIDING_HEIGHT, e.pos.z - HALF_W,
			            e.pos.x + HALF_W, e.pos.y - RIDING_HEIGHT + HEIGHT, e.pos.z + HALF_W);

			// 3. Water (ItemEntity::getHandleWaterAABB = full itemBB, no buoyancy, 0.014 flow push)
			bool inWater = false;
			Vec3 flowVec = Vec3::ZERO;
			{
				const int wx0 = Math::floor(itemBB.min.x);
				const int wx1 = Math::floor(itemBB.max.x);
				const int wy0 = Math::floor(itemBB.min.y);
				const int wy1 = Math::floor(itemBB.max.y);
				const int wz0 = Math::floor(itemBB.min.z);
				const int wz1 = Math::floor(itemBB.max.z);
				for (int wx = wx0; wx <= wx1; ++wx) {
					for (int wy = wy0; wy <= wy1; ++wy) {
						for (int wz = wz0; wz <= wz1; ++wz) {
							BlockPos bp(wx, wy, wz);
							if (region.getMaterial(bp).isType(MaterialType::Water)) {
								inWater = true;
								if (Block::mFlowingWater) {
									Block::mFlowingWater->handleEntityInside(region, bp, nullptr, flowVec);
								}
							}
						}
					}
				}
			}
			if (inWater) {
				if (!e.wasInWater) {
					for (int sp = 0; sp < 4; ++sp) {
						ParticleSystem::spawnWaterSplash(
							e.pos.x + (itemTickRng.nextFloat() - 0.5f) * 0.25f,
							e.pos.y + 0.05f,
							e.pos.z + (itemTickRng.nextFloat() - 0.5f) * 0.25f,
							(itemTickRng.nextFloat() - 0.5f) * 0.08f,
							0.08f + itemTickRng.nextFloat() * 0.08f,
							(itemTickRng.nextFloat() - 0.5f) * 0.08f,
							&region);
					}
					SoundEngine::playEvent("random.splash", e.pos.x, e.pos.y, e.pos.z, 0.2f,
					                       1.0f + (itemTickRng.nextFloat() - itemTickRng.nextFloat()) * 0.4f);
				}
				e.onFireTicks = 0;
				if (flowVec.length() >= 1e-4f) {
					e.vel += flowVec.normalized() * 0.014f;
				}
			}
			e.wasInWater = inWater;

			// 4. Fire, Lava, Cactus, Cobweb, Soul Sand
			const BlockPos centerPos(Math::floor(e.pos.x), Math::floor(e.pos.y), Math::floor(e.pos.z));
			const bool centerInLava = region.getMaterial(centerPos).isType(MaterialType::Lava);
			if (centerInLava) {
				e.vel.y = 0.2f;
				e.vel.x = (itemTickRng.nextFloat() - itemTickRng.nextFloat()) * 0.2f;
				e.vel.z = (itemTickRng.nextFloat() - itemTickRng.nextFloat()) * 0.2f;
				SoundEngine::playEvent("random.fizz", e.pos.x, e.pos.y, e.pos.z, 0.4f,
				                       2.0f + itemTickRng.nextFloat() * 0.4f);
			}
			if (centerInLava || region.containsMaterial(itemBB.shrink(Vec3(0.05f, 0.05f, 0.05f)), MaterialType::Lava)) {
				e.health -= 4;
				e.onFireTicks = std::max(e.onFireTicks, 300);
				ParticleSystem::spawnSmoke(
					e.pos.x + (itemTickRng.nextFloat() - 0.5f) * 0.2f,
					e.pos.y + 0.1f,
					e.pos.z + (itemTickRng.nextFloat() - 0.5f) * 0.2f,
					0.0f, 0.04f, 0.0f, 100, &region);
				if (itemTickRng.nextInt(2) == 0) {
					ParticleSystem::spawnFlame(
						e.pos.x + (itemTickRng.nextFloat() - 0.5f) * 0.2f,
						e.pos.y + 0.1f,
						e.pos.z + (itemTickRng.nextFloat() - 0.5f) * 0.2f,
						0.0f, 0.02f, 0.0f);
				}
			}

			if (region.containsFireBlock(itemBB)) {
				e.health -= 1;
				e.onFireTicks = std::max(e.onFireTicks, 160);
			}

			if (e.onFireTicks > 0) {
				--e.onFireTicks;
				if ((e.onFireTicks % 20) == 0) {
					e.health -= 1;
				}
				if ((e.onFireTicks % 4) == 0) {
					ParticleSystem::spawnSmoke(
						e.pos.x + (itemTickRng.nextFloat() - 0.5f) * 0.15f,
						e.pos.y + 0.15f,
						e.pos.z + (itemTickRng.nextFloat() - 0.5f) * 0.15f,
						0.0f, 0.03f, 0.0f, 80, &region);
					ParticleSystem::spawnFlame(
						e.pos.x + (itemTickRng.nextFloat() - 0.5f) * 0.15f,
						e.pos.y + 0.12f,
						e.pos.z + (itemTickRng.nextFloat() - 0.5f) * 0.15f,
						0.0f, 0.02f, 0.0f);
				}
			}

			if (Block::mCactus) {
				const AABB cactusBox = itemBB.grow(Vec3(0.02f, 0.02f, 0.02f));
				const int cx0 = Math::floor(cactusBox.min.x);
				const int cx1 = Math::floor(cactusBox.max.x);
				const int cy0 = Math::floor(cactusBox.min.y);
				const int cy1 = Math::floor(cactusBox.max.y);
				const int cz0 = Math::floor(cactusBox.min.z);
				const int cz1 = Math::floor(cactusBox.max.z);
				bool touchedCactus = false;
				for (int cx = cx0; cx <= cx1 && !touchedCactus; ++cx) {
					for (int cy = cy0; cy <= cy1 && !touchedCactus; ++cy) {
						for (int cz = cz0; cz <= cz1 && !touchedCactus; ++cz) {
							if (region.getBlockID(BlockPos(cx, cy, cz)) == Block::mCactus->mID) {
								touchedCactus = true;
							}
						}
					}
				}
				if (touchedCactus) {
					e.health -= 1;
				}
			}

			if (Block::mWeb && region.getBlockID(centerPos) == Block::mWeb->mID) {
				e.vel.x *= 0.25f;
				e.vel.y *= 0.05f;
				e.vel.z *= 0.25f;
			}

			if (Block::mSoulSand) {
				const BlockPos footPos(Math::floor(e.pos.x), Math::floor(itemBB.min.y), Math::floor(e.pos.z));
				const BlockPos belowFootPos(Math::floor(e.pos.x), Math::floor(itemBB.min.y - 0.15f), Math::floor(e.pos.z));
				if (region.getBlockID(footPos) == Block::mSoulSand->mID ||
				    region.getBlockID(belowFootPos) == Block::mSoulSand->mID) {
					e.vel.x *= 0.4f;
					e.vel.z *= 0.4f;
				}
			}

			if (e.health <= 0) {
				for (int sp = 0; sp < 4; ++sp) {
					ParticleSystem::spawnSmoke(
						e.pos.x + (itemTickRng.nextFloat() - 0.5f) * 0.2f,
						e.pos.y + 0.1f,
						e.pos.z + (itemTickRng.nextFloat() - 0.5f) * 0.2f,
						(itemTickRng.nextFloat() - 0.5f) * 0.05f,
						0.05f,
						(itemTickRng.nextFloat() - 0.5f) * 0.05f,
						100, &region);
				}
				items[i] = std::move(items.back());
				items.pop_back();
				continue;
			}

			// 5. Gravity
			e.vel.y -= 0.04f;

			// 6. Push out of blocks
			checkWorldItemInTile(e, region, itemTickRng);

			// 7. Movement and AABB collision (Y -> X -> Z)
			const float oldVy = e.vel.y;
			std::vector<AABB>& aABBs = region.fetchCollisionShapes(region, itemBB.expanded(e.vel), nullptr, false, nullptr);

			const float xaOrg = e.vel.x;
			const float yaOrg = e.vel.y;
			const float zaOrg = e.vel.z;

			Vec3 steps[3] = { Vec3(0.0f, e.vel.y, 0.0f), Vec3(e.vel.x, 0.0f, 0.0f), Vec3(0.0f, 0.0f, e.vel.z) };
			for (int axis = 0; axis < 3; ++axis) {
				for (const auto& bb : aABBs) {
					steps[axis] = bb.clipCollide(itemBB, steps[axis], false);
				}
				itemBB.move(steps[axis]);
			}

			e.pos.x = (itemBB.min.x + itemBB.max.x) * 0.5f;
			e.pos.y = itemBB.min.y + RIDING_HEIGHT;
			e.pos.z = (itemBB.min.z + itemBB.max.z) * 0.5f;

			if (steps[1].x != xaOrg) e.vel.x = 0.0f;
			if (steps[2].z != zaOrg) e.vel.z = 0.0f;
			const bool vertCol = (steps[0].y != yaOrg);
			e.onGround = (vertCol && yaOrg < 0.0f);

			// SlimeBlock bounce & step slowdown (MCPE 1.0.2.1 SlimeBlock::updateEntityAfterFallOn & onStepOn)
			BlockID belowId = region.getBlockID(BlockPos(Math::floor(e.pos.x), Math::floor(itemBB.min.y - 0.01f), Math::floor(e.pos.z)));
			if (belowId == 0) {
				belowId = region.getBlockID(BlockPos(Math::floor(e.pos.x), Math::floor(itemBB.min.y - 0.2f), Math::floor(e.pos.z)));
			}
			const Block* belowBlock = (belowId != 0) ? Block::mBlocks[belowId] : nullptr;
			if (e.onGround && belowBlock && belowBlock->hasProperty(BlockProperty::Slime)) {
				if (oldVy < -0.05f) {
					e.vel.y = -oldVy;
					e.onGround = false;
					if (oldVy < -0.12f) {
						SoundEngine::playEvent("step.slime", e.pos.x, e.pos.y, e.pos.z, 0.35f, 1.0f);
					}
				} else {
					e.vel.y = 0.0f;
				}
				if (std::abs(e.vel.y) < 0.1f) {
					const float s = 0.4f + std::abs(e.vel.y) * 0.2f;
					e.vel.x *= s;
					e.vel.z *= s;
				}
			} else if (vertCol) {
				e.vel.y = 0.0f;
			}

			// 8. Air drag and ground friction (exact MCPE 1.0.2.1)
			float xzFriction = 0.98f;
			if ((vertCol && e.vel.y <= 0.0f) || e.onGround) {
				BlockID fBelowId = region.getBlockID(BlockPos(Math::floor(e.pos.x), Math::floor(itemBB.min.y - 0.01f), Math::floor(e.pos.z)));
				if (fBelowId == 0) {
					fBelowId = region.getBlockID(BlockPos(Math::floor(e.pos.x), Math::floor(itemBB.min.y) - 1, Math::floor(e.pos.z)));
				}
				xzFriction = (fBelowId != 0 && Block::mBlocks[fBelowId]) ? (Block::mBlocks[fBelowId]->getFriction() * 0.98f) : 0.588f;
			}
			e.vel.x *= xzFriction;
			e.vel.y *= 0.98f;
			e.vel.z *= xzFriction;

			// 9. Despawn & void (no stack merging in 1.0.2.1)
			++e.age;
			if (e.age >= e.lifeTime || e.pos.y < -64.0f || e.item.isNull() || e.item.getStackSize() <= 0) {
				items[i] = std::move(items.back());
				items.pop_back();
				continue;
			}
			++i;
		}

		// 11. Player pickup (Player::aiStep + ItemEntity::playerTouch + TakeAnimationParticle)
		if (allowPickup && guiCtx.health > 0) {
			const AABB pickupBox = playerBB.grow(Vec3(1.0f, 0.5f, 1.0f));
			for (size_t i = 0; i < items.size(); ) {
				WorldItemEntity& e = items[i];
				if (e.delayBeforePickup <= 0) {
					AABB itemBB(e.pos.x - HALF_W, e.pos.y - RIDING_HEIGHT, e.pos.z - HALF_W,
					            e.pos.x + HALF_W, e.pos.y - RIDING_HEIGHT + HEIGHT, e.pos.z + HALF_W);
					if (itemBB.intersects(pickupBox)) {
						const int beforeCount = static_cast<int>(e.item.getStackSize());
						ItemInstance rem = guiCtx.addItemToInventoryRemainder(e.item);
						const int afterCount = rem.isNull() ? 0 : static_cast<int>(rem.getStackSize());
						if (afterCount < beforeCount) {
							const float popPitch = ((itemTickRng.nextFloat() - itemTickRng.nextFloat()) * 0.7f + 1.0f) * 2.0f;
							SoundEngine::playEvent("random.pop", e.pos.x, e.pos.y, e.pos.z, 0.2f, popPitch);
							TakeItemAnim anim;
							anim.item = e.item;
							anim.item.set(beforeCount - afterCount);
							anim.startPos = e.pos;
							anim.age = 0;
							anim.maxAge = 3;
							anim.hoverStart = e.hoverStart;
							anim.itemAgeAtPickup = e.age;
							gTakeItemAnims.push_back(std::move(anim));
						}
						if (rem.isNull() || rem.getStackSize() <= 0) {
							items[i] = std::move(items.back());
							items.pop_back();
							continue;
						}
						e.item = rem;
					}
				}
				++i;
			}
		}
	}
}

static void sampleDroppedItemLightRGB(BlockSource& region,
                                      float px,
                                      float py,
                                      float pz,
                                      float sunFactor,
                                      float& outR,
                                      float& outG,
                                      float& outB) {
	const DimensionId dimId = region.getDimension().getId();
	const int dimH = static_cast<int>(region.getDimension().getHeight());
	const float amb = (dimId == DimensionId::Nether) ? 0.10f : 0.08f;

	const BlockPos bp(Math::floor(px), Math::floor((py - 0.125f) + 0.25f * 0.66f), Math::floor(pz));
	int sky = 15;
	int blk = 0;
	if (bp.y < 0) {
		sky = 0;
		blk = 0;
	} else if (bp.y < dimH) {
		BrightnessPair l = region.getLightColor(bp);
		if (l.sky == 0 && l.block == 0 && bp.y + 1 < dimH && region.isSolidBlockingBlock(bp)) {
			l = region.getLightColor(bp.above());
		}
		sky = static_cast<int>(l.sky);
		blk = static_cast<int>(l.block);
	}

	const float clampedSun = std::max(0.0f, std::min(1.0f, sunFactor));
	const float skyEff = (dimId == DimensionId::Nether || dimId == DimensionId::TheEnd)
		? 0.0f
		: ((sky == 0 ? 0.0f : std::pow(0.82f, static_cast<float>(15 - sky))) * clampedSun);
	const float skyR = skyEff * (0.72f + 0.28f * clampedSun);
	const float skyG = skyEff * (0.78f + 0.22f * clampedSun);
	const float skyB = skyEff;

	const float blkEff = (blk == 0 ? 0.0f : std::pow(0.80f, static_cast<float>(15 - blk)));
	const float blkR = blkEff * 1.00f;
	const float blkG = blkEff * 0.88f;
	const float blkB = blkEff * 0.70f;

	outR = std::min(1.0f, std::max({ amb, skyR, blkR }) + std::min(skyR, blkR) * 0.15f);
	outG = std::min(1.0f, std::max({ amb, skyG, blkG }) + std::min(skyG, blkG) * 0.12f);
	outB = std::min(1.0f, std::max({ amb, skyB, blkB }) + std::min(skyB, blkB) * 0.10f);
}

void renderWorldItemEntities(const std::vector<WorldItemEntity>& items,
                             BlockSource& region,
                             float sunFactor,
                             const Vec3& renderCamPos,
                             const Vec3& playerPos,
                             float partialTicks,
                             float currentTime,
                             const glm::mat4& projection,
                             const glm::mat4& view) {
	if (items.empty() && gTakeItemAnims.empty()) return;

	// MCPE 1.0.2.1 ItemEntityRenderer::rndFloats[16]
	static float sRndFloats[16];
	static bool sRndInited = false;
	if (!sRndInited) {
		Random rnd;
		for (int i = 0; i < 16; ++i) {
			float ff = rnd.nextFloat();
			sRndFloats[i] = (ff + ff) - 1.0f;
		}
		sRndInited = true;
	}

	// Soft circular shadow texture (16x16 radial falloff)
	static GLuint sItemShadowTex = 0;
	if (sItemShadowTex == 0) {
		unsigned char pixels[16 * 16 * 4];
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				float u = (static_cast<float>(x) + 0.5f) / 16.0f - 0.5f;
				float v = (static_cast<float>(y) + 0.5f) / 16.0f - 0.5f;
				float r = std::sqrt(u * u + v * v) * 2.0f;
				float a = (r < 1.0f) ? (1.0f - r * r) : 0.0f;
				a = a * a;
				size_t idx = static_cast<size_t>(y * 16 + x) * 4;
				pixels[idx + 0] = 0;
				pixels[idx + 1] = 0;
				pixels[idx + 2] = 0;
				pixels[idx + 3] = static_cast<unsigned char>(std::clamp(static_cast<int>(a * 255.0f), 0, 255));
			}
		}
		glGenTextures(1, &sItemShadowTex);
		glBindTexture(GL_TEXTURE_2D, sItemShadowTex);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	}

	auto canRenderBlockShape = [](BlockShape shape) -> bool {
		switch (shape) {
		case BlockShape::BLOCK:
		case BlockShape::STAIRS:
		case BlockShape::FENCE:
		case BlockShape::CACTUS:
		case BlockShape::FENCE_GATE:
		case BlockShape::CHEST:
		case BlockShape::PORTAL_FRAME:
		case BlockShape::TREE:
		case BlockShape::WALL:
		case BlockShape::ANVIL:
		case BlockShape::DRAGON_EGG:
		case BlockShape::STRUCTURE_VOID:
		case BlockShape::BLOCK_HALF:
		case BlockShape::TOP_SNOW:
		case BlockShape::SLIME_BLOCK:
		case BlockShape::PISTON:
		case BlockShape::BEACON:
		case BlockShape::CHORUS_PLANT:
		case BlockShape::CHORUS_FLOWER:
		case BlockShape::END_ROD:
		case BlockShape::SKULL:
			return true;
		default:
			return false;
		}
	};

	glUseProgram(0);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(projection));
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(view));

	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glDepthFunc(GL_LEQUAL);
	glEnable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.1f);

	// Extract frustum planes from projection * view for world-space item culling
	const glm::mat4 vp = projection * view;
	glm::vec4 fPlanes[6];
	for (int i = 0; i < 4; ++i) {
		fPlanes[0][i] = vp[i][3] + vp[i][0];
		fPlanes[1][i] = vp[i][3] - vp[i][0];
		fPlanes[2][i] = vp[i][3] + vp[i][1];
		fPlanes[3][i] = vp[i][3] - vp[i][1];
		fPlanes[4][i] = vp[i][3] + vp[i][2];
		fPlanes[5][i] = vp[i][3] - vp[i][2];
	}

	auto drawGlintBox = [&](float x0, float y0, float z0, float x1, float y1, float z1) {
		glBegin(GL_QUADS);
		// UP
		glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y1, z1);
		glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y1, z1);
		glTexCoord2f(1.0f, 0.0f); glVertex3f(x1, y1, z0);
		glTexCoord2f(0.0f, 0.0f); glVertex3f(x0, y1, z0);
		// DOWN
		glTexCoord2f(0.0f, 0.0f); glVertex3f(x0, y0, z0);
		glTexCoord2f(1.0f, 0.0f); glVertex3f(x1, y0, z0);
		glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y0, z1);
		glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y0, z1);
		// NORTH
		glTexCoord2f(0.0f, 1.0f); glVertex3f(x1, y0, z0);
		glTexCoord2f(1.0f, 1.0f); glVertex3f(x0, y0, z0);
		glTexCoord2f(1.0f, 0.0f); glVertex3f(x0, y1, z0);
		glTexCoord2f(0.0f, 0.0f); glVertex3f(x1, y1, z0);
		// SOUTH
		glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y0, z1);
		glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y0, z1);
		glTexCoord2f(1.0f, 0.0f); glVertex3f(x1, y1, z1);
		glTexCoord2f(0.0f, 0.0f); glVertex3f(x0, y1, z1);
		// WEST
		glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y0, z0);
		glTexCoord2f(1.0f, 1.0f); glVertex3f(x0, y0, z1);
		glTexCoord2f(1.0f, 0.0f); glVertex3f(x0, y1, z1);
		glTexCoord2f(0.0f, 0.0f); glVertex3f(x0, y1, z0);
		// EAST
		glTexCoord2f(0.0f, 1.0f); glVertex3f(x1, y0, z1);
		glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y0, z0);
		glTexCoord2f(1.0f, 0.0f); glVertex3f(x1, y1, z0);
		glTexCoord2f(0.0f, 0.0f); glVertex3f(x1, y1, z1);
		glEnd();
	};

	auto drawDroppedItem = [&](const ItemInstance& item,
	                           float rx,
	                           float ry,
	                           float rz,
	                           float bobAge,
	                           float hoverStart,
	                           float entityScale,
	                           bool drawShadow) {
		if (item.isNull() || entityScale <= 0.001f) return;

		// Soft circular ground shadow (shadowRadius = 0.15f)
		if (drawShadow && sItemShadowTex != 0) {
			const int gx = Math::floor(rx);
			const int gz = Math::floor(rz);
			const float feetY = ry - 0.125f;
			const int startY = Math::floor(feetY);
			for (int gy = startY; gy >= startY - 2; --gy) {
				BlockPos gbp(gx, gy, gz);
				const Block& blk = region.getBlock(gbp);
				if (blk.getId() == 0 || blk.getMaterial().isLiquid() || !blk.getMaterial().isSolid()) {
					continue;
				}
				AABB colBox;
				if (!blk.getCollisionShape(colBox, region, gbp, nullptr) || colBox.isEmpty()) {
					continue;
				}
				const float groundY = colBox.max.y;
				const float dist = feetY - groundY;
				if (dist < -0.15f) {
					continue;
				}
				if (dist < 1.5f) {
					const float hFactor = std::max(0.0f, 1.0f - std::max(0.0f, dist) / 1.5f);
					const float shadowAlpha = 0.55f * hFactor * entityScale;
					const float shadowRad = 0.15f * entityScale * (0.75f + 0.25f * hFactor);
					const float sy = groundY + 0.008f;
					glEnable(GL_BLEND);
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					glDisable(GL_ALPHA_TEST);
					glDepthMask(GL_FALSE);
					glEnable(GL_TEXTURE_2D);
					glBindTexture(GL_TEXTURE_2D, sItemShadowTex);
					glColor4f(1.0f, 1.0f, 1.0f, shadowAlpha);
					glBegin(GL_QUADS);
					glTexCoord2f(0.0f, 0.0f); glVertex3f(rx - shadowRad, sy, rz - shadowRad);
					glTexCoord2f(1.0f, 0.0f); glVertex3f(rx + shadowRad, sy, rz - shadowRad);
					glTexCoord2f(1.0f, 1.0f); glVertex3f(rx + shadowRad, sy, rz + shadowRad);
					glTexCoord2f(0.0f, 1.0f); glVertex3f(rx - shadowRad, sy, rz + shadowRad);
					glEnd();
					glDepthMask(GL_TRUE);
					glEnable(GL_ALPHA_TEST);
					glDisable(GL_BLEND);
					glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
				}
				break;
			}
		}

		// Real RGB block+sky lighting
		float lightR = 1.0f, lightG = 1.0f, lightB = 1.0f;
		sampleDroppedItemLightRGB(region, rx, ry, rz, sunFactor, lightR, lightG, lightB);

		// 1. Bobbing & 2. Render count (exact MCPE 1.0.2.1)
		const float bob = std::sin(bobAge * 0.1f + hoverStart) * 0.1f + 0.1f;
		const int count = item.getStackSize();
		int renderCount = 2;
		if (count > 20) renderCount = 4;
		else if (count > 5) renderCount = 3;
		else if (count <= 1) renderCount = 1;

		// 3. 3D vs 2D bifurcation (exact MCPE 1.0.2.1 BlockTessellator::canRender)
		const int bid = item.getId();
		const BlockGraphics* bg = (bid > 0 && bid < 256 && Block::mBlocks[bid]) ? BlockGraphics::mBlocks[bid] : nullptr;
		const BlockShape blockShape = bg ? bg->getBlockShape() : BlockShape::INVISIBLE;
		const bool is3D = (bg != nullptr) && canRenderBlockShape(blockShape);

		glPushMatrix();
		glTranslatef(rx, ry + bob * entityScale, rz);

		if (is3D) {
			glRotatef((bobAge * 0.05f + hoverStart) * 57.2957795f, 0.0f, 1.0f, 0.0f);
			const float baseScale = (blockShape == BlockShape::SKULL) ? 0.5f : 0.25f;
			const float scale = baseScale * entityScale;
			if (blockShape == BlockShape::BEACON || blockShape == BlockShape::SKULL) {
				glTranslatef(-0.125f * entityScale, -0.125f * entityScale, -0.125f * entityScale);
			}
			glScalef(scale, scale, scale);

			const bool semiTrans = (bg->getRenderLayer() == BlockGraphics::RENDERLAYER_BLEND);
			if (semiTrans) {
				glEnable(GL_BLEND);
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				glDepthMask(GL_FALSE);
			} else {
				glDisable(GL_BLEND);
				glDepthMask(GL_TRUE);
			}

			const float offsetScale = 0.2f / baseScale;
			for (int layer = 0; layer < renderCount; ++layer) {
				glPushMatrix();
				if (layer > 0) {
					glTranslatef(offsetScale * sRndFloats[layer * 3 + 0],
					             offsetScale * sRndFloats[layer * 3 + 1],
					             offsetScale * sRndFloats[layer * 3 + 2]);
				}
				GuiComponent::drawBlock3DModelRGB(item, lightR, lightG, lightB, false);

				if (item.isEnchanted()) {
					GuiTextureInfo glintInfo = GuiComponent::loadTexture("textures/misc/enchanted_item_glint.png");
					if (glintInfo.id != 0) {
						glEnable(GL_TEXTURE_2D);
						glBindTexture(GL_TEXTURE_2D, glintInfo.id);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
						glEnable(GL_BLEND);
						glBlendFunc(GL_SRC_COLOR, GL_ONE);
						glDepthFunc(semiTrans ? GL_LEQUAL : GL_EQUAL);
						glDepthMask(GL_FALSE);
						glDisable(GL_ALPHA_TEST);
						glColor4f(0.55f, 0.25f, 0.90f, 1.0f);

						AABB shapeBox(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
						if (Block::mBlocks[bid]) {
							shapeBox = Block::mBlocks[bid]->getVisualShape(static_cast<DataID>(item.getAuxValue()), shapeBox, false);
						}
						const float gx0 = shapeBox.min.x - 0.5f;
						const float gy0 = shapeBox.min.y - 0.5f;
						const float gz0 = shapeBox.min.z - 0.5f;
						const float gx1 = shapeBox.max.x - 0.5f;
						const float gy1 = shapeBox.max.y - 0.5f;
						const float gz1 = shapeBox.max.z - 0.5f;

						for (int pass = 0; pass < 2; ++pass) {
							const float speed = (pass == 0) ? 0.16f : -0.22f;
							const float off = std::fmod(currentTime * speed, 1.0f);
							glMatrixMode(GL_TEXTURE);
							glPushMatrix();
							glLoadIdentity();
							glScalef(0.5f, 0.5f, 0.5f);
							glRotatef(pass == 0 ? 30.0f : -50.0f, 0.0f, 0.0f, 1.0f);
							glTranslatef(0.0f, off, 0.0f);
							glMatrixMode(GL_MODELVIEW);
							drawGlintBox(gx0, gy0, gz0, gx1, gy1, gz1);
							glMatrixMode(GL_TEXTURE);
							glPopMatrix();
							glMatrixMode(GL_MODELVIEW);
						}

						glDepthFunc(GL_LEQUAL);
						glEnable(GL_ALPHA_TEST);
						if (semiTrans) {
							glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
							glDepthMask(GL_FALSE);
						} else {
							glDisable(GL_BLEND);
							glDepthMask(GL_TRUE);
						}
					}
				}
				glPopMatrix();
			}
			if (semiTrans) {
				glDepthMask(GL_TRUE);
				glDisable(GL_BLEND);
			}
		} else {
			std::string tex;
			uint32_t tint = 0xFFFFFFu;
			GuiComponent::getItemSpritePathAndTint(item, tex, tint);
			int srcFrame = 0;
			if (Item::mCompass && bid == Item::mCompass->getId()) {
				tex = "textures/items/compass_atlas.png";
				srcFrame = GuiComponent::getCompassFrame();
			} else if (Item::mClock && bid == Item::mClock->getId()) {
				tex = "textures/items/watch_atlas.png";
				srcFrame = GuiComponent::getClockFrame();
			}
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			glDepthMask(GL_TRUE);
			glEnable(GL_ALPHA_TEST);
			glAlphaFunc(GL_GREATER, 0.1f);

			// Cylindrical Y billboard toward renderCamPos per item
			const float yawRad = std::atan2(renderCamPos.x - rx, renderCamPos.z - rz);
			glRotatef(yawRad * 57.2957795f, 0.0f, 1.0f, 0.0f);
			const float scale2D = 0.5f * entityScale;
			glScalef(scale2D, scale2D, scale2D);

			GuiTextureInfo info = !tex.empty() ? GuiComponent::loadTexture(tex) : GuiTextureInfo{};
			if (info.id != 0) {
				glEnable(GL_TEXTURE_2D);
				glBindTexture(GL_TEXTURE_2D, info.id);
				const float vStep = (info.width > 0 && info.height > info.width)
					? (static_cast<float>(info.width) / static_cast<float>(info.height))
					: 1.0f;
				float v0 = static_cast<float>(srcFrame) * vStep;
				float v1 = v0 + vStep;
				if (v1 > 1.001f) { v0 = 0.0f; v1 = vStep; }
				const float tr = static_cast<float>((tint >> 16) & 0xFF) / 255.0f;
				const float tg = static_cast<float>((tint >> 8) & 0xFF) / 255.0f;
				const float tb = static_cast<float>(tint & 0xFF) / 255.0f;
				glColor4f(lightR * tr, lightG * tg, lightB * tb, 1.0f);
				glBegin(GL_QUADS);
				for (int layer = 0; layer < renderCount; ++layer) {
					const float ox = (layer > 0) ? (sRndFloats[layer * 3 + 0] * 0.3f) : 0.0f;
					const float oy = (layer > 0) ? (sRndFloats[layer * 3 + 1] * 0.3f) : 0.0f;
					const float oz = (layer > 0) ? (sRndFloats[layer * 3 + 2] * 0.3f) : 0.0f;
					glTexCoord2f(0.0f, v1); glVertex3f(-0.5f + ox, -0.25f + oy, oz);
					glTexCoord2f(1.0f, v1); glVertex3f( 0.5f + ox, -0.25f + oy, oz);
					glTexCoord2f(1.0f, v0); glVertex3f( 0.5f + ox,  0.75f + oy, oz);
					glTexCoord2f(0.0f, v0); glVertex3f(-0.5f + ox,  0.75f + oy, oz);
				}
				glEnd();

				// Enchantment glint clipped strictly to sprite silhouette via GL_EQUAL
				if (item.isEnchanted()) {
					GuiTextureInfo glintInfo = GuiComponent::loadTexture("textures/misc/enchanted_item_glint.png");
					if (glintInfo.id != 0) {
						glBindTexture(GL_TEXTURE_2D, glintInfo.id);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
						glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
						glBlendFunc(GL_SRC_COLOR, GL_ONE);
						glDepthFunc(GL_EQUAL);
						glDepthMask(GL_FALSE);
						glDisable(GL_ALPHA_TEST);
						glColor4f(0.55f, 0.25f, 0.90f, 1.0f);

						for (int pass = 0; pass < 2; ++pass) {
							const float speed = (pass == 0) ? 0.16f : -0.22f;
							const float off = std::fmod(currentTime * speed, 1.0f);
							glMatrixMode(GL_TEXTURE);
							glPushMatrix();
							glLoadIdentity();
							glScalef(0.5f, 0.5f, 0.5f);
							glRotatef(pass == 0 ? 30.0f : -50.0f, 0.0f, 0.0f, 1.0f);
							glTranslatef(0.0f, off, 0.0f);
							glMatrixMode(GL_MODELVIEW);
							glBegin(GL_QUADS);
							for (int layer = 0; layer < renderCount; ++layer) {
								const float ox = (layer > 0) ? (sRndFloats[layer * 3 + 0] * 0.3f) : 0.0f;
								const float oy = (layer > 0) ? (sRndFloats[layer * 3 + 1] * 0.3f) : 0.0f;
								const float oz = (layer > 0) ? (sRndFloats[layer * 3 + 2] * 0.3f) : 0.0f;
								glTexCoord2f(0.0f, 1.0f); glVertex3f(-0.5f + ox, -0.25f + oy, oz);
								glTexCoord2f(1.0f, 1.0f); glVertex3f( 0.5f + ox, -0.25f + oy, oz);
								glTexCoord2f(1.0f, 0.0f); glVertex3f( 0.5f + ox,  0.75f + oy, oz);
								glTexCoord2f(0.0f, 0.0f); glVertex3f(-0.5f + ox,  0.75f + oy, oz);
							}
							glEnd();
							glMatrixMode(GL_TEXTURE);
							glPopMatrix();
							glMatrixMode(GL_MODELVIEW);
						}

						glDepthFunc(GL_LEQUAL);
						glDepthMask(GL_TRUE);
						glEnable(GL_ALPHA_TEST);
						glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					}
				}
			}
		}

		glPopMatrix();
	};

	for (const auto& e : items) {
		if (e.item.isNull()) continue;

		const float rx = e.prevPos.x + (e.pos.x - e.prevPos.x) * partialTicks;
		const float ry = e.prevPos.y + (e.pos.y - e.prevPos.y) * partialTicks;
		const float rz = e.prevPos.z + (e.pos.z - e.prevPos.z) * partialTicks;

		bool vis = true;
		for (int p = 0; p < 6; ++p) {
			const float len = std::sqrt(fPlanes[p].x * fPlanes[p].x + fPlanes[p].y * fPlanes[p].y + fPlanes[p].z * fPlanes[p].z);
			if (fPlanes[p].x * rx + fPlanes[p].y * ry + fPlanes[p].z * rz + fPlanes[p].w < -1.0f * len) {
				vis = false;
				break;
			}
		}
		if (!vis) continue;

		const float bobAge = static_cast<float>(e.age) + partialTicks;
		drawDroppedItem(e.item, rx, ry, rz, bobAge, e.hoverStart, 1.0f, true);
	}

	// Render active pickup fly-in animations (TakeAnimationParticle)
	const Vec3 renderTargetPos(playerPos.x, playerPos.y - 0.6f, playerPos.z);
	for (const auto& anim : gTakeItemAnims) {
		if (anim.item.isNull()) continue;
		float rawT = (static_cast<float>(anim.age) + partialTicks) / static_cast<float>(std::max(1, anim.maxAge));
		rawT = std::max(0.0f, std::min(1.0f, rawT));
		const float t = rawT * rawT; // pow((age + partialTicks) / 3.0f, 2.0f)
		const float entityScale = 1.0f - t;
		if (entityScale <= 0.01f) continue;

		const float ax = anim.startPos.x + (renderTargetPos.x - anim.startPos.x) * t;
		const float ay = anim.startPos.y + (renderTargetPos.y - anim.startPos.y) * t;
		const float az = anim.startPos.z + (renderTargetPos.z - anim.startPos.z) * t;
		const float animBobAge = static_cast<float>(anim.itemAgeAtPickup + anim.age) + partialTicks;
		drawDroppedItem(anim.item, ax, ay, az, animBobAge, anim.hoverStart, entityScale, false);
	}

	glDisable(GL_ALPHA_TEST);
	glDisable(GL_BLEND);
	glDepthMask(GL_TRUE);
	glDepthFunc(GL_LEQUAL);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
}

int getItemEnchantLevel(const ItemInstance& item, short enchId) {
	if (!item.isEnchanted() || !item.getUserData()) return 0;
	const ListTag* enchants = item.getUserData()->getList(ItemInstance::TAG_ENCHANTS);
	if (!enchants) return 0;
	for (int i = 0; i < enchants->size(); ++i) {
		const Tag* t = enchants->get(i);
		if (t && t->getId() == Tag::Type::Compound) {
			const CompoundTag* ct = static_cast<const CompoundTag*>(t);
			if (ct->getShort("id") == enchId) {
				return std::max(1, static_cast<int>(ct->getShort("lvl")));
			}
		}
	}
	return 0;
}

bool hasSilkTouchEnchant(const ItemInstance& item) {
	return getItemEnchantLevel(item, 16) > 0;
}

void renderExperienceOrbs(const std::vector<std::unique_ptr<ExperienceOrb>>& orbs,
                          float camRotY,
                          float camRotX,
                          float partialTicks,
                          const glm::mat4& projection,
                          const glm::mat4& view) {
	if (orbs.empty()) return;

	glUseProgram(0);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(projection));
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(view));

	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glEnable(GL_TEXTURE_2D);
	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.05f);

	if (GuiComponent::bindTexture("textures/entity/experience_orb.png")) {
		const glm::mat4 vp = projection * view;
		glm::vec4 fPlanes[6];
		for (int i = 0; i < 4; ++i) {
			fPlanes[0][i] = vp[i][3] + vp[i][0];
			fPlanes[1][i] = vp[i][3] - vp[i][0];
			fPlanes[2][i] = vp[i][3] + vp[i][1];
			fPlanes[3][i] = vp[i][3] - vp[i][1];
			fPlanes[4][i] = vp[i][3] + vp[i][2];
			fPlanes[5][i] = vp[i][3] - vp[i][2];
		}

		for (const auto& orbPtr : orbs) {
			if (!orbPtr || orbPtr->isRemoved()) continue;
			const ExperienceOrb& orb = *orbPtr;
			Vec3 rp = orb.getPosExtrapolated(partialTicks);

			bool vis = true;
			for (int p = 0; p < 6; ++p) {
				const float len = std::sqrt(fPlanes[p].x * fPlanes[p].x + fPlanes[p].y * fPlanes[p].y + fPlanes[p].z * fPlanes[p].z);
				if (fPlanes[p].x * rp.x + fPlanes[p].y * rp.y + fPlanes[p].z * rp.z + fPlanes[p].w < -0.75f * len) {
					vis = false;
					break;
				}
			}
			if (!vis) continue;

			int icon = orb.getIconIndex();
			int col = icon % 4;
			int row = icon / 4;
			float u0 = static_cast<float>(col * 16) * 0.015625f;
			float u1 = static_cast<float>(col * 16 + 16) * 0.015625f;
			float v0 = static_cast<float>(row * 16) * 0.015625f;
			float v1 = static_cast<float>(row * 16 + 16) * 0.015625f;

			float t = (static_cast<float>(orb.mTickCount) + partialTicks) * 0.5f;
			float cr = (Math::sin(t) + 1.0f) * 0.5f;
			float cg = 1.0f;
			float cb = (Math::sin(t + (4.0f / 3.0f) * Math::PI) + 1.0f) * 0.1f;
			float ca = 0.5f;

			glPushMatrix();
			glTranslatef(rp.x, rp.y, rp.z);
			glScalef(0.3f, 0.3f, 0.3f);
			glRotatef(180.0f - camRotY, 0.0f, 1.0f, 0.0f);
			glRotatef(-0.75f * camRotX, 1.0f, 0.0f, 0.0f);

			glColor4f(cr, cg, cb, ca);
			glBegin(GL_QUADS);
			glTexCoord2f(u0, v1); glVertex3f(-0.5f, -0.25f, 0.0f);
			glTexCoord2f(u1, v1); glVertex3f( 0.5f, -0.25f, 0.0f);
			glTexCoord2f(u1, v0); glVertex3f( 0.5f,  0.75f, 0.0f);
			glTexCoord2f(u0, v0); glVertex3f(-0.5f,  0.75f, 0.0f);
			glEnd();

			glPopMatrix();
		}
	}

	glDisable(GL_ALPHA_TEST);
	glDisable(GL_BLEND);
	glEnable(GL_CULL_FACE);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
}

struct CelestialInfo {
	float timeOfDay = 0.0f;   // 0=noon, 0.25=sunset, 0.5=midnight, 0.75=sunrise
	float sunHeight = 1.0f;   // cos(timeOfDay * 2pi)
	float sunFactor = 1.0f;   // 0.16..1.0 used for lightmap & entity shading
	float dayBright = 1.0f;   // 0..1 sky brightness
	float sunriseAlpha = 0.0f;
	glm::vec3 sunriseRgb = glm::vec3(0.95f, 0.42f, 0.15f);
	glm::vec3 skyColor = glm::vec3(0.48f, 0.68f, 1.0f);
	glm::vec3 fogColor = glm::vec3(0.67f, 0.82f, 1.0f);
};

CelestialInfo computeCelestialInfo(int64_t worldTime, float subTick, DimensionId dimId = DimensionId::Overworld) {
	CelestialInfo info;
	if (dimId == DimensionId::Nether) {
		info.sunFactor = 0.25f;
		info.dayBright = 0.25f;
		info.skyColor = glm::vec3(0.20f, 0.03f, 0.03f);
		info.fogColor = glm::vec3(0.20f, 0.03f, 0.03f);
		return info;
	}
	if (dimId == DimensionId::TheEnd) {
		info.sunFactor = 0.25f;
		info.dayBright = 0.25f;
		info.skyColor = glm::vec3(0.0443f, 0.0328f, 0.0487f);
		info.fogColor = glm::vec3(0.0443f, 0.0328f, 0.0487f);
		return info;
	}
	int dayStep = static_cast<int>(worldTime % 24000);
	float td = (static_cast<float>(dayStep) + subTick) / 24000.0f - 0.25f;
	if (td < 0.0f) td += 1.0f;
	if (td > 1.0f) td -= 1.0f;
	float tdo = td;
	td = 1.0f - (std::cos(td * 3.14159265f) + 1.0f) * 0.5f;
	td = tdo + (td - tdo) / 3.0f;

	info.timeOfDay = td;
	info.sunHeight = std::cos(td * 6.2831853f);
	info.dayBright = std::max(0.0f, std::min(1.0f, info.sunHeight * 2.0f + 0.5f));
	float skyScale = std::max(0.0f, std::min(1.0f, info.sunHeight * 2.0f + 0.2f));
	info.sunFactor = 0.16f + 0.84f * skyScale;

	glm::vec3 daySky(0.47f, 0.67f, 1.00f);
	glm::vec3 nightSky(0.015f, 0.020f, 0.055f);
	info.skyColor = glm::mix(nightSky, daySky, info.dayBright);

	glm::vec3 dayFog(0.67f, 0.82f, 1.00f);
	glm::vec3 nightFog(0.025f, 0.032f, 0.080f);
	info.fogColor = glm::mix(nightFog, dayFog, info.dayBright);

	const float span = 0.4f;
	if (info.sunHeight >= -span && info.sunHeight <= span) {
		float aa = (info.sunHeight / span) * 0.5f + 0.5f;
		float mixVal = 1.0f - (1.0f - std::sin(aa * 3.14159265f)) * 0.99f;
		mixVal = mixVal * mixVal;
		info.sunriseAlpha = mixVal;
		info.sunriseRgb = glm::vec3(aa * 0.3f + 0.7f, aa * aa * 0.7f + 0.2f, aa * aa * 0.05f + 0.15f);
		info.fogColor = glm::mix(info.fogColor, info.sunriseRgb, mixVal * 0.55f);
		info.skyColor = glm::mix(info.skyColor, info.sunriseRgb, mixVal * 0.25f);
	}
	return info;
}

void updateLightmapTexture(GLuint tex, float sunFactor, DimensionId dimId = DimensionId::Overworld) {
	const float amb = (dimId == DimensionId::Nether) ? 0.10f : 0.06f;
	unsigned char pixels[16 * 16 * 4];
	for (int sky = 0; sky < 16; ++sky) {
		float skyEff = (dimId == DimensionId::Nether || dimId == DimensionId::TheEnd)
			? 0.0f
			: ((sky == 0 ? 0.0f : std::pow(0.82f, static_cast<float>(15 - sky))) * sunFactor);
		float skyR = skyEff * (0.72f + 0.28f * sunFactor);
		float skyG = skyEff * (0.78f + 0.22f * sunFactor);
		float skyB = skyEff;
		for (int blk = 0; blk < 16; ++blk) {
			float blkEff = (blk == 0 ? 0.0f : std::pow(0.80f, static_cast<float>(15 - blk)));
			float blkR = blkEff * 1.00f;
			float blkG = blkEff * 0.88f;
			float blkB = blkEff * 0.70f;
			float r = std::min(1.0f, std::max({ amb, skyR, blkR }) + std::min(skyR, blkR) * 0.15f);
			float g = std::min(1.0f, std::max({ amb, skyG, blkG }) + std::min(skyG, blkG) * 0.12f);
			float b = std::min(1.0f, std::max({ amb, skyB, blkB }) + std::min(skyB, blkB) * 0.10f);
			int idx = (sky * 16 + blk) * 4;
			pixels[idx + 0] = static_cast<unsigned char>(r * 255.0f);
			pixels[idx + 1] = static_cast<unsigned char>(g * 255.0f);
			pixels[idx + 2] = static_cast<unsigned char>(b * 255.0f);
			pixels[idx + 3] = 255;
		}
	}
	glBindTexture(GL_TEXTURE_2D, tex);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 16, 16, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
	glBindTexture(GL_TEXTURE_2D, 0);
}

GLuint createLightmapTexture() {
	GLuint tex = 0;
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	unsigned char blank[16 * 16 * 4] = {};
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 16, 16, 0, GL_RGBA, GL_UNSIGNED_BYTE, blank);
	glBindTexture(GL_TEXTURE_2D, 0);
	updateLightmapTexture(tex, 1.0f);
	return tex;
}

void renderSkyAndCelestials(const glm::mat4& projection,
                            const glm::mat4& camRelView,
                            const CelestialInfo& sky,
                            int64_t worldTime) {
	glUseProgram(0);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glDisable(GL_CULL_FACE);
	glDisable(GL_ALPHA_TEST);

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(projection));
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(camRelView));

	// Precomputed unit-circle trig tables for sky dome (16) and horizon band (24)
	static float sDomeX[17], sDomeZ[17];
	static float sBandX[25], sBandZ[25];
	static bool sSkyTrigInited = false;
	if (!sSkyTrigInited) {
		for (int i = 0; i <= 16; ++i) {
			float ang = static_cast<float>(i) * (6.2831853f / 16.0f);
			sDomeX[i] = std::cos(ang) * 200.0f;
			sDomeZ[i] = std::sin(ang) * 200.0f;
		}
		for (int i = 0; i <= 24; ++i) {
			float ang = static_cast<float>(i) * (6.2831853f / 24.0f);
			sBandX[i] = std::cos(ang) * 180.0f;
			sBandZ[i] = std::sin(ang) * 180.0f;
		}
		sSkyTrigInited = true;
	}

	// Sky dome disc above horizon
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_BLEND);
	glBegin(GL_TRIANGLE_FAN);
	glColor3f(sky.skyColor.r, sky.skyColor.g, sky.skyColor.b);
	glVertex3f(0.0f, 16.0f, 0.0f);
	for (int i = 0; i <= 16; ++i) {
		glVertex3f(sDomeX[i], 16.0f, sDomeZ[i]);
	}
	glEnd();

	// Horizon mist gradient band (fog color at horizon -> sky color up high)
	glBegin(GL_QUAD_STRIP);
	for (int i = 0; i <= 24; ++i) {
		glColor3f(sky.fogColor.r, sky.fogColor.g, sky.fogColor.b);
		glVertex3f(sBandX[i], -12.0f, sBandZ[i]);
		glColor3f(sky.skyColor.r, sky.skyColor.g, sky.skyColor.b);
		glVertex3f(sBandX[i], 28.0f, sBandZ[i]);
	}
	glEnd();

	// Sunrise / Sunset directional glow
	if (sky.sunriseAlpha > 0.01f) {
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glPushMatrix();
		// Sunset (td ~ 0.25) is -X, Sunrise (td ~ 0.75) is +X
		bool isSunrise = (sky.timeOfDay > 0.5f);
		glRotatef(isSunrise ? -90.0f : 90.0f, 0.0f, 0.0f, 1.0f);
		glBegin(GL_TRIANGLE_FAN);
		glColor4f(sky.sunriseRgb.r, sky.sunriseRgb.g, sky.sunriseRgb.b, sky.sunriseAlpha * 0.85f);
		glVertex3f(0.0f, 100.0f, 0.0f);
		for (int i = 0; i <= 16; ++i) {
			float a = static_cast<float>(i) * (6.2831853f / 16.0f);
			glColor4f(sky.sunriseRgb.r, sky.sunriseRgb.g, sky.sunriseRgb.b, 0.0f);
			glVertex3f(std::sin(a) * 120.0f, std::cos(a) * 120.0f, 0.0f);
		}
		glEnd();
		glPopMatrix();
	}

	// Celestial rotation: rotates +Y (Sun) from Noon -> West (-X) -> Midnight (-Y) -> East (+X)
	glPushMatrix();
	glRotatef(sky.timeOfDay * 360.0f, 0.0f, 0.0f, 1.0f);

	// Twinkling stars at night
	if (sky.dayBright < 0.45f) {
		float starAlpha = std::min(1.0f, (0.45f - sky.dayBright) / 0.40f) * 0.85f;
		glDisable(GL_TEXTURE_2D);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		static std::vector<Vec3> starPts;
		if (starPts.empty()) {
			Random starRng(10842);
			for (int i = 0; i < 320; ++i) {
				float sx = starRng.nextFloat() * 2.0f - 1.0f;
				float sy = starRng.nextFloat() * 2.0f - 1.0f;
				float sz = starRng.nextFloat() * 2.0f - 1.0f;
				float len2 = sx * sx + sy * sy + sz * sz;
				if (len2 > 0.01f && len2 < 1.0f) {
					float inv = 100.0f / std::sqrt(len2);
					starPts.emplace_back(sx * inv, sy * inv, sz * inv);
				}
			}
		}
		glPointSize(2.0f);
		glColor4f(0.95f, 0.97f, 1.0f, starAlpha);
		glBegin(GL_POINTS);
		for (const auto& sp : starPts) {
			glVertex3f(sp.x, sp.y, sp.z);
		}
		glEnd();
	}

	glEnable(GL_TEXTURE_2D);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE);

	// Sun (+Y)
	if (GuiComponent::bindTexture("textures/environment/sun.png")) {
		const float s = 26.0f;
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		glBegin(GL_QUADS);
		glTexCoord2f(0.0f, 0.0f); glVertex3f(-s, 100.0f, -s);
		glTexCoord2f(1.0f, 0.0f); glVertex3f( s, 100.0f, -s);
		glTexCoord2f(1.0f, 1.0f); glVertex3f( s, 100.0f,  s);
		glTexCoord2f(0.0f, 1.0f); glVertex3f(-s, 100.0f,  s);
		glEnd();
	}

	// Moon (-Y) with 8 phases from 4x2 atlas
	if (GuiComponent::bindTexture("textures/environment/moon_phases.png")) {
		int phase = static_cast<int>((worldTime / 24000) % 8);
		int col = phase % 4;
		int row = phase / 4;
		float u0 = col * 0.25f;
		float u1 = (col + 1) * 0.25f;
		float v0 = row * 0.5f;
		float v1 = (row + 1) * 0.5f;
		const float m = 18.0f;
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		glBegin(GL_QUADS);
		glTexCoord2f(u0, v0); glVertex3f(-m, -100.0f,  m);
		glTexCoord2f(u1, v0); glVertex3f( m, -100.0f,  m);
		glTexCoord2f(u1, v1); glVertex3f( m, -100.0f, -m);
		glTexCoord2f(u0, v1); glVertex3f(-m, -100.0f, -m);
		glEnd();
	}

	glPopMatrix(); // end celestial rotation

	glDisable(GL_BLEND);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glDepthMask(GL_TRUE);
	glEnable(GL_DEPTH_TEST);
}

void renderClouds(const glm::mat4& projection,
                  const glm::mat4& camRelView,
                  const glm::vec3& renderCamPos,
                  const CelestialInfo& sky,
                  int64_t worldTime,
                  float fracTick,
                  bool fancy) {
	if (!GuiComponent::bindTexture("textures/environment/clouds.png")) {
		return;
	}

	glUseProgram(0);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDisable(GL_ALPHA_TEST);
	glEnable(GL_DEPTH_TEST);

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(projection));
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(camRelView));

	const float cloudHeight = 128.0f;
	const float v7 = (cloudHeight - renderCamPos.y) + 0.33f;
	const float cellSize = 16.0f;
	const float invCellSize = 0.0625f;
	const float cloudThick = 7.0f;

	static bool sCloudMaskLoaded = false;
	static int sCloudW = 0;
	static int sCloudH = 0;
	static std::vector<uint8_t> sCloudRGBA;
	static std::vector<uint8_t> sCloudMask;
	if (!sCloudMaskLoaded) {
		GLint tw = 0, th = 0;
		glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &tw);
		glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &th);
		if (tw > 0 && th > 0) {
			sCloudW = tw;
			sCloudH = th;
			sCloudRGBA.resize(static_cast<size_t>(tw) * th * 4);
			glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, sCloudRGBA.data());
			sCloudMask.resize(static_cast<size_t>(tw) * th);
			for (size_t i = 0; i < sCloudMask.size(); ++i) {
				sCloudMask[i] = (sCloudRGBA[i * 4 + 3] > 9) ? 1 : 0;
			}
			sCloudMaskLoaded = true;
		}
	}

	const float scaleW = (sCloudW > 0 ? static_cast<float>(sCloudW) : 256.0f) * cellSize;
	const float scaleH = (sCloudH > 0 ? static_cast<float>(sCloudH) : 256.0f) * cellSize;

	// Level::getCloudColor (MCPE 0.8.1 Level.cpp:793-809)
	const float v6 = std::max(0.0f, std::min(1.0f, 2.0f * std::cos(sky.timeOfDay * 6.2831853f) + 0.5f));
	const float v7c = v6 * 0.9f + 0.1f;
	const float cloudR = v7c;
	const float cloudG = v7c;
	const float cloudB = v6 * 0.85f + 0.15f;
	const float cloudA = 0.7f;

	const double scrollX = static_cast<double>(renderCamPos.x) + (static_cast<double>(worldTime) + static_cast<double>(fracTick)) * 0.03;
	const double scrollZ = static_cast<double>(renderCamPos.z);

	const float v17 = std::sqrt(v7 * v7 + 262140.0f);
	const GLfloat fogColor[4] = { sky.fogColor.r, sky.fogColor.g, sky.fogColor.b, 1.0f };
	glEnable(GL_FOG);
	glFogi(GL_FOG_MODE, GL_LINEAR);
	glFogfv(GL_FOG_COLOR, fogColor);
	glFogf(GL_FOG_START, 0.0f);
	glFogf(GL_FOG_END, v17);

	if (!fancy || !sCloudMaskLoaded) {
		glEnable(GL_TEXTURE_2D);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		glDisable(GL_CULL_FACE);
		glDepthMask(GL_FALSE);

		const float extent = 512.0f;
		const int gridN = 8;
		const float step = (extent * 2.0f) / static_cast<float>(gridN);
		glBegin(GL_QUADS);
		for (int ix = 0; ix < gridN; ++ix) {
			for (int iz = 0; iz < gridN; ++iz) {
				float x0 = -extent + static_cast<float>(ix) * step;
				float x1 = x0 + step;
				float z0 = -extent + static_cast<float>(iz) * step;
				float z1 = z0 + step;
				float u0 = static_cast<float>((scrollX + x0) / scaleW);
				float u1 = static_cast<float>((scrollX + x1) / scaleW);
				float v0 = static_cast<float>((scrollZ + z0) / scaleH);
				float v1 = static_cast<float>((scrollZ + z1) / scaleH);
				auto edgeAlpha = [&](float px, float pz) -> float {
					float d = std::sqrt(px * px + pz * pz);
					float f = std::max(0.0f, std::min(1.0f, (extent - d) / (extent * 0.5f)));
					return cloudA * f;
				};
				glColor4f(cloudR, cloudG, cloudB, edgeAlpha(x0, z0)); glTexCoord2f(u0, v0); glVertex3f(x0, v7, z0);
				glColor4f(cloudR, cloudG, cloudB, edgeAlpha(x1, z0)); glTexCoord2f(u1, v0); glVertex3f(x1, v7, z0);
				glColor4f(cloudR, cloudG, cloudB, edgeAlpha(x1, z1)); glTexCoord2f(u1, v1); glVertex3f(x1, v7, z1);
				glColor4f(cloudR, cloudG, cloudB, edgeAlpha(x0, z1)); glTexCoord2f(u0, v1); glVertex3f(x0, v7, z1);
			}
		}
		glEnd();
	} else {
		glDisable(GL_TEXTURE_2D);
		glEnable(GL_CULL_FACE);
		glCullFace(GL_BACK);
		glDepthMask(GL_TRUE);

		const double scaledX = scrollX * static_cast<double>(invCellSize);
		const double scaledZ = scrollZ * static_cast<double>(invCellSize);
		const int baseCellX = static_cast<int>(std::floor(scaledX));
		const int baseCellZ = static_cast<int>(std::floor(scaledZ));
		const float fracX = static_cast<float>((scaledX - static_cast<double>(baseCellX)) * static_cast<double>(cellSize));
		const float fracZ = static_cast<float>((scaledZ - static_cast<double>(baseCellZ)) * static_cast<double>(cellSize));

		struct CloudVertex {
			float x, y, z;
			float r, g, b, a;
		};
		static bool sCloudMeshValid = false;
		static int sCachedBaseCellX = 0;
		static int sCachedBaseCellZ = 0;
		static float sCachedCloudR = 0.0f;
		static float sCachedCloudG = 0.0f;
		static float sCachedCloudB = 0.0f;
		static std::vector<CloudVertex> sCloudMesh;
		static GLuint sCloudVbo = 0;
		static GLsizei sCloudVboVertexCount = 0;

		const float colorDiff = std::fabs(cloudR - sCachedCloudR) + std::fabs(cloudG - sCachedCloudG) + std::fabs(cloudB - sCachedCloudB);
		if (!sCloudMeshValid || baseCellX != sCachedBaseCellX || baseCellZ != sCachedBaseCellZ || colorDiff > 0.06f) {
			sCloudMesh.clear();
			auto wrapX = [&](int cx) -> int { return ((cx % sCloudW) + sCloudW) % sCloudW; };
			auto wrapZ = [&](int cz) -> int { return ((cz % sCloudH) + sCloudH) % sCloudH; };
			auto isCloud = [&](int cx, int cz) -> bool {
				return sCloudMask[static_cast<size_t>(wrapZ(cz)) * sCloudW + wrapX(cx)] != 0;
			};

			auto pushQuad = [&](float x0, float y0, float z0,
			                    float x1, float y1, float z1,
			                    float x2, float y2, float z2,
			                    float x3, float y3, float z3,
			                    float r, float g, float b, float a) {
				auto fadeA = [&](float px, float pz) -> float {
					float d = std::sqrt(px * px + pz * pz);
					float f = std::max(0.0f, std::min(1.0f, (512.0f - d) / 256.0f));
					return a * f;
				};
				sCloudMesh.push_back({x0, y0, z0, r, g, b, fadeA(x0, z0)});
				sCloudMesh.push_back({x1, y1, z1, r, g, b, fadeA(x1, z1)});
				sCloudMesh.push_back({x2, y2, z2, r, g, b, fadeA(x2, z2)});
				sCloudMesh.push_back({x3, y3, z3, r, g, b, fadeA(x3, z3)});
			};

			const float y0 = 0.0f;
			const float y1 = cloudThick;

			for (int gx = -32; gx < 32; ++gx) {
				for (int gz = -32; gz < 32; ++gz) {
					const int cx = baseCellX + gx;
					const int cz = baseCellZ + gz;
					if (!isCloud(cx, cz)) {
						continue;
					}

					const size_t tidx = (static_cast<size_t>(wrapZ(cz)) * sCloudW + wrapX(cx)) * 4;
					const float tr = static_cast<float>(sCloudRGBA[tidx + 0]) / 255.0f * cloudR;
					const float tg = static_cast<float>(sCloudRGBA[tidx + 1]) / 255.0f * cloudG;
					const float tb = static_cast<float>(sCloudRGBA[tidx + 2]) / 255.0f * cloudB;
					const float ta = static_cast<float>(sCloudRGBA[tidx + 3]) / 255.0f * cloudA;

					const float x0 = static_cast<float>(gx) * cellSize;
					const float x1 = x0 + cellSize;
					const float z0 = static_cast<float>(gz) * cellSize;
					const float z1 = z0 + cellSize;

					// TextureTesselator::_addLighting (f10 = (0, 0.70711, 0.70711), ambient = 0.6):
					// +Y: 1.0f, -Y: 0.746445f, +/-X: 1.0f, +Z: 1.0f, -Z: 0.746445f
					// Top face (+Y)
					pushQuad(x0, y1, z0, x0, y1, z1, x1, y1, z1, x1, y1, z0,
					         tr * 1.0f, tg * 1.0f, tb * 1.0f, ta);

					// Bottom face (-Y)
					pushQuad(x0, y0, z0, x1, y0, z0, x1, y0, z1, x0, y0, z1,
					         tr * 0.746445f, tg * 0.746445f, tb * 0.746445f, ta);

					// West face (-X)
					if (!isCloud(cx - 1, cz)) {
						pushQuad(x0, y0, z0, x0, y0, z1, x0, y1, z1, x0, y1, z0,
						         tr * 1.0f, tg * 1.0f, tb * 1.0f, ta);
					}
					// East face (+X)
					if (!isCloud(cx + 1, cz)) {
						pushQuad(x1, y0, z0, x1, y1, z0, x1, y1, z1, x1, y0, z1,
						         tr * 1.0f, tg * 1.0f, tb * 1.0f, ta);
					}
					// North face (-Z)
					if (!isCloud(cx, cz - 1)) {
						pushQuad(x0, y0, z0, x0, y1, z0, x1, y1, z0, x1, y0, z0,
						         tr * 0.746445f, tg * 0.746445f, tb * 0.746445f, ta);
					}
					// South face (+Z)
					if (!isCloud(cx, cz + 1)) {
						pushQuad(x0, y0, z1, x1, y0, z1, x1, y1, z1, x0, y1, z1,
						         tr * 1.0f, tg * 1.0f, tb * 1.0f, ta);
					}
				}
			}

			sCachedBaseCellX = baseCellX;
			sCachedBaseCellZ = baseCellZ;
			sCachedCloudR = cloudR;
			sCachedCloudG = cloudG;
			sCachedCloudB = cloudB;
			sCloudMeshValid = true;
			if (sCloudVbo == 0) {
				glGenBuffers(1, &sCloudVbo);
			}
			sCloudVboVertexCount = static_cast<GLsizei>(sCloudMesh.size());
			glBindBuffer(GL_ARRAY_BUFFER, sCloudVbo);
			glBufferData(GL_ARRAY_BUFFER,
			             static_cast<GLsizeiptr>(sCloudMesh.size() * sizeof(CloudVertex)),
			             sCloudMesh.empty() ? nullptr : sCloudMesh.data(),
			             GL_STATIC_DRAW);
			glBindBuffer(GL_ARRAY_BUFFER, 0);
		}

		glPushMatrix();
		glTranslatef(-fracX, v7, -fracZ);
		if (sCloudVbo != 0 && sCloudVboVertexCount > 0) {
			glBindBuffer(GL_ARRAY_BUFFER, sCloudVbo);
			glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
			glEnableClientState(GL_VERTEX_ARRAY);
			glEnableClientState(GL_COLOR_ARRAY);
			glVertexPointer(3, GL_FLOAT, sizeof(CloudVertex), reinterpret_cast<const void*>(0));
			glColorPointer(4, GL_FLOAT, sizeof(CloudVertex), reinterpret_cast<const void*>(offsetof(CloudVertex, r)));
			glDrawArrays(GL_QUADS, 0, sCloudVboVertexCount);
			glDisableClientState(GL_COLOR_ARRAY);
			glDisableClientState(GL_VERTEX_ARRAY);
			glBindBuffer(GL_ARRAY_BUFFER, 0);
		}
		glPopMatrix();
	}

	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);

	glDisable(GL_FOG);
	glDisable(GL_BLEND);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_CULL_FACE);
	glEnable(GL_TEXTURE_2D);
	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
}

GLuint createWhiteTexture() {
	unsigned char px[4] = { 255, 255, 255, 255 };
	GLuint tex = 0;
	glGenTextures(1, &tex);
	glBindTexture(GL_TEXTURE_2D, tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
	glBindTexture(GL_TEXTURE_2D, 0);
	return tex;
}

void drawPlayerBox3D(float x0, float y0, float z0,
                     float w, float h, float d,
                     int u, int v, int iw, int ih, int id,
                     float texW, float texH, float shade = 1.0f) {
	float x1 = x0 + w;
	float y1 = y0 + h;
	float z1 = z0 + d;

	auto quad = [&](float ax, float ay, float az,
	                float bx, float by, float bz,
	                float cx, float cy, float cz,
	                float dx, float dy, float dz,
	                int su, int sv, int sw, int sh, float faceShade) {
		float u0 = static_cast<float>(su) / texW;
		float v0 = static_cast<float>(sv) / texH;
		float u1 = static_cast<float>(su + sw) / texW;
		float v1 = static_cast<float>(sv + sh) / texH;
		float c = shade * faceShade;
		glColor4f(c, c, c, 1.0f);
		glTexCoord2f(u0, v1); glVertex3f(ax, ay, az);
		glTexCoord2f(u1, v1); glVertex3f(bx, by, bz);
		glTexCoord2f(u1, v0); glVertex3f(cx, cy, cz);
		glTexCoord2f(u0, v0); glVertex3f(dx, dy, dz);
	};

	glBegin(GL_QUADS);
	// Front (+Z)
	quad(x0, y0, z1, x1, y0, z1, x1, y1, z1, x0, y1, z1, u + id, v + id, iw, ih, 0.95f);
	// Back (-Z)
	quad(x1, y0, z0, x0, y0, z0, x0, y1, z0, x1, y1, z0, u + id + iw + id, v + id, iw, ih, 0.85f);
	// Right (-X)
	quad(x0, y0, z0, x0, y0, z1, x0, y1, z1, x0, y1, z0, u, v + id, id, ih, 0.80f);
	// Left (+X)
	quad(x1, y0, z1, x1, y0, z0, x1, y1, z0, x1, y1, z1, u + id + iw, v + id, id, ih, 0.80f);
	// Top (+Y)
	quad(x0, y1, z1, x1, y1, z1, x1, y1, z0, x0, y1, z0, u + id, v, iw, id, 1.0f);
	// Bottom (-Y)
	quad(x0, y0, z0, x1, y0, z0, x1, y0, z1, x0, y0, z1, u + id + iw, v, iw, id, 0.65f);
	glEnd();
}

void drawTexturedCube3D(const BlockRenderInfo& blockInfo, float shade = 1.0f) {
	float y0 = -0.5f;
	float y1 = blockInfo.isSlab ? 0.0f : 0.5f;
	float vTop = blockInfo.isSlab ? 0.5f : 0.0f;

	auto drawQuad = [&](const std::string& tex, float faceShade,
	                    float ax, float ay, float az,
	                    float bx, float by, float bz,
	                    float cx, float cy, float cz,
	                    float dx, float dy, float dz,
	                    float v0, float v1) {
		if (tex.empty() || !GuiComponent::bindTexture(tex)) return;
		float c = shade * faceShade;
		glColor4f(c, c, c, 1.0f);
		glBegin(GL_QUADS);
		glTexCoord2f(0.0f, v1); glVertex3f(ax, ay, az);
		glTexCoord2f(1.0f, v1); glVertex3f(bx, by, bz);
		glTexCoord2f(1.0f, v0); glVertex3f(cx, cy, cz);
		glTexCoord2f(0.0f, v0); glVertex3f(dx, dy, dz);
		glEnd();
	};

	if (blockInfo.isTransparent) {
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	}
	drawQuad(blockInfo.topTex, 1.0f, -0.5f, y1, 0.5f, 0.5f, y1, 0.5f, 0.5f, y1, -0.5f, -0.5f, y1, -0.5f, 0.0f, 1.0f);
	drawQuad(blockInfo.topTex, 0.55f, -0.5f, y0, -0.5f, 0.5f, y0, -0.5f, 0.5f, y0, 0.5f, -0.5f, y0, 0.5f, 0.0f, 1.0f);
	drawQuad(blockInfo.frontTex, 0.85f, -0.5f, y0, 0.5f, 0.5f, y0, 0.5f, 0.5f, y1, 0.5f, -0.5f, y1, 0.5f, vTop, 1.0f);
	drawQuad(blockInfo.frontTex, 0.85f, 0.5f, y0, -0.5f, -0.5f, y0, -0.5f, -0.5f, y1, -0.5f, 0.5f, y1, -0.5f, vTop, 1.0f);
	drawQuad(blockInfo.sideTex, 0.70f, 0.5f, y0, 0.5f, 0.5f, y0, -0.5f, 0.5f, y1, -0.5f, 0.5f, y1, 0.5f, vTop, 1.0f);
	drawQuad(blockInfo.sideTex, 0.70f, -0.5f, y0, -0.5f, -0.5f, y0, 0.5f, -0.5f, y1, 0.5f, -0.5f, y1, -0.5f, vTop, 1.0f);
	if (blockInfo.isTransparent) {
		glDisable(GL_BLEND);
	}
}

struct ExtrudedEdgeQuad {
	float x0, y0, x1, y1, z0, z1;
	float u, v, shade;
	int axis; // 0 = X-facing (left/right), 1 = Y-facing (top/bottom)
};

const std::vector<ExtrudedEdgeQuad>& getExtrudedEdges(const std::string& texPath) {
	static std::unordered_map<std::string, std::vector<ExtrudedEdgeQuad>> cache;
	auto it = cache.find(texPath);
	if (it != cache.end()) return it->second;

	std::vector<ExtrudedEdgeQuad> edges;
	std::string fullPath = GuiComponent::resolveAssetPath(texPath);
	int w = 0, fullH = 0, ch = 0;
	stbi_set_flip_vertically_on_load(0);
	unsigned char* data = stbi_load(fullPath.c_str(), &w, &fullH, &ch, 4);
	int h = (w > 0 && fullH > w) ? w : fullH;
	if (data && w > 0 && h > 0 && w <= 64 && h <= 64) {
		auto isOpaque = [&](int px, int py) -> bool {
			if (px < 0 || py < 0 || px >= w || py >= h) return false;
			return data[(py * w + px) * 4 + 3] >= 128;
		};
		const float halfZ = 0.03125f;
		const float fw = static_cast<float>(w);
		const float fh = static_cast<float>(h);
		const float fFullH = static_cast<float>(fullH);
		for (int py = 0; py < h; ++py) {
			float y1 = 0.5f - static_cast<float>(py) / fh;
			float y0 = 0.5f - static_cast<float>(py + 1) / fh;
			float v = (static_cast<float>(py) + 0.5f) / fFullH;
			for (int px = 0; px < w; ++px) {
				if (!isOpaque(px, py)) continue;
				float x0 = -0.5f + static_cast<float>(px) / fw;
				float x1 = -0.5f + static_cast<float>(px + 1) / fw;
				float u = (static_cast<float>(px) + 0.5f) / fw;

				if (!isOpaque(px - 1, py)) {
					edges.push_back({ x0, y0, x0, y1, -halfZ, halfZ, u, v, 0.72f, 0 });
				}
				if (!isOpaque(px + 1, py)) {
					edges.push_back({ x1, y0, x1, y1, -halfZ, halfZ, u, v, 0.72f, 0 });
				}
				if (!isOpaque(px, py - 1)) {
					edges.push_back({ x0, y1, x1, y1, -halfZ, halfZ, u, v, 0.92f, 1 });
				}
				if (!isOpaque(px, py + 1)) {
					edges.push_back({ x0, y0, x1, y0, -halfZ, halfZ, u, v, 0.62f, 1 });
				}
			}
		}
	}
	if (data) stbi_image_free(data);
	auto res = cache.emplace(texPath, std::move(edges));
	return res.first->second;
}

void drawTexturedSprite3D(const std::string& tex, float shade = 1.0f, uint32_t rgbColor = 0xFFFFFFu, bool bindTex = true) {
	if (tex.empty()) return;
	float frameFrac = 1.0f;
	int frameIdx = 0;
	int frameCount = 1;
	if (bindTex) {
		std::string useTex = tex;
		if (tex == "textures/items/compass_item.png" || tex == "textures/items/compass_atlas.png") {
			useTex = "textures/items/compass_atlas.png";
			frameIdx = GuiComponent::getCompassFrame();
			frameCount = 32;
		} else if (tex == "textures/items/clock_item.png" || tex == "textures/items/watch_atlas.png") {
			useTex = "textures/items/watch_atlas.png";
			frameIdx = GuiComponent::getClockFrame();
			frameCount = 64;
		}
		GuiTextureInfo info = GuiComponent::loadTexture(useTex);
		if (info.id == 0) return;
		glEnable(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, info.id);
		frameFrac = (info.width > 0 && info.height > info.width)
			? (static_cast<float>(info.width) / static_cast<float>(info.height))
			: 1.0f;
	}
	float vMin = (frameCount > 1) ? (static_cast<float>(frameIdx) * frameFrac) : 0.0f;
	float vMax = (frameCount > 1) ? (static_cast<float>(frameIdx + 1) * frameFrac) : frameFrac;
	float tr = static_cast<float>((rgbColor >> 16) & 0xFF) / 255.0f;
	float tg = static_cast<float>((rgbColor >> 8) & 0xFF) / 255.0f;
	float tb = static_cast<float>(rgbColor & 0xFF) / 255.0f;
	const float halfZ = 0.03125f;

	glBegin(GL_QUADS);
	// Front face (+Z)
	glColor4f(shade * tr, shade * tg, shade * tb, 1.0f);
	glTexCoord2f(0.0f, vMax); glVertex3f(-0.5f, -0.5f, halfZ);
	glTexCoord2f(1.0f, vMax); glVertex3f(0.5f, -0.5f, halfZ);
	glTexCoord2f(1.0f, vMin); glVertex3f(0.5f, 0.5f, halfZ);
	glTexCoord2f(0.0f, vMin); glVertex3f(-0.5f, 0.5f, halfZ);

	// Back face (-Z)
	glColor4f(shade * 0.85f * tr, shade * 0.85f * tg, shade * 0.85f * tb, 1.0f);
	glTexCoord2f(0.0f, vMax); glVertex3f(-0.5f, -0.5f, -halfZ);
	glTexCoord2f(0.0f, vMin); glVertex3f(-0.5f, 0.5f, -halfZ);
	glTexCoord2f(1.0f, vMin); glVertex3f(0.5f, 0.5f, -halfZ);
	glTexCoord2f(1.0f, vMax); glVertex3f(0.5f, -0.5f, -halfZ);

	// Extruded pixel edges
	const auto& edges = getExtrudedEdges(tex);
	for (const auto& q : edges) {
		float c = shade * q.shade;
		glColor4f(c * tr, c * tg, c * tb, 1.0f);
		glTexCoord2f(q.u, q.v);
		if (q.axis == 0) {
			glVertex3f(q.x0, q.y0, q.z0);
			glVertex3f(q.x0, q.y0, q.z1);
			glVertex3f(q.x0, q.y1, q.z1);
			glVertex3f(q.x0, q.y1, q.z0);
		} else {
			glVertex3f(q.x0, q.y0, q.z0);
			glVertex3f(q.x1, q.y0, q.z0);
			glVertex3f(q.x1, q.y0, q.z1);
			glVertex3f(q.x0, q.y0, q.z1);
		}
	}
	glEnd();
}

std::string getArmorTexturePath(const ItemInstance& item, bool layer2) {
	if (item.isNull()) return "";
	int id = item.getId();
	auto eq = [&](const Item* it) { return it && id == it->getId(); };
	if (eq(Item::mHelmet_cloth) || eq(Item::mChestplate_cloth) || eq(Item::mLeggings_cloth) || eq(Item::mBoots_cloth)) {
		return layer2 ? "textures/models/armor/cloth_2.png" : "textures/models/armor/cloth_1.png";
	}
	if (eq(Item::mHelmet_chain) || eq(Item::mChestplate_chain) || eq(Item::mLeggings_chain) || eq(Item::mBoots_chain)) {
		return layer2 ? "textures/models/armor/chain_2.png" : "textures/models/armor/chain_1.png";
	}
	if (eq(Item::mHelmet_iron) || eq(Item::mChestplate_iron) || eq(Item::mLeggings_iron) || eq(Item::mBoots_iron)) {
		return layer2 ? "textures/models/armor/iron_2.png" : "textures/models/armor/iron_1.png";
	}
	if (eq(Item::mHelmet_gold) || eq(Item::mChestplate_gold) || eq(Item::mLeggings_gold) || eq(Item::mBoots_gold)) {
		return layer2 ? "textures/models/armor/gold_2.png" : "textures/models/armor/gold_1.png";
	}
	if (eq(Item::mHelmet_diamond) || eq(Item::mChestplate_diamond) || eq(Item::mLeggings_diamond) || eq(Item::mBoots_diamond)) {
		return layer2 ? "textures/models/armor/diamond_2.png" : "textures/models/armor/diamond_1.png";
	}
	return "";
}

static void bobHurt(glm::mat4& mat, const Camera& c) {
	if (gGuiContext.health <= 0) {
		float f = 40.0f - (8000.0f / (static_cast<float>(c.mDeathTime) + c.mAlpha + 200.0f));
		mat = glm::rotate(mat, glm::radians(f), glm::vec3(0.0f, 0.0f, 1.0f));
	}
	if (c.mHurtTime > 0) {
		float p = (static_cast<float>(c.mHurtTime) - c.mAlpha) / static_cast<float>(c.mHurtDuration);
		float v5 = std::sin((p * p * p * p) * 3.14159265f);
		mat = glm::rotate(mat, glm::radians(-c.mHurtDir), glm::vec3(0.0f, 1.0f, 0.0f));
		mat = glm::rotate(mat, glm::radians(-(v5 * 14.0f)), glm::vec3(0.0f, 0.0f, 1.0f));
		mat = glm::rotate(mat, glm::radians(c.mHurtDir), glm::vec3(0.0f, 1.0f, 0.0f));
	}
}

static void bobView(glm::mat4& mat, const Camera& c) {
	float v5 = c.mSmoothBob;
	float v6 = -((c.mCurrWalkDist + (c.mCurrWalkDist - c.mPrevWalkDist) * c.mAlpha) * 3.14159265f);
	float v7 = c.mTilt;
	float v8 = std::sin(v6);
	float v9 = std::cos(v6);
	mat = glm::translate(mat, glm::vec3((v8 * v5) * 0.5f, -std::fabs(v9 * v5), 0.0f));
	mat = glm::rotate(mat, glm::radians((std::sin(v6) * v5) * 3.0f), glm::vec3(0.0f, 0.0f, 1.0f));
	mat = glm::rotate(mat, glm::radians(std::fabs(std::cos(v6 - 0.2f) * v5) * 5.0f), glm::vec3(1.0f, 0.0f, 0.0f));
	mat = glm::rotate(mat, glm::radians(v7), glm::vec3(1.0f, 0.0f, 0.0f));
}

static void drawHeldBlockGlintBox(const ItemInstance& item) {
	AABB shapeBox(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
	const int bid = item.getId();
	if (bid > 0 && bid < 256 && Block::mBlocks[bid]) {
		shapeBox = Block::mBlocks[bid]->getVisualShape(static_cast<DataID>(item.getAuxValue()), shapeBox, false);
	}
	const float x0 = shapeBox.min.x - 0.5f;
	const float y0 = shapeBox.min.y - 0.5f;
	const float z0 = shapeBox.min.z - 0.5f;
	const float x1 = shapeBox.max.x - 0.5f;
	const float y1 = shapeBox.max.y - 0.5f;
	const float z1 = shapeBox.max.z - 0.5f;

	glColor4f(0.55f, 0.25f, 0.90f, 1.0f);
	glBegin(GL_QUADS);
	// UP
	glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y1, z1);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y1, z1);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(x1, y1, z0);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(x0, y1, z0);
	// DOWN
	glTexCoord2f(0.0f, 0.0f); glVertex3f(x0, y0, z0);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(x1, y0, z0);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y0, z1);
	glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y0, z1);
	// NORTH
	glTexCoord2f(0.0f, 1.0f); glVertex3f(x1, y0, z0);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(x0, y0, z0);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(x0, y1, z0);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(x1, y1, z0);
	// SOUTH
	glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y0, z1);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y0, z1);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(x1, y1, z1);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(x0, y1, z1);
	// WEST
	glTexCoord2f(0.0f, 1.0f); glVertex3f(x0, y0, z0);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(x0, y0, z1);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(x0, y1, z1);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(x0, y1, z0);
	// EAST
	glTexCoord2f(0.0f, 1.0f); glVertex3f(x1, y0, z1);
	glTexCoord2f(1.0f, 1.0f); glVertex3f(x1, y0, z0);
	glTexCoord2f(1.0f, 0.0f); glVertex3f(x1, y1, z0);
	glTexCoord2f(0.0f, 0.0f); glVertex3f(x1, y1, z1);
	glEnd();
}

static void drawHeldSpriteWithGlint(const ItemInstance& item, const std::string& tex, float lightShade, uint32_t tint, float ageTicks) {
	drawTexturedSprite3D(tex, lightShade, tint, true);
	if (item.isEnchanted() || item.isGlint()) {
		MobManager::renderEnchantGlintOverlay([&]() {
			drawTexturedSprite3D(tex, 1.0f, 0x8C40E6u, false);
		}, ageTicks);
	}
}

static void drawHeldBlockWithGlint(const ItemInstance& item, float lightShade, float ageTicks) {
	GuiComponent::drawBlock3DModel(item, lightShade, false);
	if (item.isEnchanted() || item.isGlint()) {
		MobManager::renderEnchantGlintOverlay([&]() {
			drawHeldBlockGlintBox(item);
		}, ageTicks);
	}
}

void renderFirstPersonHand(const Camera& c, const ItemInstance& held, float aspect, bool viewBobbing, float lightShade) {
	glUseProgram(0);
	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glClear(GL_DEPTH_BUFFER_BIT);
	glDisable(GL_CULL_FACE);
	glEnable(GL_TEXTURE_2D);
	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.1f);

	glm::mat4 handProj = glm::perspective(glm::radians(70.0f), aspect, 0.05f, 20.0f);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(handProj));
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glm::mat4 handBob(1.0f);
	bobHurt(handBob, c);
	if (viewBobbing) {
		bobView(handBob, c);
	}
	glLoadMatrixf(glm::value_ptr(handBob));

	float sw = c.mSwingProgress;
	float swSqSin = std::sin(sw * sw * 3.14159265f);
	float swSin = std::sin(sw * 3.14159265f);
	float swSqrtSin = std::sin(std::sqrt(sw) * 3.14159265f);
	float swDoubleSin = std::sin(std::sqrt(sw) * 2.0f * 3.14159265f);

	if (held.isNull() || held.getStackSize() <= 0) {
		GuiTextureInfo skinTex{};
		if (!gGuiOptions.selectedSkinTexture.empty()) {
			skinTex = GuiComponent::loadTexture(gGuiOptions.selectedSkinTexture);
		}
		if (skinTex.id == 0) {
			skinTex = GuiComponent::loadTexture("textures/entity/steve.png");
		}
		if (skinTex.id != 0) {
			glBindTexture(GL_TEXTURE_2D, skinTex.id);
			const bool modern64 = (skinTex.height >= 64);
			const bool useSlim = modern64 && gGuiOptions.selectedSkinSlim;
			const int armIW = useSlim ? 3 : 4;
			const float armW = static_cast<float>(armIW);
			const float armHalf = armW * 0.5f;
			const float texH = modern64 ? 64.0f : 32.0f;

			glTranslatef(-swSqrtSin * 0.30f, swDoubleSin * 0.40f, -swSin * 0.40f);
			glTranslatef(0.64f, -0.60f, -0.72f);
			glRotatef(45.0f + swSqrtSin * 70.0f, 0.0f, 1.0f, 0.0f);
			glRotatef(-swSqSin * 20.0f, 0.0f, 0.0f, 1.0f);
			// Match MCPE 1.0.2.1 PlayerRenderer::renderRightHand (0x0123609c) + slim/classic arm & right sleeve
			glTranslatef(-1.0f, 3.6f, 3.5f);
			glRotatef(120.0f, 0.0f, 0.0f, 1.0f);
			glRotatef(200.0f, 1.0f, 0.0f, 0.0f);
			glRotatef(-135.0f, 0.0f, 1.0f, 0.0f);
			glTranslatef(5.6f, 0.0f, 0.0f);
			glTranslatef(-5.0f * 0.0625f, 2.0f * 0.0625f, 0.0f);
			glScalef(0.0625f, 0.0625f, 0.0625f);
			glTranslatef(-1.0f, 4.0f, 0.0f);
			glRotatef(180.0f, 1.0f, 0.0f, 0.0f);
			drawPlayerBox3D(-armHalf, -6.0f, -2.0f, armW, 12.0f, 4.0f, 40, 16, armIW, 12, 4, 64.0f, texH, lightShade);
			if (modern64) {
				drawPlayerBox3D(-armHalf - 0.25f, -6.25f, -2.25f, armW + 0.5f, 12.5f, 4.5f, 40, 32, armIW, 12, 4, 64.0f, 64.0f, lightShade);
			}
		}
	} else {
		bool isPullingBow = (Item::mBow && held.getItem() == Item::mBow && gBowPulling && gBowPullTime > 0.0f);
		bool isEatingOrDrinking = (c.mPlayer && c.mPlayer->isUsingItem() &&
		                           (held.getUseAnimation() == UseAnimation::Eat || held.getUseAnimation() == UseAnimation::Drink));
		if (isEatingOrDrinking) {
			// Exact 1:1 MCPE 1.0.2.1 ItemInHandRenderer::render() (0x01255d78..0x01255f94)
			float f = static_cast<float>(c.mPlayer->getItemUseDuration()) - c.mAlpha + 1.0f;
			int maxDur = std::max(1, held.getMaxUseDuration());
			float ratio = std::max(0.0f, std::min(1.0f, f / static_cast<float>(maxDur)));
			float r3 = ratio * ratio * ratio;
			float r9 = r3 * r3 * r3;
			float r27 = r9 * r9 * r9;
			float t = 1.0f - r27;
			float bob = 0.0f;
			if (1.0f - ratio > 0.2f) {
				bob = std::abs(std::cos(f * 0.25f * 3.14159265f) * 0.1f);
			}
			glTranslatef(t * 0.6f, bob - t * 0.5f, 0.0f);
			glRotatef(t * 90.0f, 0.0f, 1.0f, 0.0f);
			glRotatef(t * 10.0f, 1.0f, 0.0f, 0.0f);
			glRotatef(t * 30.0f, 0.0f, 0.0f, 1.0f);
		} else if (!isPullingBow) {
			glTranslatef(-swSqrtSin * 0.40f, swDoubleSin * 0.20f, -swSin * 0.20f);
		}
		glTranslatef(0.56f, -0.52f, -0.72f);
		glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
		if (!isPullingBow && !isEatingOrDrinking) {
			glRotatef(-swSqSin * 20.0f, 0.0f, 1.0f, 0.0f);
			glRotatef(-swSqrtSin * 20.0f, 0.0f, 0.0f, 1.0f);
			glRotatef(-swSqrtSin * 80.0f, 1.0f, 0.0f, 0.0f);
		}
		glScalef(0.40f, 0.40f, 0.40f);

		if (isPullingBow) {
			// Exact MCPE 0.8.1 ItemInHandRenderer::render() bow pulling transform (L226-251)
			glRotatef(-18.0f, 0.0f, 0.0f, 1.0f);
			glRotatef(-12.0f, 0.0f, 1.0f, 0.0f);
			glRotatef(-8.0f, 1.0f, 0.0f, 0.0f);
			glTranslatef(-0.9f, 0.2f, 0.0f);

			float pullTicks = gBowPullTime * 20.0f;
			float v24 = ((pullTicks / 20.0f) * 2.0f + (pullTicks / 20.0f) * (pullTicks / 20.0f)) / 3.0f;
			if (v24 > 1.0f) v24 = 1.0f;
			if (v24 > 0.1f) {
				glTranslatef(0.0f, std::sin((pullTicks - 0.1f) * 1.3f) * 0.01f * (v24 - 0.1f), 0.0f);
			}
			glTranslatef(0.0f, 0.0f, v24 * 0.1f);
			glRotatef(-335.0f, 0.0f, 0.0f, 1.0f);
			glRotatef(-50.0f, 0.0f, 1.0f, 0.0f);
			glTranslatef(0.0f, 0.5f, 0.0f);
			glScalef(1.0f, 1.0f, (v24 * 0.2f) + 1.0f);
			glTranslatef(0.0f, -0.5f, 0.0f);
			glRotatef(50.0f, 0.0f, 1.0f, 0.0f);
			glRotatef(335.0f, 0.0f, 0.0f, 1.0f);
		}

		const float ageTicks = static_cast<float>(glfwGetTime()) * 20.0f;
		if (GuiComponent::isBlock3D(held)) {
			drawHeldBlockWithGlint(held, lightShade, ageTicks);
		} else {
			std::string tex;
			uint32_t tint = 0xFFFFFFu;
			GuiComponent::getItemSpritePathAndTint(held, tex, tint);
			if (isPullingBow) {
				if (gBowPullTime >= 0.85f) tex = "textures/items/bow_pulling_2.png";
				else if (gBowPullTime >= 0.45f) tex = "textures/items/bow_pulling_1.png";
				else tex = "textures/items/bow_pulling_0.png";
			}
			if (held.getItem() && held.getItem()->isMirroredArt()) {
				glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
			}
			// Exact MCPE 0.8.1 ItemInHandRenderer::renderItem() 2D sprite chain
			glScalef(1.5f, 1.5f, 1.5f);
			glRotatef(50.0f, 0.0f, 1.0f, 0.0f);
			glRotatef(335.0f, 0.0f, 0.0f, 1.0f);
			glTranslatef(0.075f, -0.245f, -0.1f);
			glScalef(0.0625f, 0.0625f, 0.0625f);
			glRotatef(90.0f, 0.0f, 0.0f, 1.0f);
			glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
			glRotatef(-180.0f, 1.0f, 0.0f, 0.0f);
			glRotatef(-90.0f, 0.0f, 1.0f, 0.0f);
			glTranslatef(0.0f, 0.0f, -16.0f);
			// Map drawTexturedSprite3D [-0.5..0.5, -0.5..0.5, -0.03125..0.03125] -> TextureTesselator [0..16, 0..1, 0..16]
			glTranslatef(8.0f, 0.5f, 8.0f);
			glScalef(16.0f, 16.0f, -16.0f);
			glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
			drawHeldSpriteWithGlint(held, tex, lightShade, tint, ageTicks);
		}
	}

	glDisable(GL_ALPHA_TEST);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
}

struct SteveModelQuad3D {
	Vec3 v[4];
	float u[4];
	float tv[4];
	Vec3 normal;

	void init(const Vec3& v0, const Vec3& v1, const Vec3& v2, const Vec3& v3,
	          int a, int b, int c, int d, float texW, float texH, bool mirror) {
		v[0] = v0; v[1] = v1; v[2] = v2; v[3] = v3;
		float u0 = static_cast<float>(a) / texW;
		float vTop = static_cast<float>(b) / texH;
		float u1 = static_cast<float>(c) / texW;
		float vBot = static_cast<float>(d) / texH;
		u[0] = u1; tv[0] = vTop;
		u[1] = u0; tv[1] = vTop;
		u[2] = u0; tv[2] = vBot;
		u[3] = u1; tv[3] = vBot;

		if (mirror) {
			std::swap(v[0], v[3]);
			std::swap(v[1], v[2]);
			std::swap(u[0], u[3]);
			std::swap(u[1], u[2]);
			std::swap(tv[0], tv[3]);
			std::swap(tv[1], tv[2]);
		}

		Vec3 e1 = v[0] - v[1];
		Vec3 e2 = v[0] - v[3];
		Vec3 n(e1.y * e2.z - e1.z * e2.y,
		       e1.z * e2.x - e1.x * e2.z,
		       e1.x * e2.y - e1.y * e2.x);
		float len = n.length();
		normal = (len > 1e-5f) ? (n / len) : Vec3(0.0f, -1.0f, 0.0f);
	}
};

struct SteveModelCube3D {
	SteveModelQuad3D quads[6];

	SteveModelCube3D(int u, int v, float x, float y, float z, int w, int h, int d,
	                 float inflate, float texW, float texH, bool mirror) {
		float x1 = x + static_cast<float>(w);
		float y1 = y + static_cast<float>(h);
		float z1 = z + static_cast<float>(d);

		float v20 = x - inflate;
		float v21 = y - inflate;
		float v22 = z - inflate;
		float v23 = x1 + inflate;
		float v24 = y1 + inflate;
		float v25 = z1 + inflate;
		if (!mirror) {
			std::swap(v20, v23);
		}

		Vec3 p[8] = {
			Vec3(v23, v21, v22),
			Vec3(v20, v21, v22),
			Vec3(v20, v24, v22),
			Vec3(v23, v24, v22),
			Vec3(v23, v21, v25),
			Vec3(v20, v21, v25),
			Vec3(v20, v24, v25),
			Vec3(v23, v24, v25),
		};

		int uMid = u + d + w;
		int vMid = v + d;
		quads[0].init(p[5], p[1], p[2], p[6], uMid, vMid, uMid + d, vMid + h, texW, texH, mirror);
		quads[1].init(p[0], p[4], p[7], p[3], u, vMid, u + d, vMid + h, texW, texH, mirror);
		quads[2].init(p[5], p[4], p[0], p[1], u + d, v, uMid, v + d, texW, texH, mirror);
		quads[3].init(p[2], p[3], p[7], p[6], uMid, v + d, uMid + w, v, texW, texH, mirror);
		quads[4].init(p[1], p[0], p[3], p[2], u + d, vMid, uMid, vMid + h, texW, texH, mirror);
		quads[5].init(p[4], p[5], p[6], p[7], uMid + d, vMid, uMid + d + w, vMid + h, texW, texH, mirror);
	}
};

struct SteveModelPart3D {
	float xOffset = 0.0f;
	float yOffset = 0.0f;
	float zOffset = 0.0f;
	float xRotAngle = 0.0f;
	float yRotAngle = 0.0f;
	float zRotAngle = 0.0f;
	bool visible = true;
	bool mirror = false;
	float texW = 64.0f;
	float texH = 32.0f;
	int texOffsetX = 0;
	int texOffsetY = 0;
	std::vector<SteveModelCube3D> cubes;

	SteveModelPart3D() = default;
	SteveModelPart3D(int u, int v, int tw, int th, bool mir = false)
		: visible(true), mirror(mir), texW(static_cast<float>(tw)), texH(static_cast<float>(th)),
		  texOffsetX(u), texOffsetY(v) {}

	void setPos(float x, float y, float z) {
		xOffset = x;
		yOffset = y;
		zOffset = z;
	}

	void addBox(float x, float y, float z, int w, int h, int d, float inflate = 0.0f) {
		cubes.emplace_back(texOffsetX, texOffsetY, x, y, z, w, h, d, inflate, texW, texH, mirror);
	}

	void translateTo(float scale) const {
		if (xOffset != 0.0f || yOffset != 0.0f || zOffset != 0.0f) {
			glTranslatef(scale * xOffset, scale * yOffset, scale * zOffset);
		}
		constexpr float kRadToDeg = 180.0f / 3.14159265f;
		if (zRotAngle != 0.0f) glRotatef(zRotAngle * kRadToDeg, 0.0f, 0.0f, 1.0f);
		if (yRotAngle != 0.0f) glRotatef(yRotAngle * kRadToDeg, 0.0f, 1.0f, 0.0f);
		if (xRotAngle != 0.0f) glRotatef(xRotAngle * kRadToDeg, 1.0f, 0.0f, 0.0f);
	}

	void render(float scale, float r, float g, float b) const {
		if (!visible) return;
		glPushMatrix();
		translateTo(scale);

		glm::mat3 rot(1.0f);
		if (zRotAngle != 0.0f) {
			float c = std::cos(zRotAngle), s = std::sin(zRotAngle);
			rot = rot * glm::mat3(c, s, 0.0f, -s, c, 0.0f, 0.0f, 0.0f, 1.0f);
		}
		if (yRotAngle != 0.0f) {
			float c = std::cos(yRotAngle), s = std::sin(yRotAngle);
			rot = rot * glm::mat3(c, 0.0f, -s, 0.0f, 1.0f, 0.0f, s, 0.0f, c);
		}
		if (xRotAngle != 0.0f) {
			float c = std::cos(xRotAngle), s = std::sin(xRotAngle);
			rot = rot * glm::mat3(1.0f, 0.0f, 0.0f, 0.0f, c, s, 0.0f, -s, c);
		}

		glBegin(GL_QUADS);
		for (const auto& cube : cubes) {
			for (int qi = 0; qi < 6; ++qi) {
				const SteveModelQuad3D& q = cube.quads[qi];
				glm::vec3 wn = rot * glm::vec3(q.normal.x, q.normal.y, q.normal.z);
				float up = -wn.y;
				float faceShade = 0.88f;
				if (up > 0.55f) faceShade = 1.0f;
				else if (up < -0.55f) faceShade = 0.68f;
				else if (std::abs(wn.z) > 0.55f) faceShade = 0.94f;
				else faceShade = 0.82f;

				glColor4f(std::min(1.0f, r * faceShade),
				          std::min(1.0f, g * faceShade),
				          std::min(1.0f, b * faceShade), 1.0f);
				for (int vi = 0; vi < 4; ++vi) {
					glTexCoord2f(q.u[vi], q.tv[vi]);
					glVertex3f(q.v[vi].x * scale, q.v[vi].y * scale, q.v[vi].z * scale);
				}
			}
		}
		glEnd();
		glPopMatrix();
	}

	void render(float scale, float shade = 1.0f) const {
		render(scale, shade, shade, shade);
	}
};

struct SteveHumanoidModel3D {
	SteveModelPart3D headModel;
	SteveModelPart3D bodyModel;
	SteveModelPart3D rightArmModel;
	SteveModelPart3D leftArmModel;
	SteveModelPart3D rightLegModel;
	SteveModelPart3D leftLegModel;

	// Second-layer (outer overlay) parts matching MCPE 1.0.2.1 PlayerModel
	SteveModelPart3D hatModel;
	SteveModelPart3D jacketModel;
	SteveModelPart3D rightSleeveModel;
	SteveModelPart3D leftSleeveModel;
	SteveModelPart3D rightPantsModel;
	SteveModelPart3D leftPantsModel;
	bool hasOverlay = false;
	bool hasModernOverlay = false;

	float attackTime = 0.0f;   // field_0
	bool isRiding = false;     // field_4
	bool holdingLeft = false;  // field_318
	bool holdingRight = false; // field_319
	bool sneaking = false;     // field_31A
	bool isUsingBow = false;   // isUsingBow

	// Matches MCPE 0.8.1 HumanoidModel::HumanoidModel(inflate, yOffset)
	// Supports both 64x64 modern Steve skin and 64x32 armor textures
	SteveHumanoidModel3D(float inflate, float yOff, int texH, bool slimArms = false)
		: headModel(0, 0, 64, texH, false)
		, bodyModel(16, 16, 64, texH, false)
		, rightArmModel(40, 16, 64, texH, false)
		, leftArmModel(texH == 64 ? 32 : 40, texH == 64 ? 48 : 16, 64, texH, texH != 64)
		, rightLegModel(0, 16, 64, texH, false)
		, leftLegModel(texH == 64 ? 16 : 0, texH == 64 ? 48 : 16, 64, texH, texH != 64)
		, hatModel(32, 0, 64, texH, false)
		, jacketModel(16, 32, 64, 64, false)
		, rightSleeveModel(40, 32, 64, 64, false)
		, leftSleeveModel(48, 48, 64, 64, false)
		, rightPantsModel(0, 32, 64, 64, false)
		, leftPantsModel(0, 48, 64, 64, false)
		, hasOverlay(inflate == 0.0f)
		, hasModernOverlay(inflate == 0.0f && texH == 64) {
		headModel.addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8, inflate);
		headModel.setPos(0.0f, yOff + 0.0f, 0.0f);
		bodyModel.addBox(-4.0f, 0.0f, -2.0f, 8, 12, 4, inflate);
		bodyModel.setPos(0.0f, yOff + 0.0f, 0.0f);
		if (slimArms) {
			rightArmModel.addBox(-2.0f, -2.0f, -2.0f, 3, 12, 4, inflate);
			rightArmModel.setPos(-5.0f, yOff + 2.5f, 0.0f);
			leftArmModel.addBox(-1.0f, -2.0f, -2.0f, 3, 12, 4, inflate);
			leftArmModel.setPos(5.0f, yOff + 2.5f, 0.0f);
		} else {
			rightArmModel.addBox(-3.0f, -2.0f, -2.0f, 4, 12, 4, inflate);
			rightArmModel.setPos(-5.0f, yOff + 2.0f, 0.0f);
			leftArmModel.addBox(-1.0f, -2.0f, -2.0f, 4, 12, 4, inflate);
			leftArmModel.setPos(5.0f, yOff + 2.0f, 0.0f);
		}
		rightLegModel.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4, inflate);
		rightLegModel.setPos(-2.0f, yOff + 12.0f, 0.0f);
		leftLegModel.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4, inflate);
		leftLegModel.setPos(2.0f, yOff + 12.0f, 0.0f);

		if (hasOverlay) {
			hatModel.addBox(-4.0f, -8.0f, -4.0f, 8, 8, 8, 0.5f);
			hatModel.setPos(0.0f, yOff + 0.0f, 0.0f);
		}
		if (hasModernOverlay) {
			jacketModel.addBox(-4.0f, 0.0f, -2.0f, 8, 12, 4, 0.25f);
			jacketModel.setPos(0.0f, yOff + 0.0f, 0.0f);
			if (slimArms) {
				rightSleeveModel.addBox(-2.0f, -2.0f, -2.0f, 3, 12, 4, 0.25f);
				rightSleeveModel.setPos(-5.0f, yOff + 2.5f, 0.0f);
				leftSleeveModel.addBox(-1.0f, -2.0f, -2.0f, 3, 12, 4, 0.25f);
				leftSleeveModel.setPos(5.0f, yOff + 2.5f, 0.0f);
			} else {
				rightSleeveModel.addBox(-3.0f, -2.0f, -2.0f, 4, 12, 4, 0.25f);
				rightSleeveModel.setPos(-5.0f, yOff + 2.0f, 0.0f);
				leftSleeveModel.addBox(-1.0f, -2.0f, -2.0f, 4, 12, 4, 0.25f);
				leftSleeveModel.setPos(5.0f, yOff + 2.0f, 0.0f);
			}
			rightPantsModel.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4, 0.25f);
			rightPantsModel.setPos(-2.0f, yOff + 12.0f, 0.0f);
			leftPantsModel.addBox(-2.0f, 0.0f, -2.0f, 4, 12, 4, 0.25f);
			leftPantsModel.setPos(2.0f, yOff + 12.0f, 0.0f);
		}
	}

	// Exact 1:1 port of MCPE 0.8.1 HumanoidModel::setupAnim(a2, a3, a4, a5, a6, a7)
	void setupAnim(float a2, float a3, float a4, float a5, float a6, float /*a7*/) {
		constexpr float kPi = 3.1416f;
		headModel.yRotAngle = a5 / (180.0f / kPi);
		float v10 = a2 * 0.6662f;
		headModel.xRotAngle = a6 / (180.0f / kPi);
		float v11 = std::cos(a2 * 0.6662f) * a3;
		float v12 = std::cos(v10 + kPi);
		leftArmModel.xRotAngle = v11;
		rightArmModel.zRotAngle = 0.0f;
		leftArmModel.zRotAngle = 0.0f;
		rightLegModel.yRotAngle = 0.0f;
		leftLegModel.yRotAngle = 0.0f;
		rightArmModel.xRotAngle = v12 * a3;
		rightLegModel.xRotAngle = v11 * 1.4f;
		leftLegModel.xRotAngle = (v12 * a3) * 1.4f;

		if (isRiding) {
			float v14 = -(kPi * 0.5f);
			rightArmModel.xRotAngle += v14 * 0.4f;
			rightLegModel.xRotAngle = v14 * 0.8f;
			leftLegModel.xRotAngle = v14 * 0.8f;
			rightLegModel.yRotAngle = (kPi * 0.5f) * 0.2f;
			leftLegModel.yRotAngle = v14 * 0.2f;
			leftArmModel.xRotAngle += v14 * 0.4f;
		}
		if (holdingLeft) {
			leftArmModel.xRotAngle = (leftArmModel.xRotAngle * 0.5f) - ((kPi * 0.5f) * 0.2f);
		}
		if (holdingRight) {
			rightArmModel.xRotAngle = (rightArmModel.xRotAngle * 0.5f) - ((kPi * 0.5f) * 0.2f);
		}

		rightArmModel.yRotAngle = 0.0f;
		leftArmModel.yRotAngle = 0.0f;
		bodyModel.yRotAngle = 0.0f;
		rightArmModel.zOffset = 0.0f;
		rightArmModel.xOffset = -5.0f;
		leftArmModel.zOffset = 0.0f;
		leftArmModel.xOffset = 5.0f;

		float v15 = attackTime;
		if (v15 > 0.0f) {
			float v16 = std::sqrt(v15);
			float v17 = std::sin((v16 * kPi) + (v16 * kPi)) * 0.2f;
			bodyModel.yRotAngle = v17;
			rightArmModel.zOffset = std::sin(v17) * 5.0f;
			rightArmModel.xOffset = -(std::cos(v17) * 5.0f);
			leftArmModel.zOffset = -(std::sin(v17) * 5.0f);
			float v18 = std::cos(v17);
			float v19 = attackTime;
			leftArmModel.yRotAngle += v17;
			leftArmModel.xRotAngle += v17;
			leftArmModel.xOffset = v18 * 5.0f;
			float v20 = v17 + rightArmModel.yRotAngle;
			rightArmModel.yRotAngle = v20;
			float oneMinus = 1.0f - v19;
			float v21 = std::sin((1.0f - (oneMinus * oneMinus * oneMinus * oneMinus)) * kPi);
			float v22 = std::sin(v19 * kPi);
			float v23 = headModel.xRotAngle - 0.7f;
			rightArmModel.yRotAngle = v20 + (v17 + v17);
			rightArmModel.xRotAngle -= ((-(v23 * v22) * 0.75f) + (v21 * 1.2f));
			rightArmModel.zRotAngle = std::sin(v19 * kPi) * -0.4f;
		}

		if (sneaking) {
			bodyModel.xRotAngle = 0.5f;
			rightLegModel.zOffset = 4.0f;
			leftLegModel.zOffset = 4.0f;
			rightLegModel.yOffset = 9.0f;
			leftLegModel.yOffset = 9.0f;
			headModel.yOffset = 1.0f;
			rightArmModel.xRotAngle += 0.4f;
			leftArmModel.xRotAngle += 0.4f;
		} else {
			bodyModel.xRotAngle = 0.0f;
			rightLegModel.zOffset = 0.0f;
			leftLegModel.zOffset = 0.0f;
			headModel.yOffset = 0.0f;
			rightLegModel.yOffset = 12.0f;
			leftLegModel.yOffset = 12.0f;
		}

		float v25 = (std::cos(a4 * 0.09f) * 0.05f) + 0.05f;
		float v26 = std::sin(a4 * 0.067f);
		rightArmModel.zRotAngle += v25;
		float v28 = v26 * 0.05f;
		leftArmModel.zRotAngle -= v25;
		rightArmModel.xRotAngle += v28;
		leftArmModel.xRotAngle -= v28;

		if (isUsingBow) {
			float yRotAngle = headModel.yRotAngle;
			rightArmModel.yRotAngle = yRotAngle - 0.1f;
			leftArmModel.yRotAngle = (yRotAngle + 0.1f) + 0.4f;
			float v30 = headModel.xRotAngle - (kPi * 0.5f);
			rightArmModel.zRotAngle = v25;
			leftArmModel.zRotAngle = -v25;
			rightArmModel.xRotAngle = v30 + v28;
			leftArmModel.xRotAngle = v30 - v28;
		}
	}

	void render(float a2, float a3, float a4, float a5, float a6, float a7, float r, float g, float b) {
		setupAnim(a2, a3, a4, a5, a6, a7);
		headModel.render(a7, r, g, b);
		bodyModel.render(a7, r, g, b);
		rightArmModel.render(a7, r, g, b);
		leftArmModel.render(a7, r, g, b);
		rightLegModel.render(a7, r, g, b);
		leftLegModel.render(a7, r, g, b);
		if (hasOverlay) {
			auto copyPose = [](const SteveModelPart3D& src, SteveModelPart3D& dst) {
				dst.xOffset = src.xOffset; dst.yOffset = src.yOffset; dst.zOffset = src.zOffset;
				dst.xRotAngle = src.xRotAngle; dst.yRotAngle = src.yRotAngle; dst.zRotAngle = src.zRotAngle;
			};
			copyPose(headModel, hatModel);
			hatModel.render(a7, r, g, b);
			if (hasModernOverlay) {
				copyPose(bodyModel, jacketModel);
				copyPose(rightArmModel, rightSleeveModel);
				copyPose(leftArmModel, leftSleeveModel);
				copyPose(rightLegModel, rightPantsModel);
				copyPose(leftLegModel, leftPantsModel);
				jacketModel.render(a7, r, g, b);
				rightSleeveModel.render(a7, r, g, b);
				leftSleeveModel.render(a7, r, g, b);
				rightPantsModel.render(a7, r, g, b);
				leftPantsModel.render(a7, r, g, b);
			}
		}
	}

	void render(float a2, float a3, float a4, float a5, float a6, float a7, float shade = 1.0f) {
		render(a2, a3, a4, a5, a6, a7, shade, shade, shade);
	}
};

void renderWorldSteve3D(const Camera& c,
                        const GuiContext& guiCtx,
                        const glm::mat4& projection,
                        const glm::mat4& view,
                        float lightShade = 1.0f) {
	glActiveTexture(GL_TEXTURE0);
	GuiTextureInfo skinTex{};
	if (!gGuiOptions.selectedSkinTexture.empty()) {
		skinTex = GuiComponent::loadTexture(gGuiOptions.selectedSkinTexture);
	}
	if (skinTex.id == 0) {
		skinTex = GuiComponent::loadTexture("textures/entity/steve.png");
	}
	if (skinTex.id == 0) return;

	static SteveHumanoidModel3D steveModel64(0.0f, 0.0f, 64, false);
	static SteveHumanoidModel3D steveModel64Slim(0.0f, 0.0f, 64, true);
	static SteveHumanoidModel3D steveModel32(0.0f, 0.0f, 32, false);
	static SteveHumanoidModel3D armorModel1(1.0f, 0.0f, 32, false);
	static SteveHumanoidModel3D armorModel2(0.5f, 0.0f, 32, false);
	SteveHumanoidModel3D& steveModel = (skinTex.height >= 64)
		? (gGuiOptions.selectedSkinSlim ? steveModel64Slim : steveModel64)
		: steveModel32;

	glUseProgram(0);
	glEnable(GL_DEPTH_TEST);
	glDepthMask(GL_TRUE);
	glDisable(GL_CULL_FACE);
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, skinTex.id);
	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.1f);

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(projection));
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(view));

	const float kPxScale = 0.0625f;
	int slotIdx = std::max(0, std::min(8, guiCtx.selectedHotbarSlot));
	const ItemInstance& held = guiCtx.inventorySlots[static_cast<size_t>(slotIdx)];
	bool hasHeld = !held.isNull() && held.getStackSize() > 0;
	bool isUsingBow = hasHeld && Item::mBow && held.getItem() == Item::mBow && gBowPulling;
	bool sneaking = !c.mIsFlying && !c.mIsGliding && (glinput.KeyDown(GLFW_KEY_LEFT_SHIFT) || glinput.KeyDown(GLFW_KEY_RIGHT_SHIFT));

	// Convert renderer yaw (0=+X, 90=+Z) to MCPE 0.8.1 yaw (yaw_mcpe = yaw - 90, 180 - yaw_mcpe = 270 - yaw)
	float bodyYawMcpe = c.mBodyYaw - 90.0f;
	float headYawMcpe = static_cast<float>(c.yaw) - 90.0f;
	float netHeadYaw = headYawMcpe - bodyYawMcpe;
	while (netHeadYaw < -180.0f) netHeadYaw += 360.0f;
	while (netHeadYaw >= 180.0f) netHeadYaw -= 360.0f;
	float headPitch = static_cast<float>(-c.pitch);
	float bobTicks = static_cast<float>(glfwGetTime()) * 20.0f;

	// Exact 1:1 HumanoidModel::prepareMobModel / setupAnim (0x011367bc..0x01136924):
	// When gliding (> 4 ticks), tilt head forward (-45 deg) and damp walk limb swing by max(1, (v^2 * 5)^3).
	float limbWalkSpeed = c.mWalkAnimSpeed;
	if (c.mIsGliding && c.mFallFlyTicks > 4) {
		headPitch = -45.0f;
		const float speedSq = c.mPosDelta.x * c.mPosDelta.x + c.mPosDelta.y * c.mPosDelta.y + c.mPosDelta.z * c.mPosDelta.z;
		const float limbDiv = std::max(1.0f, std::pow(speedSq * 5.0f, 3.0f));
		limbWalkSpeed /= limbDiv;
	}

	// Exact MCPE 1.0.2.1 MobRenderer::render + HumanoidMobRenderer::setupRotations (0x01227310..0x012274b6):
	// setupPosition -> setupRotations(180 - bodyYaw [+ glide pitch + banking roll]) -> glScalef(-1, -1, 1) -> glTranslatef(0, -24*0.0625 - 0.0078125, 0)
	glPushMatrix();
	glTranslatef(c.mPos.x, c.mPos.y - c.mHeightOffset, c.mPos.z);
	if (gGuiOptions.username == "Dinnerbone" || gGuiOptions.username == "Grumm") {
		glTranslatef(0.0f, 1.9f, 0.0f);
		glRotatef(180.0f, 0.0f, 0.0f, 1.0f);
	}
	glRotatef(180.0f - bodyYawMcpe, 0.0f, 1.0f, 0.0f);
	if (c.mIsGliding) {
		const float ft = static_cast<float>(c.mFallFlyTicks) + c.mAlpha;
		const float glideBlend = std::clamp((ft * ft) * 0.01f, 0.0f, 1.0f);
		// Exact HumanoidMobRenderer::setupRotations (0x01227338..0x0122737c): rotate X by glideBlend * (-90 - mRot.x)
		glRotatef((-90.0f + static_cast<float>(c.pitch)) * glideBlend, 1.0f, 0.0f, 0.0f);
		// Exact HumanoidMobRenderer::setupRotations (0x012273bc..0x01227492): banking roll around longitudinal (0,1,0) axis
		const float lookHorSq = c.cameraFront.x * c.cameraFront.x + c.cameraFront.z * c.cameraFront.z;
		const float velHorSq = c.mPosDelta.x * c.mPosDelta.x + c.mPosDelta.z * c.mPosDelta.z;
		if (lookHorSq > 1e-6f && velHorSq > 1e-6f) {
			const float dot = c.mPosDelta.x * c.cameraFront.x + c.mPosDelta.z * c.cameraFront.z;
			const float denom = std::sqrt(lookHorSq * velHorSq);
			const float crossY = c.mPosDelta.x * c.cameraFront.z - c.mPosDelta.z * c.cameraFront.x;
			const float rollSign = (std::abs(crossY) < 0.0625f) ? 0.0f : (crossY < 0.0f ? -1.0f : 1.0f);
			if (rollSign != 0.0f && denom > 1e-6f) {
				const float rollDeg = rollSign * std::acos(std::clamp(dot / denom, -1.0f, 1.0f)) * (180.0f / 3.14159265f);
				glRotatef(rollDeg * glideBlend, 0.0f, 1.0f, 0.0f);
			}
		}
	}
	glScalef(-1.0f, -1.0f, 1.0f);
	glTranslatef(0.0f, (kPxScale * -24.0f) - 0.0078125f, 0.0f);

	// 1. Base Steve model (HumanoidMobRenderer::render + HumanoidModel::render)
	steveModel.attackTime = c.mSwingProgress;
	steveModel.holdingRight = hasHeld;
	steveModel.sneaking = sneaking;
	steveModel.isUsingBow = isUsingBow;
	steveModel.isRiding = (c.ridingMinecartId != 0 || c.ridingMobId != 0 || c.ridingBoatId != 0);
	steveModel.render(c.mWalkAnimPos, limbWalkSpeed, bobTicks, netHeadYaw, headPitch, kPxScale, lightShade);

	// 2. Equipped Armor passes (PlayerRenderer::prepareArmor L59-86, 4 passes: 0=helmet, 1=chestplate, 2=leggings, 3=boots)
	for (int armour = 0; armour < 4; ++armour) {
		const ItemInstance& armorItem = guiCtx.armorSlots[armour];
		if (armorItem.isNull() || armorItem.getStackSize() <= 0) continue;
		if (armour == 1 && ArmorItem::isElytra(armorItem)) {
			MobManager::renderElytra(steveModel.sneaking, c.mIsGliding, c.mPosDelta, bobTicks, lightShade, armorItem.isEnchanted(), gGuiOptions.selectedCapeTexture);
			continue;
		}
		std::string armorTex = getArmorTexturePath(armorItem, armour == 2);
		if (armorTex.empty() || !GuiComponent::bindTexture(armorTex)) continue;
		float ar = lightShade, ag = lightShade, ab = lightShade;
		if (const ArmorItem* armPtr = dynamic_cast<const ArmorItem*>(armorItem.getItem())) {
			if (armPtr->mModelIndex == 0) {
				Color lc = armPtr->getColor(armorItem);
				ar *= lc.r; ag *= lc.g; ab *= lc.b;
			}
		}

		SteveHumanoidModel3D& am = (armour == 2) ? armorModel2 : armorModel1;
		am.headModel.visible = (armour == 0);
		am.bodyModel.visible = (armour == 1 || armour == 2);
		am.rightArmModel.visible = (armour == 1);
		am.leftArmModel.visible = (armour == 1);
		am.rightLegModel.visible = (armour == 2 || armour == 3);
		am.leftLegModel.visible = (armour == 2 || armour == 3);

		am.attackTime = steveModel.attackTime;
		am.holdingRight = steveModel.holdingRight;
		am.sneaking = steveModel.sneaking;
		am.isUsingBow = steveModel.isUsingBow;
		am.isRiding = steveModel.isRiding;
		am.render(c.mWalkAnimPos, limbWalkSpeed, bobTicks, netHeadYaw, headPitch, kPxScale, ar, ag, ab);
		if (armorItem.isEnchanted()) {
			MobManager::renderEnchantGlintOverlay([&]() {
				am.render(c.mWalkAnimPos, limbWalkSpeed, bobTicks, netHeadYaw, headPitch, kPxScale, 0.38f, 0.19f, 0.608f);
			}, bobTicks);
		}
	}

	// 2b. Equipped Cape on back (Exact MCPE 1.0.2.1 Player::moveCape 0x00ba2674 + PlayerRenderer::renderLayers 0x012365d0)
	{
		const ItemInstance& chestItem = guiCtx.armorSlots[1];
		const bool wearingElytra = !chestItem.isNull() && chestItem.getStackSize() > 0 && ArmorItem::isElytra(chestItem);
		const bool wearingChest = !chestItem.isNull() && chestItem.getStackSize() > 0 && !wearingElytra;
		if (!gGuiOptions.selectedCapeTexture.empty() && !wearingElytra) {
			GuiTextureInfo capeTex = GuiComponent::loadTexture(gGuiOptions.selectedCapeTexture);
			if (capeTex.id != 0 && capeTex.width > 0 && capeTex.height > 0) {
				// Exact MCPE 1.0.2.1 PlayerRenderer::renderLayers (0x0123664a - 0x012368bc):
				//   capePos   = Player::getCapePos(alpha)            (interpolated 20Hz Camera::mCapePos)
				//   playerPos = Entity::getInterpolatedPosition(alpha) (interpolated 20Hz Camera::mPos)
				//   angle     = clamp((capePos.y - playerPos.y) * 40.0f, -6.0f, 120.0f)
				//   if (sneaking) angle += 25.0f
				//   lookDir   = Vec3::directionFromRotation(Vec2(0, entity.yRot)) -> uses c.yaw (0x012366ba)
				//   horizLift = clamp((|dx| + |dz|) * 50.0f * clamp(dot(moveDir, lookDir), 0, 1), 0.0f, 90.0f)
				//   angle    += horizLift
				//   pitchDeg  = (angle > 120.0f) ? 126.0f : (6.0f + max(angle, -6.0f))
				float angle = std::clamp((c.mCapePos.y - c.mPos.y) * 40.0f, -6.0f, 120.0f);
				if (sneaking) angle += 25.0f;

				const float dx = c.mCapePos.x - c.mPos.x;
				const float dz = c.mCapePos.z - c.mPos.z;
				const float horizLen = std::sqrt(dx * dx + dz * dz);
				float alignment = 0.0f;
				if (horizLen >= 1e-4f) {
					const float yawRad = static_cast<float>(c.yaw) * (3.14159265f / 180.0f);
					const float fwdX = std::cos(yawRad);
					const float fwdZ = std::sin(yawRad);
					const float moveX = -dx / horizLen;
					const float moveZ = -dz / horizLen;
					alignment = std::clamp(moveX * fwdX + moveZ * fwdZ, 0.0f, 1.0f);
				}
				const float horizLift = std::clamp((std::abs(dx) + std::abs(dz)) * 50.0f * alignment, 0.0f, 90.0f);
				angle += horizLift;
				const float pitchDeg = (angle > 120.0f) ? 126.0f : (6.0f + std::max(angle, -6.0f));

				static SteveModelPart3D sCapePart64 = []() {
					SteveModelPart3D p(0, 0, 64, 32, false);
					p.addBox(-5.0f, 0.0f, -1.0f, 10, 16, 1, 0.0f);
					return p;
				}();

				glEnable(GL_TEXTURE_2D);
				glBindTexture(GL_TEXTURE_2D, capeTex.id);
				glPushMatrix();
				// Exact sneak shoulder offset: torso pitches forward +0.5 rad around y=0, lifting back edge slightly (-0.05f Y)
				glTranslatef(0.0f, sneaking ? -0.05f : 0.0f, wearingChest ? 0.165f : 0.135f);
				glRotatef(pitchDeg, 1.0f, 0.0f, 0.0f);
				glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
				const float aspect = static_cast<float>(capeTex.width) / static_cast<float>(capeTex.height);
				if (aspect >= 1.5f) {
					sCapePart64.render(kPxScale, lightShade);
				} else {
					// Portrait / raw custom cape image fallback
					const float hw = 5.0f * kPxScale;
					const float hh = 16.0f * kPxScale;
					const float hd = 1.0f * kPxScale;
					glColor4f(lightShade * 0.94f, lightShade * 0.94f, lightShade * 0.94f, 1.0f);
					glBegin(GL_QUADS);
					// Outer face (-Z before 180° flip -> +Z back of player)
					glTexCoord2f(0.0f, 0.0f); glVertex3f(-hw, 0.0f, -hd);
					glTexCoord2f(1.0f, 0.0f); glVertex3f( hw, 0.0f, -hd);
					glTexCoord2f(1.0f, 1.0f); glVertex3f( hw, hh,   -hd);
					glTexCoord2f(0.0f, 1.0f); glVertex3f(-hw, hh,   -hd);
					// Inner face
					glTexCoord2f(0.0f, 0.0f); glVertex3f( hw, 0.0f, 0.0f);
					glTexCoord2f(1.0f, 0.0f); glVertex3f(-hw, 0.0f, 0.0f);
					glTexCoord2f(1.0f, 1.0f); glVertex3f(-hw, hh,   0.0f);
					glTexCoord2f(0.0f, 1.0f); glVertex3f( hw, hh,   0.0f);
					glEnd();
				}
				glPopMatrix();
			}
		}
	}

	// 3. Held Item in 3rd person (Exact MCPE 0.8.1 HumanoidMobRenderer::additionalRendering L33-90)
	if (hasHeld) {
		glPushMatrix();
		steveModel.rightArmModel.translateTo(kPxScale);
		glTranslatef(-0.0625f, 0.4375f, 0.0625f);

		if (GuiComponent::isBlock3D(held)) {
			// HumanoidMobRenderer.cpp L48-56: 3D Tile / Block
			glTranslatef(0.0f, 0.1875f, -0.3125f);
			glRotatef(200.0f, 1.0f, 0.0f, 0.0f);
			glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
			glScalef(0.375f, 0.375f, 0.375f);
			drawHeldBlockWithGlint(held, lightShade, bobTicks);
		} else {
			if (Item::mBow && held.getItem() == Item::mBow) {
				// HumanoidMobRenderer.cpp L58-63 + L80-85: Item::bow
				glTranslatef(0.2f, 0.125f, -0.3875f);
				glRotatef(-180.0f, 1.0f, 0.0f, 0.0f);
				glRotatef(10.0f, 0.0f, 1.0f, 0.0f);
				glScalef(0.625f, 0.625f, 0.625f);
				glRotatef(-100.0f, 1.0f, 0.0f, 0.0f);
				glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
			} else if (held.getItem() && held.getItem()->isHandEquipped()) {
				// HumanoidMobRenderer.cpp L75-85: Tools / Swords (isHandEquipped)
				glRotatef(180.0f, 0.0f, 1.0f, 0.0f);
				glTranslatef(0.1f, 0.265f, 0.0f);
				glScalef(0.625f, 0.625f, 0.625f);
				glRotatef(80.0f, 1.0f, 0.0f, 0.0f);
				glRotatef(45.0f, 0.0f, 1.0f, 0.0f);
			} else {
				// HumanoidMobRenderer.cpp L65-73 + L85: Regular flat items
				glTranslatef(0.25f, 0.1875f, -0.1875f);
				glScalef(0.375f, 0.375f, 0.375f);
				glRotatef(60.0f, 0.0f, 0.0f, 1.0f);
				glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
				glRotatef(20.0f, 0.0f, 0.0f, 1.0f);
			}

			std::string tex;
			uint32_t tint = 0xFFFFFFu;
			GuiComponent::getItemSpritePathAndTint(held, tex, tint);
			if (isUsingBow && gBowPullTime > 0.0f) {
				if (gBowPullTime >= 0.85f) tex = "textures/items/bow_pulling_2.png";
				else if (gBowPullTime >= 0.45f) tex = "textures/items/bow_pulling_1.png";
				else tex = "textures/items/bow_pulling_0.png";
			}

			// Exact MCPE 0.8.1 ItemInHandRenderer::renderItem() 2D sprite chain (L320-331)
			glScalef(1.5f, 1.5f, 1.5f);
			glRotatef(50.0f, 0.0f, 1.0f, 0.0f);
			glRotatef(335.0f, 0.0f, 0.0f, 1.0f);
			glTranslatef(0.075f, -0.245f, -0.1f);
			glScalef(0.0625f, 0.0625f, 0.0625f);
			glRotatef(90.0f, 0.0f, 0.0f, 1.0f);
			glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
			glRotatef(-180.0f, 1.0f, 0.0f, 0.0f);
			glRotatef(-90.0f, 0.0f, 1.0f, 0.0f);
			glTranslatef(0.0f, 0.0f, -16.0f);
			glTranslatef(8.0f, 0.5f, 8.0f);
			glScalef(16.0f, 16.0f, -16.0f);
			glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
			drawHeldSpriteWithGlint(held, tex, lightShade, tint, bobTicks);
		}
		glPopMatrix();
	}

	glPopMatrix();

	glDisable(GL_ALPHA_TEST);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
}

void renderNameTag3D(Font* font, const std::string& text, const Vec3& worldPos,
                     const glm::mat4& projection, const glm::mat4& view, bool sneaking = false) {
	if (!font || text.empty()) return;
	glm::vec4 vPos = view * glm::vec4(worldPos.x, worldPos.y, worldPos.z, 1.0f);
	if (vPos.z >= -0.1f) return;

	// Exact MCPE 1.0.2.1 EntityRenderer::_renderTextInternal (0x0121f280):
	// Spherical billboard facing camera position (getRotationFromNegZToVector(pos - camPos)),
	// scale = 0.02666667f (1.6f / 60.0f), quad x=[-halfW-1, halfW+1], y=[-1, 8].
	const glm::mat4 invView = glm::inverse(view);
	const glm::vec3 camPos(invView[3]);
	glm::vec3 toCam = camPos - glm::vec3(worldPos.x, worldPos.y, worldPos.z);
	const float distLen = glm::length(toCam);
	if (distLen < 1e-4f) return;
	glm::vec3 forward = toCam / distLen;
	glm::vec3 right = glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), forward);
	if (glm::length(right) < 1e-4f) {
		right = glm::normalize(glm::vec3(view[0][0], view[1][0], view[2][0]));
	} else {
		right = glm::normalize(right);
	}
	glm::vec3 up = glm::cross(forward, right);

	glm::mat4 billboard(1.0f);
	billboard[0] = glm::vec4(right, 0.0f);
	billboard[1] = glm::vec4(up, 0.0f);
	billboard[2] = glm::vec4(forward, 0.0f);
	billboard[3] = glm::vec4(worldPos.x, worldPos.y, worldPos.z, 1.0f);
	const glm::mat4 mv = view * billboard;

	glUseProgram(0);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(projection));
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadMatrixf(glm::value_ptr(mv));
	const float scale = 0.02666667f;
	glScalef(scale, -scale, scale);

	const int tw = font->width(text);
	const int halfW = tw / 2;

	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDepthMask(GL_FALSE);

	// Translucent dark backdrop: exact MCPE 1.0.2.1 quad y=[-1.0f, 8.0f], alpha=0.25f
	glEnable(GL_DEPTH_TEST);
	glDisable(GL_TEXTURE_2D);
	glColor4f(0.0f, 0.0f, 0.0f, 0.25f);
	glBegin(GL_QUADS);
	glVertex2f(static_cast<float>(-halfW - 1), -1.0f);
	glVertex2f(static_cast<float>(-halfW - 1),  8.0f);
	glVertex2f(static_cast<float>( halfW + 1),  8.0f);
	glVertex2f(static_cast<float>( halfW + 1), -1.0f);
	glEnd();

	// Dimmed pass visible through blocks (skipped when sneaking)
	if (!sneaking) {
		glDisable(GL_DEPTH_TEST);
		font->draw(text, -halfW, 0, 0x20FFFFFF, false);
	}
	// Main depth-tested pass (sneaking uses Color(1,1,1,0.125f) = 0x20FFFFFF)
	glEnable(GL_DEPTH_TEST);
	font->draw(text, -halfW, 0, sneaking ? 0x20FFFFFF : 0xFFFFFFFF, false);

	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	glEnable(GL_TEXTURE_2D);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
}

} // namespace

void renderThreadStuff()
{
	GLFWwindow* window = renderThreadInit();

	if (!window)
		return;

	gCursorLocked = true;






	//RenderChunk rc[8]; (BlockPos(0, 0, 0));

	//RenderChunkRenderParameters renderParams;
	//renderParams.layer = TerrainLayer::Opaque;//?
	//renderParams.forceUnsorted = false;
	//renderParams.forceFog = false;

	mce::RenderMaterialGroup::switchable.InitRenderMaterials();

	//ShaderComponent mainVertex("./restore/shaders/test_textured.vs", VERTEX_SHADER);
	//ShaderComponent mainFragment("./restore/shaders/test_textured.fs", FRAGMENT_SHADER);

	//Shader shader(mainVertex, mainFragment);
	//shader.activate();
	//shader.setInt("atlas", 0);
	//glUniform1i(glGetUniformLocation(shader, "atlas"), 0);//set the atlas to be texture 0

	Camera c;

	//sptr = &shader;



	ResourceLocation metaFile("textures/terrain_texture.json");

	ResourcePackManager resourcePackManager;

	auto atlas = make_shared<TextureAtlas>(metaFile, resourcePackManager, &texgroup);

	BlockGraphics::setTextureAtlas(atlas);

	atlas->loadMetaFile();

	BlockGraphics::initBlocks();
	ResourceLocation itemMetaFile("textures/item_texture.json");
	auto itemAtlas = make_shared<TextureAtlas>(itemMetaFile, resourcePackManager, &texgroup);
	Item::setTextureAtlas(itemAtlas);
	itemAtlas->loadMetaFile();
	Item::initClientData();
	BlockEntityRenderDispatcher::getInstance().init();
	RenderChunk::initMaterials(texgroup);

	updateFoliageColors();

	/*Tessellator::instance.begin(4);


	Tessellator::instance.vertexUV(0, 0, 0, 0.0f, 0.0f);
	Tessellator::instance.vertexUV(1, 0, 0, 1.0f, 0.0f);
	Tessellator::instance.vertexUV(1, 1, 0, 1.0f, 1.0f);
	Tessellator::instance.vertexUV(0, 1, 0, 0.0f, 1.0f);

	mce::Mesh m = Tessellator::instance.end();*/

	float currentFrame = 0.0f;
	float deltaTime;
	float lastFrame;


	//needed for post-processing
	static const ChunkPos offsets[] = {
	{ 0, 0 },
	{ -1, -1 },
	{ 0, -1 },
	{ 1, -1 },
	{ -1, 0 },
	{ 1, 0 },
	{ -1, 1 },
	{ 0, 1 },
	{ 1, 1 }
	};

	GLuint gLightmapTex = createLightmapTexture();
	GLuint gWhiteTex = createWhiteTexture();

	mce::MaterialPtr chunkMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_opaque");
	mce::MaterialPtr chunkSeasonsMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_opaque_seasons");
	mce::MaterialPtr chunkAlphaMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_alpha");
	mce::MaterialPtr chunkAlphaSingleMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_alpha_single_side");
	mce::MaterialPtr chunkAlphaSeasonsMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_alpha_seasons");
	mce::MaterialPtr chunkDoubleSideMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_doubleside");
	mce::MaterialPtr chunk2Material = mce::RenderMaterialGroup::switchable.getMaterial("terrain_water");
	mce::MaterialPtr chunk2BelowMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_water_below");
	mce::MaterialPtr chunk3Material = mce::RenderMaterialGroup::switchable.getMaterial("terrain_blend");
	mce::MaterialPtr chunk3BelowMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_blend_below");

	mce::MaterialPtr chunkFogMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_opaque_fog");
	mce::MaterialPtr chunkFogNoCullMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_opaque_fog_no_cull");
	mce::MaterialPtr chunkAlphaFogMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_alpha_fog");
	mce::MaterialPtr chunkAlphaSingleFogMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_alpha_single_side_fog");
	mce::MaterialPtr chunkDoubleSideFogMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_doubleside_fog");
	mce::MaterialPtr chunkWaterFogMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_water_fog");
	mce::MaterialPtr chunkWaterBelowFogMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_water_below_fog");
	mce::MaterialPtr chunkBlendFogMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_blend_fog");
	mce::MaterialPtr chunkBlendBelowFogMaterial = mce::RenderMaterialGroup::switchable.getMaterial("terrain_blend_below_fog");
	mce::MaterialPtr chunkPortalMaterial = mce::RenderMaterialGroup::switchable.getMaterial("portal_base");
	mce::MaterialPtr chunkPortalFogMaterial = mce::RenderMaterialGroup::switchable.getMaterial("portal_base_fog");
	
	std::vector<mce::MaterialPtr*> mptrs = {
		&chunkMaterial, &chunkSeasonsMaterial,
		&chunkAlphaMaterial, &chunkAlphaSingleMaterial, &chunkAlphaSeasonsMaterial,
		&chunkDoubleSideMaterial,
		&chunk2Material, &chunk2BelowMaterial,
		&chunk3Material, &chunk3BelowMaterial,
		&chunkFogMaterial, &chunkFogNoCullMaterial,
		&chunkAlphaFogMaterial, &chunkAlphaSingleFogMaterial,
		&chunkDoubleSideFogMaterial,
		&chunkWaterFogMaterial, &chunkWaterBelowFogMaterial,
		&chunkBlendFogMaterial, &chunkBlendBelowFogMaterial,
		&chunkPortalMaterial, &chunkPortalFogMaterial
	};

	std::vector<mce::Shader*> uniqueTerrainShaders;
	uniqueTerrainShaders.reserve(mptrs.size());
	for (auto sl : mptrs) {
		if (!sl || !(*sl).operator->() || !(*sl)->myShader) continue;
		mce::Shader* sh = (*sl)->myShader;
		if (std::find(uniqueTerrainShaders.begin(), uniqueTerrainShaders.end(), sh) == uniqueTerrainShaders.end()) {
			uniqueTerrainShaders.push_back(sh);
		}
	}
	int lastProjW = -1, lastProjH = -1;
	int lastUploadedRenderDist = -1;
	glm::vec4 lastUploadedFogCol(-1.0f);
	glm::vec2 lastUploadedFogCtrl(-1.0f);
	glm::mat4 lastUploadedWorldView(0.0f);
	bool hasUploadedWorldView = false;

	glm::mat4 projection = glm::perspective(glm::radians(85.0f),
		(float)screenx / (float)screeny,
		0.1f, 1000.0f);

	float tileStepU = 1.0f / 512.0f;
	float tileStepV = 1.0f / 256.0f;
	if (BlockGraphics::mBlocks[1]) {
		const TextureUVCoordinateSet& stoneTex = BlockGraphics::mBlocks[1]->getTexture(Facing::UP);
		float su = std::abs(stoneTex._u1 - stoneTex._u0) / 16.0f;
		float sv = std::abs(stoneTex._v1 - stoneTex._v0) / 16.0f;
		if (su > 0.0f && sv > 0.0f) {
			tileStepU = su;
			tileStepV = sv;
		}
	}

	for (mce::Shader* sh : uniqueTerrainShaders)
	{
		sh->setMatrix4("PROJ", glm::value_ptr(projection));
		sh->setInt("TEXTURE_0", 0);
		sh->setInt("TEXTURE_1", 1);
		sh->setInt("TEXTURE_2", 2);
		sh->setFloat("FAR_CHUNKS_DISTANCE", 48.0f);
		sh->setFloat("RENDER_DISTANCE", 48.0f);
		sh->setVector2("TILE_TEXEL_STEP", tileStepU, tileStepV);
	}
	lastProjW = screenx;
	lastProjH = screeny;

	std::unordered_map<ChunkPos,RenderChunk*[8]> rc;
	std::vector<RenderChunk*> renderChunkPool;
	std::unordered_map<ChunkPos, LevelChunk*> heldChunks;

	std::unordered_set<ChunkPos> needsReRendering;
	std::unordered_set<ChunkPos> needsReRendering2;
	gActiveDirtyMeshChunks = &needsReRendering2;
	std::unordered_set<ChunkPos> loadedChunkSet;
	std::unordered_set<ChunkPos> litChunks;
	ChunkPos lastUnloadCamChunkPos(INT_MAX, INT_MAX);
	int lastUnloadRenderDist = -1;

	constexpr size_t kAsyncBuilderPoolSize = 12;
	std::unique_ptr<RenderChunkBuilder> chunkBuilder;
	std::vector<std::unique_ptr<RenderChunkBuilder>> asyncBuilderPool;
	std::unordered_set<RenderChunk*> inFlightRenderChunks;
	std::unordered_set<RenderChunk*> retiredInFlightChunks;
	glm::vec3 latestRenderCamPos(0.0f);
	uint64_t worldEpoch = 0;
	size_t maxRenderPoolCache = 512;

	auto acquireRenderChunk = [&](const BlockPos& pos) -> RenderChunk* {
		if (!renderChunkPool.empty()) {
			RenderChunk* recycled = renderChunkPool.back();
			renderChunkPool.pop_back();
			recycled->setPos(pos);
			return recycled;
		}
		return new RenderChunk(pos);
	};

	auto releaseRenderChunk = [&](RenderChunk*& part, size_t maxPoolSize) {
		if (!part) return;
		if (inFlightRenderChunks.find(part) != inFlightRenderChunks.end()) {
			retiredInFlightChunks.insert(part);
			part = nullptr;
			return;
		}
		part->reset();
		if (renderChunkPool.size() < maxPoolSize) {
			renderChunkPool.push_back(part);
		} else {
			delete part;
		}
		part = nullptr;
	};

	auto acquireHeldChunk = [&](ChunkSource& chunkSrc, const ChunkPos& cp) -> LevelChunk* {
		auto it = heldChunks.find(cp);
		if (it != heldChunks.end()) {
			return it->second;
		}
		LevelChunk* lc = chunkSrc.getOrLoadChunk(cp, ChunkSource::LoadMode::Deferred);
		if (lc) {
			heldChunks[cp] = lc;
		}
		return lc;
	};

	WorkerPool::setMainThreadPumpActive(true);

	Recipes::getInstance()->init();

	std::vector<WorldItemEntity> worldItems;
	static std::vector<WorldItemEntity>* sHopperWorldItemsPtr = nullptr;
	sHopperWorldItemsPtr = &worldItems;
	Level::setHopperPullItemCallback([](const BlockPos& hopperPos, ItemInstance& outSingleItem) -> bool {
		if (!sHopperWorldItemsPtr) return false;
		const float minX = static_cast<float>(hopperPos.x);
		const float maxX = minX + 1.0f;
		const float minY = static_cast<float>(hopperPos.y) + 0.75f;
		const float maxY = static_cast<float>(hopperPos.y) + 1.6f;
		const float minZ = static_cast<float>(hopperPos.z);
		const float maxZ = minZ + 1.0f;
		for (size_t i = 0; i < sHopperWorldItemsPtr->size(); ++i) {
			WorldItemEntity& wi = (*sHopperWorldItemsPtr)[i];
			if (wi.item.isNull() || wi.item.getStackSize() <= 0) continue;
			if (wi.pos.x >= minX && wi.pos.x <= maxX && wi.pos.y >= minY && wi.pos.y <= maxY && wi.pos.z >= minZ && wi.pos.z <= maxZ) {
				outSingleItem = wi.item;
				outSingleItem.setStackSize(1);
				wi.item.remove(1);
				if (wi.item.getStackSize() <= 0) {
					sHopperWorldItemsPtr->erase(sHopperWorldItemsPtr->begin() + static_cast<ptrdiff_t>(i));
				}
				return true;
			}
		}
		return false;
	});
	std::vector<std::unique_ptr<ExperienceOrb>> xpOrbs;
	float worldItemTickAccum = 0.0f;
	MobManager mobManager;
	gMobManagerPtr = &mobManager;
	int gMobChestOpenId = 0; // equine chest UI currently open (mob id), 0 = none
	float lastLightmapSun = -1.0f;
	bool hasInitialSpawn = false;
	bool isMining = false;
	BlockPos miningPos(0, -1, 0);
	float miningProgress = 0.0f;
	float hazardDamageCooldown = 0.0f;
	currentFrame = static_cast<float>(glfwGetTime());

	auto applyFancyGraphicsMode = [&](bool fancy) {
		Block::DEPRECATEDcallOnGraphicsModeChanged(fancy, false, fancy);
		for (size_t i = 0; i < sizeof(BlockGraphics::mBlocks) / sizeof(BlockGraphics::mBlocks[0]); ++i) {
			if (BlockGraphics::mBlocks[i]) {
				BlockGraphics::mBlocks[i]->onGraphicsModeChanged(fancy, false);
			}
		}
		for (auto& kv : rc) {
			for (int i = 0; i < 8; ++i) {
				if (kv.second[i]) {
					kv.second[i]->setDirty(Tick(0), true);
				}
			}
			needsReRendering2.insert(kv.first);
		}
	};
	applyFancyGraphicsMode(gGuiOptions.fancyGraphics);
	if (const char* fgEnv = std::getenv("MCPE_FORCE_GREEDY")) {
		gGuiOptions.greedyMeshing = (std::atoi(fgEnv) != 0);
	}
	bool lastFancyGraphics = gGuiOptions.fancyGraphics;
	bool lastGreedyMeshing = gGuiOptions.greedyMeshing;
	if (const char* autoWorld = std::getenv("MCPE_AUTOLOAD_WORLD")) {
		if (autoWorld[0] != '\0') {
			std::string wname(autoWorld);
			gGuiContext.activeWorldDir = "worlds/" + wname;
			gGuiContext.activeWorldName = wname;
			gGuiContext.worldOpenRequested = true;
			ScreenFactory::openProgress(&gGuiContext);
		}
	}

	auto saveActiveWorld = [&]() {
		if (gBenchChunksMode) return;
		if (!gGuiContext.hasWorldLoaded) return;
		if (hasInitialSpawn) {
			gGuiContext.hasPlayerTransform = true;
			gGuiContext.playerX = c.mPos.x;
			gGuiContext.playerY = c.mBB.min.y;
			gGuiContext.playerZ = c.mPos.z;
			gGuiContext.playerYaw = c.yaw;
			gGuiContext.playerPitch = c.pitch;
		}
		gGuiContext.selectedHotbarSlot = std::max(0, std::min(8, gGuiHud.selectedSlot));
		gGuiContext.ensureInventoryInitialized();
		gGuiContext.playerDimension = commandContext.dim ? static_cast<int>(commandContext.dim->getId()) : 0;

		WorldMetadata meta;
		captureMetadataFromContext(gGuiContext, meta);
		saveWorldMetadata(gGuiContext.activeWorldDir, meta);

		if (commandContext.level) {
			LevelData& ld = commandContext.level->getLevelData();
			ld.setLevelName(meta.name);
			ld.setSeed(static_cast<RandomSeed>(meta.seed));
			ld.setGameType(meta.isCreative ? GameType::Creative : GameType::Survival);
			ld.setTime(static_cast<int>(gGuiContext.worldTime));
			commandContext.level->getLevelStorage().saveLevelData(ld);
			persistEndDragonFight(commandContext.level);
			persistLocalPlayer(commandContext.level, c.mPlayer.get());

			for (auto& kv : heldChunks) {
				LevelChunk* lc = kv.second;
				if (lc && lc->getState() == ChunkState::Loaded) {
					serializeChunkWorldItems(kv.first, worldItems, *lc, false);
				}
			}
			WorkerPool::drainWorkerPool(WorkerRole::Disk);
			WorkerPool::drainWorkerPool(WorkerRole::MainThread);
			commandContext.level->saveDirtyChunks(true);
			if (commandContext.dim != nullptr) {
				ChunkSource& chunkSrc = commandContext.dim->getChunkSource();
				for (auto& kv : heldChunks) {
					LevelChunk* lc = kv.second;
					if (lc && lc->getState() == ChunkState::Loaded && lc->shouldSave()) {
						chunkSrc.saveLiveChunkSync(*lc);
					}
				}
			}
			commandContext.level->getLevelStorage().flush();
		}
	};

	auto closeActiveWorld = [&]() {
		++worldEpoch;
		WorkerPool::drainWorkerPool(WorkerRole::MainThread);
		WorkerPool::drainWorkerPool(WorkerRole::Streaming);
		for (RenderChunk* orphan : retiredInFlightChunks) {
			delete orphan;
		}
		retiredInFlightChunks.clear();
		inFlightRenderChunks.clear();
		asyncBuilderPool.clear();
		if (commandContext.dim != nullptr && !heldChunks.empty()) {
			ChunkSource& chunkSrc = commandContext.dim->getChunkSource();
			chunkSrc.hintDiscardBatchBegin();
			for (auto& kv : heldChunks) {
				LevelChunk* lc = kv.second;
				if (lc) {
					serializeChunkWorldItems(kv.first, worldItems, *lc, true);
					if (lc->getState() == ChunkState::Loaded && lc->shouldSave()) {
						chunkSrc.saveLiveChunkSync(*lc);
					}
					chunkSrc.releaseChunk(*lc);
				}
			}
			chunkSrc.hintDiscardBatchEnd();
			chunkSrc.waitDiscardFinished();
		}
		heldChunks.clear();
		if (commandContext.level) {
			commandContext.level->saveDirtyChunks(true);
		}
		WorkerPool::drainWorkerPool(WorkerRole::Disk);
		WorkerPool::drainWorkerPool(WorkerRole::MainThread);
		for (auto& kv : rc) {
			for (int i = 0; i < 8; ++i) {
				delete kv.second[i];
				kv.second[i] = nullptr;
			}
		}
		rc.clear();
		for (RenderChunk* pooled : renderChunkPool) {
			delete pooled;
		}
		renderChunkPool.clear();
		needsReRendering.clear();
		needsReRendering2.clear();
		loadedChunkSet.clear();
		litChunks.clear();
		lastUnloadCamChunkPos = ChunkPos(INT_MAX, INT_MAX);
		lastUnloadRenderDist = -1;
		worldItems.clear();
		gTakeItemAnims.clear();
		xpOrbs.clear();
		worldItemTickAccum = 0.0f;
		mobManager.clear();
		if (commandContext.level) persistEndDragonFight(commandContext.level);
		gEndDragonFight.reset();
		mobManager.dragonPreviouslyKilled = false;
		ProjectileTntSystem::clear();
		PaintingSystem::clear();
		MinecartSystem::clear();
		BoatSystem::clear();
		c.ridingMinecartId = 0;
		c.ridingMobId = 0;
		c.ridingBoatId = 0;
		sFallingBlocks.clear();
		gPlayerFireTicks = 0;
		lastLightmapSun = -1.0f;
		isMining = false;
		miningProgress = 0.0f;
		hazardDamageCooldown = 0.0f;
		chunkBuilder.reset();
		c.setWorld(nullptr, nullptr);
		commandContext.dim = nullptr;
		delete commandContext.level;
		commandContext.level = nullptr;
		LevelChunk::trimMemoryPool();
		LevelChunk::SubChunk::trimMemoryPool();
		gGuiContext.hasWorldLoaded = false;
	};

	auto openActiveWorld = [&]() {
		if (gGuiContext.hasWorldLoaded || commandContext.level) {
			saveActiveWorld();
			closeActiveWorld();
		}

		WorldMetadata meta;
		meta.name = gGuiContext.activeWorldName;
		meta.seed = gGuiContext.activeWorldSeed;
		meta.isCreative = gGuiContext.isCreative;
		loadWorldMetadata(gGuiContext.activeWorldDir, meta);
		applyMetadataToContext(meta, gGuiContext);
		gGuiHud.selectedSlot = gGuiContext.selectedHotbarSlot;

		std::string dbPath = getWorldDbPath(gGuiContext.activeWorldDir);
		Level* level = new Level(std::make_unique<DBStorage>(meta.name, dbPath));
		level->getLevelStorage().loadLevelData(level->getLevelData());
		restoreEndDragonFight(level);
		mobManager.dragonPreviouslyKilled = gEndDragonFight.previouslyKilled;
		level->getLevelData().setLevelName(meta.name);
		level->getLevelData().setSeed(static_cast<RandomSeed>(meta.seed));
		level->getLevelData().setGameType(meta.isCreative ? GameType::Creative : GameType::Survival);
		level->getLevelData().setGameDifficulty(static_cast<Difficulty>(gGuiOptions.difficulty));
		level->setTime(static_cast<int>(gGuiContext.worldTime));
		commandContext.level = level;
		DimensionId startDimId = static_cast<DimensionId>(meta.playerDimension);
		if (startDimId != DimensionId::Overworld && startDimId != DimensionId::Nether && startDimId != DimensionId::TheEnd) {
			startDimId = DimensionId::Overworld;
		}
		commandContext.dim = &level->createDimension(startDimId);
		c.setWorld(commandContext.level, commandContext.dim);
		if (c.mPlayer) {
			if (meta.health > 0) {
				const int curOp = enum_cast(AttributeOperands::OPERAND_CURRENT);
				c.mPlayer->serializationSetHealth(static_cast<float>(std::min(20, meta.health)));
				c.mPlayer->getMutableAttribute(Player::HUNGER)->serializationSetValue(
					static_cast<float>(std::max(0, std::min(FoodConstants::MAX_FOOD, meta.hunger))), curOp);
				c.mPlayer->getMutableAttribute(Player::SATURATION)->serializationSetValue(
					std::max(0.0f, std::min(FoodConstants::MAX_SATURATION, meta.saturation)), curOp);
				gGuiContext.health = c.mPlayer->getHealth();
			}
			CompoundTag xpTag;
			xpTag.putInt("PlayerLevel", meta.playerLevel);
			xpTag.putFloat("PlayerLevelProgress", meta.playerLevelProgress);
			c.mPlayer->readAdditionalSaveData(xpTag);
			c.mPlayer->mHasDroppedExperience = false;
			gGuiContext.syncXpFromPlayer();
		}
		restoreLocalPlayer(level, c.mPlayer.get());
		gGuiHud.selectedSlot = gGuiContext.selectedHotbarSlot;
		chunkBuilder = make_unique<RenderChunkBuilder>(commandContext.dim->getChunkSource());
		asyncBuilderPool.clear();
		asyncBuilderPool.reserve(kAsyncBuilderPoolSize);
		for (size_t i = 0; i < kAsyncBuilderPoolSize; ++i) {
			asyncBuilderPool.push_back(make_unique<RenderChunkBuilder>(commandContext.dim->getChunkSource()));
		}

		if (meta.hasPlayerPos) {
			c.setPositionAndLook(meta.playerX, meta.playerY, meta.playerZ, meta.playerYaw, meta.playerPitch);
			hasInitialSpawn = true;
			gGuiContext.respawnRequested = false;
		} else if (meta.hasBedSpawn) {
			c.setPositionAndLook(meta.bedSpawnX + 0.5f,
			                     static_cast<float>(meta.bedSpawnY) + 0.05f,
			                     meta.bedSpawnZ + 0.5f, 0.0, 0.0);
			hasInitialSpawn = false;
			gGuiContext.respawnRequested = true;
		} else {
			c.setPositionAndLook(0.5f, 98.0f, 0.5f, 0.0, 0.0);
			hasInitialSpawn = false;
			gGuiContext.respawnRequested = true;
		}
		gGuiContext.hasWorldLoaded = true;
		gGuiContext.worldOpenRequested = false;
	};

	// MCPE 1.0.2.1 Player::checkBed (0x00ba1ca8) + BedBlock::findStandUpPosition (0x00c66c84):
	// Verify bed still exists (with +/-1 fallback for worlds saved with standPos) and find unobstructed stand spot.
	auto resolveValidBedRespawn = [&](BlockSource& reg, const BlockPos& savedBedPos, BlockPos& outStandPos) -> bool {
		if (!Block::mBed) return false;
		BlockPos bedPos = savedBedPos;
		bool found = (reg.getBlockID(bedPos) == Block::mBed->mID);
		if (!found) {
			for (int oy = -1; oy <= 0 && !found; ++oy) {
				for (int ox = -1; ox <= 1 && !found; ++ox) {
					for (int oz = -1; oz <= 1 && !found; ++oz) {
						BlockPos cand(savedBedPos.x + ox, savedBedPos.y + oy, savedBedPos.z + oz);
						if (reg.getBlockID(cand) == Block::mBed->mID) {
							bedPos = cand;
							found = true;
						}
					}
				}
			}
		}
		if (!found) return false;
		BlockPos headPos = bedPos;
		FullBlock fb = reg.getBlockAndData(bedPos);
		if (!BedBlock::isHeadPiece(fb.data)) {
			int dir = Block::mBed->getBlockState(BlockState::Direction).get<int>(fb.data);
			BlockPos candHead(bedPos.x + BedBlock::HEAD_DIRECTION_OFFSETS[dir][0],
			                  bedPos.y,
			                  bedPos.z + BedBlock::HEAD_DIRECTION_OFFSETS[dir][1]);
			if (reg.getBlockID(candHead) == Block::mBed->mID) {
				headPos = candHead;
			}
		}
		return BedBlock::findStandUpPosition(reg, headPos, 0, outStandPos);
	};

	float dimSwitchLoadElapsed = 0.0f;

	auto switchDimension = [&](DimensionId toDim, bool viaEndPortal, bool forRespawn = false) {
		if (!commandContext.level || !commandContext.dim) return;
		const DimensionId fromId = commandContext.dim->getId();
		if (fromId == toDim) return;

		++worldEpoch;
		WorkerPool::drainWorkerPool(WorkerRole::MainThread);
		WorkerPool::drainWorkerPool(WorkerRole::Streaming);
		for (RenderChunk* orphan : retiredInFlightChunks) delete orphan;
		retiredInFlightChunks.clear();
		inFlightRenderChunks.clear();
		asyncBuilderPool.clear();

		// Save and release outgoing dimension chunks
		{
			ChunkSource& oldSrc = commandContext.dim->getChunkSource();
			oldSrc.hintDiscardBatchBegin();
			for (auto& kv : heldChunks) {
				LevelChunk* lc = kv.second;
				if (lc) {
					serializeChunkWorldItems(kv.first, worldItems, *lc, true);
					if (lc->getState() == ChunkState::Loaded && lc->shouldSave()) {
						oldSrc.saveLiveChunkSync(*lc);
					}
					oldSrc.releaseChunk(*lc);
				}
			}
			oldSrc.hintDiscardBatchEnd();
			oldSrc.waitDiscardFinished();
		}
		heldChunks.clear();
		persistEndDragonFight(commandContext.level);
		commandContext.level->saveDirtyChunks(true);
		WorkerPool::drainWorkerPool(WorkerRole::Disk);
		WorkerPool::drainWorkerPool(WorkerRole::MainThread);

		for (auto& kv : rc) {
			for (int i = 0; i < 8; ++i) {
				delete kv.second[i];
				kv.second[i] = nullptr;
			}
		}
		rc.clear();
		for (RenderChunk* pooled : renderChunkPool) delete pooled;
		renderChunkPool.clear();
		needsReRendering.clear();
		needsReRendering2.clear();
		loadedChunkSet.clear();
		litChunks.clear();
		lastUnloadCamChunkPos = ChunkPos(INT_MAX, INT_MAX);
		lastUnloadRenderDist = -1;
		worldItems.clear();
		gTakeItemAnims.clear();
		xpOrbs.clear();
		mobManager.clear();
		PaintingSystem::clear();
		MinecartSystem::clear();
		BoatSystem::clear();
		c.ridingMinecartId = 0;
		c.ridingMobId = 0;
		c.ridingBoatId = 0;
		sFallingBlocks.clear();
		ProjectileTntSystem::clear();
		lastLightmapSun = -1.0f;

		Dimension* toDimPtr = &commandContext.level->createDimension(toDim);
		commandContext.dim = toDimPtr;
		gGuiContext.playerDimension = static_cast<int>(toDim);

		Vec3 destPos(c.mCurrPos.x, c.mBB.min.y, c.mCurrPos.z);
		if (forRespawn && toDim == DimensionId::Overworld) {
			if (gGuiContext.hasBedSpawn) {
				destPos = Vec3(gGuiContext.bedSpawnX + 0.5f, static_cast<float>(gGuiContext.bedSpawnY) + 0.05f, gGuiContext.bedSpawnZ + 0.5f);
			} else {
				const BlockPos& sp = commandContext.level->getSharedSpawnPos();
				destPos = Vec3(sp.x + 0.5f, static_cast<float>(sp.y) + 0.05f, sp.z + 0.5f);
			}
		} else if (viaEndPortal && toDim == DimensionId::TheEnd) {
			destPos = Vec3(100.5f, 49.05f, 0.5f);
		} else if (viaEndPortal && toDim == DimensionId::Overworld) {
			if (gGuiContext.hasBedSpawn) {
				destPos = Vec3(gGuiContext.bedSpawnX + 0.5f, static_cast<float>(gGuiContext.bedSpawnY) + 0.05f, gGuiContext.bedSpawnZ + 0.5f);
			} else {
				const BlockPos& sp = commandContext.level->getSharedSpawnPos();
				destPos = Vec3(sp.x + 0.5f, static_cast<float>(sp.y) + 0.05f, sp.z + 0.5f);
			}
		} else {
			destPos = toDimPtr->translatePosAcrossDimension(destPos, fromId);
			constexpr float kLimit = 29999872.0f;
			destPos.x = std::clamp(destPos.x, -kLimit, kLimit);
			destPos.z = std::clamp(destPos.z, -kLimit, kLimit);
		}

		c.setDimension(toDimPtr);
		chunkBuilder = make_unique<RenderChunkBuilder>(toDimPtr->getChunkSource());
		asyncBuilderPool.reserve(kAsyncBuilderPoolSize);
		for (size_t i = 0; i < kAsyncBuilderPoolSize; ++i) {
			asyncBuilderPool.push_back(make_unique<RenderChunkBuilder>(toDimPtr->getChunkSource()));
		}

		// Synchronously acquire 5x5 chunks around target so portal search/creation has loaded terrain
		ChunkSource& newSrc = toDimPtr->getChunkSource();
		BlockSource& newReg = toDimPtr->getBlockSourceDEPRECATEDUSEPLAYERREGIONINSTEAD();
		const int tcx = Math::floor(destPos.x) >> 4;
		const int tcz = Math::floor(destPos.z) >> 4;
		for (int dx = -2; dx <= 2; ++dx) {
			for (int dz = -2; dz <= 2; ++dz) {
				acquireHeldChunk(newSrc, ChunkPos(tcx + dx, tcz + dz));
			}
		}
		WorkerPool::drainWorkerPool(WorkerRole::Disk);
		WorkerPool::drainWorkerPool(WorkerRole::Streaming);
		WorkerPool::drainWorkerPool(WorkerRole::MainThread);

		BlockPos targetBp(Math::floor(destPos.x), Math::floor(destPos.y), Math::floor(destPos.z));
		BlockPos exitBp = targetBp;
		if (forRespawn && toDim == DimensionId::Overworld) {
			BlockPos standPos;
			bool validBed = false;
			if (gGuiContext.hasBedSpawn) {
				validBed = resolveValidBedRespawn(newReg, BlockPos(gGuiContext.bedSpawnX, gGuiContext.bedSpawnY, gGuiContext.bedSpawnZ), standPos);
				if (validBed) {
					exitBp = standPos;
				} else {
					gGuiContext.hasBedSpawn = false;
					gGuiContext.statusBannerText = "Your home bed was missing or obstructed";
					gGuiContext.statusBannerTimer = 3.5f;
					gGuiContext.addChatMessage("Your home bed was missing or obstructed");
				}
			}
			if (!validBed) {
				const BlockPos sp = commandContext.level->getSharedSpawnPos();
				const int spCx = sp.x >> 4;
				const int spCz = sp.z >> 4;
				for (int dx = -2; dx <= 2; ++dx) {
					for (int dz = -2; dz <= 2; ++dz) {
						acquireHeldChunk(newSrc, ChunkPos(spCx + dx, spCz + dz));
					}
				}
				WorkerPool::drainWorkerPool(WorkerRole::Disk);
				WorkerPool::drainWorkerPool(WorkerRole::Streaming);
				WorkerPool::drainWorkerPool(WorkerRole::MainThread);
				Height topY = newReg.getAboveTopSolidBlock(sp.x, sp.z, true, false);
				int dimMaxY = static_cast<int>(toDimPtr->getHeight());
				if (topY < 1 || topY >= dimMaxY - 2) topY = 80;
				exitBp = BlockPos(sp.x, static_cast<int>(topY), sp.z);
			}
		} else if (viaEndPortal && toDim == DimensionId::TheEnd) {
			PortalForcer::getInstance().createEndSpawnPlatform(newReg, exitBp);
		} else if (!viaEndPortal) {
			if (!PortalForcer::getInstance().findPortal(newReg, toDim, targetBp, PortalForcer::PORTAL_SEARCH_RADIUS, exitBp)) {
				PortalForcer::getInstance().createPortal(newReg, targetBp, toDim, exitBp);
			}
		} else if (viaEndPortal && toDim == DimensionId::Overworld) {
			BlockPos standPos;
			bool validBed = false;
			if (gGuiContext.hasBedSpawn) {
				validBed = resolveValidBedRespawn(newReg, BlockPos(gGuiContext.bedSpawnX, gGuiContext.bedSpawnY, gGuiContext.bedSpawnZ), standPos);
				if (validBed) {
					exitBp = standPos;
				} else {
					gGuiContext.hasBedSpawn = false;
					gGuiContext.statusBannerText = "Your home bed was missing or obstructed";
					gGuiContext.statusBannerTimer = 3.5f;
					gGuiContext.addChatMessage("Your home bed was missing or obstructed");
				}
			}
			if (!validBed) {
				const BlockPos sp = commandContext.level->getSharedSpawnPos();
				const int spCx = sp.x >> 4;
				const int spCz = sp.z >> 4;
				for (int dx = -2; dx <= 2; ++dx) {
					for (int dz = -2; dz <= 2; ++dz) {
						acquireHeldChunk(newSrc, ChunkPos(spCx + dx, spCz + dz));
					}
				}
				WorkerPool::drainWorkerPool(WorkerRole::Disk);
				WorkerPool::drainWorkerPool(WorkerRole::Streaming);
				WorkerPool::drainWorkerPool(WorkerRole::MainThread);
				Height topY = newReg.getAboveTopSolidBlock(sp.x, sp.z, true, false);
				int dimMaxY = static_cast<int>(toDimPtr->getHeight());
				if (topY < 1 || topY >= dimMaxY - 2) topY = 80;
				exitBp = BlockPos(sp.x, static_cast<int>(topY), sp.z);
			}
		}

		c.setPositionAndLook(exitBp.x + 0.5f, static_cast<float>(exitBp.y) + 0.05f, exitBp.z + 0.5f, c.yaw, 0.0);
		c.mPortalCooldown = 20;
		c.mInsidePortalTime = 0;
		saveActiveWorld();
		gGuiContext.loadingChunks = true;
		gGuiContext.loadingProgress = 0.0f;
		dimSwitchLoadElapsed = 0.0f;
		if (!forRespawn) {
			SoundEngine::playEvent("portal.portal", c.mCurrPos.x, c.mCurrPos.y, c.mCurrPos.z, 0.9f, 1.0f);
		}
	};

	auto tryUseEndGateway = [&](BlockSource& reg, const BlockPos& gwPos) -> bool {
		if (!commandContext.dim || !Block::mEndGateway || reg.getBlockID(gwPos) != Block::mEndGateway->mID) {
			return false;
		}
		auto* gw = dynamic_cast<EndGatewayBlockEntity*>(reg.getBlockEntity(gwPos));
		if (gw && gw->isCoolingDown()) {
			return false;
		}

		BlockPos dest = BlockPos::ZERO;
		bool exact = false;
		if (gw && gw->getExitPosition() != BlockPos::ZERO) {
			const BlockPos ep = gw->getExitPosition();
			const bool isReturnToMain = (ep.x * ep.x + ep.z * ep.z < 64 * 64);
			dest = ep;
			exact = isReturnToMain;
		} else {
			const int dist2 = gwPos.x * gwPos.x + gwPos.z * gwPos.z;
			if (dist2 < 256 * 256) {
				float dx = static_cast<float>(gwPos.x);
				float dz = static_cast<float>(gwPos.z);
				float len = std::sqrt(dx * dx + dz * dz);
				if (len < 1.0f) { dx = 1.0f; dz = 0.0f; len = 1.0f; }
				dest = BlockPos(static_cast<int>(std::round((dx / len) * 1024.0f)), 75,
				                static_cast<int>(std::round((dz / len) * 1024.0f)));
				exact = false;
			} else {
				dest = BlockPos(0, gEndDragonFight.podiumPos.y + 2, 0);
				exact = true;
			}
		}

		ChunkSource& chunkSrc = commandContext.dim->getChunkSource();
		const ChunkPos dcp(dest.x >> 4, dest.z >> 4);
		for (int dx = -1; dx <= 1; ++dx) {
			for (int dz = -1; dz <= 1; ++dz) {
				acquireHeldChunk(chunkSrc, ChunkPos(dcp.x + dx, dcp.z + dz));
			}
		}
		WorkerPool::drainWorkerPool(WorkerRole::Disk);
		WorkerPool::drainWorkerPool(WorkerRole::Streaming);
		WorkerPool::drainWorkerPool(WorkerRole::MainThread);

		BlockPos safePos = dest;
		if (exact) {
			int startY = std::clamp(dest.y, 60, 120);
			int foundY = startY;
			for (int y = startY; y <= 120; ++y) {
				if (reg.isEmptyBlock(BlockPos(dest.x, y, dest.z)) &&
				    reg.isEmptyBlock(BlockPos(dest.x, y + 1, dest.z))) {
					foundY = y;
					break;
				}
			}
			safePos = BlockPos(dest.x, foundY, dest.z);
		} else {
			int bestY = -1;
			BlockPos bestCol = dest;
			for (int r = 0; r <= 16 && bestY < 0; ++r) {
				for (int ox = -r; ox <= r; ++ox) {
					for (int oz = -r; oz <= r; ++oz) {
						if (std::abs(ox) != r && std::abs(oz) != r) continue;
						const int sx = dest.x + ox;
						const int sz = dest.z + oz;
						for (int y = 120; y >= 20; --y) {
							const BlockID bid = reg.getBlockID(BlockPos(sx, y, sz));
							if (bid != 0 && (!Block::mBedrock || bid != Block::mBedrock->mID) &&
							    reg.isEmptyBlock(BlockPos(sx, y + 1, sz)) &&
							    reg.isEmptyBlock(BlockPos(sx, y + 2, sz))) {
								if (y > bestY) {
									bestY = y;
									bestCol = BlockPos(sx, y + 1, sz);
								}
								break;
							}
						}
					}
				}
			}

			if (bestY >= 0) {
				safePos = bestCol;
			} else {
				if (Block::mEndStone) {
					for (int px = -2; px <= 2; ++px) {
						for (int pz = -2; pz <= 2; ++pz) {
							reg.setBlockAndData(BlockPos(dest.x + px, 64, dest.z + pz), FullBlock(Block::mEndStone->mID, 0), Block::UPDATE_ALL);
							for (int py = 65; py <= 68; ++py) {
								reg.setBlockAndData(BlockPos(dest.x + px, py, dest.z + pz), FullBlock::AIR, Block::UPDATE_ALL);
							}
						}
					}
				}
				safePos = BlockPos(dest.x, 65, dest.z);
			}

			bool hasReturnGateway = false;
			for (int rx = -8; rx <= 8 && !hasReturnGateway; ++rx) {
				for (int ry = -4; ry <= 8 && !hasReturnGateway; ++ry) {
					for (int rz = -8; rz <= 8 && !hasReturnGateway; ++rz) {
						if (reg.getBlockID(BlockPos(safePos.x + rx, safePos.y + ry, safePos.z + rz)) == Block::mEndGateway->mID) {
							hasReturnGateway = true;
						}
					}
				}
			}
			if (!hasReturnGateway && Block::mBedrock) {
				const BlockPos retPos(safePos.x + 2, safePos.y + 4, safePos.z);
				acquireHeldChunk(chunkSrc, ChunkPos(retPos.x >> 4, retPos.z >> 4));
				WorkerPool::drainWorkerPool(WorkerRole::Disk);
				WorkerPool::drainWorkerPool(WorkerRole::Streaming);
				WorkerPool::drainWorkerPool(WorkerRole::MainThread);
				for (int ox = -1; ox <= 1; ++ox) {
					for (int oz = -1; oz <= 1; ++oz) {
						for (int oy = -2; oy <= 2; ++oy) {
							const BlockPos bp(retPos.x + ox, retPos.y + oy, retPos.z + oz);
							const bool edge = (std::abs(ox) == 1 && std::abs(oz) == 1);
							if (oy == -2 || oy == 2) {
								if (std::abs(ox) + std::abs(oz) <= 1) {
									reg.setBlockAndData(bp, FullBlock(Block::mBedrock->mID, 0), Block::UPDATE_ALL);
								}
							} else if (oy == -1 || oy == 1) {
								if (edge || (ox == 0 && oz == 0)) {
									reg.setBlockAndData(bp, FullBlock(Block::mBedrock->mID, 0), Block::UPDATE_ALL);
								} else {
									reg.setBlockAndData(bp, FullBlock::AIR, Block::UPDATE_ALL);
								}
							} else if (ox == 0 && oz == 0) {
								reg.setBlockAndData(bp, FullBlock(Block::mEndGateway->mID, 0), Block::UPDATE_ALL);
								if (auto* retGw = dynamic_cast<EndGatewayBlockEntity*>(reg.getBlockEntity(bp))) {
									retGw->setExitPosition(BlockPos(0, gEndDragonFight.podiumPos.y + 2, 0), true);
								}
							} else {
								reg.setBlockAndData(bp, FullBlock::AIR, Block::UPDATE_ALL);
							}
						}
					}
				}
				updateLightingAndRebuildChunks(reg, retPos, rc, chunkBuilder, Vec3(safePos.x + 0.5f, safePos.y + 1.6f, safePos.z + 0.5f));
			}
			if (gw) {
				gw->setExitPosition(safePos, true);
			}
		}

		c.teleportTo(safePos.x + 0.5f, static_cast<float>(safePos.y) + c.mHeightOffset + 0.05f, safePos.z + 0.5f);
		c.mFallDistance = 0.0f;
		if (gw) gw->triggerCooldown(reg);
		SoundEngine::playEvent("portal.portal", c.mPos.x, c.mPos.y, c.mPos.z, 0.7f, 1.0f);
		ParticleSystem::spawnPortal(c.mPos.x, c.mPos.y, c.mPos.z, 24);
		updateLightingAndRebuildChunks(reg, safePos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
		return true;
	};



	std::string lastSavedOptions = gGuiOptions.serialize();

	// Benchmark state (--bench-chunks)
	bool benchStarted = false;
	int benchPhase = 0; // 0 = waiting init load, 1..6 = 6 scenarios, 7 = done
	bool benchScenarioSettled = false;
	int benchPrevCamChunkX = INT_MAX;
	int benchInitFrames = 0;
	int benchWalkStep = 0;
	double benchInitWallMs = 0.0;
	std::chrono::high_resolution_clock::time_point benchInitStart{};
	double benchWalkWallMs = 0.0;
	std::chrono::high_resolution_clock::time_point benchWalkStart{};
	float benchStartX = 0.5f, benchStartY = 90.0f, benchStartZ = 0.5f;
	std::vector<double> benchCpuFrameMs;
	std::vector<double> benchWallFrameMs;
	std::vector<double> benchEditFrameMs;
	auto printBenchMetrics = [&](const char* tag, int frames, double wallTotalMs, const std::vector<double>& cpuMs, const std::vector<double>& wallMs) {
		auto& m = ChunkPerfMetrics::instance;
		double avgCpu = cpuMs.empty() ? 0.0 : std::accumulate(cpuMs.begin(), cpuMs.end(), 0.0) / cpuMs.size();
		double avgWall = wallMs.empty() ? 0.0 : std::accumulate(wallMs.begin(), wallMs.end(), 0.0) / wallMs.size();
		double maxCpu = 0.0, p95Cpu = 0.0, p99Cpu = 0.0;
		if (!cpuMs.empty()) {
			std::vector<double> sorted = cpuMs;
			std::sort(sorted.begin(), sorted.end());
			maxCpu = sorted.back();
			p95Cpu = sorted[std::min(sorted.size() - 1, (sorted.size() * 95) / 100)];
			p99Cpu = sorted[std::min(sorted.size() - 1, (sorted.size() * 99) / 100)];
		}
		double maxWall = 0.0, p95Wall = 0.0, p99Wall = 0.0, worst1PctWall = 0.0;
		if (!wallMs.empty()) {
			std::vector<double> sorted = wallMs;
			std::sort(sorted.begin(), sorted.end());
			maxWall = sorted.back();
			p95Wall = sorted[std::min(sorted.size() - 1, (sorted.size() * 95) / 100)];
			p99Wall = sorted[std::min(sorted.size() - 1, (sorted.size() * 99) / 100)];
			size_t nWorst = std::max<size_t>(1, (sorted.size() + 99) / 100);
			double sumWorst = 0.0;
			for (size_t i = sorted.size() - nWorst; i < sorted.size(); ++i) {
				sumWorst += sorted[i];
			}
			worst1PctWall = sumWorst / static_cast<double>(nWorst);
		}
		double avgFpsCpu = (avgCpu > 0.0001) ? (1000.0 / avgCpu) : 0.0;
		double avgFpsWall = (avgWall > 0.0001) ? (1000.0 / avgWall) : 0.0;
		double low1PctFpsP99 = (p99Wall > 0.0001) ? (1000.0 / p99Wall) : 0.0;
		double low1PctFpsAvg = (worst1PctWall > 0.0001) ? (1000.0 / worst1PctWall) : 0.0;
		double avgDrawCalls = (frames > 0) ? (static_cast<double>(m.drawCalls) / frames) : 0.0;
		double avgVerts = (frames > 0) ? (static_cast<double>(m.drawnVertices) / frames) : 0.0;
		double avgTris = (frames > 0) ? (static_cast<double>(m.drawnTriangles) / frames) : 0.0;
		printf("[BENCH_%s] frames=%d wallTotalMs=%.2f cpuAvgMs=%.2f cpuP95Ms=%.2f cpuP99Ms=%.2f cpuMaxMs=%.2f cpuFps=%.1f wallAvgMs=%.2f wallP95Ms=%.2f wallP99Ms=%.2f wallMaxMs=%.2f wallFps=%.1f low1PctFps=%.1f (p99Fps=%.1f) drawCalls=%.1f verts=%.0f tris=%.0f\n",
		       tag, frames, wallTotalMs, avgCpu, p95Cpu, p99Cpu, maxCpu, avgFpsCpu, avgWall, p95Wall, p99Wall, maxWall, avgFpsWall, low1PctFpsAvg, low1PctFpsP99, avgDrawCalls, avgVerts, avgTris);
		printf("[BENCH_%s_PHASES] unloadMs=%.2f loadPhaseMs=%.2f dbIoMs=%.2f lightMs=%.2f meshMs=%.2f (buildMs=%.2f uploadMs=%.2f) faceSortMs=%.2f renderMs=%.2f\n",
		       tag,
		       m.unloadUs.load() / 1000.0,
		       m.loadPhaseUs.load() / 1000.0,
		       m.dbUs.load() / 1000.0,
		       m.lightUs.load() / 1000.0,
		       m.meshUs.load() / 1000.0,
		       m.meshBuildUs.load() / 1000.0,
		       m.meshUploadUs.load() / 1000.0,
		       m.faceSortUs.load() / 1000.0,
		       m.renderUs.load() / 1000.0);
		printf("[BENCH_%s_COUNTS] dbHasKey=%llu dbRead=%llu dbHits=%llu lightCalls=%llu meshRebuilds=%llu emptySkipped=%llu faceSorts=%llu chunkNew=%llu chunkDel=%llu subNew=%llu subDel=%llu poolMalloc=%llu poolFree=%llu glGen=%llu glDel=%llu glPoolHits=%llu\n",
		       tag,
		       (unsigned long long)m.dbHasKeyCalls.load(),
		       (unsigned long long)m.dbReadCalls.load(),
		       (unsigned long long)m.dbChunkReadHits.load(),
		       (unsigned long long)m.lightPropagateCalls.load(),
		       (unsigned long long)m.meshRebuilds.load(),
		       (unsigned long long)m.emptySubChunksSkipped.load(),
		       (unsigned long long)m.faceSorts.load(),
		       (unsigned long long)m.chunkNewCalls.load(),
		       (unsigned long long)m.chunkDeleteCalls.load(),
		       (unsigned long long)m.subChunkNewCalls.load(),
		       (unsigned long long)m.subChunkDeleteCalls.load(),
		       (unsigned long long)m.poolMallocCalls.load(),
		       (unsigned long long)m.poolFreeCalls.load(),
		       (unsigned long long)mce::Mesh::sGlGenCalls,
		       (unsigned long long)mce::Mesh::sGlDeleteCalls,
		       (unsigned long long)mce::Mesh::sGlPoolHits);
		fflush(stdout);
	};

	if (gBenchChunksMode && !benchStarted) {
		benchStarted = true;
		gGuiOptions.fpsLimit = 5; // Unlimited FPS (VSync OFF)
		gGuiOptions.renderDistance = 3; // Far (8 chunks radius)
		gGuiOptions.fancyGraphics = true;
		gGuiOptions.fancySkies = true;
		gGuiOptions.viewBobbing = false;
		if (const char* fgEnv = std::getenv("MCPE_FORCE_GREEDY")) {
			gGuiOptions.greedyMeshing = (std::atoi(fgEnv) != 0);
		}
		lastFancyGraphics = gGuiOptions.fancyGraphics;
		lastGreedyMeshing = gGuiOptions.greedyMeshing;
		applyFancyGraphicsMode(gGuiOptions.fancyGraphics);
		gGuiContext.activeWorldDir = gBenchWorldDir;
		gGuiContext.activeWorldName = "BenchWorld";
		gGuiContext.activeWorldSeed = gBenchWorldSeed;
		gGuiContext.isCreative = true;
		gGuiContext.worldOpenRequested = true;
		ScreenFactory::openProgress(&gGuiContext, "Benchmarking chunks");
		ChunkPerfMetrics::instance.reset();
		mce::Mesh::resetStats();
		benchInitStart = std::chrono::high_resolution_clock::now();
	}

	double lastAutosaveTime = glfwGetTime();
	GameState prevGameState = gGuiContext.state;

	while (!glfwWindowShouldClose(window)) 
	{
		if (gSignalQuitRequested.load(std::memory_order_relaxed)) {
			gGuiContext.shouldQuit = true;
			glfwSetWindowShouldClose(window, GLFW_TRUE);
		}
		auto frameStartTP = std::chrono::high_resolution_clock::now();
		WorkerPool::pumpMainThreadCallbacks(gGuiContext.loadingChunks ? SIZE_MAX : 4);
		SoundEngine::setMasterVolume(gGuiOptions.soundVolume);
		lastFrame = currentFrame;
		currentFrame = glfwGetTime();

		if (gGuiContext.hasWorldLoaded && !gGuiContext.loadingChunks) {
			if (gGuiContext.state == GameState::Paused && prevGameState == GameState::InGame) {
				saveActiveWorld();
				lastAutosaveTime = currentFrame;
			} else if (gGuiContext.state == GameState::InGame && (currentFrame - lastAutosaveTime) >= 30.0) {
				saveActiveWorld();
				lastAutosaveTime = currentFrame;
			}
		} else {
			lastAutosaveTime = currentFrame;
		}
		prevGameState = gGuiContext.state;

		deltaTime = currentFrame - lastFrame;
		gGuiContext.deltaTime = deltaTime;
		static Options::UIMode lastUiMode = gGuiOptions.uiMode;
		static Options::UIProfile1021 lastUiProfile1021 = gGuiOptions.uiProfile1021;
		bool uiModeOrProfileChanged = (gGuiOptions.uiMode != lastUiMode || gGuiOptions.uiProfile1021 != lastUiProfile1021);
		if (gGuiOptions.guiScale != gGuiContext.guiScale || uiModeOrProfileChanged) {
			lastUiMode = gGuiOptions.uiMode;
			lastUiProfile1021 = gGuiOptions.uiProfile1021;
			updateGuiScale();
			if (gGuiContext.currentScreen) {
				if (uiModeOrProfileChanged) {
					ScreenFactory::refreshActiveScreenForUIMode(&gGuiContext);
				} else {
					gGuiContext.currentScreen->init(&gGuiContext, gGuiContext.guiWidth, gGuiContext.guiHeight);
				}
			}
		}
		if (gGuiOptions.fancyGraphics != lastFancyGraphics) {
			lastFancyGraphics = gGuiOptions.fancyGraphics;
			applyFancyGraphicsMode(gGuiOptions.fancyGraphics);
		}
		if (gGuiOptions.greedyMeshing != lastGreedyMeshing) {
			lastGreedyMeshing = gGuiOptions.greedyMeshing;
			for (auto& kv : rc) {
				for (int i = 0; i < 8; ++i) {
					if (kv.second[i]) {
						kv.second[i]->setDirty(Tick(0), true);
					}
				}
				needsReRendering2.insert(kv.first);
			}
		}
		if (gGuiContext.worldSaveAndCloseRequested) {
			saveActiveWorld();
			closeActiveWorld();
			gGuiContext.worldSaveAndCloseRequested = false;
		}
		if (gGuiContext.worldOpenRequested) {
			openActiveWorld();
		}
		if (gGuiContext.shouldQuit) {
			saveActiveWorld();
			closeActiveWorld();
			glfwSetWindowShouldClose(window, true);
			continue;
		}

		float clampedFrameDt = std::min(std::max(deltaTime, 0.0001f), 0.1f);
		if (gGuiContext.hurtFlashTimer > 0.0f) {
			gGuiContext.hurtFlashTimer = std::max(0.0f, gGuiContext.hurtFlashTimer - clampedFrameDt);
		}
		if (gGuiContext.statusBannerTimer > 0.0f) {
			gGuiContext.statusBannerTimer = std::max(0.0f, gGuiContext.statusBannerTimer - clampedFrameDt);
		}

		static bool gManualCursorUnlock = false;
		if (gGuiContext.state != GameState::InGame || gGuiContext.currentScreen != nullptr) {
			gManualCursorUnlock = false;
		}
		auto syncCursorLock = [&]() {
			bool wantLock = (gGuiContext.state == GameState::InGame && gGuiContext.currentScreen == nullptr && !gManualCursorUnlock);
			if (wantLock != gCursorLocked) {
				gCursorLocked = wantLock;
				glfwSetInputMode(window, GLFW_CURSOR, gCursorLocked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
				if (gCursorLocked) {
					double cx = 0.0, cy = 0.0;
					glfwGetCursorPos(window, &cx, &cy);
					glinput.mouseXPos = cx;
					glinput.mouseYPos = cy;
					c.lastX = cx;
					c.lastY = cy;
					c.firstMouse = true;
					c.mIgnoreMouseFrames = 2;
				}
			}
		};

		bool renderWorld = ((gGuiContext.state == GameState::InGame) ||
		                    (gGuiContext.currentScreen && gGuiContext.currentScreen->renderGameBehind())) &&
		                   commandContext.level != nullptr && commandContext.dim != nullptr;

		if (gGuiContext.sleepEnterRequested) {
			gGuiContext.sleepEnterRequested = false;
			gGuiContext.isSleeping = true;
			c.setPositionAndLook(gGuiContext.sleepCamX,
			                     gGuiContext.sleepCamY - c.mHeightOffset,
			                     gGuiContext.sleepCamZ,
			                     gGuiContext.sleepCamYaw,
			                     0.0);
		}
		if (gGuiContext.isSleeping && (!gGuiContext.currentScreen || gGuiContext.sleepCompleteRequested)) {
			gGuiContext.isSleeping = false;
			c.setPositionAndLook(static_cast<float>(gGuiContext.sleepStandX) + 0.5f,
			                     static_cast<float>(gGuiContext.sleepStandY) + 0.1f,
			                     static_cast<float>(gGuiContext.sleepStandZ) + 0.5f,
			                     c.yaw,
			                     0.0);
		}
		if (gGuiContext.sleepCompleteRequested && commandContext.level) {
			gGuiContext.sleepCompleteRequested = false;
			int64_t nextDay = (gGuiContext.worldTime / 24000) + 1;
			gGuiContext.worldTime = nextDay * 24000;
			gGuiContext.worldTimeSubTick = 0.0f;
			commandContext.level->setTime(static_cast<int>(gGuiContext.worldTime));
			gGuiContext.statusBannerText = "Good morning!";
			gGuiContext.statusBannerTimer = 2.0f;
		}

		bool isPausedByScreen = (gGuiContext.currentScreen && gGuiContext.currentScreen->isPauseScreen());
		if (gGuiContext.state == GameState::InGame && !gGuiContext.loadingChunks &&
		    !isPausedByScreen && commandContext.level) {
			gGuiContext.worldTimeSubTick += clampedFrameDt * 20.0f;
			if (gGuiContext.worldTimeSubTick >= 1.0f) {
				int64_t addTicks = static_cast<int64_t>(gGuiContext.worldTimeSubTick);
				gGuiContext.worldTime += addTicks;
				gGuiContext.worldTimeSubTick -= static_cast<float>(addTicks);
				commandContext.level->setTime(static_cast<int>(gGuiContext.worldTime));
			}
		}

		const DimensionId curDimId = commandContext.dim ? commandContext.dim->getId() : DimensionId::Overworld;
		static DimensionId lastLightmapDim = DimensionId::Undefined;
		CelestialInfo skyInfo = computeCelestialInfo(gGuiContext.worldTime, gGuiContext.worldTimeSubTick, curDimId);
		if (renderWorld && curDimId != DimensionId::TheEnd &&
		    mobManager.hasActiveWither(Vec3(c.mPos.x, c.mPos.y, c.mPos.z), 128.0f)) {
			skyInfo.skyColor.r *= 0.42f; skyInfo.skyColor.g *= 0.36f; skyInfo.skyColor.b *= 0.45f;
			skyInfo.fogColor.r *= 0.42f; skyInfo.fogColor.g *= 0.36f; skyInfo.fogColor.b *= 0.45f;
			skyInfo.sunFactor *= 0.65f;
		}
		if (std::abs(skyInfo.sunFactor - lastLightmapSun) > 0.005f || curDimId != lastLightmapDim) {
			updateLightmapTexture(gLightmapTex, skyInfo.sunFactor, curDimId);
			lastLightmapSun = skyInfo.sunFactor;
			lastLightmapDim = curDimId;
		}

		glDepthMask(GL_TRUE);
		if (renderWorld) {
			glClearColor(skyInfo.fogColor.r, skyInfo.fogColor.g, skyInfo.fogColor.b, 1.0f);
		} else {
			glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
		}
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		if ((renderWorld || gGuiContext.loadingChunks) && commandContext.level != nullptr && commandContext.dim != nullptr) {
			if (gGuiContext.state == GameState::InGame && !gGuiContext.loadingChunks &&
			    (!hasInitialSpawn || gGuiContext.respawnRequested)) {
				if (gGuiContext.respawnRequested && commandContext.dim->getId() != DimensionId::Overworld) {
					// MCPE 1.0.2.1 LocalPlayer::respawn (0x0116d5c0): dying in Nether or The End always respawns in Overworld
					switchDimension(DimensionId::Overworld, false, true);
					hasInitialSpawn = true;
					gGuiContext.respawnRequested = false;
					gGuiContext.invulnerableTime = 60;
					c.mHurtTime = 0;
					c.mHurtDuration = 0;
					if (c.mPlayer) c.mPlayer->mHasDroppedExperience = false;
				} else if (gGuiContext.respawnRequested && gGuiContext.hasBedSpawn) {
					ChunkPos bedCp(gGuiContext.bedSpawnX >> 4, gGuiContext.bedSpawnZ >> 4);
					bool bedAreaLoaded = true;
					for (int ox = -1; ox <= 1; ++ox) {
						for (int oz = -1; oz <= 1; ++oz) {
							auto* bChunk = acquireHeldChunk(commandContext.dim->getChunkSource(), ChunkPos(bedCp.x + ox, bedCp.z + oz));
							if (!bChunk || bChunk->getState() != ChunkState::Loaded) bedAreaLoaded = false;
						}
					}
					if (bedAreaLoaded) {
						mobManager.onPlayerDeath(nullptr);
						BlockSource& reg = c.getRegion();
						BlockPos standPos;
						if (resolveValidBedRespawn(reg, BlockPos(gGuiContext.bedSpawnX, gGuiContext.bedSpawnY, gGuiContext.bedSpawnZ), standPos)) {
							c.setPositionAndLook(standPos.x + 0.5f,
							                     static_cast<float>(standPos.y) + 0.05f,
							                     standPos.z + 0.5f, c.yaw, 0.0);
							c.mPortalCooldown = 20;
							hasInitialSpawn = true;
							gGuiContext.respawnRequested = false;
							gGuiContext.invulnerableTime = 60;
							if (c.mPlayer) c.mPlayer->mHasDroppedExperience = false;
						} else {
							gGuiContext.hasBedSpawn = false;
							gGuiContext.statusBannerText = "Your home bed was missing or obstructed";
							gGuiContext.statusBannerTimer = 3.5f;
							gGuiContext.addChatMessage("Your home bed was missing or obstructed");
							const BlockPos sp = commandContext.level->getSharedSpawnPos();
							auto* spawnChunk = acquireHeldChunk(commandContext.dim->getChunkSource(), ChunkPos(sp.x >> 4, sp.z >> 4));
							if (spawnChunk && spawnChunk->getState() == ChunkState::Loaded) {
								c.spawnAt(sp.x, sp.z);
								hasInitialSpawn = true;
								gGuiContext.respawnRequested = false;
								gGuiContext.invulnerableTime = 60;
								if (c.mPlayer) c.mPlayer->mHasDroppedExperience = false;
							}
						}
					}
				} else {
					const BlockPos sp = commandContext.level->getSharedSpawnPos();
					auto* spawnChunk = acquireHeldChunk(commandContext.dim->getChunkSource(), ChunkPos(sp.x >> 4, sp.z >> 4));
					if (spawnChunk && spawnChunk->getState() == ChunkState::Loaded) {
						if (gGuiContext.respawnRequested) {
							mobManager.onPlayerDeath(nullptr);
							gGuiContext.invulnerableTime = 60;
						}
						c.spawnAt(sp.x, sp.z);
						hasInitialSpawn = true;
						gGuiContext.respawnRequested = false;
						if (c.mPlayer) c.mPlayer->mHasDroppedExperience = false;
					}
				}
			}

			auto dropPlayerXpOnDeath = [&]() {
				if (!gGuiContext.isCreative && c.mPlayer && !c.mPlayer->mHasDroppedExperience) {
					int reward = c.mPlayer->getExperienceReward();
					if (reward > 0) {
						Vec3 deathPos(c.mPos.x, c.mBB.min.y + 0.5f, c.mPos.z);
						ExperienceOrb::spawnOrbs(c.getRegion(), deathPos, reward, nullptr);
					}
					c.mPlayer->mHasDroppedExperience = true;
					c.mPlayer->resetPlayerLevel();
					c.mPlayer->mScore = 0;
					gGuiContext.syncXpFromPlayer();
				}
			};

			auto triggerPlayerDeath = [&]() {
				dropPlayerXpOnDeath();
				c.ridingMobId = 0;
				c.ridingMinecartId = 0;
				c.ridingBoatId = 0;
				c.mIsGliding = false;
				c.mFallFlyTicks = 0;
				c.mHeightOffset = 1.62f;
				c.mBB.max.y = c.mBB.min.y + 1.8f;
				c.mInsidePortalTime = 0;
				ProjectileTntSystem::getFishingHook().active = false;
				auto& thrown = ProjectileTntSystem::getThrownProjectiles();
				for (auto& tp : thrown) {
					if (tp.type == ProjectileTntSystem::ThrownType::ShulkerBullet && tp.targetsPlayer) {
						tp.targetsPlayer = false;
					}
				}
				mobManager.onPlayerDeath([&](const ItemInstance& dropItem, const Vec3& dp) {
					Vec3 dvel(0.0f, 2.0f, 0.0f);
					spawnWorldItem(worldItems, dropItem, dp, dvel, 0.5f);
				});
				if (gGuiContext.currentScreen) return;
				SoundEngine::playEntitySound(c.mWasInWater ? "death.in.water" : "death", "player",
				                             c.mPos.x, c.mPos.y, c.mPos.z);
				if (!gGuiContext.isCreative) {
					static Random deathDropRng;
					Vec3 deathPos(c.mPos.x, c.mBB.min.y + 0.5f, c.mPos.z);
					auto dropOnDeath = [&](ItemInstance& slot) {
						if (slot.isNull() || slot.getStackSize() <= 0) return;
						Vec3 vel((deathDropRng.nextFloat() - 0.5f) * 4.5f,
						         2.8f + deathDropRng.nextFloat() * 1.5f,
						         (deathDropRng.nextFloat() - 0.5f) * 4.5f);
						spawnWorldItem(worldItems, slot, deathPos, vel, 0.5f);
						slot.setNull();
					};
					for (auto& s : gGuiContext.inventorySlots) dropOnDeath(s);
					for (auto& a : gGuiContext.armorSlots) dropOnDeath(a);
				}
				ScreenFactory::openDeath(&gGuiContext);
				saveActiveWorld();
			};

			auto damagePlayer = [&](int rawDmg, const Vec3& knockDir,
			                        EntityDamageCause cause = EntityDamageCause::Override,
			                        bool isMobSource = false) {
				const int curHealth = c.mPlayer ? c.mPlayer->getHealth() : gGuiContext.health;
				if (gGuiContext.isCreative || curHealth <= 0) return;
				bool wasInIframes = (gGuiContext.invulnerableTime > 10);
				int dealt = gGuiContext.applyDamage(rawDmg, false, cause, isMobSource, gGuiOptions.difficulty);
				if (dealt > 0 && !wasInIframes) {
					SoundEngine::playEntitySound(c.mWasInWater ? "hurt.in.water" : "hurt", "player",
					                             c.mPos.x, c.mPos.y, c.mPos.z);
					c.mHurtTime = 10;
					c.mHurtDuration = 10;
					float kLen = std::sqrt(knockDir.x * knockDir.x + knockDir.z * knockDir.z);
					if (kLen > 0.0001f) {
						// Exact MCPE 1.0.2.1 Mob::knockback (0x00b81851): c.mPosDelta is in blocks/tick
						// knockDir is toward player (posX - attackerX), so +0.4f along knockDir/kLen
						c.mPosDelta.x = (c.mPosDelta.x * 0.5f) + (knockDir.x / kLen) * 0.4f;
						c.mPosDelta.y = std::min(0.4f, (c.mPosDelta.y * 0.5f) + 0.4f);
						c.mPosDelta.z = (c.mPosDelta.z * 0.5f) + (knockDir.z / kLen) * 0.4f;
						c.mHurtDir = (std::atan2(-knockDir.z, -knockDir.x) * (180.0f / 3.14159265f)) - static_cast<float>(c.yaw);
					} else {
						c.mHurtDir = static_cast<float>((std::rand() % 2) * 180);
					}
					if (knockDir.y > 0.0001f) {
						c.mPosDelta.y += knockDir.y;
					}
				}
				if (gGuiContext.health <= 0) {
					triggerPlayerDeath();
				}
			};

			// Drain drops created outside inventory UI (exact MCPE 1.0.2.1 Entity::drop)
			if (!gGuiContext.pendingWorldDrops.empty()) {
				static Random uiDropRng;
				for (const auto& dropItem : gGuiContext.pendingWorldDrops) {
					const float randAng = uiDropRng.nextFloat() * 6.2831853f;
					const float randMag = uiDropRng.nextFloat() * 0.02f;
					Vec3 spawnPos(c.mPos.x + c.cameraFront.x * 0.15f,
					              c.mPos.y - 0.2f,
					              c.mPos.z + c.cameraFront.z * 0.15f);
					Vec3 velTick(c.cameraFront.x * 0.3f + std::cos(randAng) * randMag + c.mPosDelta.x,
					             c.cameraFront.y * 0.3f + c.mPosDelta.y,
					             c.cameraFront.z * 0.3f + std::sin(randAng) * randMag + c.mPosDelta.z);
					spawnWorldItem(worldItems, dropItem, spawnPos, velTick * 20.0f, 2.0f);
					SoundEngine::playIndividualEvent("drop.slot", c.mPos.x, c.mPos.y, c.mPos.z, 1.0f, 1.0f, true);
				}
				gGuiContext.pendingWorldDrops.clear();
			}

			HitResult targetHit;
			bool hasTargetHit = false;
			bool mobInFront = false;
			static std::vector<BlockPos> sWorldTickChangedBlocks;
			struct WorldTickBlockListener : public BlockSourceListener {
				void onBlockChanged(BlockSource& source, const BlockPos& pos, FullBlock block, FullBlock oldBlock, int updateFlags, Entity* changer) override {
					if (!gGuiContext.loadingChunks && (updateFlags & Block::UPDATE_CLIENTS)) {
						sWorldTickChangedBlocks.push_back(pos);
					}
				}
			};
			static WorldTickBlockListener sWorldTickListener;
			static BlockSource* sListenerRegion = nullptr;
			auto ensureWorldBlockListener = [&](BlockSource& reg) {
				if (sListenerRegion != &reg) {
					sListenerRegion = &reg;
					sListenerRegion->addListener(sWorldTickListener);
				}
			};
			auto flushWorldChangedBlocks = [&](BlockSource& reg) {
				if (sWorldTickChangedBlocks.empty()) return;
				std::vector<ChunkPos> rebuiltChunks;
				for (const BlockPos& bp : sWorldTickChangedBlocks) {
					ChunkPos cp(bp.x >> 4, bp.z >> 4);
					bool already = false;
					for (const ChunkPos& r : rebuiltChunks) {
						if (r == cp) { already = true; break; }
					}
					if (!already) {
						rebuiltChunks.push_back(cp);
						updateLightingAndRebuildChunks(reg, bp, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
					}
				}
				sWorldTickChangedBlocks.clear();
			};
			// Unified MCPE 1.0.2.1 Explosion::explode + Explosion::finalizeExplosion:
			// 16x16x16 raycast with block blast resistance (water absorbs block damage for TNT cannons),
			// entity/TNT push with seenPercent BEFORE block destruction, chain-ignition of Block::mTNT
			// with short random fuse (10..29 ticks), and chain-detonation of nearby End Crystals.
			auto performExplosion = [&](BlockSource& reg,
			                            const Vec3& initPos,
			                            float initRadius,
			                            float initSrcRadius,
			                            bool initBreaksBlocks,
			                            bool initCreatesFire,
			                            EntityDamageCause initDmgCause,
			                            int initIgnoreTntIdx = -1,
			                            std::vector<ProjectileTntSystem::PrimedTntEntity>* outChainTnts = nullptr) {
				struct PendingExp {
					Vec3 pos;
					float radius;
					float srcRadius;
					bool breaksBlocks;
					bool createsFire;
					EntityDamageCause dmgCause;
					int ignoreTntIdx;
				};
				static Random sExpRng;
				std::vector<PendingExp> expQueue;
				expQueue.push_back({ initPos, initRadius, initSrcRadius, initBreaksBlocks, initCreatesFire, initDmgCause, initIgnoreTntIdx });
				constexpr size_t kMaxChainExplosions = 16;
				const int dimH = static_cast<int>(reg.getDimension().getHeight());

				for (size_t qi = 0; qi < expQueue.size() && qi < kMaxChainExplosions; ++qi) {
					const PendingExp cur = expQueue[qi];
					if (cur.radius <= 0.0f) continue;

					// 1. Collect affected blocks via MCPE 16x16x16 cube-surface raycast with blast resistance
					std::vector<BlockPos> affectedBlocks;
					if (cur.breaksBlocks) {
						std::unordered_set<uint64_t> seenKeys;
						seenKeys.reserve(256);
						for (int xi = 0; xi < 16; ++xi) {
							for (int yi = 0; yi < 16; ++yi) {
								for (int zi = 0; zi < 16; ++zi) {
									if (xi != 0 && xi != 15 && yi != 0 && yi != 15 && zi != 0 && zi != 15) continue;
									float dx = (static_cast<float>(xi) / 15.0f) * 2.0f - 1.0f;
									float dy = (static_cast<float>(yi) / 15.0f) * 2.0f - 1.0f;
									float dz = (static_cast<float>(zi) / 15.0f) * 2.0f - 1.0f;
									float len = std::sqrt(dx * dx + dy * dy + dz * dz);
									if (len < 1e-6f) continue;
									dx /= len; dy /= len; dz /= len;
									float power = cur.radius * (0.7f + sExpRng.nextFloat() * 0.6f);
									float rx = cur.pos.x;
									float ry = cur.pos.y;
									float rz = cur.pos.z;
									while (power > 0.0f) {
										BlockPos bp(Math::floor(rx), Math::floor(ry), Math::floor(rz));
										if (bp.y <= 0 || bp.y >= dimH - 1) break;
										BlockID bid = reg.getBlockID(bp);
										if (bid != 0) {
											const Block* blk = Block::mBlocks[bid];
											float resist = blk ? blk->getExplosionResistance() : 0.0f;
											power -= (resist / 5.0f + 0.3f) * 0.3f;
										}
										if (power > 0.0f && bid != 0) {
											uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(bp.x) & 0xFFFFFFu) << 40) |
											               (static_cast<uint64_t>(static_cast<uint32_t>(bp.z) & 0xFFFFFFu) << 16) |
											               static_cast<uint64_t>(static_cast<uint32_t>(bp.y) & 0xFFFFu);
											if (seenKeys.insert(key).second) {
												affectedBlocks.push_back(bp);
											}
										}
										rx += dx * 0.3f;
										ry += dy * 0.3f;
										rz += dz * 0.3f;
										power -= 0.225f;
									}
								}
							}
						}
					}

					// 2. Apply entity/TNT/player damage & knockback BEFORE destroying blocks so seenPercent is accurate
					// Destroy dropped world items within 2.0 * radius (except Nether Star, non-explodable in 1.0.2.1)
					{
						const float itemMaxDist = 2.0f * cur.radius;
						const float itemMaxDistSq = itemMaxDist * itemMaxDist;
						for (size_t wi = 0; wi < worldItems.size(); ) {
							const WorldItemEntity& wItem = worldItems[wi];
							if (Item::mNetherStar && wItem.item.getItem() == Item::mNetherStar) {
								++wi;
								continue;
							}
							if ((wItem.pos - cur.pos).lengthSquared() <= itemMaxDistSq) {
								AABB itemBB(wItem.pos.x - 0.125f, wItem.pos.y - 0.125f, wItem.pos.z - 0.125f,
								            wItem.pos.x + 0.125f, wItem.pos.y + 0.125f, wItem.pos.z + 0.125f);
								if (MobManager::calcExplosionSeenPercent(reg, cur.pos, itemBB) > 0.0f) {
									worldItems[wi] = std::move(worldItems.back());
									worldItems.pop_back();
									continue;
								}
							}
							++wi;
						}
					}

					mobManager.applyExplosionDamage(
						cur.pos, cur.radius, cur.srcRadius, reg,
						[&](const ItemInstance& dropItem, const Vec3& dropPos) {
							Vec3 dvel((sExpRng.nextFloat() - 0.5f) * 2.4f, 3.0f, (sExpRng.nextFloat() - 0.5f) * 2.4f);
							spawnWorldItem(worldItems, dropItem, dropPos, dvel, 0.25f);
						}, -1);

					ProjectileTntSystem::pushTntsFromExplosion(
						cur.pos, cur.radius, cur.srcRadius, cur.ignoreTntIdx,
						[&](const AABB& bb) { return MobManager::calcExplosionSeenPercent(reg, cur.pos, bb); });

					{
						constexpr float playerRadius = 0.9f;
						float pdx = c.mPos.x - cur.pos.x;
						float pdy = c.mBB.min.y - cur.pos.y;
						float pdz = c.mPos.z - cur.pos.z;
						float pdist = std::sqrt(pdx * pdx + pdy * pdy + pdz * pdz);
						float distAdj = std::max(0.0f, pdist - playerRadius - cur.srcRadius);
						float distRatio = distAdj / (2.0f * cur.radius);
						if (distRatio <= 1.0f) {
							float seenPercent = MobManager::calcExplosionSeenPercent(reg, cur.pos, c.mBB);
							float impact = (1.0f - distRatio) * seenPercent;
							if (impact > 0.0f) {
								int dmg = static_cast<int>((impact * impact + impact) * (8.0f * cur.radius) + 1.0f);
								damagePlayer(dmg, Vec3(pdx, 0.0f, pdz), cur.dmgCause, false);
							}
						}
					}

					// Chain-detonate nearby End Crystals within blast reach
					{
						auto& crystals = ProjectileTntSystem::getEndCrystals();
						float chainRadSq = (cur.radius * 2.0f) * (cur.radius * 2.0f);
						for (size_t ci = 0; ci < crystals.size(); ) {
							Vec3 cpos(crystals[ci].x, crystals[ci].y + 0.5f, crystals[ci].z);
							if ((cpos - cur.pos).lengthSquared() <= chainRadSq) {
								AABB cbb(cpos.x - 0.9f, cpos.y - 0.5f, cpos.z - 0.9f, cpos.x + 0.9f, cpos.y + 1.5f, cpos.z + 0.9f);
								if (MobManager::calcExplosionSeenPercent(reg, cur.pos, cbb) > 0.0f) {
									crystals[ci] = crystals.back();
									crystals.pop_back();
									mobManager.onCrystalExploded(cpos, [&](const ItemInstance& dropItem, const Vec3& dp) {
										spawnWorldItem(worldItems, dropItem, dp, Vec3::ZERO, 0.25f);
									});
									if (expQueue.size() < kMaxChainExplosions) {
										expQueue.push_back({ cpos, 6.0f, 0.5f, true, false, EntityDamageCause::EntityExplosion, -1 });
									}
									continue;
								}
							}
							++ci;
						}
					}

					// 3. Sound & explosion particles
					SoundEngine::playIndividualEvent("explode", cur.pos.x, cur.pos.y, cur.pos.z);
					ParticleSystem::spawnExplosion(cur.pos.x, cur.pos.y, cur.pos.z, cur.radius, &reg);

					// 4. Destroy affected blocks & chain-ignite Block::mTNT (TntBlock::onExploded "from_explosion")
					const float dropChance = 1.0f / std::max(1.0f, cur.radius);
					for (const BlockPos& bp : affectedBlocks) {
						FullBlock fb = reg.getBlockAndData(bp);
						if (fb.id == 0) continue;
						const Block* blk = Block::mBlocks[fb.id];
						if (!blk || blk->getMaterial().isLiquid() || blk->getExplosionResistance() >= 6000.0f) continue;
						if (Block::mTNT && blk == Block::mTNT) {
							if (reg.removeBlock(bp)) {
								float chainFuse = static_cast<float>(10 + sExpRng.nextInt(20)) * 0.05f;
								auto primed = ProjectileTntSystem::makePrimedTnt(
									bp.x + 0.5f, static_cast<float>(bp.y), bp.z + 0.5f, chainFuse);
								if (outChainTnts) {
									outChainTnts->push_back(primed);
								} else {
									ProjectileTntSystem::getTnts().push_back(primed);
								}
							}
							continue;
						}
						if (reg.removeBlock(bp) && !gGuiContext.isCreative && sExpRng.nextFloat() < dropChance) {
							int dropId = blk->getResource(sExpRng, fb.data, 0);
							if (dropId > 0) {
								spawnWorldItem(worldItems, ItemInstance(dropId, 1, 0),
								               Vec3(bp.x + 0.5f, bp.y + 0.5f, bp.z + 0.5f),
								               Vec3((sExpRng.nextFloat() - 0.5f) * 3.0f, 3.5f, (sExpRng.nextFloat() - 0.5f) * 3.0f), 0.35f);
							}
						}
					}

					if (cur.createsFire && Block::mFire) {
						for (const BlockPos& bp : affectedBlocks) {
							if (reg.getBlockID(bp) == BlockID::AIR && reg.isSolidBlockingBlock(bp.below()) && sExpRng.nextInt(3) == 0) {
								reg.setBlockAndData(bp, FullBlock(Block::mFire->mID, 0), Block::UPDATE_ALL);
							}
						}
					}

					if (!affectedBlocks.empty() || cur.createsFire) {
						updateLightingAndRebuildChunks(
							reg, BlockPos(Math::floor(cur.pos.x), Math::floor(cur.pos.y), Math::floor(cur.pos.z)),
							rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
					}
				}
			};
			syncCursorLock();
			if (gGuiContext.state == GameState::InGame && !isPausedByScreen) {
				ensureWorldBlockListener(c.getRegion());
				c.UpdateCam(deltaTime);
				if (c.mPendingFlyWallDamage > 0) {
					damagePlayer(c.mPendingFlyWallDamage, Vec3::ZERO, EntityDamageCause::FlyIntoWall, false);
					c.mPendingFlyWallDamage = 0;
				}
				if (c.mPendingDimSwitch && !gGuiContext.loadingChunks) {
					c.mPendingDimSwitch = false;
					switchDimension(c.mPendingTargetDim, c.mPendingViaEndPortal);
				}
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

				float survDt = std::min(std::max(deltaTime, 0.0001f), 0.1f);
				if (hazardDamageCooldown > 0.0f) hazardDamageCooldown = std::max(0.0f, hazardDamageCooldown - survDt);

				const int playerHealth = c.mPlayer ? c.mPlayer->getHealth() : gGuiContext.health;
				if (!gGuiContext.isCreative && playerHealth > 0) {
					{
						BlockSource& region = c.getRegion();
						int fx = Math::floor(c.mPos.x);
						int fy0 = Math::floor(c.mBB.min.y + 0.1f);
						int fy1 = Math::floor(c.mBB.min.y + 1.0f);
						int fz = Math::floor(c.mPos.z);
						int hazDmg = 0;
						EntityDamageCause hazCause = EntityDamageCause::Contact;
						bool touchingFire = false;
						bool touchingLava = false;
						bool touchingWater = false;
						for (int fy = fy0; fy <= fy1; ++fy) {
							for (int ox = -1; ox <= 1; ++ox) {
								for (int oz = -1; oz <= 1; ++oz) {
									BlockPos bp(fx + ox, fy, fz + oz);
									BlockID bid = region.getBlockID(bp);
									const Block* b = bid > 0 ? Block::mBlocks[bid] : nullptr;
									if (!b) continue;
									AABB blkBB(static_cast<float>(bp.x), static_cast<float>(bp.y), static_cast<float>(bp.z),
									           static_cast<float>(bp.x + 1), static_cast<float>(bp.y + 1), static_cast<float>(bp.z + 1));
									if (b->getMaterial().isType(MaterialType::Water) && blkBB.intersects(c.mBB)) {
										touchingWater = true;
									} else if (b->getMaterial().isType(MaterialType::Lava) && blkBB.intersects(c.mBB)) {
										touchingLava = true;
										if (4 >= hazDmg) { hazDmg = 4; hazCause = EntityDamageCause::Lava; }
									} else if (b == Block::mFire && blkBB.expanded(Vec3(0.05f, 0.05f, 0.05f)).intersects(c.mBB)) {
										touchingFire = true;
										if (1 > hazDmg) { hazDmg = 1; hazCause = EntityDamageCause::Fire; }
									} else if (b == Block::mCactus && blkBB.expanded(Vec3(0.05f, 0.05f, 0.05f)).intersects(c.mBB)) {
										if (1 > hazDmg) { hazDmg = 1; hazCause = EntityDamageCause::Contact; }
									}
								}
							}
						}
						if (touchingFire) gPlayerFireTicks = std::max(gPlayerFireTicks, 300);
						if (touchingLava) gPlayerFireTicks = std::max(gPlayerFireTicks, 600);
						if (touchingWater && gPlayerFireTicks > 0) {
							gPlayerFireTicks = 0;
							SoundEngine::playEntitySound("fizz", "player", c.mPos.x, c.mPos.y - c.mHeightOffset * 0.5f, c.mPos.z);
							ParticleSystem::spawnSmoke(c.mPos.x, c.mBB.min.y + 0.8f, c.mPos.z, 0.0f, 0.05f, 0.0f, 100, &region);
						}
						if (hazardDamageCooldown <= 0.0f && hazDmg > 0) {
							damagePlayer(hazDmg, Vec3::ZERO, hazCause, false);
							hazardDamageCooldown = 0.5f;
						}
					}
				}
				if (gGuiContext.pendingTeleport) {
					c.teleportTo(gGuiContext.pendingTpX, gGuiContext.pendingTpY, gGuiContext.pendingTpZ);
					gGuiContext.pendingTeleport = false;
				}
				if (!gGuiContext.isCreative && (c.mPlayer ? c.mPlayer->getHealth() : gGuiContext.health) <= 0) {
					dropPlayerXpOnDeath();
					if (!gGuiContext.currentScreen) {
						triggerPlayerDeath();
					}
				}

				if (glinput.NewKeyDown(GLFW_KEY_Q)) {
					gGuiContext.ensureInventoryInitialized();
					int slotIdx = std::max(0, std::min(8, gGuiContext.selectedHotbarSlot));
					ItemInstance& held = gGuiContext.inventorySlots[slotIdx];
					if (!held.isNull() && held.getStackSize() > 0) {
						static Random qDropRng;
						bool dropAll = glinput.KeyDown(GLFW_KEY_LEFT_CONTROL) || glinput.KeyDown(GLFW_KEY_RIGHT_CONTROL);
						int dropAmt = dropAll ? static_cast<int>(held.getStackSize()) : 1;
						ItemInstance dropStack(held);
						dropStack.set(dropAmt);
						const float randAng = qDropRng.nextFloat() * 6.2831853f;
						const float randMag = qDropRng.nextFloat() * 0.02f;
						Vec3 spawnPos(c.mPos.x + c.cameraFront.x * 0.15f,
						              c.mPos.y - 0.2f,
						              c.mPos.z + c.cameraFront.z * 0.15f);
						Vec3 velTick(c.cameraFront.x * 0.3f + std::cos(randAng) * randMag + c.mPosDelta.x,
						             c.cameraFront.y * 0.3f + c.mPosDelta.y,
						             c.cameraFront.z * 0.3f + std::sin(randAng) * randMag + c.mPosDelta.z);
						spawnWorldItem(worldItems, dropStack, spawnPos, velTick * 20.0f, 2.0f);
						SoundEngine::playIndividualEvent("drop.slot", c.mPos.x, c.mPos.y, c.mPos.z, 1.0f, 1.0f, true);
						held.remove(dropAmt);
						if (held.getStackSize() <= 0) {
							held.setNull();
						}
					}
				}

				const float reach = 5.0f;
				Vec3 rayStart(c.mPos.x, c.mPos.y, c.mPos.z);
				Vec3 rayEnd(c.mPos.x + c.cameraFront.x * reach,
				            c.mPos.y + c.cameraFront.y * reach,
				            c.mPos.z + c.cameraFront.z * reach);
				BlockSource& region = c.getRegion();
				static Vec3 sLastRayStart(1e9f, 1e9f, 1e9f);
				static Vec3 sLastRayEnd(1e9f, 1e9f, 1e9f);
				static HitResult sCachedTargetHit;
				if (rayStart.x != sLastRayStart.x || rayStart.y != sLastRayStart.y || rayStart.z != sLastRayStart.z ||
				    rayEnd.x != sLastRayEnd.x || rayEnd.y != sLastRayEnd.y || rayEnd.z != sLastRayEnd.z ||
				    glinput.MouseDown(GLFW_MOUSE_BUTTON_LEFT) || glinput.MouseDown(GLFW_MOUSE_BUTTON_RIGHT)) {
					sCachedTargetHit = region.clip(rayStart, rayEnd, false, false, 32, false);
					sLastRayStart = rayStart;
					sLastRayEnd = rayEnd;
				}
				targetHit = sCachedTargetHit;
				hasTargetHit = targetHit.isHit() && targetHit.isTile();

				gGuiContext.ensureInventoryInitialized();
				int heldSlotIdx = std::max(0, std::min(8, gGuiContext.selectedHotbarSlot));
				ItemInstance& held = gGuiContext.inventorySlots[heldSlotIdx];

				// MCPE 1.0.2.1 GameMode::getPickRange (0x00bba36d): Mouse = 5.7f, Creative = 12.0f
				float mobPickRange = gGuiContext.isCreative ? 12.0f : 5.7f;
				float mobHitDist = 999.0f;
				int targetMobIdx = mobManager.raycastMob(
					rayStart,
					Vec3(c.cameraFront.x, c.cameraFront.y, c.cameraFront.z),
					mobPickRange,
					mobHitDist,
					c.ridingMobId);
				float blockHitDist = hasTargetHit ? (targetHit.getPos() - rayStart).length() : 999.0f;
				mobInFront = (targetMobIdx >= 0 && (!hasTargetHit || mobHitDist <= blockHitDist));

				bool attackedMobThisClick = false;
				bool allowWorldInput = (gGuiContext.currentScreen == nullptr);
				if (allowWorldInput && glinput.NewMouseDown(GLFW_MOUSE_BUTTON_LEFT)) {
					c.triggerSwing();
					bool reflectedFireball = false;
					Vec3 lookDirVec(c.cameraFront.x, c.cameraFront.y, c.cameraFront.z);
					auto& thrownRef = ProjectileTntSystem::getThrownProjectiles();
					for (size_t tpi = 0; tpi < thrownRef.size(); ++tpi) {
						auto& tp = thrownRef[tpi];
						if (tp.type == ProjectileTntSystem::ThrownType::ShulkerBullet) {
							Vec3 toSb(tp.x - rayStart.x, tp.y - rayStart.y, tp.z - rayStart.z);
							float proj = toSb.x * lookDirVec.x + toSb.y * lookDirVec.y + toSb.z * lookDirVec.z;
							if (proj > 0.0f && proj <= 4.5f) {
								Vec3 closest = rayStart + lookDirVec * proj;
								if ((Vec3(tp.x, tp.y, tp.z) - closest).lengthSquared() <= 0.65f) {
									ParticleSystem::spawnExplode(tp.x, tp.y, tp.z, 0.0f, 0.0f, 0.0f, &region);
									SoundEngine::playEvent("mob.shulker.bullet.hit", tp.x, tp.y, tp.z, 1.0f, 1.0f);
									thrownRef[tpi] = thrownRef.back();
									thrownRef.pop_back();
									reflectedFireball = true;
									break;
								}
							}
							continue;
						}
						if (tp.type != ProjectileTntSystem::ThrownType::LargeFireball &&
						    tp.type != ProjectileTntSystem::ThrownType::DragonFireball) continue;
						Vec3 toFb(tp.x - rayStart.x, tp.y - rayStart.y, tp.z - rayStart.z);
						float proj = toFb.x * lookDirVec.x + toFb.y * lookDirVec.y + toFb.z * lookDirVec.z;
						if (proj > 0.0f && proj <= 4.5f) {
							Vec3 closest = rayStart + lookDirVec * proj;
							if ((Vec3(tp.x, tp.y, tp.z) - closest).lengthSquared() <= 1.0f) {
								tp.vx = lookDirVec.x * 24.0f;
								tp.vy = lookDirVec.y * 24.0f;
								tp.vz = lookDirVec.z * 24.0f;
								tp.fromPlayer = true;
								reflectedFireball = true;
								break;
							}
						}
					}
					if (!reflectedFireball && mobInFront) {
						ToolInfo ti = getToolInfo(held);
						int atkDmg = ti.attackDamage;
						// MCPE 1.0.2.1 Player::attack (0x00ba79b1): crit if falling, not on ground/ladder/water/riding; truncated * 1.5f
						bool isCrit = (!c.mOnGround && c.mFallDistance > 0.0f && !c.onLadder() && !c.mWasInWater && c.ridingMinecartId == 0 && c.ridingMobId == 0);
						if (isCrit) {
							atkDmg = static_cast<int>(static_cast<float>(atkDmg) * 1.5f);
						}
						if (rendererIsUndeadMob(mobManager.mobs[static_cast<size_t>(targetMobIdx)].type)) {
							const int smiteLvl = getItemEnchantLevel(held, 10);
							if (smiteLvl > 0) atkDmg += static_cast<int>(std::floor(2.5f * static_cast<float>(smiteLvl)));
						}
						int baneLvl = 0;
						if (rendererIsArthropodMob(mobManager.mobs[static_cast<size_t>(targetMobIdx)].type)) {
							baneLvl = getItemEnchantLevel(held, 11);
							if (baneLvl > 0) atkDmg += static_cast<int>(std::floor(2.5f * static_cast<float>(baneLvl)));
						}
						int kbBonus = (c.mPlayer && c.mPlayer->isSprinting()) ? 1 : 0;
						const int lootingLvl = getItemEnchantLevel(held, 14); // Enchant::Type::WEAPON_LOOT
						float attackerYawDeg = std::atan2(-c.cameraFront.x, c.cameraFront.z) * (180.0f / 3.14159265f);
						static Random mobDropRng;
						auto spawnMeleeDrop = [&](const ItemInstance& dropItem, const Vec3& dropPos) {
							Vec3 vel((mobDropRng.nextFloat() - 0.5f) * 2.4f,
							         3.2f + mobDropRng.nextFloat() * 1.0f,
							         (mobDropRng.nextFloat() - 0.5f) * 2.4f);
							spawnWorldItem(worldItems, dropItem, dropPos, vel, 0.25f);
						};
						bool landed = false;
						if (mobManager.mobs[static_cast<size_t>(targetMobIdx)].type == MobType::EnderDragon) {
							Vec3 hitPos = rayStart + lookDirVec * mobHitDist;
							landed = mobManager.damageDragonPart(targetMobIdx, atkDmg, hitPos, spawnMeleeDrop, true);
						} else {
							landed = mobManager.damageMob(
								targetMobIdx,
								atkDmg,
								Vec3(c.cameraFront.x, 0.0f, c.cameraFront.z),
								spawnMeleeDrop,
								kbBonus,
								attackerYawDeg,
								true,
								0,
								true,
								lootingLvl);
						}
						if (landed && baneLvl > 0 && targetMobIdx < static_cast<int>(mobManager.mobs.size())) {
							WorldMobEntity& am = mobManager.mobs[static_cast<size_t>(targetMobIdx)];
							if (!am.isDying) {
								// MCPE 1.0.2.1 Bane of Arthropods: Slowness IV for 1.0s + rand(0..0.5*lvl)s
								float slowDur = 1.0f + mobDropRng.nextFloat() * 0.5f * static_cast<float>(baneLvl);
								am.slownessTimer = std::max(am.slownessTimer, slowDur);
								am.slownessAmplifier = std::max(am.slownessAmplifier, 3);
							}
						}
						if (!landed) {
							const auto& tm = mobManager.mobs[static_cast<size_t>(targetMobIdx)];
							SoundEngine::playEntitySound("attack.nodamage", "player",
							                             tm.pos.x, tm.pos.y + tm.height() * 0.5f, tm.pos.z);
						}
						if (landed && !gGuiContext.isCreative) {
							if (c.mPlayer) {
								c.mPlayer->mPosDelta = c.mPosDelta;
								c.mPlayer->applySprintAttackEffects(true);
								c.mPosDelta = c.mPlayer->mPosDelta;
							}
							int maxDur = getItemMaxDurability(held);
							if (maxDur > 0 && !held.isNull()) {
								int wear = (ti.type == ToolType::Sword) ? 1 : 2;
								int nextAux = static_cast<int>(held.getAuxValue()) + wear;
								if (nextAux > maxDur) {
									held.setNull();
									SoundEngine::playIndividualEvent("break", c.mPos.x, c.mPos.y, c.mPos.z);
								} else {
									held.setAuxValue(static_cast<short>(nextAux));
								}
							}
						}
						attackedMobThisClick = true;
						isMining = false;
						miningProgress = 0.0f;
					}
				}

				auto performBreakBlock = [&](const BlockPos& hitPos, const FullBlock& fb, const Block* block, bool canHarvest) {
					BlockPos bedSecondPos;
					bool hasBedSecond = (Block::mBed && block == Block::mBed &&
					                     Block::mBed->getSecondPart(region, hitPos, bedSecondPos) &&
					                     region.getBlockID(bedSecondPos) == Block::mBed->mID);
					BlockPos doorSecondPos;
					bool hasDoorSecond = false;
					if (block->hasProperty(BlockProperty::Door)) {
						bool isUpper = block->getBlockState(BlockState::UpperBlockBit).getBool(fb.data);
						doorSecondPos = isUpper ? hitPos.below() : hitPos.above();
						hasDoorSecond = (region.getBlockID(doorSecondPos) == fb.id);
					}

					int blockTintCol = (block == Block::mGrass) ? 0xFFFFFF : block->getColor(region, hitPos, fb.data);
					if (region.removeBlock(hitPos)) {
						if (block == Block::mFire) {
							SoundEngine::playIndividualEvent("extinguish.fire", hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f);
						} else {
							playBlockSoundEvent("break", fb.id, hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f);
						}
						float pr = ((blockTintCol >> 16) & 0xFF) / 255.0f;
						float pg = ((blockTintCol >> 8) & 0xFF) / 255.0f;
						float pb = (blockTintCol & 0xFF) / 255.0f;
						float tu0 = 0.0f, tv0 = 0.0f, tu1 = 0.0f, tv1 = 0.0f;
						bool hasTex = false;
						if (const BlockGraphics* bg = (fb.id > 0 && fb.id < 256) ? BlockGraphics::mBlocks[fb.id] : nullptr) {
							const TextureUVCoordinateSet& uv = bg->getTexture(2, fb.data);
							tu0 = uv._u0; tv0 = uv._v0; tu1 = uv._u1; tv1 = uv._v1;
							hasTex = true;
						}
						if (!hasTex && blockTintCol == 0xFFFFFF) {
							if (block == Block::mDirt || block == Block::mLog || block == Block::mWoodPlanks) {
								pr = 0.55f; pg = 0.38f; pb = 0.22f;
							} else if (block == Block::mSand || block == Block::mSandStone) {
								pr = 0.85f; pg = 0.80f; pb = 0.55f;
							} else if (block == Block::mTNT) {
								pr = 0.80f; pg = 0.20f; pb = 0.15f;
							} else {
								pr = 0.55f; pg = 0.55f; pb = 0.55f;
							}
						}
						ParticleSystem::spawnBlockBreak(static_cast<float>(hitPos.x), static_cast<float>(hitPos.y), static_cast<float>(hitPos.z), pr, pg, pb, &region, tu0, tv0, tu1, tv1, hasTex);
						if (hasBedSecond) {
							region.removeBlock(bedSecondPos);
						}
						if (hasDoorSecond) {
							region.removeBlock(doorSecondPos);
						}
						if (block == Block::mIce && (region.getMaterial(hitPos.below()).getBlocksMotion() || region.getMaterial(hitPos.below()).isLiquid())) {
							region.setBlockAndData(hitPos, FullBlock(Block::mFlowingWater->mID, 0), Block::UPDATE_ALL);
						}
						BlockCoordKey bkey{ hitPos.x, hitPos.y, hitPos.z };
						gGuiContext.chests.erase(bkey);
						gGuiContext.furnaces.erase(bkey);
						bool holdingShears = (Item::mShears && !held.isNull() && held.getItem() == Item::mShears);
						if (!gGuiContext.isCreative && holdingShears &&
						    (block == Block::mLeaves || block == Block::mLeaves2 || block == Block::mTallgrass ||
						     block == Block::mDeadBush || block == Block::mWeb)) {
							DataID shearAux = (block == Block::mLeaves || block == Block::mLeaves2) ? (fb.data & 3) : fb.data;
							block->popResource(region, hitPos, ItemInstance(block, 1, shearAux));
						} else if (!gGuiContext.isCreative && block == Block::mTopSnow && canHarvest && Item::mSnowBall) {
							block->popResource(region, hitPos, ItemInstance(Item::mSnowBall, 1 + (fb.data & 7) / 2, 0));
						} else if (!gGuiContext.isCreative && canHarvest) {
							if (hasSilkTouchEnchant(held) && block->canBeSilkTouched()) {
								block->popResource(region, hitPos, block->getSilkTouchItemInstance(fb.data));
							} else {
								block->spawnResources(region, hitPos, fb.data, 1.0f, 0);
							}
						}
						if (!gGuiContext.isCreative && block->getDestroySpeed() > 0.0f) {
							if (c.mPlayer) {
								c.mPlayer->causeFoodExhaustion(FoodConstants::EXHAUSTION_MINE);
							}
							int maxDur = getItemMaxDurability(held);
							if (maxDur > 0 && !held.isNull()) {
								ToolInfo ti = getToolInfo(held);
								int wear = (ti.type == ToolType::Sword) ? 2 : 1;
								int nextAux = static_cast<int>(held.getAuxValue()) + wear;
								if (nextAux > maxDur) {
									held.setNull();
									SoundEngine::playIndividualEvent("break", c.mPos.x, c.mPos.y, c.mPos.z);
								} else {
									held.setAuxValue(static_cast<short>(nextAux));
								}
							}
						}
						updateLightingAndRebuildChunks(region, hitPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
						if (hasBedSecond) {
							rebuildChunksForBlock(bedSecondPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
						}
						targetHit = region.clip(rayStart, rayEnd, false, false, 200, false);
						hasTargetHit = targetHit.isHit() && targetHit.isTile();
					}
				};

				if (allowWorldInput && !attackedMobThisClick && glinput.NewMouseDown(GLFW_MOUSE_BUTTON_LEFT)) {
					float ecHitDist = 999.0f;
					int ecIdx = ProjectileTntSystem::raycastEndCrystal(
						Vec3(c.mPos.x, c.mPos.y, c.mPos.z),
						Vec3(c.cameraFront.x, c.cameraFront.y, c.cameraFront.z),
						hasTargetHit ? blockHitDist : 5.0f,
						ecHitDist);
					if (ecIdx >= 0) {
						auto& crystals = ProjectileTntSystem::getEndCrystals();
						Vec3 expPos(crystals[static_cast<size_t>(ecIdx)].x,
						            crystals[static_cast<size_t>(ecIdx)].y + 0.5f,
						            crystals[static_cast<size_t>(ecIdx)].z);
						crystals[static_cast<size_t>(ecIdx)] = crystals.back();
						crystals.pop_back();
						mobManager.onCrystalExploded(expPos, [&](const ItemInstance& dropItem, const Vec3& dp) {
							spawnWorldItem(worldItems, dropItem, dp, Vec3::ZERO, 0.25f);
						});
						performExplosion(region, expPos, 6.0f, 0.5f, true, false, EntityDamageCause::EntityExplosion);
						c.triggerSwing();
						attackedMobThisClick = true;
					}
				}

				if (allowWorldInput && !attackedMobThisClick && glinput.NewMouseDown(GLFW_MOUSE_BUTTON_LEFT)) {
					float boatHitDist = 999.0f;
					int bIdx = BoatSystem::raycastBoat(
						Vec3(c.mPos.x, c.mPos.y, c.mPos.z),
						Vec3(c.cameraFront.x, c.cameraFront.y, c.cameraFront.z),
						hasTargetHit ? blockHitDist : 5.0f,
						boatHitDist);
					if (bIdx >= 0) {
						auto& boats = BoatSystem::getBoats();
						auto& b = boats[static_cast<size_t>(bIdx)];
						b.hurtTime = 10;
						b.damage += static_cast<float>(10 * std::max(1, getToolInfo(held).attackDamage));
						if (gGuiContext.isCreative || b.damage > 40.0f) {
							if (c.ridingBoatId == b.entityId) {
								c.ridingBoatId = 0;
								c.teleportTo(b.posX, b.posY + 0.65f + c.mHeightOffset, b.posZ);
							}
							if (!gGuiContext.isCreative && Item::mBoat) {
								spawnWorldItem(worldItems, ItemInstance(Item::mBoat, 1, b.woodType),
								               Vec3(b.posX, b.posY + 0.3f, b.posZ), Vec3(0, 2.0f, 0), 0.25f);
							}
							boats[static_cast<size_t>(bIdx)] = boats.back();
							boats.pop_back();
						}
						c.triggerSwing();
						attackedMobThisClick = true;
					}
				}

				if (allowWorldInput && !attackedMobThisClick && glinput.NewMouseDown(GLFW_MOUSE_BUTTON_LEFT)) {
					float mcHitDist = 999.0f;
					int mcIdx = MinecartSystem::raycastMinecart(
						Vec3(c.mPos.x, c.mPos.y, c.mPos.z),
						Vec3(c.cameraFront.x, c.cameraFront.y, c.cameraFront.z),
						hasTargetHit ? blockHitDist : 5.0f,
						mcHitDist);
					if (mcIdx >= 0) {
						auto& carts = MinecartSystem::getMinecarts();
						auto& mc = carts[static_cast<size_t>(mcIdx)];
						int atkDmg = std::max(1, getToolInfo(held).attackDamage);
						if (mc.hurt(atkDmg, gGuiContext.isCreative, region)) {
							if (c.ridingMinecartId == mc.entityId) {
								c.ridingMinecartId = 0;
								c.ridingMobId = 0;
								c.teleportTo(mc.posX, mc.posY + 0.35f + c.mHeightOffset, mc.posZ);
							}
							if (mc.cargo) {
								for (int si = 0; si < mc.cargo->getContainerSize(); ++si) {
									if (ItemInstance* ci = mc.cargo->getItem(si); ci && !ci->isNull() && ci->getStackSize() > 0) {
										spawnWorldItem(worldItems, *ci, Vec3(mc.posX, mc.posY + 0.3f, mc.posZ), Vec3(0, 2.0f, 0), 0.25f);
									}
								}
							}
							if (!gGuiContext.isCreative) {
								const Item* dropMc = Item::mMinecart;
								if (mc.minecartType == MinecartType::Chest && Item::mChestMinecart) dropMc = Item::mChestMinecart;
								else if (mc.minecartType == MinecartType::Hopper && Item::mHopperMinecart) dropMc = Item::mHopperMinecart;
								else if (mc.minecartType == MinecartType::TNT && Item::mTNTMinecart) dropMc = Item::mTNTMinecart;
								if (dropMc) {
									spawnWorldItem(worldItems, ItemInstance(dropMc, 1, 0),
									               Vec3(mc.posX, mc.posY, mc.posZ), Vec3(0, 2.0f, 0), 0.25f);
								}
							}
							carts[static_cast<size_t>(mcIdx)] = carts.back();
							carts.pop_back();
						}
						c.triggerSwing();
						attackedMobThisClick = true;
					}
				}

				if (allowWorldInput && !attackedMobThisClick && glinput.NewMouseDown(GLFW_MOUSE_BUTTON_LEFT)) {
					int pIdx = PaintingSystem::raycastPainting(
						Vec3(c.mPos.x, c.mPos.y, c.mPos.z),
						Vec3(c.cameraFront.x, c.cameraFront.y, c.cameraFront.z),
						hasTargetHit ? blockHitDist : 5.0f);
					if (pIdx >= 0) {
						auto& paintings = PaintingSystem::getPaintings();
						if (!gGuiContext.isCreative && Item::mPainting) {
							const auto& pe = paintings[static_cast<size_t>(pIdx)];
							spawnWorldItem(worldItems, ItemInstance(Item::mPainting, 1, 0), Vec3(pe.x, pe.y, pe.z), Vec3(0, 2.0f, 0), 0.25f);
						}
						paintings.erase(paintings.begin() + pIdx);
						c.triggerSwing();
						attackedMobThisClick = true;
					}
				}

				if (allowWorldInput && !attackedMobThisClick && !mobInFront && hasTargetHit && glinput.MouseDown(GLFW_MOUSE_BUTTON_LEFT)) {
					BlockPos hitPos = targetHit.getBlock();
					FullBlock fb = region.getBlockAndData(hitPos);
					const Block* block = fb.id > 0 ? Block::mBlocks[fb.id] : nullptr;
					if (glinput.NewMouseDown(GLFW_MOUSE_BUTTON_LEFT) && block && c.mPlayer &&
					    ((Block::mNote && block == Block::mNote) || (Block::mDragonEgg && block == Block::mDragonEgg))) {
						block->attack(c.mPlayer.get(), hitPos);
						flushWorldChangedBlocks(region);
						if (Block::mDragonEgg && block == Block::mDragonEgg) {
							isMining = false;
							miningProgress = 0.0f;
							attackedMobThisClick = true;
						}
					}
					if (!attackedMobThisClick && gGuiContext.isCreative) {
						if (glinput.NewMouseDown(GLFW_MOUSE_BUTTON_LEFT) && block) {
							performBreakBlock(hitPos, fb, block, false);
						}
						isMining = false;
						miningProgress = 0.0f;
					} else if (!attackedMobThisClick) {
						MiningTargetInfo mineInfo = evaluateBlockMining(block, held, c.mPlayer.get());
						if (block && mineInfo.canBreak) {
							if (!isMining || !(miningPos == hitPos)) {
								isMining = true;
								miningPos = hitPos;
								miningProgress = 0.0f;
							}
							if (c.mSwingProgress <= 0.0f) {
								c.triggerSwing();
							}
							if (mineInfo.breakTime <= 0.0f) {
								bool allowWorldInput = (gGuiContext.currentScreen == nullptr);
				if (allowWorldInput && glinput.NewMouseDown(GLFW_MOUSE_BUTTON_LEFT)) {
									performBreakBlock(hitPos, fb, block, mineInfo.canHarvest);
									miningProgress = 0.0f;
								}
							} else {
								static float crackParticleAccum = 0.0f;
								static float hitSoundAccum = 0.20f;
								static BlockPos lastHitSoundPos(0, -999, 0);
								if (!(lastHitSoundPos == hitPos)) {
									lastHitSoundPos = hitPos;
									hitSoundAccum = 0.20f;
								}
								hitSoundAccum += survDt;
								if (hitSoundAccum >= 0.20f) {
									hitSoundAccum = 0.0f;
									playBlockSoundEvent("hit", fb.id, hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f);
								}
								crackParticleAccum += survDt;
								if (crackParticleAccum >= 0.09f) {
									crackParticleAccum = 0.0f;
									int blockTintCol = (block == Block::mGrass && targetHit.getFacing() != 1) ? 0xFFFFFF : block->getColor(region, hitPos, fb.data);
									float pr = ((blockTintCol >> 16) & 0xFF) / 255.0f;
									float pg = ((blockTintCol >> 8) & 0xFF) / 255.0f;
									float pb = (blockTintCol & 0xFF) / 255.0f;
									float tu0 = 0.0f, tv0 = 0.0f, tu1 = 0.0f, tv1 = 0.0f;
									bool hasTex = false;
									if (const BlockGraphics* bg = (fb.id > 0 && fb.id < 256) ? BlockGraphics::mBlocks[fb.id] : nullptr) {
										const TextureUVCoordinateSet& uv = bg->getTexture(static_cast<FacingID>(targetHit.getFacing()), fb.data);
										tu0 = uv._u0; tv0 = uv._v0; tu1 = uv._u1; tv1 = uv._v1;
										hasTex = true;
									}
									if (!hasTex && blockTintCol == 0xFFFFFF) {
										if (block == Block::mDirt || block == Block::mLog || block == Block::mWoodPlanks) {
											pr = 0.55f; pg = 0.38f; pb = 0.22f;
										} else if (block == Block::mSand || block == Block::mSandStone) {
											pr = 0.85f; pg = 0.80f; pb = 0.55f;
										} else if (block == Block::mTNT) {
											pr = 0.80f; pg = 0.20f; pb = 0.15f;
										} else {
											pr = 0.55f; pg = 0.55f; pb = 0.55f;
										}
									}
									ParticleSystem::spawnBlockCrack(static_cast<float>(hitPos.x), static_cast<float>(hitPos.y), static_cast<float>(hitPos.z), targetHit.getFacing(), pr, pg, pb, &region, tu0, tv0, tu1, tv1, hasTex);
								}
								miningProgress += survDt / mineInfo.breakTime;
								if (miningProgress >= 1.0f) {
									performBreakBlock(hitPos, fb, block, mineInfo.canHarvest);
									isMining = false;
									miningProgress = 0.0f;
								}
							}
						} else {
							isMining = false;
							miningProgress = 0.0f;
						}
					}
				} else {
					isMining = false;
					miningProgress = 0.0f;
				}

				// Bow pull & release
				{
					bool holdingBow = (Item::mBow && !held.isNull() && held.getItem() == Item::mBow);
					bool rightHeld = allowWorldInput && (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS);
					auto findArrowSlot = [&]() -> int {
						if (!Item::mArrow) return -1;
						for (size_t si = 0; si < gGuiContext.inventorySlots.size(); ++si) {
							const ItemInstance& sItem = gGuiContext.inventorySlots[si];
							if (!sItem.isNull() && sItem.getItem() == Item::mArrow && sItem.getStackSize() > 0) {
								return static_cast<int>(si);
							}
						}
						return -1;
					};
					if (holdingBow && rightHeld && (gGuiContext.isCreative || findArrowSlot() >= 0)) {
						gBowPulling = true;
						gBowPullTime += deltaTime;
						if (c.mPlayer && !c.mPlayer->isUsingItem()) {
							c.mPlayer->startUsingItem(held, 72000);
							c.mUsingSlot = heldSlotIdx;
						}
					} else if (gBowPulling) {
						if (c.mPlayer && c.mPlayer->isUsingItem() && c.mPlayer->getItemInUse() &&
						    c.mPlayer->getItemInUse()->getItem() == Item::mBow) {
							c.mPlayer->stopUsingItem();
							c.mUsingSlot = -1;
						}
						float t = gBowPullTime;
						float launchPower = std::min(1.0f, (t * t + t * 2.0f) / 3.0f);
						if (holdingBow && launchPower >= 0.1f) {
							int arrowSlot = findArrowSlot();
							if (gGuiContext.isCreative || arrowSlot >= 0) {
								int powerLvl = getItemEnchantLevel(held, 19);
								int punchLvl = getItemEnchantLevel(held, 20);
								bool flameBow = getItemEnchantLevel(held, 21) > 0;
								bool infinityBow = getItemEnchantLevel(held, 22) > 0;
								int unbreakingLvl = getItemEnchantLevel(held, 17);
								int arrowAux = (arrowSlot >= 0) ? static_cast<int>(gGuiContext.inventorySlots[static_cast<size_t>(arrowSlot)].getAuxValue()) : 0;

								float speedPerTick = launchPower * 3.0f;
								float speed = speedPerTick * 20.0f;
								int dmg = static_cast<int>(std::ceil(speedPerTick * 2.0f));
								if (launchPower == 1.0f) {
									dmg += (std::rand() % (dmg / 2 + 2));
								}
								if (powerLvl > 0) {
									dmg += static_cast<int>(std::ceil(static_cast<float>(dmg) * 0.25f * static_cast<float>(powerLvl + 1)));
								}
								glm::vec3 rightVec = glm::normalize(glm::cross(c.cameraFront, c.cameraUp));
								Vec3 spawnPos(c.mPos.x + rightVec.x * 0.16f + c.cameraFront.x * 0.20f,
								              c.mPos.y - 0.10f + c.cameraFront.y * 0.20f,
								              c.mPos.z + rightVec.z * 0.16f + c.cameraFront.z * 0.20f);
								ProjectileTntSystem::spawnArrow(
									spawnPos, Vec3(c.cameraFront.x, c.cameraFront.y, c.cameraFront.z),
									speed, dmg, true, arrowAux, punchLvl, flameBow, infinityBow);
								SoundEngine::playIndividualEvent("bow", spawnPos.x, spawnPos.y, spawnPos.z);
								if (!gGuiContext.isCreative && arrowSlot >= 0) {
									if (!infinityBow || arrowAux > 0) {
										ItemInstance& aSlot = gGuiContext.inventorySlots[static_cast<size_t>(arrowSlot)];
										aSlot.remove(1);
										if (aSlot.getStackSize() <= 0) aSlot.setNull();
									}
									if (unbreakingLvl <= 0 || (std::rand() % (unbreakingLvl + 1)) == 0) {
										int nextAux = static_cast<int>(held.getAuxValue()) + 1;
										if (nextAux > 384) {
											held.setNull();
											SoundEngine::playIndividualEvent("break", c.mPos.x, c.mPos.y, c.mPos.z);
										} else {
											held.setAuxValue(static_cast<short>(nextAux));
										}
									}
								}
							}
						}
						gBowPulling = false;
						gBowPullTime = 0.0f;
					}
				}

				bool consumedRightClickThisFrame = false;
				if (allowWorldInput && glinput.NewMouseDown(GLFW_MOUSE_BUTTON_RIGHT)) {
					bool handledRightClick = false;
					if (c.mPlayer) {
						c.mPlayer->mAbilities.mInstabuild = gGuiContext.isCreative;
						c.mPlayer->setSelectedItemPtr(&held);
						c.syncPlayerTransform();
					}
					gGuiContext.activeRegion = &region;

					// Paso 1: Entidad / Minecart / Boat / Mob
					{
						float boatHitDist = 999.0f;
						int boatIdx = BoatSystem::raycastBoat(
							rayStart,
							Vec3(c.cameraFront.x, c.cameraFront.y, c.cameraFront.z),
							hasTargetHit ? blockHitDist : reach,
							boatHitDist);
						float mcHitDist = 999.0f;
						int mcIdx = MinecartSystem::raycastMinecart(
							rayStart,
							Vec3(c.cameraFront.x, c.cameraFront.y, c.cameraFront.z),
							hasTargetHit ? blockHitDist : reach,
							mcHitDist);
						if (boatIdx >= 0 && (mcIdx < 0 || boatHitDist <= mcHitDist) && (!mobInFront || boatHitDist <= mobHitDist)) {
							auto& boats = BoatSystem::getBoats();
							auto& b = boats[static_cast<size_t>(boatIdx)];
							if (c.ridingBoatId == b.entityId) {
								b.riderIsPlayer = false;
								c.ridingBoatId = 0;
								c.teleportTo(b.posX, b.posY + 0.65f + c.mHeightOffset, b.posZ);
							} else {
								c.ridingMinecartId = 0;
								c.ridingMobId = 0;
								c.ridingBoatId = b.entityId;
								b.riderIsPlayer = true;
								c.teleportTo(b.posX, b.posY + b.getRideHeight() + c.mHeightOffset, b.posZ);
							}
							c.triggerSwing();
							handledRightClick = true;
						} else if (mcIdx >= 0 && (!mobInFront || mcHitDist <= mobHitDist)) {
							auto& carts = MinecartSystem::getMinecarts();
							auto& mc = carts[static_cast<size_t>(mcIdx)];
							if ((mc.minecartType == MinecartType::Chest || mc.minecartType == MinecartType::Hopper) && mc.cargo) {
								int cols = (mc.minecartType == MinecartType::Hopper) ? 5 : 9;
								int rows = (mc.minecartType == MinecartType::Hopper) ? 1 : 3;
								ScreenFactory::openRedstoneContainer(&gGuiContext, BlockCoordKey{}, mc.cargo->getName(), cols, rows, mc.cargo.get());
								c.triggerSwing();
								handledRightClick = true;
							} else if (c.ridingMinecartId == mc.entityId) {
								mc.riderIsPlayer = false;
								mc.riderForward = false;
								c.ridingMinecartId = 0;
								c.ridingMobId = 0;
								c.teleportTo(mc.posX, mc.posY + 0.35f + c.mHeightOffset, mc.posZ);
								c.triggerSwing();
								handledRightClick = true;
							} else if (!mc.hasRider()) {
								if (c.ridingMinecartId != 0) {
									if (auto* prevMc = MinecartSystem::findById(c.ridingMinecartId)) {
										prevMc->riderIsPlayer = false;
										prevMc->riderForward = false;
									}
								}
								c.ridingBoatId = 0;
								c.ridingMinecartId = mc.entityId;
								mc.riderIsPlayer = true;
								float eyeY = mc.posY + mc.getRideHeight() + (c.mHeightOffset - 0.5f);
								c.teleportTo(mc.posX, eyeY, mc.posZ);
								c.triggerSwing();
								handledRightClick = true;
							}
						} else if (c.ridingBoatId != 0 && held.isNull() && !hasTargetHit && !mobInFront) {
							if (auto* prevB = BoatSystem::findById(c.ridingBoatId)) {
								prevB->riderIsPlayer = false;
								c.ridingBoatId = 0;
								c.teleportTo(prevB->posX, prevB->posY + 0.65f + c.mHeightOffset, prevB->posZ);
								c.triggerSwing();
								handledRightClick = true;
							}
						} else if (c.ridingMinecartId != 0 && held.isNull() && !hasTargetHit && !mobInFront) {
							if (auto* prevMc = MinecartSystem::findById(c.ridingMinecartId)) {
								prevMc->riderIsPlayer = false;
								prevMc->riderForward = false;
								c.ridingMinecartId = 0;
								c.teleportTo(prevMc->posX, prevMc->posY + 0.35f + c.mHeightOffset, prevMc->posZ);
								c.triggerSwing();
								handledRightClick = true;
							}
						} else if (c.ridingMobId != 0 && held.isNull() && !hasTargetHit && !mobInFront) {
							if (auto* prevMob = mobManager.findMobById(c.ridingMobId)) {
								prevMob->riddenByPlayer = false;
								c.teleportTo(prevMob->pos.x, prevMob->pos.y + 0.35f + c.mHeightOffset, prevMob->pos.z);
							}
							c.ridingMobId = 0;
							c.triggerSwing();
							handledRightClick = true;
						}
					}
					// Equine chest inventory (Donkey/Mule): sneak + use on tamed, chested mount opens 15-slot UI
					if (!handledRightClick && mobInFront && c.isSneaking() &&
					    targetMobIdx >= 0 && targetMobIdx < static_cast<int>(mobManager.mobs.size())) {
						WorldMobEntity& cm = mobManager.mobs[static_cast<size_t>(targetMobIdx)];
						if ((cm.type == MobType::Donkey || cm.type == MobType::Mule) && cm.isTamed && cm.isChested && !cm.isBaby) {
							BlockCoordKey ck{ INT_MIN, cm.id, INT_MIN + 1 };
							ChestData& cd = gGuiContext.chests[ck];
							for (size_t si = 0; si < cd.slots.size(); ++si) {
								if (si < cm.chestSlots.size()) cd.slots[si] = cm.chestSlots[si];
								else cd.slots[si].setNull();
							}
							gMobChestOpenId = cm.id;
							gGuiContext.activeRegion = &region;
							SoundEngine::playEntitySound("add.chest", cm.type == MobType::Mule ? "mule" : "donkey", cm.pos.x, cm.pos.y, cm.pos.z);
							ScreenFactory::openHorseChest(&gGuiContext, cm.id, ck, BlockCoordKey{ static_cast<int>(std::floor(cm.pos.x)), static_cast<int>(std::floor(cm.pos.y)), static_cast<int>(std::floor(cm.pos.z)) });
							c.triggerSwing();
							handledRightClick = true;
						}
					}
					if (!handledRightClick && mobInFront) {
						static Random interactRng;
						bool consumedOne = false;
						ItemInstance replacementItem;
						bool shouldMount = false;
						if (mobManager.interactWithMob(
							targetMobIdx,
							held,
							gGuiContext.isCreative,
							[&](const ItemInstance& dropItem, const Vec3& dropPos) {
								Vec3 dvel((interactRng.nextFloat() - 0.5f) * 2.4f, 2.8f + interactRng.nextFloat() * 0.8f, (interactRng.nextFloat() - 0.5f) * 2.4f);
								spawnWorldItem(worldItems, dropItem, dropPos, dvel, 0.25f);
							},
							[&](const Vec3& pos, float hw, float h, int count) {
								for (int k = 0; k < count; ++k) {
									float hx = pos.x + (ParticleSystem::rand01() * 2.0f - 1.0f) * hw;
									float hy = pos.y + 0.5f + ParticleSystem::rand01() * h;
									float hz = pos.z + (ParticleSystem::rand01() * 2.0f - 1.0f) * hw;
									ParticleSystem::spawnHeart(hx, hy, hz,
									                           ParticleSystem::randSigned() * 0.02f,
									                           ParticleSystem::randSigned() * 0.02f,
									                           ParticleSystem::randSigned() * 0.02f,
									                           &c.getRegion());
								}
							},
							[&](const Vec3& pos, float hw, float h) {
								for (int k = 0; k < 7; ++k) {
									float sx = pos.x + (ParticleSystem::rand01() * 2.0f - 1.0f) * hw;
									float sy = pos.y + 0.5f + ParticleSystem::rand01() * h;
									float sz = pos.z + (ParticleSystem::rand01() * 2.0f - 1.0f) * hw;
									ParticleSystem::spawnSmoke(sx, sy, sz,
									                           ParticleSystem::randSigned() * 0.02f,
									                           0.05f,
									                           ParticleSystem::randSigned() * 0.02f,
									                           100,
									                           &c.getRegion());
								}
							},
							consumedOne,
							&replacementItem,
							shouldMount)) {
							c.triggerSwing();
							if (consumedOne &&
							    ((Item::mShears && !held.isNull() && held.getItem() == Item::mShears) ||
							     (Item::mFlintAndSteel && !held.isNull() && held.getItem() == Item::mFlintAndSteel)) &&
							    !gGuiContext.isCreative) {
								int maxDur = getItemMaxDurability(held);
								if (maxDur > 0) {
									int nextAux = static_cast<int>(held.getAuxValue()) + 1;
									if (nextAux > maxDur) {
										held.setNull();
										SoundEngine::playIndividualEvent("break", c.mPos.x, c.mPos.y, c.mPos.z);
									} else {
										held.setAuxValue(static_cast<short>(nextAux));
									}
								}
							} else if (!replacementItem.isNull()) {
								if (!gGuiContext.isCreative) {
									if (held.getStackSize() <= 1) {
										held = replacementItem;
									} else {
										held.remove(1);
										gGuiContext.addItemToInventory(replacementItem);
									}
								} else {
									gGuiContext.addItemToInventory(replacementItem);
								}
							} else if (consumedOne && !gGuiContext.isCreative) {
								held.remove(1);
								if (held.getStackSize() <= 0) held.setNull();
							}
							if (shouldMount && targetMobIdx >= 0 && targetMobIdx < static_cast<int>(mobManager.mobs.size())) {
								if (c.ridingMinecartId != 0) {
									if (auto* prevMc = MinecartSystem::findById(c.ridingMinecartId)) {
										prevMc->riderIsPlayer = false;
										prevMc->riderForward = false;
									}
									c.ridingMinecartId = 0;
								}
								c.ridingBoatId = 0;
								WorldMobEntity& rm = mobManager.mobs[static_cast<size_t>(targetMobIdx)];
								c.ridingMobId = rm.id;
								rm.riddenByPlayer = true;
								float seatOffX = 0.0f, seatOffZ = 0.0f;
								if (rm.isEquine()) {
									float yr = rm.yaw * (3.14159265f / 180.0f);
									float backOff = 0.2f * rm.getEquineAgeScale();
									seatOffX = std::sin(yr) * backOff;
									seatOffZ = -std::cos(yr) * backOff;
								}
								float eyeY = rm.pos.y + rm.getRideHeight() + (c.mHeightOffset - 0.5f);
								c.teleportTo(rm.pos.x + seatOffX, eyeY, rm.pos.z + seatOffZ);
							}
							handledRightClick = true;
						}
					}

					// Paso 2: Block::use (si hay bloque y !c.isSneaking())
					if (!handledRightClick && hasTargetHit && !c.isSneaking()) {
						sWorldTickChangedBlocks.clear();
						BlockPos hitPos = targetHit.getBlock();
						FullBlock fb = region.getBlockAndData(hitPos);
						const Block* hitBlk = fb.id > 0 ? Block::mBlocks[fb.id] : nullptr;
						if (Block::mTNT && fb.id == Block::mTNT->mID && !held.isNull() &&
						    ((Item::mFlintAndSteel && held.getItem() == Item::mFlintAndSteel) ||
						     (Item::mFireCharge && held.getItem() == Item::mFireCharge))) {
							bool isFlint = (Item::mFlintAndSteel && held.getItem() == Item::mFlintAndSteel);
							region.removeBlock(hitPos);
							rebuildChunksForBlock(hitPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							ProjectileTntSystem::spawnPrimedTnt(hitPos.x + 0.5f, static_cast<float>(hitPos.y), hitPos.z + 0.5f);
							SoundEngine::playIndividualEvent("ignite", hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f);
							SoundEngine::playEvent("random.fuse", hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f, 1.0f, 1.0f);
							if (!gGuiContext.isCreative) {
								if (isFlint) {
									int nextAux = static_cast<int>(held.getAuxValue()) + 1;
									if (nextAux > 64) {
										held.setNull();
										SoundEngine::playIndividualEvent("break", c.mPos.x, c.mPos.y, c.mPos.z);
									} else {
										held.setAuxValue(static_cast<short>(nextAux));
									}
								} else {
									held.remove(1);
									if (held.getStackSize() <= 0) held.setNull();
								}
							}
							c.triggerSwing();
							handledRightClick = true;
						} else if (hitBlk && dynamic_cast<const FenceBlock*>(hitBlk) &&
						           (mobManager.hasLeashedToPlayer() || mobManager.hasLeashAtFence(hitPos))) {
							if (mobManager.hasLeashedToPlayer()) {
								mobManager.hitchLeashesToFence(hitPos);
							} else {
								mobManager.releaseLeashesAtFence(hitPos, [&](const ItemInstance& dropIt, const Vec3& dp) {
									Vec3 vel((ParticleSystem::rand01() - 0.5f) * 2.0f, 2.5f, (ParticleSystem::rand01() - 0.5f) * 2.0f);
									spawnWorldItem(worldItems, dropIt, dp, vel, 0.25f);
								});
							}
							c.triggerSwing();
							handledRightClick = true;
						} else if (Block::mCake && fb.id == Block::mCake->mID) {
							if (c.mPlayer && !c.mPlayer->mAbilities.mInstabuild && c.mPlayer->isHungry()) {
								Block::mCake->use(*c.mPlayer, hitPos);
								gGuiContext.health = c.mPlayer->getHealth();
								rebuildChunksForBlock(hitPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
								SoundEngine::playEntitySound("eat", "player", hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f);
								c.triggerSwing();
								handledRightClick = true;
							}
						} else if (Block::mNetherReactor && fb.id == Block::mNetherReactor->mID) {
							std::string reactorMsg;
							if (NetherReactorBlock::activateReactor(region, hitPos, Vec3(c.mPos.x, c.mPos.y - c.mHeightOffset, c.mPos.z), gGuiContext.isCreative, reactorMsg)) {
								updateLightingAndRebuildChunks(region, hitPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							}
							if (!reactorMsg.empty()) {
								gGuiContext.addChatMessage(reactorMsg);
							}
							c.triggerSwing();
							handledRightClick = true;
						} else if (Block::mRedStoneOre && fb.id == Block::mRedStoneOre->mID) {
							region.setBlockAndData(hitPos, FullBlock(Block::mLitRedStoneOre->mID, 0), Block::UPDATE_ALL);
							if (auto* tq = region.getTickQueue(hitPos)) {
								tq->add(region, hitPos, Block::mLitRedStoneOre->mID, 30);
							}
							updateLightingAndRebuildChunks(region, hitPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
						} else if (hitBlk && hitBlk->hasProperty(BlockProperty::Door) && !hitBlk->getMaterial().isType(MaterialType::Metal)) {
							const DoorBlock* door = static_cast<const DoorBlock*>(hitBlk);
							bool wasOpen = door->isOpen(region, hitPos);
							door->setOpen(region, hitPos, !wasOpen, nullptr);
							BlockPos secondPos;
							if (door->getSecondPart(region, hitPos, secondPos)) {
								rebuildChunksForBlock(secondPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							}
							rebuildChunksForBlock(hitPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							SoundEngine::playEvent((ParticleSystem::rand01() < 0.5f) ? "random.door_open" : "random.door_close",
							                       hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f,
							                       1.0f, 0.9f + ParticleSystem::rand01() * 0.1f);
							c.triggerSwing();
							handledRightClick = true;
						} else if (hitBlk && hitBlk->hasProperty(BlockProperty::Trap) && !hitBlk->getMaterial().isType(MaterialType::Metal)) {
							const TrapDoorBlock* trap = static_cast<const TrapDoorBlock*>(hitBlk);
							bool wasOpen = hitBlk->getBlockState(BlockState::OpenBit).getBool(fb.data);
							trap->setOpen(region, hitPos, !wasOpen);
							rebuildChunksForBlock(hitPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							SoundEngine::playEvent((ParticleSystem::rand01() < 0.5f) ? "random.door_open" : "random.door_close",
							                       hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f,
							                       1.0f, 0.9f + ParticleSystem::rand01() * 0.1f);
							c.triggerSwing();
							handledRightClick = true;
						} else if (hitBlk && hitBlk->hasProperty(BlockProperty::FenceGate)) {
							DataID newData = fb.data;
							bool wasOpen = hitBlk->getBlockState(BlockState::OpenBit).getBool(newData);
							if (wasOpen) {
								hitBlk->getBlockState(BlockState::OpenBit).set(newData, false);
							} else {
								int dir = 0;
								if (std::abs(c.cameraMoveFront.z) >= std::abs(c.cameraMoveFront.x)) {
									dir = (c.cameraMoveFront.z >= 0.0f) ? 0 : 2;
								} else {
									dir = (c.cameraMoveFront.x >= 0.0f) ? 3 : 1;
								}
								int curDir = hitBlk->getBlockState(BlockState::Direction).get<int>(newData);
								if (curDir == ((dir + 2) % 4)) {
									hitBlk->getBlockState(BlockState::Direction).set(newData, dir);
								}
								hitBlk->getBlockState(BlockState::OpenBit).set(newData, true);
							}
							region.setBlockAndData(hitPos, FullBlock(fb.id, newData), Block::UPDATE_ALL);
							rebuildChunksForBlock(hitPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							SoundEngine::playEvent((ParticleSystem::rand01() < 0.5f) ? "random.door_open" : "random.door_close",
							                       hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f,
							                       1.0f, 0.9f + ParticleSystem::rand01() * 0.1f);
							c.triggerSwing();
							handledRightClick = true;
						} else if (Block::mBed && fb.id == Block::mBed->mID && !region.getDimension().mayRespawn()) {
							// MCPE 1.0.2.1 BedBlock::use: beds explode in Nether & The End (radius 5.0 with fire)
							BlockPos bedCenter = hitPos;
							region.removeBlock(bedCenter);
							rebuildChunksForBlock(bedCenter, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							Vec3 expPos(bedCenter.x + 0.5f, bedCenter.y + 0.5f, bedCenter.z + 0.5f);
							performExplosion(region, expPos, 5.0f, 0.5f, true, true, EntityDamageCause::BlockExplosion);
							c.triggerSwing();
							handledRightClick = true;
						} else if (hitBlk && c.mPlayer && (
						           (Block::mLever && hitBlk == Block::mLever) ||
						           (Block::mStoneButton && hitBlk == Block::mStoneButton) ||
						           (Block::mWoodButton && hitBlk == Block::mWoodButton) ||
						           (Block::mUnpoweredRepeater && hitBlk == Block::mUnpoweredRepeater) ||
						           (Block::mPoweredRepeater && hitBlk == Block::mPoweredRepeater) ||
						           (Block::mUnpoweredComparator && hitBlk == Block::mUnpoweredComparator) ||
						           (Block::mPoweredComparator && hitBlk == Block::mPoweredComparator) ||
						           (Block::mNote && hitBlk == Block::mNote) ||
						           (Block::mDaylightDetector && hitBlk == Block::mDaylightDetector) ||
						           (Block::mDaylightDetectorInverted && hitBlk == Block::mDaylightDetectorInverted) ||
						           (Block::mCauldron && hitBlk == Block::mCauldron) ||
						           (Block::mFlowerPot && hitBlk == Block::mFlowerPot) ||
						           (Block::mItemFrame && hitBlk == Block::mItemFrame) ||
						           (Block::mEndPortalFrame && hitBlk == Block::mEndPortalFrame) ||
						           (Block::mDragonEgg && hitBlk == Block::mDragonEgg))) {
							if (hitBlk->use(*c.mPlayer, hitPos)) {
								if (!gGuiContext.isCreative && !held.isNull() && held.getStackSize() <= 0) held.setNull();
								if (Block::mLever && hitBlk == Block::mLever) {
									bool isNowOpen = hitBlk->getBlockState(BlockState::OpenBit).getBool(region.getData(hitPos));
									SoundEngine::playEvent("random.click", hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f,
									                       0.3f, isNowOpen ? 0.6f : 0.5f);
								} else if ((Block::mUnpoweredRepeater && hitBlk == Block::mUnpoweredRepeater) ||
								           (Block::mPoweredRepeater && hitBlk == Block::mPoweredRepeater)) {
									SoundEngine::playEvent("random.click", hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f, 0.3f, 0.5f);
								} else if ((Block::mUnpoweredComparator && hitBlk == Block::mUnpoweredComparator) ||
								           (Block::mPoweredComparator && hitBlk == Block::mPoweredComparator)) {
									bool isSub = hitBlk->getBlockState(BlockState::OutputSubtractBit).getBool(region.getData(hitPos));
									SoundEngine::playEvent("random.click", hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f,
									                       0.3f, isSub ? 0.55f : 0.5f);
								} else if (Block::mEndPortalFrame && hitBlk == Block::mEndPortalFrame) {
									for (int ex = -4; ex <= 4; ex += 4) {
										for (int ez = -4; ez <= 4; ez += 4) {
											rebuildChunksForBlock(BlockPos(hitPos.x + ex, hitPos.y, hitPos.z + ez), rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
										}
									}
								}
								rebuildChunksForBlock(hitPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
								c.triggerSwing();
								handledRightClick = true;
							}
						} else if (openInteractiveBlockScreen(region, hitPos, fb.id, gGuiContext, &mobManager.mobs, &c.mPos)) {
							c.triggerSwing();
							handledRightClick = true;
						}
						flushWorldChangedBlocks(region);
					}

					// Paso 3: Item::useOn (si hay bloque o líquido y !handledRightClick)
					HitResult useHit = targetHit;
					bool hasUseHit = hasTargetHit;
					if (!handledRightClick && !held.isNull() && held.getStackSize() > 0 && held.isLiquidClipItem()) {
						useHit = region.clip(rayStart, rayEnd, true, false, 32, false);
						hasUseHit = (useHit.isHit() && useHit.isTile()) || useHit.isHitLiquid();
					}

					if (!handledRightClick && !held.isNull() && held.getStackSize() > 0 && Item::mGlass_bottle && held.getId() == Item::mGlass_bottle->getId() && c.mPlayer && Item::mDragon_breath) {
						auto& clouds = ProjectileTntSystem::getAreaEffectClouds();
						const Vec3 playerPosVec(c.mPos.x, c.mPos.y - c.mHeightOffset, c.mPos.z);
						for (size_t ci = 0; ci < clouds.size(); ++ci) {
							auto& cl = clouds[ci];
							if (!cl.isDragonBreath) continue;
							float curR = cl.radius + (cl.minRadius - cl.radius) * std::clamp(cl.age / cl.duration, 0.0f, 1.0f);
							if ((playerPosVec - Vec3(cl.x, cl.y, cl.z)).length() <= curR + 2.5f) {
								if (!gGuiContext.isCreative) {
									held.remove(1);
									if (held.getStackSize() <= 0) held.setNull();
								}
								gGuiContext.addItemToInventory(ItemInstance(Item::mDragon_breath, 1, 0));
								SoundEngine::playEvent("random.drink", c.mPos.x, c.mPos.y, c.mPos.z, 0.8f, 1.0f);
								cl.radius -= 1.0f;
								if (cl.radius < 0.5f) {
									clouds[ci] = clouds.back();
									clouds.pop_back();
								}
								c.triggerSwing();
								handledRightClick = true;
								break;
							}
						}
					}

					if (!handledRightClick && hasUseHit && !held.isNull() && held.getStackSize() > 0) {
						sWorldTickChangedBlocks.clear();
						const Block* doorBlockToPlace = nullptr;
						int hid = held.getId();
						if (Item::mDoor_wood && hid == Item::mDoor_wood->getId()) doorBlockToPlace = Block::mWoodenDoor;
						else if (Item::mDoor_spruce && hid == Item::mDoor_spruce->getId()) doorBlockToPlace = Block::mWoodenDoorSpruce;
						else if (Item::mDoor_birch && hid == Item::mDoor_birch->getId()) doorBlockToPlace = Block::mWoodenDoorBirch;
						else if (Item::mDoor_jungle && hid == Item::mDoor_jungle->getId()) doorBlockToPlace = Block::mWoodenDoorJungle;
						else if (Item::mDoor_acacia && hid == Item::mDoor_acacia->getId()) doorBlockToPlace = Block::mWoodenDoorAcacia;
						else if (Item::mDoor_darkoak && hid == Item::mDoor_darkoak->getId()) doorBlockToPlace = Block::mWoodenDoorDarkOak;
						else if (Item::mDoor_iron && hid == Item::mDoor_iron->getId()) doorBlockToPlace = Block::mIronDoor;

						if (doorBlockToPlace) {
							BlockPos hitPos = useHit.getBlock();
							FacingID face = useHit.getFacing();
							if (face == Facing::UP) {
								BlockPos lowerPos = hitPos.above();
								BlockPos upperPos = lowerPos.above();
								auto isRepl = [&](const BlockPos& bp) {
									if (bp.y < 1 || bp.y >= static_cast<int>(region.getDimension().getHeight()) - 1) return false;
									BlockID eid = region.getBlockID(bp);
									const Block* eb = Block::mBlocks[eid];
									return eid == 0 || (eb && eb->getMaterial().isReplaceable());
								};
								if (isRepl(lowerPos) && isRepl(upperPos) && region.isSolidBlockingBlock(hitPos)) {
									int dir = 0;
									if (std::abs(c.cameraMoveFront.z) >= std::abs(c.cameraMoveFront.x)) {
										dir = (c.cameraMoveFront.z >= 0.0f) ? 1 : 3;
									} else {
										dir = (c.cameraMoveFront.x >= 0.0f) ? 0 : 2;
									}
									DataID lowerData = 0;
									doorBlockToPlace->getBlockState(BlockState::Direction).set(lowerData, dir);
									DataID upperData = 0;
									doorBlockToPlace->getBlockState(BlockState::UpperBlockBit).set(upperData, 1);
									if (region.setBlockAndData(lowerPos, FullBlock(doorBlockToPlace->mID, lowerData), Block::UPDATE_ALL) &&
									    region.setBlockAndData(upperPos, FullBlock(doorBlockToPlace->mID, upperData), Block::UPDATE_ALL)) {
										playBlockSoundEvent("place", doorBlockToPlace->mID, lowerPos.x + 0.5f, lowerPos.y + 0.5f, lowerPos.z + 0.5f);
										c.triggerSwing();
										if (!gGuiContext.isCreative) {
											held.remove(1);
											if (held.getStackSize() <= 0) held.setNull();
										}
										updateLightingAndRebuildChunks(region, lowerPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
										rebuildChunksForBlock(upperPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
										handledRightClick = true;
									}
								}
							}
						}
					}

					if (!handledRightClick && hasUseHit && !held.isNull() && held.getStackSize() > 0 &&
					    Item::mBed && Block::mBed && held.getId() == Item::mBed->getId()) {
						BlockPos hitPos = useHit.getBlock();
						FacingID face = useHit.getFacing();
						if (face == Facing::UP) {
							BlockPos footPos = hitPos + Facing::DIRECTION[face];
							int dir = 0;
							if (std::abs(c.cameraMoveFront.z) >= std::abs(c.cameraMoveFront.x)) {
								dir = (c.cameraMoveFront.z >= 0.0f) ? 0 : 2;
							} else {
								dir = (c.cameraMoveFront.x >= 0.0f) ? 3 : 1;
							}
							BlockPos headPos(footPos.x + BedBlock::HEAD_DIRECTION_OFFSETS[dir][0],
							                 footPos.y,
							                 footPos.z + BedBlock::HEAD_DIRECTION_OFFSETS[dir][1]);
							auto isRepl = [&](const BlockPos& bp) {
								if (bp.y < 0 || bp.y >= static_cast<int>(region.getDimension().getHeight())) return false;
								BlockID eid = region.getBlockID(bp);
								const Block* eb = Block::mBlocks[eid];
								return eid == 0 || (eb && eb->getMaterial().isReplaceable());
							};
							if (isRepl(footPos) && isRepl(headPos) &&
							    region.isSolidBlockingBlock(footPos.below()) && region.isSolidBlockingBlock(headPos.below())) {
								AABB footBB(footPos.x, footPos.y, footPos.z, footPos.x + 1.0f, footPos.y + 0.5625f, footPos.z + 1.0f);
								AABB headBB(headPos.x, headPos.y, headPos.z, headPos.x + 1.0f, headPos.y + 0.5625f, headPos.z + 1.0f);
								if (!footBB.intersects(c.mBB) && !headBB.intersects(c.mBB)) {
									DataID footData = 0;
									Block::mBed->getBlockState(BlockState::Direction).set(footData, dir);
									DataID headData = footData;
									Block::mBed->getBlockState(BlockState::HeadPieceBit).set(headData, 1);
									if (region.setBlockAndData(footPos, FullBlock(Block::mBed->mID, footData), Block::UPDATE_ALL) &&
									    region.setBlockAndData(headPos, FullBlock(Block::mBed->mID, headData), Block::UPDATE_ALL)) {
										playBlockSoundEvent("place", Block::mBed->mID, footPos.x + 0.5f, footPos.y + 0.5f, footPos.z + 0.5f);
										c.triggerSwing();
										if (!gGuiContext.isCreative) {
											held.remove(1);
											if (held.getStackSize() <= 0) held.setNull();
										}
										updateLightingAndRebuildChunks(region, footPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
										rebuildChunksForBlock(headPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
										handledRightClick = true;
									}
								}
							}
						}
					}

					if (!handledRightClick && hasUseHit && !held.isNull() && held.getStackSize() > 0 &&
					    Item::mSign && held.getId() == Item::mSign->getId()) {
						BlockPos hitPos = useHit.getBlock();
						FacingID face = useHit.getFacing();
						if (face != Facing::DOWN && face < Facing::MAX) {
							BlockPos placePos = hitPos + Facing::DIRECTION[face];
							if (placePos.y >= 0 && placePos.y < static_cast<int>(region.getDimension().getHeight())) {
								BlockID existingId = region.getBlockID(placePos);
								const Block* existingBlock = Block::mBlocks[existingId];
								bool canReplace = (existingId == 0) || (existingBlock && existingBlock->getMaterial().isReplaceable());
								if (canReplace && region.getMaterial(hitPos).isSolid()) {
									const Block* signBlock = (face == Facing::UP) ? Block::mSign : Block::mWallSign;
									if (signBlock) {
										DataID signData = 0;
										if (face == Facing::UP) {
											float deg = static_cast<float>(c.yaw) - 90.0f;
											int rot16 = Math::floor(((deg + 180.0f) * 16.0f / 360.0f) + 0.5f) & 15;
											signData = static_cast<DataID>(rot16);
										} else {
											signBlock->getBlockState(BlockState::FacingDirection).set(signData, face);
										}
										if (region.setBlockAndData(placePos, FullBlock(signBlock->mID, signData), Block::UPDATE_ALL)) {
											playBlockSoundEvent("place", signBlock->mID, placePos.x + 0.5f, placePos.y + 0.5f, placePos.z + 0.5f);
											c.triggerSwing();
											if (!gGuiContext.isCreative) {
												held.remove(1);
												if (held.getStackSize() <= 0) held.setNull();
											}
											updateLightingAndRebuildChunks(region, placePos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
											if (BlockEntity* be = region.getBlockEntity(placePos); be && be->isType(BlockEntityType::Sign)) {
												ScreenFactory::openTextEdit(&gGuiContext, static_cast<SignBlockEntity*>(be));
											}
											handledRightClick = true;
										}
									}
								}
							}
						}
					}

					if (!handledRightClick && hasUseHit && Item::mMobPlacer && !held.isNull() && held.getStackSize() > 0 && held.getItem() == Item::mMobPlacer) {
						BlockPos hitPos = useHit.getBlock();
						FacingID face = useHit.getFacing();
						MobType eggType = MobType::Pig;
						EntityType eggEntType = EntityType::Undefined;
						bool validEgg = true;
						switch (held.getAuxValue()) {
							case 10: eggType = MobType::Chicken; eggEntType = EntityType::Chicken; break;
							case 11: eggType = MobType::Cow; eggEntType = EntityType::Cow; break;
							case 12: eggType = MobType::Pig; eggEntType = EntityType::Pig; break;
							case 13: eggType = MobType::Sheep; eggEntType = EntityType::Sheep; break;
							case 14: eggType = MobType::Wolf; eggEntType = EntityType::Wolf; break;
							case 15: eggType = MobType::Villager; eggEntType = EntityType::Villager; break;
							case 16: eggType = MobType::MushroomCow; eggEntType = EntityType::MushroomCow; break;
							case 17: eggType = MobType::Squid; eggEntType = EntityType::Squid; break;
							case 18: eggType = MobType::Rabbit; eggEntType = EntityType::Rabbit; break;
							case 19: eggType = MobType::Bat; eggEntType = EntityType::Bat; break;
							case 20: eggType = MobType::IronGolem; eggEntType = EntityType::IronGolem; break;
							case 21: eggType = MobType::SnowGolem; eggEntType = EntityType::SnowGolem; break;
							case 22: eggType = MobType::Ocelot; eggEntType = EntityType::Ocelot; break;
							case 23: eggType = MobType::Horse; eggEntType = EntityType::Horse; break;
							case 24: eggType = MobType::Donkey; eggEntType = EntityType::Donkey; break;
							case 25: eggType = MobType::Mule; eggEntType = EntityType::Mule; break;
							case 26: eggType = MobType::SkeletonHorse; eggEntType = EntityType::SkeletonHorse; break;
							case 27: eggType = MobType::ZombieHorse; eggEntType = EntityType::ZombieHorse; break;
							case 28: eggType = MobType::PolarBear; eggEntType = EntityType::PolarBear; break;
							case 32: eggType = MobType::Zombie; eggEntType = EntityType::Zombie; break;
							case 33: eggType = MobType::Creeper; eggEntType = EntityType::Creeper; break;
							case 34: eggType = MobType::Skeleton; eggEntType = EntityType::Skeleton; break;
							case 35: eggType = MobType::Spider; eggEntType = EntityType::Spider; break;
							case 36: eggType = MobType::PigZombie; eggEntType = EntityType::PigZombie; break;
							case 37: eggType = MobType::Slime; eggEntType = EntityType::Slime; break;
							case 38: eggType = MobType::EnderMan; eggEntType = EntityType::EnderMan; break;
							case 39: eggType = MobType::Silverfish; eggEntType = EntityType::Silverfish; break;
							case 40: eggType = MobType::CaveSpider; eggEntType = EntityType::CaveSpider; break;
							case 41: eggType = MobType::Ghast; eggEntType = EntityType::Ghast; break;
							case 42: eggType = MobType::LavaSlime; eggEntType = EntityType::LavaSlime; break;
							case 43: eggType = MobType::Blaze; eggEntType = EntityType::Blaze; break;
							case 44: eggType = MobType::ZombieVillager; eggEntType = EntityType::ZombieVillager; break;
							case 45: eggType = MobType::Witch; eggEntType = EntityType::Witch; break;
							case 46: eggType = MobType::Stray; eggEntType = EntityType::Stray; break;
							case 47: eggType = MobType::Husk; eggEntType = EntityType::Husk; break;
							case 48: eggType = MobType::WitherSkeleton; eggEntType = EntityType::WitherSkeleton; break;
							case 49: eggType = MobType::Guardian; eggEntType = EntityType::Guardian; break;
							case 50: eggType = MobType::ElderGuardian; eggEntType = EntityType::ElderGuardian; break;
							case 54: eggType = MobType::Shulker; eggEntType = EntityType::Shulker; break;
							case 55: eggType = MobType::Endermite; eggEntType = EntityType::Endermite; break;
							default: validEgg = false; break;
						}
						if (validEgg && Block::mMobSpawner && region.getBlockID(hitPos) == Block::mMobSpawner->mID) {
							if (BlockEntity* be = region.getBlockEntity(hitPos); be && be->isType(BlockEntityType::MobSpawner)) {
								static_cast<MobSpawnerBlockEntity*>(be)->getSpawner().setEntityId(eggEntType);
								be->setChanged();
								region.fireBlockEntityChanged(*be);
								if (!gGuiContext.isCreative) {
									held.remove(1);
									if (held.getStackSize() <= 0) held.setNull();
								}
								c.triggerSwing();
								handledRightClick = true;
							}
						} else if (validEgg && face < Facing::MAX) {
							BlockPos spawnBlock = region.getMaterial(hitPos).isLiquid() ? hitPos : (hitPos + Facing::DIRECTION[face]);
							float yOff = (face == Facing::UP && Block::mFence && region.getBlockID(hitPos) == Block::mFence->mID) ? 0.5f : 0.0f;
							if (mobManager.spawnMobAt(eggType, spawnBlock.x + 0.5f, spawnBlock.y + yOff, spawnBlock.z + 0.5f)) {
								if (!gGuiContext.isCreative) {
									held.remove(1);
									if (held.getStackSize() <= 0) held.setNull();
								}
								c.triggerSwing();
								handledRightClick = true;
							}
						}
					}

					if (!handledRightClick && hasUseHit && !held.isNull() && held.getStackSize() > 0) {
						BlockPos hitPos = useHit.getBlock();
						FacingID face = useHit.getFacing();
						int hid = held.getId();
						const int dyeAux = held.getAuxValue();
						const bool isEmptyBucket = (Item::mBucket && hid == Item::mBucket->getId() && dyeAux == 0);
						const bool isBottle = (Item::mGlass_bottle && hid == Item::mGlass_bottle->getId());
						const bool isBoat = (Item::mBoat && hid == Item::mBoat->getId());
						const bool isWaterlily = (Block::mWaterlily && held.isBlock() && held.getBlock() == Block::mWaterlily);
						if (useHit.isHitLiquid() && (isBoat || isEmptyBucket || isBottle || isWaterlily)) {
							hitPos = useHit.getLiquid();
							face = useHit.getLiquidFacing();
						}
						BlockPos placePos = (face < Facing::MAX) ? (hitPos + Facing::DIRECTION[face]) : hitPos;
						float clickX = useHit.getPos().x - static_cast<float>(hitPos.x);
						float clickY = useHit.getPos().y - static_cast<float>(hitPos.y);
						float clickZ = useHit.getPos().z - static_cast<float>(hitPos.z);

						if (Item::mFlintAndSteel && hid == Item::mFlintAndSteel->getId() && face < Facing::MAX) {
							const int maxBuildY = static_cast<int>(region.getDimension().getHeight()) - 1;
							if (placePos.y >= 1 && placePos.y < maxBuildY && region.getBlockID(placePos) == BlockID::AIR && Block::mFire) {
								region.setBlockAndData(placePos, FullBlock(Block::mFire->mID, 0), Block::UPDATE_ALL);
								SoundEngine::playIndividualEvent("ignite", placePos.x + 0.5f, placePos.y + 0.5f, placePos.z + 0.5f);
								c.triggerSwing();
								if (!gGuiContext.isCreative) {
									int nextAux = static_cast<int>(held.getAuxValue()) + 1;
									if (nextAux > 64) {
										held.setNull();
										SoundEngine::playIndividualEvent("break", c.mPos.x, c.mPos.y, c.mPos.z);
									} else {
										held.setAuxValue(static_cast<short>(nextAux));
									}
								}
								updateLightingAndRebuildChunks(region, placePos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
								if (Block::mPortal && region.getBlockID(placePos) == Block::mPortal->mID) {
									for (int px = -3; px <= 3; px += 3) {
										for (int pz = -3; pz <= 3; pz += 3) {
											rebuildChunksForBlock(BlockPos(placePos.x + px, placePos.y + 1, placePos.z + pz), rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
										}
									}
								}
								handledRightClick = true;
							}
						} else if (Item::mFireCharge && hid == Item::mFireCharge->getId() && face < Facing::MAX && c.mPlayer &&
						           held.useOn(*c.mPlayer, hitPos.x, hitPos.y, hitPos.z, face, clickX, clickY, clickZ)) {
							if (held.getStackSize() <= 0) held.setNull();
							updateLightingAndRebuildChunks(region, placePos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							c.triggerSwing();
							handledRightClick = true;
						} else if (Item::mBucket && hid == Item::mBucket->getId()) {
							int baux = held.getAuxValue();
							if (baux == 0 && face < Facing::MAX) {
								if (c.mPlayer && held.useOn(*c.mPlayer, hitPos.x, hitPos.y, hitPos.z, face, clickX, clickY, clickZ)) {
									bool isLava = (held.getAuxValue() == 10);
									SoundEngine::playIndividualEvent(isLava ? "bucket.fill.lava" : "bucket.fill.water",
									                                 hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f);
									if (held.getStackSize() <= 0) held.setNull();
									updateLightingAndRebuildChunks(region, hitPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
									c.triggerSwing();
									handledRightClick = true;
								}
							} else if ((baux == 8 || baux == 10) && face < Facing::MAX && c.mPlayer) {
								bool ultraWarmWater = (baux == 8 && region.getDimension().isUltraWarm());
								if (held.useOn(*c.mPlayer, hitPos.x, hitPos.y, hitPos.z, face, clickX, clickY, clickZ)) {
									if (ultraWarmWater) {
										SoundEngine::playEvent("random.fizz", placePos.x + 0.5f, placePos.y + 0.5f, placePos.z + 0.5f, 0.7f, 2.0f);
										for (int sk = 0; sk < 8; ++sk) {
											ParticleSystem::spawnSmoke(placePos.x + ParticleSystem::rand01(), placePos.y + 0.5f, placePos.z + ParticleSystem::rand01(), 0.0f, 0.06f, 0.0f, 120, &region);
										}
									} else {
										SoundEngine::playIndividualEvent(baux == 10 ? "bucket.empty.lava" : "bucket.empty.water",
										                                 placePos.x + 0.5f, placePos.y + 0.5f, placePos.z + 0.5f);
									}
									updateLightingAndRebuildChunks(region, placePos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
									c.triggerSwing();
									handledRightClick = true;
								}
							}
						} else if (Item::mGlass_bottle && hid == Item::mGlass_bottle->getId() && c.mPlayer) {
							if (held.useOn(*c.mPlayer, hitPos.x, hitPos.y, hitPos.z, face, clickX, clickY, clickZ)) {
								if (held.getStackSize() <= 0) held.setNull();
								SoundEngine::playEvent("random.splash", hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f, 0.5f, 1.0f);
								c.triggerSwing();
								handledRightClick = true;
							}
						} else if (Item::mBoat && hid == Item::mBoat->getId()) {
							float sx = 0.0f, sy = 0.0f, sz = 0.0f;
							bool canSpawn = false;
							if (useHit.isHitLiquid()) {
								BlockPos lp = useHit.getLiquid();
								sx = lp.x + 0.5f;
								sy = static_cast<float>(lp.y) + 0.76f;
								sz = lp.z + 0.5f;
								canSpawn = true;
							} else if (useHit.isHit() && useHit.isTile() && face < Facing::MAX) {
								sx = placePos.x + 0.5f;
								sy = static_cast<float>(placePos.y) + 0.05f;
								sz = placePos.z + 0.5f;
								canSpawn = true;
							}
							if (canSpawn) {
								BoatSystem::spawnBoat(sx, sy, sz, held.getAuxValue(), static_cast<float>(c.yaw) - 90.0f);
								if (!gGuiContext.isCreative) {
									held.remove(1);
									if (held.getStackSize() <= 0) held.setNull();
								}
								c.triggerSwing();
								handledRightClick = true;
							}
						} else if (Item::mEndCrystal && hid == Item::mEndCrystal->getId() && c.mPlayer &&
						           held.useOn(*c.mPlayer, hitPos.x, hitPos.y, hitPos.z, face, clickX, clickY, clickZ)) {
							const float ecx = hitPos.x + 0.5f;
							const float ecy = static_cast<float>(hitPos.y) + 1.0f;
							const float ecz = hitPos.z + 0.5f;
							bool alreadyCrystalHere = false;
							for (const auto& ec : ProjectileTntSystem::getEndCrystals()) {
								const float dx = ec.x - ecx;
								const float dy = ec.y - ecy;
								const float dz = ec.z - ecz;
								if (dx * dx + dy * dy + dz * dz < 0.25f) {
									alreadyCrystalHere = true;
									break;
								}
							}
							if (!alreadyCrystalHere) {
								if (held.getStackSize() <= 0) held.setNull();
								ProjectileTntSystem::spawnEndCrystal(ecx, ecy, ecz);
								if (curDimId == DimensionId::TheEnd) {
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
										SoundEngine::playEvent("mob.enderdragon.growl",
										                       gEndDragonFight.podiumPos.x + 0.5f,
										                       gEndDragonFight.podiumPos.y + 2.0f,
										                       gEndDragonFight.podiumPos.z + 0.5f, 2.0f, 1.0f);
									}
								}
								c.triggerSwing();
								handledRightClick = true;
							} else if (!gGuiContext.isCreative) {
								held.add(1);
							}
						} else if (Item::mSkull && hid == Item::mSkull->getId() && c.mPlayer &&
						           held.useOn(*c.mPlayer, hitPos.x, hitPos.y, hitPos.z, face, clickX, clickY, clickZ)) {
							if (held.getStackSize() <= 0) held.setNull();
							playBlockSoundEvent("place", Block::mSkull ? Block::mSkull->mID : BlockID(144), placePos.x + 0.5f, placePos.y + 0.5f, placePos.z + 0.5f);
							// WitherBoss T-pattern summon: 3 Wither skulls atop 4 SoulSand T
							if (gGuiOptions.difficulty > 0 && placePos.y >= 2 && Block::mSkull && Block::mSoulSand) {
								auto isWitherSkullAt = [&](const BlockPos& p) -> bool {
									if (region.getBlockID(p) != Block::mSkull->mID) return false;
									BlockEntity* be = region.getBlockEntity(p);
									auto* sbe = dynamic_cast<SkullBlockEntity*>(be);
									return sbe && sbe->getSkullType() == SkullBlockEntity::SkullType::WITHER;
								};
								bool summoned = false;
								for (int axis = 0; axis < 2 && !summoned; ++axis) {
									const int dx = (axis == 0) ? 1 : 0;
									const int dz = (axis == 1) ? 1 : 0;
									for (int cOff = -1; cOff <= 1 && !summoned; ++cOff) {
										const BlockPos mid(placePos.x + dx * cOff, placePos.y, placePos.z + dz * cOff);
										const BlockPos sL(mid.x - dx, mid.y, mid.z - dz);
										const BlockPos sR(mid.x + dx, mid.y, mid.z + dz);
										if (!isWitherSkullAt(sL) || !isWitherSkullAt(mid) || !isWitherSkullAt(sR)) continue;
										const BlockPos bL(mid.x - dx, mid.y - 1, mid.z - dz);
										const BlockPos bC(mid.x,      mid.y - 1, mid.z);
										const BlockPos bR(mid.x + dx, mid.y - 1, mid.z + dz);
										const BlockPos stem(mid.x,    mid.y - 2, mid.z);
										const BlockPos airL(mid.x - dx, mid.y - 2, mid.z - dz);
										const BlockPos airR(mid.x + dx, mid.y - 2, mid.z + dz);
										if (region.getBlockID(bL) == Block::mSoulSand->mID &&
										    region.getBlockID(bC) == Block::mSoulSand->mID &&
										    region.getBlockID(bR) == Block::mSoulSand->mID &&
										    region.getBlockID(stem) == Block::mSoulSand->mID &&
										    region.getBlockID(airL) == BlockID::AIR &&
										    region.getBlockID(airR) == BlockID::AIR) {
											region.setBlockAndData(sL, FullBlock::AIR, Block::UPDATE_ALL);
											region.setBlockAndData(mid, FullBlock::AIR, Block::UPDATE_ALL);
											region.setBlockAndData(sR, FullBlock::AIR, Block::UPDATE_ALL);
											region.setBlockAndData(bL, FullBlock::AIR, Block::UPDATE_ALL);
											region.setBlockAndData(bC, FullBlock::AIR, Block::UPDATE_ALL);
											region.setBlockAndData(bR, FullBlock::AIR, Block::UPDATE_ALL);
											region.setBlockAndData(stem, FullBlock::AIR, Block::UPDATE_ALL);
											mobManager.spawnMobAt(MobType::WitherBoss,
											                      static_cast<float>(stem.x) + 0.5f,
											                      static_cast<float>(stem.y),
											                      static_cast<float>(stem.z) + 0.5f);
											summoned = true;
										}
									}
								}
							}
							updateLightingAndRebuildChunks(region, placePos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							c.triggerSwing();
							handledRightClick = true;
						} else if (Item::mDye_powder && hid == Item::mDye_powder->getId() && c.mPlayer &&
						           held.useOn(*c.mPlayer, hitPos.x, hitPos.y, hitPos.z, face, clickX, clickY, clickZ)) {
							if (held.getStackSize() <= 0) held.setNull();
							if (dyeAux == 15) {
								for (int pk = 0; pk < 6; ++pk) {
									ParticleSystem::spawnWitchSpell(hitPos.x + ParticleSystem::rand01(), hitPos.y + 0.6f, hitPos.z + ParticleSystem::rand01(), &region);
								}
							}
							updateLightingAndRebuildChunks(region, hitPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							c.triggerSwing();
							handledRightClick = true;
						} else if (Item::mPainting && hid == Item::mPainting->getId() && face < Facing::MAX) {
							if (PaintingSystem::tryPlacePainting(region, hitPos, face)) {
								SoundEngine::playBlockSound("place", "wood", hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f);
								c.triggerSwing();
								if (!gGuiContext.isCreative) {
									held.remove(1);
									if (held.getStackSize() <= 0) held.setNull();
								}
								handledRightClick = true;
							}
						} else if (Item::mRedStone && hid == Item::mRedStone->getId() && face < Facing::MAX) {
							BlockID eid = region.getBlockID(placePos);
							const Block* eb = Block::mBlocks[eid];
							if ((eid == BlockID::AIR || (eb && eb->getMaterial().isReplaceable())) &&
								Block::mRedStoneDust && Block::mRedStoneDust->mayPlace(region, placePos)) {
								region.setBlockAndData(placePos, FullBlock(Block::mRedStoneDust->mID, 0), Block::UPDATE_ALL);
								playBlockSoundEvent("place", Block::mRedStoneDust->mID, placePos.x + 0.5f, placePos.y + 0.5f, placePos.z + 0.5f);
								c.triggerSwing();
								if (!gGuiContext.isCreative) {
									held.remove(1);
									if (held.getStackSize() <= 0) held.setNull();
								}
								updateLightingAndRebuildChunks(region, placePos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
								handledRightClick = true;
							}
						} else if (const MinecartItem* mcItem = dynamic_cast<const MinecartItem*>(held.getItem())) {
							if (BaseRailBlock::isRail(region, hitPos)) {
								MinecartSystem::spawnMinecart(hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f, mcItem->getMinecartType());
								c.triggerSwing();
								if (!gGuiContext.isCreative) {
									held.remove(1);
									if (held.getStackSize() <= 0) held.setNull();
								}
								handledRightClick = true;
							}
						} else if ((Item::mHoe_wood && hid == Item::mHoe_wood->getId()) ||
						           (Item::mHoe_stone && hid == Item::mHoe_stone->getId()) ||
						           (Item::mHoe_iron && hid == Item::mHoe_iron->getId()) ||
						           (Item::mHoe_diamond && hid == Item::mHoe_diamond->getId()) ||
						           (Item::mHoe_gold && hid == Item::mHoe_gold->getId())) {
							BlockID hbId = region.getBlockID(hitPos);
							if ((hbId == Block::mGrass->mID || hbId == Block::mDirt->mID) &&
							    region.getBlockID(hitPos.above()) == BlockID::AIR && face != Facing::DOWN) {
								region.setBlockAndData(hitPos, FullBlock(Block::mFarmland->mID, 0), Block::UPDATE_ALL);
								playBlockSoundEvent("item.use.on", Block::mFarmland->mID, hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f);
								c.triggerSwing();
								if (hbId == Block::mGrass->mID && (std::rand() % 8) == 0 && !gGuiContext.isCreative) {
									const Item* seed = ((std::rand() % 15) == 0 && Item::mSeeds_beetroot) ? Item::mSeeds_beetroot : Item::mSeeds_wheat;
									if (seed) {
										spawnWorldItem(worldItems, ItemInstance(seed, 1, 0), Vec3(hitPos.x + 0.5f, hitPos.y + 1.1f, hitPos.z + 0.5f), Vec3(0, 2.0f, 0), 0.25f);
									}
								}
								if (!gGuiContext.isCreative) {
									int maxD = getItemMaxDurability(held);
									int nextAux = static_cast<int>(held.getAuxValue()) + 1;
									if (maxD > 0 && nextAux > maxD) {
										held.setNull();
										SoundEngine::playIndividualEvent("break", c.mPos.x, c.mPos.y, c.mPos.z);
									} else {
										held.setAuxValue(static_cast<short>(nextAux));
									}
								}
								rebuildChunksForBlock(hitPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
								handledRightClick = true;
							}
						} else if (((Item::mShovel_wood && hid == Item::mShovel_wood->getId()) ||
						            (Item::mShovel_stone && hid == Item::mShovel_stone->getId()) ||
						            (Item::mShovel_iron && hid == Item::mShovel_iron->getId()) ||
						            (Item::mShovel_diamond && hid == Item::mShovel_diamond->getId()) ||
						            (Item::mShovel_gold && hid == Item::mShovel_gold->getId())) && c.mPlayer &&
						           held.useOn(*c.mPlayer, hitPos.x, hitPos.y, hitPos.z, face, clickX, clickY, clickZ)) {
							playBlockSoundEvent("item.use.on", Block::mGrassPathBlock ? Block::mGrassPathBlock->mID : BlockID(2), hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f);
							if (held.getStackSize() <= 0) held.setNull();
							rebuildChunksForBlock(hitPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							c.triggerSwing();
							handledRightClick = true;
						} else if (dynamic_cast<const BlockPlanterItem*>(held.getItem()) && c.mPlayer &&
						           held.useOn(*c.mPlayer, hitPos.x, hitPos.y, hitPos.z, face, clickX, clickY, clickZ)) {
							if (held.getStackSize() <= 0) held.setNull();
							BlockID placedId = region.getBlockID(placePos);
							if (placedId == 0) placedId = region.getBlockID(hitPos);
							playBlockSoundEvent("place", placedId, placePos.x + 0.5f, placePos.y + 0.5f, placePos.z + 0.5f);
							updateLightingAndRebuildChunks(region, placePos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							c.triggerSwing();
							handledRightClick = true;
						} else if (((Block::mWaterlily && held.isBlock() && held.getBlock() == Block::mWaterlily) ||
						            (Block::mTopSnow && held.isBlock() && held.getBlock() == Block::mTopSnow)) &&
						           c.mPlayer && held.useOn(*c.mPlayer, hitPos.x, hitPos.y, hitPos.z, face, clickX, clickY, clickZ)) {
							if (held.getStackSize() <= 0) held.setNull();
							BlockPos targetRebuild = isWaterlily ? hitPos.above() : placePos;
							playBlockSoundEvent("place", region.getBlockID(targetRebuild), targetRebuild.x + 0.5f, targetRebuild.y + 0.5f, targetRebuild.z + 0.5f);
							updateLightingAndRebuildChunks(region, targetRebuild, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							c.triggerSwing();
							handledRightClick = true;
						} else if (c.mPlayer && held.getItem() && held.getItem()->isSeed() &&
						           held.useOn(*c.mPlayer, hitPos.x, hitPos.y, hitPos.z, face, 0.5f, 0.5f, 0.5f)) {
							BlockID placedCropId = region.getBlockID(hitPos.above());
							playBlockSoundEvent("place", placedCropId, hitPos.x + 0.5f, hitPos.y + 1.5f, hitPos.z + 0.5f);
							c.triggerSwing();
							if (held.getStackSize() <= 0) held.setNull();
							updateLightingAndRebuildChunks(region, hitPos.above(), rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							handledRightClick = true;
						} else {
							const Block* cropBlock = nullptr;
							bool needsFarmland = true;
							bool needsSoulSand = false;
							if (Item::mSeeds_wheat && hid == Item::mSeeds_wheat->getId()) cropBlock = Block::mWheatCrop;
							else if (Item::mSeeds_pumpkin && hid == Item::mSeeds_pumpkin->getId()) cropBlock = Block::mPumpkinStem;
							else if (Item::mSeeds_melon && hid == Item::mSeeds_melon->getId()) cropBlock = Block::mMelonStem;
							else if (Item::mSeeds_beetroot && hid == Item::mSeeds_beetroot->getId()) cropBlock = Block::mBeetrootCrop;
							else if (Item::mCarrot && hid == Item::mCarrot->getId()) cropBlock = Block::mCarrotCrop;
							else if (Item::mPotato && hid == Item::mPotato->getId()) cropBlock = Block::mPotatoCrop;
							else if (Item::mNether_wart && hid == Item::mNether_wart->getId() && Block::mNetherWart) { cropBlock = Block::mNetherWart; needsFarmland = false; needsSoulSand = true; }
							else if (Item::mReeds && hid == Item::mReeds->getId()) { cropBlock = Block::mReeds; needsFarmland = false; }
							else if (Item::mCake && hid == Item::mCake->getId()) { cropBlock = Block::mCake; needsFarmland = false; }

							if (cropBlock && face < Facing::MAX && region.getBlockID(placePos) == BlockID::AIR) {
								bool ok = false;
								if (needsFarmland) ok = (face == Facing::UP && region.getBlockID(hitPos) == Block::mFarmland->mID);
								else if (needsSoulSand) ok = (face == Facing::UP && Block::mSoulSand && region.getBlockID(hitPos) == Block::mSoulSand->mID);
								else ok = cropBlock->mayPlace(region, placePos, face);
								if (ok && region.setBlockAndData(placePos, FullBlock(cropBlock->mID, 0), Block::UPDATE_ALL)) {
									playBlockSoundEvent("place", cropBlock->mID, placePos.x + 0.5f, placePos.y + 0.5f, placePos.z + 0.5f);
									c.triggerSwing();
									if (!gGuiContext.isCreative) {
										held.remove(1);
										if (held.getStackSize() <= 0) held.setNull();
									}
									updateLightingAndRebuildChunks(region, placePos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
									handledRightClick = true;
								}
							}
						}
					}

					if (!handledRightClick && hasUseHit && !held.isNull() && held.getStackSize() > 0 && held.isBlock()) {
						BlockPos hitPos = useHit.getBlock();
						FacingID face = useHit.getFacing();
						if (face < Facing::MAX) {
							const Block* placeBlock = held.getBlock();
							BlockPos placePos = hitPos + Facing::DIRECTION[face];

							// Merge matching half-slabs into a double slab when clicking the inner face
							if (placeBlock && (placeBlock == Block::mStoneSlab || placeBlock == Block::mWoodenSlab || placeBlock == Block::mStoneSlab2)) {
								FullBlock hitFB = region.getBlockAndData(hitPos);
								if (hitFB.id == placeBlock->mID) {
									int heldVariant = held.getAuxValue() & 0x7;
									int hitVariant = hitFB.data & 0x7;
									bool hitIsBottom = SlabBlock::isBottomSlab(hitFB.data);
									bool canMerge = (heldVariant == hitVariant) &&
										((face == Facing::UP && hitIsBottom) || (face == Facing::DOWN && !hitIsBottom));
									const Block* doubleSlab =
										(placeBlock == Block::mStoneSlab) ? Block::mDoubleStoneSlab :
										(placeBlock == Block::mWoodenSlab) ? Block::mDoubleWoodenSlab :
										Block::mDoubleStoneSlab2;
									if (canMerge && doubleSlab) {
										AABB fullBB(static_cast<float>(hitPos.x), static_cast<float>(hitPos.y), static_cast<float>(hitPos.z),
										            static_cast<float>(hitPos.x + 1), static_cast<float>(hitPos.y + 1), static_cast<float>(hitPos.z + 1));
										if (!fullBB.intersects(c.mBB) &&
										    region.setBlockAndData(hitPos, FullBlock(doubleSlab->mID, static_cast<DataID>(hitVariant)), Block::UPDATE_ALL)) {
											playBlockSoundEvent("place", doubleSlab->mID, hitPos.x + 0.5f, hitPos.y + 0.5f, hitPos.z + 0.5f);
											c.triggerSwing();
											if (!gGuiContext.isCreative) {
												held.remove(1);
												if (held.getStackSize() <= 0) held.setNull();
											}
											updateLightingAndRebuildChunks(region, hitPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
											handledRightClick = true;
										}
									}
								}
							}

							if (!handledRightClick && placeBlock && placePos.y >= 0 && placePos.y < static_cast<int>(region.getDimension().getHeight())) {
								BlockID existingId = region.getBlockID(placePos);
								const Block* existingBlock = Block::mBlocks[existingId];
								bool canReplace = (existingId == 0) || (existingBlock && existingBlock->getMaterial().isReplaceable());
								if (canReplace) {
									AABB tmpBB;
									bool overlapsPlayer = false;
									if (placeBlock->isSolid() || !placeBlock->getAABB(region, placePos, tmpBB).isEmpty()) {
										AABB placeBB(static_cast<float>(placePos.x), static_cast<float>(placePos.y), static_cast<float>(placePos.z),
										             static_cast<float>(placePos.x + 1), static_cast<float>(placePos.y + 1), static_cast<float>(placePos.z + 1));
										overlapsPlayer = placeBB.intersects(c.mBB);
									}
									if (!overlapsPlayer) {
										DataID placeData = static_cast<DataID>(held.getAuxValue() & 0xF);
										bool allowPlace = true;

										// Matches Minecraft Entity::getRotation().y quadrant: 0=+Z, 1=-X, 2=-Z, 3=+X
										int mcDir = 0;
										if (std::abs(c.cameraMoveFront.z) >= std::abs(c.cameraMoveFront.x)) {
											mcDir = (c.cameraMoveFront.z >= 0.0f) ? 0 : 2;
										} else {
											mcDir = (c.cameraMoveFront.x >= 0.0f) ? 3 : 1;
										}
										static const FacingID mcDirToFacing[4] = { Facing::NORTH, Facing::EAST, Facing::SOUTH, Facing::WEST };
										static const FacingID mcDirToOppFacing[4] = { Facing::SOUTH, Facing::WEST, Facing::NORTH, Facing::EAST };
										auto computeFacingAll = [&](bool invert) -> FacingID {
											if (std::abs(static_cast<int>(c.mPos.x) - placePos.x) < 2 &&
											    std::abs(static_cast<int>(c.mPos.z) - placePos.z) < 2) {
												if (c.mBB.min.y > placePos.y) return invert ? Facing::DOWN : Facing::UP;
												if (placePos.y > c.mBB.max.y) return invert ? Facing::UP : Facing::DOWN;
											}
											return invert ? mcDirToOppFacing[mcDir] : mcDirToFacing[mcDir];
										};

										if (placeBlock == Block::mTorch || placeBlock == Block::mLitRedStoneTorch || placeBlock == Block::mUnlitRedStoneTorch) {
											static const DataID torchDataFromFacing[6] = {
												TorchBlock::TORCH_TOP, TorchBlock::TORCH_TOP,
												TorchBlock::TORCH_SOUTH, TorchBlock::TORCH_NORTH,
												TorchBlock::TORCH_EAST, TorchBlock::TORCH_WEST
											};
											if (face != Facing::DOWN && region.canProvideSupport(hitPos, face, BlockSupportType::Center)) {
												placeData = torchDataFromFacing[face];
											} else if (region.canProvideSupport(placePos.below(), Facing::UP, BlockSupportType::Center)) {
												placeData = TorchBlock::TORCH_TOP;
											} else {
												bool foundWall = false;
												for (FacingID f = Facing::NORTH; f <= Facing::EAST; ++f) {
													if (region.canProvideSupport(placePos.neighbor(Facing::OPPOSITE_FACING[f]), f, BlockSupportType::Center)) {
														placeData = torchDataFromFacing[f];
														foundWall = true;
														break;
													}
												}
												if (!foundWall) allowPlace = false;
											}
										} else if (placeBlock == Block::mLadder) {
											placeData = 0;
											if (face >= Facing::NORTH && face <= Facing::EAST && region.isSolidBlockingBlock(hitPos)) {
												placeBlock->getBlockState(BlockState::FacingDirection).set(placeData, face);
											} else {
												bool foundWall = false;
												for (FacingID f = Facing::NORTH; f <= Facing::EAST; ++f) {
													if (region.isSolidBlockingBlock(placePos.neighbor(Facing::OPPOSITE_FACING[f]))) {
														placeBlock->getBlockState(BlockState::FacingDirection).set(placeData, f);
														foundWall = true;
														break;
													}
												}
												if (!foundWall) allowPlace = false;
											}
										} else if (placeBlock == Block::mVine) {
											int vineFacing = 0;
											switch (face) {
											case Facing::NORTH: vineFacing = VineBlock::VINE_SOUTH; break;
											case Facing::SOUTH: vineFacing = VineBlock::VINE_NORTH; break;
											case Facing::WEST:  vineFacing = VineBlock::VINE_EAST; break;
											case Facing::EAST:  vineFacing = VineBlock::VINE_WEST; break;
											default: break;
											}
											placeData = 0;
											placeBlock->getBlockState(BlockState::VineGrowth).set(placeData, vineFacing);
											if (placeData == 0 && !region.isSolidBlockingBlock(placePos.above())) {
												allowPlace = false;
											}
										} else if (placeBlock == Block::mStoneButton || placeBlock == Block::mWoodButton) {
											placeData = 0;
											placeBlock->getBlockState(BlockState::FacingDirection).set(placeData, face);
										} else if (placeBlock == Block::mLever) {
											int ldir = LeverBlock::getLeverFacing(face);
											if (face == Facing::UP) {
												ldir = ((mcDir & 1) == 0) ? 5 : 6;
											} else if (face == Facing::DOWN) {
												ldir = ((mcDir & 1) == 0) ? 7 : 0;
											}
											placeData = 0;
											placeBlock->getBlockState(BlockState::FacingDirection).set(placeData, ldir);
										} else if (placeBlock->hasProperty(BlockProperty::Trap)) {
											static const int trapDirFromMc[4] = { 3, 0, 2, 1 };
											placeData = 0;
											placeBlock->getBlockState(BlockState::Direction).set(placeData, trapDirFromMc[mcDir]);
											bool upsideDown = (face == Facing::DOWN) || (face != Facing::UP && useHit.getPos().y - hitPos.y > 0.5f);
											placeBlock->getBlockState(BlockState::UpsideDownBit).set(placeData, upsideDown ? 1 : 0);
										} else if (placeBlock->hasProperty(BlockProperty::Stair)) {
											static const int stairDirFromMc[4] = { 2, 1, 3, 0 };
											placeData = 0;
											placeBlock->getBlockState(BlockState::Direction).set(placeData, stairDirFromMc[mcDir]);
											bool upsideDown = (face == Facing::DOWN) || (face != Facing::UP && useHit.getPos().y - hitPos.y > 0.5f);
											placeBlock->getBlockState(BlockState::UpsideDownBit).set(placeData, upsideDown ? 1 : 0);
										} else if (placeBlock->hasProperty(BlockProperty::FenceGate)) {
											placeData = 0;
											placeBlock->getBlockState(BlockState::Direction).set(placeData, mcDir);
										} else if (placeBlock == Block::mStoneSlab || placeBlock == Block::mWoodenSlab || placeBlock == Block::mStoneSlab2) {
											placeData = static_cast<DataID>(held.getAuxValue() & 0x7);
											bool topSlab = (face == Facing::DOWN) || (face != Facing::UP && useHit.getPos().y - hitPos.y > 0.5f);
											placeBlock->getBlockState(BlockState::TopSlotBit).set(placeData, topSlab ? 1 : 0);
										} else if (placeBlock == Block::mChest || placeBlock == Block::mTrappedChest || placeBlock == Block::mEnderChest ||
										           placeBlock == Block::mFurnace || placeBlock == Block::mLitFurnace) {
											placeData = 0;
											placeBlock->getBlockState(BlockState::FacingDirection).set(placeData, mcDirToFacing[mcDir]);
										} else if (placeBlock == Block::mPumpkin || placeBlock == Block::mLitPumpkin) {
											placeData = 0;
											placeBlock->getBlockState(BlockState::Direction).set(placeData, (mcDir + 2) & 3);
										} else if (placeBlock == Block::mEndPortalFrame) {
											placeData = 0;
											placeBlock->getBlockState(BlockState::Direction).set(placeData, mcDir);
										} else if (placeBlock == Block::mAnvil) {
											static const int anvilDirFromMc[4] = {
												Direction::WEST, Direction::NORTH, Direction::EAST, Direction::SOUTH
											};
											placeData = 0;
											placeBlock->getBlockState(BlockState::Damage).set(placeData, held.getAuxValue() & 0x3);
											placeBlock->getBlockState(BlockState::Direction).set(placeData, anvilDirFromMc[mcDir]);
										} else if (placeBlock == Block::mLog || placeBlock == Block::mLog2 || placeBlock == Block::mHayBlock ||
										           (placeBlock == Block::mQuartzBlock && (held.getAuxValue() & 0x3) != 0)) {
											int axis = RotatedPillarBlock::FACING_Y;
											if (face == Facing::NORTH || face == Facing::SOUTH) axis = RotatedPillarBlock::FACING_Z;
											else if (face == Facing::EAST || face == Facing::WEST) axis = RotatedPillarBlock::FACING_X;
											placeBlock->getBlockState(BlockState::Direction).set(placeData, axis);
										} else if (placeBlock == Block::mUnpoweredRepeater || placeBlock == Block::mPoweredRepeater ||
										           placeBlock == Block::mUnpoweredComparator || placeBlock == Block::mPoweredComparator) {
											placeData = 0;
											placeBlock->getBlockState(BlockState::Direction).set(placeData, (mcDir + 2) & 3);
										} else if (placeBlock == Block::mHopper) {
											FacingID attached = Facing::OPPOSITE_FACING[face];
											if (attached == Facing::UP) attached = Facing::DOWN;
											placeData = 0;
											placeBlock->getBlockState(BlockState::FacingDirection).set(placeData, attached);
										} else if (placeBlock == Block::mEndRod) {
											placeData = 0;
											placeBlock->getBlockState(BlockState::FacingDirection).set(placeData, face);
										} else if (placeBlock == Block::mDispenser || placeBlock == Block::mDropper) {
											placeData = 0;
											placeBlock->getBlockState(BlockState::FacingDirection).set(placeData, computeFacingAll(false));
										} else if (placeBlock == Block::mPiston || placeBlock == Block::mStickyPiston || placeBlock == Block::mObserver) {
											placeData = 0;
											placeBlock->getBlockState(BlockState::FacingDirection).set(placeData, computeFacingAll(true));
										}
										if (allowPlace && !placeBlock->mayPlace(region, placePos, face)) {
											allowPlace = false;
										}
										if (allowPlace && region.setBlockAndData(placePos, FullBlock(placeBlock->mID, placeData), Block::UPDATE_ALL)) {
											playBlockSoundEvent("place", placeBlock->mID, placePos.x + 0.5f, placePos.y + 0.5f, placePos.z + 0.5f);
											c.triggerSwing();
											if (!gGuiContext.isCreative) {
												held.remove(1);
												if (held.getStackSize() <= 0) {
													held.setNull();
												}
											}
											updateLightingAndRebuildChunks(region, placePos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));

											// SnowGolem & IronGolem construction on Pumpkin / LitPumpkin placement
											if ((placeBlock == Block::mPumpkin || placeBlock == Block::mLitPumpkin) && placePos.y >= 2) {
												if (Block::mSnow &&
												    region.getBlockID(placePos.below()) == Block::mSnow->mID &&
												    region.getBlockID(placePos.below(2)) == Block::mSnow->mID) {
													region.removeBlock(placePos);
													region.removeBlock(placePos.below());
													region.removeBlock(placePos.below(2));
													updateLightingAndRebuildChunks(region, placePos.below(), rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
													mobManager.spawnMobAt(MobType::SnowGolem, placePos.x + 0.5f, static_cast<float>(placePos.y - 2), placePos.z + 0.5f, false, true);
												} else if (Block::mIronBlock &&
												           region.getBlockID(placePos.below()) == Block::mIronBlock->mID &&
												           region.getBlockID(placePos.below(2)) == Block::mIronBlock->mID) {
													BlockPos mid = placePos.below();
													bool armX = (region.getBlockID(mid.offset(-1, 0, 0)) == Block::mIronBlock->mID &&
													             region.getBlockID(mid.offset( 1, 0, 0)) == Block::mIronBlock->mID);
													bool armZ = (region.getBlockID(mid.offset(0, 0, -1)) == Block::mIronBlock->mID &&
													             region.getBlockID(mid.offset(0, 0,  1)) == Block::mIronBlock->mID);
													if (armX || armZ) {
														region.removeBlock(placePos);
														region.removeBlock(mid);
														region.removeBlock(placePos.below(2));
														if (armX) {
															region.removeBlock(mid.offset(-1, 0, 0));
															region.removeBlock(mid.offset( 1, 0, 0));
														} else {
															region.removeBlock(mid.offset(0, 0, -1));
															region.removeBlock(mid.offset(0, 0,  1));
														}
														updateLightingAndRebuildChunks(region, mid, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
														mobManager.spawnMobAt(MobType::IronGolem, placePos.x + 0.5f, static_cast<float>(placePos.y - 2), placePos.z + 0.5f, false, true);
													}
												}
											}
											handledRightClick = true;
										}
									}
								}
							}
						}
					}
					if (hasUseHit) flushWorldChangedBlocks(region);

					// Paso 4: Item::use en el aire (Armadura/Elytra, MilkBucket, Consumibles, EnderEye, FishingRod, CarrotOnAStick, EmptyMap, Proyectiles)
					if (!handledRightClick && !held.isNull() && held.getStackSize() > 0) {
						if (const ArmorItem* arm = dynamic_cast<const ArmorItem*>(held.getItem())) {
							int slotIdx = enum_cast(arm->mSlot);
							if (slotIdx >= 0 && slotIdx < 4) {
								ItemInstance prevArmor = gGuiContext.armorSlots[static_cast<size_t>(slotIdx)];
								gGuiContext.armorSlots[static_cast<size_t>(slotIdx)] = held;
								gGuiContext.armorSlots[static_cast<size_t>(slotIdx)].set(1);
								if (!prevArmor.isNull()) held = prevArmor;
								else held.setNull();
								SoundEngine::playEvent("random.pop2", c.mPos.x, c.mPos.y, c.mPos.z, 0.8f, 1.0f);
								c.triggerSwing();
								handledRightClick = true;
							}
						} else if (Item::mEnderEye && held.getItem() == Item::mEnderEye) {
							if (commandContext.dim && commandContext.dim->getId() == DimensionId::Overworld && c.mPlayer) {
								BlockPos strongholdPos;
								if (commandContext.dim->getChunkSource().findNearestFeature(StructureFeatureType::Stronghold, *c.mPlayer, strongholdPos)) {
									glm::vec3 rightVec = glm::normalize(glm::cross(c.cameraFront, c.cameraUp));
									Vec3 spawnPos(c.mPos.x + rightVec.x * 0.16f + c.cameraFront.x * 0.25f,
									              c.mPos.y - 0.10f + c.cameraFront.y * 0.25f,
									              c.mPos.z + rightVec.z * 0.16f + c.cameraFront.z * 0.25f);
									ProjectileTntSystem::spawnEyeOfEnder(spawnPos, strongholdPos);
									SoundEngine::playEntitySound("throw", "player", spawnPos.x, spawnPos.y, spawnPos.z);
									c.triggerSwing();
									if (!gGuiContext.isCreative) {
										held.remove(1);
										if (held.getStackSize() <= 0) held.setNull();
									}
									handledRightClick = true;
								}
							}
						} else if (Item::mFishingRod && held.getItem() == Item::mFishingRod) {
							auto& hook = ProjectileTntSystem::getFishingHook();
							if (!hook.active) {
								glm::vec3 rightVec = glm::normalize(glm::cross(c.cameraFront, c.cameraUp));
								hook.active = true;
								hook.x = c.mPos.x + rightVec.x * 0.25f + c.cameraFront.x * 0.35f;
								hook.y = c.mPos.y - 0.15f + c.cameraFront.y * 0.35f;
								hook.z = c.mPos.z + rightVec.z * 0.25f + c.cameraFront.z * 0.35f;
								hook.vx = c.cameraFront.x * 18.0f;
								hook.vy = c.cameraFront.y * 18.0f + 4.0f;
								hook.vz = c.cameraFront.z * 18.0f;
								hook.age = 0.0f;
								hook.wasInWater = false;
								hook.inWater = false;
								hook.biting = false;
								hook.biteWindow = 0.0f;
								hook.lureTicks = 0;
								hook.splashAccum = 0.0f;
								hook.wakeAccum = 0.0f;
								hook.fishAngle = static_cast<float>(std::rand() % 360) * 0.01745329f;
								hook.biteTimer = 5.0f + static_cast<float>(std::rand() % 25);
								hook.hookedMobId = 0;
								SoundEngine::playEntitySound("throw", "player", hook.x, hook.y, hook.z);
							} else {
								int wear = 0;
								if (hook.hookedMobId > 0) {
									if (auto* hm = mobManager.findMobById(hook.hookedMobId)) {
										Vec3 pull(c.mPos.x - hm->pos.x, (c.mPos.y - hm->pos.y) + 0.5f, c.mPos.z - hm->pos.z);
										hm->vel.x += pull.x * 2.2f;
										hm->vel.y += std::max(3.5f, pull.y * 1.8f);
										hm->vel.z += pull.z * 2.2f;
										hm->onGround = false;
									}
									wear = 5;
								} else if (hook.biting) {
									int roll = std::rand() % 100;
									const Item* catchItem = Item::mFish_raw_cod;
									if (roll >= 85 && Item::mFish_raw_pufferfish) catchItem = Item::mFish_raw_pufferfish;
									else if (roll >= 83 && Item::mFish_raw_clownfish) catchItem = Item::mFish_raw_clownfish;
									else if (roll >= 58 && Item::mFish_raw_salmon) catchItem = Item::mFish_raw_salmon;
									if (catchItem) {
										Vec3 pull((c.mPos.x - hook.x) * 1.4f, 4.5f, (c.mPos.z - hook.z) * 1.4f);
										spawnWorldItem(worldItems, ItemInstance(catchItem, 1, 0), Vec3(hook.x, hook.y + 0.25f, hook.z), pull, 0.1f);
									}
									ExperienceOrb::spawnOrbs(region, Vec3(c.mPos.x, c.mPos.y, c.mPos.z), 1 + (std::rand() % 6), c.mPlayer.get());
									wear = 1;
								}
								hook.active = false;
								hook.hookedMobId = 0;
								if (wear > 0 && !gGuiContext.isCreative) {
									int nextAux = static_cast<int>(held.getAuxValue()) + wear;
									if (nextAux > 384) {
										held.setNull();
										SoundEngine::playIndividualEvent("break", c.mPos.x, c.mPos.y, c.mPos.z);
									} else {
										held.setAuxValue(static_cast<short>(nextAux));
									}
								}
							}
							c.triggerSwing();
							handledRightClick = true;
						} else if (Item::mCarrotOnAStick && held.getItem() == Item::mCarrotOnAStick && c.ridingMobId != 0) {
							if (auto* pig = mobManager.findMobById(c.ridingMobId); pig && pig->type == MobType::Pig && pig->isSaddled && pig->pigBoostTimer <= 0.0f) {
								pig->pigBoostTimer = 7.0f;
								if (!gGuiContext.isCreative) {
									int nextAux = static_cast<int>(held.getAuxValue()) + 7;
									if (nextAux > 25 && Item::mFishingRod) {
										held = ItemInstance(Item::mFishingRod, 1, 0);
										SoundEngine::playIndividualEvent("break", c.mPos.x, c.mPos.y, c.mPos.z);
									} else {
										held.setAuxValue(static_cast<short>(nextAux));
									}
								}
								c.triggerSwing();
								handledRightClick = true;
							}
						} else if (Item::mEmptyMap && held.getItem() == Item::mEmptyMap && Item::mFilledMap) {
							ItemInstance mapItem(Item::mFilledMap, 1, static_cast<short>(gGuiContext.nextMapId++));
							if (gGuiContext.isCreative) {
								gGuiContext.addItemToInventory(mapItem);
							} else if (held.getStackSize() <= 1) {
								held = mapItem;
							} else {
								held.remove(1);
								gGuiContext.addItemToInventory(mapItem);
							}
							SoundEngine::playEvent("random.pop2", c.mPos.x, c.mPos.y, c.mPos.z, 0.8f, 1.0f);
							c.triggerSwing();
							handledRightClick = true;
						} else if (c.mPlayer && (held.getItem()->isFood() ||
						                         (Item::mChorusFruit && held.getItem() == Item::mChorusFruit) ||
						                         (Item::mPotion && held.getItem() == Item::mPotion) ||
						                         (Item::mBucket && held.getItem() == Item::mBucket && held.getAuxValue() == 1))) {
							c.mPlayer->mAbilities.mInstabuild = gGuiContext.isCreative;
							held.use(*c.mPlayer);
							if (c.mPlayer->isUsingItem()) {
								c.mUsingSlot = heldSlotIdx;
								c.mEatSoundTicks = 0;
								handledRightClick = true;
							}
						} else {
							bool isThrownItem = false;
							ProjectileTntSystem::ThrownType thrownType = ProjectileTntSystem::ThrownType::Snowball;
							bool isEnderPearl = false;
							if (Item::mSnowBall && held.getItem() == Item::mSnowBall) {
								thrownType = ProjectileTntSystem::ThrownType::Snowball; isThrownItem = true;
							} else if (Item::mEgg && held.getItem() == Item::mEgg) {
								thrownType = ProjectileTntSystem::ThrownType::Egg; isThrownItem = true;
							} else if (Item::mEnderpearl && held.getItem() == Item::mEnderpearl) {
								thrownType = ProjectileTntSystem::ThrownType::EnderPearl; isThrownItem = true; isEnderPearl = true;
							} else if (Item::mSplash_potion && held.getItem() == Item::mSplash_potion) {
								thrownType = ProjectileTntSystem::ThrownType::SplashPotion; isThrownItem = true;
							} else if (Item::mLingering_potion && held.getItem() == Item::mLingering_potion) {
								thrownType = ProjectileTntSystem::ThrownType::LingeringPotion; isThrownItem = true;
							} else if (Item::mExperiencePotionItem && held.getItem() == Item::mExperiencePotionItem) {
								thrownType = ProjectileTntSystem::ThrownType::ExpBottle; isThrownItem = true;
							}
							if (isThrownItem) {
								if (isEnderPearl && c.mPlayer && c.mPlayer->isItemInCooldown(CooldownType::EnderPearl)) {
									handledRightClick = true;
								} else {
									glm::vec3 rightVec = glm::normalize(glm::cross(c.cameraFront, c.cameraUp));
									Vec3 spawnPos(c.mPos.x + rightVec.x * 0.16f + c.cameraFront.x * 0.25f,
									              c.mPos.y - 0.10f + c.cameraFront.y * 0.25f,
									              c.mPos.z + rightVec.z * 0.16f + c.cameraFront.z * 0.25f);
									ProjectileTntSystem::spawnThrown(
										thrownType, spawnPos,
										Vec3(c.cameraFront.x, c.cameraFront.y, c.cameraFront.z),
										static_cast<float>(c.pitch), static_cast<float>(c.yaw),
										static_cast<int>(held.getAuxValue()), true);
									if (isEnderPearl && c.mPlayer) {
										c.mPlayer->startCooldown(CooldownType::EnderPearl, 20);
									}
									SoundEngine::playEntitySound("throw", "player", spawnPos.x, spawnPos.y, spawnPos.z);
									c.triggerSwing();
									if (!gGuiContext.isCreative) {
										held.remove(1);
										if (held.getStackSize() <= 0) held.setNull();
									}
									handledRightClick = true;
								}
							}
						}
					}
					consumedRightClickThisFrame = handledRightClick;
				}
				// Hold right-click to use/eat/drink food, potion, milk bucket over 32 ticks (1.0.2.1)
				if (c.mPlayer && !gBowPulling) {
					bool rightHeldNow = allowWorldInput && (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS);
					if (rightHeldNow) {
						if (!consumedRightClickThisFrame && !c.mPlayer->isUsingItem() && !held.isNull() && held.getStackSize() > 0 &&
						    (held.getItem()->isFood() ||
						     (Item::mChorusFruit && held.getItem() == Item::mChorusFruit) ||
						     (Item::mPotion && held.getItem() == Item::mPotion) ||
						     (Item::mBucket && held.getItem() == Item::mBucket && held.getAuxValue() == 1))) {
							c.mPlayer->mAbilities.mInstabuild = gGuiContext.isCreative;
							held.use(*c.mPlayer);
							if (c.mPlayer->isUsingItem()) {
								c.mUsingSlot = heldSlotIdx;
								c.mEatSoundTicks = 0;
							}
						}
					} else if (c.mPlayer->isUsingItem()) {
						c.mPlayer->releaseUsingItem();
						c.mUsingSlot = -1;
						c.mEatSoundTicks = 0;
					}
				}
			} else {
				isMining = false;
				miningProgress = 0.0f;
				gBowPulling = false;
				gBowPullTime = 0.0f;
				if (c.mPlayer && c.mPlayer->isUsingItem()) {
					c.mPlayer->releaseUsingItem();
				}
				c.mUsingSlot = -1;
				c.mEatSoundTicks = 0;
			}

			float minecartAlpha = 0.0f;
			if (!gGuiContext.loadingChunks) {
				float clampedDt = std::min(std::max(deltaTime, 0.0001f), 0.1f);
				bool allowPickup = (gGuiContext.state == GameState::InGame && !gGuiContext.currentScreen);
				updateWorldItemEntities(worldItems, worldItemTickAccum, deltaTime, c.getRegion(), c.mBB, gGuiContext, allowPickup);
				SoundEngine::setMasterVolume(gGuiOptions.soundVolume);
				SoundEngine::setListener(c.mPos.x, c.mPos.y, c.mPos.z,
				                         static_cast<float>(c.yaw - 90.0),
				                         static_cast<float>(-c.pitch));
				SoundEngine::update();
				ParticleSystem::tick(clampedDt, &c.getRegion());

				// Wire 1:1 0.8.1 world callbacks (popResource, FallingBlock, NetherReactor, FireSmoke, LevelEvent, NoteBlock)
				ensureWorldBlockListener(c.getRegion());

				static bool sCallbacksWired = false;
				if (!sCallbacksWired) {
					sCallbacksWired = true;
					Level::setLevelEventCallback([](LevelEvent ev, const Vec3& pos, int data) {
						(void)data;
						switch (ev) {
						case LevelEvent::SoundClick:
							SoundEngine::playEvent("random.click", pos.x, pos.y, pos.z, 0.3f, 0.6f);
							break;
						case LevelEvent::SoundClickFail:
							SoundEngine::playEvent("random.click", pos.x, pos.y, pos.z, 0.3f, 0.4f);
							break;
						case LevelEvent::SoundLaunch:
							SoundEngine::playEvent("random.bow", pos.x, pos.y, pos.z, 0.5f, 0.4f);
							break;
						case LevelEvent::SoundFizz:
						case LevelEvent::CauldronExplode:
							SoundEngine::playEvent("random.fizz", pos.x, pos.y, pos.z, 0.7f, 1.8f);
							break;
						case LevelEvent::SoundGhastFireball:
							SoundEngine::playEvent("mob.ghast.fireball", pos.x, pos.y, pos.z, 1.0f, 1.0f);
							break;
						case LevelEvent::SoundItemFrameAddItem:
							SoundEngine::playEvent("block.itemframe.add_item", pos.x, pos.y, pos.z, 1.0f, 1.0f);
							break;
						case LevelEvent::SoundItemFrameBreak:
							SoundEngine::playEvent("block.itemframe.break", pos.x, pos.y, pos.z, 1.0f, 1.0f);
							break;
						case LevelEvent::SoundItemFramePlace:
							SoundEngine::playEvent("block.itemframe.place", pos.x, pos.y, pos.z, 1.0f, 1.0f);
							break;
						case LevelEvent::SoundItemFrameRemoveItem:
							SoundEngine::playEvent("block.itemframe.remove_item", pos.x, pos.y, pos.z, 1.0f, 1.0f);
							break;
						case LevelEvent::SoundItemFrameRotateItem:
							SoundEngine::playEvent("block.itemframe.rotate_item", pos.x, pos.y, pos.z, 1.0f, 1.0f);
							break;
						case LevelEvent::CauldronFillWater:
						case LevelEvent::CauldronTakeWater:
						case LevelEvent::CauldronFillPotion:
						case LevelEvent::CauldronTakePotion:
							SoundEngine::playEvent("random.splash", pos.x, pos.y, pos.z, 0.5f, 1.0f);
							break;
						case LevelEvent::ParticlesDragonEgg:
							ParticleSystem::spawnPortal(pos.x + 0.5f, pos.y + 0.5f, pos.z + 0.5f, 12);
							break;
						case LevelEvent::ParticleCropGrowth:
							for (int k = 0; k < 6; ++k) {
								ParticleSystem::spawnWitchSpell(pos.x + ParticleSystem::rand01(), pos.y + 0.5f + ParticleSystem::rand01() * 0.5f, pos.z + ParticleSystem::rand01(), gGuiContext.activeRegion);
							}
							break;
						default:
							break;
						}
					});
					NoteBlock::setNoteSoundCallback([](const std::string& snd, const Vec3& pos, float pitch) {
						SoundEngine::playEvent(snd, pos.x, pos.y, pos.z, 3.0f, pitch);
					});
					DetectorRailBlock::setMinecartPresenceCallback([](BlockSource&, const BlockPos&, const AABB& bb) -> bool {
						for (const auto& mc : MinecartSystem::getMinecarts()) {
							if (bb.intersects(mc.bb)) return true;
						}
						return false;
					});
					DetectorRailBlock::setMinecartComparatorCallback([](BlockSource&, const BlockPos&, const AABB& bb) -> int {
						for (const auto& mc : MinecartSystem::getMinecarts()) {
							if (mc.cargo && bb.intersects(mc.bb)) {
								return mc.cargo->getRedstoneSignalFromContainer();
							}
						}
						return 0;
					});
					Block::setPopResourceCallback([&](BlockSource&, const BlockPos& pos, const ItemInstance& item) {
						static Random popRng;
						Vec3 dpos(pos.x + popRng.nextFloat() * 0.7f + 0.15f,
						          pos.y + popRng.nextFloat() * 0.7f + 0.15f,
						          pos.z + popRng.nextFloat() * 0.7f + 0.15f);
						Vec3 dvel((popRng.nextFloat() * 0.2f - 0.1f) * 20.0f,
						          0.2f * 20.0f,
						          (popRng.nextFloat() * 0.2f - 0.1f) * 20.0f);
						spawnWorldItem(worldItems, item, dpos, dvel, 0.5f);
					});
					HeavyBlock::setStartFallingCallback([](BlockSource&, const BlockPos& pos, const Block* blk, DataID data, bool creative) {
						sFallingBlocks.push_back({ pos.x + 0.5f, static_cast<float>(pos.y), pos.z + 0.5f, 0.0f, static_cast<float>(pos.y), blk->mID, data, creative });
					});
					FireBlock::setSmokeCallback([&](const Vec3& p) {
						ParticleSystem::spawnSmoke(p.x, p.y, p.z, 0.0f, 0.03f, 0.0f, 250, &c.getRegion());
					});
					NetherReactorBlockEntity::setCallbacks(
						[&](const Vec3& sp) { mobManager.spawnMobAt(MobType::PigZombie, sp.x, sp.y, sp.z); },
						[&](const BlockPos& pos, float rad) { mobManager.removePigZombiesNear(pos, rad); },
						[&](bool night) {
							if (night) gGuiContext.worldTime = 18000.0;
						});
					ExperienceOrb::setSpawnOrbCallback([&](BlockSource& reg, const Vec3& pos, int orbValue, Player* targetPlayer) {
						if (!commandContext.level) return;
						auto orb = std::make_unique<ExperienceOrb>(*commandContext.level, reg, pos, orbValue, targetPlayer);
						xpOrbs.push_back(std::move(orb));
					});
					ExperienceOrb::setPickupSoundCallback([](const Vec3& pos, float volume, float pitch) {
						SoundEngine::playEvent("random.orb", pos.x, pos.y, pos.z, volume, pitch);
					});
					ExperienceOrb::setFizzSoundCallback([](const Vec3& pos, float volume, float pitch) {
						SoundEngine::playEvent("random.fizz", pos.x, pos.y, pos.z, volume, pitch);
					});
				}

				{
					BlockPos sp = c.getLevel().getSharedSpawnPos();
					GuiComponent::setCompassClockState(c.mPos.x, c.mPos.z, static_cast<float>(c.yaw),
					                                   static_cast<float>(sp.x), static_cast<float>(sp.z), gGuiContext.worldTime);
				}

				// 20 TPS world tick: random ticks, scheduled ticks, BlockEntities, FallingBlocks, Paintings, Minecarts, Fire, animateTick
				static float worldTickAccum = 0.0f;
				static uint64_t worldTickCounter = 0;
				worldTickAccum += clampedDt;
				while (worldTickAccum >= 0.05f) {
					worldTickAccum -= 0.05f;
					++worldTickCounter;
					BlockSource& reg = c.getRegion();
					Level& lvl = c.getLevel();
					sWorldTickChangedBlocks.clear();
					MinecartSystem::tickAll(reg, mobManager.mobs, c.mBB,
					                        Vec3(c.mPos.x, c.mPos.y, c.mPos.z),
					                        c.mPosDelta, c.ridingMinecartId);
					{
						float boatFwd = 0.0f, boatStrafe = 0.0f;
						if (c.ridingBoatId != 0 && gGuiContext.currentScreen == nullptr) {
							if (glinput.KeyDown(GLFW_KEY_W)) boatFwd += 1.0f;
							if (glinput.KeyDown(GLFW_KEY_S)) boatFwd -= 1.0f;
							if (glinput.KeyDown(GLFW_KEY_A)) boatStrafe -= 1.0f;
							if (glinput.KeyDown(GLFW_KEY_D)) boatStrafe += 1.0f;
						}
						BoatSystem::tickAll(reg, c.ridingBoatId, boatFwd, boatStrafe);
					}
					if (!MinecartSystem::getPendingTntExplosions().empty()) {
						for (const Vec3& expPos : MinecartSystem::getPendingTntExplosions()) {
							performExplosion(reg, expPos, 4.0f, 0.5f, true, false, EntityDamageCause::EntityExplosion);
						}
						MinecartSystem::getPendingTntExplosions().clear();
					}
					for (size_t xi = 0; xi < xpOrbs.size(); ) {
						ExperienceOrb* orb = xpOrbs[xi].get();
						if (!orb || orb->isRemoved() || orb->mPos.y < -32.0f) {
							xpOrbs[xi] = std::move(xpOrbs.back());
							xpOrbs.pop_back();
							continue;
						}
						LevelChunk* orbLc = reg.getChunk(ChunkPos(Math::floor(orb->mPos.x) >> 4, Math::floor(orb->mPos.z) >> 4));
						if (!orbLc || orbLc->getState() != ChunkState::Loaded) {
							++xi;
							continue;
						}
						orb->tickWithTarget(c.mPlayer.get());
						if (allowPickup && c.mPlayer && c.mPlayer->isAlive() && !orb->isRemoved()) {
							AABB pickupBox = c.mBB.expanded(Vec3(1.0f, 0.5f, 1.0f));
							if (orb->mBB.intersects(pickupBox)) {
								orb->playerTouch(*c.mPlayer);
							}
						}
						if (orb->isRemoved()) {
							xpOrbs[xi] = std::move(xpOrbs.back());
							xpOrbs.pop_back();
							continue;
						}
						++xi;
					}
					gGuiContext.syncXpFromPlayer();
					int pcx = Math::floor(c.mPos.x) >> 4;
					int pcz = Math::floor(c.mPos.z) >> 4;
					Tick curTick(worldTickCounter);
					for (int dx = -3; dx <= 3; ++dx) {
						for (int dz = -3; dz <= 3; ++dz) {
							LevelChunk* lc = reg.getChunk(ChunkPos(pcx + dx, pcz + dz));
							if (!lc || lc->getState() != ChunkState::Loaded) continue;
							lc->getTickQueue().setCurrentTick(curTick);
							lc->tickBlocks(reg, lvl);
							lc->getTickQueue().tickPendingTicks(reg, curTick, 100, false);
							lc->tickBlockEntities(reg);
						}
					}
					{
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
					}
					flushWorldChangedBlocks(reg);

					// Animated flipbook textures (fire_0, fire_1, still_water, flowing_water, still_lava, flowing_lava, portal)
					{
						struct FlipbookEntry {
							int dstX = 0, dstY = 0, tileW = 16, tileH = 16;
							int replicate = 1;
							int pad = 0;
							int frameW = 16, numStripFrames = 1;
							int ticksPerFrame = 1;
							int tickAcc = 0;
							size_t seqIdx = 0;
							std::vector<int> frameSeq;
							std::vector<uint8_t> rgba;
						};
						static std::vector<FlipbookEntry> sFlipbooks;
						static bool sFlipbooksLoaded = false;
						if (!sFlipbooksLoaded) {
							sFlipbooksLoaded = true;
							mce::TexturePtr atTex = texgroup.getTexture(ResourceLocation("atlas.terrain"));
							int atlasW = atTex.get() ? static_cast<int>(atTex->getDescription().mWidth) : 0;
							int atlasH = atTex.get() ? static_cast<int>(atTex->getDescription().mHeight) : 0;
							if (atlas && atlasW > 0 && atlasH > 0) {
								int atlasPad = std::max(0, atlas->getPadSize());
								std::string jsonPath = GuiComponent::resolveAssetPath("textures/flipbook_textures.json");
								std::ifstream ifs(jsonPath);
								if (ifs.good()) {
									std::string jsonStr((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
									Json::Value root;
									Json::Reader reader;
									if (reader.parse(jsonStr, root) && root.isArray()) {
										for (Json::ArrayIndex idx = 0; idx < root.size(); ++idx) {
											const Json::Value& item = root[idx];
											std::string texRel = item["flipbook_texture"].asString();
											std::string tileName = item["atlas_tile"].asString();
											if (texRel.empty() || tileName.empty()) continue;
											const TextureAtlasItem& ti = atlas->getTextureItem(tileName);
											if (ti.uvCount() <= 0) continue;
											const TextureUVCoordinateSet& uv = ti[0];
											int dstX = static_cast<int>(std::round(uv._u0 * atlasW));
											int dstY = static_cast<int>(std::round(uv._v0 * atlasH));
											int tileW = std::max(1, static_cast<int>(std::round((uv._u1 - uv._u0) * atlasW)));
											int tileH = std::max(1, static_cast<int>(std::round((uv._v1 - uv._v0) * atlasH)));
											std::string pngPath = GuiComponent::resolveAssetPath(texRel + ".png");
											int pw = 0, ph = 0, comp = 0;
											unsigned char* px = stbi_load(pngPath.c_str(), &pw, &ph, &comp, 4);
											if (!px || pw <= 0 || ph < pw) {
												if (px) stbi_image_free(px);
												continue;
											}
											FlipbookEntry fe;
											fe.dstX = dstX;
											fe.dstY = dstY;
											fe.tileW = tileW;
											fe.tileH = tileH;
											fe.replicate = std::max(1, item["replicate"].asInt(1));
											fe.pad = atlasPad;
											fe.frameW = pw;
											fe.numStripFrames = std::max(1, ph / pw);
											fe.ticksPerFrame = std::max(1, item["ticks_per_frame"].asInt(1));
											if (item.isMember("frames") && item["frames"].isArray()) {
												for (Json::ArrayIndex fi = 0; fi < item["frames"].size(); ++fi) {
													fe.frameSeq.push_back(item["frames"][fi].asInt() % fe.numStripFrames);
												}
											} else {
												for (int fi = 0; fi < fe.numStripFrames; ++fi) {
													fe.frameSeq.push_back(fi);
												}
											}
											fe.rgba.assign(px, px + static_cast<size_t>(pw * ph * 4));
											stbi_image_free(px);
											if (!fe.frameSeq.empty()) {
												sFlipbooks.push_back(std::move(fe));
											}
										}
									}
								}
							}
						}
						mce::TexturePtr atTex = texgroup.getTexture(ResourceLocation("atlas.terrain"));
						static bool sFlipbooksWasOn = false;
						bool animOn = gGuiOptions.animateTextures;
						MobManager::sAnimateTextures = animOn;
						if (atTex.get() && !sFlipbooks.empty() && (animOn || sFlipbooksWasOn)) {
							bool resetToZero = !animOn && sFlipbooksWasOn;
							sFlipbooksWasOn = animOn;
							int atlasW = static_cast<int>(atTex->getDescription().mWidth);
							int atlasH = static_cast<int>(atTex->getDescription().mHeight);
							auto& rctx = mce::RenderContextImmediate::get();
							for (auto& fe : sFlipbooks) {
								int f = 0;
								if (resetToZero) {
									fe.tickAcc = 0;
									fe.seqIdx = 0;
									f = 0;
								} else {
									if (++fe.tickAcc < fe.ticksPerFrame) continue;
									fe.tickAcc = 0;
									fe.seqIdx = (fe.seqIdx + 1) % fe.frameSeq.size();
									f = fe.frameSeq[fe.seqIdx];
								}
								const uint8_t* srcFrame = fe.rgba.data() + static_cast<size_t>(f * fe.frameW * fe.frameW * 4);
								int baseW = fe.tileW * fe.replicate;
								int baseH = fe.tileH * fe.replicate;
								int padL = std::min(fe.pad, std::max(0, fe.dstX));
								int padT = std::min(fe.pad, std::max(0, fe.dstY));
								int padR = std::min(fe.pad, std::max(0, atlasW - (fe.dstX + baseW)));
								int padB = std::min(fe.pad, std::max(0, atlasH - (fe.dstY + baseH)));
								int upX = fe.dstX - padL;
								int upY = fe.dstY - padT;
								int upW = std::min(atlasW - upX, baseW + padL + padR);
								int upH = std::min(atlasH - upY, baseH + padT + padB);
								if (upW <= 0 || upH <= 0) continue;
								std::vector<uint8_t> scaled(static_cast<size_t>(upW * upH * 4));
								const bool wrapTile = (fe.replicate > 1);
								for (int y = 0; y < upH; ++y) {
									int ly = y - padT;
									int sy = static_cast<int>(std::floor(static_cast<float>(ly * fe.frameW) / static_cast<float>(fe.tileH)));
									if (wrapTile) {
										sy = ((sy % fe.frameW) + fe.frameW) % fe.frameW;
									} else {
										sy = std::max(0, std::min(fe.frameW - 1, sy));
									}
									for (int x = 0; x < upW; ++x) {
										int lx = x - padL;
										int sx = static_cast<int>(std::floor(static_cast<float>(lx * fe.frameW) / static_cast<float>(fe.tileW)));
										if (wrapTile) {
											sx = ((sx % fe.frameW) + fe.frameW) % fe.frameW;
										} else {
											sx = std::max(0, std::min(fe.frameW - 1, sx));
										}
										const uint8_t* sp = srcFrame + (sy * fe.frameW + sx) * 4;
										uint8_t* dp = scaled.data() + (y * upW + x) * 4;
										dp[0] = sp[0]; dp[1] = sp[1]; dp[2] = sp[2]; dp[3] = sp[3];
									}
								}
								// Texture::subBuffer regenerates mipmaps via glGenerateMipmap
								atTex->subBuffer(rctx, scaled.data(), upX, upY, upW, upH, 0);
							}
						}
					}

					// Player persistent fire ticks (1 dmg every 20 ticks)
					if (gPlayerFireTicks > 0) {
						--gPlayerFireTicks;
						if (!gGuiContext.isCreative && (gPlayerFireTicks % 20) == 0) {
							damagePlayer(1, Vec3::ZERO, EntityDamageCause::FireTick, false);
						}
					}

					// Paintings 100-tick survives() check
					{
						auto& paintings = PaintingSystem::getPaintings();
						for (size_t pi = 0; pi < paintings.size(); ) {
							if (++paintings[pi].tickCounter >= 100) {
								paintings[pi].tickCounter = 0;
								if (!paintings[pi].survives(reg, paintings, static_cast<int>(pi))) {
									if (!gGuiContext.isCreative && Item::mPainting) {
										spawnWorldItem(worldItems, ItemInstance(Item::mPainting, 1, 0),
										               Vec3(paintings[pi].x, paintings[pi].y, paintings[pi].z), Vec3(0, 2.0f, 0), 0.25f);
									}
									paintings.erase(paintings.begin() + pi);
									continue;
								}
							}
							++pi;
						}
					}

					// Falling blocks tick (gravity -0.04/tick, drag 0.98) + Anvil fall damage & degrade
					for (size_t fi = 0; fi < sFallingBlocks.size();) {
						FallingBlockEnt& fb = sFallingBlocks[fi];
						fb.vy = (fb.vy - 0.04f) * 0.98f;
						fb.y += fb.vy;
						BlockPos belowPos(Math::floor(fb.x), Math::floor(fb.y - 0.01f), Math::floor(fb.z));
						if (fb.y <= 0.0f) {
							sFallingBlocks.erase(sFallingBlocks.begin() + fi);
							continue;
						}
						if (Block::mSand && !static_cast<const HeavyBlock*>(Block::mSand)->isFree(reg, belowPos)) {
							BlockPos landPos = belowPos.above();
							int dimMaxY = static_cast<int>(reg.getDimension().getHeight());
							while (landPos.y < dimMaxY - 1 && !static_cast<const HeavyBlock*>(Block::mSand)->isFree(reg, landPos)) {
								++landPos.y;
							}
							float fallDist = fb.startY - fb.y;
							bool isAnvil = (Block::mAnvil && fb.id == Block::mAnvil->mID);
							bool brokenAnvil = false;
							DataID placeData = fb.data;
							if (isAnvil) {
								SoundEngine::playEvent("random.anvil_land",
								                       landPos.x + 0.5f, landPos.y + 0.5f, landPos.z + 0.5f,
								                       0.3f, 0.9f + ParticleSystem::rand01() * 0.1f);
								if (fallDist > 1.0f) {
									int dmg = std::min(40, std::max(0, static_cast<int>(std::floor(fallDist - 1.0f)) * 2));
									if (dmg > 0) {
										AABB landBB(static_cast<float>(landPos.x), static_cast<float>(landPos.y), static_cast<float>(landPos.z),
										            static_cast<float>(landPos.x + 1), static_cast<float>(landPos.y + 1), static_cast<float>(landPos.z + 1));
										if (!gGuiContext.isCreative && landBB.intersects(c.mBB)) {
											damagePlayer(dmg, Vec3::ZERO, EntityDamageCause::Anvil, false);
										}
									}
									int curDmg = Block::mAnvil->getBlockState(BlockState::Damage).get<int>(placeData);
									++curDmg;
									if (curDmg > 2) {
										brokenAnvil = true;
									} else {
										Block::mAnvil->getBlockState(BlockState::Damage).set(placeData, curDmg);
									}
								}
							}
							if (!brokenAnvil) {
								if (reg.getBlockID(landPos) == BlockID::AIR || reg.getMaterial(landPos).isReplaceable()) {
									reg.setBlockAndData(landPos, FullBlock(fb.id, placeData), Block::UPDATE_ALL);
									updateLightingAndRebuildChunks(reg, landPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
								} else if (!fb.creative && Block::mBlocks[fb.id]) {
									playBlockSoundEvent("break", fb.id, landPos.x + 0.5f, landPos.y + 0.5f, landPos.z + 0.5f);
									Block::mBlocks[fb.id]->popResource(reg, landPos, ItemInstance(fb.id, 1, placeData));
								}
							}
							sFallingBlocks.erase(sFallingBlocks.begin() + fi);
						} else {
							++fi;
						}
					}

					// 1:1 Level::animateTick (100 random blocks in r=16)
					BlockPos basePos(Math::floor(c.mPos.x), Math::floor(c.mPos.y), Math::floor(c.mPos.z));
					Random& animRng = lvl.getRandom();
					int dimMaxY = static_cast<int>(reg.getDimension().getHeight());
					for (int ai = 0; ai < 100; ++ai) {
						BlockPos ap(basePos.x + animRng.nextGaussianInt(16),
						            basePos.y + animRng.nextGaussianInt(16),
						            basePos.z + animRng.nextGaussianInt(16));
						if (ap.y >= 1 && ap.y < dimMaxY - 1) {
							const Block& animBlk = reg.getBlock(ap);
							animBlk.animateTick(reg, ap, animRng);
							if (&animBlk == Block::mFire) {
								SoundEngine::playIndividualEvent("fire", ap.x + 0.5f, ap.y + 0.5f, ap.z + 0.5f);
							} else if (&animBlk == Block::mPortal) {
								if (animRng.nextInt(10) == 0) {
									SoundEngine::playIndividualEvent("portal", ap.x + 0.5f, ap.y + 0.5f, ap.z + 0.5f);
								}
							} else if (&animBlk == Block::mFlowingWater || &animBlk == Block::mStillWater) {
								if (animRng.nextInt(16) == 0) {
									int depth = reg.getData(ap) & 0xF;
									if (depth >= 1 && depth <= 7) {
										SoundEngine::playIndividualEvent("water", ap.x + 0.5f, ap.y + 0.5f, ap.z + 0.5f);
									}
								}
							} else if (&animBlk == Block::mFlowingLava || &animBlk == Block::mStillLava) {
								if (reg.getBlockID(ap.above()) == BlockID::AIR) {
									if (animRng.nextInt(100) == 0) {
										SoundEngine::playIndividualEvent("lava.pop", ap.x + 0.5f, ap.y + 0.5f, ap.z + 0.5f);
									}
									if (animRng.nextInt(50) == 0) {
										SoundEngine::playIndividualEvent("lava", ap.x + 0.5f, ap.y + 0.5f, ap.z + 0.5f);
									}
								}
							}
						}
					}
				}
				minecartAlpha = worldTickAccum / 0.05f;

				// Ambient torch / lit furnace particles near player (1:1 MCPE 0.8.1 TorchTile/FurnaceTile::animateTick)
				static float ambientParticleAccum = 0.0f;
				ambientParticleAccum += clampedDt;
				if (ambientParticleAccum >= 0.18f) {
					ambientParticleAccum = 0.0f;
					BlockSource& reg = c.getRegion();
					int px = Math::floor(c.mPos.x);
					int py = Math::floor(c.mPos.y);
					int pz = Math::floor(c.mPos.z);
					int dimMaxY = static_cast<int>(reg.getDimension().getHeight());
					for (int i = 0; i < 6; ++i) {
						int rx = px + (std::rand() % 13) - 6;
						int ry = py + (std::rand() % 9) - 4;
						int rz = pz + (std::rand() % 13) - 6;
						if (ry < 1 || ry >= dimMaxY - 1) continue;
						BlockPos bpos(rx, ry, rz);
						FullBlock fb = reg.getBlockAndData(bpos);
						if ((Block::mTorch && fb.id == Block::mTorch->mID) ||
						    (Block::mLitRedStoneTorch && fb.id == Block::mLitRedStoneTorch->mID)) {
							float tx = rx + 0.5f;
							float ty = ry + 0.7f;
							float tz = rz + 0.5f;
							switch (fb.data & 7) {
								case TorchBlock::TORCH_WEST:  tx -= 0.27f; ty += 0.22f; break;
								case TorchBlock::TORCH_EAST:  tx += 0.27f; ty += 0.22f; break;
								case TorchBlock::TORCH_NORTH: tz -= 0.27f; ty += 0.22f; break;
								case TorchBlock::TORCH_SOUTH: tz += 0.27f; ty += 0.22f; break;
								default: break;
							}
							if (Block::mLitRedStoneTorch && fb.id == Block::mLitRedStoneTorch->mID) {
								ParticleSystem::spawnRedDust(tx, ty, tz, &reg);
							} else {
								ParticleSystem::spawnTorchSmoke(tx, ty, tz, &reg);
							}
						} else if (Block::mLitFurnace && fb.id == Block::mLitFurnace->mID) {
							int dir = Block::mLitFurnace->getBlockState(BlockState::FacingDirection).get<int>(fb.data);
							float fx = rx + 0.5f;
							float fy = ry + (ParticleSystem::rand01() * 6.0f) * 0.0625f;
							float fz = rz + 0.5f;
							float ss = ParticleSystem::rand01() * 0.6f - 0.3f;
							if (dir == Facing::WEST) {
								fx -= 0.52f; fz += ss;
							} else if (dir == Facing::EAST) {
								fx += 0.52f; fz += ss;
							} else if (dir == Facing::NORTH) {
								fx += ss; fz -= 0.52f;
							} else {
								fx += ss; fz += 0.52f;
							}
							ParticleSystem::spawnFurnaceSmoke(fx, fy, fz, &reg);
						}
					}
				}

				float mobRiderFwd = 0.0f;
				float mobRiderStrafe = 0.0f;
				float mobRiderJumpScale = 0.0f;
				static float sHorseJumpChargeTicks = 0.0f;
				static bool sHorseJumpCharging = false;
				if (c.ridingMobId != 0 && gGuiContext.currentScreen == nullptr) {
					if (glinput.KeyDown(GLFW_KEY_W)) mobRiderFwd += 1.0f;
					if (glinput.KeyDown(GLFW_KEY_S)) mobRiderFwd -= 1.0f;
					if (glinput.KeyDown(GLFW_KEY_A)) mobRiderStrafe -= 1.0f;
					if (glinput.KeyDown(GLFW_KEY_D)) mobRiderStrafe += 1.0f;
					const WorldMobEntity* rmInput = mobManager.findMobById(c.ridingMobId);
					const bool canHorseJump = (rmInput && rmInput->isEquine() && rmInput->isTamed && rmInput->isSaddled);
					const bool spaceDown = glinput.KeyDown(GLFW_KEY_SPACE);
					if (canHorseJump) {
						if (spaceDown && (rmInput->onGround || sHorseJumpCharging)) {
							sHorseJumpCharging = true;
							sHorseJumpChargeTicks += clampedDt * 20.0f;
							float chargePct = (sHorseJumpChargeTicks < 10.0f)
								? (sHorseJumpChargeTicks * 10.0f)
								: (90.0f + 10.0f * std::pow(0.8f, sHorseJumpChargeTicks - 10.0f));
							gGuiContext.horseJumpCharge = std::clamp(chargePct / 100.0f, 0.0f, 1.0f);
						} else if (sHorseJumpCharging) {
							int chargeInt = static_cast<int>(std::round(gGuiContext.horseJumpCharge * 100.0f));
							mobRiderJumpScale = (chargeInt >= 90)
								? 1.0f
								: (0.4f + 0.4f * (static_cast<float>(chargeInt) / 90.0f));
							sHorseJumpCharging = false;
							sHorseJumpChargeTicks = 0.0f;
							gGuiContext.horseJumpCharge = 0.0f;
						} else {
							sHorseJumpChargeTicks = 0.0f;
							gGuiContext.horseJumpCharge = 0.0f;
						}
					} else {
						sHorseJumpCharging = false;
						sHorseJumpChargeTicks = 0.0f;
						gGuiContext.horseJumpCharge = 0.0f;
					}
					if (c.isSneaking()) {
						if (auto* prevMob = mobManager.findMobById(c.ridingMobId)) {
							prevMob->riddenByPlayer = false;
							c.teleportTo(prevMob->pos.x, prevMob->pos.y + 0.35f + c.mHeightOffset, prevMob->pos.z);
						}
						c.ridingMobId = 0;
						sHorseJumpCharging = false;
						sHorseJumpChargeTicks = 0.0f;
						gGuiContext.horseJumpCharge = 0.0f;
					}
				} else {
					sHorseJumpCharging = false;
					sHorseJumpChargeTicks = 0.0f;
					gGuiContext.horseJumpCharge = 0.0f;
				}

				std::vector<Vec3> endCrystalPositions;
				for (const auto& ec : ProjectileTntSystem::getEndCrystals()) {
					endCrystalPositions.emplace_back(ec.x, ec.y, ec.z);
				}
				if (curDimId == DimensionId::TheEnd && commandContext.level) {
					bool hasActiveDragon = false;
					for (const auto& wm : mobManager.mobs) {
						if (wm.type == MobType::EnderDragon) { hasActiveDragon = true; break; }
					}
					bool rebuildEndCenter = !gEndDragonFight.arenaInitialized;
					gEndDragonFight.ensureEndArena(
						c.getRegion(), *commandContext.level, endCrystalPositions, hasActiveDragon,
						[&](const Vec3& cPos) {
							ProjectileTntSystem::spawnEndCrystal(cPos.x, cPos.y, cPos.z);
							endCrystalPositions.push_back(cPos);
						},
						[&]() {
							mobManager.spawnMobAt(MobType::EnderDragon, 0.5f, 110.0f, 0.5f);
						});
					if (rebuildEndCenter && gEndDragonFight.arenaInitialized) {
						updateLightingAndRebuildChunks(c.getRegion(), gEndDragonFight.podiumPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
					}
					static float dragonRespawnAccum = 0.0f;
					dragonRespawnAccum += clampedDt;
					while (dragonRespawnAccum >= 0.05f) {
						dragonRespawnAccum -= 0.05f;
						if (gEndDragonFight.respawning && gEndDragonFight.respawnTicks == 100 && commandContext.dim) {
							ChunkSource& endSrc = commandContext.dim->getChunkSource();
							for (const auto& sp : gEndDragonFight.spikes) {
								const ChunkPos scp(sp.getCenterX() >> 4, sp.getCenterZ() >> 4);
								for (int dx = -1; dx <= 1; ++dx) {
									for (int dz = -1; dz <= 1; ++dz) {
										acquireHeldChunk(endSrc, ChunkPos(scp.x + dx, scp.z + dz));
									}
								}
							}
							WorkerPool::drainWorkerPool(WorkerRole::Disk);
							WorkerPool::drainWorkerPool(WorkerRole::Streaming);
							WorkerPool::drainWorkerPool(WorkerRole::MainThread);
						}
						bool wasRespawning = gEndDragonFight.respawning;
						gEndDragonFight.tickRespawn(
							c.getRegion(), *commandContext.level, endCrystalPositions,
							[&](const Vec3& cPos) {
								ProjectileTntSystem::spawnEndCrystal(cPos.x, cPos.y, cPos.z);
								endCrystalPositions.push_back(cPos);
							},
							[&](const Vec3& nearPos, float maxRad) {
								auto& crs = ProjectileTntSystem::getEndCrystals();
								for (size_t ci = 0; ci < crs.size(); ) {
									float dx = crs[ci].x - nearPos.x;
									float dy = crs[ci].y - nearPos.y;
									float dz = crs[ci].z - nearPos.z;
									if (dx * dx + dy * dy + dz * dz <= maxRad * maxRad) {
										SoundEngine::playIndividualEvent("explode", crs[ci].x, crs[ci].y + 0.5f, crs[ci].z);
										ParticleSystem::spawnExplosion(crs[ci].x, crs[ci].y + 0.5f, crs[ci].z, 2.0f, &c.getRegion());
										crs[ci] = crs.back();
										crs.pop_back();
									} else {
										++ci;
									}
								}
							},
							[&]() {
								mobManager.spawnMobAt(MobType::EnderDragon, 0.5f, 110.0f, 0.5f);
							});
						if (wasRespawning && !gEndDragonFight.respawning) {
							updateLightingAndRebuildChunks(c.getRegion(), gEndDragonFight.podiumPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							for (const auto& sp : gEndDragonFight.spikes) {
								updateLightingAndRebuildChunks(c.getRegion(), BlockPos(sp.getCenterX(), sp.getHeight(), sp.getCenterZ()), rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							}
						}
					}
				}
				if (c.mPlayer) {
					c.mPlayer->mAbilities.mInvulnerable = gGuiContext.isCreative;
				}

				mobManager.peaceful = (gGuiOptions.difficulty == 0);
				mobManager.difficulty = gGuiOptions.difficulty;
				mobManager.update(
					clampedDt,
					c.getRegion(),
					Vec3(c.mPos.x, c.mPos.y, c.mPos.z),
					c.mBB,
					skyInfo.sunFactor,
					gGuiContext.isCreative,
					allowPickup && (gGuiContext.health > 0),
					damagePlayer,
					[&](const Vec3& expPos, float radius) {
						performExplosion(c.getRegion(), expPos, radius, 0.9f, true, false, EntityDamageCause::EntityExplosion);
					},
					[&](const ItemInstance& dropItem, const Vec3& dropPos) {
						static Random mobDropRng2;
						Vec3 dvel((mobDropRng2.nextFloat() - 0.5f) * 2.4f, 3.0f, (mobDropRng2.nextFloat() - 0.5f) * 2.4f);
						spawnWorldItem(worldItems, dropItem, dropPos, dvel, 0.25f);
					},
					&gGuiContext.inventorySlots[std::max(0, std::min(8, gGuiContext.selectedHotbarSlot))],
					[&](const Vec3& pos, float hw, float h) {
						ParticleSystem::spawnDeathPoof(pos.x, pos.y, pos.z, hw, h, &c.getRegion());
					},
					[&](const Vec3& pos, float hw, float h, int count) {
						for (int k = 0; k < count; ++k) {
							float hx = pos.x + (ParticleSystem::rand01() * 2.0f - 1.0f) * hw;
							float hy = pos.y + 0.5f + ParticleSystem::rand01() * h;
							float hz = pos.z + (ParticleSystem::rand01() * 2.0f - 1.0f) * hw;
							ParticleSystem::spawnHeart(hx, hy, hz,
							                           ParticleSystem::randSigned() * 0.02f,
							                           ParticleSystem::randSigned() * 0.02f,
							                           ParticleSystem::randSigned() * 0.02f,
							                           &c.getRegion());
						}
					},
					[&](const Vec3& sbPos, const Vec3& sbDir) {
						ProjectileTntSystem::spawnThrown(ProjectileTntSystem::ThrownType::Snowball,
						                                 sbPos, sbDir, 0.0f, 0.0f, 0, false);
					},
					c.ridingMobId,
					mobRiderFwd,
					mobRiderStrafe,
					static_cast<float>(c.yaw),
					mobRiderJumpScale,
					[&](const Vec3& pos, float hw, float h) {
						for (int k = 0; k < 7; ++k) {
							float sx = pos.x + (ParticleSystem::rand01() * 2.0f - 1.0f) * hw;
							float sy = pos.y + 0.5f + ParticleSystem::rand01() * h;
							float sz = pos.z + (ParticleSystem::rand01() * 2.0f - 1.0f) * hw;
							ParticleSystem::spawnSmoke(sx, sy, sz,
							                           ParticleSystem::randSigned() * 0.02f,
							                           0.05f,
							                           ParticleSystem::randSigned() * 0.02f,
							                           100,
							                           &c.getRegion());
						}
					},
					[&](int mobEffectId, int durationTicks, int amplifier) {
						if (c.mPlayer) {
							c.mPlayer->addEffect(MobEffectInstance(mobEffectId, durationTicks, amplifier, false, true));
						}
					},
					[&](const Vec3& fbPos, const Vec3& fbDir, bool isLarge) {
						ProjectileTntSystem::spawnThrown(
							isLarge ? ProjectileTntSystem::ThrownType::LargeFireball : ProjectileTntSystem::ThrownType::SmallFireball,
							fbPos, fbDir, 0.0f, 0.0f, 0, false);
					},
					[&](const Vec3& potPos, const Vec3& potDir, int auxValue) {
						ProjectileTntSystem::spawnThrown(
							ProjectileTntSystem::ThrownType::SplashPotion,
							potPos, potDir, 0.0f, 0.0f, auxValue, false);
					},
					[&](const Vec3& pPos, int particleKind) {
						if (particleKind == 0) ParticleSystem::spawnFlame(pPos.x, pPos.y, pPos.z, 0.0f, 0.02f, 0.0f);
						else if (particleKind == 1) ParticleSystem::spawnLargeSmoke(pPos.x, pPos.y, pPos.z, 0.0f, 0.04f, 0.0f, &c.getRegion());
						else if (particleKind == 2) ParticleSystem::spawnWitchSpell(pPos.x, pPos.y, pPos.z, &c.getRegion());
						else if (particleKind == 3) ParticleSystem::spawnSlimeParticles(pPos.x, pPos.y, pPos.z, 6, &c.getRegion());
						else if (particleKind == 4) ParticleSystem::spawnPortal(pPos.x, pPos.y, pPos.z, 1);
						else if (particleKind == 5) ParticleSystem::spawnBubble(pPos.x, pPos.y, pPos.z);
						else if (particleKind == 6) ParticleSystem::spawnDragonBreath(pPos.x, pPos.y, pPos.z, &c.getRegion());
						else if (particleKind == 7) ParticleSystem::spawnWaterSplash(pPos.x, pPos.y, pPos.z, 0.0f, 0.1f, 0.0f, &c.getRegion());
					},
					Vec3(c.cameraFront.x, c.cameraFront.y, c.cameraFront.z),
					(Block::mPumpkin && !gGuiContext.armorSlots[0].isNull() && gGuiContext.armorSlots[0].getId() == Block::mPumpkin->mID),
					[&](const Vec3& sbPos, int initAxis, bool targetsPlayer, const Vec3& targetPos, int targetMobId) {
						ProjectileTntSystem::spawnShulkerBullet(sbPos, initAxis, targetsPlayer, targetPos, targetMobId);
					},
					[&]() {
						gElderGhostTimer = 3.0f;
					},
					&endCrystalPositions,
					[&](const Vec3& wsPos, const Vec3& wsDir, bool isDangerous) {
						ProjectileTntSystem::spawnWitherSkull(wsPos, wsDir, isDangerous);
					},
					[&](const Vec3& dfPos, const Vec3& dfDir) {
						ProjectileTntSystem::spawnDragonFireball(dfPos, dfDir);
					},
					[&](const Vec3& dbPos, float radius, float durationSec) {
						ProjectileTntSystem::spawnAreaEffectCloud(dbPos.x, dbPos.y, dbPos.z, 0, false, true, radius, durationSec);
					},
					[&](const Vec3&) {
						if (commandContext.dim) {
							const BlockPos nextGw = gEndDragonFight.peekNextGatewayPos();
							const ChunkPos gwCp(nextGw.x >> 4, nextGw.z >> 4);
							ChunkSource& endSrc = commandContext.dim->getChunkSource();
							for (int dx = -1; dx <= 1; ++dx) {
								for (int dz = -1; dz <= 1; ++dz) {
									acquireHeldChunk(endSrc, ChunkPos(gwCp.x + dx, gwCp.z + dz));
								}
							}
							WorkerPool::drainWorkerPool(WorkerRole::Disk);
							WorkerPool::drainWorkerPool(WorkerRole::Streaming);
							WorkerPool::drainWorkerPool(WorkerRole::MainThread);
						}
						gEndDragonFight.onDragonKilled(c.getRegion());
						mobManager.dragonPreviouslyKilled = gEndDragonFight.previouslyKilled;
						persistEndDragonFight(commandContext.level);
						updateLightingAndRebuildChunks(c.getRegion(), gEndDragonFight.podiumPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
						if (gEndDragonFight.hasLastGateway) {
							updateLightingAndRebuildChunks(c.getRegion(), gEndDragonFight.lastGatewayPos, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
						}
					},
					[&](int fireTicks) {
						if (!gGuiContext.isCreative) {
							gPlayerFireTicks = std::max(gPlayerFireTicks, fireTicks);
						}
					});
				flushWorldChangedBlocks(c.getRegion());
				gGuiContext.hasBossBar = mobManager.getActiveBossInfo(Vec3(c.mPos.x, c.mPos.y, c.mPos.z), gGuiContext.bossName, gGuiContext.bossHealthFrac);
				gGuiContext.playerHasWither = (c.mPlayer && MobEffect::WITHER && c.mPlayer->hasEffect(*MobEffect::WITHER));
				gGuiContext.playerHasPoison = (c.mPlayer && MobEffect::POISON && c.mPlayer->hasEffect(*MobEffect::POISON));
				// Sync equine chest UI back into the mob (15 slots; overflow slots 15..26 return to player)
				if (gMobChestOpenId != 0) {
					WorldMobEntity* chm = mobManager.findMobById(gMobChestOpenId);
					auto cit = gGuiContext.chests.find(BlockCoordKey{ INT_MIN, gMobChestOpenId, INT_MIN + 1 });
					if (chm && cit != gGuiContext.chests.end()) {
						ChestData& cd = cit->second;
						for (size_t si = 0; si < cd.slots.size(); ++si) {
							if (si < chm->chestSlots.size()) {
								chm->chestSlots[si] = cd.slots[si];
							} else if (!cd.slots[si].isNull()) {
								gGuiContext.addItemToInventory(cd.slots[si]);
								cd.slots[si].setNull();
							}
						}
						if (gGuiContext.currentScreen == nullptr) {
							gGuiContext.chests.erase(cit);
							gMobChestOpenId = 0;
						}
					} else if (gGuiContext.currentScreen == nullptr) {
						gMobChestOpenId = 0;
					}
				}
				gGuiContext.isRidingMount = false;
				gGuiContext.isRidingJumpableMount = false;
				gGuiContext.riddenMobHealth = 0;
				gGuiContext.riddenMobMaxHealth = 0;
				if (c.ridingMobId != 0) {
					const WorldMobEntity* rm = mobManager.findMobById(c.ridingMobId);
					if (!rm || rm->isDying || !rm->riddenByPlayer) {
						if (rm) {
							c.teleportTo(rm->pos.x, rm->pos.y + 0.35f + c.mHeightOffset, rm->pos.z);
						}
						c.ridingMobId = 0;
						gGuiContext.horseJumpCharge = 0.0f;
					} else {
						gGuiContext.isRidingMount = rm->isEquine();
						gGuiContext.isRidingJumpableMount = (rm->isEquine() && rm->isTamed && rm->isSaddled);
						gGuiContext.riddenMobHealth = rm->health;
						gGuiContext.riddenMobMaxHealth = rm->maxHealth;
						float seatOffX = 0.0f, seatOffZ = 0.0f;
						if (rm->isEquine()) {
							float yr = rm->yaw * (3.14159265f / 180.0f);
							float backOff = 0.2f * rm->getEquineAgeScale();
							seatOffX = std::sin(yr) * backOff;
							seatOffZ = -std::cos(yr) * backOff;
						}
						float sx = rm->pos.x + seatOffX;
						float sz = rm->pos.z + seatOffZ;
						float eyeY = rm->pos.y + rm->getRideHeight() + (c.mHeightOffset - 0.5f);
						float feetY = eyeY - c.mHeightOffset;
						c.mBB.set(sx - 0.3f, feetY, sz - 0.3f, sx + 0.3f, feetY + 1.8f, sz + 0.3f);
						c.mPos = glm::vec3(sx, eyeY, sz);
						c.mCurrPos = c.mPos;
						c.mCurrFeetY = feetY;
						c.mRenderFeetY = feetY;
						c.syncPlayerTransform();
					}
				}
				MinecartSystem::syncMobRiders(mobManager.mobs);

				// Update arrows
				{
					auto& arrows = ProjectileTntSystem::getArrows();
					BlockSource& reg = c.getRegion();
					for (size_t ai = 0; ai < arrows.size();) {
						auto& a = arrows[ai];
						a.age += clampedDt;
						if (a.age > 20.0f) {
							arrows[ai] = arrows.back();
							arrows.pop_back();
							continue;
						}
						if (!a.inGround) {
							BlockID curBid = reg.getBlockID(BlockPos(Math::floor(a.x), Math::floor(a.y), Math::floor(a.z)));
							bool inWater = (curBid == 8 || curBid == 9);
							float dragPerTick = inWater ? 0.60f : 0.99f;
							if (inWater && ParticleSystem::rand01() < 0.35f) {
								ParticleSystem::spawnBubble(a.x, a.y, a.z, a.vx * 0.05f, a.vy * 0.05f, a.vz * 0.05f);
							}
							float drag = std::pow(dragPerTick, clampedDt * 20.0f);
							a.vx *= drag;
							a.vz *= drag;
							a.vy = a.vy * drag - 20.0f * clampedDt;
							ProjectileTntSystem::updateArrowOrientation(a);
							float nx = a.x + a.vx * clampedDt;
							float ny = a.y + a.vy * clampedDt;
							float nz = a.z + a.vz * clampedDt;
							float stepLen = std::sqrt((nx - a.x) * (nx - a.x) + (ny - a.y) * (ny - a.y) + (nz - a.z) * (nz - a.z));
							bool hitEntity = false;
							if (a.fromPlayer && stepLen > 0.001f) {
								float mobHitDist = 0.0f;
								int hitMob = mobManager.raycastMob(
									Vec3(a.x, a.y, a.z),
									Vec3((nx - a.x) / stepLen, (ny - a.y) / stepLen, (nz - a.z) / stepLen),
									stepLen + 0.35f, mobHitDist);
								if (hitMob >= 0) {
									WorldMobEntity& hitWm = mobManager.mobs[static_cast<size_t>(hitMob)];
									if (hitWm.type == MobType::EnderMan) {
										mobManager.tryDodgeProjectile(hitMob, reg);
										hitEntity = true;
									} else if ((hitWm.type == MobType::Shulker && hitWm.shulkerPeek <= 0.01f) ||
									           (hitWm.type == MobType::WitherBoss && hitWm.isPowered) ||
									           (hitWm.type == MobType::EnderDragon && (hitWm.dragonPhase == 4 || hitWm.dragonPhase == 5))) {
										if (hitWm.type == MobType::EnderDragon) a.flaming = true;
										a.vx *= -0.5f;
										a.vy *= -0.5f;
										a.vz *= -0.5f;
										ProjectileTntSystem::updateArrowOrientation(a);
										a.x += a.vx * 0.05f;
										a.y += a.vy * 0.05f;
										a.z += a.vz * 0.05f;
										if (hitWm.type == MobType::Shulker) {
											SoundEngine::playEntitySound("hurt_closed", "shulker", hitWm.pos.x, hitWm.pos.y + 0.5f, hitWm.pos.z, false);
										}
										++ai;
										continue;
									} else {
										static Random arrowDropRng;
										auto spawnArrowDrop = [&](const ItemInstance& dropItem, const Vec3& dropPos) {
											Vec3 dvel((arrowDropRng.nextFloat() - 0.5f) * 2.4f, 3.0f, (arrowDropRng.nextFloat() - 0.5f) * 2.4f);
											spawnWorldItem(worldItems, dropItem, dropPos, dvel, 0.25f);
										};
										bool landed = (hitWm.type == MobType::EnderDragon)
											? mobManager.damageDragonPart(hitMob, a.damage, Vec3(nx, ny, nz), spawnArrowDrop, a.fromPlayer)
											: mobManager.damageMob(hitMob, a.damage, Vec3(a.vx, 0.0f, a.vz), spawnArrowDrop, a.punchLevel);
										if (landed && hitMob < static_cast<int>(mobManager.mobs.size())) {
											WorldMobEntity& wm = mobManager.mobs[static_cast<size_t>(hitMob)];
											if (a.flaming) {
												wm.onFireTicks = std::max(wm.onFireTicks, 100);
											}
											if (a.potionAux > 0) {
												if (auto pot = Potion::getPotion(a.potionAux - 1)) {
													int effId = pot->getMobEffectId();
													if (rendererIsUndeadMob(wm.type)) { if (effId == 6) effId = 7; else if (effId == 7) effId = 6; }
													if (!MobManager::canBeAffectedByPotion(wm.type, effId)) {
														// Immune (e.g. Spider/CaveSpider immune to Poison)
													} else if (MobEffect::WEAKNESS && effId == MobEffect::WEAKNESS->getId()) {
														wm.hasWeakness = true;
													} else if (MobEffect::POISON && effId == MobEffect::POISON->getId()) {
														const auto& pe = pot->getMobEffect();
														wm.poisonTimer = std::max(wm.poisonTimer, static_cast<float>(std::max(20, pe.getDuration() / 8)) * 0.05f);
														wm.poisonAmplifier = std::max(wm.poisonAmplifier, pe.getAmplifier());
													} else if (MobEffect::MOVEMENT_SLOWDOWN && effId == MobEffect::MOVEMENT_SLOWDOWN->getId()) {
														const auto& pe = pot->getMobEffect();
														wm.slownessTimer = std::max(wm.slownessTimer, static_cast<float>(std::max(20, pe.getDuration() / 8)) * 0.05f);
														wm.slownessAmplifier = std::max(wm.slownessAmplifier, pe.getAmplifier());
													} else if (effId == 7) {
														mobManager.damageMob(hitMob, 6, Vec3::ZERO, [&](const ItemInstance& dropItem, const Vec3& dp) {
															spawnWorldItem(worldItems, dropItem, dp, Vec3::ZERO, 0.25f);
														}, 0, 0.0f, a.fromPlayer, 0, false, 0, true);
													} else if (effId == 6) {
														wm.health = std::min(wm.maxHealth, wm.health + 4);
													}
												}
											}
										}
										if (landed && a.damage > 0) {
											SoundEngine::playIndividualEvent("bow.hit", nx, ny, nz);
										}
										hitEntity = true;
									}
								}
							} else if (!a.fromPlayer) {
								if (nx >= c.mBB.min.x && nx <= c.mBB.max.x &&
								    ny >= c.mBB.min.y && ny <= c.mBB.max.y &&
								    nz >= c.mBB.min.z && nz <= c.mBB.max.z) {
									if (a.damage > 0) {
										SoundEngine::playIndividualEvent("bow.hit", nx, ny, nz);
									}
									damagePlayer(a.damage, Vec3(a.vx, 0.0f, a.vz), EntityDamageCause::Projectile, true);
									if (a.flaming && !gGuiContext.isCreative) {
										gPlayerFireTicks = std::max(gPlayerFireTicks, 100);
									}
									if (a.potionAux > 0 && c.mPlayer) {
										if (auto pot = Potion::getPotion(a.potionAux - 1); pot && pot->getMobEffectId() != 0) {
											const MobEffectInstance& base = pot->getMobEffect();
											if (base.getId() == 6) c.mPlayer->heal(std::max(1, 4 << base.getAmplifier()));
											else if (base.getId() == 7 && !gGuiContext.isCreative) damagePlayer(std::max(1, 6 << base.getAmplifier()), Vec3::ZERO, EntityDamageCause::Magic, false);
											else c.mPlayer->addEffect(MobEffectInstance(base.getId(), std::max(1, static_cast<int>(base.getDuration() * 0.125f)), base.getAmplifier(), base.isAmbient(), base.isVisible()));
										}
									}
									hitEntity = true;
								}
							}
							if (a.flaming && !hitEntity && ParticleSystem::rand01() < 0.45f) {
								ParticleSystem::spawnFlame(nx, ny, nz, 0.0f, 0.01f, 0.0f);
							}
							if (a.potionAux > 0 && !hitEntity && ParticleSystem::rand01() < 0.35f) {
								ParticleSystem::spawnWitchSpell(nx, ny, nz, &reg);
							}
							if (hitEntity) {
								arrows[ai] = arrows.back();
								arrows.pop_back();
								continue;
							}
							HitResult blockHit = reg.clip(Vec3(a.x, a.y, a.z), Vec3(nx, ny, nz), false, true, 50, false);
							if ((blockHit.isHit() && blockHit.isTile()) ||
							    reg.isSolidBlockingBlock(BlockPos(Math::floor(nx), Math::floor(ny), Math::floor(nz)))) {
								ProjectileTntSystem::updateArrowOrientation(a);
								if (blockHit.isHit() && blockHit.isTile() && stepLen > 0.0001f) {
									const Vec3& hp = blockHit.getPos();
									float dirX = (nx - a.x) / stepLen;
									float dirY = (ny - a.y) / stepLen;
									float dirZ = (nz - a.z) / stepLen;
									a.x = hp.x - dirX * 0.05f;
									a.y = hp.y - dirY * 0.05f;
									a.z = hp.z - dirZ * 0.05f;
								}
								a.inGround = true;
								a.vx = a.vy = a.vz = 0.0f;
								if (a.damage > 0) {
									SoundEngine::playIndividualEvent("bow.hit", a.x, a.y, a.z);
								}
							} else {
								a.x = nx; a.y = ny; a.z = nz;
							}
						}
						++ai;
					}
				}

				// Update thrown projectiles (Snowball, Egg, EnderPearl, SplashPotion, LingeringPotion, ExpBottle)
				{
					auto& thrown = ProjectileTntSystem::getThrownProjectiles();
					BlockSource& reg = c.getRegion();
					for (size_t pi = 0; pi < thrown.size();) {
						auto& p = thrown[pi];
						p.age += clampedDt;
						if (p.age > 20.0f || p.y < -32.0f) {
							thrown[pi] = thrown.back();
							thrown.pop_back();
							continue;
						}

						if (p.type == ProjectileTntSystem::ThrownType::ShulkerBullet) {
							p.spinAngle += clampedDt * 180.0f;
							if (p.targetsPlayer) {
								p.targetPosX = c.mPos.x;
								p.targetPosY = c.mPos.y - c.mHeightOffset + 0.9f;
								p.targetPosZ = c.mPos.z;
							}
							p.targetX += clampedDt;
							while (p.targetX >= 0.05f) {
								p.targetX -= 0.05f;
								--p.homingSteps;
								if (p.homingSteps <= 0) {
									p.homingSteps = 10 + (std::rand() % 11);
									float diffs[3] = { p.targetPosX - p.x, p.targetPosY - p.y, p.targetPosZ - p.z };
									int candAxes[3];
									int candCount = 0;
									for (int ax = 0; ax < 3; ++ax) {
										if (std::abs(diffs[ax]) <= 0.15f) continue;
										int sign = (diffs[ax] > 0.0f) ? 1 : -1;
										BlockPos probe(Math::floor(p.x) + (ax == 0 ? sign : 0),
										               Math::floor(p.y) + (ax == 1 ? sign : 0),
										               Math::floor(p.z) + (ax == 2 ? sign : 0));
										if (!reg.isSolidBlockingBlock(probe)) {
											candAxes[candCount++] = ax;
										}
									}
									if (candCount > 0) {
										p.homingAxis = candAxes[std::rand() % candCount];
									} else {
										p.homingAxis = std::rand() % 3;
									}
								}
								constexpr float kBulletSpeed = 3.0f;
								float diffs[3] = { p.targetPosX - p.x, p.targetPosY - p.y, p.targetPosZ - p.z };
								float dvx = (p.homingAxis == 0) ? ((diffs[0] >= 0.0f) ? kBulletSpeed : -kBulletSpeed) : 0.0f;
								float dvy = (p.homingAxis == 1) ? ((diffs[1] >= 0.0f) ? kBulletSpeed : -kBulletSpeed) : 0.0f;
								float dvz = (p.homingAxis == 2) ? ((diffs[2] >= 0.0f) ? kBulletSpeed : -kBulletSpeed) : 0.0f;
								p.vx += (dvx - p.vx) * 0.25f;
								p.vy += (dvy - p.vy) * 0.25f;
								p.vz += (dvz - p.vz) * 0.25f;
							}
							if (ParticleSystem::rand01() < clampedDt * 18.0f) {
								ParticleSystem::spawnExplode(p.x, p.y, p.z, 0.0f, 0.0f, 0.0f, &reg);
							}
							float nx = p.x + p.vx * clampedDt;
							float ny = p.y + p.vy * clampedDt;
							float nz = p.z + p.vz * clampedDt;
							bool sbImpact = false;
							bool sbHitPlayer = false;
							if (!gGuiContext.isCreative && c.mBB.expanded(Vec3(0.3125f, 0.3125f, 0.3125f)).contains(Vec3(nx, ny, nz))) {
								sbImpact = true;
								sbHitPlayer = true;
							} else {
								HitResult blockHit = reg.clip(Vec3(p.x, p.y, p.z), Vec3(nx, ny, nz), false, true, 20, false);
								if ((blockHit.isHit() && blockHit.isTile()) ||
								    reg.isSolidBlockingBlock(BlockPos(Math::floor(nx), Math::floor(ny), Math::floor(nz)))) {
									sbImpact = true;
								}
							}
							if (sbImpact) {
								ParticleSystem::spawnExplode(nx, ny, nz, 0.0f, 0.0f, 0.0f, &reg);
								SoundEngine::playEvent("mob.shulker.bullet.hit", nx, ny, nz, 1.0f, 1.0f);
								if (sbHitPlayer) {
									damagePlayer(4, Vec3::ZERO, EntityDamageCause::Projectile, true);
									if (c.mPlayer && MobEffect::LEVITATION) {
										c.mPlayer->addEffect(MobEffectInstance(MobEffect::LEVITATION->getId(), 200, 0, false, true));
									}
								}
								thrown[pi] = thrown.back();
								thrown.pop_back();
								continue;
							}
							p.x = nx; p.y = ny; p.z = nz;
							++pi;
							continue;
						}

						if (p.type == ProjectileTntSystem::ThrownType::EyeOfEnder) {
							if (p.hasTarget) {
								const float toX = p.targetX - p.x;
								const float toY = p.targetY - p.y;
								const float toZ = p.targetZ - p.z;
								const float hDist = std::hypot(toX, toZ);
								const float stepRate = std::min(1.0f, clampedDt * 2.5f);
								if (hDist > 0.25f) {
									const float desVx = (toX / hDist) * 4.5f;
									const float desVz = (toZ / hDist) * 4.5f;
									p.vx += (desVx - p.vx) * stepRate;
									p.vz += (desVz - p.vz) * stepRate;
								} else {
									p.vx *= 0.85f;
									p.vz *= 0.85f;
								}
								const float desVy = std::clamp(toY * 1.2f, -3.5f, 3.5f);
								p.vy += (desVy - p.vy) * stepRate;
							}
							p.x += p.vx * clampedDt;
							p.y += p.vy * clampedDt;
							p.z += p.vz * clampedDt;
							if (ParticleSystem::rand01() < clampedDt * 10.0f) {
								ParticleSystem::spawnPortal(p.x, p.y, p.z, 1);
							}
							if (p.age >= 4.0f) {
								ParticleSystem::spawnPortal(p.x, p.y, p.z, 12);
								if (!p.surviveAfterDeath) {
									ParticleSystem::spawnItemBreak(p.x, p.y, p.z, "textures/items/ender_eye.png", 8, &reg);
									SoundEngine::playEvent("random.glass", p.x, p.y, p.z, 0.9f, 1.0f);
								} else if (Item::mEnderEye) {
									spawnWorldItem(worldItems, ItemInstance(Item::mEnderEye, 1, 0), Vec3(p.x, p.y, p.z), Vec3(0, 2.0f, 0), 0.1f);
								}
								thrown[pi] = thrown.back();
								thrown.pop_back();
								continue;
							}
							++pi;
							continue;
						}

						BlockID curBid = reg.getBlockID(BlockPos(Math::floor(p.x), Math::floor(p.y), Math::floor(p.z)));
						bool inWater = (curBid == 8 || curBid == 9);
						float dragPerTick = inWater ? p.waterDrag : p.airDrag;
						float drag = std::pow(dragPerTick, clampedDt * 20.0f);
						p.vx *= drag;
						p.vz *= drag;
						p.vy = p.vy * drag - p.gravity * clampedDt;
						if (inWater && ParticleSystem::rand01() < 0.35f) {
							ParticleSystem::spawnBubble(p.x, p.y, p.z, p.vx * 0.05f, p.vy * 0.05f, p.vz * 0.05f);
						}

						float nx = p.x + p.vx * clampedDt;
						float ny = p.y + p.vy * clampedDt;
						float nz = p.z + p.vz * clampedDt;
						float stepLen = std::sqrt((nx - p.x) * (nx - p.x) + (ny - p.y) * (ny - p.y) + (nz - p.z) * (nz - p.z));

						bool impacted = false;
						float hx = nx, hy = ny, hz = nz;
						int hitMob = -1;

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
								continue;
							}
						}

						if ((p.fromPlayer || p.type == ProjectileTntSystem::ThrownType::Snowball ||
						     p.type == ProjectileTntSystem::ThrownType::LargeFireball ||
						     p.type == ProjectileTntSystem::ThrownType::SmallFireball ||
						     p.type == ProjectileTntSystem::ThrownType::WitherSkull ||
						     p.type == ProjectileTntSystem::ThrownType::DragonFireball) &&
						    stepLen > 0.001f) {
							float mobHitDist = 0.0f;
							int candMob = mobManager.raycastMob(
								Vec3(p.x, p.y, p.z),
								Vec3((nx - p.x) / stepLen, (ny - p.y) / stepLen, (nz - p.z) / stepLen),
								stepLen + 0.25f, mobHitDist);
							if (candMob >= 0) {
								MobType cType = mobManager.mobs[static_cast<size_t>(candMob)].type;
								if (cType == MobType::EnderMan) {
									mobManager.tryDodgeProjectile(candMob, reg);
									thrown[pi] = thrown.back();
									thrown.pop_back();
									continue;
								}
								bool allowMobHit = p.fromPlayer
									|| (p.type == ProjectileTntSystem::ThrownType::Snowball && cType != MobType::SnowGolem)
									|| (p.type == ProjectileTntSystem::ThrownType::LargeFireball && cType != MobType::Ghast)
									|| (p.type == ProjectileTntSystem::ThrownType::SmallFireball && cType != MobType::Blaze)
									|| (p.type == ProjectileTntSystem::ThrownType::WitherSkull && cType != MobType::WitherBoss && !EntityClassTree::isTypeInstanceOf(mobManager.mobs[static_cast<size_t>(candMob)].aiContext ? mobManager.mobs[static_cast<size_t>(candMob)].aiContext->entityType : EntityType::Undefined, EntityType::UndeadMob))
									|| (p.type == ProjectileTntSystem::ThrownType::DragonFireball && cType != MobType::EnderDragon);
								if (allowMobHit) {
									hitMob = candMob;
									hx = p.x + ((nx - p.x) / stepLen) * mobHitDist;
									hy = p.y + ((ny - p.y) / stepLen) * mobHitDist;
									hz = p.z + ((nz - p.z) / stepLen) * mobHitDist;
									impacted = true;
								}
							}
						}
						if (!impacted && !p.fromPlayer && !gGuiContext.isCreative &&
						    (p.type == ProjectileTntSystem::ThrownType::LargeFireball ||
						     p.type == ProjectileTntSystem::ThrownType::SmallFireball ||
						     p.type == ProjectileTntSystem::ThrownType::WitherSkull ||
						     p.type == ProjectileTntSystem::ThrownType::DragonFireball ||
						     p.type == ProjectileTntSystem::ThrownType::SplashPotion) &&
						    c.mBB.expanded(Vec3(0.25f, 0.25f, 0.25f)).contains(Vec3(nx, ny, nz))) {
							hx = nx; hy = ny; hz = nz;
							impacted = true;
						}

						if (!impacted) {
							HitResult blockHit = reg.clip(Vec3(p.x, p.y, p.z), Vec3(nx, ny, nz), false, true, 50, false);
							if ((blockHit.isHit() && blockHit.isTile()) ||
							    reg.isSolidBlockingBlock(BlockPos(Math::floor(nx), Math::floor(ny), Math::floor(nz)))) {
								if (blockHit.isHit() && blockHit.isTile()) {
									const Vec3& hp = blockHit.getPos();
									hx = hp.x;
									hy = hp.y;
									hz = hp.z;
								}
								impacted = true;
							}
						}

						if (!impacted) {
							p.x = nx;
							p.y = ny;
							p.z = nz;
							++pi;
							continue;
						}

						switch (p.type) {
						case ProjectileTntSystem::ThrownType::Snowball: {
							ParticleSystem::spawnItemBreak(hx, hy, hz, "textures/items/snowball.png", 8, &reg);
							if (hitMob >= 0 && hitMob < static_cast<int>(mobManager.mobs.size())) {
								WorldMobEntity& target = mobManager.mobs[static_cast<size_t>(hitMob)];
								if (target.type == MobType::Blaze) {
									auto spawnSbDrop = [&](const ItemInstance& dropItem, const Vec3& dp) {
										Vec3 vel((ParticleSystem::rand01() - 0.5f) * 2.0f, 2.5f, (ParticleSystem::rand01() - 0.5f) * 2.0f);
										spawnWorldItem(worldItems, dropItem, dp, vel, 0.25f);
									};
									mobManager.damageMob(hitMob, 3, Vec3(p.vx, 0.0f, p.vz), spawnSbDrop, 0, 0.0f, p.fromPlayer);
								} else if (!target.isDying && target.hurtTimer <= 0.0f) {
									target.hurtTimer = 0.50f;
									target.lastHurt = 0;
									float kLen = std::sqrt(p.vx * p.vx + p.vz * p.vz);
									if (kLen > 0.001f) {
										target.vel.x = target.vel.x * 0.5f + (p.vx / kLen) * 8.0f;
										target.vel.z = target.vel.z * 0.5f + (p.vz / kLen) * 8.0f;
									}
									target.vel.y = std::min(8.0f, target.vel.y * 0.5f + 8.0f);
									target.onGround = false;
									if (!target.isHostile()) target.panicTimer = 3.0f;
									if (target.type == MobType::PigZombie) target.hasTarget = true;
								}
							}
							break;
						}
						case ProjectileTntSystem::ThrownType::Egg: {
							ParticleSystem::spawnItemBreak(hx, hy, hz, "textures/items/egg.png", 8, &reg);
							if (hitMob >= 0 && hitMob < static_cast<int>(mobManager.mobs.size())) {
								WorldMobEntity& target = mobManager.mobs[static_cast<size_t>(hitMob)];
								if (!target.isDying && target.hurtTimer <= 0.0f) {
									target.hurtTimer = 0.50f;
									target.lastHurt = 0;
									float kLen = std::sqrt(p.vx * p.vx + p.vz * p.vz);
									if (kLen > 0.001f) {
										target.vel.x = target.vel.x * 0.5f + (p.vx / kLen) * 8.0f;
										target.vel.z = target.vel.z * 0.5f + (p.vz / kLen) * 8.0f;
									}
									target.vel.y = std::min(8.0f, target.vel.y * 0.5f + 8.0f);
									target.onGround = false;
									if (!target.isHostile()) target.panicTimer = 3.0f;
									if (target.type == MobType::PigZombie) target.hasTarget = true;
								}
							}
							if ((std::rand() % 8) == 0) {
								int chickCount = ((std::rand() % 32) == 0) ? 4 : 1;
								for (int ci = 0; ci < chickCount; ++ci) {
									mobManager.spawnMobAt(MobType::Chicken, hx, hy, hz, true);
								}
							}
							break;
						}
						case ProjectileTntSystem::ThrownType::EnderPearl: {
							float tpX = hx, tpY = hy, tpZ = hz;
							if (hitMob < 0) {
								float hLen = std::sqrt(p.vx * p.vx + p.vz * p.vz);
								if (hLen > 0.001f) {
									tpX -= (p.vx / hLen) * 0.35f;
									tpZ -= (p.vz / hLen) * 0.35f;
								}
								if (p.vy > 0.0f) {
									tpY -= 0.2f;
								}
							}
							c.teleportTo(tpX, tpY + c.mHeightOffset, tpZ);
							c.mFallDistance = 0.0f;
							SoundEngine::playEvent("mob.endermen.portal", tpX, tpY, tpZ, 1.0f, 1.0f);
							ParticleSystem::spawnPortal(tpX, tpY, tpZ, 16);
							if (!gGuiContext.isCreative) {
								damagePlayer(5, Vec3::ZERO, EntityDamageCause::Fall, false);
							}
							if ((std::rand() % 20) == 0) {
								mobManager.spawnMobAt(MobType::Endermite, tpX, tpY, tpZ);
							}
							break;
						}
						case ProjectileTntSystem::ThrownType::EyeOfEnder: {
							ParticleSystem::spawnPortal(hx, hy, hz, 12);
							if ((std::rand() % 5) == 0) {
								ParticleSystem::spawnItemBreak(hx, hy, hz, "textures/items/ender_eye.png", 8, &reg);
								SoundEngine::playEvent("random.glass", hx, hy, hz, 0.9f, 1.0f);
							} else if (Item::mEnderEye) {
								spawnWorldItem(worldItems, ItemInstance(Item::mEnderEye, 1, 0), Vec3(hx, hy, hz), Vec3(0, 2.0f, 0), 0.1f);
							}
							break;
						}
						case ProjectileTntSystem::ThrownType::LingeringPotion: {
							SoundEngine::playEvent("random.glass", hx, hy, hz, 1.0f, 0.9f + ParticleSystem::rand01() * 0.1f);
							ParticleSystem::spawnItemBreak(hx, hy, hz, ProjectileTntSystem::getThrownTexturePath(p.type), 8, &reg);
							ProjectileTntSystem::spawnAreaEffectCloud(hx, hy, hz, p.auxValue, p.fromPlayer);
							break;
						}
						case ProjectileTntSystem::ThrownType::SplashPotion: {
							SoundEngine::playEvent("random.glass", hx, hy, hz, 1.0f, 0.9f + ParticleSystem::rand01() * 0.1f);
							ParticleSystem::spawnItemBreak(hx, hy, hz, ProjectileTntSystem::getThrownTexturePath(p.type), 8, &reg);
							if (p.auxValue == 0 && Block::mFire) {
								BlockPos center(Math::floor(hx), Math::floor(hy), Math::floor(hz));
								bool doused = false;
								for (int ox = -1; ox <= 1; ++ox) {
									for (int oy = -1; oy <= 1; ++oy) {
										for (int oz = -1; oz <= 1; ++oz) {
											BlockPos bp(center.x + ox, center.y + oy, center.z + oz);
											if (reg.getBlockID(bp) == Block::mFire->mID) {
												reg.setBlock(bp, BlockID::AIR, Block::UPDATE_ALL);
												SoundEngine::playEvent("random.fizz", bp.x + 0.5f, bp.y + 0.5f, bp.z + 0.5f, 0.7f, 1.8f);
												doused = true;
											}
										}
									}
								}
								if (doused) {
									updateLightingAndRebuildChunks(reg, center, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
								}
							}
							if (auto pot = Potion::getPotion(p.auxValue)) {
								if (pot->getMobEffectId() != 0 && c.mPlayer) {
									const float dxp = c.mPos.x - hx;
									const float dyp = c.mPos.y - hy;
									const float dzp = c.mPos.z - hz;
									const float dist = std::sqrt(dxp * dxp + dyp * dyp + dzp * dzp);
									if (dist < 4.0f) {
										const float s = std::max(0.25f, 1.0f - dist / 4.0f);
										MobEffectInstance base = (p.type == ProjectileTntSystem::ThrownType::LingeringPotion)
											? pot->getMobEffect().getLingerEffect()
											: pot->getMobEffect().getSplashEffect();
										if (base.getId() == 6) {
											c.mPlayer->heal(std::max(1, static_cast<int>((4 << base.getAmplifier()) * s + 0.5f)));
										} else if (base.getId() == 7) {
											if (!gGuiContext.isCreative) {
												damagePlayer(std::max(1, static_cast<int>((6 << base.getAmplifier()) * s + 0.5f)),
												             Vec3::ZERO, EntityDamageCause::Magic, false);
											}
										} else {
											const int scaledDur = std::max(1, static_cast<int>(base.getDuration() * s));
											c.mPlayer->addEffect(MobEffectInstance(base.getId(), scaledDur, base.getAmplifier(), base.isAmbient(), base.isVisible()));
										}
									}
								}
								for (size_t mi = 0; mi < mobManager.mobs.size(); ++mi) {
									WorldMobEntity& wm = mobManager.mobs[mi];
									if (wm.isDying) continue;
									float md = (wm.pos - Vec3(hx, hy, hz)).length();
									if (md < 4.0f) {
										auto spawnProjDrop = [&](const ItemInstance& dropItem, const Vec3& dp) {
											Vec3 vel((ParticleSystem::rand01() - 0.5f) * 2.0f, 2.5f, (ParticleSystem::rand01() - 0.5f) * 2.0f);
											spawnWorldItem(worldItems, dropItem, dp, vel, 0.25f);
										};
										int effId = pot->getMobEffectId();
										if (rendererIsUndeadMob(wm.type)) { if (effId == 6) effId = 7; else if (effId == 7) effId = 6; }
										if (!MobManager::canBeAffectedByPotion(wm.type, effId)) {
											// Immune (e.g. Spider/CaveSpider immune to Poison)
										} else if (MobEffect::WEAKNESS && effId == MobEffect::WEAKNESS->getId()) {
											wm.hasWeakness = true;
										} else if (MobEffect::POISON && effId == MobEffect::POISON->getId()) {
											const auto& pe = pot->getMobEffect();
											wm.poisonTimer = std::max(wm.poisonTimer, static_cast<float>(std::max(20, pe.getDuration())) * 0.05f);
											wm.poisonAmplifier = std::max(wm.poisonAmplifier, pe.getAmplifier());
										} else if (MobEffect::MOVEMENT_SLOWDOWN && effId == MobEffect::MOVEMENT_SLOWDOWN->getId()) {
											const auto& pe = pot->getMobEffect();
											wm.slownessTimer = std::max(wm.slownessTimer, static_cast<float>(std::max(20, pe.getDuration())) * 0.05f);
											wm.slownessAmplifier = std::max(wm.slownessAmplifier, pe.getAmplifier());
										} else if (effId == 7) {
											mobManager.damageMob(static_cast<int>(mi), 6, Vec3::ZERO, spawnProjDrop, 0, 0.0f, p.fromPlayer, 0, false, 0, true);
										} else if (effId == 6) {
											wm.health = std::min(wm.maxHealth, wm.health + 4);
										}
									}
								}
							}
							break;
						}
						case ProjectileTntSystem::ThrownType::ExpBottle: {
							SoundEngine::playEvent("random.glass", hx, hy, hz, 1.0f, 0.9f + ParticleSystem::rand01() * 0.1f);
							ParticleSystem::spawnItemBreak(hx, hy, hz, "textures/items/experience_bottle.png", 8, &reg);
							ExperienceOrb::spawnOrbs(reg, Vec3(hx, hy, hz), 3 + (std::rand() % 9), nullptr);
							break;
						}
						case ProjectileTntSystem::ThrownType::LargeFireball: {
							auto spawnFbDrop = [&](const ItemInstance& dropItem, const Vec3& dp) {
								Vec3 vel((ParticleSystem::rand01() - 0.5f) * 2.0f, 2.5f, (ParticleSystem::rand01() - 0.5f) * 2.0f);
								spawnWorldItem(worldItems, dropItem, dp, vel, 0.25f);
							};
							Vec3 expPos(hx, hy, hz);
							if (p.fromPlayer && hitMob >= 0 && hitMob < static_cast<int>(mobManager.mobs.size())) {
								mobManager.damageMob(hitMob, 1000, Vec3(p.vx, 0.0f, p.vz), spawnFbDrop, 0, 0.0f, true);
							}
							performExplosion(reg, expPos, 1.0f, 0.5f, true, true, EntityDamageCause::EntityExplosion);
							break;
						}
						case ProjectileTntSystem::ThrownType::SmallFireball: {
							auto spawnSfbDrop = [&](const ItemInstance& dropItem, const Vec3& dp) {
								Vec3 vel((ParticleSystem::rand01() - 0.5f) * 2.0f, 2.5f, (ParticleSystem::rand01() - 0.5f) * 2.0f);
								spawnWorldItem(worldItems, dropItem, dp, vel, 0.25f);
							};
							if (hitMob >= 0 && hitMob < static_cast<int>(mobManager.mobs.size())) {
								WorldMobEntity& target = mobManager.mobs[static_cast<size_t>(hitMob)];
								target.onFireTicks = std::max(target.onFireTicks, 100);
								mobManager.damageMob(hitMob, 5, Vec3(p.vx, 0.0f, p.vz), spawnSfbDrop, 0, 0.0f, p.fromPlayer);
							} else if (!p.fromPlayer && !gGuiContext.isCreative && c.mBB.expanded(Vec3(0.3f, 0.3f, 0.3f)).contains(Vec3(hx, hy, hz))) {
								damagePlayer(5, Vec3(p.vx, 0.0f, p.vz), EntityDamageCause::Fire, false);
							} else if (Block::mFire) {
								BlockPos fp(Math::floor(hx), Math::floor(hy), Math::floor(hz));
								if (reg.getBlockID(fp) == BlockID::AIR) {
									reg.setBlockAndData(fp, FullBlock(Block::mFire->mID, 0), Block::UPDATE_ALL);
									rebuildChunksForBlock(fp, rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
								}
							}
							ParticleSystem::spawnFlame(hx, hy, hz, 0.0f, 0.05f, 0.0f);
							break;
						}
						case ProjectileTntSystem::ThrownType::WitherSkull: {
							auto spawnWsDrop = [&](const ItemInstance& dropItem, const Vec3& dp) {
								spawnWorldItem(worldItems, dropItem, dp, Vec3(0.0f, 2.0f, 0.0f), 0.25f);
							};
							Vec3 expPos(hx, hy, hz);
							mobManager.applyExplosionDamage(expPos, 1.0f, 0.35f, reg, spawnWsDrop, -1);
							ProjectileTntSystem::pushTntsFromExplosion(
								expPos, 1.0f, 0.35f, -1,
								[&](const AABB& bb) { return MobManager::calcExplosionSeenPercent(reg, expPos, bb); });
							if (p.isDangerous) {
								int cx = Math::floor(hx), cy = Math::floor(hy), cz = Math::floor(hz);
								for (int ox = -1; ox <= 1; ++ox) {
									for (int oy = -1; oy <= 1; ++oy) {
										for (int oz = -1; oz <= 1; ++oz) {
											BlockPos bp(cx + ox, cy + oy, cz + oz);
											if (bp.y <= 0) continue;
											BlockID bid = reg.getBlockID(bp);
											const Block* b = bid > 0 ? Block::mBlocks[bid] : nullptr;
											if (b && b != Block::mBedrock && b != Block::mEndPortal && b != Block::mEndPortalFrame && b != Block::mEndGateway && b != Block::mInvisibleBedrock) {
												if (Block::mTNT && b == Block::mTNT) {
													if (reg.removeBlock(bp)) {
														float chainFuse = static_cast<float>(10 + (std::rand() % 20)) * 0.05f;
														ProjectileTntSystem::spawnPrimedTnt(bp.x + 0.5f, static_cast<float>(bp.y), bp.z + 0.5f, chainFuse);
													}
												} else {
													reg.setBlockAndData(bp, FullBlock::AIR, Block::UPDATE_ALL);
												}
											}
										}
									}
								}
								updateLightingAndRebuildChunks(reg, BlockPos(cx, cy, cz), rc, chunkBuilder, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
							}
							if (!gGuiContext.isCreative && (Vec3(c.mPos.x, c.mPos.y - c.mHeightOffset + 0.9f, c.mPos.z) - expPos).lengthSquared() <= 2.25f) {
								const int wsDmg = (gGuiOptions.difficulty >= 3) ? 12 : ((gGuiOptions.difficulty == 2) ? 8 : 5);
								damagePlayer(wsDmg, Vec3::ZERO, EntityDamageCause::Projectile, true);
								if (c.mPlayer && MobEffect::WITHER && gGuiOptions.difficulty >= 2) {
									const int wTicks = (gGuiOptions.difficulty >= 3) ? 800 : 200;
									c.mPlayer->addEffect(MobEffectInstance(MobEffect::WITHER->getId(), wTicks, 1, false, true));
								}
							}
							SoundEngine::playIndividualEvent("explode", hx, hy, hz);
							ParticleSystem::spawnExplosion(hx, hy, hz, 1.0f, &reg);
							break;
						}
						case ProjectileTntSystem::ThrownType::DragonFireball: {
							SoundEngine::playIndividualEvent("explode", hx, hy, hz);
							ParticleSystem::spawnExplosion(hx, hy, hz, 2.0f, &reg);
							ProjectileTntSystem::spawnAreaEffectCloud(hx, hy, hz, 0, false, true, 5.0f, 10.0f);
							break;
						}
						case ProjectileTntSystem::ThrownType::ShulkerBullet:
							break;
						}

						thrown[pi] = thrown.back();
						thrown.pop_back();
					}
				}

				// Update AreaEffectClouds (LingeringPotion & DragonBreath)
				{
					auto& clouds = ProjectileTntSystem::getAreaEffectClouds();
					BlockSource& reg = c.getRegion();
					for (size_t ci = 0; ci < clouds.size();) {
						auto& cl = clouds[ci];
						cl.age += clampedDt;
						if (cl.age >= cl.duration) {
							clouds[ci] = clouds.back();
							clouds.pop_back();
							continue;
						}
						float curR = cl.radius + (cl.minRadius - cl.radius) * (cl.age / cl.duration);
						if (ParticleSystem::rand01() < 0.45f) {
							float ang = ParticleSystem::rand01() * 6.2831853f;
							float rad = ParticleSystem::rand01() * curR;
							if (cl.isDragonBreath) {
								ParticleSystem::spawnDragonBreath(cl.x + std::cos(ang) * rad, cl.y + 0.15f, cl.z + std::sin(ang) * rad, &reg);
							} else {
								ParticleSystem::spawnWitchSpell(cl.x + std::cos(ang) * rad, cl.y + 0.15f, cl.z + std::sin(ang) * rad, &reg);
							}
						}
						cl.applyAccum += clampedDt;
						if (cl.applyAccum >= 0.5f) {
							cl.applyAccum = 0.0f;
							if (cl.isDragonBreath) {
								if (c.mPlayer && !gGuiContext.isCreative) {
									float dx = c.mPos.x - cl.x, dy = (c.mPos.y - c.mHeightOffset) - cl.y, dz = c.mPos.z - cl.z;
									if (dx * dx + dy * dy + dz * dz <= curR * curR) {
										damagePlayer(6, Vec3::ZERO, EntityDamageCause::Magic, false);
									}
								}
							} else if (auto pot = Potion::getPotion(cl.potionAux); pot && pot->getMobEffectId() != 0) {
								MobEffectInstance eff = pot->getMobEffect().getLingerEffect();
								if (c.mPlayer) {
									float dx = c.mPos.x - cl.x, dy = (c.mPos.y - c.mHeightOffset) - cl.y, dz = c.mPos.z - cl.z;
									if (dx * dx + dy * dy + dz * dz <= curR * curR) {
										if (eff.getId() == 6) c.mPlayer->heal(std::max(1, 2 << eff.getAmplifier()));
										else if (eff.getId() == 7) {
											if (!gGuiContext.isCreative) damagePlayer(std::max(1, 3 << eff.getAmplifier()), Vec3::ZERO, EntityDamageCause::Magic, false);
										} else c.mPlayer->addEffect(MobEffectInstance(eff.getId(), std::max(1, eff.getDuration()), eff.getAmplifier(), eff.isAmbient(), eff.isVisible()));
									}
								}
								for (size_t mi = 0; mi < mobManager.mobs.size(); ++mi) {
									WorldMobEntity& wm = mobManager.mobs[mi];
									if (wm.isDying) continue;
									if ((wm.pos - Vec3(cl.x, cl.y, cl.z)).lengthSquared() <= curR * curR) {
										int effId = pot->getMobEffectId();
										if (rendererIsUndeadMob(wm.type)) { if (effId == 6) effId = 7; else if (effId == 7) effId = 6; }
										if (!MobManager::canBeAffectedByPotion(wm.type, effId)) {
											// Immune (e.g. Spider/CaveSpider immune to Poison)
										} else if (MobEffect::WEAKNESS && effId == MobEffect::WEAKNESS->getId()) wm.hasWeakness = true;
										else if (MobEffect::POISON && effId == MobEffect::POISON->getId()) {
											const auto& pe = pot->getMobEffect();
											wm.poisonTimer = std::max(wm.poisonTimer, static_cast<float>(std::max(20, pe.getDuration() / 4)) * 0.05f);
											wm.poisonAmplifier = std::max(wm.poisonAmplifier, pe.getAmplifier());
										} else if (MobEffect::MOVEMENT_SLOWDOWN && effId == MobEffect::MOVEMENT_SLOWDOWN->getId()) {
											const auto& pe = pot->getMobEffect();
											wm.slownessTimer = std::max(wm.slownessTimer, static_cast<float>(std::max(20, pe.getDuration() / 4)) * 0.05f);
											wm.slownessAmplifier = std::max(wm.slownessAmplifier, pe.getAmplifier());
										} else if (effId == 7) {
											mobManager.damageMob(static_cast<int>(mi), 3, Vec3::ZERO, [&](const ItemInstance& dropItem, const Vec3& dp) {
												spawnWorldItem(worldItems, dropItem, dp, Vec3::ZERO, 0.25f);
											}, 0, 0.0f, cl.fromPlayer, 0, false, 0, true);
										} else if (effId == 6) wm.health = std::min(wm.maxHealth, wm.health + 2);
									}
								}
							}
						}
						++ci;
					}
				}

				// Update FishingHook & EndCrystals
				{
					auto& hook = ProjectileTntSystem::getFishingHook();
					if (hook.active) {
						BlockSource& reg = c.getRegion();
						hook.age += clampedDt;
						float distToPlayerSq = (Vec3(hook.x, hook.y, hook.z) - Vec3(c.mPos.x, c.mPos.y, c.mPos.z)).lengthSquared();
						const ItemInstance& curHeld = gGuiContext.inventorySlots[std::max(0, std::min(8, gGuiContext.selectedHotbarSlot))];
						if (distToPlayerSq > 1024.0f || !Item::mFishingRod || curHeld.isNull() || curHeld.getItem() != Item::mFishingRod) {
							hook.active = false;
							hook.hookedMobId = 0;
						} else if (hook.hookedMobId > 0) {
							if (auto* hm = mobManager.findMobById(hook.hookedMobId); hm && !hm->isDying) {
								hook.x = hm->pos.x;
								hook.y = hm->pos.y + hm->height() * 0.5f;
								hook.z = hm->pos.z;
							} else {
								hook.hookedMobId = 0;
							}
						} else {
							int bx = Math::floor(hook.x);
							int by = Math::floor(hook.y);
							int bz = Math::floor(hook.z);
							BlockID bid = reg.getBlockID(BlockPos(bx, by, bz));
							BlockID bidBelow = reg.getBlockID(BlockPos(bx, Math::floor(hook.y - 0.15f), bz));
							bool atWater = (bid == 8 || bid == 9);
							bool aboveWaterSurface = (!atWater && (bidBelow == 8 || bidBelow == 9) &&
							                          (hook.y - static_cast<float>(Math::floor(hook.y - 0.15f))) < 1.02f);
							hook.inWater = atWater || aboveWaterSurface;
							if (hook.inWater) {
								int surfBlockY = atWater ? by : Math::floor(hook.y - 0.15f);
								while (true) {
									BlockID upId = reg.getBlockID(BlockPos(bx, surfBlockY + 1, bz));
									if (upId == 8 || upId == 9) {
										++surfBlockY;
										if (surfBlockY > by + 16) break;
									} else {
										break;
									}
								}
								float surfaceY = static_cast<float>(surfBlockY) + 0.88f;
								if (!hook.wasInWater) {
									for (int si = 0; si < 8; ++si) {
										float ang = static_cast<float>(si) * (6.2831853f / 8.0f);
										ParticleSystem::spawnWaterSplash(hook.x, surfaceY + 0.04f, hook.z,
										                                 std::cos(ang) * 0.08f, 0.12f, std::sin(ang) * 0.08f, &reg);
									}
									for (int bi = 0; bi < 4; ++bi) {
										ParticleSystem::spawnBubble(hook.x, surfaceY - 0.08f, hook.z, 0.0f, 0.06f, 0.0f);
									}
									SoundEngine::playEvent("random.splash", hook.x, surfaceY, hook.z, 0.55f, 1.0f);
								}
								float horizDrag = std::pow(0.85f, clampedDt * 20.0f);
								hook.vx *= horizDrag;
								hook.vz *= horizDrag;
								float vertDrag = std::pow(0.75f, clampedDt * 20.0f);
								float bobSpring = (surfaceY - hook.y) * 14.0f;
								hook.vy = hook.vy * vertDrag + bobSpring * clampedDt;

								if (!hook.biting) {
									hook.biteTimer -= clampedDt;
									if (hook.biteTimer <= 2.5f && hook.biteTimer > 0.0f) {
										hook.fishAngle += clampedDt * 1.4f;
										hook.wakeAccum += clampedDt;
										if (hook.wakeAccum >= 0.08f) {
											hook.wakeAccum = 0.0f;
											float dist = std::max(0.1f, hook.biteTimer * 1.25f);
											float fx = hook.x + std::cos(hook.fishAngle) * dist;
											float fz = hook.z + std::sin(hook.fishAngle) * dist;
											ParticleSystem::spawnWaterWake(fx, surfaceY + 0.02f, fz,
											                               -std::cos(hook.fishAngle) * 0.03f, 0.0f,
											                               -std::sin(hook.fishAngle) * 0.03f);
											if ((std::rand() % 3) == 0) {
												ParticleSystem::spawnBubble(fx, surfaceY - 0.04f, fz, 0.0f, 0.04f, 0.0f);
											}
										}
									}
									if (hook.biteTimer <= 0.0f) {
										hook.biting = true;
										hook.biteWindow = 1.6f;
										hook.vy = -3.0f;
										for (int si = 0; si < 10; ++si) {
											float ang = static_cast<float>(si) * (6.2831853f / 10.0f);
											ParticleSystem::spawnWaterSplash(hook.x, surfaceY + 0.05f, hook.z,
											                                 std::cos(ang) * 0.12f, 0.16f, std::sin(ang) * 0.12f, &reg);
										}
										for (int bi = 0; bi < 5; ++bi) {
											ParticleSystem::spawnBubble(hook.x, surfaceY - 0.06f, hook.z, 0.0f, 0.08f, 0.0f);
										}
										SoundEngine::playEvent("random.splash", hook.x, hook.y, hook.z, 0.65f, 1.2f);
									}
								} else {
									hook.splashAccum += clampedDt;
									if (hook.splashAccum >= 0.06f) {
										hook.splashAccum = 0.0f;
										ParticleSystem::spawnWaterSplash(hook.x, surfaceY + 0.04f, hook.z, 0.0f, 0.14f, 0.0f, &reg);
										ParticleSystem::spawnBubble(hook.x, surfaceY - 0.05f, hook.z, 0.0f, 0.08f, 0.0f);
									}
									hook.biteWindow -= clampedDt;
									if (hook.biteWindow <= 0.0f) {
										hook.biting = false;
										hook.fishAngle = static_cast<float>(std::rand() % 360) * 0.01745329f;
										hook.biteTimer = 5.0f + static_cast<float>(std::rand() % 25);
									}
								}
							} else {
								hook.vy -= 12.0f * clampedDt;
							}
							hook.wasInWater = hook.inWater;
							float nx = hook.x + hook.vx * clampedDt;
							float ny = hook.y + hook.vy * clampedDt;
							float nz = hook.z + hook.vz * clampedDt;
							float stepLen = std::sqrt((nx - hook.x) * (nx - hook.x) + (ny - hook.y) * (ny - hook.y) + (nz - hook.z) * (nz - hook.z));
							if (stepLen > 0.001f) {
								float mobD = 0.0f;
								int hm = mobManager.raycastMob(Vec3(hook.x, hook.y, hook.z),
								                               Vec3((nx - hook.x) / stepLen, (ny - hook.y) / stepLen, (nz - hook.z) / stepLen),
								                               stepLen + 0.2f, mobD);
								if (hm >= 0 && hm < static_cast<int>(mobManager.mobs.size())) {
									hook.hookedMobId = mobManager.mobs[static_cast<size_t>(hm)].id;
								}
							}
							if (hook.hookedMobId == 0) {
								if (reg.isSolidBlockingBlock(BlockPos(Math::floor(nx), Math::floor(ny), Math::floor(nz)))) {
									hook.vx = hook.vy = hook.vz = 0.0f;
								} else {
									hook.x = nx; hook.y = ny; hook.z = nz;
								}
							}
						}
					}
					for (auto& ec : ProjectileTntSystem::getEndCrystals()) {
						ec.age += clampedDt;
					}
				}

				// Update primed TNT
				{
					auto& tnts = ProjectileTntSystem::getTnts();
					BlockSource& reg = c.getRegion();
					std::vector<ProjectileTntSystem::PrimedTntEntity> chainTnts;
					for (size_t ti = 0; ti < tnts.size();) {
						auto& t = tnts[ti];
						t.fuse -= clampedDt;
						if (t.fuse <= 0.0f) {
							// MCPE 1.0.2.1 PrimedTnt::explode: explosion center at y + bbHeight / 16 (0.0625f), radius 4.0f
							Vec3 tntPos(t.x, t.y + 0.0625f, t.z);
							performExplosion(reg, tntPos, 4.0f, 0.49f, true, false,
							                 EntityDamageCause::BlockExplosion, static_cast<int>(ti), &chainTnts);
							tnts[ti] = tnts.back();
							tnts.pop_back();
							continue;
						}
						// MCPE 1.0.2.1 PrimedTnt::normalTick (0x00b7d168):
						// Hitbox 0.98 x 0.98 (halfW = 0.49), gravity -0.04 b/tick^2 (-16 b/s^2),
						// AABB Y->X->Z clipCollide, air drag 0.98/tick, ground friction 0.7/tick + bounce -0.5*vy
						t.vy -= 16.0f * clampedDt;
						float dx = t.vx * clampedDt;
						float dy = t.vy * clampedDt;
						float dz = t.vz * clampedDt;
						float origDx = dx, origDy = dy, origDz = dz;
						constexpr float tntHalfW = 0.49f;
						constexpr float tntHeight = 0.98f;
						AABB tntBB(t.x - tntHalfW, t.y, t.z - tntHalfW,
						           t.x + tntHalfW, t.y + tntHeight, t.z + tntHalfW);
						std::vector<AABB>& tntBoxes = reg.fetchCollisionShapes(
							reg, tntBB.expanded(Vec3(dx, dy, dz)), nullptr, false, nullptr);
						for (const auto& box : tntBoxes) {
							dy = box.clipYCollide(tntBB, dy);
						}
						tntBB.move(0.0f, dy, 0.0f);
						for (const auto& box : tntBoxes) {
							dx = box.clipXCollide(tntBB, dx);
						}
						tntBB.move(dx, 0.0f, 0.0f);
						for (const auto& box : tntBoxes) {
							dz = box.clipZCollide(tntBB, dz);
						}
						tntBB.move(0.0f, 0.0f, dz);

						t.x = (tntBB.min.x + tntBB.max.x) * 0.5f;
						t.y = tntBB.min.y;
						t.z = (tntBB.min.z + tntBB.max.z) * 0.5f;
						t.onGround = (origDy != dy && origDy < 0.0f);

						float airDrag = std::pow(0.98f, clampedDt * 20.0f);
						t.vx *= airDrag;
						t.vy *= airDrag;
						t.vz *= airDrag;

						if (origDx != dx) t.vx = 0.0f;
						if (origDz != dz) t.vz = 0.0f;
						if (origDy != dy) {
							if (origDy < 0.0f) {
								float bounceVy = -t.vy * 0.5f;
								t.vy = (bounceVy > 0.2f) ? bounceVy : 0.0f;
							} else {
								t.vy = 0.0f;
							}
						}
						if (t.onGround) {
							float groundFriction = std::pow(0.7f, clampedDt * 20.0f);
							t.vx *= groundFriction;
							t.vz *= groundFriction;
						}

						t.smokeAccum += clampedDt;
						while (t.smokeAccum >= 0.05f) {
							t.smokeAccum -= 0.05f;
							ParticleSystem::spawnSmoke(t.x, t.y + 0.5f, t.z, 0.0f, 0.0f, 0.0f, 100, &reg);
						}
						++ti;
					}
					if (!chainTnts.empty()) {
						tnts.insert(tnts.end(), chainTnts.begin(), chainTnts.end());
					}
				}
			}
			float aspect = static_cast<float>(screenx) / static_cast<float>(std::max(1, screeny));
			float interpFovMod = c.mFovOld + (c.mFov - c.mFovOld) * c.mAlpha;
			float frameFov = interpFovMod * 85.0f;
			if (c.mPlayer) {
				if (c.mPlayer->isUnderLiquid(MaterialType::Water)) {
					frameFov *= 0.85714287f; // 6/7 underwater FOV multiplier
				}
				if (c.mPlayer->getHealth() <= 0) {
					float deathT = static_cast<float>(c.mDeathTime) + c.mAlpha;
					frameFov /= (-1000.0f / (deathT + 500.0f) + 3.0f);
				}
			}
			frameFov = std::max(30.0f, std::min(110.0f, frameFov));
			static float lastProjFov = -1.0f;
			static bool wasInPortalProj = false;
			bool inPortalProj = (c.mInsidePortalTime > 0 && !gGuiContext.loadingChunks);
			if (screenx != lastProjW || screeny != lastProjH || std::abs(frameFov - lastProjFov) > 0.0001f || inPortalProj || wasInPortalProj) {
				lastProjW = screenx;
				lastProjH = screeny;
				lastProjFov = frameFov;
				wasInPortalProj = inPortalProj;
				projection = glm::perspective(glm::radians(frameFov), aspect, 0.1f, 1000.0f);
				if (inPortalProj) {
					float portalFrac = std::clamp(static_cast<float>(c.mInsidePortalTime) / 80.0f, 0.0f, 1.0f);
					float f2 = 5.0f / (portalFrac * portalFrac + 5.0f) - portalFrac * 0.04f;
					f2 *= f2;
					float angleDeg = static_cast<float>(currentFrame) * 140.0f; // 7 deg/tick * 20 tps
					glm::vec3 swirlAxis = glm::normalize(glm::vec3(0.0f, 1.0f, 1.0f));
					projection = glm::rotate(projection, glm::radians(angleDeg), swirlAxis);
					projection = glm::scale(projection, glm::vec3(1.0f / std::max(0.25f, f2), 1.0f, 1.0f));
					projection = glm::rotate(projection, glm::radians(-angleDeg), swirlAxis);
				}
				for (mce::Shader* sh : uniqueTerrainShaders) {
					sh->setMatrix4("PROJ", glm::value_ptr(projection));
				}
			}

			if (c.ridingMinecartId != 0) {
				if (const MinecartSystem::MinecartEntity* rmc = MinecartSystem::findById(c.ridingMinecartId)) {
					float ix = rmc->prevPosX + (rmc->posX - rmc->prevPosX) * minecartAlpha;
					float iy = rmc->prevPosY + (rmc->posY - rmc->prevPosY) * minecartAlpha;
					float iz = rmc->prevPosZ + (rmc->posZ - rmc->prevPosZ) * minecartAlpha;
					float eyeY = iy + rmc->getRideHeight() + (c.mHeightOffset - 0.5f);
					c.mPos = glm::vec3(ix, eyeY, iz);
					c.mRenderFeetY = eyeY - c.mHeightOffset;
				}
			} else if (c.ridingBoatId != 0) {
				if (const BoatSystem::BoatEntity* rb = BoatSystem::findById(c.ridingBoatId)) {
					float ix = rb->prevPosX + (rb->posX - rb->prevPosX) * minecartAlpha;
					float iy = rb->prevPosY + (rb->posY - rb->prevPosY) * minecartAlpha;
					float iz = rb->prevPosZ + (rb->posZ - rb->prevPosZ) * minecartAlpha;
					float eyeY = iy + rb->getRideHeight() + c.mHeightOffset;
					c.mPos = glm::vec3(ix, eyeY, iz);
					c.mRenderFeetY = eyeY - c.mHeightOffset;
				}
			} else if (c.ridingMobId != 0) {
				if (const WorldMobEntity* rm = mobManager.findMobById(c.ridingMobId)) {
					float seatOffX = 0.0f, seatOffZ = 0.0f;
					if (rm->isEquine()) {
						float yr = rm->yaw * (3.14159265f / 180.0f);
						float backOff = 0.2f * rm->getEquineAgeScale();
						seatOffX = std::sin(yr) * backOff;
						seatOffZ = -std::cos(yr) * backOff;
					}
					float eyeY = rm->pos.y + rm->getRideHeight() + (c.mHeightOffset - 0.5f);
					c.mPos = glm::vec3(rm->pos.x + seatOffX, eyeY, rm->pos.z + seatOffZ);
					c.mRenderFeetY = eyeY - c.mHeightOffset;
				}
			}

			// Compute camera position & view (Exact 1:1 MCPE 1.0.2.1 LevelRenderer::moveCameraToPlayer 0x0126f4c8..0x0126f69a):
			// 0 = First Person, 1 = Third Person Back (-cameraFront), 2 = Third Person Front (+cameraFront)
			const int perspective = gGuiOptions.getPlayerViewPerspective();
			glm::vec3 eyePos = c.mPos;
			glm::vec3 renderCamPos = eyePos;
			glm::vec3 lookTarget = eyePos + c.cameraFront;

			if (perspective != 0) {
				const float thirdPersonDist = 4.0f;
				const glm::vec3 camDir = (perspective == 2) ? c.cameraFront : -c.cameraFront;
				float bestDist = thirdPersonDist;
				// 8-corner frustum sweep (±0.1f around eyePos, matching MCPE 1.0.2.1 0x0126f5d2..0x0126f69a)
				// so third-person camera never clips into wall corners or ceilings in either Back or Front view.
				for (int corner = 0; corner < 8; ++corner) {
					const float ox = ((corner & 1) ? 0.1f : -0.1f);
					const float oy = ((corner & 2) ? 0.1f : -0.1f);
					const float oz = ((corner & 4) ? 0.1f : -0.1f);
					const glm::vec3 rayStart = eyePos + glm::vec3(ox, oy, oz);
					const glm::vec3 rayEnd = rayStart + camDir * bestDist;
					HitResult camHit = c.getRegion().clip(
						Vec3(rayStart.x, rayStart.y, rayStart.z),
						Vec3(rayEnd.x, rayEnd.y, rayEnd.z),
						false, true, 50, false);
					if (camHit.isHit() && camHit.isTile()) {
						const Vec3& hp = camHit.getPos();
						const float hitDist = glm::length(glm::vec3(hp.x, hp.y, hp.z) - rayStart);
						if (hitDist < bestDist) {
							bestDist = hitDist;
						}
					}
				}
				const float clampedDist = (bestDist < thirdPersonDist) ? std::max(0.35f, bestDist - 0.15f) : thirdPersonDist;
				renderCamPos = eyePos + camDir * clampedDist;
				lookTarget = eyePos;
			}

			glm::mat4 view = glm::lookAt(renderCamPos, lookTarget, c.cameraUp);
			latestRenderCamPos = renderCamPos;
			glm::mat4 camRelView = glm::lookAt(glm::vec3(0.0f), lookTarget - renderCamPos, c.cameraUp);
			if (perspective == 0) {
				glm::mat4 bobMat(1.0f);
				bobHurt(bobMat, c);
				if (gGuiOptions.viewBobbing) {
					bobView(bobMat, c);
				}
				view = bobMat * view;
				camRelView = bobMat * camRelView;
			}
			FrustumPlanes frustum;
			frustum.extract(projection * camRelView);

			if (!hasUploadedWorldView || std::memcmp(&camRelView, &lastUploadedWorldView, sizeof(glm::mat4)) != 0) {
				lastUploadedWorldView = camRelView;
				hasUploadedWorldView = true;
				for (mce::Shader* sh : uniqueTerrainShaders) {
					sh->setMatrix4("WORLDVIEW", glm::value_ptr(camRelView));
				}
			}

			ChunkPos camChunkPos(Math::floor(c.mPos.x / 16.0f), Math::floor(c.mPos.z / 16.0f));
			int renderDistIdx = std::max(0, std::min(3, gGuiOptions.renderDistance));
			// Tiny=2, Short=4, Normal=6, Far=8 chunks
			int renderDistance = 2 * (1 + renderDistIdx);
			int activeRenderDist = gGuiContext.loadingChunks ? std::min(renderDistance, 2) : renderDistance;
			if (activeRenderDist != lastUploadedRenderDist) {
				lastUploadedRenderDist = activeRenderDist;
				const float fogDistBlocks = static_cast<float>(activeRenderDist * 16);
				for (mce::Shader* sh : uniqueTerrainShaders) {
					sh->setFloat("FAR_CHUNKS_DISTANCE", fogDistBlocks);
					sh->setFloat("RENDER_DISTANCE", fogDistBlocks);
				}
			}
			int lightDistance = activeRenderDist + (gBenchChunksMode ? 3 : 1);
			int loadDistance = lightDistance + 2;           // +2 beyond lightDistance ensures lightDistance's 3x3 neighbors finish postProcess (Loaded)
			int renderUnloadDist = activeRenderDist + 2;    // +2 hysteresis buffer prevents RenderChunk/VBO thrashing on chunk borders
			int chunkUnloadDist = loadDistance + 2;         // +2 hysteresis buffer prevents LevelChunk unload/reload thrashing on borders
			size_t maxRenderPool = static_cast<size_t>((2 * renderUnloadDist + 1) * (2 * renderUnloadDist + 1) * 8);
			maxRenderPoolCache = maxRenderPool;
			ChunkSource& chunkSrc = commandContext.dim->getChunkSource();
			const auto& renderOffsets = getCachedSpiralOffsets(activeRenderDist);

			static bool allLoadOffsetsSettled = false;
			static bool allLightOffsetsSettled = false;
			static ChunkPos lastSettledCamChunkPos(INT_MAX, INT_MAX);
			static int lastSettledRenderDist = -1;
			static uint64_t rcGeneration = 1;
			if (camChunkPos != lastSettledCamChunkPos || activeRenderDist != lastSettledRenderDist) {
				allLoadOffsetsSettled = false;
				allLightOffsetsSettled = false;
				lastSettledCamChunkPos = camChunkPos;
				lastSettledRenderDist = activeRenderDist;
			}

			auto tUnload0 = std::chrono::high_resolution_clock::now();
			// Only scan unload maps when the camera enters a different chunk or render distance changes
			if (camChunkPos != lastUnloadCamChunkPos || activeRenderDist != lastUnloadRenderDist) {
				lastUnloadCamChunkPos = camChunkPos;
				lastUnloadRenderDist = activeRenderDist;

				for (auto it = rc.begin(); it != rc.end(); ) {
					const ChunkPos pos = it->first;
					if (std::abs(pos.x - camChunkPos.x) > renderUnloadDist ||
					    std::abs(pos.z - camChunkPos.z) > renderUnloadDist) {
						for (int i = 0; i < 8; ++i) {
							releaseRenderChunk(it->second[i], maxRenderPool);
						}
						needsReRendering2.erase(pos);
						it = rc.erase(it);
						++rcGeneration;
					} else {
						++it;
					}
				}
				while (renderChunkPool.size() > maxRenderPool) {
					delete renderChunkPool.back();
					renderChunkPool.pop_back();
				}

				chunkSrc.hintDiscardBatchBegin();
				for (auto it = heldChunks.begin(); it != heldChunks.end(); ) {
					const ChunkPos& cp = it->first;
					if (std::abs(cp.x - camChunkPos.x) > chunkUnloadDist ||
					    std::abs(cp.z - camChunkPos.z) > chunkUnloadDist) {
						LevelChunk* lc = it->second;
						if (lc) {
							if (lc->isLoaded() || lc->getState() == ChunkState::Loaded) {
								serializeChunkWorldItems(cp, worldItems, *lc, true);
							}
							chunkSrc.releaseChunk(*lc);
						}
						loadedChunkSet.erase(cp);
						litChunks.erase(cp);
						needsReRendering.erase(cp);
						needsReRendering2.erase(cp);
						auto rcIt = rc.find(cp);
						if (rcIt != rc.end()) {
							for (int i = 0; i < 8; ++i) {
								releaseRenderChunk(rcIt->second[i], maxRenderPool);
							}
							rc.erase(rcIt);
						}
						it = heldChunks.erase(it);
					} else {
						++it;
					}
				}
				chunkSrc.hintDiscardBatchEnd();

				for (auto it = needsReRendering.begin(); it != needsReRendering.end(); ) {
					if (std::abs(it->x - camChunkPos.x) > chunkUnloadDist ||
					    std::abs(it->z - camChunkPos.z) > chunkUnloadDist) {
						it = needsReRendering.erase(it);
					} else {
						++it;
					}
				}
				for (auto it = needsReRendering2.begin(); it != needsReRendering2.end(); ) {
					if (std::abs(it->x - camChunkPos.x) > activeRenderDist ||
					    std::abs(it->z - camChunkPos.z) > activeRenderDist) {
						it = needsReRendering2.erase(it);
					} else {
						++it;
					}
				}
				// Ensure any chunk newly inside activeRenderDist or with dirty subchunks is inspected by Phase 3
				for (const auto& off : renderOffsets) {
					ChunkPos rcp(camChunkPos.x + off.dx, camChunkPos.z + off.dz);
					auto rcIt = rc.find(rcp);
					if (rcIt == rc.end()) {
						needsReRendering2.insert(rcp);
					} else {
						for (int sy = 0; sy < 8; ++sy) {
							RenderChunk* part = rcIt->second[sy];
							if (!part || part->isBuildState(RenderChunk::BuildState::Dirty)) {
								needsReRendering2.insert(rcp);
								break;
							}
						}
					}
				}
			}

			auto queueChunkAndNeighbors = [&](const ChunkPos& cp) {
				if (std::abs(cp.x - camChunkPos.x) <= activeRenderDist &&
				    std::abs(cp.z - camChunkPos.z) <= activeRenderDist) {
					needsReRendering2.insert(cp);
				}
				for (int i = 1; i < 9; i++) {
					ChunkPos np = cp + offsets[i];
					if (rc.find(np) != rc.end() ||
					    (std::abs(np.x - camChunkPos.x) <= activeRenderDist &&
					     std::abs(np.z - camChunkPos.z) <= activeRenderDist)) {
						needsReRendering2.insert(np);
					}
				}
			};

			auto tChunkPhase0 = std::chrono::high_resolution_clock::now();
			ChunkPerfMetrics::instance.unloadUs.fetch_add(
				static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(tChunkPhase0 - tUnload0).count()),
				std::memory_order_relaxed);
			auto phaseElapsedMs = [](const std::chrono::high_resolution_clock::time_point& startTP) {
				return std::chrono::duration<double, std::milli>(std::chrono::high_resolution_clock::now() - startTP).count();
			};

			// Phase 1: Chunk Loading (_ChunkSorter cached nearest-first spiral order + async Streaming / bounded fallback)
#ifdef UNSTABLE_THREADING
			const double loadBudgetMs = gGuiContext.loadingChunks ? 10.0 : 2.0;
			const int maxLoadsPerFrame = gGuiContext.loadingChunks ? 32 : 8;
#else
			const double loadBudgetMs = gGuiContext.loadingChunks ? 20.0 : 6.0;
			const int maxLoadsPerFrame = gGuiContext.loadingChunks ? 16 : 3;
#endif
			chunkSrc.setDeferPostProcessing(!gGuiContext.loadingChunks);
			int loadedThisFrame = chunkSrc.processDeferredPostProcesses(
				camChunkPos,
				gGuiContext.loadingChunks ? 16 : 1,
				loadBudgetMs);
			const auto& loadOffsets = getCachedSpiralOffsets(loadDistance);
			if (!allLoadOffsetsSettled) {
				bool anyPendingLoad = false;
				bool brokeEarly = false;
				for (const auto& off : loadOffsets) {
					ChunkPos cp(camChunkPos.x + off.dx, camChunkPos.z + off.dz);
					if (loadedChunkSet.find(cp) != loadedChunkSet.end()) {
						continue;
					}
					LevelChunk* lc = nullptr;
					auto heldIt = heldChunks.find(cp);
					if (heldIt == heldChunks.end()) {
						if (loadedThisFrame >= maxLoadsPerFrame ||
						    (loadedThisFrame > 0 && phaseElapsedMs(tChunkPhase0) >= loadBudgetMs)) {
							brokeEarly = true;
							break;
						}
						lc = acquireHeldChunk(chunkSrc, cp);
						++loadedThisFrame;
					} else {
						lc = heldIt->second;
					}

					if (lc && lc->getState() == ChunkState::Loaded) {
						if (loadedChunkSet.insert(cp).second) {
							deserializeChunkWorldItems(*lc, worldItems);
							syncLoadedChunkRedstoneAndContainers(c.getRegion(), *lc, gGuiContext);
							queueChunkAndNeighbors(cp);
						}
					} else {
						anyPendingLoad = true;
						if (std::abs(off.dx) <= lightDistance + 1 && std::abs(off.dz) <= lightDistance + 1) {
							needsReRendering.insert(cp);
						}
					}
				}
				if (!brokeEarly && !anyPendingLoad) {
					allLoadOffsetsSettled = true;
				}
			}

			WorkerPool::pumpMainThreadCallbacks(gGuiContext.loadingChunks ? SIZE_MAX : 2);
			for (auto it = needsReRendering.begin(); it != needsReRendering.end(); ) {
				ChunkPos pos = *it;
				auto* lc = chunkSrc.getExistingChunk(pos);
				if (lc && lc->getState() == ChunkState::Loaded) {
					if (loadedChunkSet.insert(pos).second) {
						deserializeChunkWorldItems(*lc, worldItems);
						syncLoadedChunkRedstoneAndContainers(c.getRegion(), *lc, gGuiContext);
					}
					queueChunkAndNeighbors(pos);
					it = needsReRendering.erase(it);
				} else {
					++it;
				}
			}
			auto tLightPhase0 = std::chrono::high_resolution_clock::now();
			ChunkPerfMetrics::instance.loadPhaseUs.fetch_add(
				static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(tLightPhase0 - tChunkPhase0).count()),
				std::memory_order_relaxed);

			// Phase 2: Decoupled Local/Border Lighting (budgeted, ~3.5ms in gameplay so Light + Mesh stay within 60fps frame budget)
			const double lightBudgetMs = gGuiContext.loadingChunks ? 25.0 : 3.5;
			const int maxLitPerFrame = gGuiContext.loadingChunks ? 24 : 4;
			int litThisFrame = 0;
			const auto& lightOffsets = getCachedSpiralOffsets(lightDistance);
			if (!allLightOffsetsSettled) {
				bool anyPendingLight = false;
				bool brokeLightEarly = false;
				for (const auto& off : lightOffsets) {
					if (litThisFrame >= maxLitPerFrame ||
					    (litThisFrame > 0 && phaseElapsedMs(tLightPhase0) >= lightBudgetMs)) {
						brokeLightEarly = true;
						break;
					}
					ChunkPos pos(camChunkPos.x + off.dx, camChunkPos.z + off.dz);
					if (litChunks.find(pos) != litChunks.end()) continue;
					if (!areChunkNeighborsLoaded(chunkSrc, pos)) {
						anyPendingLight = true;
						continue;
					}

					litChunks.insert(pos);
					queueChunkAndNeighbors(pos);
					WorldLighting::TouchedSubChunkMap touchedSubChunks;
					WorldLighting::propagateChunkLighting(c.getRegion(), pos, nullptr, &touchedSubChunks);
					++litThisFrame;

					// Only dirty already-built neighbor subchunks whose lighting actually changed
					for (const auto& kv : touchedSubChunks) {
						const ChunkPos& np = kv.first;
						if (np == pos) continue;
						auto rcIt = rc.find(np);
						if (rcIt != rc.end()) {
							for (int s = 0; s < 8; ++s) {
								if ((kv.second & (1u << s)) != 0 && rcIt->second[s]) {
									rcIt->second[s]->setDirty(Tick(0), false);
								}
							}
							if (std::abs(np.x - camChunkPos.x) <= activeRenderDist &&
							    std::abs(np.z - camChunkPos.z) <= activeRenderDist) {
								needsReRendering2.insert(np);
							}
						}
					}
				}
				if (!brokeLightEarly && !anyPendingLight) {
					allLightOffsetsSettled = true;
				}
			}

			// Phase 3: Parallel Async SubChunk Meshing with MCPE 0.8.1 DirtyChunkSorter (Frustum first + 3D distance)
			auto tMesh0 = std::chrono::high_resolution_clock::now();
			struct DirtySubChunkCandidate {
				RenderChunk* part;
				bool immediate;
				bool inFrustum;
				float distSq;
			};
			static std::vector<DirtySubChunkCandidate> dirtySubChunks;
			static std::vector<ChunkPos> cleanMeshChunks;
			dirtySubChunks.clear();
			cleanMeshChunks.clear();

			for (const ChunkPos& pos : needsReRendering2) {
				if (std::abs(pos.x - camChunkPos.x) > activeRenderDist ||
				    std::abs(pos.z - camChunkPos.z) > activeRenderDist) {
					continue;
				}
				if (!areChunkNeighborsLoaded(chunkSrc, pos)) {
					continue;
				}
				bool readyToMesh = (litChunks.find(pos) != litChunks.end());
				for (int dx = -1; dx <= 1 && readyToMesh; ++dx) {
					for (int dz = -1; dz <= 1 && readyToMesh; ++dz) {
						ChunkPos ncp(pos.x + dx, pos.z + dz);
						if (std::abs(ncp.x - camChunkPos.x) <= lightDistance &&
						    std::abs(ncp.z - camChunkPos.z) <= lightDistance &&
						    litChunks.find(ncp) == litChunks.end()) {
							readyToMesh = false;
						}
					}
				}
				if (!readyToMesh) continue;

				LevelChunk* centerLc = chunkSrc.getExistingChunk(pos);
				if (!centerLc) continue;
				const auto subs = centerLc->getSubChunks();
				const size_t prevRcSize = rc.size();
				auto& subChunks = rc[pos];
				if (rc.size() != prevRcSize) {
					++rcGeneration;
				}
				bool allSettled = true;
				for (int sy = 0; sy < 8; ++sy) {
					const bool hasBlocks = (static_cast<size_t>(sy) < subs.size() && subs[sy]->hasBlocks());
					if (subChunks[sy] == nullptr) {
						subChunks[sy] = acquireRenderChunk(BlockPos(pos.x * 16, sy * 16, pos.z * 16));
						if (!hasBlocks) {
							subChunks[sy]->makeReadyAsEmpty(false);
							ChunkPerfMetrics::instance.emptySubChunksSkipped.fetch_add(1, std::memory_order_relaxed);
							continue;
						}
					} else if (subChunks[sy]->isBuildState(RenderChunk::BuildState::Dirty)) {
						if (!hasBlocks) {
							subChunks[sy]->makeReadyAsEmpty(false);
							ChunkPerfMetrics::instance.emptySubChunksSkipped.fetch_add(1, std::memory_order_relaxed);
							continue;
						}
					} else {
						continue;
					}

					allSettled = false;
					RenderChunk* part = subChunks[sy];
					const BlockPos& center = part->getCenter();
					const float dx = static_cast<float>(center.x) - renderCamPos.x;
					const float dy = static_cast<float>(center.y) - renderCamPos.y;
					const float dz = static_cast<float>(center.z) - renderCamPos.z;
					dirtySubChunks.push_back({
						part,
						part->hasImmediateChange(),
						frustum.isBoxVisible(part->getPosition(), 2.0f, renderCamPos),
						dx * dx + dy * dy + dz * dz
					});
				}
				if (allSettled) {
					cleanMeshChunks.push_back(pos);
				}
			}
			for (const ChunkPos& cleanPos : cleanMeshChunks) {
				needsReRendering2.erase(cleanPos);
			}

			// MCPE 0.8.1 DirtyChunkSorter: immediate edits > in-frustum subchunks > closest 3D distance
			std::sort(dirtySubChunks.begin(), dirtySubChunks.end(),
			          [](const DirtySubChunkCandidate& a, const DirtySubChunkCandidate& b) {
				          if (a.immediate != b.immediate) return a.immediate > b.immediate;
				          if (a.inFrustum != b.inFrustum) return a.inFrustum > b.inFrustum;
				          return a.distSq < b.distSq;
			          });

			const int maxDispatchPerFrame = gGuiContext.loadingChunks ? 12 : 4;
			const int maxSyncImmediatePerFrame = 2;
			int dispatchedAsync = 0;
			int rebuiltSync = 0;
			const bool fancyGraphics = gGuiOptions.fancyGraphics;
			const bool greedyMeshing = gGuiOptions.greedyMeshing;

			for (const auto& cand : dirtySubChunks) {
				RenderChunk* chunkPart = cand.part;
				if (!chunkPart->isBuildState(RenderChunk::BuildState::Dirty)) continue;

				if (cand.immediate && rebuiltSync < maxSyncImmediatePerFrame && chunkBuilder) {
					const uint8_t targetLod = 0;
					chunkPart->startRebuild(std::move(chunkBuilder), false);
					auto tBuild0 = std::chrono::high_resolution_clock::now();
					chunkPart->rebuild(fancyGraphics, true, targetLod, greedyMeshing, false);
					auto tBuild1 = std::chrono::high_resolution_clock::now();
					chunkBuilder = chunkPart->endRebuild(Vec3(renderCamPos.x, renderCamPos.y, renderCamPos.z));
					auto tBuild2 = std::chrono::high_resolution_clock::now();
					ChunkPerfMetrics::instance.meshBuildUs.fetch_add(
						static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(tBuild1 - tBuild0).count()), std::memory_order_relaxed);
					ChunkPerfMetrics::instance.meshUploadUs.fetch_add(
						static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(tBuild2 - tBuild1).count()), std::memory_order_relaxed);
					ChunkPerfMetrics::instance.meshRebuilds.fetch_add(1, std::memory_order_relaxed);
					++rebuiltSync;
					continue;
				}

				if (dispatchedAsync >= maxDispatchPerFrame || asyncBuilderPool.empty()) {
					if (asyncBuilderPool.empty() || dispatchedAsync >= maxDispatchPerFrame) {
						break;
					}
				}

				std::unique_ptr<RenderChunkBuilder> workerBuilder = std::move(asyncBuilderPool.back());
				asyncBuilderPool.pop_back();
				inFlightRenderChunks.insert(chunkPart);
				chunkPart->startRebuild(std::move(workerBuilder), false);
				const uint8_t targetLod = 0;
				const uint64_t taskEpoch = worldEpoch;
				const int priority = (cand.inFrustum ? 0 : 10000) + std::min(9000, static_cast<int>(cand.distSq));

				WorkerPool::getFor(WorkerRole::MainThread).queue(
					[chunkPart, fancyGraphics, targetLod, greedyMeshing]() -> bool {
						auto tBuild0 = std::chrono::high_resolution_clock::now();
						chunkPart->rebuild(fancyGraphics, true, targetLod, greedyMeshing, false);
						auto tBuild1 = std::chrono::high_resolution_clock::now();
						ChunkPerfMetrics::instance.meshBuildUs.fetch_add(
							static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(tBuild1 - tBuild0).count()),
							std::memory_order_relaxed);
						return true;
					},
					[&, chunkPart, taskEpoch]() {
						auto tUp0 = std::chrono::high_resolution_clock::now();
						inFlightRenderChunks.erase(chunkPart);
						auto returnedBuilder = chunkPart->endRebuild(Vec3(latestRenderCamPos.x, latestRenderCamPos.y, latestRenderCamPos.z));
						auto tUp1 = std::chrono::high_resolution_clock::now();
						ChunkPerfMetrics::instance.meshUploadUs.fetch_add(
							static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(tUp1 - tUp0).count()),
							std::memory_order_relaxed);
						ChunkPerfMetrics::instance.meshRebuilds.fetch_add(1, std::memory_order_relaxed);
						if (returnedBuilder) {
							if (taskEpoch == worldEpoch && asyncBuilderPool.size() < kAsyncBuilderPoolSize) {
								asyncBuilderPool.push_back(std::move(returnedBuilder));
							}
						}
						if (retiredInFlightChunks.erase(chunkPart) > 0) {
							RenderChunk* toRelease = chunkPart;
							releaseRenderChunk(toRelease, maxRenderPoolCache);
						} else if (taskEpoch == worldEpoch && chunkPart->isBuildState(RenderChunk::BuildState::Dirty)) {
							const BlockPos& bp = chunkPart->getPosition();
							needsReRendering2.insert(ChunkPos(bp.x >> 4, bp.z >> 4));
						}
					},
					priority
				);
				++dispatchedAsync;
			}
			ChunkPerfMetrics::instance.meshUs.fetch_add(
				static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::high_resolution_clock::now() - tMesh0).count()),
				std::memory_order_relaxed);

			// Bind lightmap (TEXTURE_1) & neutral foliage fallback (TEXTURE_2)
			glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_2D, gLightmapTex);
			glActiveTexture(GL_TEXTURE2);
			glBindTexture(GL_TEXTURE_2D, gWhiteTex);
			glActiveTexture(GL_TEXTURE0);

			BlockPos camBlockPos(Math::floor(renderCamPos.x), Math::floor(renderCamPos.y), Math::floor(renderCamPos.z));
			const Material& camMat = c.getRegion().getMaterial(camBlockPos);
			bool camUnderwater = camMat.isType(MaterialType::Water);
			bool camUnderlava = camMat.isType(MaterialType::Lava);
			RenderChunk::setMaterialsBasedOnCameraUnderLiquid(camUnderwater, camUnderlava);

			glm::vec4 fogCol(skyInfo.fogColor.r, skyInfo.fogColor.g, skyInfo.fogColor.b, 1.0f);
			glm::vec2 fogCtrl(0.55f, 1.0f);
			if (curDimId == DimensionId::Nether) {
				const float curRdBlocks = static_cast<float>(activeRenderDist * 16);
				const float netherScale = std::min(curRdBlocks, 96.0f) / std::max(1.0f, curRdBlocks);
				fogCtrl = glm::vec2(0.10f * netherScale, 0.80f * netherScale);
			}
			if (camUnderwater) {
				fogCol = glm::vec4(0.05f * skyInfo.sunFactor, 0.14f * skyInfo.sunFactor, 0.36f * skyInfo.sunFactor, 1.0f);
				fogCtrl = glm::vec2(0.05f, 0.48f);
			} else if (camUnderlava) {
				fogCol = glm::vec4(0.60f, 0.12f, 0.02f, 1.0f);
				fogCtrl = glm::vec2(0.02f, 0.15f);
			}
			if (std::abs(fogCol.r - lastUploadedFogCol.r) > 0.0005f ||
			    std::abs(fogCol.g - lastUploadedFogCol.g) > 0.0005f ||
			    std::abs(fogCol.b - lastUploadedFogCol.b) > 0.0005f ||
			    std::abs(fogCol.a - lastUploadedFogCol.a) > 0.0005f ||
			    fogCtrl != lastUploadedFogCtrl) {
				lastUploadedFogCol = fogCol;
				lastUploadedFogCtrl = fogCtrl;
				for (mce::Shader* sh : uniqueTerrainShaders) {
					sh->setVector4("FOG_COLOR", fogCol);
					sh->setVector2("FOG_CONTROL", fogCtrl);
				}
			}

			static glm::vec3 lastUploadedViewPos(1e9f, 1e9f, 1e9f);
			if (renderCamPos.x != lastUploadedViewPos.x ||
			    renderCamPos.y != lastUploadedViewPos.y ||
			    renderCamPos.z != lastUploadedViewPos.z) {
				lastUploadedViewPos = renderCamPos;
				for (mce::Shader* sh : uniqueTerrainShaders) {
					sh->setVector3("VIEW_POS", renderCamPos);
				}
			}

			if (!camUnderwater && !camUnderlava && gGuiOptions.fancySkies &&
			    (!commandContext.dim || commandContext.dim->showSky())) {
				renderSkyAndCelestials(projection, camRelView, skyInfo, gGuiContext.worldTime);
				renderClouds(projection, camRelView, renderCamPos, skyInfo, gGuiContext.worldTime, gGuiContext.worldTimeSubTick, gGuiOptions.fancyGraphics);
			}

			// Rebind lightmap/atlas after sky rendering
			glActiveTexture(GL_TEXTURE1);
			glBindTexture(GL_TEXTURE_2D, gLightmapTex);
			glActiveTexture(GL_TEXTURE2);
			glBindTexture(GL_TEXTURE_2D, gWhiteTex);
			glActiveTexture(GL_TEXTURE0);

			auto setChunkOrigin = [&](const BlockPos& position) {
				// Uploaded lazily by RenderChunk::render() to the one shader that draws (cached uniform location),
				// instead of glUseProgram + glGetUniformLocation on all 19 terrain shaders per subchunk.
				RenderChunk::setChunkOrigin(
					static_cast<float>(position.x) - renderCamPos.x,
					static_cast<float>(position.y) - renderCamPos.y,
					static_cast<float>(position.z) - renderCamPos.z,
					1.0f);
			};

			// Pass 1 & 2: Frustum-cull in front-to-back spiral order (maximizes GPU Early-Z),
			// batch Pass 1 by TerrainLayer to avoid per-subchunk shader/material/texture switches,
			// and keep Pass 2 (Blend & Water) sorted back-to-front.
			auto tRender0 = std::chrono::high_resolution_clock::now();
			static const TerrainLayer opaqueLayers[] = {
				TerrainLayer::Opaque,
				TerrainLayer::OpaqueSeasons,
				TerrainLayer::DoubleSide,
				TerrainLayer::Alpha,
				TerrainLayer::AlphaSingleSide,
				TerrainLayer::AlphaSeasons
			};
			constexpr int kNumOpaqueLayers = static_cast<int>(sizeof(opaqueLayers) / sizeof(opaqueLayers[0]));
			struct TransparentChunkRef {
				RenderChunk* chunk;
				float distSq;
			};
			static std::array<std::vector<RenderChunk*>, kNumOpaqueLayers> opaqueBuckets;
			static std::vector<TransparentChunkRef> transparentChunks;
			static std::vector<RenderChunk*> endPortalChunks;
			for (int l = 0; l < kNumOpaqueLayers; ++l) {
				opaqueBuckets[l].clear();
			}
			transparentChunks.clear();
			endPortalChunks.clear();

			struct CachedRenderColumn {
				RenderChunk** subChunks;
				int d2;
			};
			static std::vector<CachedRenderColumn> sCachedRenderCols;
			static ChunkPos sCachedColsCamChunk(INT_MAX, INT_MAX);
			static int sCachedColsRenderDist = -1;
			static uint64_t sCachedColsRcGen = 0;
			if (camChunkPos != sCachedColsCamChunk ||
			    activeRenderDist != sCachedColsRenderDist ||
			    rcGeneration != sCachedColsRcGen) {
				sCachedRenderCols.clear();
				sCachedRenderCols.reserve(renderOffsets.size());
				for (const auto& off : renderOffsets) {
					ChunkPos pos(camChunkPos.x + off.dx, camChunkPos.z + off.dz);
					auto rcIt = rc.find(pos);
					if (rcIt != rc.end()) {
						sCachedRenderCols.push_back({ rcIt->second, off.d2 });
					}
				}
				sCachedColsCamChunk = camChunkPos;
				sCachedColsRenderDist = activeRenderDist;
				sCachedColsRcGen = rcGeneration;
			}

			for (const auto& col : sCachedRenderCols) {
				RenderChunk** subChunks = col.subChunks;
				for (int i = 0; i < 8; i++) {
					RenderChunk* chunkPart = subChunks[i];
					if (!chunkPart || chunkPart->isEmpty() || !chunkPart->isReady()) continue;
					const float extent = chunkPart->isGreedyClusterOwner() ? 32.0f : 16.0f;
					if (!frustum.isBoxVisible(chunkPart->getPosition(), 2.0f, renderCamPos, extent, extent)) continue;

					if (chunkPart->hasLayer(TerrainLayer::Blend) || chunkPart->hasLayer(TerrainLayer::Water)) {
						BlockPos center = chunkPart->getCenter();
						float dx = static_cast<float>(center.x) - renderCamPos.x;
						float dy = static_cast<float>(center.y) - renderCamPos.y;
						float dz = static_cast<float>(center.z) - renderCamPos.z;
						transparentChunks.push_back({ chunkPart, dx * dx + dy * dy + dz * dz });
					}
					if (chunkPart->hasLayer(TerrainLayer::EndPortal)) {
						endPortalChunks.push_back(chunkPart);
					}

					for (int l = 0; l < kNumOpaqueLayers; ++l) {
						if (chunkPart->hasLayer(opaqueLayers[l])) {
							opaqueBuckets[l].push_back(chunkPart);
						}
					}
				}
			}

			if (!endPortalChunks.empty()) {
				if (chunkPortalMaterial.operator->() && chunkPortalMaterial->myShader) {
					chunkPortalMaterial->myShader->setFloat("TIME", static_cast<float>(currentFrame));
					chunkPortalMaterial->myShader->setVector3("VIEW_POS", latestRenderCamPos);
				}
				if (chunkPortalFogMaterial.operator->() && chunkPortalFogMaterial->myShader &&
				    (!chunkPortalMaterial.operator->() || chunkPortalFogMaterial->myShader != chunkPortalMaterial->myShader)) {
					chunkPortalFogMaterial->myShader->setFloat("TIME", static_cast<float>(currentFrame));
					chunkPortalFogMaterial->myShader->setVector3("VIEW_POS", latestRenderCamPos);
				}
			}

			RenderChunk::beginTerrainPass();
			for (int l = 0; l < kNumOpaqueLayers; ++l) {
				const auto& bucket = opaqueBuckets[l];
				if (bucket.empty()) continue;
				RenderChunkRenderParameters renderParams;
				renderParams.layer = opaqueLayers[l];
				renderParams.forceUnsorted = false;
				renderParams.forceFog = true;
				for (RenderChunk* chunkPart : bucket) {
					setChunkOrigin(chunkPart->getPosition());
					chunkPart->render(renderParams, currentFrame);
				}
			}

			// Pass 2: Transparent layers (Blend & Water) sorted back-to-front
			std::sort(transparentChunks.begin(), transparentChunks.end(),
			          [](const TransparentChunkRef& a, const TransparentChunkRef& b) {
				          return a.distSq > b.distSq;
			          });

			for (const auto& entry : transparentChunks) {
				RenderChunk* chunkPart = entry.chunk;
				setChunkOrigin(chunkPart->getPosition());

				if (chunkPart->hasLayer(TerrainLayer::Blend)) {
					RenderChunkRenderParameters renderParams;
					renderParams.layer = TerrainLayer::Blend;
					renderParams.forceUnsorted = false;
					renderParams.forceFog = true;
					chunkPart->render(renderParams, currentFrame);
				}
				if (chunkPart->hasLayer(TerrainLayer::Water)) {
					RenderChunkRenderParameters renderParams;
					renderParams.layer = TerrainLayer::Water;
					renderParams.forceUnsorted = false;
					renderParams.forceFog = true;
					chunkPart->render(renderParams, currentFrame);
				}
			}
			if (!endPortalChunks.empty()) {
				RenderChunkRenderParameters renderParams;
				renderParams.layer = TerrainLayer::EndPortal;
				renderParams.forceUnsorted = false;
				renderParams.forceFog = true;
				for (RenderChunk* chunkPart : endPortalChunks) {
					setChunkOrigin(chunkPart->getPosition());
					chunkPart->render(renderParams, currentFrame);
				}
			}
			RenderChunk::endTerrainPass();
			glDepthMask(GL_TRUE);
			glDisable(GL_BLEND);

			ChunkPerfMetrics::instance.renderUs.fetch_add(
				static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::high_resolution_clock::now() - tRender0).count()),
				std::memory_order_relaxed);

			glActiveTexture(GL_TEXTURE0);

			renderWorldItemEntities(worldItems, c.getRegion(), skyInfo.sunFactor,
			                        Vec3(renderCamPos.x, renderCamPos.y, renderCamPos.z),
			                        Vec3(c.mPos.x, c.mPos.y, c.mPos.z),
			                        worldItemTickAccum / 0.05f, static_cast<float>(currentFrame), projection, view);
			renderExperienceOrbs(xpOrbs, static_cast<float>(c.yaw) - 90.0f, static_cast<float>(-c.pitch), minecartAlpha, projection, view);

			mobManager.render(c.getRegion(), projection, view, skyInfo.sunFactor, Vec3(c.mPos.x, c.mPos.y, c.mPos.z));
			mobManager.renderLeashes(c.getRegion(), projection, view,
			                         Vec3(c.mPos.x, c.mPos.y - c.mHeightOffset + 0.9f, c.mPos.z),
			                         skyInfo.sunFactor);
			mobManager.renderGuardianBeams(projection, view);
			{
				std::vector<Vec3> crystalCenters;
				std::vector<std::pair<Vec3, Vec3>> respawnBeams;
				float beamAge = 0.0f;
				const auto& crs = ProjectileTntSystem::getEndCrystals();
				crystalCenters.reserve(crs.size());
				for (const auto& ec : crs) {
					const float bob = std::sin(ec.age * 2.5f) * 0.18f;
					const Vec3 center(ec.x, ec.y + 1.15f + bob, ec.z);
					crystalCenters.push_back(center);
					beamAge = std::max(beamAge, ec.age);

					if (curDimId == DimensionId::TheEnd && gEndDragonFight.respawning) {
						const float dx = ec.x - (static_cast<float>(gEndDragonFight.podiumPos.x) + 0.5f);
						const float dz = ec.z - (static_cast<float>(gEndDragonFight.podiumPos.z) + 0.5f);
						const float dy = std::abs(ec.y - (static_cast<float>(gEndDragonFight.podiumPos.y) + 1.0f));
						if (dx * dx + dz * dz <= 25.0f && dy <= 2.0f) {
							Vec3 beamTarget(0.5f, static_cast<float>(gEndDragonFight.podiumPos.y) + 32.0f, 0.5f);
							if (gEndDragonFight.respawnTicks <= 80 && !gEndDragonFight.spikes.empty()) {
								const size_t sIdx = std::min(gEndDragonFight.spikes.size() - 1,
									static_cast<size_t>((80 - gEndDragonFight.respawnTicks) * gEndDragonFight.spikes.size() / 80));
								const auto& sp = gEndDragonFight.spikes[sIdx];
								beamTarget = Vec3(static_cast<float>(sp.getCenterX()) + 0.5f,
								                  static_cast<float>(sp.getHeight()) + 1.5f,
								                  static_cast<float>(sp.getCenterZ()) + 0.5f);
							}
							respawnBeams.emplace_back(beamTarget, center);
						}
					}
				}
				mobManager.renderDragonHealBeams(projection, view, crystalCenters, respawnBeams, beamAge);
			}

			// Render particles
			glUseProgram(0);
			glMatrixMode(GL_PROJECTION);
			glPushMatrix();
			glLoadMatrixf(&projection[0][0]);
			glMatrixMode(GL_MODELVIEW);
			glPushMatrix();
			glLoadMatrixf(&view[0][0]);
			ParticleSystem::render(c.yaw, c.pitch, &texgroup, &c.getRegion(), skyInfo.sunFactor);
			ProjectileTntSystem::renderArrows();
			ProjectileTntSystem::renderThrownProjectiles(static_cast<float>(c.yaw), static_cast<float>(c.pitch));
			ProjectileTntSystem::renderTnts(c.getRegion(), skyInfo.sunFactor);
			ProjectileTntSystem::renderEndCrystals(c.getRegion(), skyInfo.sunFactor);
			ProjectileTntSystem::renderAreaEffectClouds();
			{
				glm::vec3 rightVec = glm::normalize(glm::cross(c.cameraFront, c.cameraUp));
				Vec3 handPos(c.mPos.x + rightVec.x * 0.25f + c.cameraFront.x * 0.4f,
				             c.mPos.y - 0.18f + c.cameraFront.y * 0.4f,
				             c.mPos.z + rightVec.z * 0.25f + c.cameraFront.z * 0.4f);
				ProjectileTntSystem::renderFishingHook(handPos, static_cast<float>(c.yaw), static_cast<float>(c.pitch));
			}
			PaintingSystem::renderPaintings(c.getRegion());
			MinecartSystem::renderAll(c.getRegion(), minecartAlpha, skyInfo.sunFactor);
			BoatSystem::renderAll(c.getRegion(), minecartAlpha, skyInfo.sunFactor);
			for (const auto& fb : sFallingBlocks) {
				glPushMatrix();
				glTranslatef(fb.x, fb.y + 0.5f, fb.z);
				GuiComponent::drawBlock3DModel(ItemInstance(fb.id, 1, fb.data), 0.95f, false);
				glPopMatrix();
			}
			{
				const int pcx = Math::floor(c.mPos.x) >> 4;
				const int pcz = Math::floor(c.mPos.z) >> 4;
				auto& dispatcher = BlockEntityRenderDispatcher::getInstance();
				BlockEntityRenderer::setSunFactor(skyInfo.sunFactor);
				std::vector<BlockEntity*> alphaBlockEntities;
				for (int dx = -3; dx <= 3; ++dx) {
					for (int dz = -3; dz <= 3; ++dz) {
						LevelChunk* lc = c.getRegion().getChunk(ChunkPos(pcx + dx, pcz + dz));
						if (!lc || lc->getState() != ChunkState::Loaded) continue;
						for (auto& bePair : lc->getBlockEntities()) {
							BlockEntity* be = bePair.second.get();
							if (!be) continue;
							dispatcher.render(c.getRegion(), *be, Vec3(be->getPosition()), minecartAlpha);
							if (be->hasAlphaLayer()) {
								alphaBlockEntities.push_back(be);
							}
						}
					}
				}
				if (!alphaBlockEntities.empty()) {
					glEnable(GL_BLEND);
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					glDepthMask(GL_FALSE);
					for (BlockEntity* be : alphaBlockEntities) {
						dispatcher.renderAlpha(c.getRegion(), *be, Vec3(be->getPosition()), minecartAlpha);
					}
					glDepthMask(GL_TRUE);
					glDisable(GL_BLEND);
				}
			}
			glPopMatrix();
			glMatrixMode(GL_PROJECTION);
			glPopMatrix();
			glMatrixMode(GL_MODELVIEW);

			if (gGuiOptions.thirdPerson && !gGuiContext.loadingChunks) {
				float steveLight = WorldLighting::sampleWorldBrightness(
					c.getRegion(),
					BlockPos(Math::floor(c.mPos.x), Math::floor(c.mPos.y), Math::floor(c.mPos.z)),
					skyInfo.sunFactor);
				renderWorldSteve3D(c, gGuiContext, projection, view, steveLight);
			}

			if (gGuiContext.font && !gGuiOptions.hideGUI) {
				for (const auto& m : mobManager.mobs) {
					if (m.isDying || m.nameTag.empty()) continue;
					const float dx = m.pos.x - c.mPos.x;
					const float dy = m.pos.y - (c.mPos.y - c.mHeightOffset);
					const float dz = m.pos.z - c.mPos.z;
					if (dx * dx + dy * dy + dz * dz <= 4096.0f) {
						// Exact MCPE 1.0.2.1 EntityRenderer::renderText: feetY + bbHeight + 0.7f
						renderNameTag3D(gGuiContext.font, m.nameTag,
						                Vec3(m.pos.x, m.pos.y + m.height() + 0.7f, m.pos.z),
						                projection, view, false);
					}
				}
				if (gGuiOptions.thirdPerson && !gGuiContext.loadingChunks && !gGuiOptions.username.empty()) {
					const bool playerSneaking = !c.mIsFlying && !c.mIsGliding &&
					                            (glinput.KeyDown(GLFW_KEY_LEFT_SHIFT) || glinput.KeyDown(GLFW_KEY_RIGHT_SHIFT));
					// Exact MCPE 1.0.2.1 EntityRenderer::renderText: feetY + bbHeight + 0.7f
					// Standing bbHeight = 1.80f -> 2.50f; sneaking = 1.65f -> 2.35f; gliding = 0.60f -> 1.30f
					const float nameTagHeight = c.mIsGliding ? 1.30f : (playerSneaking ? 2.35f : 2.50f);
					renderNameTag3D(gGuiContext.font, gGuiOptions.username,
					                Vec3(c.mPos.x, c.mPos.y - c.mHeightOffset + nameTagHeight, c.mPos.z),
					                projection, view, playerSneaking);
				}
			}

			if (hasTargetHit && !mobInFront && gGuiContext.state == GameState::InGame && !gGuiContext.currentScreen) {
				BlockPos hitPos = targetHit.getBlock();
				BlockID hitId = c.getRegion().getBlockID(hitPos);
				const Block* hitBlock = hitId > 0 ? Block::mBlocks[hitId] : nullptr;
				if (hitBlock) {
					AABB shapeBuf;
					AABB localShape = hitBlock->getVisualShape(c.getRegion(), hitPos, shapeBuf);
					if (localShape.isEmpty()) {
						localShape.set(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);
					}
					drawBlockSelectionOutline(hitPos, localShape, projection, view);
					if (isMining && miningPos == hitPos && miningProgress > 0.01f) {
						drawBlockBreakOverlay(hitPos, localShape, miningProgress, projection, view);
					}
				}
			}

			if (!gGuiOptions.thirdPerson && gGuiContext.state == GameState::InGame && !gGuiContext.currentScreen) {
				gGuiContext.ensureInventoryInitialized();
				int slotIdx = std::max(0, std::min(8, gGuiContext.selectedHotbarSlot));
				float handLight = WorldLighting::sampleWorldBrightness(
					c.getRegion(),
					BlockPos(Math::floor(c.mPos.x), Math::floor(c.mPos.y), Math::floor(c.mPos.z)),
					skyInfo.sunFactor);
				renderFirstPersonHand(c, gGuiContext.inventorySlots[static_cast<size_t>(slotIdx)], aspect, gGuiOptions.viewBobbing, handLight);
			}
			// 1:1 ItemInHandRenderer::renderFire (first-person fire overlay)
			if (!gGuiOptions.thirdPerson && gGuiContext.state == GameState::InGame && gPlayerFireTicks > 0) {
				GuiTextureInfo fireTex = GuiComponent::loadTexture("textures/blocks/fire_0.png");
				if (fireTex.id != 0) {
					glMatrixMode(GL_PROJECTION);
					glPushMatrix();
					glLoadIdentity();
					glm::mat4 fireProj = glm::perspective(glm::radians(70.0f), aspect, 0.05f, 10.0f);
					glLoadMatrixf(&fireProj[0][0]);
					glMatrixMode(GL_MODELVIEW);
					glPushMatrix();
					glLoadIdentity();
					glEnable(GL_TEXTURE_2D);
					glBindTexture(GL_TEXTURE_2D, fireTex.id);
					glEnable(GL_BLEND);
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					glDisable(GL_DEPTH_TEST);
					glDisable(GL_CULL_FACE);
					glColor4f(1.0f, 1.0f, 1.0f, 0.9f);
					int frame = gGuiOptions.animateTextures ? (static_cast<int>(glfwGetTime() * 20.0) & 31) : 0;
					float v0 = static_cast<float>(frame) / 32.0f;
					float v1 = static_cast<float>(frame + 1) / 32.0f;
					for (int i = 0; i < 2; ++i) {
						float v = (i == 0) ? 1.0f : -1.0f;
						glPushMatrix();
						glTranslatef(v * 0.24f, -0.3f, 0.0f);
						glRotatef(-v * 10.0f, 0.0f, 1.0f, 0.0f);
						glBegin(GL_QUADS);
						glTexCoord2f(1.0f, v1); glVertex3f(-0.5f, -0.5f, -0.5f);
						glTexCoord2f(0.0f, v1); glVertex3f( 0.5f, -0.5f, -0.5f);
						glTexCoord2f(0.0f, v0); glVertex3f( 0.5f,  0.5f, -0.5f);
						glTexCoord2f(1.0f, v0); glVertex3f(-0.5f,  0.5f, -0.5f);
						glEnd();
						glPopMatrix();
					}
					glEnable(GL_CULL_FACE);
					glEnable(GL_DEPTH_TEST);
					glDisable(GL_BLEND);
					glPopMatrix();
					glMatrixMode(GL_PROJECTION);
					glPopMatrix();
					glMatrixMode(GL_MODELVIEW);
				}
			}
		} // end if (renderWorld || gGuiContext.loadingChunks)

		if (gGuiContext.loadingChunks) {
			if (commandContext.dim != nullptr) {
				ChunkPos camCp(Math::floor(c.mPos.x / 16.0f), Math::floor(c.mPos.z / 16.0f));
				ChunkSource& chunkSrc = commandContext.dim->getChunkSource();
				const int renderDistOpt = 2 * (1 + std::max(0, std::min(3, gGuiOptions.renderDistance)));
				const int rDist = std::min(renderDistOpt, 2);
				const int lDist = rDist + 1;
				int loadedCount = 0;
				int litCount = 0;
				int meshedCount = 0;
				int innerPending = 0;
				const int totalLightChunks = (2 * lDist + 1) * (2 * lDist + 1);
				const int totalRenderChunks = (2 * rDist + 1) * (2 * rDist + 1);

				for (int dx = -lDist; dx <= lDist; ++dx) {
					for (int dz = -lDist; dz <= lDist; ++dz) {
						ChunkPos cp(camCp.x + dx, camCp.z + dz);
						auto* lc = chunkSrc.getExistingChunk(cp);
						if (lc && lc->getState() == ChunkState::Loaded) {
							++loadedCount;
						}
						if (litChunks.find(cp) != litChunks.end()) {
							++litCount;
						}
						if (std::abs(dx) <= rDist && std::abs(dz) <= rDist) {
							auto rcIt = rc.find(cp);
							if (rcIt != rc.end()) {
								bool colReady = true;
								for (int s = 0; s < 8; ++s) {
									if (!rcIt->second[s] || rcIt->second[s]->isPending()) {
										colReady = false;
										break;
									}
								}
								if (colReady) {
									++meshedCount;
								} else {
									++innerPending;
								}
							} else {
								++innerPending;
							}
						}
					}
				}

				if (gGuiContext.state == GameState::InGame) {
					dimSwitchLoadElapsed += std::min(std::max(deltaTime, 0.0f), 0.1f);
				} else {
					dimSwitchLoadElapsed = 0.0f;
				}
				const bool dimInnerReady = (innerPending == 0 && dimSwitchLoadElapsed >= 1.25f);
				const bool dimTimedOut = (dimSwitchLoadElapsed >= 3.0f);

				bool allLoadedAndLit = (loadedCount == totalLightChunks && litCount == totalLightChunks);
				bool allMeshed = (meshedCount == totalRenderChunks);
				if (allLoadedAndLit && allMeshed && innerPending == 0) {
					gGuiContext.loadingProgress = 1.0f;
					if (gGuiContext.state == GameState::InGame) {
						gGuiContext.loadingChunks = false;
						dimSwitchLoadElapsed = 0.0f;
					}
				} else if (gGuiContext.state == GameState::InGame && (dimInnerReady || dimTimedOut)) {
					gGuiContext.loadingProgress = 1.0f;
					gGuiContext.loadingChunks = false;
					dimSwitchLoadElapsed = 0.0f;
				} else {
					float loadFrac = static_cast<float>(loadedCount) / static_cast<float>(totalLightChunks);
					float litFrac = static_cast<float>(litCount) / static_cast<float>(totalLightChunks);
					float meshFrac = static_cast<float>(meshedCount) / static_cast<float>(totalRenderChunks);
					float weighted = 0.30f * loadFrac + 0.30f * litFrac + 0.40f * meshFrac;
					gGuiContext.loadingProgress = std::min(0.99f, std::max(0.0f, weighted));
				}
			} else {
				gGuiContext.loadingProgress = 0.0f;
			}
		}

		// 2D GUI / HUD Pass
		glUseProgram(0);
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_CULL_FACE);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		glMatrixMode(GL_PROJECTION);
		glPushMatrix();
		glLoadIdentity();
		glOrtho(0.0, static_cast<double>(gGuiContext.guiWidth), static_cast<double>(gGuiContext.guiHeight), 0.0, -1000.0, 1000.0);
		glMatrixMode(GL_MODELVIEW);
		glPushMatrix();
		glLoadIdentity();

		if (gGuiContext.state == GameState::InGame) {
			if (c.mInsidePortalTime > 0 && !gGuiContext.loadingChunks) {
				float pFrac = std::clamp(static_cast<float>(c.mInsidePortalTime) / 80.0f, 0.0f, 1.0f);
				float pAlpha = std::clamp(pFrac * 0.85f, 0.02f, 0.85f);
				int animFrame = static_cast<int>(currentFrame * 20.0) % 32;
				if (animFrame < 0) animFrame += 32;
				float v0 = static_cast<float>(animFrame) / 32.0f;
				float v1 = static_cast<float>(animFrame + 1) / 32.0f;
				if (GuiComponent::bindTexture("textures/blocks/portal.png")) {
					glEnable(GL_TEXTURE_2D);
					glEnable(GL_BLEND);
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					glColor4f(1.0f, 1.0f, 1.0f, pAlpha);
					glBegin(GL_QUADS);
					glTexCoord2f(0.0f, v0); glVertex2f(0.0f, 0.0f);
					glTexCoord2f(1.0f, v0); glVertex2f(static_cast<float>(gGuiContext.guiWidth), 0.0f);
					glTexCoord2f(1.0f, v1); glVertex2f(static_cast<float>(gGuiContext.guiWidth), static_cast<float>(gGuiContext.guiHeight));
					glTexCoord2f(0.0f, v1); glVertex2f(0.0f, static_cast<float>(gGuiContext.guiHeight));
					glEnd();
					glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
				}
			}
			gGuiHud.render(0.0f, gGuiContext.guiWidth, gGuiContext.guiHeight, &gGuiOptions, &gGuiFont, &gGuiContext);
			if (gElderGhostTimer > 0.0f) {
				gElderGhostTimer = std::max(0.0f, gElderGhostTimer - std::max(0.0f, deltaTime));
				if (GuiComponent::bindTexture("textures/entity/guardian_elder.png")) {
					float prog = 1.0f - (gElderGhostTimer / 3.0f);
					float alpha = std::sin(prog * 3.14159265f) * 0.65f;
					float sz = 48.0f + prog * 96.0f;
					float cx = static_cast<float>(gGuiContext.guiWidth) * 0.5f;
					float cy = static_cast<float>(gGuiContext.guiHeight) * 0.5f;
					glEnable(GL_TEXTURE_2D);
					glEnable(GL_BLEND);
					glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
					glColor4f(1.0f, 1.0f, 1.0f, alpha);
					glBegin(GL_QUADS);
					glTexCoord2f(16.0f / 64.0f, 16.0f / 64.0f); glVertex2f(cx - sz * 0.5f, cy - sz * 0.5f);
					glTexCoord2f(28.0f / 64.0f, 16.0f / 64.0f); glVertex2f(cx + sz * 0.5f, cy - sz * 0.5f);
					glTexCoord2f(28.0f / 64.0f, 28.0f / 64.0f); glVertex2f(cx + sz * 0.5f, cy + sz * 0.5f);
					glTexCoord2f(16.0f / 64.0f, 28.0f / 64.0f); glVertex2f(cx - sz * 0.5f, cy + sz * 0.5f);
					glEnd();
					glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
				}
			}
			static float fpsAccumTime = 0.0f;
			static int fpsFrameCount = 0;
			static int displayedFps = 0;
			fpsAccumTime += std::max(0.0f, deltaTime);
			++fpsFrameCount;
			if (fpsAccumTime >= 0.25f) {
				displayedFps = static_cast<int>(std::round(static_cast<float>(fpsFrameCount) / fpsAccumTime));
				fpsAccumTime = 0.0f;
				fpsFrameCount = 0;
			}
			if (gGuiOptions.showFps && !gGuiContext.loadingChunks) {
				char fpsBuf[32];
				snprintf(fpsBuf, sizeof(fpsBuf), "FPS: %d", displayedFps);
				gGuiFont.drawShadow(fpsBuf, 4, 4, 0xFFFFFFFF);
			}
		}
		if (gGuiContext.currentScreen) {
			int guiMouseX = static_cast<int>(glinput.mouseXPos) * gGuiContext.guiWidth / std::max(1, screenx);
			int guiMouseY = static_cast<int>(glinput.mouseYPos) * gGuiContext.guiHeight / std::max(1, screeny);
			gGuiContext.currentScreen->tick();
			if (gGuiContext.currentScreen) {
				gGuiContext.currentScreen->render(guiMouseX, guiMouseY, 0.0f);
			}
		}

		glMatrixMode(GL_MODELVIEW);
		glPopMatrix();
		glMatrixMode(GL_PROJECTION);
		glPopMatrix();
		glMatrixMode(GL_MODELVIEW);
		glEnable(GL_DEPTH_TEST);
		glEnable(GL_CULL_FACE);

		if (glinput.NewKeyDown(GLFW_KEY_U) && gGuiContext.state == GameState::InGame && gGuiContext.currentScreen == nullptr)
		{
			gManualCursorUnlock = !gManualCursorUnlock;
		}
		syncCursorLock();
		glinput.Clear();

		auto frameCpuEndTP = std::chrono::high_resolution_clock::now();
		double frameCpuMs = std::chrono::duration<double, std::milli>(frameCpuEndTP - frameStartTP).count();

		static int lastFpsLimitMode = -1;
		if (gGuiOptions.fpsLimit != lastFpsLimitMode) {
			lastFpsLimitMode = gGuiOptions.fpsLimit;
			glfwSwapInterval(lastFpsLimitMode == 0 ? 1 : 0);
		}

		if (const char* fpsLog = std::getenv("MCPE_FPS_LOG")) {
			static int sFpsFrames = 0;
			static double sFpsStart = 0.0;
			if (fpsLog[0] != '\0' && gGuiContext.hasWorldLoaded && !gGuiContext.loadingChunks) {
				if (sFpsFrames == 0) sFpsStart = glfwGetTime();
				++sFpsFrames;
				double now = glfwGetTime();
				if (now - sFpsStart >= 5.0) {
					LOGI("AVG_FPS=%.1f (%d frames in %.2fs, greedy=%d)\n",
					     static_cast<double>(sFpsFrames) / (now - sFpsStart),
					     sFpsFrames, now - sFpsStart, gGuiOptions.greedyMeshing ? 1 : 0);
					sFpsFrames = 0;
					sFpsStart = now;
				}
			}
		}
		if (const char* testTime = std::getenv("MCPE_TEST_TIME")) {
			if (std::string(testTime) == "day") {
				gGuiContext.worldTime = 6000;
				if (commandContext.level) commandContext.level->setTime(6000);
			}
		}
		if (const char* testCam = std::getenv("MCPE_TEST_CAM")) {
			float tx = 0, ty = 80, tz = 0, tyaw = 0, tpitch = 20;
			if (std::sscanf(testCam, "%f,%f,%f,%f,%f", &tx, &ty, &tz, &tyaw, &tpitch) >= 3) {
				c.setPositionAndLook(tx, ty, tz, tyaw, tpitch);
			}
		}
		if (const char* ssPath = std::getenv("MCPE_SCREENSHOT")) {
			static int sInWorldFrames = 0;
			static bool sSavedScreenshot = false;
			if (!sSavedScreenshot && gGuiContext.hasWorldLoaded && !gGuiContext.loadingChunks) {
				if (++sInWorldFrames >= 180) {
					sSavedScreenshot = true;
					int fbw = 0, fbh = 0;
					glfwGetFramebufferSize(window, &fbw, &fbh);
					if (fbw > 0 && fbh > 0) {
						std::vector<unsigned char> px(static_cast<size_t>(fbw) * static_cast<size_t>(fbh) * 3);
						glPixelStorei(GL_PACK_ALIGNMENT, 1);
						glReadPixels(0, 0, fbw, fbh, GL_RGB, GL_UNSIGNED_BYTE, px.data());
						std::ofstream out(ssPath, std::ios::binary);
						if (out) {
							out << "P6\n" << fbw << " " << fbh << "\n255\n";
							for (int y = fbh - 1; y >= 0; --y) {
								out.write(reinterpret_cast<const char*>(px.data() + static_cast<size_t>(y) * fbw * 3), static_cast<std::streamsize>(fbw * 3));
							}
							LOGI("SCREENSHOT_SAVED=%s (%dx%d)\n", ssPath, fbw, fbh);
						}
					}
				}
			}
		}

		glfwSwapBuffers(window);
		glfwPollEvents();
		if (gGuiOptions.fpsLimit >= 1 && gGuiOptions.fpsLimit <= 4) {
			static const int kFpsTargets[] = { 0, 30, 60, 120, 240 };
			const auto targetDuration = std::chrono::microseconds(1000000 / kFpsTargets[gGuiOptions.fpsLimit]);
			const auto targetTP = frameStartTP + targetDuration;
			auto nowTP = std::chrono::high_resolution_clock::now();
			if (nowTP + std::chrono::milliseconds(1) < targetTP) {
				std::this_thread::sleep_until(targetTP - std::chrono::milliseconds(1));
			}
			while (std::chrono::high_resolution_clock::now() < targetTP) {
				std::this_thread::yield();
			}
		}
		auto frameWallEndTP = std::chrono::high_resolution_clock::now();
		double frameWallMs = std::chrono::duration<double, std::milli>(frameWallEndTP - frameStartTP).count();

		if (gBenchChunksMode) {
			gGuiContext.worldTime = 6000;
			if (commandContext.level) commandContext.level->setTime(6000);

			auto dirtyNeighborhoodForBench = [&](int radius) {
				ChunkPos camCp(Math::floor(c.mPos.x / 16.0f), Math::floor(c.mPos.z / 16.0f));
				for (int dx = -radius; dx <= radius; ++dx) {
					for (int dz = -radius; dz <= radius; ++dz) {
						ChunkPos cp(camCp.x + dx, camCp.z + dz);
						auto rcIt = rc.find(cp);
						if (rcIt != rc.end()) {
							for (int sy = 0; sy < 8; ++sy) {
								if (rcIt->second[sy] && !rcIt->second[sy]->isEmpty()) {
									rcIt->second[sy]->setDirty(Tick(0), false);
								}
							}
							needsReRendering2.insert(cp);
						}
					}
				}
			};

			auto setupBenchScenario = [&](int nextPhase) {
				benchPhase = nextPhase;
				benchWalkStep = 0;
				benchCpuFrameMs.clear();
				benchWallFrameMs.clear();
				ChunkPerfMetrics::instance.reset();
				mce::Mesh::resetStats();
				c.mIsFlying = true;
				c.mNoGravity = true;
				if (nextPhase == 1) {
					// 1. Quieto
					c.setPositionAndLook(benchStartX, benchStartY, benchStartZ, 0.0, -15.0);
					c.mIsFlying = true;
					c.mNoGravity = true;
					dirtyNeighborhoodForBench(2);
					benchScenarioSettled = false;
				} else if (nextPhase == 2) {
					// 2. Mirando al horizonte
					c.setPositionAndLook(benchStartX, benchStartY, benchStartZ, 0.0, 0.0);
					c.mIsFlying = true;
					c.mNoGravity = true;
					dirtyNeighborhoodForBench(2);
					benchScenarioSettled = false;
				} else if (nextPhase == 3) {
					// 3. Mirando abajo
					c.setPositionAndLook(benchStartX, benchStartY, benchStartZ, 0.0, -89.0);
					c.mIsFlying = true;
					c.mNoGravity = true;
					dirtyNeighborhoodForBench(2);
					benchScenarioSettled = false;
				} else if (nextPhase == 4) {
					// 4. Mirando arriba
					c.setPositionAndLook(benchStartX, benchStartY, benchStartZ, 0.0, 89.0);
					c.mIsFlying = true;
					c.mNoGravity = true;
					dirtyNeighborhoodForBench(2);
					benchScenarioSettled = false;
				} else if (nextPhase == 5) {
					// 5. Ir caminando (walk 92 blocks across 4 chunk boundaries within pre-lit area)
					c.setPositionAndLook(-15.0f, benchStartY, benchStartZ, 0.0, -15.0);
					c.mIsFlying = true;
					c.mNoGravity = true;
					benchPrevCamChunkX = Math::floor(c.mPos.x / 16.0f);
					benchScenarioSettled = true;
					benchWalkStart = std::chrono::high_resolution_clock::now();
				} else if (nextPhase == 6) {
					// 6. Ir volando rapido (fly 230 blocks across 10 chunk boundaries within pre-lit area)
					c.setPositionAndLook(-15.0f, benchStartY, benchStartZ, 0.0, -15.0);
					c.mIsFlying = true;
					c.mNoGravity = true;
					benchPrevCamChunkX = Math::floor(c.mPos.x / 16.0f);
					benchScenarioSettled = true;
					benchWalkStart = std::chrono::high_resolution_clock::now();
				}
			};

			if (benchPhase == 0) {
				++benchInitFrames;
				benchCpuFrameMs.push_back(frameCpuMs);
				benchWallFrameMs.push_back(frameWallMs);
				if (!gGuiContext.loadingChunks && gGuiContext.state == GameState::InGame && hasInitialSpawn) {
					c.mIsFlying = true;
					c.mNoGravity = true;
					c.setPositionAndLook(benchStartX, benchStartY, benchStartZ, 0.0, -15.0);
					c.mIsFlying = true;
					c.mNoGravity = true;

					bool allRadiusMeshed = (needsReRendering.empty() && needsReRendering2.empty() && inFlightRenderChunks.empty());
					if (allRadiusMeshed) {
						ChunkPos camCp(Math::floor(c.mPos.x / 16.0f), Math::floor(c.mPos.z / 16.0f));
						const int rDist = 2 * (1 + std::max(0, std::min(3, gGuiOptions.renderDistance)));
						const int lDist = rDist + 3;
						for (int dx = -lDist; dx <= lDist && allRadiusMeshed; ++dx) {
							for (int dz = -lDist; dz <= lDist; ++dz) {
								if (litChunks.find(ChunkPos(camCp.x + dx, camCp.z + dz)) == litChunks.end()) {
									allRadiusMeshed = false;
									break;
								}
							}
						}
						for (int dx = -rDist; dx <= rDist && allRadiusMeshed; ++dx) {
							for (int dz = -rDist; dz <= rDist; ++dz) {
								auto rcIt = rc.find(ChunkPos(camCp.x + dx, camCp.z + dz));
								if (rcIt == rc.end()) {
									allRadiusMeshed = false;
									break;
								}
								for (int sy = 0; sy < 8; ++sy) {
									if (!rcIt->second[sy] || rcIt->second[sy]->isPending()) {
										allRadiusMeshed = false;
										break;
									}
								}
							}
						}
					}
					if (allRadiusMeshed) {
						benchInitWallMs = std::chrono::duration<double, std::milli>(frameWallEndTP - benchInitStart).count();
						printBenchMetrics("INIT", benchInitFrames, benchInitWallMs, benchCpuFrameMs, benchWallFrameMs);
						setupBenchScenario(1);
					}
				}
			} else if (benchPhase >= 1 && benchPhase <= 4) {
				if (!benchScenarioSettled) {
					if (needsReRendering2.empty() && inFlightRenderChunks.empty()) {
						benchScenarioSettled = true;
						benchWalkStep = 0;
						benchCpuFrameMs.clear();
						benchWallFrameMs.clear();
						ChunkPerfMetrics::instance.drawCalls = 0;
						ChunkPerfMetrics::instance.drawnVertices = 0;
						ChunkPerfMetrics::instance.drawnTriangles = 0;
						ChunkPerfMetrics::instance.renderUs.store(0, std::memory_order_relaxed);
						benchWalkStart = std::chrono::high_resolution_clock::now();
					}
				} else {
					benchCpuFrameMs.push_back(frameCpuMs);
					benchWallFrameMs.push_back(frameWallMs);
					++benchWalkStep;
					const int targetStaticFrames = std::max(gBenchWalkFrames, 500);
					if (benchWalkStep >= targetStaticFrames) {
						static const char* kScenarioTags[5] = {
							"", "1_QUIETO", "2_HORIZONTE", "3_ABAJO", "4_ARRIBA"
						};
						benchWalkWallMs = std::chrono::duration<double, std::milli>(frameWallEndTP - benchWalkStart).count();
						printBenchMetrics(kScenarioTags[benchPhase], benchWalkStep, benchWalkWallMs, benchCpuFrameMs, benchWallFrameMs);
						setupBenchScenario(benchPhase + 1);
					}
				}
			} else if (benchPhase == 5 || benchPhase == 6) {
				benchCpuFrameMs.push_back(frameCpuMs);
				benchWallFrameMs.push_back(frameWallMs);
				++benchWalkStep;
				float nx = c.mPos.x;
				int moveDir = 1;
				if (benchPhase == 5) {
					// Walk 92 blocks (-15 -> +31 -> -15) over gBenchWalkFrames (4 chunk border crossings)
					const int halfFrames = std::max(1, gBenchWalkFrames / 2);
					if (benchWalkStep <= halfFrames) {
						const float t = static_cast<float>(benchWalkStep) / static_cast<float>(halfFrames);
						nx = -15.0f + t * 46.0f;
						moveDir = 1;
					} else {
						const float t = static_cast<float>(benchWalkStep - halfFrames) / static_cast<float>(std::max(1, gBenchWalkFrames - halfFrames));
						nx = 31.0f - t * 46.0f;
						moveDir = -1;
					}
				} else {
					// Fly fast 230 blocks (5 passes between -15 and +31 = 10 chunk border crossings)
					const float totalProgress = (static_cast<float>(benchWalkStep) / static_cast<float>(std::max(1, gBenchWalkFrames))) * 5.0f;
					const int leg = std::min(4, static_cast<int>(totalProgress));
					const float legT = totalProgress - static_cast<float>(leg);
					if ((leg % 2) == 0) {
						nx = -15.0f + legT * 46.0f;
						moveDir = 1;
					} else {
						nx = 31.0f - legT * 46.0f;
						moveDir = -1;
					}
				}
				c.teleportTo(nx, benchStartY, benchStartZ);
				const int curCamChunkX = Math::floor(c.mPos.x / 16.0f);
				if (curCamChunkX != benchPrevCamChunkX) {
					benchPrevCamChunkX = curCamChunkX;
					const int sliceX = curCamChunkX + moveDir * 2;
					const int camChunkZ = Math::floor(c.mPos.z / 16.0f);
					for (int dz = -4; dz <= 4; ++dz) {
						ChunkPos cp(sliceX, camChunkZ + dz);
						auto rcIt = rc.find(cp);
						if (rcIt != rc.end()) {
							for (int sy = 0; sy < 8; ++sy) {
								if (rcIt->second[sy] && !rcIt->second[sy]->isEmpty()) {
									rcIt->second[sy]->setDirty(Tick(0), false);
								}
							}
							needsReRendering2.insert(cp);
						}
					}
				}
				if (benchWalkStep >= gBenchWalkFrames) {
					WorkerPool::drainWorkerPool(WorkerRole::MainThread);
					auto endTP = std::chrono::high_resolution_clock::now();
					benchWalkWallMs = std::chrono::duration<double, std::milli>(endTP - benchWalkStart).count();
					printBenchMetrics(benchPhase == 5 ? "5_CAMINANDO" : "6_VOLANDO_RAPIDO",
					                  benchWalkStep, benchWalkWallMs, benchCpuFrameMs, benchWallFrameMs);
					if (benchPhase == 5) {
						setupBenchScenario(6);
					} else {
						benchPhase = 7;
						gGuiContext.shouldQuit = true;
					}
				}
			}
		}
		{
			std::string cur = gGuiOptions.serialize();
			if (cur != lastSavedOptions) { gGuiOptions.save("options.txt"); lastSavedOptions = cur; }
		}
	}
	gGuiOptions.save("options.txt");
	saveActiveWorld();
	closeActiveWorld();
	gActiveDirtyMeshChunks = nullptr;
	WorkerPool::setMainThreadPumpActive(false);
	SoundEngine::shutdown();
	commandContext.running = false;
	mce::Mesh::shutdownPool();
	glfwTerminate();
}