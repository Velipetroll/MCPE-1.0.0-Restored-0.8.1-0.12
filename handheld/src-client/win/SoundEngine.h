#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#ifdef HAS_OPENAL
#include <AL/al.h>
#include <AL/alc.h>
#include <json/json.h>
#include "FsbDecoder.h"
#endif

namespace SoundEngine {

enum SoundId {
    SND_CLICK = 0,
    SND_STEP,
    SND_DIG,
    SND_PLACE,
    SND_HURT,
    SND_EXPLODE,
    SND_BOW,
    SND_EAT,
    SND_EAT2,
    SND_EAT3,
    SND_BURP,
    SND_DRINK,
    SND_DOOR,
    SND_ORB,
    SND_LEVELUP,
    SND_FIZZ,
    SND_STEP_GRASS,
    SND_STEP_STONE,
    SND_STEP_WOOD,
    SND_STEP_SAND,
    SND_STEP_GRAVEL,
    SND_STEP_CLOTH,
    SND_DIG_GRASS,
    SND_DIG_STONE,
    SND_DIG_WOOD,
    SND_DIG_SAND,
    SND_DIG_GRAVEL,
    SND_DIG_CLOTH,
    SND_DIG_GLASS,
    SND_STEP_SNOW,
    SND_DIG_SNOW,
    SND_JUMP_SNOW,
    SND_STEP_SLIME,
    SND_DIG_SLIME,
    SND_JUMP_SLIME,
    SND_STEP_LADDER,
    SND_ANVIL_LAND,
    SND_ANVIL_USE,
    SND_ANVIL_BREAK,
    SND_JUMP_STONE,
    SND_JUMP_WOOD,
    SND_JUMP_GRASS,
    SND_JUMP_GRAVEL,
    SND_JUMP_SAND,
    SND_JUMP_CLOTH,
    SND_PISTON_OUT,
    SND_PISTON_IN,
    SND_CHEST_OPEN,
    SND_CHEST_CLOSED,
    SND_DOOR_CLOSE,
    SND_FIRE,
    SND_IGNITE,
    SND_LIQUID_WATER,
    SND_LIQUID_LAVA,
    SND_LIQUID_LAVAPOP,
    SND_BUCKET_FILL_WATER,
    SND_BUCKET_EMPTY_WATER,
    SND_BUCKET_FILL_LAVA,
    SND_BUCKET_EMPTY_LAVA,
    SND_BOW_HIT,
    SND_POP,
    SND_GLASS,
    SND_ENDERMAN_PORTAL,
    SND_FUSE,
    SND_ITEM_BREAK,
    SND_SPIDER_SAY,
    SND_SPIDER_DEATH,
    SND_SPIDER_STEP,
    SND_PIGZOMBIE_SAY,
    SND_PIGZOMBIE_HURT,
    SND_PIGZOMBIE_DEATH,
    SND_PIGZOMBIE_ANGRY,
    SND_CREEPER_SAY,
    SND_CREEPER_DEATH,
    SND_COUNT
};

struct LoopingSoundState {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float pitch = 1.0f;
    float volume = 1.0f;
};

#ifdef HAS_OPENAL

namespace detail {

inline std::string toLower(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return out;
}

inline bool compareNoCase(const std::string& a, const std::string& b) {
    return toLower(a) == toLower(b);
}

inline std::string normalizeEntityKey(const std::string& raw) {
    std::string s = toLower(raw);
    const std::string prefix = "minecraft:";
    if (s.compare(0, prefix.size(), prefix) == 0) {
        s.erase(0, prefix.size());
    }
    std::string compact;
    compact.reserve(s.size());
    for (char c : s) {
        if (c != '_' && c != '.') {
            compact.push_back(c);
        }
    }
    static const std::unordered_map<std::string, std::string> kAliases = {
        { "zombiepigman",   "pigzombie" },
        { "pigzombie",      "pigzombie" },
        { "magmacube",      "lavaslime" },
        { "mooshroom",      "cow" },
        { "mushroomcow",    "cow" },
        { "wither",         "witherboss" },
        { "enderdragon",    "dragon" },
        { "xporb",          "experienceorb" },
        { "item",           "itementity" },
        { "lightningbolt",  "lightning" },
        { "skeletonwither", "witherskeleton" },
        { "skeletonstray",  "stray" },
        { "guardianelder",  "elderguardian" }
    };
    auto it = kAliases.find(compact);
    return (it != kAliases.end()) ? it->second : compact;
}

inline bool readFirstExistingFile(const std::vector<std::string>& paths, std::string& outContent) {
    for (const std::string& path : paths) {
        std::ifstream f(path, std::ios::binary);
        if (!f.is_open()) continue;
        std::ostringstream ss;
        ss << f.rdbuf();
        outContent = ss.str();
        return true;
    }
    return false;
}

// Triangular distribution on [minVal, maxVal] matching Sound::getVolume / getPitch (1:1 libminecraftpe.so).
inline float triangularSample(std::mt19937& rng, float minVal, float maxVal) {
    if (maxVal <= minVal) return minVal;
    constexpr double kInv2Pow32 = 2.3283064365386963e-10;
    uint32_t u0 = rng();
    uint32_t u1 = rng();
    float f0 = static_cast<float>(static_cast<double>(u0) * kInv2Pow32);
    float f1 = static_cast<float>(static_cast<double>(u1) * kInv2Pow32);
    return 0.5f * ((minVal + maxVal) + (f0 - f1) * (maxVal - minVal));
}

inline const char* legacySoundName(SoundId id) {
    switch (id) {
        case SND_CLICK:       return "random.click";
        case SND_STEP:        return "step.stone";
        case SND_DIG:         return "dig.stone";
        case SND_PLACE:       return "dig.wood";
        case SND_HURT:        return "game.player.hurt";
        case SND_EXPLODE:     return "random.explode";
        case SND_BOW:         return "random.bow";
        case SND_EAT:
        case SND_EAT2:
        case SND_EAT3:        return "random.eat";
        case SND_BURP:        return "random.burp";
        case SND_DRINK:       return "random.drink";
        case SND_DOOR:        return "random.door_open";
        case SND_ORB:         return "random.orb";
        case SND_LEVELUP:     return "random.levelup";
        case SND_FIZZ:        return "random.fizz";
        case SND_STEP_GRASS:  return "step.grass";
        case SND_STEP_STONE:  return "step.stone";
        case SND_STEP_WOOD:   return "step.wood";
        case SND_STEP_SAND:   return "step.sand";
        case SND_STEP_GRAVEL: return "step.gravel";
        case SND_STEP_CLOTH:  return "step.cloth";
        case SND_DIG_GRASS:   return "dig.grass";
        case SND_DIG_STONE:   return "dig.stone";
        case SND_DIG_WOOD:    return "dig.wood";
        case SND_DIG_SAND:    return "dig.sand";
        case SND_DIG_GRAVEL:  return "dig.gravel";
        case SND_DIG_CLOTH:   return "dig.cloth";
        case SND_DIG_GLASS:   return "random.glass";
        case SND_STEP_SNOW:          return "step.snow";
        case SND_DIG_SNOW:           return "dig.snow";
        case SND_JUMP_SNOW:          return "jump.snow";
        case SND_STEP_SLIME:         return "step.slime";
        case SND_DIG_SLIME:          return "mob.slime.big";
        case SND_JUMP_SLIME:         return "jump.slime";
        case SND_STEP_LADDER:        return "step.ladder";
        case SND_ANVIL_LAND:         return "random.anvil_land";
        case SND_ANVIL_USE:          return "random.anvil_use";
        case SND_ANVIL_BREAK:        return "random.anvil_break";
        case SND_JUMP_STONE:         return "jump.stone";
        case SND_JUMP_WOOD:          return "jump.wood";
        case SND_JUMP_GRASS:         return "jump.grass";
        case SND_JUMP_GRAVEL:        return "jump.gravel";
        case SND_JUMP_SAND:          return "jump.sand";
        case SND_JUMP_CLOTH:         return "jump.cloth";
        case SND_PISTON_OUT:         return "tile.piston.out";
        case SND_PISTON_IN:          return "tile.piston.in";
        case SND_CHEST_OPEN:         return "random.chestopen";
        case SND_CHEST_CLOSED:       return "random.chestclosed";
        case SND_DOOR_CLOSE:         return "random.door_close";
        case SND_FIRE:               return "fire.fire";
        case SND_IGNITE:             return "fire.ignite";
        case SND_LIQUID_WATER:       return "liquid.water";
        case SND_LIQUID_LAVA:        return "liquid.lava";
        case SND_LIQUID_LAVAPOP:     return "liquid.lavapop";
        case SND_BUCKET_FILL_WATER:  return "bucket.fill_water";
        case SND_BUCKET_EMPTY_WATER: return "bucket.empty_water";
        case SND_BUCKET_FILL_LAVA:   return "bucket.fill_lava";
        case SND_BUCKET_EMPTY_LAVA:  return "bucket.empty_lava";
        case SND_BOW_HIT:            return "random.bowhit";
        case SND_POP:                return "random.pop";
        case SND_GLASS:              return "random.glass";
        case SND_ENDERMAN_PORTAL:    return "mob.endermen.portal";
        case SND_FUSE:               return "random.fuse";
        case SND_ITEM_BREAK:         return "random.break";
        case SND_SPIDER_SAY:         return "mob.spider.say";
        case SND_SPIDER_DEATH:       return "mob.spider.death";
        case SND_SPIDER_STEP:        return "mob.spider.step";
        case SND_PIGZOMBIE_SAY:      return "mob.zombiepig.zpig";
        case SND_PIGZOMBIE_HURT:     return "mob.zombiepig.zpighurt";
        case SND_PIGZOMBIE_DEATH:    return "mob.zombiepig.zpigdeath";
        case SND_PIGZOMBIE_ANGRY:    return "mob.zombiepig.zpigangry";
        case SND_CREEPER_SAY:        return "mob.creeper.say";
        case SND_CREEPER_DEATH:      return "mob.creeper.death";
        default:              return "";
    }
}

} // namespace detail

struct SoundItem {
    bool loaded = false;
    std::string soundName;
    float volume = 1.0f;
    float minDistance = 0.0f;
    bool isStream = false;
    bool is3D = true;
    ALuint buffer = 0;
};

struct SoundEventEntry {
    bool syncLoad = false;
    std::string category;
    std::vector<int> loadedIndices;
    std::vector<SoundItem> items;

