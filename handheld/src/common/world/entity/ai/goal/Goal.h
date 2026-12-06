/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

class Goal {
public:
	static constexpr int MOVE_CONTROL = 0x1;
	static constexpr int LOOK_CONTROL = 0x2;
	static constexpr int JUMP_CONTROL = 0x4;

	virtual ~Goal() = default;

	virtual bool canUse() = 0;
	virtual bool canContinueToUse() { return canUse(); }
	virtual bool canInterrupt() { return true; }
	virtual void start() {}
	virtual void stop() {}
	virtual void tick() {}
	virtual bool isTargetGoal() const { return false; }

	int getRequiredControlFlags() const { return mRequiredControlFlags; }
	void setRequiredControlFlags(int flags) { mRequiredControlFlags = flags; }

private:
	int mRequiredControlFlags = 0;
};
