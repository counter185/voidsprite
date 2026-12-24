#pragma once
#include "drawable.h"
class UIJoystick :
    public Drawable
{
protected:
    XYd input = { 0,0 };
    bool holding = false;
    XY maxPxDistance = { 50, 50 };
    int wxWidth = 60, wxHeight = 60;

    void resetToCenter() {
        input = { 0,0 };
    }

public:
    bool enabled = true;
    
    void render(XY at) override;
    void handleInput(SDL_Event evt, XY gPosOffset) override;

    XYd getInput() { return input; }

    void focusOut() override {
        Drawable::focusOut();
        holding = false;
        resetToCenter();
    }

    void applyScaling(double scale) override {
        wxWidth = UISCALED(wxWidth);
        wxHeight = UISCALED(wxHeight);
    }

    XY getDimensions() override { return enabled ? XY{ wxWidth, wxHeight } : XY{0,0}; };
    bool isMouseIn(XY thisPositionOnScreen, XY mousePos) override { 
        return enabled ? pointInBox(mousePos, SDL_Rect{ thisPositionOnScreen.x, thisPositionOnScreen.y, wxWidth, wxHeight }) : false;
    }
};