    void refreshLoadedSoundLookup() {
        loadedIndices.clear();
        for (int i = 0; i < static_cast<int>(items.size()); ++i) {
            if (items[i].loaded && items[i].buffer != 0) {
                loadedIndices.push_back(i);
            }
        }
    }
};

struct SoundRepository {
    std::unordered_map<std::string, SoundEventEntry> events;
    std::unordered_map<std::string, ALuint> bufferCache;

    void clearBuffers() {
        for (auto& kv : bufferCache) {
            if (kv.second != 0) {
                alDeleteBuffers(1, &kv.second);
            }
        }
        bufferCache.clear();
        events.clear();
    }

    ALuint loadFsbBuffer(const std::string& soundName, bool is3D) {
        if (soundName.empty()) return 0;
        std::string cacheKey = soundName + (is3D ? "|3d" : "|2d");
        auto it = bufferCache.find(cacheKey);
        if (it != bufferCache.end()) return it->second;

        std::vector<int16_t> pcm;
        int sr = 22050;
        int ch = 1;
        const std::string rel = soundName + ".fsb";
        const bool decoded =
            FsbDecoder::decodeFadpcmFile("sounds/" + rel, pcm, sr, ch) ||
            FsbDecoder::decodeFadpcmFile("assets/sounds/" + rel, pcm, sr, ch) ||
            FsbDecoder::decodeFadpcmFile("../assets/sounds/" + rel, pcm, sr, ch);

        if (!decoded || pcm.empty()) {
            bufferCache[cacheKey] = 0;
            return 0;
        }

        // OpenAL only applies 3D distance attenuation/spatialization to mono buffers.
        if (is3D && ch > 1) {
            const size_t frames = pcm.size() / static_cast<size_t>(ch);
            std::vector<int16_t> mono(frames);
            for (size_t i = 0; i < frames; ++i) {
                int32_t sum = 0;
                for (int c = 0; c < ch; ++c) {
                    sum += pcm[i * static_cast<size_t>(ch) + static_cast<size_t>(c)];
                }
                mono[i] = static_cast<int16_t>(sum / ch);
            }
            pcm.swap(mono);
            ch = 1;
        }

        ALuint buf = 0;
        alGenBuffers(1, &buf);
        if (buf == 0) return 0;

        ALenum fmt = (ch > 1) ? AL_FORMAT_STEREO16 : AL_FORMAT_MONO16;
        alBufferData(buf, fmt, pcm.data(),
                     static_cast<ALsizei>(pcm.size() * sizeof(int16_t)), sr);
        bufferCache[cacheKey] = buf;
        return buf;
    }

