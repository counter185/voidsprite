#include "ButtonStartScreenSession.h"
#include "main.h"
#include "Notification.h"
#include "BaseScreen.h"
#include "TooltipsLayer.h"
#include "FontRenderer.h"
#include "multiwindow.h"
#include "PopupContextMenu.h"

void ButtonStartScreenSession::render(XY pos)
{
    if (correspondingScreen >= 0 && correspondingScreen < targetWindow->screenStack.size()) {
        tooltip = targetWindow->screenStack[correspondingScreen]->getName();
    }

    lastPositionOnScreen = pos;

    bool isLinked = targetWindow->screenStack[correspondingScreen]->isSubscreenOf() != NULL;
    bool isActive = correspondingScreen == targetWindow->currentScreen;

    int squareW = (int)(wxWidth * (screenSwitchTimer.started && isActive ? XM1PW3P1(screenSwitchTimer.percentElapsedTime(300)) : 1));
    SDL_Rect r = {
        pos.x,
        pos.y,
        squareW, squareW
    };
    
    static VisualConfigFill fillSessionListBG = VisualConfigFill("window/sessionlist/bg");
    static VisualConfigFill fillSessionListActiveBG = VisualConfigFill("window/sessionlist/active_bg");
    static VisualConfigFill fillSessionListFavBG = VisualConfigFill("window/sessionlist/fav_bg");
    static VisualConfigFill fillSessionListFavActiveBG = VisualConfigFill("window/sessionlist/fav_active_bg");

    static VisualConfigColor linkedIndColor = VisualConfigColor("window/sessionlist/linked_indicator");

    if (isLinked) {
        SDL_SetRenderDrawColor(g_rd, linkedIndColor.r, linkedIndColor.g, linkedIndColor.b, isActive ? 255 : 0x60);
        drawLine({ r.x, r.y }, { r.x,r.y + r.h-2 });
        drawLine({ r.x, r.y }, { r.x + r.w-2,r.y });
        r.x += 2;
        r.y += 2;
        r.w -= 3;
        r.h -= 3;
    }

    bool isFavScreen = g_currentWindow->favScreen != NULL && correspondingScreen == g_currentWindow->indexOfScreen(g_currentWindow->favScreen);

    Fill& thisButtonFill =
        isFavScreen ? (isActive ? fillSessionListFavActiveBG : fillSessionListFavBG)
        : (isActive ? fillSessionListActiveBG : fillSessionListBG);

    thisButtonFill.fill(r);

    renderAnimations(pos);
    renderTooltip(pos);
}

void ButtonStartScreenSession::click()
{
    if (targetWindow->popupStack.empty()) {
        if (correspondingScreen >= 0 && correspondingScreen < targetWindow->screenStack.size()) {
            g_switchScreen(correspondingScreen);
        }
        else {
            g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "this should never happen"));
        }
    }
    UIButton::click();
}

void ButtonStartScreenSession::rightClick()
{
    if (targetWindow->popupStack.empty()) {
        std::vector<NamedOperation> actions = {
            {TL("vsp.cmn.close"), [this]() {
                targetWindow->screenStack[correspondingScreen]->takeInput(SDL_Event{.type = SDL_EVENT_QUIT});
            }},
            {"Assign favourite", [this]() {
                targetWindow->favScreen = targetWindow->screenStack[correspondingScreen];
            }},
            /*{"Detach workspace", [this]() {
                targetWindow->detachScreen(targetWindow->screenStack[correspondingScreen]);
            }}*/
        };
        PopupContextMenu* pcm = new PopupContextMenu(actions);
        pcm->setContextMenuOrigin({g_windowW, (int)(g_windowH - (50 + 30*actions.size()))});
        g_addPopup(pcm);
        parentManager->forceUnfocus();
    }
}

void ButtonStartScreenSession::renderTooltip(XY pos)
{
    if (targetWindow->popupStack.empty()) {
        if (hovered) {
            if (!tooltip.empty() && (instantTooltip || hoverTimer.percentElapsedTime(1000) == 1.0f)) {
                XY bounds = g_fnt->StatStringDimensions(tooltip);
                g_ttp->addTooltip(Tooltip{ xySubtract(pos, {0, bounds.y + 14}), tooltip, {255,255,255,255}, hoverTimer.percentElapsedTime(300, instantTooltip ? 0 : 1000) });
            }
            if (screenPreviewFramebuffer != NULL && targetWindow->currentScreen != correspondingScreen) {
                g_pushRenderTarget(screenPreviewFramebuffer);
                SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 0);
                SDL_RenderClear(g_rd);
                g_ttp->takeTooltips = false;
                targetWindow->screenStack[correspondingScreen]->render();
                g_ttp->takeTooltips = true;
                g_popRenderTarget();

                int previewW = 300;
                double animTimer = XM1PW3P1(hoverTimer.percentElapsedTime(200));
                double animTimerLonger = XM1PW3P1(hoverTimer.percentElapsedTime(600));
                int previewH = (int)(previewW / ((float)g_windowW / g_windowH) * animTimer);
                SDL_SetTextureAlphaMod(screenPreviewFramebuffer, 255 * hoverTimer.percentElapsedTime(200));
                SDL_Rect r = { ixmin(position.x, g_windowW - previewW), position.y - 30 - previewH, previewW, previewH };

                SDL_RenderCopy(g_rd, screenPreviewFramebuffer, NULL, &r);

                SDL_SetRenderDrawColor(g_rd, 255, 255, 255, 0x80);
                drawLine({ r.x, r.y }, { r.x + r.w, r.y }, animTimerLonger);
                drawLine({ r.x, r.y }, { r.x, r.y + r.h }, animTimerLonger);
            }
        }
    }
}
