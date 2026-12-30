#pragma once
#include "BasePopup.h"
#include "Canvas.h"

class PopupFreeformTransform : public BasePopup {
protected:
    MainEditor* caller;
    
    bool pasteWholeSession = false;
    Layer* target = NULL;

    int draggingCorner = -1;
    XY dragStart = { 0,0 };
    u8 previewOpacity = 255;

    bool overlayMode = true;
public:
    SDL_Rect targetPasteRect;

    std::function<void(bool)> onFinishCallback = NULL;

    PopupFreeformTransform(MainEditor* caller, Layer* target);
    ~PopupFreeformTransform();

    void render() override;
    void defaultInputAction(SDL_Event evt) override;
    SDL_Rect evalPasteRectChange();
    void renderDefaultBackground() override;
    XY getPopupOrigin() override { return { 10,10 }; };

    std::pair<int, XY> getMouseOverDraggablePoint();
    SDL_Rect getRenderTargetRect();
    Canvas& getCallerCanvas();
    void paste();
};