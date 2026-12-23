#include "UIButton.h"
#include "FontRenderer.h"
#include "mathops.h"
#include "TooltipsLayer.h"
#include "multiwindow.h"
#include "thumbnail_loader.h"
#include "EventCallbackListener.h"

void UIButton::render(XY pos)
{
    lastPositionOnScreen = pos;

    SDL_Rect drawrect = { pos.x, pos.y, wxWidth, wxHeight };

    if (pos.y >= g_windowH || pos.x >= g_windowW
        || (pos.y+wxHeight) < 0 || (pos.x+wxWidth) < 0) {
        return;
    }

    fill.fill(drawrect);

    static VisualConfigColor focusHighlightColor = VisualConfigColor("ui/button/focushighlight");

    SDL_SetRenderDrawColor(g_rd, colorBorder.r, colorBorder.g, colorBorder.b, colorBorder.a);
    SDL_RenderDrawRect(g_rd, &drawrect);

    SDL_SetRenderDrawColor(g_rd, focusHighlightColor.r, focusHighlightColor.g, focusHighlightColor.b, focusHighlightColor.a);
    int offset = UISCALED_UP(4);
    XY p1 = { drawrect.x + offset, drawrect.y + offset };
    XY p2 = { drawrect.x + drawrect.w - offset, drawrect.y + drawrect.h - offset };
    double hoverTime = !hoverTimer.started ? 0 
                       : hovered ? XM1PW3P1(hoverTimer.percentElapsedTime(400)) : (1 - XM1PW3P1(hoverTimer.percentElapsedTime(200)));
    //SDL_RenderDrawLine(g_rd, p1.x, p1.y, p1.x + drawrect.w / 2, p1.y);
    //SDL_RenderDrawLine(g_rd, p1.x, p1.y, p1.x, p1.y + drawrect.h / 2);

    drawLine(p2, { p2.x - drawrect.w + offset, p2.y }, 0.25 + 0.65 * hoverTime);
    drawLine({ p2.x, p2.y - 1 }, { p2.x, p2.y - drawrect.h + offset}, 0.33 + 0.56 * hoverTime);

    renderAnimations(pos);

    renderText(pos);

    if (focused) {
        static VisualConfigColor hoverHighlightBorder = VisualConfigColor("ui/button/hover_highlight_border");

        SDL_SetRenderDrawColor(g_rd, hoverHighlightBorder.r, hoverHighlightBorder.g, hoverHighlightBorder.b, 0x60);
        double focusProgress = XM1PW3P1(focusTimer.percentElapsedTime(300));
        XY centerPoint = { drawrect.x + drawrect.w / 2, drawrect.y + drawrect.h / 2 };
        drawLine(p1, xyAdd(p1, { drawrect.w/2, 0 }), focusProgress);
        drawLine(p1, xyAdd(p1, { 0, drawrect.h/2 }), focusProgress);
        //drawLine(xySubtract(centerPoint, { 10, 0 }), xyAdd(centerPoint, { 10, 0 }), focusProgress);
        //drawLine(xySubtract(centerPoint, { 0, 10 }), xyAdd(centerPoint, { 0, 10 }), focusProgress);

        //drawLine(p1, p2, focusProgress);
    }

    renderTooltip(pos);
}

void UIButton::focusOut()
{
    Drawable::focusOut();
    touchHoldingDown = false;
}

