/********************************************************
*   (c) Mojang. All rights reserved                     *
*   (c) Microsoft. All rights reserved.                 *
*********************************************************/
#include "common_header.h"
#include "world/entity/ai/goal/GoalFactory.h"
#include "world/entity/ai/goal/CoreGoals.h"
#include "world/entity/ai/goal/TargetGoals.h"
#include "world/entity/ai/goal/SpecialMobGoals.h"

namespace {
void extractStringList(const Json::Value& v, std::vector<std::string>& out) {
	if (v.isString()) {
		out.push_back(v.asString());
	} else if (v.isArray()) {
		for (Json::ArrayIndex i = 0; i < v.size(); ++i) {
			if (v[i].isString()) out.push_back(v[i].asString());
		}
	}
}

void extractFamiliesFromFilter(const Json::Value& filter, std::vector<std::string>& out) {
	if (!filter.isObject()) return;
	if (filter.isMember("other_with_families")) {
		extractStringList(filter["other_with_families"], out);
	}
	if (filter.isMember("value")) {
		extractStringList(filter["value"], out);
	}
	if (filter.isMember("any_of") && filter["any_of"].isArray()) {
		for (Json::ArrayIndex i = 0; i < filter["any_of"].size(); ++i) {
			extractFamiliesFromFilter(filter["any_of"][i], out);
		}
	}
	if (filter.isMember("all_of") && filter["all_of"].isArray()) {
		for (Json::ArrayIndex i = 0; i < filter["all_of"].size(); ++i) {
			extractFamiliesFromFilter(filter["all_of"][i], out);
		}
	}
}

void extractExcludedFamiliesFromFilter(const Json::Value& filter, std::vector<std::string>& out) {
	if (!filter.isObject()) return;
	if (filter.isMember("other_without_families")) {
		extractStringList(filter["other_without_families"], out);
	}
	if (filter.isMember("any_of") && filter["any_of"].isArray()) {
		for (Json::ArrayIndex i = 0; i < filter["any_of"].size(); ++i) {
			extractExcludedFamiliesFromFilter(filter["any_of"][i], out);
		}
	}
	if (filter.isMember("all_of") && filter["all_of"].isArray()) {
		for (Json::ArrayIndex i = 0; i < filter["all_of"].size(); ++i) {
			extractExcludedFamiliesFromFilter(filter["all_of"][i], out);
		}
	}
}
} // namespace

