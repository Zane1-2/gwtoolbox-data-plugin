#include "GWDataDump.h"
#include "JsonWriter.h"

#include <GWCA/Constants/Constants.h>
#include <GWCA/Context/CharContext.h>
#include <GWCA/Context/WorldContext.h>
#include <GWCA/GameContainers/Array.h>
#include <GWCA/GameEntities/Agent.h>
#include <GWCA/GameEntities/Attribute.h>
#include <GWCA/GameEntities/Skill.h>
#include <GWCA/GameEntities/Title.h>
#include <GWCA/Managers/AgentMgr.h>
#include <GWCA/Managers/ChatMgr.h>
#include <GWCA/Managers/MapMgr.h>
#include <GWCA/Managers/SkillbarMgr.h>
#include <GWCA/Utilities/Hook.h>

#include <imgui.h>

#include <cwchar>
#include <ctime>
#include <fstream>
#include <system_error>

namespace {

constexpr int kSchemaVersion = 1;
constexpr const char* kPluginVersion = "0.1.0";
constexpr const char* kToolboxTarget = "8.34";

GW::HookEntry ChatCmd_HookEntry;

std::string WideToUtf8(const wchar_t* text, size_t max_len)
{
    if (!text) {
        return {};
    }
    const auto len = static_cast<int>(wcsnlen(text, max_len));
    if (len == 0) {
        return {};
    }
    const int needed = WideCharToMultiByte(CP_UTF8, 0, text, len, nullptr, 0, nullptr, nullptr);
    if (needed <= 0) {
        return {};
    }
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, len, out.data(), needed, nullptr, nullptr);
    return out;
}

std::wstring Utf8ToWide(const std::string& text)
{
    if (text.empty()) {
        return {};
    }
    const int needed = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (needed <= 0) {
        return {};
    }
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), needed);
    return out;
}

std::string PathToUtf8(const std::filesystem::path& path)
{
    const auto wide = path.wstring();
    return WideToUtf8(wide.c_str(), wide.size());
}

std::string Timestamp(const char* format)
{
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &now);
    char buffer[32];
    std::strftime(buffer, sizeof(buffer), format, &local);
    return buffer;
}

void WriteChatInfo(const std::string& message)
{
    const auto wide = Utf8ToWide("[GWDataDump] " + message);
    GW::Chat::WriteChat(GW::Chat::Channel::CHANNEL_GLOBAL, wide.c_str(), nullptr, true);
}

void WriteHeader(gwdd::JsonWriter& w, const char* category)
{
    w.Field("type", "gwdatadump")
        .Field("schema_version", kSchemaVersion)
        .Field("plugin_version", kPluginVersion)
        .Field("toolbox_target", kToolboxTarget)
        .Field("category", category)
        .Field("created_local", Timestamp("%Y-%m-%dT%H:%M:%S").c_str());
}

void WriteMap(gwdd::JsonWriter& w)
{
    w.Key("map").BeginObject()
        .Field("loaded", GW::Map::GetIsMapLoaded())
        .Field("map_id", GW::Map::GetMapID())
        .Field("instance_type", GW::Map::GetInstanceType())
        .Field("region", GW::Map::GetRegion())
        .Field("language", GW::Map::GetLanguage())
        .Field("district", GW::Map::GetDistrict())
        .Field("instance_time_ms", GW::Map::GetInstanceTime())
        .Field("observing", GW::Map::GetIsObserving())
        .EndObject();
}

void WriteAgent(gwdd::JsonWriter& w, const GW::AgentLiving* agent)
{
    w.Key("agent").BeginObject();
    if (!agent) {
        w.EndObject();
        return;
    }
    w.Field("agent_id", agent->agent_id)
        .Field("x", agent->pos.x)
        .Field("y", agent->pos.y)
        .Field("z", agent->z)
        .Field("plane", agent->plane)
        .Field("primary", agent->primary)
        .Field("secondary", agent->secondary)
        .Field("level", agent->level)
        .Field("team_id", agent->team_id)
        .Field("hp_fraction", agent->hp)
        .Field("max_hp", agent->max_hp)
        .Field("hp_pips", agent->hp_pips)
        .Field("energy_fraction", agent->energy)
        .Field("max_energy", agent->max_energy)
        .Field("energy_regen", agent->energy_regen)
        .Field("allegiance", agent->allegiance)
        .Field("weapon_type", agent->weapon_type)
        .Field("weapon_item_id", agent->weapon_item_id)
        .Field("offhand_item_id", agent->offhand_item_id)
        .Field("current_skill", agent->skill)
        .Field("effects_bitmap", agent->effects)
        .Field("model_state", agent->model_state)
        .Field("type_map", agent->type_map)
        .Field("login_number", agent->login_number)
        .Field("player_number", agent->player_number)
        .EndObject();
}

