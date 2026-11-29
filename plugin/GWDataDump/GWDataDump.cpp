#include "GWDataDump.h"
#include "Collectors.h"

#include <GWCA/Managers/ChatMgr.h>
#include <GWCA/Utilities/Hook.h>

#include <imgui.h>

namespace {

GW::HookEntry ChatCmd_HookEntry;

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

std::chrono::milliseconds DecodeTimeout(const std::string& category)
{
    if (category == "skills" || category == "maps") {
        return std::chrono::milliseconds(60000);
    }
    return std::chrono::milliseconds(10000);
}

void CmdDump(GW::HookStatus*, const wchar_t*, const int argc, const LPWSTR* argv)
{
    auto* instance = static_cast<GWDataDump*>(ToolboxPluginInstance());
    const std::string category = argc > 1 ? gwdd::WideToUtf8(argv[1], 64) : "character";
    instance->RequestDump(category);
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
    terminating = true;
    GW::Chat::DeleteCommand(&ChatCmd_HookEntry);
    ToolboxUIPlugin::SignalTerminate();
}

bool GWDataDump::CanTerminate()
{
    for (const auto& job : jobs) {
        if (job->Pending() > 0) {
            return false;
        }
    }
    return true;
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

void GWDataDump::Report(const std::string& message)
{
    last_status = message;
    const auto wide = Utf8ToWide("[GWDataDump] " + message);
    GW::Chat::WriteChat(GW::Chat::Channel::CHANNEL_GLOBAL, wide.c_str(), nullptr, true);
}

void GWDataDump::RequestDump(const std::string& category)
{
    if (terminating) {
        return;
    }
    if (dump_folder.empty()) {
        Report("Plugin-Ordner unbekannt, Einstellungen noch nicht geladen.");
        return;
    }
    if (category == "all") {
        for (const auto& name : gwdd::Categories()) {
            StartJob(name);
        }
        return;
    }
    if (!gwdd::IsKnownCategory(category)) {
        std::string known = "all";
        for (const auto& name : gwdd::Categories()) {
            known += ", " + name;
        }
        Report("Unbekannte Kategorie '" + category + "'. Verfuegbar: " + known);
        return;
    }
    StartJob(category);
}

void GWDataDump::StartJob(const std::string& category)
{
    auto job = std::make_unique<gwdd::DumpJob>(category, dump_folder, pretty_json, DecodeTimeout(category));
    std::string error;
    if (!gwdd::Collect(category, *job, error)) {
        job->Abort(error);
    }
    jobs.push_back(std::move(job));
}

void GWDataDump::Update(float)
{
    for (auto& job : jobs) {
        if (job->ReadyToWrite()) {
            Report(job->Finish());
        }
    }
    jobs.remove_if([](const auto& job) { return job->CanBeDestroyed(); });
}

void GWDataDump::Draw(IDirect3DDevice9*)
{
    if (!GetVisiblePtr() || !*GetVisiblePtr()) {
        return;
    }
    ImGui::SetNextWindowSize(ImVec2(420, 260), ImGuiCond_FirstUseEver);
    if (ImGui::Begin(Name(), GetVisiblePtr(), GetWinFlags())) {
        if (ImGui::Button("Alles dumpen")) {
            RequestDump("all");
        }
        int column = 0;
        for (const auto& name : gwdd::Categories()) {
            if (column++ % 4 != 0) {
                ImGui::SameLine();
            }
            if (ImGui::Button(name.c_str())) {
                RequestDump(name);
            }
        }
        size_t running = 0;
        for (const auto& job : jobs) {
            if (!job->Written()) {
                running++;
            }
        }
        if (running > 0) {
            ImGui::Text("Laufend: %zu", running);
        }
        ImGui::TextWrapped("%s", last_status.c_str());
        ImGui::TextDisabled("Chat: /gwdump <kategorie> oder /gwdump all");
    }
    ImGui::End();
}
