/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#pragma once

enum class ArmorSlot : int {
	Head = 0,
	Torso = 1,
	Legs = 2,
	Feet = 3,
	_count = 4
};

enum class MinecartType : int {
	Rideable = 0,
	Chest = 1,
	Furnace = 2,
	TNT = 3,
	Hopper = 4
};

namespace EnchantSlot {
	static constexpr int NONE          = 0x0000;
	static constexpr int ArmorHead     = 0x0001;
	static constexpr int ArmorTorso    = 0x0002;
	static constexpr int ArmorLegs     = 0x0004;
	static constexpr int ArmorFeet     = 0x0008;
	static constexpr int Sword         = 0x0010;
	static constexpr int Bow           = 0x0020;
	static constexpr int Hoe           = 0x0040;
	static constexpr int Shears        = 0x0080;
	static constexpr int FlintAndSteel = 0x0100;
	static constexpr int Axe           = 0x0200;
	static constexpr int Pickaxe       = 0x0400;
	static constexpr int Shovel        = 0x0800;
	static constexpr int FishingRod    = 0x1000;
	static constexpr int CarrotStick   = 0x2000;
	static constexpr int Elytra        = 0x4000;
	static constexpr int All           = 0x7FFF;
}
