#pragma once

#include "CommonTypes.h"
#include "world/entity/EntityDamageSource.h"
#include "world/entity/ai/goal/GoalSelector.h"
#include "world/entity/ai/goal/MobAIContext.h"
#include "world/entity/ai/navigation/PathNavigation.h"
#include "world/item/ItemInstance.h"
#include "world/phys/AABB.h"
#include "world/phys/Vec3.h"
#include <array>
#include <cstdint>
#include <functional>
#include <glm/glm.hpp>
#include <string>
#include <vector>

class BlockSource;
class CompoundTag;

enum class MobType {
	Pig,
	Cow,
	Sheep,
	Chicken,
	Zombie,
	Creeper,
	Skeleton,
	Spider,
	PigZombie,
	Wolf,
	Ocelot,
	Rabbit,
	Horse,
	Donkey,
	Mule,
	SkeletonHorse,
	ZombieHorse,
	MushroomCow,
	Squid,
	Bat,
	PolarBear,
	Villager,
	IronGolem,
	SnowGolem,
	Slime,
	LavaSlime,
	CaveSpider,
	Silverfish,
	ZombieVillager,
	Husk,
	Stray,
	WitherSkeleton,
	Witch,
	Ghast,
	Blaze,
	EnderMan,
	Guardian,
	ElderGuardian,
	Shulker,
	Endermite,
	WitherBoss,
	EnderDragon
};

struct WorldMobEntity {
	int id = 0;
	MobType type = MobType::Pig;
	Vec3 pos = Vec3::ZERO; // feet center (x, minY, z)
	Vec3 vel = Vec3::ZERO;
	float yaw = 0.0f;       // MCPE body yaw (deg: 0=+Z, -90=+X, 90=-X, 180=-Z)
	float headYaw = 0.0f;   // MCPE head yaw (deg)
	float headPitch = 0.0f; // MCPE head pitch (deg)
	float walkDist = 0.0f;
	float walkAnimPos = 0.0f;
	float walkSpeedVis = 0.0f;
	float age = 0.0f;
	float attackSwing = 0.0f;
	float wingFlap = 0.0f;
	float wingFlapPhase = 0.0f;
	float wingFlapSpeed = 0.0f;
	float wingFlapping = 1.0f;
	int health = 10;
	int maxHealth = 10;
	float hurtTimer = 0.0f;
	int lastHurt = 0;
	float attackCooldown = 0.0f;
	float aiTimer = 0.0f;
	float lookTimer = 0.0f;
	float lookTargetYaw = 0.0f;
	bool lookingAtPlayer = false;
	float moveDirX = 0.0f;
	float moveDirZ = 0.0f;
	float panicTimer = 0.0f;
	float fuseTimer = 0.0f;
	float burnTimer = 0.0f;
	float stuckTimer = 0.0f;
	Vec3 lastStuckPos = Vec3::ZERO;
	float pathTimer = 0.0f;
	std::vector<Vec3> pathWaypoints;
	size_t pathIndex = 0;
	bool hasTarget = false;
	bool wantsJump = false;
	bool hasActivePath = false;
	float eatTimer = 0.0f;
	float desiredSpeed = 0.0f;
	bool isDying = false;
	float deathTimer = 0.0f;
	float lastHurtByPlayerTimer = 0.0f;
	int lastHurtByLooting = 0;
	bool hasDroppedExperience = false;
	float inLoveTimer = 0.0f;
	float heartParticleTimer = 0.0f;
	float breedProgress = 0.0f;
	float breedCooldown = 0.0f;
	bool isBaby = false;
	float babyTimer = 0.0f;
	float milkCooldown = 0.0f;
	float eggTimer = -1.0f;
	float pigTransformTimer = 0.0f;
	bool isBurning = false;
	int onFireTicks = 0;
	float lavaHurtCooldown = 0.0f;
	bool onGround = false;
	bool inWater = false;
	bool headInWater = false;
	bool wasOnFire = false;
	bool isSheared = false;
	uint8_t woolColor = 0;
	bool isPowered = false;       // Creeper charged (EntityFlags::POWERED = 9)
	bool isSaddled = false;       // Pig / Equine saddled (EntityFlags::SADDLED = 8)
	bool isClimbing = false;      // Spider wall climbing (EntityFlags::WALLCLIMBING = 18)
	bool inLava = false;          // Entity::isInLava()
	int airSupply = 300;          // BreathableComponent totalSupply = 15s (300 ticks)
	float airTickAccum = 0.0f;    // 20Hz accumulator for BreathableComponent::tick
	std::string nameTag;          // e.g. "jeb_" for rainbow Sheep, "Toast" for Rabbit
	float ambientTickAccum = 0.0f;
	int ambientSoundTime = -80;
	float nextStepDist = 1.0f;
	float fallDistance = 0.0f;

