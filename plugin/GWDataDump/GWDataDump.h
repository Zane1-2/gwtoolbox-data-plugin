#pragma once

#include <ToolboxUIPlugin.h>
#include <IconsFontAwesome5.h>

#include "DumpJob.h"

#include <filesystem>
#include <list>
#include <memory>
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
    bool CanTerminate() override;
    void LoadSettings(const wchar_t* folder) override;
    void SaveSettings(const wchar_t* folder) override;
    void DrawSettings() override;
    void Update(float delta) override;
    void Draw(IDirect3DDevice9* device) override;

    void RequestDump(const std::string& category);

private:
    void StartJob(const std::string& category);
    void Report(const std::string& message);

    std::filesystem::path dump_folder;
    std::list<std::unique_ptr<gwdd::DumpJob>> jobs;
    std::string last_status = "Noch kein Dump erstellt.";
    bool pretty_json = true;
    bool terminating = false;
};
