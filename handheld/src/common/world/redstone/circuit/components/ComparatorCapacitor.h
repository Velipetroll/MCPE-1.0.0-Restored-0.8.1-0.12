/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

#include "world/redstone/circuit/components/CapacitorComponent.h"

class ComparatorCapacitor : public CapacitorComponent {
public:
	static constexpr uint64_t TYPE_ID = 0x4D434352ULL; // 'RCCM'

	enum class Mode {
		COMPARE_MODE = 0,
		SUBTRACT_MODE = 1
	};

	ComparatorCapacitor() = default;

	uint64_t getBaseType() const override { return CapacitorComponent::TYPE_ID; }
	uint64_t getInstanceType() const override { return TYPE_ID; }

	FacingID getPoweroutDirection() const override;

	void setMode(Mode mode) { mMode = mode; }
	bool isSubtractMode() const { return mMode == Mode::SUBTRACT_MODE; }
	int getOldStrength() const { return mOldStrength; }
	void setCachedStrength(int strength) { mStrength = mOldStrength = strength; }

	void setAnalogStrength(int strength, FacingID dir);
	void clearAnalogStrength(FacingID dir);
	int GetRearStrength() const { return mRearStrength; }
	int GetSideStrength() const { return mSideStrengths; }

	void removeSource(const BlockPos& posSource, const BaseCircuitComponent* pComponent) override;
	bool allowConnection(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, bool& bDirectlyPowered) override;
	bool addSource(CircuitSceneGraph& graph, const CircuitTrackingInfo& info, int& dampening, bool& bDirectlyPowered) override;
	void cacheValues(CircuitSystem& system, const BlockPos& pos) override;
	bool evaluate(CircuitSystem& system, const BlockPos& pos) override;

private:
	int mRearAnalogStrength = -1;
	int mSideAnalogStrengthRight = -1;
	int mSideAnalogStrengthLeft = -1;
	int mOldStrength = 0;
	Mode mMode = Mode::COMPARE_MODE;
	int mRearStrength = 0;
	int mSideStrengths = 0;
	CircuitComponentList mSideComponents;
};