    bool loadFromJson() {
        std::string content;
        if (!detail::readFirstExistingFile({
                "sounds/sounds.json",
                "assets/sounds/sounds.json",
                "../assets/sounds/sounds.json"
            }, content)) {
            return false;
        }

        Json::Value root;
        Json::Reader reader;
        if (!reader.parse(content, root) || !root.isObject()) {
            return false;
        }

        const auto names = root.getMemberNames();
        for (const std::string& eventName : names) {
            const Json::Value& entry = root[eventName];
            if (!entry.isObject()) continue;

            SoundEventEntry evt;
            evt.category = entry["category"].isString() ? entry["category"].asString() : "";
            const float eventMinDist = entry["min_distance"].isNumeric()
                ? entry["min_distance"].asFloat(0.0f) : 0.0f;
            const bool isUI = detail::compareNoCase(evt.category, "ui");
            const bool isMusic = detail::compareNoCase(evt.category, "music");
            evt.syncLoad = isUI || isMusic;

            const Json::Value& soundsArr = entry["sounds"];
            if (soundsArr.isArray()) {
                for (Json::ArrayIndex i = 0; i < soundsArr.size(); ++i) {
                    const Json::Value& elem = soundsArr[i];
                    SoundItem item;
                    item.minDistance = eventMinDist;
                    item.is3D = !isUI;
                    if (elem.isString()) {
                        item.soundName = elem.asString("");
                    } else if (elem.isObject()) {
                        item.soundName = elem["name"].asString("");
                        item.volume = elem["volume"].isNull() ? 1.0f : elem["volume"].asFloat(1.0f);
                        item.isStream = elem["stream"].isNull() ? false : elem["stream"].asBool(false);
                    }
                    if (!item.isStream && !item.soundName.empty()) {
                        item.buffer = loadFsbBuffer(item.soundName, item.is3D);
                        item.loaded = (item.buffer != 0);
                    }
                    evt.items.push_back(std::move(item));
                }
            }

            evt.refreshLoadedSoundLookup();
            events[detail::toLower(eventName)] = std::move(evt);
        }
        return true;
    }

    bool get(const std::string& name, SoundItem& outItem, std::mt19937& rng) const {
        std::string key = detail::toLower(name);
        auto it = events.find(key);
        if (it == events.end() || it->second.loadedIndices.empty()) {
            const char* fallback = nullptr;
            if (key == "jump.ladder") fallback = "step.ladder";
            else if (key == "step.anvil") fallback = "step.stone";
            else if (key == "jump.anvil") fallback = "jump.stone";
            if (fallback) {
                it = events.find(fallback);
            }
        }
        if (it == events.end()) return false;
        const SoundEventEntry& evt = it->second;
        if (evt.loadedIndices.empty()) return false;
        const size_t pick = static_cast<size_t>(rng()) % evt.loadedIndices.size();
        outItem = evt.items[evt.loadedIndices[pick]];
        return true;
    }
};

struct SoundDef {
    std::string soundName;
    float volumeMin = 1.0f;
    float pitchMin = 1.0f;
    float volumeMax = 1.0f;
    float pitchMax = 1.0f;

    static void parseRange(const Json::Value& val, float& minOut, float& maxOut) {
        if (val.isNull()) return;
        if (val.isObject()) {
            minOut = val["min"].asFloat(minOut);
            maxOut = val["max"].asFloat(maxOut);
        } else if (val.isArray() && val.size() == 2) {
            minOut = val[0u].asFloat(minOut);
            maxOut = val[1u].asFloat(maxOut);
        } else if (val.isNumeric()) {
            minOut = maxOut = val.asFloat(minOut);
        }
    }

    static SoundDef parseFromJson(const Json::Value& val,
                                  float defVolMin = 1.0f, float defVolMax = 1.0f,
                                  float defPitchMin = 1.0f, float defPitchMax = 1.0f) {
        SoundDef s;
        s.volumeMin = defVolMin;
        s.volumeMax = defVolMax;
        s.pitchMin = defPitchMin;
        s.pitchMax = defPitchMax;
        if (val.isString()) {
            s.soundName = val.asString("");
        } else if (val.isObject()) {
            s.soundName = val["sound"].asString("");
            parseRange(val["volume"], s.volumeMin, s.volumeMax);
            parseRange(val["pitch"], s.pitchMin, s.pitchMax);
        }
        return s;
    }

    float getVolume(std::mt19937& rng) const {
        return detail::triangularSample(rng, volumeMin, volumeMax);
    }

    float getPitch(std::mt19937& rng) const {
        return detail::triangularSample(rng, pitchMin, pitchMax);
    }
};

struct InteractiveEntityEntry {
    SoundDef defaultSound;
    std::unordered_map<std::string, std::unordered_map<std::string, SoundDef>> events;
};

struct SoundMapping {
    std::unordered_map<std::string, SoundDef> mEventSounds;
    std::unordered_map<std::string, std::unordered_map<std::string, SoundDef>> mBlockSounds;
    std::unordered_map<std::string, SoundDef> mEntityDefaults;
    std::unordered_map<std::string, std::unordered_map<std::string, SoundDef>> mEntitySounds;
    std::unordered_map<std::string, std::unordered_map<std::string, SoundDef>> mInteractiveBlockSounds;
    InteractiveEntityEntry mInteractiveEntityDefaults;
    std::unordered_map<std::string, InteractiveEntityEntry> mInteractiveEntitySounds;

