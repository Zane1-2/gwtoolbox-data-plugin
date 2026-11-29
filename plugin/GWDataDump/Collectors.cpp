#include <stl.h>

#include "Collectors.h"

#include <GWCA/Constants/Constants.h>
#include <GWCA/Constants/Maps.h>
#include <GWCA/Constants/Skills.h>
#include <GWCA/Context/AccountContext.h>
#include <GWCA/Context/CharContext.h>
#include <GWCA/Context/GameContext.h>
#include <GWCA/Context/GuildContext.h>
#include <GWCA/Context/TradeContext.h>
#include <GWCA/Context/WorldContext.h>
#include <GWCA/GameContainers/Array.h>
#include <GWCA/GameContainers/GamePos.h>
#include <GWCA/GameEntities/Agent.h>
#include <GWCA/GameEntities/Attribute.h>
#include <GWCA/GameEntities/Camera.h>
#include <GWCA/GameEntities/Friendslist.h>
#include <GWCA/GameEntities/Guild.h>
#include <GWCA/GameEntities/Hero.h>
#include <GWCA/GameEntities/Item.h>
#include <GWCA/GameEntities/Map.h>
#include <GWCA/GameEntities/NPC.h>
#include <GWCA/GameEntities/Party.h>
#include <GWCA/GameEntities/Player.h>
#include <GWCA/GameEntities/Quest.h>
#include <GWCA/GameEntities/Skill.h>
#include <GWCA/GameEntities/Title.h>
#include <GWCA/Managers/AgentMgr.h>
#include <GWCA/Managers/CameraMgr.h>
#include <GWCA/Managers/EffectMgr.h>
#include <GWCA/Managers/FriendListMgr.h>
#include <GWCA/Managers/ItemMgr.h>
#include <GWCA/Managers/MapMgr.h>
#include <GWCA/Managers/MerchantMgr.h>
#include <GWCA/Managers/PartyMgr.h>
#include <GWCA/Managers/QuestMgr.h>
#include <GWCA/Managers/SkillbarMgr.h>

#include <unordered_map>

