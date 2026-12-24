#include <fstream>

#include "globals.h"
#include "mathops.h"
#include "brush/BaseBrush.h"
#include "keybinds.h"
#include "json/json.hpp"

struct ConfigBoolOption {
    std::string configKey;
    bool* target;
};

std::vector<ConfigBoolOption> getBoolOptions() {
    return {
        {"openSavedPath", &g_config.openSavedPath },
        {"scrollWithTouchpad", &g_config.scrollWithTouchpad },
        {"isolateRectOnLockTile", &g_config.isolateRectOnLockTile },
        {"fillToolTileBound", &g_config.fillToolTileBound },
        {"vsync", &g_config.vsync },
        {"saveLoadFlatImageExtData", &g_config.saveLoadFlatImageExtData },
        {"discordRPC", &g_config.useDiscordRPC },
        {"rowColIndexesStartAt1", &g_config.rowColIndexesStartAt1 },
        {"vfxEnabled", &g_config.vfxEnabled },
        {"overrideCursor", &g_config.overrideCursor },
        {"useSystemFileDialog", &g_config.useSystemFileDialog },
        {"brushColorPreview", &g_config.brushColorPreview },
        {"showPenPressure", &g_config.showPenPressure },
        {"showFPS", &g_config.showFPS },
        {"checkUpdates", &g_config.checkUpdates },
        {"singleInstance", &g_config.singleInstance },
        {"compactEditor", &g_config.compactEditor },
        {"autoScreenScale", &g_config.autoViewportScale},
        {"longErrorNotifs", &g_config.longErrorNotifs},
        {"hueWheelInsteadOfSlider", &g_config.hueWheelInsteadOfSlider},
        {"smoothFonts", &g_config.smoothFonts},
        {"acrylicPanels", &g_config.acrylicPanels},
        {"showSystemClock", &g_config.showSystemClock},
        {"customWindowFrame", &g_config.customWindowFrame},
        {"checkerboard", &g_config.enableCheckerboard},
        {"checkerboardScaleWithCanvas", &g_config.checkerboardScaleWithCanvas},
        {"saveLoadReferences", &g_config.saveLoadReferences},
        {"resetEraserOnToolSwitch", &g_config.resetEraserOnToolSwitch},
        {"showFeaturedUGC", &g_config.showFeaturedUGC},
        {"editorShowGitRepo", &g_config.editorShowGitRepo},
        {"editorAlwaysOpenTouchPanel", &g_config.editorAlwaysOpenTouchPanel},
        {"simpleMode", &g_config.simpleMode},
        {"useJoystick", &g_config.useJoystick},
        {"debug.testLocalization", &g_debugConfig.debugTestLocalization }
    };
}

#if VSP_PLATFORM == VSP_PLATFORM_EMSCRIPTEN
#include <emscripten/emscripten.h>

EM_JS(bool, emSaveConfig, (char* jsonStr), {
    try {
        localStorage.setItem("voidsprite-config", UTF8ToString(jsonStr));
        return true;
    } catch(e) {}
    return false;
});

EM_JS(char*, emLoadConfig, (), {
    try {
        var config = localStorage.getItem("voidsprite-config");
        if (config) {
            console.log("Config loaded from localStorage");
            return stringToNewUTF8(config);
        }
    } catch(e) {}
    console.log("Config not found in localStorage");
    return "";
});
#endif

