#pragma once

#include <ToolboxUIPlugin.h>
#include <IconsFontAwesome5.h>

#include <filesystem>
#include <string>

// Read-only plugin: writes snapshots of game data as JSON files.
// It never writes game memory, sends packets or automates anything.
class GWDataDump : public ToolboxUIPlugin {
public:
    GWDataDump() = default;
    ~GWDataDump() override = default;

    [[nodiscard]] const char* Name() const override { return "GW Data Dump"; }
    [[nodiscard]] const char* Icon() const override { return ICON_FA_DATABASE; }

    void Initialize(ImGuiContext* ctx, ImGuiAllocFns allocator_fns, HMODULE toolbox_dll) override;
    void SignalTerminate() override;
    bool CanTerminate() override { return true; }
    void LoadSettings(const wchar_t* folder) override;
    void SaveSettings(const wchar_t* folder) override;
    void DrawSettings() override;
    void Draw(IDirect3DDevice9* device) override;

    void DumpCategory(const std::wstring& category);

private:
    std::filesystem::path dump_folder;
    std::string last_status = "Noch kein Dump erstellt.";
    bool pretty_json = true;
};
