/********************************************************
*  (c) Mojang.    All rights reserved.                  *
*  (c) Microsoft. All rights reserved.                  *
*********************************************************/
#pragma once

#include "world/entity/Entity.h"
#include <functional>

class BlockSource;
class CompoundTag;
class Player;

class ExperienceOrb : public Entity {
public:
	static constexpr int LIFETIME = 6000;

	using SpawnOrbCallback = std::function<void(BlockSource&, const Vec3&, int, Player*)>;
	using SoundCallback = std::function<void(const Vec3&, float, float)>;

	static void setSpawnOrbCallback(SpawnOrbCallback cb);
	static void setPickupSoundCallback(SoundCallback cb);
	static void setFizzSoundCallback(SoundCallback cb);

	explicit ExperienceOrb(Level& level);
	ExperienceOrb(Level& level, BlockSource& region, const Vec3& pos, int value, Player* targetPlayer = nullptr);
	~ExperienceOrb() override = default;

	EntityType getEntityTypeId() const override;
	float getShadowRadius() const;

	void setValue(int value);
	int getValue() const;
	int getIconIndex() const;

	static int truncateExperienceAmount(int amount);
	static void spawnOrbs(BlockSource& region, const Vec3& pos, int amount, Player* player = nullptr);
	static void spawnOrbs(BlockSource& region, const Vec3& pos, int minAmount, int maxAmount, Player* player = nullptr);

	void normalTick() override;
	void tickWithTarget(Player* candidatePlayer);
	void playerTouch(Player& player) override;

	bool isInvulnerableTo(const EntityDamageSource& source) const override;
	bool _hurt(const EntityDamageSource& source, int damage, bool knock, bool ignite) override;

	void addAdditionalSaveData(CompoundTag& tag);
	void readAdditionalSaveData(const CompoundTag& tag);

	int getAge() const { return mAge; }

private:
	void _pushOutOfBlocks(const Vec3& vec);
	void _moveWithCollision(const Vec3& delta);

	int mValue = 0;
	EntityUniqueID mTargetPlayerID;
	int mLastTargetCheckTime = 0;
	int mAge = 0;
	int mHealth = 5;
};
