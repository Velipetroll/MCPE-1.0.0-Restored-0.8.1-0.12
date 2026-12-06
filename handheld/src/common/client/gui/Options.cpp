#include "Options.h"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#if defined(__linux__)
#include <unistd.h>
#endif

std::string Options::getExecutableDir() {
	static std::string sDir;
	if (!sDir.empty()) return sDir;
	namespace fs = std::filesystem;
	std::error_code ec;
#if defined(__linux__)
	char buf[4096];
	ssize_t len = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1);
	if (len > 0) {
		buf[len] = '\0';
		fs::path exePath(buf);
		if (exePath.has_parent_path()) {
			sDir = exePath.parent_path().string();
			return sDir;
		}
	}
#endif
	sDir = fs::current_path(ec).string();
	if (sDir.empty()) sDir = ".";
	return sDir;
}

std::string Options::getDefaultPath() {
	namespace fs = std::filesystem;
	return (fs::path(getExecutableDir()) / "options.txt").string();
}

std::string Options::getCustomSkinsDir() {
	namespace fs = std::filesystem;
	return (fs::path(getExecutableDir()) / "skins").string();
}

float Options::getProgressValue(Option opt) const {
	switch (opt) {
	case Option::MUSIC: return musicVolume;
	case Option::SOUND: return soundVolume;
	case Option::SENSITIVITY: return sensitivity;
	case Option::PIXELS_PER_MILLIMETER: return dpadSize;
	default: return 0.0f;
	}
}

void Options::set(Option opt, float value) {
	value = std::max(0.0f, std::min(1.0f, value));
	switch (opt) {
	case Option::MUSIC: musicVolume = value; break;
	case Option::SOUND: soundVolume = value; break;
	case Option::SENSITIVITY: sensitivity = value; break;
	case Option::PIXELS_PER_MILLIMETER: dpadSize = value; break;
	default: break;
	}
}

int Options::getIntValue(Option opt) const {
	switch (opt) {
	case Option::RENDER_DISTANCE: return renderDistance;
	case Option::GUI_SCALE: return guiScale;
	case Option::DIFFICULTY: return difficulty;
	case Option::THIRD_PERSON: return getPlayerViewPerspective();
	case Option::FPS_LIMIT: return fpsLimit;
	case Option::UI_STYLE: return getUIStylePresetIndex();
	case Option::UI_PROFILE_1021: return static_cast<int>(uiProfile1021);
	default: return 0;
	}
}

void Options::set(Option opt, int value) {
	switch (opt) {
	case Option::RENDER_DISTANCE: renderDistance = std::max(0, std::min(3, value)); break;
	case Option::GUI_SCALE: guiScale = std::max(1, std::min(4, value)); break;
	case Option::DIFFICULTY: difficulty = std::max(0, std::min(3, value)); break;
	case Option::THIRD_PERSON: setPlayerViewPerspective(value); break;
	case Option::FPS_LIMIT: fpsLimit = std::max(0, std::min(5, value)); break;
	case Option::UI_STYLE: setUIStylePresetIndex(std::max(0, std::min(3, value))); break;
	case Option::UI_PROFILE_1021: setUIProfile1021(value == 0 ? UIProfile1021::Classic : UIProfile1021::Pocket); break;
	default: break;
	}
}

bool Options::getBooleanValue(Option opt) const {
	switch (opt) {
	case Option::INVERT_MOUSE: return invertMouse;
	case Option::VIEW_BOBBING: return viewBobbing;
	case Option::FANCY_GRAPHICS: return fancyGraphics;
	case Option::HIDE_GUI: return hideGUI;
	case Option::THIRD_PERSON: return getPlayerViewPerspective() != 0;
	case Option::USE_TOUCH_UI: return useTouchUI;
	case Option::SERVER_VISIBLE: return serverVisible;
	case Option::LEFT_HANDED: return leftHanded;
	case Option::USE_TOUCH_JOYPAD: return useTouchJoypad;
	case Option::DESTROY_VIBRATION: return destroyVibration;
	case Option::FANCY_SKIES: return fancySkies;
	case Option::ANIMATE_TEXTURES: return animateTextures;
	case Option::SHOW_FPS: return showFps;
	case Option::GREEDY_MESHING: return greedyMeshing;
	default: return false;
	}
}