bool g_saveConfig() {

    std::vector<ConfigBoolOption> saveBoolOptions = getBoolOptions();

    PlatformNativePathString path = platformEnsureDirAndGetConfigFilePath() + convertStringOnWin32("config.txt");
    std::ofstream file = platformOpenOFStream(path);
    if (file.is_open()) {
        std::map<std::string, std::string> config;

        for (auto& bopt : saveBoolOptions) {
            config[bopt.configKey] = *(bopt.target) ? "1" : "0";
        }

        config["animatedBackground"] = std::to_string(g_config.animatedBackground);
        config["maxUndoHistory"] = std::to_string(g_config.maxUndoHistory);
        config["renderer"] = g_config.preferredRenderer;
        config["autosaveInterval"] = std::to_string(g_config.autosaveInterval);
        config["language"] = g_config.language;
        config["visualConfig"] = g_config.customVisualConfigPath;
        config["powerSaverLevel:v2"] = std::to_string(g_config.powerSaverLevel);
        config["canvasZoomSensitivity"] = std::to_string(g_config.canvasZoomSensitivity);
        config["backtraceColor"] = frmt("{:06X}", g_config.backtraceColor);
        config["fwdtraceColor"] = frmt("{:06X}", g_config.fwdtraceColor);
        config["checkerboardPrimary"] = frmt("{:06X}", g_config.checkerboardPrimary);
        config["checkerboardSecondary"] = frmt("{:06X}", g_config.checkerboardSecondary);
        config["checkerboardSize"] = std::to_string(g_config.checkerboardSize);
        config["lineSnapMaxAspect"] = std::to_string(g_config.lineSnapMaxAspect);
        config["framelessWindowButtonStyle"] = std::to_string(g_config.framelessWindowButtonStyle);
        config["uiScale"] = std::to_string((int)(g_config.uiScale * 1000));
        
        int uqIndex = 0;
        auto keybinds = g_keybindManager.serializeKeybinds();
        for (const std::string& keybind : keybinds) {
            config[frmt("keybind@{:05}", uqIndex++)] = keybind;
        }

        //map stores alphabetically and lastfiles should keep their order
        for (std::string& p : g_config.lastOpenFiles) {
            config[frmt("lastfile@{:05}", uqIndex++)] = p;
        }

        for (std::string& f : g_config.favExportFormats) {
            config[frmt("favexport@{:05}", uqIndex++)] = f;
        }

        for (std::string& f : g_config.favLayerNames) {
            config[frmt("favlayername@{:05}", uqIndex++)] = f;
        }

        for (std::string& f : g_config.hiddenPalettes) {
            config[frmt("hidepalette@{:05}", uqIndex++)] = f;
        }

        for (auto& [k,v] : g_config.sdlHints) {
            config[frmt("sdlhint@{}", k)] = v;
        }

        for (auto& [key, value] : config) {
            file << key << "=" << value << std::endl;
        }

#if VSP_PLATFORM == VSP_PLATFORM_EMSCRIPTEN
        nlohmann::json j;
        for (auto& [key, value] : config) {
            j[key] = value;
        }
        std::string jsonStr = j.dump();
        return emSaveConfig((char*)jsonStr.c_str());
#endif
        return true;
    }
    else {
        return false;
    }
}