void UIButton::handleInput(SDL_Event evt, XY gPosOffset)
{
    switch (evt.type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        {
            XY mousePos = xySubtract(XY{ (int)(evt.motion.x), (int)(evt.motion.y) }, gPosOffset);
            if (evt.button.down && pointInBox(mousePos, SDL_Rect{ 0,0,wxWidth,wxHeight })) {
                if (evt.button.button == 1) {
                    click();
                }
                else if (evt.button.button == 3) {
                    rightClick();
                }
            }
        }
            break;
        case SDL_EVENT_FINGER_DOWN:
        {
            XY touchPosition = { (int)(evt.tfinger.x * g_windowW), (int)(evt.tfinger.y * g_windowH) };
            if (pointInBox(touchPosition, SDL_Rect{ gPosOffset.x, gPosOffset.y, wxWidth, wxHeight })) {
                touchHoldDownPos = touchPosition;
                touchHoldingDown = true;
                touchHoldDownTimer.start();
            }
        }
            break;
        case SDL_EVENT_FINGER_UP:
        {
            if (touchHoldingDown) {
                touchHoldingDown = false;
                XY touchPosition = { (int)(evt.tfinger.x * g_windowW), (int)(evt.tfinger.y * g_windowH) };
                if (pointInBox(touchPosition, SDL_Rect{ gPosOffset.x, gPosOffset.y, wxWidth, wxHeight })
                    && xyDistance(touchHoldDownPos, touchPosition) < UISCALED_UP(touchTapMaxDistance)) {
                    if (touchHoldDownTimer.elapsedTime() >= 1200) {
                        rightClick();
                    }
                    else {
                        click();
                    }
                }
            }
        }
            break;
        case SDL_EVENT_FINGER_MOTION:
            if (touchHoldingDown) {
                XY touchPosition = { (int)(evt.tfinger.x * g_windowW), (int)(evt.tfinger.y * g_windowH) };
                if (xyDistance(touchPosition, touchHoldDownPos) > 20) {
                    touchHoldingDown = false;
                }
            }
            break;
        case SDL_EVENT_KEY_DOWN:
            if (evt.key.scancode == SDL_SCANCODE_RETURN
                || evt.key.scancode == SDL_SCANCODE_RETURN2
                || evt.key.scancode == SDL_SCANCODE_SPACE) {
                click();
            }
            else if (evt.key.scancode == SDL_SCANCODE_MENU) {
                rightClick();
            }
            break;
    }
}

void UIButton::renderAnimations(XY pos)
{
    static VisualConfigFill hoverHighlight = VisualConfigFill("ui/button/hover_highlight");
    static VisualConfigColor hoverHighlightBorder = VisualConfigColor("ui/button/hover_highlight_border");

    SDL_Rect drawrect = { pos.x, pos.y, wxWidth, wxHeight };

    if (lastClick.started) {
        double lineAnimPercent = 1.0 - XM1PW3P1(lastClick.percentElapsedTime(200));
        if (lineAnimPercent > 0) {
            SDL_SetRenderDrawColor(g_rd, 0xff, 0xff, 0xff, 0x80);
            drawLine(XY{ drawrect.x, drawrect.y }, XY{ drawrect.x + drawrect.w, drawrect.y }, lineAnimPercent);
            drawLine(XY{ drawrect.x, drawrect.y }, XY{ drawrect.x, drawrect.y + drawrect.h }, lineAnimPercent);
            drawLine(XY{ drawrect.x + drawrect.w, drawrect.y + drawrect.h }, XY{ drawrect.x, drawrect.y + drawrect.h }, lineAnimPercent);
            drawLine(XY{ drawrect.x + drawrect.w, drawrect.y + drawrect.h }, XY{ drawrect.x + drawrect.w, drawrect.y }, lineAnimPercent);
        }
    }

    if (hovered || touchHoldingDown) {
        hoverHighlight.fill(drawrect);
        SDL_SetRenderDrawColor(g_rd, hoverHighlightBorder.r, hoverHighlightBorder.g, hoverHighlightBorder.b, hoverHighlightBorder.a);
        SDL_RenderDrawRect(g_rd, &drawrect);
    }

    if (touchHoldingDown && touchHoldDownTimer.elapsedTime() >= 200) {
        double percentTime = touchHoldDownTimer.percentElapsedTime(1200);
        XY holdPos = touchHoldDownPos;
        g_currentWindow->overlayRenderQueue.enqueue([percentTime, holdPos]() {
            double l1 = XM1PW3P1(dxmin(1.0, percentTime / 0.25));
            double l2 = XM1PW3P1(dxmax(0.0, dxmin(1.0, (percentTime - 0.25) / 0.25)));
            double l3 = XM1PW3P1(dxmax(0.0, dxmin(1.0, (percentTime - 0.5) / 0.25)));
            double l4 = XM1PW3P1(dxmax(0.0, dxmin(1.0, (percentTime - 0.75) / 0.25)));

            const int holdFxDistance = 60;

            XY p1 = xyAdd(holdPos, { 0, -holdFxDistance });
            XY p2 = xyAdd(holdPos, { -holdFxDistance, 0 });
            XY p3 = xyAdd(holdPos, { 0, holdFxDistance });
            XY p4 = xyAdd(holdPos, { holdFxDistance, 0 });

            SDL_SetRenderDrawColor(g_rd, 255, 255, 255, 255);
            drawLine(p1, p2, l1);
            drawLine(p2, p3, l2);
            drawLine(p3, p4, l3);
            drawLine(p4, p1, l4);
        });
    }

    if (playClickVFXOnNextFrame) {
        playClickVFX();
        playClickVFXOnNextFrame = false;
    }
}