void WriteProgress(gwdd::JsonWriter& w, const GW::WorldContext* world)
{
    w.Key("progress").BeginObject();
    if (!world) {
        w.EndObject();
        return;
    }
    w.Field("level", world->level)
        .Field("experience", world->experience)
        .Field("morale", world->morale)
        .Field("current_skill_points", world->current_skill_points)
        .Field("total_earned_skill_points", world->total_earned_skill_points)
        .Field("foes_killed", world->foes_killed)
        .Field("foes_to_kill", world->foes_to_kill)
        .Key("faction").BeginObject()
            .Key("kurzick").BeginObject()
                .Field("current", world->current_kurzick)
                .Field("total_earned", world->total_earned_kurzick)
                .Field("max", world->max_kurzick)
            .EndObject()
            .Key("luxon").BeginObject()
                .Field("current", world->current_luxon)
                .Field("total_earned", world->total_earned_luxon)
                .Field("max", world->max_luxon)
            .EndObject()
            .Key("imperial").BeginObject()
                .Field("current", world->current_imperial)
                .Field("total_earned", world->total_earned_imperial)
                .Field("max", world->max_imperial)
            .EndObject()
            .Key("balthazar").BeginObject()
                .Field("current", world->current_balth)
                .Field("max", world->max_balth)
            .EndObject()
        .EndObject()
        .EndObject();
}

void WriteAttributes(gwdd::JsonWriter& w, const GW::WorldContext* world, uint32_t agent_id)
{
    w.Key("attributes").BeginArray();
    if (world && world->attributes.valid()) {
        for (const auto& party_attribute : world->attributes) {
            if (party_attribute.agent_id != agent_id) {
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
                    .Field("increment_points", attribute.increment_points)
                    .Field("decrement_points", attribute.decrement_points)
                    .EndObject();
            }
        }
    }
    w.EndArray();
}

void WriteSkillbar(gwdd::JsonWriter& w)
{
    w.Key("skillbar").BeginArray();
    if (const auto* bar = GW::SkillbarMgr::GetPlayerSkillbar(); bar && bar->IsValid()) {
        for (const auto& slot : bar->skills) {
            w.BeginObject()
                .Field("skill_id", slot.skill_id)
                .Field("recharge_remaining_ms", slot.GetRecharge())
                .Field("adrenaline_a", slot.adrenaline_a)
                .EndObject();
        }
    }
    w.EndArray();
}

void WriteTitles(gwdd::JsonWriter& w, const GW::WorldContext* world)
{
    w.Key("titles").BeginArray();
    if (world && world->titles.valid()) {
        for (uint32_t title_id = 0; title_id < world->titles.size(); title_id++) {
            const auto& title = world->titles[title_id];
            if (title.current_points == 0) {
                continue;
            }
            w.BeginObject()
                .Field("title_id", title_id)
                .Field("current_points", title.current_points)
                .Field("current_tier_index", title.current_title_tier_index)
                .Field("points_needed_current_rank", title.points_needed_current_rank)
                .Field("next_tier_index", title.next_title_tier_index)
                .Field("points_needed_next_rank", title.points_needed_next_rank)
                .Field("max_rank", title.max_title_rank)
                .Field("percentage_based", (title.props & 1) != 0)
                .EndObject();
        }
    }
    w.EndArray();
}

bool BuildCharacterDump(gwdd::JsonWriter& w, std::string& error)
{
    const auto* character = GW::GetCharContext();
    const auto* world = GW::GetWorldContext();
    const auto* agent = GW::Agents::GetControlledCharacter();
    if (!character || !world || !agent || GW::Map::GetInstanceType() == GW::Constants::InstanceType::Loading) {
        error = "Kein Charakter geladen, bitte nach dem Ladebildschirm erneut versuchen.";
        return false;
    }

    w.BeginObject();
    WriteHeader(w, "character");
    w.Key("character").BeginObject()
        .Field("name", WideToUtf8(character->player_name, _countof(character->player_name)).c_str())
        .Field("player_number", character->player_number)
        .EndObject();
    WriteMap(w);
    WriteAgent(w, agent);
    WriteProgress(w, world);
    WriteAttributes(w, world, agent->agent_id);
    WriteSkillbar(w);
    WriteTitles(w, world);
    w.EndObject();
    return true;
}

