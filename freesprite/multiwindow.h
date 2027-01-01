#pragma once

#include "globals.h"
#include "Timer64.h"
#include "DrawableManager.h"


class WindowBlurBuffer {
protected:
    const int downscaleFactor = 96;
    SDL_Texture* blurBuffer = NULL;
    SDL_Texture* fullscreenBuffer = NULL;
    XY bufferSize = { 0,0 };
    VSPWindow* parentWindow = NULL;
    bool initialized = false;
public:
    bool enabled = false;
    WindowBlurBuffer(VSPWindow* w) : parentWindow(w) {
        enabled = g_config.acrylicPanels;
        windowResized();
    }
    ~WindowBlurBuffer() {
        if (!enabled) return;
        if (blurBuffer != NULL) {
            tracked_destroyTexture(blurBuffer);
        }
        if (fullscreenBuffer != NULL) {
            tracked_destroyTexture(fullscreenBuffer);
        }
    }

    void windowResized();

    void pushFullscreenBuffer();
	//must happen between pushFullscreenBuffer and popAndApplyFullscreenBuffer
    void renderFullscreenBufferToScreen();
    void popAndApplyFullscreenBuffer();

    void blurBehindAllPanels(std::vector<Drawable*>& drawables);
    void renderBlurBehind(SDL_Rect region);

    SDL_Texture* getFullscreenBuffer() {
        return fullscreenBuffer;
    }
};

class RenderQueue {
protected:
    std::vector<std::function<void()>> queue;
public:
    void enqueue(std::function<void()> fn);
    void renderAll();
};

class VSPWindow {
protected:
    VSPWindow() {}
public:
    RenderQueue overlayRenderQueue;
    SDL_WindowID windowID = -1;
    SDL_Window* wd = NULL;
    SDL_Renderer* rd = NULL;
    std::vector<BaseScreen*> screenStack;
    std::vector<BasePopup*> popupStack;
    int currentScreen = 0;
    Timer64 screenSwitchTimer;
    XY unscaledWindowSize = {0,0};
    XY scaledWindowSize = {0,0};
    int renderScale = 1;
    SDL_Texture* screenPreviewFB = NULL;
    SDL_Texture* viewport = NULL;
    TextRenderer* fnt = NULL;
    std::string lastWindowTitle = "";
    std::string windowTitle = "";
    u64 lastLowBatteryPulseTime = 0;
    bool prevMouseInActionButtonRange = false;
    Timer64 windowActionButtonsAnimTimer;
    u64 lastCPURenderTime = 0;

    BaseScreen* favScreen = NULL;

    XY unscaledMousePos = { 0,0 };
    int mouseX = 0, mouseY = 0;

    DrawableManager overlayWidgets;
    std::vector<ButtonStartScreenSession*> screenButtons;

    bool isMainWindow = false;

    WindowBlurBuffer* blurBuffer = NULL;

    VSPWindow(std::string title, XY size, u32 flags);
    ~VSPWindow();

    static VSPWindow* tryCreateWindow(std::string title, XY size, u32 flags) {
        VSPWindow* ret = new VSPWindow(title, size, flags);
        if (ret->wd == NULL || ret->rd == NULL) {
            logerr(frmt("Failed to create window: {}\n  {}", title, SDL_GetError()));
            delete ret;
            return NULL;
        }
        ret->renderScale = g_renderScale;
        return ret;
    }

    static VSPWindow* windowEventTarget(SDL_Event evt);

    static SDL_HitTestResult customFrameCallback(SDL_Window* win, const SDL_Point* area, void* data) {
        VSPWindow* w = (VSPWindow*)data;
        return w->getSDLHitTestAt({ area->x, area->y });
    }

    bool hasPopupsOpen() { return !popupStack.empty(); }

    std::string findFallbackSystemFont(std::vector<std::string> font);
    void initFonts();

    void addToWindowList();

    void thisWindowsTurn();