void Options::toggle(Option opt) {
	switch (opt) {
	case Option::INVERT_MOUSE: invertMouse = !invertMouse; break;
	case Option::VIEW_BOBBING: viewBobbing = !viewBobbing; break;
	case Option::FANCY_GRAPHICS: fancyGraphics = !fancyGraphics; break;
	case Option::HIDE_GUI: hideGUI = !hideGUI; break;
	case Option::THIRD_PERSON: cyclePlayerViewPerspective(); break;
	case Option::USE_TOUCH_UI: setUIMode(useTouchUI ? UIMode::PC : UIMode::Classic081); break;
	case Option::UI_STYLE: setUIStylePresetIndex((getUIStylePresetIndex() + 1) % 4); break;
	case Option::SERVER_VISIBLE: serverVisible = !serverVisible; break;
	case Option::LEFT_HANDED: leftHanded = !leftHanded; break;
	case Option::USE_TOUCH_JOYPAD: useTouchJoypad = !useTouchJoypad; break;
	case Option::DESTROY_VIBRATION: destroyVibration = !destroyVibration; break;
	case Option::FANCY_SKIES: fancySkies = !fancySkies; break;
	case Option::ANIMATE_TEXTURES: animateTextures = !animateTextures; break;
	case Option::SHOW_FPS: showFps = !showFps; break;
	case Option::GREEDY_MESHING: greedyMeshing = !greedyMeshing; break;
	default: break;
	}
}

std::string Options::getMessage(Option opt) const {
	std::ostringstream ss;
	switch (opt) {
	case Option::MUSIC:
		ss << "Music: " << (int)(musicVolume * 100.0f) << "%";
		return ss.str();
	case Option::SOUND:
		ss << "Sound: " << (int)(soundVolume * 100.0f) << "%";
		return ss.str();
	case Option::SENSITIVITY:
		ss << "Sensitivity: " << (int)(sensitivity * 100.0f) << "%";
		return ss.str();
	case Option::INVERT_MOUSE:
		return std::string("Invert Mouse: ") + (invertMouse ? "ON" : "OFF");
	case Option::VIEW_BOBBING:
		return std::string("View Bobbing: ") + (viewBobbing ? "ON" : "OFF");
	case Option::FANCY_GRAPHICS:
		return std::string("Fancy Graphics: ") + (fancyGraphics ? "ON" : "OFF");
	case Option::RENDER_DISTANCE: {
		static const char* names[] = { "Tiny", "Short", "Normal", "Far" };
		int idx = std::max(0, std::min(3, renderDistance));
		return std::string("Render Distance: ") + names[idx];
	}
	case Option::GUI_SCALE:
		ss << "GUI Scale: " << guiScale << "x";
		return ss.str();
	case Option::DIFFICULTY: {
		static const char* names[] = { "Peaceful", "Easy", "Normal", "Hard" };
		int idx = std::max(0, std::min(3, difficulty));
		return std::string("Difficulty: ") + names[idx];
	}
	case Option::HIDE_GUI:
		return std::string("Hide GUI: ") + (hideGUI ? "ON" : "OFF");
	case Option::THIRD_PERSON: {
		int p = getPlayerViewPerspective();
		if (p == 1) return "Third Person: Back";
		if (p == 2) return "Third Person: Front";
		return "Third Person: OFF";
	}
	case Option::USE_TOUCH_UI:
		return std::string("UI Style: ") + (useTouchUI ? "0.8.1" : "PC");
	case Option::UI_STYLE: {
		if (uiMode == UIMode::PC) return "UI Style: PC";
		if (uiMode == UIMode::Classic081) return "UI Style: 0.8.1";
		return uiProfile1021 == UIProfile1021::Classic ? "UI Style: 1.0.2.1 Classic" : "UI Style: 1.0.2.1 Pocket";
	}
	case Option::UI_PROFILE_1021:
		return std::string("UI Profile: ") + (uiProfile1021 == UIProfile1021::Classic ? "Classic" : "Pocket");
	case Option::SERVER_VISIBLE:
		return std::string("Local Server Multiplayer: ") + (serverVisible ? "ON" : "OFF");
	case Option::LEFT_HANDED:
		return std::string("Lefty: ") + (leftHanded ? "ON" : "OFF");
	case Option::USE_TOUCH_JOYPAD:
		return std::string("Use Touch Joypad: ") + (useTouchJoypad ? "ON" : "OFF");
	case Option::PIXELS_PER_MILLIMETER:
		ss << "D-Pad Size: " << (int)(dpadSize * 100.0f) << "%";
		return ss.str();
	case Option::DESTROY_VIBRATION:
		return std::string("Feedback: ") + (destroyVibration ? "ON" : "OFF");
	case Option::FANCY_SKIES:
		return std::string("Beautiful Skies: ") + (fancySkies ? "ON" : "OFF");
	case Option::ANIMATE_TEXTURES:
		return std::string("Animated Water: ") + (animateTextures ? "ON" : "OFF");
	case Option::SHOW_FPS:
		return std::string("Show FPS: ") + (showFps ? "ON" : "OFF");
	case Option::FPS_LIMIT: {
		static const char* names[] = { "VSync", "30", "60", "120", "240", "Unlimited" };
		int idx = std::max(0, std::min(5, fpsLimit));
		return std::string("Max FPS: ") + names[idx];
	}
	case Option::GREEDY_MESHING:
		return std::string("Greedy Meshing: ") + (greedyMeshing ? "ON" : "OFF");
	}
	return "";
}