void g_loadConfig() {
    std::map<std::string, std::string> config;
#if VSP_PLATFORM == VSP_PLATFORM_EMSCRIPTEN
    std::string jsonStr = emLoadConfig();
    if (jsonStr != "") {
        nlohmann::json j = nlohmann::json::parse(jsonStr);
        for (auto& [key, value] : j.items()) {
            config[key] = value;
        }
        g_configWasLoaded = true;
    }
#else
    PlatformNativePathString path = platformEnsureDirAndGetConfigFilePath() + convertStringOnWin32("config.txt");
    std::ifstream file = platformOpenIFStream(path);
    if (file.is_open()) 
    {
        std::string line;
        while (std::getline(file, line)) {
            if (line.find("=") != std::string::npos) {
                std::string key = line.substr(0, line.find("="));
                std::string value = line.substr(line.find("=") + 1);
                config[key] = value;

                if (key == "lastfile") {
                    g_config.lastOpenFiles.push_back(value);
                }
            }
        }
        g_configWasLoaded = true;
    }
#endif
    std::vector<ConfigBoolOption> saveBoolOptions = getBoolOptions();
    for (auto& bopt : saveBoolOptions) {
        if (config.contains(bopt.configKey)) {
            *(bopt.target) = config[bopt.configKey] == "1";
        }
    }

    if (config.contains("animatedBackground")) { try { g_config.animatedBackground = std::stoi(config["animatedBackground"]); } catch (std::exception&) {} }
    if (config.contains("maxUndoHistory")) { try { g_config.maxUndoHistory = std::stoi(config["maxUndoHistory"]); } catch (std::exception&) {} }
    if (config.contains("renderer")) { g_config.preferredRenderer = config["renderer"]; }
    if (config.contains("autosaveInterval")) { try { g_config.autosaveInterval = std::stoi(config["autosaveInterval"]); } catch (std::exception&) {} }
    if (config.contains("language")) { g_config.language = config["language"]; }
    if (config.contains("visualConfig")) { g_config.customVisualConfigPath = config["visualConfig"]; }
    if (config.contains("powerSaverLevel:v2")) { try { g_config.powerSaverLevel = std::stoi(config["powerSaverLevel:v2"]); } catch (std::exception&) {} }
    if (config.contains("canvasZoomSensitivity")) { try { g_config.canvasZoomSensitivity = std::stoi(config["canvasZoomSensitivity"]); } catch (std::exception&) {} }
    if (config.contains("backtraceColor")) { try { g_config.backtraceColor = std::stoul(config["backtraceColor"], nullptr, 16); } catch (std::exception&) {} }
    if (config.contains("fwdtraceColor")) { try { g_config.fwdtraceColor = std::stoul(config["fwdtraceColor"], nullptr, 16); } catch (std::exception&) {} }
    if (config.contains("checkerboardPrimary")) { try { g_config.checkerboardPrimary = std::stoul(config["checkerboardPrimary"], nullptr, 16); } catch (std::exception&) {} }
    if (config.contains("checkerboardSecondary")) { try { g_config.checkerboardSecondary = std::stoul(config["checkerboardSecondary"], nullptr, 16); } catch (std::exception&) {} }
    if (config.contains("checkerboardSize")) { try { g_config.checkerboardSize = std::stoi(config["checkerboardSize"]); } catch (std::exception&) {} }
    if (config.contains("lineSnapMaxAspect")) { try { g_config.lineSnapMaxAspect = std::stoi(config["lineSnapMaxAspect"]); } catch (std::exception&) {} }
    if (config.contains("framelessWindowButtonStyle")) { try { g_config.framelessWindowButtonStyle = std::stoi(config["framelessWindowButtonStyle"]); } catch (std::exception&) {} }
    if (config.contains("uiScale")) { try { g_config.uiScale = std::stoi(config["uiScale"]) / 1000.0; } catch (std::exception&) {} }

    for (auto& [key, value] : config) {
        if (stringStartsWithIgnoreCase(key, "keybind@")) {
            g_config.keybinds.push_back(value);
        }
        else if (stringStartsWithIgnoreCase(key, "favexport@") && !value.empty()) {
            g_config.favExportFormats.push_back(value);
        }
        else if (stringStartsWithIgnoreCase(key, "favlayername@") && !value.empty()) {
            g_config.favLayerNames.push_back(value);
        }
        else if (stringStartsWithIgnoreCase(key, "hidepalette@") && !value.empty()) {
            g_config.hiddenPalettes.push_back(value);
        }
        else if (stringStartsWithIgnoreCase(key, "sdlhint@") && !value.empty()) {
            g_config.sdlHints[splitString(key, '@')[1]] = value;
        }
#if VSP_PLATFORM != VSP_PLATFORM_EMSCRIPTEN
        else if (stringStartsWithIgnoreCase(key, "lastfile@") && !value.empty()) {
            g_config.lastOpenFiles.push_back(value);
        }
#endif
    }
}

void g_tryPushLastFilePath(std::string a) {
    auto pos = std::find(g_config.lastOpenFiles.begin(),g_config.lastOpenFiles.end(), a);
    if ((pos != g_config.lastOpenFiles.begin() && g_config.lastOpenFiles.size() > 0) || (g_config.lastOpenFiles.size() == 0)) {
        if (pos != g_config.lastOpenFiles.end()) {
            g_config.lastOpenFiles.erase(pos);
        }
        g_config.lastOpenFiles.insert(g_config.lastOpenFiles.begin(), a);
        while (g_config.lastOpenFiles.size() > 30) {
            g_config.lastOpenFiles.pop_back();
        }
        g_saveConfig();
    }
}

void g_removeFromLastOpenFiles(std::string a) {
    auto pos = std::find(g_config.lastOpenFiles.begin(), g_config.lastOpenFiles.end(), a);
    if (pos != g_config.lastOpenFiles.end()) {
        g_config.lastOpenFiles.erase(pos);
        g_saveConfig();
    }
}

void g_clearLastOpenFiles() {
    g_config.lastOpenFiles.clear();
    g_saveConfig();
}