    static void parseContainerEvents(const Json::Value& container,
                                     std::unordered_map<std::string, SoundDef>& outEvents) {
        float defVolMin = 1.0f, defVolMax = 1.0f;
        float defPitchMin = 1.0f, defPitchMax = 1.0f;
        SoundDef::parseRange(container["volume"], defVolMin, defVolMax);
        SoundDef::parseRange(container["pitch"], defPitchMin, defPitchMax);

        const Json::Value& evts = container["events"];
        if (!evts.isObject()) return;
        for (const std::string& evtKey : evts.getMemberNames()) {
            outEvents[detail::toLower(evtKey)] = SoundDef::parseFromJson(
                evts[evtKey], defVolMin, defVolMax, defPitchMin, defPitchMax);
        }
    }

    static void parseInteractiveEntity(const Json::Value& container,
                                       InteractiveEntityEntry& outEntry) {
        float defVolMin = 1.0f, defVolMax = 1.0f;
        float defPitchMin = 1.0f, defPitchMax = 1.0f;
        SoundDef::parseRange(container["volume"], defVolMin, defVolMax);
        SoundDef::parseRange(container["pitch"], defPitchMin, defPitchMax);
        outEntry.defaultSound = SoundDef{"", defVolMin, defPitchMin, defVolMax, defPitchMax};

        const Json::Value& evts = container["events"];
        if (!evts.isObject()) return;
        for (const std::string& evtKey : evts.getMemberNames()) {
            const Json::Value& blockMapVal = evts[evtKey];
            if (!blockMapVal.isObject()) continue;
            auto& blockMap = outEntry.events[detail::toLower(evtKey)];
            for (const std::string& blockKey : blockMapVal.getMemberNames()) {
                blockMap[detail::toLower(blockKey)] = SoundDef::parseFromJson(
                    blockMapVal[blockKey], defVolMin, defVolMax, defPitchMin, defPitchMax);
            }
        }
    }

    void clear() {
        mEventSounds.clear();
        mBlockSounds.clear();
        mEntityDefaults.clear();
        mEntitySounds.clear();
        mInteractiveBlockSounds.clear();
        mInteractiveEntityDefaults = InteractiveEntityEntry{};
        mInteractiveEntitySounds.clear();
    }

    bool init() {
        clear();
        std::string content;
        if (!detail::readFirstExistingFile({
                "resource_packs/vanilla/sounds.json",
                "assets/resource_packs/vanilla/sounds.json",
                "../assets/resource_packs/vanilla/sounds.json"
            }, content)) {
            return false;
        }

        Json::Value root;
        Json::Reader reader;
        if (!reader.parse(content, root) || !root.isObject()) {
            return false;
        }

        // 1. individual_event_sounds
        const Json::Value& indEvents = root["individual_event_sounds"]["events"];
        if (indEvents.isObject()) {
            for (const std::string& k : indEvents.getMemberNames()) {
                mEventSounds[detail::toLower(k)] = SoundDef::parseFromJson(indEvents[k]);
            }
        }

        // 2. block_sounds
        const Json::Value& blockSounds = root["block_sounds"];
        if (blockSounds.isObject()) {
            for (const std::string& k : blockSounds.getMemberNames()) {
                parseContainerEvents(blockSounds[k], mBlockSounds[detail::toLower(k)]);
            }
        }

        // 3. entity_sounds
        const Json::Value& entitySounds = root["entity_sounds"];
        if (entitySounds.isObject()) {
            if (entitySounds["defaults"].isObject()) {
                parseContainerEvents(entitySounds["defaults"], mEntityDefaults);
            }
            const Json::Value& entities = entitySounds["entities"];
            if (entities.isObject()) {
                for (const std::string& k : entities.getMemberNames()) {
                    parseContainerEvents(entities[k], mEntitySounds[detail::normalizeEntityKey(k)]);
                }
            }
        }

        // 4. interactive_sounds
        const Json::Value& interactive = root["interactive_sounds"];
        if (interactive.isObject()) {
            const Json::Value& iBlocks = interactive["block_sounds"];
            if (iBlocks.isObject()) {
                for (const std::string& k : iBlocks.getMemberNames()) {
                    parseContainerEvents(iBlocks[k], mInteractiveBlockSounds[detail::toLower(k)]);
                }
            }
            const Json::Value& iEntities = interactive["entity_sounds"];
            if (iEntities.isObject()) {
                if (iEntities["defaults"].isObject()) {
                    parseInteractiveEntity(iEntities["defaults"], mInteractiveEntityDefaults);
                }
                const Json::Value& entities = iEntities["entities"];
                if (entities.isObject()) {
                    for (const std::string& k : entities.getMemberNames()) {
                        parseInteractiveEntity(entities[k],
                                               mInteractiveEntitySounds[detail::normalizeEntityKey(k)]);
                    }
                }
            }
        }

        return true;
    }

    static SoundDef lookupBlockMap(
        const std::unordered_map<std::string, std::unordered_map<std::string, SoundDef>>& table,
        const std::string& eventName,
        const std::string& blockSoundTypeStr) {
        const std::string evt = detail::toLower(eventName);
        std::string blk = detail::toLower(blockSoundTypeStr);
        if (blk.empty() || blk == "default" || blk == "undefined") {
            blk = "normal";
        }
        auto bit = table.find(blk);
        if (bit != table.end()) {
            auto eit = bit->second.find(evt);
            if (eit != bit->second.end()) {
                return eit->second;
            }
        }
        if (blk != "normal") {
            auto nit = table.find("normal");
            if (nit != table.end()) {
                auto eit = nit->second.find(evt);
                if (eit != nit->second.end()) {
                    return eit->second;
                }
            }
        }
        return SoundDef{};
    }

    SoundDef getEventSound(const std::string& eventName) const {
        auto it = mEventSounds.find(detail::toLower(eventName));
        return (it != mEventSounds.end()) ? it->second : SoundDef{};
    }

    SoundDef getBlockSound(const std::string& eventName, const std::string& blockSoundTypeStr) const {
        return lookupBlockMap(mBlockSounds, eventName, blockSoundTypeStr);
    }