	// Fase 3A data-driven AI
	std::vector<std::string> activeGroups;
	Unique<GoalSelector> goalSelector;
	Unique<GoalSelector> targetSelector;
	Unique<PathNavigation> navigation;
	Unique<MobAIContext> aiContext;
	float baseMoveSpeed = 0.25f;
	int attackDamage = 3;
	bool burnsInDaylight = false;
	int hurtByPlayerTicks = 0;
	float angryTimer = 0.0f;
	float aiTickAccum = 0.0f;
	Vec3 spawnOrigin = Vec3::ZERO;
	float targetBodyYaw = 0.0f;
	float targetHeadYaw = 0.0f;
	float targetHeadPitch = 0.0f;

	// Fase 3B fields
	int variant = 0;                 // Horse color (0..6), Ocelot (0..3), Rabbit (0..5), Villager prof (0..4)
	int markVariant = 0;             // Horse markings (0..4)
	int horseArmorTier = 0;          // 0=none, 1=leather, 2=iron, 3=gold, 4=diamond
	uint32_t horseArmorRgb = 0xA06540; // Leather armor tint
	bool isTamed = false;
	bool isSitting = false;
	bool isAngry = false;
	bool isChested = false;
	std::array<ItemInstance, 15> chestSlots; // Donkey/Mule chest inventory (15 slots)
	bool isResting = false;          // Bat hanging on ceiling
	bool isStanding = false;         // PolarBear stomp / Horse rear
	float standingAnim = 0.0f;       // 0..1 (6 ticks)
	bool isWet = false;              // Wolf wet darkening & shake
	bool isShaking = false;
	float shakeAnim = 0.0f;
	bool isBegging = false;          // Wolf head tilt when begging
	float begAnim = 0.0f;
	bool isSittingOnBlock = false;   // Ocelot sitting on chest/bed/lit furnace
	uint8_t collarColor = 14;        // Wolf collar Palette index (default 14 = red)
	float tentacleAngle = 0.0f;      // Squid tentacle opening
	float oldTentacleAngle = 0.0f;
	float xBodyRot = 0.0f;           // Squid pitch
	float zBodyRot = 0.0f;           // Squid roll
	float jumpCompletion = 0.0f;     // Rabbit hop anim (0..1)
	int attackAnimTicks = 0;         // IronGolem 10-tick arm swing
	int offerFlowerTicks = 0;        // IronGolem 400-tick poppy offer
	float jumpStrength = 0.7f;       // Horse jump_strength (0.4..1.0)
	bool riddenByPlayer = false;     // Player riding Pig/Horse/Donkey/Mule/SkeletonHorse/ZombieHorse
	int targetMobId = -1;            // IronGolem / SnowGolem / Wolf target mob ID

	// Internal Fase 3B runtime helpers
	bool isCreatedByPlayer = false;  // Player-built IronGolem stays neutral to player
	int lastHurtByMobId = 0;
	float wolfAngryTimer = 0.0f;
	float buckTimer = 0.0f;
	int horseTameCounter = 0;        // Horse temper (0..100)
	float equineEatAnim = 0.0f;      // 0..1 grazing head-down anim
	bool equineEating = false;
	float equineEatTimer = 0.0f;
	float equineMouthAnim = 0.0f;    // 0..1 mouth open anim
	int equineTailCounter = 0;       // ticks remaining for tail swish
	int equineGallopStepCount = 0;   // step counter for gallop breathe sound
	Vec3 batTargetPos = Vec3::ZERO;
	float batChangeTargetTimer = 0.0f;
	Vec3 squidSwimDir = Vec3(0.0f, -0.2f, 0.0f);
	float squidPhase = 0.0f;
	bool squidInkPending = false;
	float squidFleeTimer = 0.0f;
	float snowHeatTimer = 0.0f;
	float hopTimer = 0.0f;