    void setVsync(bool vsync) {
        if (rd != NULL) {
            SDL_SetRenderVSync(rd, vsync ? 1 : SDL_RENDERER_VSYNC_DISABLED);
        }
    }
    void setCustomWindowFrame(bool customFrame) {
        SDL_SetWindowBordered(wd, !customFrame);
        SDL_SetWindowHitTest(wd, customFrame ? &VSPWindow::customFrameCallback : NULL, this);
    }

    void setWindowTitle(std::string wdTitle) {
        windowTitle = wdTitle;
        std::string finalWdTitle = UTF8_DIAMOND + wdTitle;
        SDL_SetWindowTitle(wd, finalWdTitle.c_str());
    }

    bool tryCreateRenderer();
    virtual std::vector<std::string> getRenderDrivers();

    void updateViewportScaler();
    void autoViewportScale();

    void addScreen(BaseScreen* a, bool switchTo);
    void detachScreen(BaseScreen* screen);
    bool closeScreen(BaseScreen* screen);

    void switchScreen(int index, int vfxExt = 0);
    void switchScreenLeft();
    void switchScreenRight();

    int indexOfScreen(BaseScreen* screen);

    void assignFavScreen();
    void switchToFavScreen();

    void tickWindow();
    void renderWindow();
    void doFrameDelay(u64 frameTime);
    virtual void clearWindow() { SDL_SetRenderDrawColor(rd, 0, 0, 0, 255); SDL_RenderClear(rd); }
    void renderDebugInfo();
    void renderStatusBar();
    void renderBackgroundOpInProgressScreen();
    void renderScreenAndPopups();
    void renderVFX();

    virtual bool shouldUseCustomWindowFrame() { return g_config.customWindowFrame; }
    void renderCustomWindowFrame();
    bool handleCustomFrameInput(SDL_Event evt);
    SDL_HitTestResult getSDLHitTestAt(XY pos);
    void renderWindowIconClose(SDL_Rect iconRect, double localTimer);
    void renderWindowIconWindowsMaximize(SDL_Rect iconRect, double localTimer);
    void renderWindowIconKDEMaximize(SDL_Rect iconRect, double localTimer);
    void renderWindowIconWindowsMinimize(SDL_Rect iconRect, double localTimer);
    void renderWindowIconKDEMinimize(SDL_Rect iconRect, double localTimer);

    std::pair<XY,XY> getSafeAreaCorners();
    int getSafeAreaLeft();
    int getSafeAreaRight();

    virtual u32 defaultWindowFlags() { return SDL_WINDOW_RESIZABLE; }
    virtual bool canMoveScreens() { return true; }
    virtual bool shouldRenderStatus() { return true; }

    bool IsMaximized();
};

class SingleScreenTransparentWindow : public VSPWindow {
protected:
    u32 prevStyle = 0;
public:
    bool ignoreMouse = false;

    SingleScreenTransparentWindow(std::string title, XY size, u32 flags);

    static VSPWindow* tryCreateSSTWindow(std::string title, XY size, u32 flags) {
        VSPWindow* ret = new SingleScreenTransparentWindow(title, size, flags);
        if (ret->wd == NULL || ret->rd == NULL) {
            logerr(frmt("Failed to create window: {}\n  {}", title, SDL_GetError()));
            delete ret;
            return NULL;
        }
        ret->renderScale = g_renderScale;
        return ret;
    }

    std::vector<std::string> getRenderDrivers() override;
    u32 defaultWindowFlags() override { return VSPWindow::defaultWindowFlags() | SDL_WINDOW_TRANSPARENT; }
    void clearWindow() override { SDL_SetRenderDrawColor(rd, 0, 0, 0, 0); SDL_RenderClear(rd); }
    bool shouldUseCustomWindowFrame() override { return true; }
    bool shouldRenderStatus() override { return false; } 
    bool canMoveScreens() override { return false; }

    void setIgnoreMouseInput(bool ignoreMouseInput);
};