Unique<Goal> GoalFactory::createGoal(const GoalDefinition& def, MobAIContext& ctx) {
	const std::string& n = def.name;
	const Json::Value& p = def.params;

	if (n == "float") {
		return make_unique<FloatGoal>(ctx);
	}
	if (n == "panic" || n == "rabbit_panic") {
		return make_unique<PanicGoal>(ctx, p.get("speed_multiplier", 1.25f).asFloat());
	}
	if (n == "random_stroll") {
		return make_unique<RandomStrollGoal>(ctx,
			p.get("speed_multiplier", 1.0f).asFloat(),
			p.get("interval", 120).asInt(),
			p.get("xz_dist", 10).asInt(),
			p.get("y_dist", 7).asInt());
	}
	if (n == "flee_sun") {
		return make_unique<FleeSunGoal>(ctx, p.get("speed_multiplier", 1.0f).asFloat());
	}
	if (n == "restrict_sun") {
		return make_unique<RestrictSunGoal>(ctx);
	}
	if (n == "look_at_player" || n == "look_at_entity" || n == "look_at_target") {
		return make_unique<LookAtEntityGoal>(ctx,
			p.get("look_distance", 8.0f).asFloat(),
			p.get("probability", 0.02f).asFloat());
	}
	if (n == "random_look_around") {
		return make_unique<RandomLookAroundGoal>(ctx);
	}
	if (n == "tempt") {
		std::vector<std::string> items;
		extractStringList(p["items"], items);
		return make_unique<TemptGoal>(ctx,
			p.get("speed_multiplier", 1.0f).asFloat(),
			items,
			p.get("within_radius", 10.0f).asFloat());
	}
	if (n == "breed") {
		return make_unique<BreedGoal>(ctx, p.get("speed_multiplier", 1.0f).asFloat());
	}
	if (n == "follow_parent") {
		return make_unique<FollowParentGoal>(ctx, p.get("speed_multiplier", 1.1f).asFloat());
	}
	if (n == "eat_block") {
		return make_unique<EatBlockGoal>(ctx);
	}
	if (n == "open_door") {
		return make_unique<DoorInteractGoal>(ctx, true, false, Goal::MOVE_CONTROL);
	}
	if (n == "break_door") {
		return make_unique<DoorInteractGoal>(ctx, false, true, Goal::MOVE_CONTROL);
	}
	if (n == "restrict_open_door") {
		return make_unique<RestrictOpenDoorGoal>(ctx);
	}
	if (n == "move_towards_restriction") {
		return make_unique<MoveTowardsTargetGoal>(ctx, p.get("speed_multiplier", 1.0f).asFloat(), 32.0f, true);
	}
	if (n == "move_towards_target") {
		return make_unique<MoveTowardsTargetGoal>(ctx, p.get("speed_multiplier", 1.0f).asFloat(), p.get("within_radius", 32.0f).asFloat(), false);
	}
	if (n == "move_indoors" || n == "move_through_village" || n == "play") {
		return make_unique<SimpleBehaviorGoal>(ctx, 0, SimpleBehaviorMode::Disabled, p.get("speed_multiplier", 1.0f).asFloat());
	}
	if (n == "avoid_mob_type") {
		std::vector<AvoidMobRule> rules;
		if (p.isMember("entity_types") && p["entity_types"].isArray()) {
			for (Json::ArrayIndex idx = 0; idx < p["entity_types"].size(); ++idx) {
				const Json::Value& et = p["entity_types"][idx];
				AvoidMobRule rule;
				extractFamiliesFromFilter(et["filters"], rule.families);
				rule.maxDist = et.get("max_dist", 6.0f).asFloat();
				rule.walkMult = et.get("walk_speed_multiplier", 1.0f).asFloat();
				rule.sprintMult = et.get("sprint_speed_multiplier", 1.2f).asFloat();
				if (!rule.families.empty()) {
					rules.push_back(std::move(rule));
				}
			}
		}
		return make_unique<AvoidMobTypeGoal>(ctx, rules);
	}
	if (n == "melee_attack") {
		return make_unique<MeleeAttackGoal>(ctx,
			p.get("speed_multiplier", 1.0f).asFloat(),
			p.get("reach_multiplier", 1.0f).asFloat(),
			p.get("track_target", false).asBool());
	}
	if (n == "ranged_attack") {
		const float fallbackInterval = p.get("attack_interval", 0.0f).asFloat();
		const float intervalMin = p.isMember("attack_interval_min")
			? p["attack_interval_min"].asFloat()
			: (fallbackInterval > 0.0f ? fallbackInterval : 1.0f);
		const float intervalMax = p.isMember("attack_interval_max")
			? p["attack_interval_max"].asFloat()
			: (fallbackInterval > 0.0f ? fallbackInterval : 3.0f);
		return make_unique<RangedAttackGoal>(ctx,
			intervalMin,
			intervalMax,
			p.get("attack_radius", 15.0f).asFloat(),
			p.get("burst_shots", 1).asInt(),
			p.get("burst_interval", 0.25f).asFloat());
	}
	if (n == "swell") {
		return make_unique<SwellGoal>(ctx,
			p.get("start_distance", 2.0f).asFloat(),
			p.get("stop_distance", 6.0f).asFloat());
	}
	if (n == "leap_at_target") {
		return make_unique<LeapAtTargetGoal>(ctx, p.get("yd", 0.4f).asFloat());
	}
	if (n == "stay_while_sitting") {
		return make_unique<SitGoal>(ctx);
	}
	if (n == "follow_owner") {
		return make_unique<FollowOwnerGoal>(ctx,
			p.get("speed_multiplier", 1.0f).asFloat(),
			p.get("start_distance", 10.0f).asFloat(),
			p.get("stop_distance", 2.0f).asFloat());
	}
	if (n == "beg") {
		return make_unique<SimpleBehaviorGoal>(ctx, Goal::LOOK_CONTROL, SimpleBehaviorMode::Beg, 1.0f);
	}
	if (n == "ocelotattack") {
		return make_unique<MeleeAttackGoal>(ctx, p.get("sprint_speed_multiplier", 1.33f).asFloat(), 1.0f, true);
	}
	if (n == "raid_garden") {
		std::vector<std::string> blocks;
		if (p.isMember("blocks") && p["blocks"].isArray()) {
			for (Json::ArrayIndex idx = 0; idx < p["blocks"].size(); ++idx) {
				if (p["blocks"][idx].isString()) blocks.push_back(p["blocks"][idx].asString());
			}
		}
		return make_unique<RaidGardenGoal>(ctx,
			p.get("speed_multiplier", 1.0f).asFloat(),
			p.get("search_range", 16).asInt(),
			p.get("goal_radius", 0.8f).asFloat(),
			blocks);
	}
	if (n == "ocelot_sit_on_block") {
		return make_unique<OcelotSitOnBlockGoal>(ctx, p.get("speed_multiplier", 0.8f).asFloat());
	}
	if (n == "harvest_farm_block" || n == "receive_love") {
		return make_unique<SimpleBehaviorGoal>(ctx, 0, SimpleBehaviorMode::Disabled, p.get("speed_multiplier", 1.0f).asFloat());
	}
	if (n == "stomp_attack") {
		return make_unique<MeleeAttackGoal>(ctx, p.get("speed_multiplier", 1.25f).asFloat(), 1.15f, true, true);
	}
	if (n == "offer_flower" || n == "take_flower" || n == "make_love" ||
	    n == "mount_pathing" || n == "find_mount") {
		return make_unique<SimpleBehaviorGoal>(ctx, 0, SimpleBehaviorMode::Disabled, p.get("speed_multiplier", 1.0f).asFloat());
	}
	if (n == "player_ride_tamed") {
		return make_unique<SimpleBehaviorGoal>(ctx, Goal::MOVE_CONTROL | Goal::LOOK_CONTROL, SimpleBehaviorMode::PlayerRideTamed, p.get("speed_multiplier", 1.0f).asFloat());
	}
	if (n == "controlled_by_player") {
		return make_unique<SimpleBehaviorGoal>(ctx, Goal::MOVE_CONTROL | Goal::LOOK_CONTROL | Goal::JUMP_CONTROL, SimpleBehaviorMode::ControlledByPlayer, 1.0f);
	}
	if (n == "run_around_like_crazy") {
		return make_unique<SimpleBehaviorGoal>(ctx, Goal::MOVE_CONTROL, SimpleBehaviorMode::RunAroundLikeCrazy, p.get("speed_multiplier", 1.2f).asFloat());
	}
	if (n == "slime_float") {
		return make_unique<SlimeFloatGoal>(ctx);
	}
	if (n == "slime_attack") {
		return make_unique<SlimeAttackGoal>(ctx);
	}
	if (n == "slime_random_direction") {
		return make_unique<SlimeRandomDirectionGoal>(ctx);
	}
	if (n == "slime_keep_on_jumping") {
		return make_unique<SlimeKeepOnJumpingGoal>(ctx);
	}
	if (n == "silverfish_wake_up_friends") {
		return make_unique<SilverfishWakeUpFriendsGoal>(ctx);
	}
	if (n == "silverfish_merge_with_stone") {
		return make_unique<SilverfishMergeWithStoneGoal>(ctx);
	}
	if (n == "squid_idle" || n == "squid_dive" || n == "squid_flee" ||
	    n == "squid_move_away_from_ground" || n == "squid_out_of_water" ||
	    n == "skeleton_horse_trap") {
		return make_unique<SimpleBehaviorGoal>(ctx, 0, SimpleBehaviorMode::Disabled, 1.0f);
	}
	if (n == "nearest_attackable_target") {
		std::vector<std::string> fams;
		std::vector<std::string> excludedFams;
		bool hasDist = p.isMember("within_radius");
		float maxDist = hasDist ? p["within_radius"].asFloat() : 16.0f;
		if (p.isMember("entity_types") && p["entity_types"].isArray()) {
			for (Json::ArrayIndex i = 0; i < p["entity_types"].size(); ++i) {
				const Json::Value& et = p["entity_types"][i];
				extractFamiliesFromFilter(et["filters"], fams);
				extractExcludedFamiliesFromFilter(et["filters"], excludedFams);
				if (et.isMember("max_dist")) {
					float d = et["max_dist"].asFloat();
					maxDist = hasDist ? std::max(maxDist, d) : d;
					hasDist = true;
				} else if (et.isMember("within_default")) {
					float d = et["within_default"].asFloat();
					maxDist = hasDist ? std::max(maxDist, d) : d;
					hasDist = true;
				}
			}
		}
		if (fams.empty()) fams.push_back("player");
		return make_unique<NearestAttackableTargetGoal>(ctx, fams, maxDist, p.get("must_see", true).asBool(), excludedFams);
	}
	if (n == "hurt_by_target") {
		std::vector<std::string> excludedFams;
		if (p.isMember("entity_types")) {
			const Json::Value& ets = p["entity_types"];
			if (ets.isObject()) {
				extractExcludedFamiliesFromFilter(ets["filters"], excludedFams);
			} else if (ets.isArray()) {
				for (Json::ArrayIndex i = 0; i < ets.size(); ++i) {
					extractExcludedFamiliesFromFilter(ets[i]["filters"], excludedFams);
				}
			}
		}
		return make_unique<HurtByTargetGoal>(ctx, p.get("alert_same_type", false).asBool(), excludedFams);
	}
	if (n == "owner_hurt_by_target") {
		return make_unique<OwnerHurtTargetGoal>(ctx, true);
	}
	if (n == "owner_hurt_target") {
		return make_unique<OwnerHurtTargetGoal>(ctx, false);
	}
	if (n == "defend_village_target") {
		return make_unique<NearestAttackableTargetGoal>(ctx, std::vector<std::string>{ "monster" }, 16.0f, true, std::vector<std::string>{ "creeper" });
	}

	return make_unique<SimpleBehaviorGoal>(ctx, 0, SimpleBehaviorMode::Disabled, 1.0f);
}
