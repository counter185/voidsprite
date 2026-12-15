#pragma once
#include "drawable.h"
class UILabel :
    public Drawable
{
protected:
    std::string text = "";

    XY cachedSize = {-1,-1};
    bool cachedSizeValid = false;
public:
    int fontsize = 18;
    SDL_Color color = visualConfigColor("ui/label/color");
    
    UILabel() {}
    UILabel(std::string t, XY pos = { 0,0 }, int size = 18) 
        : text(t), fontsize(size)  { 
        this->position = pos; 
    }
    UILabel(std::string t, XY pos, int size, u32 color) 
        : text(t), fontsize(size), color(uint32ToSDLColor(color))  { 
        this->position = pos; 
    }

    XY statSize();
    XY calcEndpoint();

    std::string getText() { return text; }
    void setText(std::string newtext);

    XY getDimensions() override { return statSize(); };
    bool focusable() override { return false; }
    void render(XY pos) override;
    void applyScaling(double scale) override { 
        Drawable::applyScaling(scale); 
        fontsize = (int)(fontsize * scale); 
    }
};

class UIDynamicLabel : public UILabel {
public:
    std::function<std::string()> getTextFunction = []() { return ""; };

    UIDynamicLabel(std::function<std::string()> func, int size = 18) 
        : UILabel("", {}, size), getTextFunction(func) {}

    UIDynamicLabel(std::function<std::string()> func, int size, u32 color) 
        : UILabel("", {}, size, color), getTextFunction(func) {}

    void render(XY pos) override {
        text = getTextFunction();
        UILabel::render(pos);
    }
};