namespace gwdd {

namespace {

constexpr int kSchemaVersion = 2;
constexpr const char* kPluginVersion = "0.2.0";
constexpr const char* kToolboxTarget = "8.34";

bool InGame()
{
    return GW::Map::GetIsMapLoaded() && GW::Map::GetInstanceType() != GW::Constants::InstanceType::Loading && GW::Agents::GetControlledCharacter();
}

void WritePos(JsonWriter& w, const char* key, float x, float y, float z)
{
    w.Key(key).BeginObject().Field("x", x).Field("y", y).Field("z", z).EndObject();
}

void WriteHeader(DumpJob& job)
{
    job.w().Field("type", "gwdatadump")
        .Field("schema_version", kSchemaVersion)
        .Field("plugin_version", kPluginVersion)
        .Field("toolbox_target", kToolboxTarget)
        .Field("category", job.category().c_str())
        .Field("created_local", LocalTimestamp("%Y-%m-%dT%H:%M:%S").c_str())
        .Field("map_id", GW::Map::GetMapID())
        .Field("instance_type", GW::Map::GetInstanceType())
        .Field("instance_time_ms", GW::Map::GetInstanceTime());
}

void WriteSkillbar(JsonWriter& w, const GW::Skillbar* bar)
{
    w.BeginObject().Field("agent_id", bar->agent_id).Field("disabled", bar->disabled).Key("skills").BeginArray();
    for (const auto& slot : bar->skills) {
        w.BeginObject()
            .Field("skill_id", slot.skill_id)
            .Field("recharge_remaining_ms", slot.GetRecharge())
            .Field("adrenaline_a", slot.adrenaline_a)
            .Field("adrenaline_b", slot.adrenaline_b)
            .Field("event", slot.event)
            .EndObject();
    }
    w.EndArray().EndObject();
}

void WriteEffects(JsonWriter& w, const GW::AgentEffects& agent_effects)
{
    w.Key("effects").BeginArray();
    for (const auto& effect : agent_effects.effects) {
        w.BeginObject()
            .Field("skill_id", effect.skill_id)
            .Field("effect_id", effect.effect_id)
            .Field("attribute_level", effect.attribute_level)
            .Field("caster_agent_id", effect.agent_id)
            .Field("duration_s", effect.duration)
            .Field("remaining_ms", static_cast<uint32_t>(effect.GetTimeRemaining()))
            .EndObject();
    }
    w.EndArray();
    w.Key("buffs").BeginArray();
    for (const auto& buff : agent_effects.buffs) {
        w.BeginObject()
            .Field("skill_id", buff.skill_id)
            .Field("buff_id", buff.buff_id)
            .Field("target_agent_id", buff.target_agent_id)
            .EndObject();
    }
    w.EndArray();
}

void WriteLivingFields(DumpJob& job, const GW::AgentLiving* living)
{
    auto& w = job.w();
    w.Field("primary", living->primary)
        .Field("secondary", living->secondary)
        .Field("level", living->level)
        .Field("team_id", living->team_id)
        .Field("allegiance", living->allegiance)
        .Field("hp_fraction", living->hp)
        .Field("max_hp", living->max_hp)
        .Field("hp_pips", living->hp_pips)
        .Field("energy_fraction", living->energy)
        .Field("max_energy", living->max_energy)
        .Field("energy_regen", living->energy_regen)
        .Field("player_number", living->player_number)
        .Field("agent_model_type", living->agent_model_type)
        .Field("transmog_npc_id", living->transmog_npc_id)
        .Field("login_number", living->login_number)
        .Field("is_player", living->IsPlayer())
        .Field("weapon_type", living->weapon_type)
        .Field("weapon_item_type", living->weapon_item_type)
        .Field("offhand_item_type", living->offhand_item_type)
        .Field("weapon_item_id", living->weapon_item_id)
        .Field("offhand_item_id", living->offhand_item_id)
        .Field("weapon_attack_speed", living->weapon_attack_speed)
        .Field("attack_speed_modifier", living->attack_speed_modifier)
        .Field("current_skill", living->skill)
        .Field("effects_bitmap", living->effects)
        .Field("model_state", living->model_state)
        .Field("type_map", living->type_map)
        .Field("dagger_status", living->dagger_status)
        .Field("animation_id", living->animation_id)
        .Field("animation_code", living->animation_code)
        .Field("animation_speed", living->animation_speed)
        .Key("flags").BeginObject()
            .Field("alive", living->GetIsAlive())
            .Field("dead", living->GetIsDead())
            .Field("bleeding", living->GetIsBleeding())
            .Field("conditioned", living->GetIsConditioned())
            .Field("crippled", living->GetIsCrippled())
            .Field("deep_wounded", living->GetIsDeepWounded())
            .Field("poisoned", living->GetIsPoisoned())
            .Field("enchanted", living->GetIsEnchanted())
            .Field("hexed", living->GetIsHexed())
            .Field("degen_hexed", living->GetIsDegenHexed())
            .Field("weapon_spelled", living->GetIsWeaponSpelled())
            .Field("in_combat_stance", living->GetInCombatStance())
            .Field("has_quest", living->GetHasQuest())
            .Field("female", living->GetIsFemale())
            .Field("boss", living->GetHasBossGlow())
            .Field("spawned", living->GetIsSpawned())
            .Field("knocked_down", living->GetIsKnockedDown())
            .Field("moving", living->GetIsMoving())
            .Field("attacking", living->GetIsAttacking())
            .Field("casting", living->GetIsCasting())
            .Field("idle", living->GetIsIdle())
        .EndObject();
    if (living->IsPlayer()) {
        w.Field("name", WideToUtf8(GW::Agents::GetPlayerNameByLoginNumber(living->login_number), 64).c_str());
    }
    else {
        job.EncodedField("name_enc", GW::Agents::GetAgentEncName(living));
    }
}

bool CollectCharacter(DumpJob& job, std::string& error)
{
    const auto* character = GW::GetCharContext();
    const auto* world = GW::GetWorldContext();
    const auto* account = GW::GetAccountContext();
    const auto* agent = GW::Agents::GetControlledCharacter();
    if (!character || !world || !agent) {
        error = "Kein Charakter geladen.";
        return false;
    }
    auto& w = job.w();
    w.Key("character").BeginObject()
        .Field("name", WideToUtf8(character->player_name, _countof(character->player_name)).c_str())
        .Field("player_number", character->player_number)
        .Field("agent_id", agent->agent_id)
        .Field("district_number", character->district_number)
        .Field("language", character->language)
        .EndObject();

    w.Key("agent").BeginObject();
    WritePos(w, "pos", agent->pos.x, agent->pos.y, agent->z);
    w.Field("plane", agent->plane).Field("rotation", agent->rotation_angle);
    WriteLivingFields(job, agent);
    w.EndObject();

    w.Key("progress").BeginObject()
        .Field("level", world->level)
        .Field("experience", world->experience)
        .Field("morale", world->morale)
        .Field("current_skill_points", world->current_skill_points)
        .Field("total_earned_skill_points", world->total_earned_skill_points)
        .Field("equipment_status", world->equipment_status)
        .Key("faction").BeginObject()
            .Key("kurzick").BeginObject().Field("current", world->current_kurzick).Field("total_earned", world->total_earned_kurzick).Field("max", world->max_kurzick).EndObject()
            .Key("luxon").BeginObject().Field("current", world->current_luxon).Field("total_earned", world->total_earned_luxon).Field("max", world->max_luxon).EndObject()
            .Key("imperial").BeginObject().Field("current", world->current_imperial).Field("total_earned", world->total_earned_imperial).Field("max", world->max_imperial).EndObject()
            .Key("balthazar").BeginObject().Field("current", world->current_balth).Field("max", world->max_balth).EndObject()
        .EndObject()
        .EndObject();

    w.Key("attributes").BeginArray();
    for (const auto& party_attribute : world->attributes) {
        if (party_attribute.agent_id != agent->agent_id) {
            continue;
        }
        for (const auto& attribute : party_attribute.attribute) {
            if (attribute.level_base == 0 && attribute.level == 0) {
                continue;
            }
            w.BeginObject()
                .Field("attribute_id", attribute.id)
                .Field("level_base", attribute.level_base)
                .Field("level", attribute.level)
                .FieldU32OrNull("increment_points", attribute.increment_points)
                .FieldU32OrNull("decrement_points", attribute.decrement_points)
                .EndObject();
        }
    }
    w.EndArray();

    w.Key("skillbar");
    if (const auto* bar = GW::SkillbarMgr::GetPlayerSkillbar(); bar && bar->IsValid()) {
        WriteSkillbar(w, bar);
    }
    else {
        w.Null();
    }

    w.Key("own_effects").BeginObject();
    if (const auto* party_effects = GW::Effects::GetPartyEffectsArray()) {
        for (const auto& agent_effects : *party_effects) {
            if (agent_effects.agent_id == agent->agent_id) {
                WriteEffects(w, agent_effects);
            }
        }
    }
    w.EndObject();

    w.Key("titles").BeginArray();
    for (uint32_t title_id = 0; title_id < world->titles.size(); title_id++) {
        const auto& title = world->titles[title_id];
        w.BeginObject()
            .Field("title_id", title_id)
            .Field("current_points", title.current_points)
            .FieldU32OrNull("current_tier_index", title.current_title_tier_index)
            .FieldU32OrNull("points_needed_current_rank", title.points_needed_current_rank)
            .FieldU32OrNull("next_tier_index", title.next_title_tier_index)
            .FieldU32OrNull("points_needed_next_rank", title.points_needed_next_rank)
            .Field("max_rank", title.max_title_rank)
            .Field("props", title.props)
            .Field("percentage_based", (title.props & 1) != 0)
            .EndObject();
    }
    w.EndArray();

    w.Key("learned_character_skills").BeginArray();
    for (const auto id : SetBitIndices(world->unlocked_character_skills, world->unlocked_character_skills.size())) {
        w.UInt(id);
    }
    w.EndArray();
    w.Key("unlocked_account_skills").BeginArray();
    if (account) {
        for (const auto id : SetBitIndices(account->unlocked_account_skills, account->unlocked_account_skills.size())) {
            w.UInt(id);
        }
    }
    w.EndArray();

    w.Key("vanquished_areas").BeginArray();
    for (const auto map_id : world->vanquished_areas) {
        w.UInt(map_id);
    }
    w.EndArray();
    return true;
}

bool CollectAgents(DumpJob& job, std::string& error)
{
    const auto* agents = GW::Agents::GetAgentArray();
    const auto* me = GW::Agents::GetControlledCharacter();
    if (!agents || !me) {
        error = "Keine Agenten geladen.";
        return false;
    }
    std::unordered_map<uint32_t, const GW::AgentEffects*> effects_by_agent;
    if (const auto* party_effects = GW::Effects::GetPartyEffectsArray()) {
        for (const auto& agent_effects : *party_effects) {
            effects_by_agent[agent_effects.agent_id] = &agent_effects;
        }
    }

    auto& w = job.w();
    w.Field("controlled_agent_id", GW::Agents::GetControlledCharacterId())
        .Field("target_id", GW::Agents::GetTargetId())
        .Field("observing_id", GW::Agents::GetObservingId())
        .Field("players_in_instance", GW::Agents::GetAmountOfPlayersInInstance());
    w.Key("agents").BeginArray();
    for (const auto* agent : *agents) {
        if (!agent) {
            continue;
        }
        const float dx = agent->pos.x - me->pos.x;
        const float dy = agent->pos.y - me->pos.y;
        w.BeginObject()
            .Field("agent_id", agent->agent_id)
            .Field("type", agent->type)
            .Field("kind", agent->GetIsLivingType() ? "living" : agent->GetIsItemType() ? "item" : agent->GetIsGadgetType() ? "gadget" : "other");
        WritePos(w, "pos", agent->pos.x, agent->pos.y, agent->z);
        w.Field("plane", agent->plane)
            .Field("distance", std::sqrt(dx * dx + dy * dy))
            .Field("rotation", agent->rotation_angle)
            .Field("velocity_x", agent->move_x)
            .Field("velocity_y", agent->move_y)
            .Field("name_properties", static_cast<uint32_t>(agent->name_properties));
        if (const auto* living = agent->GetAsAgentLiving()) {
            WriteLivingFields(job, living);
            if (const auto found = effects_by_agent.find(agent->agent_id); found != effects_by_agent.end()) {
                WriteEffects(w, *found->second);
            }
        }
        else if (const auto* item = agent->GetAsAgentItem()) {
            w.Field("item_id", item->item_id).Field("owner", item->owner).Field("extra_type", item->extra_type);
            if (const auto* item_data = GW::Items::GetItemById(item->item_id)) {
                w.Field("model_id", item_data->model_id).Field("quantity", item_data->quantity);
                job.EncodedField("name_enc", item_data->complete_name_enc ? item_data->complete_name_enc : item_data->name_enc);
            }
        }
        else if (const auto* gadget = agent->GetAsAgentGadget()) {
            w.Field("gadget_id", gadget->gadget_id).Field("extra_type", gadget->extra_type);
        }
        w.EndObject();
    }
    w.EndArray();
    return true;
}

bool CollectParty(DumpJob& job, std::string& error)
{
    const auto* party = GW::PartyMgr::GetPartyInfo();
    const auto* world = GW::GetWorldContext();
    if (!party || !world) {
        error = "Keine Gruppe geladen.";
        return false;
    }
    auto& w = job.w();
    w.Field("party_id", party->party_id)
        .Field("size", GW::PartyMgr::GetPartySize())
        .Field("player_count", GW::PartyMgr::GetPartyPlayerCount())
        .Field("hero_count", GW::PartyMgr::GetPartyHeroCount())
        .Field("henchman_count", GW::PartyMgr::GetPartyHenchmanCount())
        .Field("hard_mode", GW::PartyMgr::GetIsPartyInHardMode())
        .Field("hard_mode_unlocked", GW::PartyMgr::GetIsHardModeUnlocked())
        .Field("defeated", GW::PartyMgr::GetIsPartyDefeated())
        .Field("loaded", GW::PartyMgr::GetIsPartyLoaded())
        .Field("i_am_leader", GW::PartyMgr::GetIsLeader());

    w.Key("players").BeginArray();
    for (const auto& player : party->players) {
        w.BeginObject()
            .Field("login_number", player.login_number)
            .Field("agent_id", GW::Agents::GetAgentIdByLoginNumber(player.login_number))
            .Field("called_target_id", player.calledTargetId)
            .Field("connected", player.connected())
            .Field("ticked", player.ticked())
            .Field("name", WideToUtf8(GW::Agents::GetPlayerNameByLoginNumber(player.login_number), 64).c_str())
            .EndObject();
    }
    w.EndArray();

    w.Key("heroes").BeginArray();
    for (const auto& hero : party->heroes) {
        w.BeginObject()
            .Field("agent_id", hero.agent_id)
            .Field("owner_login_number", hero.owner_player_id)
            .Field("hero_id", hero.hero_id)
            .Field("level", hero.level);
        if (const auto* info = GW::PartyMgr::GetHeroInfo(hero.hero_id)) {
            w.Field("name", WideToUtf8(info->name, _countof(info->name)).c_str()).Field("primary", info->primary).Field("secondary", info->secondary);
        }
        w.EndObject();
    }
    w.EndArray();

    w.Key("henchmen").BeginArray();
    for (const auto& henchman : party->henchmen) {
        w.BeginObject().Field("agent_id", henchman.agent_id).Field("profession", henchman.profession).Field("level", henchman.level);
        job.EncodedField("name_enc", GW::Agents::GetAgentEncName(henchman.agent_id));
        w.EndObject();
    }
    w.EndArray();

    w.Key("others").BeginArray();
    for (const auto agent_id : party->others) {
        w.UInt(agent_id);
    }
    w.EndArray();

    w.Key("skillbars").BeginArray();
    if (const auto* bars = GW::SkillbarMgr::GetSkillbarArray()) {
        for (const auto& bar : *bars) {
            if (bar.IsValid()) {
                WriteSkillbar(w, &bar);
            }
        }
    }
    w.EndArray();

    w.Key("account_heroes").BeginArray();
    for (const auto& info : world->hero_info) {
        w.BeginObject()
            .Field("hero_id", info.hero_id)
            .Field("agent_id", info.agent_id)
            .Field("level", info.level)
            .Field("primary", info.primary)
            .Field("secondary", info.secondary)
            .Field("name", WideToUtf8(info.name, _countof(info.name)).c_str())
            .EndObject();
    }
    w.EndArray();
    return true;
}

void WriteAreaInfo(DumpJob& job, const GW::AreaInfo* area)
{
    job.w().Field("campaign", area->campaign)
        .Field("continent", area->continent)
        .Field("region", area->region)
        .Field("region_type", area->type)
        .Field("flags", area->flags)
        .Field("min_party_size", area->min_party_size)
        .Field("max_party_size", area->max_party_size)
        .Field("min_player_size", area->min_player_size)
        .Field("max_player_size", area->max_player_size)
        .Field("controlled_outpost_id", area->controlled_outpost_id)
        .Field("fraction_mission", area->fraction_mission)
        .Field("min_level", area->min_level)
        .Field("max_level", area->max_level)
        .Field("needed_pq", area->needed_pq)
        .Field("mission_maps_to", area->mission_maps_to)
        .Field("icon_x", area->x)
        .Field("icon_y", area->y)
        .Field("file_id", area->file_id)
        .Field("mission_chronology", area->mission_chronology)
        .Field("ha_map_chronology", area->ha_map_chronology);
    job.EncodedIdField("name_enc", area->name_id);
}

bool CollectMap(DumpJob& job, std::string&)
{
    auto& w = job.w();
    const auto map_id = GW::Map::GetMapID();
    w.Field("loaded", GW::Map::GetIsMapLoaded())
        .Field("map_id", map_id)
        .Field("region", GW::Map::GetRegion())
        .Field("language", GW::Map::GetLanguage())
        .Field("district", GW::Map::GetDistrict())
        .Field("district_count", static_cast<uint32_t>(GW::Map::GetDistrictCount()))
        .Field("observing", GW::Map::GetIsObserving())
        .Field("in_cinematic", GW::Map::GetIsInCinematic())
        .Field("foes_killed", GW::Map::GetFoesKilled())
        .Field("foes_to_kill", GW::Map::GetFoesToKill());
    w.Key("area");
    if (const auto* area = GW::Map::GetMapInfo(map_id)) {
        w.BeginObject();
        WriteAreaInfo(job, area);
        w.EndObject();
    }
    else {
        w.Null();
    }
    return true;
}

bool CollectMaps(DumpJob& job, std::string&)
{
    auto& w = job.w();
    w.Key("maps").BeginArray();
    for (uint32_t id = 1; id < static_cast<uint32_t>(GW::Constants::MapID::Count); id++) {
        const auto map_id = static_cast<GW::Constants::MapID>(id);
        const auto* area = GW::Map::GetMapInfo(map_id);
        if (!area) {
            continue;
        }
        w.BeginObject().Field("map_id", id).Field("unlocked", GW::Map::GetIsMapUnlocked(map_id));
        WriteAreaInfo(job, area);
        w.EndObject();
    }
    w.EndArray();
    return true;
}

bool CollectSkills(DumpJob& job, std::string&)
{
    auto& w = job.w();
    const uint32_t count = GW::SkillbarMgr::GetSkillCount();
    w.Field("skill_count", count);
    w.Key("skills").BeginArray();
    for (uint32_t id = 1; id < count; id++) {
        const auto skill_id = static_cast<GW::Constants::SkillID>(id);
        const auto* skill = GW::SkillbarMgr::GetSkillConstantData(skill_id);
        if (!skill || skill->skill_id != skill_id) {
            continue;
        }
        w.BeginObject()
            .Field("skill_id", id)
            .Field("campaign", skill->campaign)
            .Field("type", skill->type)
            .Field("profession", skill->profession)
            .Field("attribute", skill->attribute)
            .Field("elite", skill->IsElite())
            .Field("pve_only", skill->IsPvE())
            .Field("pvp_version", skill->IsPvP())
            .Field("playable", skill->IsPlayable())
            .Field("touch_range", skill->IsTouchRange())
            .Field("half_range", skill->IsHalfRange())
            .Field("energy_cost", skill->GetEnergyCost())
            .Field("adrenaline", skill->adrenaline)
            .Field("activation_s", skill->activation)
            .Field("aftercast_s", skill->aftercast)
            .Field("recharge_s", skill->recharge)
            .Field("overcast", skill->overcast)
            .Field("duration0", skill->duration0)
            .Field("duration15", skill->duration15)
            .Field("scale0", skill->scale0)
            .Field("scale15", skill->scale15)
            .Field("bonus_scale0", skill->bonusScale0)
            .Field("bonus_scale15", skill->bonusScale15)
            .Field("aoe_range", skill->aoe_range)
            .Field("const_effect", skill->const_effect)
            .Field("target", skill->target)
            .Field("combo", skill->combo)
            .Field("combo_req", skill->combo_req)
            .Field("weapon_req", skill->weapon_req)
            .Field("condition", skill->condition)
            .Field("effect1", skill->effect1)
            .Field("effect2", skill->effect2)
            .Field("special", skill->special)
            .Field("title", skill->title)
            .Field("skill_id_pvp", skill->skill_id_pvp)
            .Field("skill_arguments", skill->skill_arguments)
            .Field("icon_file_id", skill->icon_file_id)
            .Field("learnt", GW::SkillbarMgr::GetIsSkillLearnt(skill_id))
            .Field("unlocked", GW::SkillbarMgr::GetIsSkillUnlocked(skill_id));
        job.EncodedIdField("name_enc", skill->name);
        job.EncodedIdField("concise_enc", skill->concise);
        job.EncodedIdField("description_enc", skill->description);
        w.EndObject();
    }
    w.EndArray();
    return true;
}

void WriteItem(DumpJob& job, const GW::Item* item)
{
    auto& w = job.w();
    w.BeginObject()
        .Field("item_id", item->item_id)
        .Field("slot", item->slot)
        .Field("model_id", item->model_id)
        .Field("model_file_id", item->model_file_id)
        .Field("type", item->type)
        .Field("quantity", item->quantity)
        .Field("value", item->value)
        .Field("interaction", item->interaction)
        .Field("equipped", item->equipped)
        .Field("profession", item->profession)
        .Field("item_formula", item->item_formula)
        .Field("stackable", item->GetIsStackable())
        .Field("inscribable", item->GetIsInscribable())
        .Field("material", item->GetIsMaterial())
        .Key("dye").BeginObject()
            .Field("tint", item->dye.dye_tint)
            .Field("dye1", static_cast<uint32_t>(item->dye.dye1))
            .Field("dye2", static_cast<uint32_t>(item->dye.dye2))
            .Field("dye3", static_cast<uint32_t>(item->dye.dye3))
            .Field("dye4", static_cast<uint32_t>(item->dye.dye4))
        .EndObject();
    w.Key("modifiers").BeginArray();
    if (item->mod_struct) {
        for (uint32_t i = 0; i < item->mod_struct_size; i++) {
            const auto& modifier = item->mod_struct[i];
            w.BeginObject()
                .Field("raw", modifier.mod)
                .Field("identifier", modifier.identifier())
                .Field("arg1", modifier.arg1())
                .Field("arg2", modifier.arg2())
                .EndObject();
        }
    }
    w.EndArray();
    job.EncodedField("name_enc", item->complete_name_enc ? item->complete_name_enc : item->name_enc);
    job.EncodedField("info_enc", item->info_string);
    w.EndObject();
}

bool CollectInventory(DumpJob& job, std::string& error)
{
    const auto* inventory = GW::Items::GetInventory();
    if (!inventory) {
        error = "Inventar nicht geladen.";
        return false;
    }
    auto& w = job.w();
    w.Field("gold_character", GW::Items::GetGoldAmountOnCharacter())
        .Field("gold_storage", GW::Items::GetGoldAmountInStorage())
        .Field("storage_panes_unlocked", inventory->storage_panes_unlocked)
        .Field("material_storage_stack_size", GW::Items::GetMaterialStorageStackSize());
    w.Key("bags").BeginArray();
    for (auto bag_id = GW::Constants::Bag::Backpack; bag_id < GW::Constants::Bag::Max; ++bag_id) {
        const auto* bag = GW::Items::GetBag(bag_id);
        if (!bag) {
            continue;
        }
        w.BeginObject()
            .Field("bag_id", bag_id)
            .Field("bag_type", bag->bag_type)
            .Field("items_count", bag->items_count)
            .Field("slots", bag->items.size())
            .Field("container_item", bag->container_item);
        w.Key("items").BeginArray();
        for (const auto* item : bag->items) {
            if (item) {
                WriteItem(job, item);
            }
        }
        w.EndArray();
        w.EndObject();
    }
    w.EndArray();
    w.Key("weapon_sets").BeginArray();
    for (const auto& set : inventory->weapon_sets) {
        w.BeginObject()
            .Field("weapon_item_id", set.weapon ? set.weapon->item_id : 0u)
            .Field("offhand_item_id", set.offhand ? set.offhand->item_id : 0u)
            .EndObject();
    }
    w.EndArray();
    return true;
}

bool CollectQuests(DumpJob& job, std::string& error)
{
    const auto* log = GW::QuestMgr::GetQuestLog();
    if (!log) {
        error = "Questlog nicht geladen.";
        return false;
    }
    auto& w = job.w();
    w.Field("active_quest_id", GW::QuestMgr::GetActiveQuestId());
    w.Key("quests").BeginArray();
    for (const auto& quest : *log) {
        w.BeginObject()
            .Field("quest_id", quest.quest_id)
            .Field("log_state", quest.log_state)
            .Field("completed", (quest.log_state & 0x2) != 0)
            .Field("primary", (quest.log_state & 0x20) != 0)
            .Field("current_mission_quest", (quest.log_state & 0x10) != 0)
            .Field("map_from", quest.map_from)
            .Field("map_to", quest.map_to);
        WritePos(w, "marker", quest.marker.x, quest.marker.y, 0.f);
        job.EncodedField("name_enc", quest.name);
        job.EncodedField("location_enc", quest.location);
        job.EncodedField("npc_enc", quest.npc);
        job.EncodedField("description_enc", quest.description);
        job.EncodedField("objectives_enc", quest.objectives);
        w.EndObject();
    }
    w.EndArray();
    return true;
}

bool CollectGuild(DumpJob& job, std::string& error)
{
    const auto* context = GW::GetGuildContext();
    if (!context) {
        error = "Gildendaten nicht geladen.";
        return false;
    }
    auto& w = job.w();
    w.Field("player_guild_index", context->player_guild_index)
        .Field("player_guild_rank", context->player_guild_rank)
        .Field("announcement", WideToUtf8(context->announcement, _countof(context->announcement)).c_str())
        .Field("announcement_author", WideToUtf8(context->announcement_author, _countof(context->announcement_author)).c_str())
        .Field("kurzick_town_count", context->kurzick_town_count)
        .Field("luxon_town_count", context->luxon_town_count);
    w.Key("guilds").BeginArray();
    for (const auto* guild : context->guilds) {
        if (!guild) {
            continue;
        }
        w.BeginObject()
            .Field("index", guild->index)
            .Field("is_player_guild", guild->index == context->player_guild_index)
            .Field("name", WideToUtf8(guild->name, _countof(guild->name)).c_str())
            .Field("tag", WideToUtf8(guild->tag, _countof(guild->tag)).c_str())
            .Field("rank", guild->rank)
            .Field("rating", guild->rating)
            .Field("faction", guild->faction)
            .Field("faction_point", guild->faction_point)
            .Field("qualifier_point", guild->qualifier_point)
            .Field("features", guild->features)
            .EndObject();
    }
    w.EndArray();
    w.Key("roster").BeginArray();
    for (const auto* member : context->player_roster) {
        if (!member) {
            continue;
        }
        w.BeginObject()
            .Field("current_name", WideToUtf8(member->current_name, _countof(member->current_name)).c_str())
            .Field("invited_name", WideToUtf8(member->invited_name, _countof(member->invited_name)).c_str())
            .Field("offline", member->offline)
            .Field("member_type", member->member_type)
            .Field("status", member->status)
            .EndObject();
    }
    w.EndArray();
    return true;
}

bool CollectFriends(DumpJob& job, std::string& error)
{
    const auto* list = GW::FriendListMgr::GetFriendList();
    if (!list) {
        error = "Freundesliste nicht geladen.";
        return false;
    }
    auto& w = job.w();
    w.Field("my_status", GW::FriendListMgr::GetMyStatus())
        .Field("number_of_friends", list->number_of_friend)
        .Field("number_of_ignores", list->number_of_ignore)
        .Field("number_of_partners", list->number_of_partner)
        .Field("number_of_traders", list->number_of_trade);
    w.Key("entries").BeginArray();
    for (const auto* entry : list->friends) {
        if (!entry) {
            continue;
        }
        w.BeginObject()
            .Field("type", entry->type)
            .Field("status", entry->status)
            .Field("alias", WideToUtf8(entry->alias, _countof(entry->alias)).c_str())
            .Field("charname", WideToUtf8(entry->charname, _countof(entry->charname)).c_str())
            .Field("zone_id", entry->zone_id)
            .EndObject();
    }
    w.EndArray();
    return true;
}

void WriteTradePlayer(JsonWriter& w, const char* key, const GW::TradePlayer& player)
{
    w.Key(key).BeginObject().Field("gold", player.gold).Key("items").BeginArray();
    for (const auto& item : player.items) {
        w.BeginObject().Field("item_id", item.item_id).Field("quantity", item.quantity).EndObject();
    }
    w.EndArray().EndObject();
}

bool CollectTrade(DumpJob& job, std::string& error)
{
    const auto* game = GW::GetGameContext();
    const auto* trade = game ? game->trade : nullptr;
    if (!trade) {
        error = "Handelsdaten nicht geladen.";
        return false;
    }
    auto& w = job.w();
    w.Field("flags", trade->flags)
        .Field("initiated", trade->GetIsTradeInitiated())
        .Field("offered", trade->GetIsTradeOffered())
        .Field("accepted", trade->GetIsTradeAccepted());
    WriteTradePlayer(w, "player", trade->player);
    WriteTradePlayer(w, "partner", trade->partner);
    return true;
}

bool CollectMerchant(DumpJob& job, std::string&)
{
    using GW::Merchant::TransactionType;
    const std::pair<const char*, TransactionType> types[] = {
        {"merchant_buy", TransactionType::MerchantBuy},
        {"merchant_sell", TransactionType::MerchantSell},
        {"collector_buy", TransactionType::CollectorBuy},
        {"crafter_buy", TransactionType::CrafterBuy},
        {"trader_buy", TransactionType::TraderBuy},
        {"trader_sell", TransactionType::TraderSell},
        {"skill_trainer", TransactionType::SkillTrainer},
    };
    auto& w = job.w();
    w.Key("windows").BeginObject();
    for (const auto& [name, type] : types) {
        const size_t count = GW::Merchant::GetMerchantItems(type);
        w.Key(name).BeginArray();
        if (count > 0) {
            std::vector<uint32_t> ids(count);
            const size_t filled = GW::Merchant::GetMerchantItems(type, ids.size(), ids.data());
            for (size_t i = 0; i < filled && i < ids.size(); i++) {
                const auto* item = GW::Items::GetItemById(ids[i]);
                if (item) {
                    WriteItem(job, item);
                }
                else {
                    w.BeginObject().Field("item_id", ids[i]).EndObject();
                }
            }
        }
        w.EndArray();
    }
    w.EndObject();
    return true;
}

bool CollectCamera(DumpJob& job, std::string& error)
{
    const auto* camera = GW::CameraMgr::GetCamera();
    if (!camera) {
        error = "Kamera nicht verfuegbar.";
        return false;
    }
    auto& w = job.w();
    w.Field("look_at_agent_id", camera->look_at_agent_id)
        .Field("yaw", camera->yaw)
        .Field("pitch", camera->pitch)
        .Field("distance", camera->distance)
        .Field("max_distance", camera->max_distance)
        .Field("field_of_view", camera->field_of_view)
        .Field("camera_mode", camera->camera_mode)
        .Field("unlocked", GW::CameraMgr::GetCameraUnlock())
        .Field("time_in_map_s", camera->time_in_the_map)
        .Field("time_in_district_s", camera->time_in_the_district);
    WritePos(w, "position", camera->position.x, camera->position.y, camera->position.z);
    WritePos(w, "look_at_target", camera->look_at_target.x, camera->look_at_target.y, camera->look_at_target.z);
    return true;
}

} // namespace

const std::vector<std::string>& Categories()
{
    static const std::vector<std::string> categories = {
        "character", "agents", "party", "map", "inventory", "quests", "guild", "friends", "trade", "merchant", "camera", "skills", "maps",
    };
    return categories;
}

bool IsKnownCategory(const std::string& category)
{
    return std::ranges::find(Categories(), category) != Categories().end();
}

bool Collect(const std::string& category, DumpJob& job, std::string& error)
{
    const bool static_data = category == "skills" || category == "maps";
    if (!static_data && !InGame()) {
        error = "Kein Charakter geladen, bitte nach dem Ladebildschirm erneut versuchen.";
        return false;
    }
    job.w().BeginObject();
    WriteHeader(job);
    if (category == "character") return CollectCharacter(job, error);
    if (category == "agents") return CollectAgents(job, error);
    if (category == "party") return CollectParty(job, error);
    if (category == "map") return CollectMap(job, error);
    if (category == "maps") return CollectMaps(job, error);
    if (category == "skills") return CollectSkills(job, error);
    if (category == "inventory") return CollectInventory(job, error);
    if (category == "quests") return CollectQuests(job, error);
    if (category == "guild") return CollectGuild(job, error);
    if (category == "friends") return CollectFriends(job, error);
    if (category == "trade") return CollectTrade(job, error);
    if (category == "merchant") return CollectMerchant(job, error);
    if (category == "camera") return CollectCamera(job, error);
    error = "Unbekannte Kategorie.";
    return false;
}

} // namespace gwdd