    SoundDef getEntitySound(const std::string& eventName, const std::string& entityName) const {
        const std::string evt = detail::toLower(eventName);
        const std::string ent = detail::normalizeEntityKey(entityName);
        auto it = mEntitySounds.find(ent);
        if (it != mEntitySounds.end()) {
            auto eit = it->second.find(evt);
            if (eit != it->second.end()) {
                return eit->second;
            }
        }
        auto dit = mEntityDefaults.find(evt);
        return (dit != mEntityDefaults.end()) ? dit->second : SoundDef{};
    }

    SoundDef getInteractiveEntitySound(const std::string& eventName,
                                       const std::string& entityName,
                                       const std::string& blockSoundTypeStr) const {
        const std::string evt = detail::toLower(eventName);
        const std::string blk = detail::toLower(blockSoundTypeStr);
        const std::string ent = detail::normalizeEntityKey(entityName);
        auto it = mInteractiveEntitySounds.find(ent);
        const InteractiveEntityEntry& entry =
            (it != mInteractiveEntitySounds.end()) ? it->second : mInteractiveEntityDefaults;

        auto eit = entry.events.find(evt);
        if (eit != entry.events.end()) {
            if (!blk.empty()) {
                auto bit = eit->second.find(blk);
                if (bit != eit->second.end()) {
                    return bit->second;
                }
            }
            auto dbit = eit->second.find("default");
            if (dbit != eit->second.end()) {
                return dbit->second;
            }
        }
        return entry.defaultSound;
    }