	// Fase 3C runtime fields
	int slimeSize = 1;
	float squish = 0.0f;
	float oSquish = 0.0f;
	float slimeJumpDelay = 0.5f;
	bool isConverting = false;
	float convertTimer = 0.0f;
	bool hasWeakness = false;
	float slownessTimer = 0.0f;
	int slownessAmplifier = 0;
	float poisonTimer = 0.0f;
	float poisonTickAccum = 0.0f;
	int poisonAmplifier = 0;
	int silverfishWakeFriendsTicks = 0;
	bool isCharging = false;
	float chargeTimer = 0.0f;
	Vec3 ghastTargetPos = Vec3::ZERO;
	float ghastWaypointTimer = 0.0f;
	int blazeBurstLeft = 0;
	float blazeBurstTimer = 0.0f;
	float blazeHeightOffset = 0.5f;
	float blazeHeightTimer = 5.0f;
	float blazeParticleAccum = 0.0f;
	float witchDrinkTimer = 0.0f;
	float witchSwiftnessTimer = 0.0f;
	int witchHeldPotionAux = 0;
	float witchParticleAccum = 0.0f;
	float noActionTime = 0.0f;
	ItemInstance armorSlots[4];
	ItemInstance heldItem;
	bool isLeashed = false;
	bool leashedToPlayer = false;
	BlockPos leashAnchor = BlockPos::ZERO;
	bool igniteForced = false;
	float pigBoostTimer = 0.0f;

	// EnderMan
	BlockID carryBlockId = BlockID::AIR;
	DataID carryBlockData = 0;
	float endermanTeleportTimer = 0.0f;
	float endermanBlockTimer = 0.0f;
	float endermanStareTimer = 0.0f;
	bool endermanPlayedStare = false;
	bool endermanNeedsTeleport = false;

	// Endermite
	int endermiteLifeTicks = 0;

	// Shulker
	uint8_t shulkerColor = 0;
	FacingID shulkerAttachFace = 0;
	BlockPos shulkerAttachPos = BlockPos::ZERO;
	float shulkerPeek = 0.0f;
	float shulkerOldPeek = 0.0f;
	float shulkerTargetPeek = 0.0f;
	float shulkerPeekTimer = 1.5f;
	float shulkerShootTimer = 2.0f;
	bool shulkerNeedsTeleport = false;

	// Guardian / ElderGuardian
	float guardianTailAnim = 0.0f;
	float guardianTailSpeed = 0.05f;
	float guardianSpikesAnim = 1.0f;
	bool guardianMoving = false;
	int guardianAttackTicks = 0;
	int guardianLaserCooldown = 0;
	bool guardianLaserActive = false;
	Vec3 guardianLaserTarget = Vec3::ZERO;
	int guardianLaserTargetMobId = -1;
	bool guardianThornsPending = false;
	float guardianPassiveTimer = 0.0f;
	int elderCurseCooldown = 200;

	// WitherBoss
	int witherInvulnTicks = 0;
	int witherPhase = 1;
	bool witherSummonedSkeletons = false;
	int witherHeadCooldown[3] = { 40, 20, 30 };
	int witherMissedShots[3] = { 0, 0, 0 };
	float witherHeadYaw[2] = { 0.0f, 0.0f };
	float witherHeadPitch[2] = { 0.0f, 0.0f };
	int witherDestroyBlocksTimer = 0;
	int witherRegenTicks = 0;
	int witherDashCooldown = 0;
	int witherDeathTicks = 0;

	// EnderDragon
	int dragonPhase = 0;
	float dragonFlapTime = 0.0f;
	float dragonOldFlapTime = 0.0f;
	int dragonPhaseTicks = 0;
	int dragonSittingDamage = 0;
	int dragonFlameCount = 0;
	int dragonDeathTicks = 0;
	int dragonHealCrystalIdx = -1;
	Vec3 dragonHealCrystalPos = Vec3::ZERO;
	bool dragonHasHealBeam = false;
	int dragonHealTicks = 0;
	float dragonOrbitAngle = 0.0f;
	bool dragonClockwise = true;
	Vec3 dragonTargetPos = Vec3::ZERO;
	Vec3 dragonPosHistory[64];
	float dragonYawHistory[64] = {};
	int dragonHistoryIdx = 0;
	bool dragonHistoryInit = false;

	WorldMobEntity() = default;
	~WorldMobEntity() = default;
	WorldMobEntity(WorldMobEntity&&) noexcept = default;
	WorldMobEntity& operator=(WorldMobEntity&&) noexcept = default;

	bool isHostile() const;
	bool isEquine() const;
	bool isRideable() const;
	bool isImmuneToFallDamage() const;
	float getEquineAgeScale() const;
	float getRideHeight() const;
	float halfWidth() const;
	float height() const;
	AABB getAABB() const;
};

