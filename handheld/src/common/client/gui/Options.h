#pragma once

#include <string>

class Options {
public:
	enum class UIMode : int {
		PC = 0,
		Classic081 = 1,
		Bedrock1021 = 2
	};

	// Exact enum values from MCPE 1.0.2.1 Options::getUIProfile() (01154755)
	enum class UIProfile1021 : int {
		Classic = 0,
		Pocket = 1
	};

	enum class Option {
		MUSIC,
		SOUND,
		SENSITIVITY,
		INVERT_MOUSE,
		RENDER_DISTANCE,
		VIEW_BOBBING,
		FANCY_GRAPHICS,
		GUI_SCALE,
		DIFFICULTY,
		HIDE_GUI,
		THIRD_PERSON,
		USE_TOUCH_UI,
		UI_STYLE,
		UI_PROFILE_1021,
		SERVER_VISIBLE,
		LEFT_HANDED,
		USE_TOUCH_JOYPAD,
		PIXELS_PER_MILLIMETER,
		DESTROY_VIBRATION,
		FANCY_SKIES,
		ANIMATE_TEXTURES,
		SHOW_FPS,
		FPS_LIMIT,
		GREEDY_MESHING
	};

	float musicVolume = 1.0f;
	float soundVolume = 1.0f;
	float sensitivity = 0.5f;
	bool invertMouse = false;
	int renderDistance = 2;
	bool viewBobbing = true;
	bool fancyGraphics = true;
	int guiScale = 2;
	int difficulty = 2;
	bool hideGUI = false;
	int thirdPerson = 0; // 0 = First Person, 1 = Third Person Back, 2 = Third Person Front
	bool useTouchUI = false;
	UIMode uiMode = UIMode::PC;
	UIProfile1021 uiProfile1021 = UIProfile1021::Pocket;
	std::string language = "en_US";
	std::string username = "Steve";
	std::string selectedSkinTexture = "skinpacks/Base/steve.png";
	std::string selectedSkinName = "Steve";
	bool selectedSkinSlim = false;
	std::string selectedCapeTexture;
	std::string selectedCapeName;
	std::string customCapePath;
	bool serverVisible = true;
	bool leftHanded = false;
	bool useTouchJoypad = false;
	float dpadSize = 0.5f;
	bool destroyVibration = true;
	bool fancySkies = true;
	bool animateTextures = true;
	bool showFps = false;
	int fpsLimit = 0; // 0=VSync, 1=30, 2=60, 3=120, 4=240, 5=Unlimited
	bool greedyMeshing = true;

	// MCPE 1.0.2.1 Settings & Android APK feature parity options
	bool allowCellularData = false;
	bool advancedVideoOptions = false;
	int msaaLevel = 0; // 0=1, 1=2, 2=4, 3=8, 4=16
	bool texelAA = false;
	bool limitWorldSize = false;
	bool chatTextToSpeech = false;
	bool autoJump = true;
	bool swapJumpAndSneak = false;
	bool controllerInvertY = false;
	bool controllerAutoJump = true;
	bool controllerVibration = true;
	bool xboxLiveVisible = true;
	bool hideRealmsTrial = false;
	std::string customSkinPath;
	bool customSkinSlim = false;

	int getPlayerViewPerspective() const { return (thirdPerson < 0) ? 0 : (thirdPerson > 2 ? 2 : thirdPerson); }
	void setPlayerViewPerspective(int mode) { thirdPerson = (mode < 0) ? 0 : (mode > 2 ? 2 : mode); }
	void cyclePlayerViewPerspective() { thirdPerson = (getPlayerViewPerspective() + 1) % 3; }

	bool isPcUI() const { return uiMode == UIMode::PC; }
	bool isClassic081UI() const { return uiMode == UIMode::Classic081; }
	bool isBedrock1021UI() const { return uiMode == UIMode::Bedrock1021; }
	bool is1021PocketProfile() const { return uiMode == UIMode::Bedrock1021 && uiProfile1021 == UIProfile1021::Pocket; }
	bool is1021ClassicProfile() const { return uiMode == UIMode::Bedrock1021 && uiProfile1021 == UIProfile1021::Classic; }
	int getUIProfile() const { return static_cast<int>(uiProfile1021); }
	void setUIMode(UIMode mode) {
		uiMode = mode;
		useTouchUI = (uiMode == UIMode::Classic081);
	}
	void setUIProfile1021(UIProfile1021 profile) {
		uiProfile1021 = profile;
	}
	int getUIStylePresetIndex() const {
		if (uiMode == UIMode::PC) return 0;
		if (uiMode == UIMode::Classic081) return 1;
		return (uiProfile1021 == UIProfile1021::Classic) ? 3 : 2;
	}
	static const char* getUIStylePresetName(int idx) {
		switch (idx) {
		case 0: return "PC";
		case 1: return "0.8.1";
		case 2: return "1.0.2.1 Pocket";
		default: return "1.0.2.1 Classic";
		}
	}
	void setUIStylePresetIndex(int idx) {
		if (idx <= 0) {
			setUIMode(UIMode::PC);
		} else if (idx == 1) {
			setUIMode(UIMode::Classic081);
		} else if (idx == 2) {
			setUIMode(UIMode::Bedrock1021);
			uiProfile1021 = UIProfile1021::Pocket;
		} else {
			setUIMode(UIMode::Bedrock1021);
			uiProfile1021 = UIProfile1021::Classic;
		}
	}

	float getProgressValue(Option opt) const;
	void set(Option opt, float value);

	int getIntValue(Option opt) const;
	void set(Option opt, int value);

	bool getBooleanValue(Option opt) const;
	void toggle(Option opt);

	std::string getMessage(Option opt) const;

	static std::string getExecutableDir();
	static std::string getDefaultPath();
	static std::string getCustomSkinsDir();

	std::string serialize() const;
	void load(const std::string& path);
	void save(const std::string& path) const;
};
