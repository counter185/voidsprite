#pragma once

std::unordered_map<std::string, std::string>& getDefaultVisualConf();
std::string visualConfigValue(std::string key);
Fill visualConfigFill(std::string key);
u32 visualConfigHexU32(std::string key);
SDL_Color visualConfigColor(std::string key);

struct VisualConfigMeta {
    PlatformNativePathString path;
    std::string name;
    std::string description;
    Fill previewBG = Fill::Solid(0xD0000000);
    SDL_Color previewColor = {255,255,255, 0xA0};
};

class VisualConfigObserver {
protected:
    VisualConfigObserver() { registerVisualConfigChangedObserver(); }
    ~VisualConfigObserver() { unregisterVisualConfigChangedObserver(); }

    virtual void onVisualConfigChanged() {}

    static std::vector<VisualConfigObserver*> observers;
    void registerVisualConfigChangedObserver() { observers.push_back(this); }
    void unregisterVisualConfigChangedObserver() { observers.erase(std::find(observers.begin(), observers.end(), this)); }
public:
    static void notifyAll() { for (auto*& o : observers) { o->onVisualConfigChanged(); } }
};

class VisualConfigFill : public VisualConfigObserver {
protected:
    std::string key = "";
public:
    Fill f = Fill::None();

    VisualConfigFill(std::string key) : key(key) {
        onVisualConfigChanged();
    }

    operator Fill& () { return f; }

    void onVisualConfigChanged() override {
        f = visualConfigFill(key);
    }
    void fill(SDL_Rect r) { f.fill(r); }
};

class VisualConfigColor : public VisualConfigObserver {
protected:
    std::string key = "";
public:
    union {
        SDL_Color c = {};
        struct {
            u8 r, g, b, a;
        };
    };

    VisualConfigColor(std::string key) : key(key) {  
        onVisualConfigChanged();
    }

    operator SDL_Color& () { return c; }

    void onVisualConfigChanged() override {
        c = visualConfigColor(key);
    }
};

class VisualConfigValue : public VisualConfigObserver {
protected:
    std::string key = "";
public:
    std::string v = "";

    VisualConfigValue(std::string key) : key(key) {
        onVisualConfigChanged();
    }

    void onVisualConfigChanged() override {
        v = visualConfigValue(key);
    }
};

bool g_usingDefaultVisualConfig();
std::vector<VisualConfigMeta> g_getAvailableVisualConfigs();
bool g_loadVisualConfig(PlatformNativePathString path);
PlatformNativePathString g_getCustomVisualConfigRoot();
void serializeVisualConfig(std::unordered_map<std::string, std::string>& conf, std::string path);

SDL_Texture* getVisualConfigTexture(std::string key, SDL_Renderer* rd);
void clearVisualConfigTextureCache();