std::string Options::serialize() const {
	std::ostringstream o;
	o << "music=" << musicVolume << "\nsound=" << soundVolume << "\nsensitivity=" << sensitivity
	  << "\ninvertMouse=" << invertMouse << "\nrenderDistance=" << renderDistance
	  << "\nviewBobbing=" << viewBobbing << "\nfancyGraphics=" << fancyGraphics
	  << "\nguiScale=" << guiScale << "\ndifficulty=" << difficulty << "\nhideGUI=" << hideGUI
	  << "\nthirdPerson=" << thirdPerson << "\nuseTouchUI=" << useTouchUI
	  << "\nuiStyle=" << static_cast<int>(uiMode)
	  << "\ngfx_ui_profile=" << static_cast<int>(uiProfile1021)
	  << "\nlanguage=" << language
	  << "\nusername=" << username
	  << "\nselectedSkinTexture=" << selectedSkinTexture
	  << "\nselectedSkinName=" << selectedSkinName
	  << "\nselectedSkinSlim=" << selectedSkinSlim
	  << "\nselectedCapeTexture=" << selectedCapeTexture
	  << "\nselectedCapeName=" << selectedCapeName
	  << "\ncustomCapePath=" << customCapePath
	  << "\nserverVisible=" << serverVisible << "\nleftHanded=" << leftHanded
	  << "\nuseTouchJoypad=" << useTouchJoypad << "\ndpadSize=" << dpadSize
	  << "\ndestroyVibration=" << destroyVibration << "\nfancySkies=" << fancySkies
	  << "\nanimateTextures=" << animateTextures << "\nshowFps=" << showFps
	  << "\nfpsLimit=" << fpsLimit << "\ngreedyMeshing=" << greedyMeshing
	  << "\nallowCellularData=" << allowCellularData
	  << "\nadvancedVideoOptions=" << advancedVideoOptions
	  << "\nmsaaLevel=" << msaaLevel
	  << "\ntexelAA=" << texelAA
	  << "\nlimitWorldSize=" << limitWorldSize
	  << "\nchatTextToSpeech=" << chatTextToSpeech
	  << "\nautoJump=" << autoJump
	  << "\nswapJumpAndSneak=" << swapJumpAndSneak
	  << "\ncontrollerInvertY=" << controllerInvertY
	  << "\ncontrollerAutoJump=" << controllerAutoJump
	  << "\ncontrollerVibration=" << controllerVibration
	  << "\nxboxLiveVisible=" << xboxLiveVisible
	  << "\nhideRealmsTrial=" << hideRealmsTrial
	  << "\ncustomSkinPath=" << customSkinPath
	  << "\ncustomSkinSlim=" << customSkinSlim << "\n";
	return o.str();
}

void Options::save(const std::string& path) const {
	namespace fs = std::filesystem;
	std::string target = (path.empty() || path == "options.txt") ? getDefaultPath() : path;
	std::string tmpPath = target + ".tmp";
	{
		std::ofstream f(tmpPath, std::ios::trunc | std::ios::binary);
		if (!f) {
			std::ofstream direct(target, std::ios::trunc | std::ios::binary);
			if (direct) direct << serialize();
			return;
		}
		f << serialize();
		f.flush();
	}
	std::error_code ec;
	fs::rename(tmpPath, target, ec);
	if (ec) {
		std::ofstream direct(target, std::ios::trunc | std::ios::binary);
		if (direct) direct << serialize();
		fs::remove(tmpPath, ec);
	}
}