struct WorldArrowEntity {
	Vec3 pos = Vec3::ZERO;
	Vec3 vel = Vec3::ZERO;
	float yaw = 0.0f;
	float pitch = 0.0f;
	float age = 0.0f;
	bool stuck = false;
	int damage = 3;
	bool hasSlowness = false;
	bool onFire = false;
	int shooterMobId = 0;
	MobType shooterType = MobType::Skeleton;
};

class MobManager {
public:
	std::vector<WorldMobEntity> mobs;
	std::vector<WorldArrowEntity> arrows;
	int lastPlayerAttackedMobId = 0;
	int lastMobHurtPlayerId = 0;

	void clear();
	void onPlayerDeath(const std::function<void(const ItemInstance& item, const Vec3& pos)>& onDropItem = nullptr);

	static bool isAnimalFood(MobType type, const ItemInstance& item);

	bool peaceful = false; // Difficulty == Peaceful: no hostile mobs
	int difficulty = 2;    // 0=Peaceful, 1=Easy, 2=Normal, 3=Hard
	bool dragonPreviouslyKilled = false;

	WorldMobEntity* findMobById(int mobId);
	const WorldMobEntity* findMobById(int mobId) const;

	void update(float dt,
	            BlockSource& region,
	            const Vec3& playerEyePos,
	            const AABB& playerBB,
	            float sunFactor,
	            bool isCreative,
	            bool allowCombat,
	            const std::function<void(int dmg, const Vec3& knockDir, EntityDamageCause cause, bool isMobSource)>& onDamagePlayer,
	            const std::function<void(const Vec3& pos, float radius)>& onExplosion,
	            const std::function<void(const ItemInstance& item, const Vec3& pos)>& onDropItem,
	            const ItemInstance* playerHeld = nullptr,
	            const std::function<void(const Vec3& pos, float hw, float h)>& onDeathPoof = nullptr,
	            const std::function<void(const Vec3& pos, float hw, float h, int count)>& onHearts = nullptr,
	            const std::function<void(const Vec3& pos, const Vec3& dir)>& onThrowSnowball = nullptr,
	            int riddenMobId = 0,
	            float riderForward = 0.0f,
	            float riderStrafe = 0.0f,
	            float riderYawDeg = 0.0f,
	            float riderJumpScale = 0.0f,
	            const std::function<void(const Vec3& pos, float hw, float h)>& onSmoke = nullptr,
	            const std::function<void(int mobEffectId, int durationTicks, int amplifier)>& onApplyPlayerEffect = nullptr,
	            const std::function<void(const Vec3& pos, const Vec3& dir, bool isLarge)>& onThrowFireball = nullptr,
	            const std::function<void(const Vec3& pos, const Vec3& dir, int auxValue)>& onThrowPotion = nullptr,
	            const std::function<void(const Vec3& pos, int particleKind)>& onSpawnMobParticle = nullptr,
	            const Vec3& playerLookDir = Vec3(0.0f, 0.0f, 1.0f),
	            bool playerHasPumpkinHelmet = false,
	            const std::function<void(const Vec3& pos, int initialAxis, bool targetsPlayer, const Vec3& targetPos, int targetMobId)>& onShootShulkerBullet = nullptr,
	            const std::function<void()>& onElderCurse = nullptr,
	            const std::vector<Vec3>* endCrystalPositions = nullptr,
	            const std::function<void(const Vec3& pos, const Vec3& dir, bool isDangerous)>& onShootWitherSkull = nullptr,
	            const std::function<void(const Vec3& pos, const Vec3& dir)>& onShootDragonFireball = nullptr,
	            const std::function<void(const Vec3& pos, float radius, float durationSec)>& onSpawnDragonBreath = nullptr,
	            const std::function<void(const Vec3& pos)>& onDragonKilled = nullptr,
	            const std::function<void(int fireTicks)>& onIgnitePlayer = nullptr);

	bool tryDodgeProjectile(int index, BlockSource& region);

	bool damageDragonPart(int index,
	                      int damage,
	                      const Vec3& hitPos,
	                      const std::function<void(const ItemInstance& item, const Vec3& pos)>& onDropItem,
	                      bool byPlayer = true);

	void onCrystalExploded(const Vec3& crystalPos,
	                       const std::function<void(const ItemInstance& item, const Vec3& pos)>& onDropItem);

	bool getActiveBossInfo(const Vec3& playerPos, std::string& outName, float& outFrac) const;
	bool hasActiveWither(const Vec3& playerPos, float maxDist = 128.0f) const;

