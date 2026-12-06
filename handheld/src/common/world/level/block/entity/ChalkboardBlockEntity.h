/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"
#include <string>
#include <vector>

enum class ChalkboardSize : uint8_t {
	OnebyOne = 0,
	TwobyOne = 1,
	ThreebyTwo = 2
};

class ChalkboardBlockEntity : public BlockEntity {
public:
	using ChalkboardSize = ::ChalkboardSize;

	explicit ChalkboardBlockEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;

	ChalkboardSize getChalkboardSize() const { return mSize; }
	void setChalkboardSize(ChalkboardSize size);

	bool isOnGround() const { return mOnGround; }
	void setOnGround(bool onGround);

	bool isBaseChalkboard() const { return mBasePos == mPosition; }
	const BlockPos& getBasePos() const { return mBasePos; }
	void setBasePos(const BlockPos& basePos);

	ChalkboardBlockEntity* getBaseChalkboard(BlockSource& region);

	const std::string& getText() const { return mText; }
	void setText(const std::string& text);

	int getRotation(BlockSource& region) const;

	static std::vector<BlockPos> calculateAllBlocks(const BlockPos& basePos, ChalkboardSize size, int dir);

private:
	BlockPos mBasePos;
	std::string mText;
	ChalkboardSize mSize = ChalkboardSize::OnebyOne;
	bool mOnGround = false;
};
