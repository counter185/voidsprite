#pragma once
#include "globals.h"
#include "DrawableManager.h"
#include "ScreenWideNavBar.h"
#include "background_operation.h"
#include "multiwindow.h"

#define LALT_TO_SUMMON_NAVBAR (void)0 //if (evt.type == SDL_KEYDOWN && evt.key.scancode == SDL_SCANCODE_LALT) {  return; }

class BaseScreen
{
protected:
    int callback_id = -1;
    EventCallbackListener* callback = NULL;
    DrawableManager wxsManager;
    ScreenWideNavBar* navbar = NULL;
    RenderQueue postWidgetsRenderQueue{};
public:
    virtual ~BaseScreen() = default;

    virtual void render() {
        wxsManager.renderAll();
        postWidgetsRenderQueue.renderAll();
    }
    virtual void defaultInputAction(SDL_Event evt) {}
    virtual void takeInput(SDL_Event evt) 
    {
        if (evt.type == SDL_QUIT) {
            g_closeScreen(this);
            return;
        }
        DrawableManager::processHoverEventInMultiple({ wxsManager }, evt);
        if (!DrawableManager::processInputEventInMultiple({ wxsManager }, evt)) {
            defaultInputAction(evt);
        }
    }
    virtual void tick() {}
    virtual BaseScreen* isSubscreenOf() { return NULL; }
    virtual bool takesTouchEvents() { return false; }
    virtual void onReturnToScreen() {}

    virtual void screenResized(XY from, XY to) {
        wxsManager.processWindowResizeEvent(from, to);
    }
    virtual void scaleScreen(double scale) {
        wxsManager.applyScalingToAll(scale);
    }

    //called on crash
    virtual std::vector<std::string> dropEverythingYoureDoingAndSave() { return {}; }

    virtual std::string getName() { return "Base screen"; }
    virtual std::string getRPCString() { return getName(); }

    void drawBottomBar() {
        static VisualConfigFill barColor = VisualConfigFill("general/bottombar");

        int height = UISCALED(30);
        SDL_Rect r = { 0, g_windowH - height, g_windowW, height };
        barColor.fill(r);
    }

    void renderWithBlurPanelsIfEnabled(std::function<void()> renderCode);

    void setCallbackListener(int evt_id, EventCallbackListener* callback) {
        this->callback = callback;
        this->callback_id = evt_id;
    }

    void forceUnfocusAll() {
        wxsManager.forceUnfocus();
    }

    void closeThisScreen() {
        loginfo("closeThisScreen()");
        g_startNewMainThreadOperation([this]() { g_closeScreen(this); });
    }

    virtual ScreenWideNavBar* getNavbar() { return navbar; };
    void toggleNavbarFocus() {
        auto* n = getNavbar();
        if (n != NULL) {
            if (!n->focused) {
                wxsManager.forceFocusOn(n);
            }
            else {
                wxsManager.forceUnfocus();
            }
        }
    }
    RenderQueue* getPostWidgetsRenderQueue() { return &postWidgetsRenderQueue; }
};

