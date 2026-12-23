#pragma once
#include "globals.h"
#include "mathops.h"
#include "drawable.h"

#define FILL_BUTTON_CHECKED_DEFAULT visualConfigFill("ui/button/bg")

class UIButton : public Drawable
{
private:
    bool touchHoldingDown = false;
    XY touchHoldDownPos = { -1,-1 };
    Timer64 touchHoldDownTimer;
    const double touchTapMaxDistance = 10;
public:
    std::string text;
    std::string tooltip;
    int wxWidth = 250, wxHeight = 30;
    HotReloadableTexture* icon = NULL;
    bool fullWidthIcon = false;
    bool instantTooltip = false;
    int fontSize = 18;
    
    Fill fill = FILL_BUTTON_CHECKED_DEFAULT;
    SDL_Color colorTextFocused = visualConfigColor("ui/button/text_focused");
    SDL_Color colorTextUnfocused = visualConfigColor("ui/button/text_unfocused");
    SDL_Color colorBorder = visualConfigColor("ui/button/border");
    SDL_Color iconColorMod = visualConfigColor("general/icon_color_mod");

    Timer64 lastClick;

    XY lastPositionOnScreen = { 0,0 };

    bool playClickVFXOnNextFrame = false;

    std::function<void(UIButton*)> onClickCallback = NULL;
    std::function<void(UIButton*)> onRightClickCallback = NULL;

    UIButton(std::string text = "", std::string tooltip = "") : Drawable() 
    {
        this->text = text;
        this->tooltip = tooltip;
    }

    bool isMouseIn(XY thisPositionOnScreen, XY mousePos) override {
        return pointInBox(mousePos, SDL_Rect{ thisPositionOnScreen.x, thisPositionOnScreen.y, wxWidth, wxHeight });
    }
    void render(XY pos) override;
    void focusOut() override;
    void handleInput(SDL_Event evt, XY gPosOffset) override;
    XY getDimensions() override { return XY{ wxWidth, wxHeight }; };
    bool takesTouchEvents() override { return true; }
    bool focusableWithTab() override { return true; }
    void applyScaling(double scale) override {
        Drawable::applyScaling(scale);
        wxWidth = (int)(wxWidth * scale);
        wxHeight = (int)(wxHeight * scale);
        fontSize = (int)(fontSize * scale);
    }

    void renderAnimations(XY pos);
    virtual void renderText(XY pos);
    virtual void renderTooltip(XY pos);
    void playClickVFX();
    void playClickVFXNextFrame();

    virtual void click();
    virtual void rightClick();
};

class UIImageFileButton : public UIButton {
protected:
    bool fileExists = false;
    PlatformNativePathString imageFilePath;
public:
    RenderQueue* thumbnailTarget = NULL;
    
    UIImageFileButton(std::string text = "", std::string tooltip = "")
        : UIButton(text, tooltip) {}

    void setTargetFilePath(PlatformNativePathString path);
    void renderTooltip(XY pos) override;
};