bool WriteFileUtf8(const std::filesystem::path& path, const std::string& content, std::string& error)
{
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    if (!file) {
        error = "Datei konnte nicht geschrieben werden: " + PathToUtf8(path);
        return false;
    }
    file.write(content.data(), static_cast<std::streamsize>(content.size()));
    return static_cast<bool>(file);
}

void CmdDump(GW::HookStatus*, const wchar_t*, const int argc, const LPWSTR* argv)
{
    auto* instance = static_cast<GWDataDump*>(ToolboxPluginInstance());
    instance->DumpCategory(argc > 1 ? argv[1] : L"character");
}

} // namespace

DLLAPI ToolboxPlugin* ToolboxPluginInstance()
{
    static GWDataDump instance;
    return &instance;
}

void GWDataDump::Initialize(ImGuiContext* ctx, const ImGuiAllocFns allocator_fns, const HMODULE toolbox_dll)
{
    ToolboxUIPlugin::Initialize(ctx, allocator_fns, toolbox_dll);
    GW::Chat::CreateCommand(&ChatCmd_HookEntry, L"gwdump", CmdDump);
}

void GWDataDump::SignalTerminate()
{
    GW::Chat::DeleteCommand(&ChatCmd_HookEntry);
    ToolboxUIPlugin::SignalTerminate();
}

void GWDataDump::LoadSettings(const wchar_t* folder)
{
    ToolboxUIPlugin::LoadSettings(folder);
    LoadSetting("pretty_json", pretty_json);
    dump_folder = std::filesystem::path(folder) / L"GWDataDump" / L"dumps";
}

void GWDataDump::SaveSettings(const wchar_t* folder)
{
    SaveSetting("pretty_json", pretty_json);
    ToolboxUIPlugin::SaveSettings(folder);
}

void GWDataDump::DrawSettings()
{
    ToolboxUIPlugin::DrawSettings();
    ImGui::Checkbox("JSON lesbar formatieren", &pretty_json);
}

void GWDataDump::Draw(IDirect3DDevice9*)
{
    if (!GetVisiblePtr() || !*GetVisiblePtr()) {
        return;
    }
    ImGui::SetNextWindowSize(ImVec2(360, 140), ImGuiCond_FirstUseEver);
    if (ImGui::Begin(Name(), GetVisiblePtr(), GetWinFlags())) {
        if (ImGui::Button("Charakter dumpen")) {
            DumpCategory(L"character");
        }
        ImGui::TextWrapped("%s", last_status.c_str());
        ImGui::TextDisabled("Chat: /gwdump character");
    }
    ImGui::End();
}

void GWDataDump::DumpCategory(const std::wstring& category)
{
    if (category != L"character") {
        last_status = "Unbekannte Kategorie. Verfuegbar: character";
        WriteChatInfo(last_status);
        return;
    }
    if (dump_folder.empty()) {
        last_status = "Plugin-Ordner unbekannt, Einstellungen noch nicht geladen.";
        WriteChatInfo(last_status);
        return;
    }

    gwdd::JsonWriter writer(pretty_json);
    std::string error;
    if (!BuildCharacterDump(writer, error)) {
        last_status = error;
        WriteChatInfo(last_status);
        return;
    }

    std::error_code ec;
    std::filesystem::create_directories(dump_folder, ec);
    if (ec) {
        last_status = "Ordner konnte nicht angelegt werden: " + PathToUtf8(dump_folder);
        WriteChatInfo(last_status);
        return;
    }

    const auto stamped = dump_folder / (Timestamp("%Y%m%d-%H%M%S") + "_character.json");
    const auto latest = dump_folder / "latest_character.json";
    if (!WriteFileUtf8(stamped, writer.str(), error) || !WriteFileUtf8(latest, writer.str(), error)) {
        last_status = error;
        WriteChatInfo(last_status);
        return;
    }

    last_status = "Gespeichert: " + PathToUtf8(stamped);
    WriteChatInfo(last_status);
}
