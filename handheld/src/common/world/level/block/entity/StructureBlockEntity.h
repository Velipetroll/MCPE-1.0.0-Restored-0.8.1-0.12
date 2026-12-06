/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/level/block/entity/BlockEntity.h"
#include <string>

class StructureBlockEntity : public BlockEntity {
public:
	static constexpr const char* STRUCTURE_ASSET_FILE_PREFIX = "structures/";
	static constexpr const char* STRUCTURE_FILE_POSTFIX = ".nbt";

	enum StructureBlockType {
		DATA = 0,
		SAVE = 1,
		LOAD = 2,
		CORNER = 3
	};

	explicit StructureBlockEntity(const BlockPos& pos);

	void load(const CompoundTag& tag) override;
	bool save(CompoundTag& tag) override;

	void setPowered(BlockSource& region, const BlockPos& pos, bool powered);
	bool isPowered() const { return mIsPowered; }

	StructureBlockType getStructureBlockType() const { return mStructureType; }
	void setStructureBlockType(StructureBlockType type);

	const std::string& getStructureName() const { return mStructureName; }
	void setStructureName(const std::string& name);

	const BlockPos& getStructureSize() const { return mStructureSize; }
	void setStructureSize(const BlockPos& size);

	const BlockPos& getStructureOffset() const { return mStructureOffset; }
	void setStructureOffset(const BlockPos& offset);

	bool getShowBoundingBox() const { return mShowBoundingBox; }
	void setShowBoundingBox(bool show);

private:
	StructureBlockType mStructureType = StructureBlockType::DATA;
	BlockPos mStructureOffset = BlockPos(0, 1, 0);
	BlockPos mStructureSize = BlockPos(5, 5, 5);
	std::string mStructureName;
	std::string mMetadata;
	bool mIgnoreEntities = false;
	bool mShowAir = false;
	float mIntegrity = 100.0f;
	int mMirror = 0;
	int mRotation = 0;
	int64_t mSeed = 0;
	bool mShowBoundingBox = true;
	bool mIsPowered = false;
};