void UIButton::renderText(XY pos)
{
    SDL_Color textColor = focused ? colorTextFocused : colorTextUnfocused;

    int textX = pos.x + UISCALED(5);
    if (icon != NULL) {
        SDL_Texture* icn = icon->get(g_rd);
        SDL_SetTextureColorMod(icn, iconColorMod.r, iconColorMod.g, iconColorMod.b);
        SDL_SetTextureAlphaMod(icn, iconColorMod.a);
        float iconW = 0, iconH = 0;
        SDL_GetTextureSize(icn, &iconW, &iconH);
        XY vpSize = { (fullWidthIcon ? wxWidth : wxHeight) - 2, wxHeight - 2 };
        int wpW = vpSize.x;
        int wpH = vpSize.y;
        int maxIScale = ixmax(1, ixmin(wpW / iconW, wpH / iconH));
        wpW = iconW * maxIScale;
        wpH = iconH * maxIScale;
        int iconOffsetX = (vpSize.x - wpW) / 2;
        SDL_Rect iconRect = SDL_Rect{ pos.x + 1 + iconOffsetX, pos.y + 1 + (vpSize.y - wpH) / 2, wpW, wpH};
        SDL_RenderCopy(g_rd, icn, NULL, &iconRect);
        textX += iconRect.w + iconOffsetX;
    }

    g_fnt->RenderString(text, textX, pos.y + 2, textColor, fontSize);
}

void UIButton::renderTooltip(XY pos)
{
    if (hovered) {
        if (!tooltip.empty() && (instantTooltip || hoverTimer.percentElapsedTime(1000) == 1.0f)) {
            g_ttp->addTooltip(Tooltip{ xyAdd(pos, {0, wxHeight}), tooltip, {255,255,255,255}, hoverTimer.percentElapsedTime(300, instantTooltip ? 0 : 1000) });
        }
    }
}

void UIButton::click()
{
    lastClick.start();
    playClickVFX();
    if (onClickCallback != NULL) {
        onClickCallback(this);
    } 
    else if (callback != NULL) {
        callback->eventButtonPressed(callback_id);
    }
}

void UIButton::playClickVFX()
{
    g_newVFX(VFX_BUTTONPULSE, 700, 0x80FFFFFF, { lastPositionOnScreen.x, lastPositionOnScreen.y, wxWidth, wxHeight });
}

void UIButton::playClickVFXNextFrame()
{
    playClickVFXOnNextFrame = true;
}

void UIButton::rightClick()
{
    lastClick.start();
    if (onRightClickCallback != NULL) {
        onRightClickCallback(this);
    }
    else if (callback != NULL) {
        callback->eventButtonRightClicked(callback_id);
    }
}

void UIImageFileButton::setTargetFilePath(PlatformNativePathString path) 
{ 
    imageFilePath = path; 
    try {
        fileExists = std::filesystem::exists(imageFilePath);
    }
    catch (std::exception&) {}
}

void UIImageFileButton::renderTooltip(XY pos)
{
    if (hovered) {
        if (instantTooltip || hoverTimer.percentElapsedTime(1000) == 1.0f) {
            PlatformNativePathString nativePath = imageFilePath;
            XY dimensions = fileExists ? thumbnails_getSize(nativePath) : XY{ 0,0 };
            if ((dimensions.x > 0 && dimensions.y > 0)) {
                int thisH = wxHeight;
                double hoverTime = XM1PW3P1(hoverTimer.percentElapsedTime(300, instantTooltip ? 0 : 1000));
                RenderQueue* q = thumbnailTarget == NULL ? &g_currentWindow->overlayRenderQueue : thumbnailTarget;
                q->enqueue([thisH, dimensions, pos, nativePath, hoverTime]() {
                    SDL_Rect screenRect = { pos.x, pos.y + thisH, dimensions.x, (int)(dimensions.y * hoverTime) };

                    SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 0xf0);
                    SDL_RenderFillRect(g_rd, &screenRect);

                    thumbnails_render(nativePath, NULL, &screenRect);

                    SDL_SetRenderDrawColor(g_rd, 255, 255, 255, 0xa0);
                    SDL_RenderDrawRect(g_rd, &screenRect);
                });
            }
            else if (!tooltip.empty()) {
                g_ttp->addTooltip(Tooltip{ xyAdd(pos, {0, wxHeight}), tooltip, {255,255,255,255}, hoverTimer.percentElapsedTime(300, instantTooltip ? 0 : 1000) });
            }
        }
    }
}
