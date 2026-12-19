#include "FontRenderer.h"
#include "UISlider.h"
#include "mathops.h"

UISlider::UISlider()
{
    backgroundFill = visualConfigFill("ui/slider/bg");
}

void UISlider::drawPosIndicator(XY origin) {

    static VisualConfigColor colorShadow = VisualConfigColor("ui/slider/ind_shadow");
    static VisualConfigColor colorPrimary = VisualConfigColor("ui/slider/ind_body");

    int xdist = 3;
    SDL_SetRenderDrawColor(g_rd, colorShadow.r, colorShadow.g, colorShadow.b, colorShadow.a);

    if (verticalSlider) {
        XY centerPoint = xyAdd(origin, XY{ 0, (int)(wxHeight * (1.0-sliderPos)) });

        for (int x = 0; x < 2; x++) {
            int fxdist = xdist + x;
            SDL_RenderDrawLine(g_rd, centerPoint.x - fxdist, centerPoint.y - fxdist, centerPoint.x + wxWidth + fxdist, centerPoint.y - fxdist);
            SDL_RenderDrawLine(g_rd, centerPoint.x - fxdist, centerPoint.y + fxdist, centerPoint.x + wxWidth + fxdist, centerPoint.y + fxdist);
            //draws first triangle
            SDL_RenderDrawLine(g_rd, centerPoint.x - fxdist, centerPoint.y - fxdist, centerPoint.x, centerPoint.y);
            SDL_RenderDrawLine(g_rd, centerPoint.x - fxdist, centerPoint.y + fxdist, centerPoint.x, centerPoint.y);
            //draws left/right bars
            SDL_RenderDrawLine(g_rd, centerPoint.x - fxdist, centerPoint.y - fxdist, centerPoint.x - fxdist, centerPoint.y + fxdist);
            SDL_RenderDrawLine(g_rd, centerPoint.x + wxWidth + fxdist, centerPoint.y - fxdist, centerPoint.x + wxWidth + fxdist, centerPoint.y + fxdist);
            //draws second triangle
            SDL_RenderDrawLine(g_rd, centerPoint.x + wxWidth + fxdist, centerPoint.y - fxdist, centerPoint.x + wxWidth, centerPoint.y);
            SDL_RenderDrawLine(g_rd, centerPoint.x + wxWidth + fxdist, centerPoint.y + fxdist, centerPoint.x + wxWidth, centerPoint.y);

            SDL_SetRenderDrawColor(g_rd, colorPrimary.r, colorPrimary.g, colorPrimary.b, colorPrimary.a);
        }
    }
    else {
        XY centerPoint = xyAdd(origin, XY{ (int)(wxWidth * sliderPos), 0 });

        for (int x = 0; x < 2; x++) {
            int fxdist = xdist + x;
            SDL_RenderDrawLine(g_rd, centerPoint.x - fxdist, centerPoint.y - fxdist, centerPoint.x - fxdist, centerPoint.y + wxHeight + fxdist);
            SDL_RenderDrawLine(g_rd, centerPoint.x + fxdist, centerPoint.y - fxdist, centerPoint.x + fxdist, centerPoint.y + wxHeight + fxdist);
            //draws first triangle
            SDL_RenderDrawLine(g_rd, centerPoint.x - fxdist, centerPoint.y - fxdist, centerPoint.x, centerPoint.y);
            SDL_RenderDrawLine(g_rd, centerPoint.x + fxdist, centerPoint.y - fxdist, centerPoint.x, centerPoint.y);
            //draws top/bottom bars
            SDL_RenderDrawLine(g_rd, centerPoint.x - fxdist, centerPoint.y + wxHeight + fxdist, centerPoint.x + fxdist, centerPoint.y + wxHeight + fxdist);
            SDL_RenderDrawLine(g_rd, centerPoint.x - fxdist, centerPoint.y - fxdist, centerPoint.x + fxdist, centerPoint.y - fxdist);
            //draws second triangle
            SDL_RenderDrawLine(g_rd, centerPoint.x - fxdist, centerPoint.y + wxHeight + fxdist, centerPoint.x, centerPoint.y + wxHeight);
            SDL_RenderDrawLine(g_rd, centerPoint.x + fxdist, centerPoint.y + wxHeight + fxdist, centerPoint.x, centerPoint.y + wxHeight);
            SDL_SetRenderDrawColor(g_rd, colorPrimary.r, colorPrimary.g, colorPrimary.b, colorPrimary.a);
        }
    }
}

void UISlider::render(XY pos)
{
    static VisualConfigColor colorBorderFocused = VisualConfigColor("ui/slider/border_focused");
    static VisualConfigColor colorBorderUnfocused = VisualConfigColor("ui/slider/border_unfocused");
    SDL_Color borderColor = focused ? colorBorderFocused : colorBorderUnfocused;

    SDL_Rect drawrect = { pos.x, pos.y, wxWidth, wxHeight };
    backgroundFill.fill(drawrect);
    SDL_SetRenderDrawColor(g_rd, borderColor.r, borderColor.g, borderColor.b, borderColor.a);
    SDL_RenderDrawRect(g_rd, &drawrect);
    drawPosIndicator(pos);
}

void UISlider::handleInput(SDL_Event evt, XY gPosOffset)
{
    switch (evt.type) {
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            if (evt.button.button == 1) {
                if (!mouseHeld && evt.button.down) {
                    XY mousePos = xySubtract(XY{ (int)evt.button.x, (int)evt.button.y }, gPosOffset);
                    if (mousePos.y >= 0 && mousePos.y <= wxHeight) {
                        sliderPos = verticalSlider ? fclamp(0.0f, 1.0 - (mousePos.y / (float)wxHeight), 1.0f)
                                                   : fclamp(0.0f, mousePos.x / (float)wxWidth, 1.0f);
                        this->onSliderPosChanged();
                    }
                    mouseHeld = true;
                }
                else {
                    if (mouseHeld) {
                        this->onSliderPosFinishedChanging();
                    }
                    mouseHeld = false;
                }
            }
            break;
        case SDL_MOUSEMOTION:
            if (mouseHeld) {
                XY mousePos = xySubtract(XY{ (int)(evt.motion.x), (int)(evt.motion.y) }, gPosOffset);
                sliderPos = verticalSlider ? fclamp(0.0f, 1.0 - (mousePos.y / (float)wxHeight), 1.0f) 
                                           : fclamp(0.0f, mousePos.x / (float)wxWidth, 1.0f);
                this->onSliderPosChanged();
            }
            break;
        case SDL_EVENT_KEY_DOWN:
            switch (evt.key.key) {
                case SDLK_LEFT:
                case SDLK_RIGHT:
                {
                    float factor = g_shiftModifier ? 0.25f : 0.1f;
                    factor *= (evt.key.key == SDLK_LEFT ? -1 : 1);
                    sliderPos = fclamp(0.0f, sliderPos + factor, 1.0f);
                    this->onSliderPosChanged();
                    break;
                }
                case SDLK_UP:
                case SDLK_END:
                    sliderPos = 1.0f;
                    this->onSliderPosChanged();
                    break;
                case SDLK_DOWN:
                case SDLK_HOME:
                    sliderPos = 0.0f;
                    this->onSliderPosChanged();
                    break;
            }
    }
}