    // 1:1 SoundMapping::getSound(evt, entityType, blockSoundType, rng, isBaby)
    SoundDef getSound(const std::string& eventName,
                      const std::string& entityName,
                      const std::string& blockSoundTypeStr,
                      std::mt19937& rng,
                      bool isBaby) const {
        const std::string entNorm = detail::normalizeEntityKey(entityName);
        const std::string blkNorm = detail::toLower(blockSoundTypeStr);
        const bool hasEntity = !entNorm.empty() && entNorm != "undefined" && entNorm != "unknown";
        const bool hasBlock = !blkNorm.empty() && blkNorm != "undefined";

        if (hasEntity && hasBlock) {
            SoundDef blkSnd = lookupBlockMap(mInteractiveBlockSounds, eventName, blockSoundTypeStr);
            SoundDef entSnd = getInteractiveEntitySound(eventName, entityName, blockSoundTypeStr);
            std::string name = !entSnd.soundName.empty() ? entSnd.soundName : blkSnd.soundName;
            float vol = entSnd.getVolume(rng) * blkSnd.getVolume(rng);
            float pitch = entSnd.getPitch(rng) * blkSnd.getPitch(rng);
            return SoundDef{name, vol, pitch, vol, pitch};
        }
        if (!hasEntity && hasBlock) {
            return getBlockSound(eventName, blockSoundTypeStr);
        }
        if (!hasEntity && !hasBlock) {
            return getEventSound(eventName);
        }
        // hasEntity && !hasBlock
        SoundDef entSnd = getEntitySound(eventName, entityName);
        float vol = entSnd.getVolume(rng);
        float pitch = entSnd.getPitch(rng);
        if (isBaby) {
            pitch += 0.5f;
        }
        return SoundDef{entSnd.soundName, vol, pitch, vol, pitch};
    }
};

struct LoopInfo {
    uint64_t id = 0;
    std::string soundName;
    std::function<void(LoopingSoundState&)> callback;
    LoopingSoundState state;
    ALuint source = 0;
    int sourceIndex = -1;
};

struct State {
    ALCdevice* device = nullptr;
    ALCcontext* context = nullptr;
    static constexpr int MAX_SOURCES = 32;
    ALuint sources[MAX_SOURCES] = {};
    bool sourceReservedByLoop[MAX_SOURCES] = {};
    int nextSource = 0;
    float masterVolume = 1.0f;
    bool muted = false;
    float listenerX = 0.0f;
    float listenerY = 0.0f;
    float listenerZ = 0.0f;
    float listenerYaw = 0.0f;
    float listenerPitch = 0.0f;
    bool initialized = false;
    SoundRepository repository;
    SoundMapping mapping;
    std::mt19937 rng{ std::random_device{}() };
    std::vector<LoopInfo> loops;
    uint64_t nextLoopId = 1;
};

inline State& getState() {
    static State s;
    return s;
}

inline ALuint acquireSource(State& s, int* outIndex = nullptr) {
    for (int i = 0; i < State::MAX_SOURCES; ++i) {
        if (s.sourceReservedByLoop[i]) continue;
        ALint state = AL_INITIAL;
        alGetSourcei(s.sources[i], AL_SOURCE_STATE, &state);
        if (state != AL_PLAYING) {
            alSourcei(s.sources[i], AL_LOOPING, AL_FALSE);
            alSourcei(s.sources[i], AL_BUFFER, 0);
            if (outIndex) *outIndex = i;
            return s.sources[i];
        }
    }
    for (int step = 0; step < State::MAX_SOURCES; ++step) {
        int idx = (s.nextSource + step) % State::MAX_SOURCES;
        if (s.sourceReservedByLoop[idx]) continue;
        s.nextSource = (idx + 1) % State::MAX_SOURCES;
        ALuint src = s.sources[idx];
        alSourceStop(src);
        alSourcei(src, AL_LOOPING, AL_FALSE);
        alSourcei(src, AL_BUFFER, 0);
        if (outIndex) *outIndex = idx;
        return src;
    }
    if (outIndex) *outIndex = -1;
    return 0;
}

inline void init() {
    State& s = getState();
    if (s.initialized) return;
    s.device = alcOpenDevice(nullptr);
    if (!s.device) return;
    s.context = alcCreateContext(s.device, nullptr);
    if (!s.context) {
        alcCloseDevice(s.device);
        s.device = nullptr;
        return;
    }
    alcMakeContextCurrent(s.context);

    // 1:1 FMOD_3D_INVERSEROLLOFF (d_min / (d_min + 1.0 * (d - d_min)))
    alDistanceModel(AL_INVERSE_DISTANCE_CLAMPED);
    alDopplerFactor(1.0f);

    alGenSources(State::MAX_SOURCES, s.sources);
    for (int i = 0; i < State::MAX_SOURCES; ++i) {
        s.sourceReservedByLoop[i] = false;
    }

    alListener3f(AL_POSITION, 0.0f, 0.0f, 0.0f);
    alListener3f(AL_VELOCITY, 0.0f, 0.0f, 0.0f);
    const float orient[] = { 0.0f, 0.0f, -1.0f, 0.0f, 1.0f, 0.0f };
    alListenerfv(AL_ORIENTATION, orient);

    s.repository.loadFromJson();
    s.mapping.init();
    s.initialized = true;
}

inline void shutdown() {
    State& s = getState();
    if (!s.initialized) return;
    for (int i = 0; i < State::MAX_SOURCES; ++i) {
        alSourceStop(s.sources[i]);
        alSourcei(s.sources[i], AL_BUFFER, 0);
        s.sourceReservedByLoop[i] = false;
    }
    alDeleteSources(State::MAX_SOURCES, s.sources);
    s.loops.clear();
    s.repository.clearBuffers();
    s.mapping.clear();
    alcMakeContextCurrent(nullptr);
    alcDestroyContext(s.context);
    alcCloseDevice(s.device);
    s.context = nullptr;
    s.device = nullptr;
    s.initialized = false;
}

inline void setMasterVolume(float vol) {
    State& s = getState();
    if (vol < 0.0f) vol = 0.0f;
    if (vol > 1.0f) vol = 1.0f;
    s.masterVolume = vol;
}

inline void setMuted(bool muted) {
    getState().muted = muted;
}

inline bool isMuted() {
    return getState().muted;
}

// Listener orientation from MCPE mRot.y (yawDeg) and mRot.x (pitchDeg), 1:1 SoundEngine::update
inline void setListener(float x, float y, float z, float yawDeg, float pitchDeg = 0.0f) {
    State& s = getState();
    s.listenerX = x;
    s.listenerY = y;
    s.listenerZ = z;
    s.listenerYaw = yawDeg;
    s.listenerPitch = pitchDeg;
    if (!s.initialized) return;

    alListener3f(AL_POSITION, x, y, z);

    constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
    const float yaw = yawDeg * kDegToRad;
    const float pitch = pitchDeg * kDegToRad;

    const float sy = std::sin(yaw);
    const float cy = std::cos(yaw);
    const float sp = std::sin(pitch);
    const float cp = std::cos(pitch);

    float fx = -sy * cp;
    float fy = -sp;
    float fz = cy * cp;
    float fLen = std::sqrt(fx * fx + fy * fy + fz * fz);
    if (fLen < 0.0001f) {
        fx = 0.0f; fy = 0.0f; fz = 0.0f;
    } else {
        fx /= fLen; fy /= fLen; fz /= fLen;
    }

    float ux = -sp * sy;
    float uy = cp;
    float uz = cy * sp;
    float uLen = std::sqrt(ux * ux + uy * uy + uz * uz);
    if (uLen < 0.0001f) {
        ux = 0.0f; uy = 0.0f; uz = 0.0f;
    } else {
        ux /= uLen; uy /= uLen; uz /= uLen;
    }

    const float orient[] = { fx, fy, fz, ux, uy, uz };
    alListenerfv(AL_ORIENTATION, orient);
}

inline void setListenerVelocity(float vx, float vy, float vz) {
    State& s = getState();
    if (!s.initialized) return;
    alListener3f(AL_VELOCITY, vx, vy, vz);
}

namespace detail {

inline void playItemInternal(State& s, const SoundItem& item, float x, float y, float z,
                             float finalVol, float pitch, bool force2D) {
    if (!item.loaded || item.buffer == 0) return;
    const float gain = finalVol * s.masterVolume;
    if (gain <= 0.0f) return;

    ALuint src = acquireSource(s);
    if (src == 0) return;

    alSourcei(src, AL_BUFFER, static_cast<ALint>(item.buffer));
    alSource3f(src, AL_VELOCITY, 0.0f, 0.0f, 0.0f);

    if (force2D || !item.is3D) {
        alSourcei(src, AL_SOURCE_RELATIVE, AL_TRUE);
        alSource3f(src, AL_POSITION, 0.0f, 0.0f, 0.0f);
        alSourcef(src, AL_ROLLOFF_FACTOR, 0.0f);
    } else {
        alSourcei(src, AL_SOURCE_RELATIVE, AL_FALSE);
        alSource3f(src, AL_POSITION, x, y, z);
        const float minDist = (item.minDistance != 0.0f) ? item.minDistance : 1.0f;
        alSourcef(src, AL_REFERENCE_DISTANCE, minDist);
        alSourcef(src, AL_MAX_DISTANCE, 10000.0f);
        alSourcef(src, AL_ROLLOFF_FACTOR, 1.0f);
    }

    alSourcef(src, AL_GAIN, gain);
    // SoundEngine/FMOD do not clamp pitch; OpenAL requires strictly > 0.
    alSourcef(src, AL_PITCH, (pitch > 0.001f) ? pitch : 0.001f);
    alSourcePlay(src);
}

} // namespace detail

// 1:1 SoundEngine::playUI (2D relative sound, volume clamped [0,1] * SoundItem::volume, unclamped pitch)
inline void playUI(const std::string& soundName, float volume = 1.0f, float pitch = 1.0f) {
    State& s = getState();
    if (!s.initialized || s.muted || soundName.empty()) return;
    const float clampedVol = std::min(1.0f, std::max(0.0f, volume));
    if (clampedVol <= 0.0f) return;

    SoundItem item;
    if (s.repository.get(soundName, item, s.rng)) {
        const float finalVol = item.volume * clampedVol;
        detail::playItemInternal(s, item, 0.0f, 0.0f, 0.0f, finalVol, pitch, true);
    }
}

// 1:1 SoundEngine::play without client-side distance cull (e.g. deferred sounds)
inline void playRaw(const std::string& soundName, float x, float y, float z,
                    float volume = 1.0f, float pitch = 1.0f) {
    State& s = getState();
    if (!s.initialized || s.muted || soundName.empty()) return;
    const float clampedVol = std::min(1.0f, std::max(0.0f, volume));
    if (clampedVol <= 0.0f) return;

    SoundItem item;
    if (s.repository.get(soundName, item, s.rng)) {
        const float finalVol = item.volume * clampedVol;
        detail::playItemInternal(s, item, x, y, z, finalVol, pitch, false);
    }
}

// 1:1 LevelRenderer::levelSoundEvent / levelEvent + SoundEngine::play:
// - isGlobal repositions playPos to listener + normalize(pos - listener) * 2.0f
// - Distance culls BEFORE volume clamping at distSq >= (volume > 1.0f ? volume * 16.0f : 16.0f)^2
// - Clamps caller volume to [0, 1] and multiplies by SoundItem::volume
inline void playEvent(const std::string& soundName, float x, float y, float z,
                      float volume = 1.0f, float pitch = 1.0f, bool isGlobal = false) {
    State& s = getState();
    if (!s.initialized || s.muted || soundName.empty()) return;

    float playX = x;
    float playY = y;
    float playZ = z;
    if (isGlobal) {
        const float dx = x - s.listenerX;
        const float dy = y - s.listenerY;
        const float dz = z - s.listenerZ;
        const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (dist > 0.0f) {
            const float scale = 2.0f / dist;
            playX = s.listenerX + dx * scale;
            playY = s.listenerY + dy * scale;
            playZ = s.listenerZ + dz * scale;
        }
    }

    const float dx = playX - s.listenerX;
    const float dy = playY - s.listenerY;
    const float dz = playZ - s.listenerZ;
    const float distSq = dx * dx + dy * dy + dz * dz;
    const float maxDist = (volume > 1.0f) ? (volume * 16.0f) : 16.0f;
    if (distSq >= maxDist * maxDist) return;

    playRaw(soundName, playX, playY, playZ, volume, pitch);
}

// Resolves a vanilla_sounds.json mapping using 1:1 SoundMapping::getSound rules
// and returns sampled volume and pitch (with +0.5f baby pitch on entity sounds).
inline bool resolveSound(const std::string& eventType,
                         const std::string& entityName,
                         const std::string& blockSoundTypeStr,
                         bool isBaby,
                         std::string& outSoundName,
                         float& outVolume,
                         float& outPitch) {
    State& s = getState();
    if (!s.initialized) return false;
    SoundDef def = s.mapping.getSound(eventType, entityName, blockSoundTypeStr, s.rng, isBaby);
    if (def.soundName.empty()) return false;
    outSoundName = def.soundName;
    outVolume = def.getVolume(s.rng);
    outPitch = def.getPitch(s.rng);
    return true;
}

// Full 4-branch 1:1 SoundMapping::getSound + playEvent playback
inline void playMappedSound(const std::string& eventType,
                            const std::string& entityName,
                            const std::string& blockSoundTypeStr,
                            float x, float y, float z,
                            bool isBaby = false,
                            bool isGlobal = false,
                            float volMult = 1.0f,
                            float pitchMult = 1.0f) {
    std::string soundName;
    float vol = 1.0f;
    float pitch = 1.0f;
    if (resolveSound(eventType, entityName, blockSoundTypeStr, isBaby, soundName, vol, pitch)) {
        playEvent(soundName, x, y, z, vol * volMult, pitch * pitchMult, isGlobal);
    }
}

// individual_event_sounds (e.g. "explode", "fizz", "bow", "bow.hit", "chest.open", "piston.in", "pop", "burp")
inline void playIndividualEvent(const std::string& eventName,
                                float x, float y, float z,
                                float volMult = 1.0f,
                                float pitchMult = 1.0f,
                                bool isGlobal = false) {
    playMappedSound(eventName, "", "", x, y, z, false, isGlobal, volMult, pitchMult);
}

// block_sounds (e.g. eventType = "hit" / "break" / "place" / "item.use.on", blockSoundTypeStr = "stone" / "wood" / ...)
inline void playBlockSound(const std::string& eventType,
                           const std::string& blockSoundTypeStr,
                           float x, float y, float z,
                           float volMult = 1.0f,
                           float pitchMult = 1.0f,
                           bool isGlobal = false) {
    playMappedSound(eventType, "", blockSoundTypeStr, x, y, z, false, isGlobal, volMult, pitchMult);
}

// entity_sounds (e.g. eventType = "ambient" / "hurt" / "death" / "step" / "eat" / "drink", entityName = "zombie" / "cow" / "player" / ...)
// Applies +0.5f baby pitch shift before pitchMult.
inline void playEntitySound(const std::string& eventType,
                            const std::string& entityName,
                            float x, float y, float z,
                            bool isBaby = false,
                            float volMult = 1.0f,
                            float pitchMult = 1.0f,
                            bool isGlobal = false) {
    playMappedSound(eventType, entityName, "", x, y, z, isBaby, isGlobal, volMult, pitchMult);
}

// entity_sounds with explicit caller-computed volume (used by LevelRenderer for "swim" and "splash")
inline void playEntitySoundVolume(const std::string& eventType,
                                  const std::string& entityName,
                                  float x, float y, float z,
                                  float overrideVolume,
                                  bool isBaby = false,
                                  bool isGlobal = false) {
    std::string soundName;
    float unusedVol = 1.0f;
    float pitch = 1.0f;
    if (resolveSound(eventType, entityName, "", isBaby, soundName, unusedVol, pitch)) {
        playEvent(soundName, x, y, z, overrideVolume, pitch, isGlobal);
    }
}

// interactive_sounds (entity + block, e.g. eventType = "step" / "fall" / "jump")
inline void playInteractiveSound(const std::string& eventType,
                                 const std::string& entityName,
                                 const std::string& blockSoundTypeStr,
                                 float x, float y, float z,
                                 bool isGlobal = false,
                                 float volMult = 1.0f,
                                 float pitchMult = 1.0f) {
    playMappedSound(eventType, entityName, blockSoundTypeStr, x, y, z, false, isGlobal, volMult, pitchMult);
}

// Looping sound support matching SoundSystemFMOD::registerLoop / unregisterLoop / update
inline uint64_t registerLoop(const std::string& soundName,
                             std::function<void(LoopingSoundState&)> callback) {
    State& s = getState();
    LoopInfo info;
    info.id = s.nextLoopId++;
    info.soundName = soundName;
    info.callback = std::move(callback);
    s.loops.push_back(std::move(info));
    return s.loops.back().id;
}

inline void unregisterLoop(uint64_t id) {
    State& s = getState();
    for (size_t i = 0; i < s.loops.size(); ++i) {
        if (s.loops[i].id == id) {
            if (s.loops[i].source != 0) {
                alSourceStop(s.loops[i].source);
                alSourcei(s.loops[i].source, AL_LOOPING, AL_FALSE);
                alSourcei(s.loops[i].source, AL_BUFFER, 0);
                if (s.loops[i].sourceIndex >= 0 && s.loops[i].sourceIndex < State::MAX_SOURCES) {
                    s.sourceReservedByLoop[s.loops[i].sourceIndex] = false;
                }
            }
            s.loops.erase(s.loops.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
    }
}

inline void update() {
    State& s = getState();
    if (!s.initialized) return;

    for (LoopInfo& loop : s.loops) {
        if (loop.callback) {
            loop.callback(loop.state);
        }
        if (s.muted || loop.state.volume == 0.0f) {
            if (loop.source != 0) {
                alSourcef(loop.source, AL_GAIN, 0.0f);
                alSourceStop(loop.source);
                alSourcei(loop.source, AL_LOOPING, AL_FALSE);
                alSourcei(loop.source, AL_BUFFER, 0);
                if (loop.sourceIndex >= 0 && loop.sourceIndex < State::MAX_SOURCES) {
                    s.sourceReservedByLoop[loop.sourceIndex] = false;
                }
                loop.source = 0;
                loop.sourceIndex = -1;
            }
            continue;
        }

        if (loop.source == 0) {
            SoundItem item;
            if (!s.repository.get(loop.soundName, item, s.rng) || !item.loaded || item.buffer == 0) {
                continue;
            }
            int idx = -1;
            ALuint src = acquireSource(s, &idx);
            if (src == 0) continue;
            if (idx >= 0 && idx < State::MAX_SOURCES) {
                s.sourceReservedByLoop[idx] = true;
            }
            loop.source = src;
            loop.sourceIndex = idx;
            alSourcei(src, AL_BUFFER, static_cast<ALint>(item.buffer));
            alSourcei(src, AL_LOOPING, AL_TRUE);
            alSource3f(src, AL_VELOCITY, 0.0f, 0.0f, 0.0f);
            if (!item.is3D) {
                alSourcei(src, AL_SOURCE_RELATIVE, AL_TRUE);
                alSource3f(src, AL_POSITION, 0.0f, 0.0f, 0.0f);
                alSourcef(src, AL_ROLLOFF_FACTOR, 0.0f);
            } else {
                alSourcei(src, AL_SOURCE_RELATIVE, AL_FALSE);
                const float minDist = (item.minDistance != 0.0f) ? item.minDistance : 1.0f;
                alSourcef(src, AL_REFERENCE_DISTANCE, minDist);
                alSourcef(src, AL_MAX_DISTANCE, 10000.0f);
                alSourcef(src, AL_ROLLOFF_FACTOR, 1.0f);
            }
            alSourcePlay(src);
        }

        const float clampedVol = std::min(1.0f, std::max(0.0f, loop.state.volume));
        alSource3f(loop.source, AL_POSITION, loop.state.x, loop.state.y, loop.state.z);
        alSourcef(loop.source, AL_GAIN, clampedVol * s.masterVolume);
        alSourcef(loop.source, AL_PITCH, (loop.state.pitch > 0.001f) ? loop.state.pitch : 0.001f);
    }
}

// Legacy SoundId compatibility wrappers
inline void play(SoundId id, float volume = 1.0f, float pitch = 1.0f) {
    if (id < 0 || id >= SND_COUNT) return;
    playUI(detail::legacySoundName(id), volume, pitch);
}

inline void playAt(SoundId id, float x, float y, float z, float volume = 1.0f, float pitch = 1.0f) {
    if (id < 0 || id >= SND_COUNT) return;
    playEvent(detail::legacySoundName(id), x, y, z, volume, pitch, false);
}

#else

inline void init() {}
inline void shutdown() {}
inline void setMasterVolume(float) {}
inline void setMuted(bool) {}
inline bool isMuted() { return false; }
inline void setListener(float, float, float, float, float = 0.0f) {}
inline void setListenerVelocity(float, float, float) {}
inline void playUI(const std::string&, float = 1.0f, float = 1.0f) {}
inline void playRaw(const std::string&, float, float, float, float = 1.0f, float = 1.0f) {}
inline void playEvent(const std::string&, float, float, float, float = 1.0f, float = 1.0f, bool = false) {}
inline bool resolveSound(const std::string&, const std::string&, const std::string&, bool,
                         std::string&, float&, float&) { return false; }
inline void playMappedSound(const std::string&, const std::string&, const std::string&,
                            float, float, float, bool = false, bool = false, float = 1.0f, float = 1.0f) {}
inline void playIndividualEvent(const std::string&, float, float, float,
                                float = 1.0f, float = 1.0f, bool = false) {}
inline void playBlockSound(const std::string&, const std::string&, float, float, float,
                           float = 1.0f, float = 1.0f, bool = false) {}
inline void playEntitySound(const std::string&, const std::string&, float, float, float,
                            bool = false, float = 1.0f, float = 1.0f, bool = false) {}
inline void playEntitySoundVolume(const std::string&, const std::string&, float, float, float,
                                  float, bool = false, bool = false) {}
inline void playInteractiveSound(const std::string&, const std::string&, const std::string&,
                                 float, float, float, bool = false, float = 1.0f, float = 1.0f) {}
inline uint64_t registerLoop(const std::string&, std::function<void(LoopingSoundState&)>) { return 0; }
inline void unregisterLoop(uint64_t) {}
inline void update() {}
inline void play(SoundId, float = 1.0f, float = 1.0f) {}
inline void playAt(SoundId, float, float, float, float = 1.0f, float = 1.0f) {}

#endif

} // namespace SoundEngine