void Options::load(const std::string& path) {
	namespace fs = std::filesystem;
	std::string target = (path.empty() || path == "options.txt") ? getDefaultPath() : path;
	std::error_code ec;
	if ((path.empty() || path == "options.txt") && !fs::is_regular_file(target, ec) && fs::is_regular_file("options.txt", ec)) {
		target = "options.txt";
	}
	std::ifstream f(target);
	if (!f) return;
	bool hasUiStyle = false;
	bool legacyUseTouchUI = useTouchUI;
	std::string line;
	while (std::getline(f, line)) {
		if (!line.empty() && line.back() == '\r') line.pop_back();
		size_t eq = line.find('=');
		if (eq == std::string::npos) continue;
		std::string k = line.substr(0, eq), v = line.substr(eq + 1);
		try {
			if (k == "music") musicVolume = std::stof(v);
			else if (k == "sound") soundVolume = std::stof(v);
			else if (k == "sensitivity") sensitivity = std::stof(v);
			else if (k == "invertMouse") invertMouse = std::stoi(v) != 0;
			else if (k == "renderDistance") renderDistance = std::max(0, std::min(3, std::stoi(v)));
			else if (k == "viewBobbing") viewBobbing = std::stoi(v) != 0;
			else if (k == "fancyGraphics") fancyGraphics = std::stoi(v) != 0;
			else if (k == "guiScale") guiScale = std::max(1, std::min(4, std::stoi(v)));
			else if (k == "difficulty") difficulty = std::max(0, std::min(3, std::stoi(v)));
			else if (k == "hideGUI") hideGUI = std::stoi(v) != 0;
			else if (k == "thirdPerson" || k == "gfx_thirdperson") setPlayerViewPerspective(std::stoi(v));
			else if (k == "useTouchUI") legacyUseTouchUI = std::stoi(v) != 0;
			else if (k == "uiStyle") {
				uiMode = static_cast<UIMode>(std::max(0, std::min(2, std::stoi(v))));
				hasUiStyle = true;
			}
			else if (k == "gfx_ui_profile") {
				uiProfile1021 = (std::stoi(v) == 0) ? UIProfile1021::Classic : UIProfile1021::Pocket;
			}
			else if (k == "language" && !v.empty()) language = v;
			else if (k == "username") username = v;
			else if (k == "selectedSkinTexture" && !v.empty()) selectedSkinTexture = v;
			else if (k == "selectedSkinName" && !v.empty()) selectedSkinName = v;
			else if (k == "selectedSkinSlim") selectedSkinSlim = std::stoi(v) != 0;
			else if (k == "selectedCapeTexture") selectedCapeTexture = v;
			else if (k == "selectedCapeName") selectedCapeName = v;
			else if (k == "customCapePath") customCapePath = v;
			else if (k == "serverVisible") serverVisible = std::stoi(v) != 0;
			else if (k == "leftHanded") leftHanded = std::stoi(v) != 0;
			else if (k == "useTouchJoypad") useTouchJoypad = std::stoi(v) != 0;
			else if (k == "dpadSize") dpadSize = std::stof(v);
			else if (k == "destroyVibration") destroyVibration = std::stoi(v) != 0;
			else if (k == "fancySkies") fancySkies = std::stoi(v) != 0;
			else if (k == "animateTextures") animateTextures = std::stoi(v) != 0;
			else if (k == "showFps") showFps = std::stoi(v) != 0;
			else if (k == "fpsLimit") fpsLimit = std::max(0, std::min(5, std::stoi(v)));
			else if (k == "greedyMeshing") greedyMeshing = std::stoi(v) != 0;
			else if (k == "allowCellularData") allowCellularData = std::stoi(v) != 0;
			else if (k == "advancedVideoOptions") advancedVideoOptions = std::stoi(v) != 0;
			else if (k == "msaaLevel") msaaLevel = std::max(0, std::min(4, std::stoi(v)));
			else if (k == "texelAA") texelAA = std::stoi(v) != 0;
			else if (k == "limitWorldSize") limitWorldSize = std::stoi(v) != 0;
			else if (k == "chatTextToSpeech") chatTextToSpeech = std::stoi(v) != 0;
			else if (k == "autoJump") autoJump = std::stoi(v) != 0;
			else if (k == "swapJumpAndSneak") swapJumpAndSneak = std::stoi(v) != 0;
			else if (k == "controllerInvertY") controllerInvertY = std::stoi(v) != 0;
			else if (k == "controllerAutoJump") controllerAutoJump = std::stoi(v) != 0;
			else if (k == "controllerVibration") controllerVibration = std::stoi(v) != 0;
			else if (k == "xboxLiveVisible") xboxLiveVisible = std::stoi(v) != 0;
			else if (k == "hideRealmsTrial") hideRealmsTrial = std::stoi(v) != 0;
			else if (k == "customSkinPath") customSkinPath = v;
			else if (k == "customSkinSlim") customSkinSlim = std::stoi(v) != 0;
		} catch (...) {}
	}
	if (!hasUiStyle) {
		uiMode = legacyUseTouchUI ? UIMode::Classic081 : UIMode::PC;
	}
	useTouchUI = (uiMode == UIMode::Classic081);
}