	int raycastMob(const Vec3& rayOrigin, const Vec3& rayDir, float maxDist, float& outDist, int ignoreMobId = 0) const;

	bool damageMob(int index,
	               int damage,
	               const Vec3& knockDir,
	               const std::function<void(const ItemInstance& item, const Vec3& pos)>& onDropItem,
	               int kbBonus = 0,
	               float attackerYawDeg = 0.0f,
	               bool byPlayer = true,
	               int attackerMobId = 0,
	               bool isMelee = false,
	               int lootingLevel = 0,
	               bool isMagic = false);

	void onLightningStrike(const Vec3& strikePos, float radius = 3.5f);

	static float calcExplosionSeenPercent(BlockSource& region, const Vec3& expPos, const AABB& targetBB);

	void applyExplosionDamage(const Vec3& expPos,
	                          float radius,
	                          float srcRadius,
	                          BlockSource& region,
	                          const std::function<void(const ItemInstance& item, const Vec3& pos)>& onDropItem,
	                          int ignoreMobIndex = -1,
	                          bool isChargedCreeper = false);

	bool shearSheep(int index,
	                const std::function<void(const ItemInstance& item, const Vec3& pos)>& onDropItem);

	bool feedAnimal(int index,
	                const ItemInstance& held,
	                const std::function<void(const Vec3& pos, float hw, float h, int count)>& onHearts);

	bool milkCow(int index);
	bool dyeSheep(int index, int woolColor);
	bool interactWithMob(int index,
	                     const ItemInstance& held,
	                     bool isCreative,
	                     const std::function<void(const ItemInstance& item, const Vec3& pos)>& onDropItem,
	                     const std::function<void(const Vec3& pos, float hw, float h, int count)>& onHearts,
	                     const std::function<void(const Vec3& pos, float hw, float h)>& onSmoke,
	                     bool& outConsumedOne,
	                     ItemInstance* outReplacementItem,
	                     bool& outShouldMount);
	void removePigZombiesNear(const BlockPos& pos, float radius);

	bool spawnMobAt(MobType type, float x, float y, float z, bool isBaby = false, bool createdByPlayer = false);
	// LevelDB persistence (Tag::Entity 0x32, id = 1000)
	static bool saveMobTag(const WorldMobEntity& m, CompoundTag& tag);
	bool loadMobTag(const CompoundTag& tag);

	void render(BlockSource& region,
	            const glm::mat4& projection,
	            const glm::mat4& view,
	            float sunFactor,
	            const Vec3& playerEyePos = Vec3::ZERO) const;

	void renderGuardianBeams(const glm::mat4& projection,
	                         const glm::mat4& view) const;

	static void drawCrystalBeam(const Vec3& start, const Vec3& end, float ageSeconds);
	void renderDragonHealBeams(const glm::mat4& projection,
	                           const glm::mat4& view,
	                           const std::vector<Vec3>& crystalCenters = {},
	                           const std::vector<std::pair<Vec3, Vec3>>& extraCrystalBeams = {},
	                           float extraBeamAgeSeconds = 0.0f) const;

	void renderLeashes(BlockSource& region,
	                   const glm::mat4& projection,
	                   const glm::mat4& view,
	                   const Vec3& playerLeashAnchor,
	                   float sunFactor) const;

	static void renderElytra(bool sneaking, bool gliding, const Vec3& vel, float walkAge, float light, bool enchanted, const std::string& capeTexturePath = "");
	static void renderEnchantGlintOverlay(const std::function<void()>& drawPass, float ageTicks);

	int hitchLeashesToFence(const BlockPos& fencePos);
	bool releaseLeashesAtFence(const BlockPos& fencePos, const std::function<void(const ItemInstance&, const Vec3&)>& onDropItem);
	bool hasLeashedToPlayer() const;
	bool hasLeashAtFence(const BlockPos& fencePos) const;

	static bool canBeAffectedByPotion(MobType type, int mobEffectId);
	static bool sAnimateTextures;

private:
	int mNextId = 1;
	float mSpawnTimer = 1.0f;

	void initializeMobAI(WorldMobEntity& mob, const BlockSource* region = nullptr, const Vec3* posHint = nullptr);
	void trySpawnMobs(BlockSource& region, const Vec3& playerPos, float sunFactor);
	void spawnDropsForMob(const WorldMobEntity& mob,
	                      const std::function<void(const ItemInstance& item, const Vec3& pos)>& onDropItem) const;
};
