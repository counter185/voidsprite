#include "json/json.hpp"

#include "maineditor.h"
#include "actions/actions.h"
#include "multiwindow.h"
#include "MainEditorPalettized.h"
#include "FontRenderer.h"
#include "EditorBrushPicker.h"
#include "EditorLayerPicker.h"
#include "EditorColorPicker.h"
#include "EditorTouchToggle.h"
#include "ScreenWideNavBar.h"
#include "ScreenWideActionBar.h"
#include "Notification.h"
#include "EditorSpritesheetPreview.h"
#include "FileIO.h"
#include "Gamepad.h"
#include "LayerPalettized.h"
#include "UICheckbox.h"
#include "TooltipsLayer.h"
#include "ee_creature.h"
#include "BaseFilter.h"
#include "RenderFilter.h"
#include "PanelReference.h"
#include "keybinds.h"
#include "background_operation.h"
#include "brush/BaseBrush.h"
#include "PanelPreview.h"
#include "UIStackPanel.h"
#include "UndoStack.h"
#include "EditorFramePicker.h"
#include "UISlider.h"
#include "UIDropdown.h"
#include "UIJoystick.h"
#include "layer_conversions.h"

#include "TilemapPreviewScreen.h"
#include "MinecraftSkinPreviewScreen.h"
#include "RPG2KTilemapPreviewScreen.h"
#include "SpritesheetPreviewScreen.h"
#include "NineSegmentPatternEditorScreen.h"
#include "MinecraftBlockPreviewScreen.h"
#include "ViewSessionScreen.h"
#include "ScreenCubemapPreview.h"

#include "PopupIntegerScale.h"
#include "PopupTextBox.h"
#include "PopupSetEditorPixelGrid.h"
#include "PopupTileGeneric.h"
#include "PopupYesNo.h"
#include "PopupGlobalConfig.h"
#include "PopupPickColor.h"
#include "PopupApplyFilter.h"
#include "PopupExportScaled.h"
#include "PopupFilePicker.h"
#include "PopupContextMenu.h"
#include "PopupSetupNetworkCanvas.h"
#include "PopupFreeformTransform.h"
#include "PopupChooseAction.h"
#include "PopupChooseFormat.h"
#include "PopupSetTemplateInfo.h"
#include "PopupSetParameters.h"
#include "PopupNewImage.h"
#include "PopupCanvasResize.h"
#include "PopupRenameLayer.h"
#include "PopupRecordTimelapse.h"
#include "thumbnail_loader.h"
#include "videoencoder.h"
#include "io/io_voidsprite.h"

#include "discord_rpc.h"

#if defined(__unix__)
#include <time.h>
#elif defined(_WIN32)
#include <time.h>
#else
#include <ctime>
#include "UIStackPanel.h"
#endif
#include "main.h"

using namespace nlohmann;

SDL_Rect MainEditor::getPaddedTilePosAndDimensions(XY tilePos)
{
    XY tileDim = xyEqual(ssne.tileDimensions, { 0,0 }) ? canvas.dimensions : ssne.tileDimensions;

    XY origin = {
        tilePos.x * tileDim.x,
        tilePos.y * tileDim.y
    };
    return SDL_Rect{
        origin.x,
        origin.y,
        tileDim.x - ixmax(0,ssne.tileGridPaddingBottomRight.x),
        tileDim.y - ixmax(0,ssne.tileGridPaddingBottomRight.y)
    };
}

XY MainEditor::getPaddedTileDimensions()
{
    XY ret = XY{
        ssne.tileDimensions.x - ixmax(0,ssne.tileGridPaddingBottomRight.x),
        ssne.tileDimensions.y - ixmax(0,ssne.tileGridPaddingBottomRight.y)
    };
    return { 
        ret.x <= 0 ? ssne.tileDimensions.x : ret.x,
        ret.y <= 0 ? ssne.tileDimensions.y : ret.y
    };
}

MainEditor::MainEditor(XY dimensions) {

    canvas.dimensions = { dimensions.x, dimensions.y };
    //canvasCenterPoint = XY{ texW / 2, texH / 2 };
    getLayerStack().push_back(new Layer(canvas.dimensions.x, canvas.dimensions.y));
    FillTexture();

    ONLY_IN_INTERACTIVE_CONTEXT;
    setUpWidgets();
    recenterCanvas();
    initLayers();
}
MainEditor::MainEditor(SDL_Surface* srf) {

    //todo i mean just use MainEditor(Layer*) here
    canvas.dimensions = { srf->w, srf->h };

    Layer* nlayer = new Layer(canvas.dimensions.x, canvas.dimensions.y);
    getLayerStack().push_back(nlayer);
    SDL_ConvertPixels(srf->w, srf->h, srf->format, srf->pixels, srf->pitch, SDL_PIXELFORMAT_ARGB8888, nlayer->pixels32(), canvas.dimensions.x*4);

    ONLY_IN_INTERACTIVE_CONTEXT;
    setUpWidgets();
    recenterCanvas();
    initLayers();
}

MainEditor::MainEditor(Layer* layer)
{
    canvas.dimensions = { layer->w, layer->h };
    getLayerStack().push_back(layer);
    loadSingleLayerExtdata(layer);

    ONLY_IN_INTERACTIVE_CONTEXT;
    setUpWidgets();
    recenterCanvas();
    initLayers();
}

MainEditor::MainEditor(std::vector<Layer*> layers)
{
    canvas.dimensions = { layers[0]->w, layers[0]->h };
    this->getLayerStack() = layers;

    ONLY_IN_INTERACTIVE_CONTEXT;
    setUpWidgets();
    recenterCanvas();
    initLayers();
}

MainEditor::MainEditor(std::vector<Frame*> fframes)
{
    Layer*& firstLayer = fframes.front()->layers.front();
    canvas.dimensions = { firstLayer->w, firstLayer->h };
    for (auto*& f : frames) {
        delete f;
    }
    frames = fframes;

    ONLY_IN_INTERACTIVE_CONTEXT;
    setUpWidgets();
    recenterCanvas();
    initLayers();
}

MainEditor::~MainEditor() {
    timelapseStop();
    discardUndoStack();
    discardRedoStack();
    endNetworkSession();
    tracked_destroyTexture(frameFB.second);
    for (Frame*& frame : frames) {
        delete frame;
    }
    for (BaseScreen*& unopenedScreen : hintOpenScreensInInteractiveMode) {
        delete unopenedScreen;
    }
}


void MainEditor::render() {

    if (!hideUI) {
        renderWithBlurPanelsIfEnabled([this]() {this->RenderCanvas(); });
    } else {
        RenderCanvas();
    }

    if (currentBrush != NULL) {
        currentBrush->renderOnCanvas(this, canvas.scale);
    }    

    if (wxsManager.anyFocused() && navbar->focused) {
        SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 0x80);
        SDL_Rect fullscreen = {0, 0, g_windowW, g_windowH};
        SDL_RenderFillRect(g_rd, &fullscreen);
    }

    if (!hideUI) {
        DrawForeground();
        BaseScreen::render();
    }

    if (eraserMode) {
        SDL_Rect eraserRect = { g_mouseX + 6, g_mouseY - 30, 28, 28 };
        SDL_SetTextureAlphaMod(g_iconEraser->get(), 0xa0);
        SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 0x60);
        SDL_RenderFillRect(g_rd, &eraserRect);
        SDL_RenderCopy(g_rd, g_iconEraser->get(), NULL, &eraserRect);
    }
    //render active pattern icons
    XY patternIconsOrigin = { g_mouseX + 38, g_mouseY - 30 };
    int xOffs = 0;
    for (Pattern*& p : activePatterns) {
        if (p == g_patterns[0]) {
            continue;
        }
        SDL_Rect patternRect = { patternIconsOrigin.x + xOffs, patternIconsOrigin.y, NSCALE*22, NSCALE*22 };
        SDL_SetTextureAlphaMod(p->cachedIcon->get(), 0xa0);
        SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 0x60);
        SDL_RenderFillRect(g_rd, &patternRect);
        SDL_RenderCopy(g_rd, p->cachedIcon->get(), NULL, &patternRect);

        xOffs += NSCALE*24;
    }
    if (invertPattern) {
        g_fnt->RenderString("~", patternIconsOrigin.x + xOffs, patternIconsOrigin.y);
    }

    if (g_config.showPenPressure && leftMouseHold && penPressure > 0 && penPressure < 1) {
        SDL_Rect pressureIndicatorBounds = { g_mouseX - 50, g_mouseY - 60, 100, 15 };
        SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 0xa0);
        SDL_RenderFillRect(g_rd, &pressureIndicatorBounds);
        SDL_Rect pressureBar = offsetRect(pressureIndicatorBounds, -2);
        pressureBar.w *= penPressure;
        SDL_SetRenderDrawColor(g_rd, 255,255,255, 0xa0);
        SDL_RenderFillRect(g_rd, &pressureBar);
    }
}

void MainEditor::RenderCanvas()
{
    DrawBackground();

    SDL_Rect canvasRenderRect = canvas.getCanvasOnScreenRect();

    renderCheckerboard();

    //render references under the canvas
    for (auto& refPanel : openReferencePanels) {
        if (refPanel->currentMode == REFERENCE_UNDER_CANVAS) {
            Layer* p = refPanel->getLayer();
            SDL_Rect fit = fitInside(canvasRenderRect, { 0,0, p->w, p->h });
            p->render(fit, (u8)(refPanel->opacity * 255));
        }
    }

    //prepare frame framebuffer
    if (frameFB.first != g_rd || !xyEqual(frameFBSize, canvas.dimensions)) {
        tracked_destroyTexture(frameFB.second);
        frameFB.second = tracked_createTexture(g_rd, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, canvas.dimensions.x, canvas.dimensions.y);
        frameFBSize = canvas.dimensions;
        frameFB.first = g_rd;
    }
    //render all layers
    framesMutex.lock();
    for (Layer* imgLayer : getCurrentFrame()->layers) {
        bool isCurrentActiveLayer = imgLayer == getCurrentLayer();
        if (!imgLayer->hidden) {
            uint8_t alpha = imgLayer->layerAlpha;
            SDL_Rect renderRect = canvasRenderRect;
            double layerFadeIn = layerSwitchTimer.started ? XM1PW3P1(layerSwitchTimer.percentElapsedTime(1300)) : 1.0;
            if (variantSwitchTimer.started && isCurrentActiveLayer) {
                double percent = XM1PW3P1(variantSwitchTimer.percentElapsedTime(400));
                renderRect.x += (lastVariantSwitchWasRight ? 1.0 : -1.0) * (40.0 * (1.0 - percent));
                layerFadeIn *= percent;
            }
            if (!isCurrentActiveLayer) {
                layerFadeIn = 1.0;
            }
            imgLayer->render(renderRect, (uint8_t)(alpha * layerFadeIn));
        }
    }
    //render backtrace frames
    for (int backFrame = 0; backFrame < ssne.backtraceFrames; backFrame++) {
        int targetIndex = activeFrame - (backFrame + 1);
        if (targetIndex >= 0) {
            Frame* f = frames[targetIndex];
            renderFrameTo(f, frameFB.second);
            double alpha = ssne.traceOpacity * (1.0 - (double)backFrame / ssne.backtraceFrames);
            SDL_Color colorMod = traceColorMod ? uint32ToSDLColor(g_config.backtraceColor) : SDL_Color{ 255,255,255,255 };
            SDL_SetTextureColorMod(frameFB.second, colorMod.r, colorMod.g, colorMod.b);
            SDL_SetTextureAlphaMod(frameFB.second, (u8)(alpha * 255));
            SDL_RenderCopy(g_rd, frameFB.second, NULL, &canvasRenderRect);
        }
        else {
            break;
        }
    }
    //render fwdtrace frames
    for (int fwdFrame = 0; fwdFrame < ssne.fwdtraceFrames; fwdFrame++) {
        int targetIndex = activeFrame + (fwdFrame + 1);
        if (targetIndex < (int)frames.size()) {
            Frame* f = frames[targetIndex];
            renderFrameTo(f, frameFB.second);
            double alpha = ssne.traceOpacity * (1.0 - (double)fwdFrame / ssne.fwdtraceFrames);
            SDL_Color colorMod = traceColorMod ? uint32ToSDLColor(g_config.fwdtraceColor) : SDL_Color{ 255,255,255,255 };
            SDL_SetTextureColorMod(frameFB.second, colorMod.r, colorMod.g, colorMod.b);
            SDL_SetTextureAlphaMod(frameFB.second, (u8)(alpha * 255));
            SDL_RenderCopy(g_rd, frameFB.second, NULL, &canvasRenderRect);
        }
        else {
            break;
        }
    }
    framesMutex.unlock();

    //render movehold
    if (layerMoveHold) {
        XY offset = inputMoveHoldOffset();
        Layer* l = getCurrentLayer();
        if (l != NULL) {
            SDL_Rect r = canvas.canvasRectToScreenRect({ offset.x, offset.y, l->w, l->h });
            SDL_Color accent = getAccentColor();
            SDL_SetRenderDrawColor(g_rd, accent.r, accent.g, accent.b, 0x90);
            l->render(r, l->layerAlpha / 4);
            SDL_RenderDrawRect(g_rd, &r);
            g_ttp->addTooltip(Tooltip{ {r.x, r.y}, frmt("Offset: {}:{}", offset.x, offset.y), {255,255,255,255}, layerMoveHoldTimer.percentElapsedTime(400)});
        }
    }

    //render isolatehold
    if (offsetIsolateHold && isolateEnabled) {
        XY offset = inputOffsetIsolateHoldOffset();
        SDL_Rect isolateBounds = isolatedFragment.getMinMaxRect();
        SDL_Rect isolateBoundsOffs = isolateBounds;
        isolateBoundsOffs.x += offset.x;
        isolateBoundsOffs.y += offset.y;
        SDL_Rect r = canvas.canvasRectToScreenRect(isolateBounds);
        SDL_Rect r2 = canvas.canvasRectToScreenRect(isolateBoundsOffs);

        SDL_Color accent = getAccentColor();
        SDL_SetRenderDrawColor(g_rd, accent.r, accent.g, accent.b, 0x60);
        SDL_RenderDrawRect(g_rd, &r);
        SDL_SetRenderDrawColor(g_rd, accent.r, accent.g, accent.b, 0x90);
        SDL_RenderDrawRect(g_rd, &r2);
        g_ttp->addTooltip(Tooltip{ {r.x, r.y}, frmt("Offset: {}:{}", offset.x, offset.y), {255,255,255,255}, offsetIsolateHoldTimer.percentElapsedTime(400)});
    }

    //render over/under canvas references
    for (auto& refPanel : openReferencePanels) {
        if (refPanel->currentMode == REFERENCE_OVER_CANVAS) {
            Layer* p = refPanel->getLayer();
            SDL_Rect fit = fitInside(canvasRenderRect, { 0,0, p->w, p->h });
            p->render(fit, (u8)(refPanel->opacity * 255));
        }
    }

    //draw a separate 1x1 grid if the scale is >= 1600%
    if (ssne.showTileGrid && canvas.scale >= 10) {

        SDL_Color gridColor = getAccentColor();
        uint8_t tileGridAlpha = canvas.scale < 16 ? 0x10 * ((canvas.scale - 9) / 7.0) : 0x10;
        SDL_SetRenderDrawColor(g_rd, gridColor.r, gridColor.g, gridColor.b, tileGridAlpha);
        canvas.drawTileGrid({ 1,1 });

    }

    drawTileGrid();
    drawRowColNumbers();
    drawNetworkCanvasClients();
    drawIsolatedFragment();
    drawSymmetryLines();
    renderGuidelines();
    drawSplitSessionFragments();
    drawZoomLines();

    //draw tile repeat preview
    if (keybindLoopTileHeld || (lockedTilePreview.x >= 0 && lockedTilePreview.y >= 0)) {

        XY mouseInCanvasPoint = canvas.screenPointToCanvasPoint({ g_mouseX, g_mouseY });
        if (!keybindLoopTileHeld || (keybindLoopTileHeld && canvas.pointInCanvasBounds(mouseInCanvasPoint))) {

            XY tileDim = ssne.tileDimensions.x != 0 && ssne.tileDimensions.y != 0 ? ssne.tileDimensions : canvas.dimensions;

            XY tilePosition = !keybindLoopTileHeld ? lockedTilePreview :
                XY{
                mouseInCanvasPoint.x / tileDim.x,
                mouseInCanvasPoint.y / tileDim.y
            };

            SDL_Rect paddedTileRect = getPaddedTilePosAndDimensions(tilePosition);
            SDL_Rect tileRect = {
                canvas.currentDrawPoint.x + paddedTileRect.x * canvas.scale,
                canvas.currentDrawPoint.y + paddedTileRect.y * canvas.scale,
                paddedTileRect.w * canvas.scale,
                paddedTileRect.h * canvas.scale
            };
            SDL_Rect canvasClipRect = paddedTileRect;

            for (int yy = -1; yy <= 1; yy++) {
                for (int xx = -1; xx <= 1; xx++) {
                    if (yy == 0 && xx == 0) {
                        continue;
                    }

                    for (Layer* imgLayer : getLayerStack()) {
                        if (!imgLayer->hidden) {
                            uint8_t alpha = imgLayer->layerAlpha;
                            XY position = { tileRect.x + (xx * canvas.scale * paddedTileRect.w),
                                tileRect.y + (yy * canvas.scale * paddedTileRect.h) };
                            SDL_Rect finalTileRect = { position.x, position.y, tileRect.w, tileRect.h };
                            imgLayer->render(finalTileRect, canvasClipRect, alpha);
                        }
                    }
                }
            }

            //lock animation
            if (tileLockTimer.started && (lockedTilePreview.x >= 0 && lockedTilePreview.y >= 0)) {
                SDL_SetRenderDrawColor(g_rd, 0xff, 0xff, 0xff, 0x80);
                double anim = 1.0 - XM1PW3P1(tileLockTimer.percentElapsedTime(300));
                drawLine(XY{ tileRect.x, tileRect.y }, XY{ tileRect.x + tileRect.w, tileRect.y }, anim);
                drawLine(XY{ tileRect.x, tileRect.y }, XY{ tileRect.x, tileRect.y + tileRect.h }, anim);
                drawLine(XY{ tileRect.x + tileRect.w, tileRect.y + tileRect.h }, XY{ tileRect.x, tileRect.y + tileRect.h }, anim);
                drawLine(XY{ tileRect.x + tileRect.w, tileRect.y + tileRect.h }, XY{ tileRect.x + tileRect.w, tileRect.y }, anim);
            }
        }
    }

    renderComments();

    renderUndoStack();
}

void MainEditor::renderCheckerboard()
{
    if (g_config.enableCheckerboard) {
        SDL_Rect canvasRenderRect = canvas.getCanvasOnScreenRect();
        int squareSize = ixmax(1, g_config.checkerboardSize * (g_config.checkerboardScaleWithCanvas ? canvas.scale : 1));

        SDL_Color colPrimary = uint32ToSDLColor(g_config.checkerboardPrimary);
        SDL_Color colSecondary = uint32ToSDLColor(g_config.checkerboardSecondary);

        if (colPrimary.a != 0) {
            SDL_SetRenderDrawColor(g_rd, colPrimary.r, colPrimary.g, colPrimary.b, colPrimary.a);
            SDL_RenderFillRect(g_rd, &canvasRenderRect);
        }

        if (colSecondary.a != 0) {
            bool state = false;
            bool lineInitialState = false;
            SDL_SetRenderDrawColor(g_rd, colSecondary.r, colSecondary.g, colSecondary.b, colSecondary.a);
            for (int y = 0; y < canvasRenderRect.h; y += squareSize) {
                state = lineInitialState;
                lineInitialState = !lineInitialState;
                if (canvasRenderRect.y + y + squareSize < 0) {
                    continue;
                }
                for (int x = 0; x < canvasRenderRect.w; x += squareSize) {
                    if (state) {
                        SDL_Rect r = {
                            canvasRenderRect.x + x,
                            canvasRenderRect.y + y,
                            ixmin(squareSize, canvasRenderRect.w - x),
                            ixmin(squareSize, canvasRenderRect.h - y)
                        };
                        if (r.x + r.w < 0) {
                            state = !state;
                            continue;
                        }
                        if (r.y > g_windowH) {
                            return;
                        }
                        if (r.x > g_windowW) {
                            break;
                        }
                        SDL_RenderFillRect(g_rd, &r);
                    }
                    state = !state;
                }
            }
        }
    }
}

void MainEditor::tick() {

    if (hintOpenScreensInInteractiveMode.size() > 0) {
        for (BaseScreen*& s : hintOpenScreensInInteractiveMode) {
            g_addScreen(s);
        }
        hintOpenScreensInInteractiveMode.clear();
    }

    mainThreadOps.process();

    if (frameAnimationPlaying && frameAnimMSPerFrame > 0) {
        int firstFrameIndex = ssne.animPlayFrom >= 0 && ssne.animPlayFrom < frames.size() ? ssne.animPlayFrom : 0;
        int lastFrameIndex = ssne.animPlayTo >= 0 && ssne.animPlayTo < frames.size() ? ssne.animPlayTo : (frames.size()-1);

        if (lastFrameIndex < firstFrameIndex && lastFrameIndex != -1) {
            int t = lastFrameIndex;
            lastFrameIndex = firstFrameIndex;
            firstFrameIndex = t;
        }

        int numFrames = lastFrameIndex - firstFrameIndex + 1;

        u64 elapsed = frameAnimationStartTimer.elapsedTime();
        elapsed /= frameAnimMSPerFrame;
        elapsed %= numFrames;
        int targetFrame = firstFrameIndex + (int)elapsed;
        if (targetFrame != activeFrame) {
            switchFrame(targetFrame);
        }
    }

    if (g_windowFocused) {
        u64 timestampNow = SDL_GetTicks64() / 1000;
        if (lastTimestamp != timestampNow) {
            lastTimestamp = timestampNow;
            editTime++;
        }
    }

    if (!g_bgOpRunning && !g_currentWindow->hasPopupsOpen()) {

        if (abs(g_gamepad->gamepadLSX) > 0.05f || abs(g_gamepad->gamepadLSY) > 0.05f) {
            canvas.panCanvas({
                (int)(-g_gamepad->gamepadLSX * 10),
                (int)(-g_gamepad->gamepadLSY * 10)
            });
            RecalcMousePixelTargetPoint(g_windowW / 2, g_windowH / 2);
            if (currentBrushMouseDowned) {
                if (currentBrush != NULL) {
                    currentBrush->clickDrag(this,
                        currentBrush->wantDoublePosPrecision() ? mouseHoldPosition2xP : mouseHoldPosition,
                        currentBrush->wantDoublePosPrecision() ? mousePixelTargetPoint2xP : mousePixelTargetPoint);
                }
                mouseHoldPosition = mousePixelTargetPoint;
                mouseHoldPosition2xP = mousePixelTargetPoint2xP;
            }
            currentBrush->mouseMotion(this, currentBrush->wantDoublePosPrecision() ? mousePixelTargetPoint2xP : mousePixelTargetPoint);
        }
        if (joystick != NULL && joystick->enabled) {
            XYd joystickInput = joystick->getInput();
            canvas.panCanvas({
                (int)(joystickInput.x * -10),
                (int)(joystickInput.y * -10)
            });
        }
    }
    else {
        currentBrushMouseDowned = false;
        penPressure = 0;
    }

    canvas.lockToScreenBounds();

    if (isPalettized) {
        MainEditorPalettized* thisUpCast = (MainEditorPalettized*)this;
        uint32_t col = 0;
        if (thisUpCast->pickedPaletteIndex >= 0 && thisUpCast->pickedPaletteIndex < thisUpCast->palette.size()) {
            col = thisUpCast->palette[thisUpCast->pickedPaletteIndex];
        }
        g_gamepad->SetLightbar((col >> 16) & 0xff, (col >> 8) & 0xff, col & 0xff);
    }
    else {
        g_gamepad->SetLightbar((pickedColor >> 16) & 0xff, (pickedColor >> 8) & 0xff, pickedColor & 0xff);
    }

    tickAutosave();
    timerSinceLastSave.startIfNotStarted();

    if (networkCanvasBroadcastRPC) {
        RPCLobbyInfo lobbyInfo;
        lobbyInfo.id = networkCanvasLobbyID;
        lobbyInfo.isPrivate = networkCanvasRPCPrivate;
        lobbyInfo.joinSecret = networkCanvasRPCAddress;
        {
            std::lock_guard<std::recursive_mutex> lock(networkClientsListMutex);
            lobbyInfo.currentSize = networkClients.size();
        }
        lobbyInfo.maxSize = 16;
        g_pushRPCLobbyInfo(lobbyInfo);
    }

    if (networkRunning && (!networkCanvasLastLANBroadcast.started || networkCanvasLastLANBroadcast.elapsedTime() > 3000)) {
        networkCanvasBroadcastToLAN();
    }

    if (closeNextTick) {
        if (!g_currentWindow->hasPopupsOpen()) {
            g_closeScreen(this);
        }
    }
}

void MainEditor::DrawBackground()
{
    static VisualConfigFill fillPrimary = VisualConfigFill("maineditor/bg");
    static VisualConfigFill fillAlt = VisualConfigFill("maineditor/bg_alt");
    static VisualConfigColor canvasBorderC = VisualConfigColor("maineditor/canvas_border");
    static VisualConfigColor canvasBorderAltC = VisualConfigColor("maineditor/canvas_border_alt");
    SDL_Color canvasBorder = canvasBorderC;
    SDL_Color canvasBorderAlt = canvasBorderAltC;

    static bool allowBGAnim = visualConfigValue("maineditor/bg_anim_allowed") == "1";
    (usingAltBG() ? fillAlt : fillPrimary).fill({ 0,0,g_windowW,g_windowH });
    SDL_Color accentColor = getAccentColor();

    if (allowBGAnim) {
        uint64_t bgtimer = g_config.animatedBackground >= 3 ? 0 : SDL_GetTicks64();
        int lineW = UISCALED_UP(60);
        int lineX = UISCALED_UP(400);
        float windowHF = (float)g_windowH;

        //sharp and sharp(static)
        if (g_config.animatedBackground == 1 || g_config.animatedBackground == 3) {
            for (float x = 40 + (bgtimer % 5000 / 5000.0 * lineW); x < g_windowW + lineX; x += lineW) {
                SDL_SetRenderDrawColor(g_rd, accentColor.r, accentColor.g, accentColor.b, 0x40 / (g_windowFocused ? 1 : 3));
                drawLineF({ x,0 }, { x - lineX, windowHF });
                if (g_windowFocused) {
                    SDL_SetRenderDrawColor(g_rd, accentColor.r, accentColor.g, accentColor.b, 0x40 / 2);
                    drawLineF({ x - 1,0 }, { x - lineX - 1, windowHF });
                    SDL_SetRenderDrawColor(g_rd, accentColor.r, accentColor.g, accentColor.b, 0x40 / 3);
                    drawLineF({ x - 2,0 }, { x - lineX - 2, windowHF });
                }

                //backside lines
                SDL_SetRenderDrawColor(g_rd, accentColor.r, accentColor.g, accentColor.b, 0x0d);
                drawLineF({ g_windowW - x, 0 }, { g_windowW - x + lineX / 4 * 6, windowHF });
                SDL_SetRenderDrawColor(g_rd, accentColor.r, accentColor.g, accentColor.b, 0x0d / 2);
                drawLineF({ g_windowW - x - 1, 0 }, { g_windowW - x + lineX / 4 * 6 - 1, windowHF });
            }
        }
        //smooth and smooth(static)
        else if (g_config.animatedBackground == 2 || g_config.animatedBackground == 4) {
            //draw lines in the background
            for (int x = 40 + (bgtimer % 5000 / 5000.0 * lineW); x < g_windowW + lineX; x += lineW) {
                XY l1 = { x, 0 };
                XY l2 = { x - lineX, g_windowH };
                XY ll1 = xyAdd(l1, { 4, 0 });
                XY ll2 = xyAdd(l2, { 4, 0 });
                uint32_t c = PackRGBAtoARGB(accentColor.r, accentColor.g, accentColor.b, 0x40);
                renderGradient(l1, ll1, l2, ll2, c, modAlpha(c, 0), c, modAlpha(c, 0));

                l1 = { g_windowW - x, 0 };
                l2 = { g_windowW - x + lineX / 4 * 6, g_windowH };
                ll1 = xyAdd(l1, { 16, 0 });
                ll2 = xyAdd(l2, { 16, 0 });
                c = PackRGBAtoARGB(accentColor.r, accentColor.g, accentColor.b, 0x06);
                renderGradient(l1, ll1, l2, ll2, c, modAlpha(c, 0), c, modAlpha(c, 0));
                ll1 = xySubtract(l1, { 16,0 });
                ll2 = xySubtract(l2, { 16,0 });
                renderGradient(l1, ll1, l2, ll2, c, modAlpha(c, 0), c, modAlpha(c, 0));
            }
        }
    }

    //draw border around canvas
    canvas.drawCanvasOutline(6, usingAltBG() ? canvasBorderAlt : canvasBorder);
}

void MainEditor::drawSymmetryLines() {
    if (ssne.symmetryEnabled[0]) {
        int symXPos = ssne.symmetryPositions.x / 2;
        bool symXMiddle = ssne.symmetryPositions.x % 2;
        int lineDrawXPoint = canvas.currentDrawPoint.x + symXPos * canvas.scale + (symXMiddle ? canvas.scale /2 : 0);

        SDL_SetRenderDrawColor(g_rd, 255, 255, 255, 0x80);
        SDL_RenderDrawLine(g_rd, lineDrawXPoint, 0, lineDrawXPoint, g_windowH);
    }
    if (ssne.symmetryEnabled[1]) {
        int symYPos = ssne.symmetryPositions.y / 2;
        bool symYMiddle = ssne.symmetryPositions.y % 2;
        int lineDrawYPoint = canvas.currentDrawPoint.y + symYPos * canvas.scale + (symYMiddle ? canvas.scale /2 : 0);

        SDL_SetRenderDrawColor(g_rd, 255, 255, 255, 0x80);
        SDL_RenderDrawLine(g_rd,0, lineDrawYPoint, g_windowW, lineDrawYPoint);
    }
}

void MainEditor::evalIsolatedFragmentRender()
{
    renderedIsolatedFragmentPoints.clear();
    isolatedFragment.forEachScanline([&](ScanlineMapElement sme) {
        if (sme.size.x == 0) {
            return;
        }
        for (int x = 0; x < sme.size.x; x++) {
            XY onCanvasPoint = xyAdd(sme.origin, { x,0 });
            IsolatedFragmentPoint newRenderPoint;
            bool hasPointAbove = isolatedFragment.pointExists(xySubtract(onCanvasPoint, { 0,1 }));
            bool hasPointBelow = isolatedFragment.pointExists(xyAdd(onCanvasPoint, { 0,1 }));
            newRenderPoint.directions |= !hasPointAbove ? FRAGMENT_DIRECTION_UP : 0;
            newRenderPoint.directions |= !hasPointBelow ? FRAGMENT_DIRECTION_DOWN : 0;
            newRenderPoint.directions |= (x == 0) ? FRAGMENT_DIRECTION_LEFT : 0;
            newRenderPoint.directions |= (x == (sme.size.x - 1)) ? FRAGMENT_DIRECTION_RIGHT : 0;
            if (newRenderPoint.directions != 0) {
                newRenderPoint.directions2x = newRenderPoint.directions;
                newRenderPoint.directions2x &= ((x & 1) != 0) ? ~(FRAGMENT_DIRECTION_UP | FRAGMENT_DIRECTION_DOWN) : 0xff;
                newRenderPoint.directions2x &= (hasPointAbove && hasPointBelow && (sme.origin.y & 1) != 0) ? ~(FRAGMENT_DIRECTION_LEFT | FRAGMENT_DIRECTION_RIGHT) : 0xff;

                newRenderPoint.directions4x = newRenderPoint.directions2x;
                newRenderPoint.directions4x &= ((x & 0b11) != 0) ? ~(FRAGMENT_DIRECTION_UP | FRAGMENT_DIRECTION_DOWN) : 0xff;
                newRenderPoint.directions4x &= (hasPointAbove && hasPointBelow && (sme.origin.y & 0b11) != 0) ? ~(FRAGMENT_DIRECTION_LEFT | FRAGMENT_DIRECTION_RIGHT) : 0xff;

                newRenderPoint.onCanvasPixelPosition = onCanvasPoint;
                renderedIsolatedFragmentPoints.push_back(newRenderPoint);
            }
        }
    });
    shouldUpdateRenderedIsolatedFragmentPoints = false;
}

void MainEditor::drawIsolatedFragment()
{
    if (isolateEnabled) {

        SDL_Color lineColor = getAccentColor();

        int xincrement = canvas.scale == 1 ? 3 : canvas.scale < 6 ? 2 : 1;
        int vincrement = canvas.scale <= 2 ? 4 : canvas.scale <= 5 ? 2 : 1;

        int scale = canvas.scale <= 4 ? (canvas.scale == 1 ? 2 : 1) : 0;

        if (shouldUpdateRenderedIsolatedFragmentPoints) {
            evalIsolatedFragmentRender();
        }
        for (IsolatedFragmentPoint& fp : renderedIsolatedFragmentPoints) {
            u8 scaledDirections = scale == 2 ? fp.directions4x :
                                  scale == 1 ? fp.directions2x 
                                  : fp.directions;
            if (scaledDirections == 0) {
                continue;
            }
            XY onScreenPoint = canvas.canvasPointToScreenPoint(fp.onCanvasPixelPosition);
            SDL_Rect onScreenPointRect = canvas.canvasRectToScreenRect({ fp.onCanvasPixelPosition.x, fp.onCanvasPixelPosition.y, 1,1 });
            if (onScreenPoint.y > g_windowH) {
                break;
            }
            else if (onScreenPointRect.y + onScreenPointRect.h < 0) {
                continue;
            }
            SDL_SetRenderDrawColor(g_rd, lineColor.r, lineColor.g, lineColor.b, 0x80);
            if (scaledDirections & FRAGMENT_DIRECTION_UP) {
                drawLine(onScreenPoint, xyAdd(onScreenPoint, { onScreenPointRect.w / (scale ? 1 : 2), 0 }));
            }
            if (scaledDirections & FRAGMENT_DIRECTION_DOWN) {
                drawLine(xyAdd(onScreenPoint, {0, onScreenPointRect.h}), xyAdd(onScreenPoint, { onScreenPointRect.w / (scale ? 1 : 2), onScreenPointRect.h }));
            }
            if (scaledDirections & FRAGMENT_DIRECTION_LEFT) {
                drawLine(onScreenPoint, xyAdd(onScreenPoint, { 0, onScreenPointRect.h / (scale ? 1 : 2) }));
            }
            if (scaledDirections & FRAGMENT_DIRECTION_RIGHT) {
                drawLine(xyAdd(onScreenPoint, { onScreenPointRect.w, 0 }), xyAdd(onScreenPoint, { onScreenPointRect.w, onScreenPointRect.h / (scale ? 1 : 2) }));
            }
        }
    }
}

void MainEditor::drawTileGrid()
{
    if (!ssne.showTileGrid) {
        return;
    }

    SDL_Rect canvasRenderRect = canvas.getCanvasOnScreenRect();
    /*canvasRenderRect.w = texW * scale;
    canvasRenderRect.h = texH * scale;
    canvasRenderRect.x = canvasCenterPoint.x;
    canvasRenderRect.y = canvasCenterPoint.y;*/

    SDL_Color accentColor = ssne.overrideTileGridColor ? uint32ToSDLColor(ssne.tileGridColor) : getAccentColor();

    //draw tile lines
    SDL_Color c = { accentColor.r, accentColor.g, accentColor.b, ssne.tileGridAlpha };
    SDL_SetRenderDrawColor(g_rd, c.r, c.g, c.b, c.a);
    canvas.drawTileGrid(ssne.tileDimensions);

    SDL_SetRenderDrawColor(g_rd, c.r, c.g, c.b, c.a / 3 * 2);
    //draw tile grid padding
    if (ssne.tileDimensions.x != 0) {
        int dx = canvasRenderRect.x;
        while (dx < g_windowW && dx < canvasRenderRect.x + canvasRenderRect.w) {
            dx += ssne.tileDimensions.x * canvas.scale;
            if (ssne.tileGridPaddingBottomRight.x > 0) {
                SDL_RenderDrawLine(g_rd, dx - ssne.tileGridPaddingBottomRight.x * canvas.scale , canvasRenderRect.y, dx - ssne.tileGridPaddingBottomRight.x * canvas.scale, canvasRenderRect.y + canvasRenderRect.h);
            }
        }
    }
    if (ssne.tileDimensions.y != 0) {
        int dy = canvasRenderRect.y;
        while (dy < g_windowH && dy < canvasRenderRect.y + canvasRenderRect.h) {
            dy += ssne.tileDimensions.y * canvas.scale;
            if (ssne.tileGridPaddingBottomRight.y > 0) {
                SDL_RenderDrawLine(g_rd, canvasRenderRect.x, dy - ssne.tileGridPaddingBottomRight.y * canvas.scale, canvasRenderRect.x + canvasRenderRect.w, dy - ssne.tileGridPaddingBottomRight.y * canvas.scale);
            }
        }
    }
}

void MainEditor::renderGuidelines() {
    /*README - FUNCTIONALITY DOCUMENTATION
    * [1] Draw / place vertical or horizontal / diagonal ones at any point
    * [2] Snap to grid lines 
    * [3] "breakpoint" system : shift-lmb to create a "point" on a guideline if a grid is present. the guideline may alter direction after that point
    * [4] option to stop rendering / render specific colour / render all like comments?
    */
   if (ssne.guidelineDisplayMode != GUIDELINE_HIDE_ALL) {
        for (Guideline& guide : ssne.guidelines) {

            SDL_Color guidelineColor = getAccentColor();
            if (ssne.guidelineDisplayMode == GUIDELINE_SHOW_COLORED) {
                u8  a = (pickedColor >> 24) & 0xff,
                    r = (pickedColor >> 16) & 0xff,
                    g = (pickedColor >> 8) & 0xff,
                    b = pickedColor & 0xff;

                hsv h = rgb2hsv({ r / 255.0, g / 255.0, b / 255.0 });
                h.v = dxmax(0.2, h.v);
                h.s /= 2;
                rgb rgbval = hsv2rgb(h);
                guidelineColor = rgb2sdlcolor(rgbval);
            }

            SDL_SetRenderDrawColor(g_rd, guidelineColor.r, guidelineColor.g, guidelineColor.b, 120);
            if (!guide.vertical) {
                //horizontal
                int gYPos = guide.position / 2;
                bool gYMiddle = guide.position % 2;
                int lineDrawYPoint = canvas.currentDrawPoint.y + gYPos * canvas.scale + (gYMiddle ? canvas.scale / 2 : 0);
                SDL_RenderDrawLine(g_rd, 0, lineDrawYPoint, g_windowW, lineDrawYPoint);
            }
            if (guide.vertical) {
                //vertical
                int gXPos = guide.position / 2;
                bool gXMiddle = guide.position % 2;
                int lineDrawXPoint = canvas.currentDrawPoint.x + gXPos * canvas.scale + (gXMiddle ? canvas.scale / 2 : 0);
                SDL_RenderDrawLine(g_rd, lineDrawXPoint, 0, lineDrawXPoint, g_windowH);
            }
        }
    }
}

void MainEditor::drawSplitSessionFragments()
{
    TooltipsLayer localTtp;
    if (splitSessionData.set) {
        for (SplitSessionImage& img : splitSessionData.images) {
            SDL_Rect r = canvas.canvasRectToScreenRect({
                img.positionInOverallImage.x, img.positionInOverallImage.y,
                img.dimensions.x, img.dimensions.y
                });
            SDL_SetRenderDrawColor(g_rd, 0xff, 0xff, 0xff, 0x80);
            SDL_RenderDrawRect(g_rd, &r);

            if (pointInBox({ g_mouseX, g_mouseY }, r)) {
                img.animTimer.startIfNotStarted();
                localTtp.addTooltip(Tooltip{ {ixmax(0,r.x), ixmax(30 + actionbar->wxHeight, r.y - 30)},
                                          img.originalFileName,
                                          {0xff, 0xff, 0xff, 0xff},
                                          img.animTimer.percentElapsedTime(300)});
            }
            else {
                img.animTimer.stop();
            }
        }
    }
    localTtp.renderAll();
}

void MainEditor::drawZoomLines() {
    if (zoomKeyHeld) {
        XY origin = xyAdd(zoomOrigin, {30,0});
        SDL_Rect r = {origin.x, 0, 50 * XM1PW3P1(zoomKeyTimer.percentElapsedTime(500)), g_windowH};
        renderGradient(r, 0xFF000000, 0x00000000, 0xFF000000, 0x00000000);
        SDL_SetRenderDrawColor(g_rd, 0xff, 0xff, 0xff, 0x80);

        drawLine({origin.x + 5, origin.y}, {origin.x + 20, origin.y}, XM1PW3P1(zoomKeyTimer.percentElapsedTime(400)));
        int yy = zoomPixelStep;
        int i = 0;
        SDL_SetRenderDrawColor(g_rd, 0xff, 0xff, 0xff, 0x60);
        while (origin.y + yy < g_windowH || origin.y - yy >= 0) {
            i++;
            drawLine({origin.x + 5, origin.y + yy}, {origin.x + 15, origin.y + yy}, XM1PW3P1(zoomKeyTimer.percentElapsedTime(200, 50 * i)));
            drawLine({origin.x + 15, origin.y - yy}, {origin.x + 5, origin.y - yy}, XM1PW3P1(zoomKeyTimer.percentElapsedTime(200, 50 * i)));
            yy += zoomPixelStep;
        }
    }
}

void MainEditor::drawRowColNumbers()
{
    if (canvas.scale >= 20) {
        const u8 opacity = 0x50;
        SDL_Color textColor = usingAltBG() ? SDL_Color{ 0,0,0,opacity } : SDL_Color{ 255,255,255,opacity };
        SDL_Rect canvasDrawRect = canvas.getCanvasOnScreenRect();
        bool drawHorizontal = canvasDrawRect.y + canvasDrawRect.h < g_windowH;
        int indexOffset = g_config.rowColIndexesStartAt1 ? 1 : 0;
        if (canvasDrawRect.x + canvasDrawRect.w < g_windowW) {
            //vertical
            XY origin = {canvasDrawRect.x + canvasDrawRect.w + 2, canvasDrawRect.y};
            for (int i = 0; i < canvas.dimensions.y + (drawHorizontal ? 0 : 1) && origin.y < g_windowH; i++) {
                if (origin.y >= 0) {
                    int fh = g_fnt->StatStringDimensions(std::to_string(i+ indexOffset)).y;
                    int dy = (canvas.scale / 2) - (fh / 2);
                    g_fnt->RenderString(std::to_string(i+ indexOffset), origin.x, origin.y + dy, textColor);
                }
                origin.y += canvas.scale;
            }
        }
        if (drawHorizontal) {
            //horizontal
            XY origin = {canvasDrawRect.x, canvasDrawRect.y + canvasDrawRect.h + 2};
            for (int i = 0; i < canvas.dimensions.x + 1 && origin.x < g_windowW; i++) {
                if (origin.x >= 0) {
                    int fw = g_fnt->StatStringDimensions(std::to_string(i+ indexOffset)).x;
                    int dx = (canvas.scale / 2) - (fw / 2);
                    g_fnt->RenderString(std::to_string(i+ indexOffset), origin.x + dx, origin.y, textColor);
                }
                origin.x += canvas.scale;
            }
        }
    }
}

void MainEditor::drawNetworkCanvasClients()
{
    std::lock_guard<std::recursive_mutex> lock(networkClientsListMutex);
    for (auto& client : networkClients) {
        if (thisClientInfo != NULL && client->uid == thisClientInfo->uid) {
            //skip myself
            continue;
        }
        SDL_Rect clientRect = canvas.canvasRectToScreenRect({ client->cursorPosition.x, client->cursorPosition.y, 1,1 });
        SDL_Color color = uint32ToSDLColor(0xFF000000 | client->clientColor);
        SDL_SetRenderDrawColor(g_rd, color.r, color.g, color.b, 255);
        SDL_RenderDrawRect(g_rd, &clientRect);
        if (xyDistance({ g_mouseX, g_mouseY }, { clientRect.x, clientRect.y }) < 20) {
            g_ttp->addTooltip(Tooltip{ {clientRect.x + 20, clientRect.y}, client->clientName, color, 1.0 });
        }

        SDL_SetRenderDrawColor(g_rd, color.r, color.g, color.b, 0xA0);
        clientRect = offsetRect(clientRect, 5);
        SDL_RenderDrawRect(g_rd, &clientRect);

        SDL_SetRenderDrawColor(g_rd, color.r, color.g, color.b, 0x40);
        clientRect = offsetRect(clientRect, 15);
        SDL_RenderDrawRect(g_rd, &clientRect);
    }
}

void MainEditor::inputMouseRight(XY at, bool down)
{
    RecalcMousePixelTargetPoint(at.x, at.y);
    inputMouseRightHere(down);
}

void MainEditor::inputMouseRightHere(bool down)
{
    if (currentBrush != NULL && currentBrush->overrideRightClick()) {
        if (down) {
            currentBrush->rightClickPress(this, currentBrush->wantDoublePosPrecision() ? mousePixelTargetPoint2xP : mousePixelTargetPoint);
        }
        else {
            currentBrush->rightClickRelease(this, currentBrush->wantDoublePosPrecision() ? mousePixelTargetPoint2xP : mousePixelTargetPoint);
        }
    }
    else {
        if (down) {
            bool pickFromWholeImage = !g_ctrlModifier;
            setActiveColor(!pickFromWholeImage ? getCurrentLayer()->getPixelAt(mousePixelTargetPoint)
                : pickColorFromAllLayers(mousePixelTargetPoint));
            playColorPickerVFX(pickFromWholeImage);
        }
    }
}

void MainEditor::inputMoveHoldPressed()
{
    layerMoveHold = true;
    layerMoveHoldOrigin = mousePixelTargetPoint;
    layerMoveHoldTimer.start();
}

void MainEditor::inputMoveHoldReleased()
{
    if (layerMoveHold) {
        layerMoveHold = false;
        XY offset = inputMoveHoldOffset();
        if (!xyEqual(offset, { 0,0 })) {
            Layer* l = getCurrentLayer();
            if (l != NULL) {
                commitStateToLayer(l);
                SDL_Rect r = { 0,0,l->w, l->h };
                Layer* ll = isPalettized ? LayerPalettized::tryAllocIndexedLayer(l->w, l->h) : Layer::tryAllocLayer(l->w, l->h);
                if (ll != NULL) {
                    memcpy(ll->pixels32(), l->pixels32(), 4ULL * l->w * l->h);
                    memset(l->pixels32(), isPalettized ? -1 : 0, 4ULL * l->w * l->h);
                    l->blit(ll, offset, r, true);
                    delete ll;
                    l->markLayerDirty();
                }
                else {
                    g_addNotification(NOTIF_MALLOC_FAIL);
                }
            }
        }
    }
}

XY MainEditor::inputMoveHoldOffset()
{
    return xySubtract(mousePixelTargetPoint, layerMoveHoldOrigin);
}

void MainEditor::inputOffsetIsolateHoldPressed()
{
    offsetIsolateHold = true;
    offsetIsolateHoldOrigin = mousePixelTargetPoint;
    offsetIsolateHoldTimer.start();
}

void MainEditor::inputOffsetIsolateHoldReleased()
{
    offsetIsolateHold = false;
    if (isolateEnabled) {
        commitIsolatedFragmentState(isolatedFragment);
        isolatedFragment.offset(inputOffsetIsolateHoldOffset());
        shouldUpdateRenderedIsolatedFragmentPoints = true;
    }
}

XY MainEditor::inputOffsetIsolateHoldOffset()
{
    return xySubtract(mousePixelTargetPoint, offsetIsolateHoldOrigin);
}

void MainEditor::DrawForeground()
{
    drawBottomBar();

    static VisualConfigColor bbTextColor = VisualConfigColor("ui/label/color");
    SDL_Color bbTextColorA0 = { bbTextColor.r,bbTextColor.g,bbTextColor.b, 0xA0 };
    SDL_Color bbTextColorD0 = { bbTextColor.r,bbTextColor.g,bbTextColor.b, 0xD0 };
    SDL_Color bbTextColor90 = { bbTextColor.r,bbTextColor.g,bbTextColor.b, 0x90 };

    int leftX = g_currentWindow->getSafeAreaLeft();
    int rightX = g_currentWindow->getSafeAreaRight();

    int baseFontSize = UISCALED(18);
    int hOffset = UISCALED(28);

    g_fnt->RenderString(frmt("{}x{} ({}%)", canvas.dimensions.x, canvas.dimensions.y, canvas.scale * 100), 2 + leftX, g_windowH - hOffset, bbTextColorA0, baseFontSize);

    XY endpoint = g_fnt->RenderString(frmt("{}:{}", mousePixelTargetPoint.x, mousePixelTargetPoint.y), UISCALED(200) + leftX, g_windowH - hOffset, bbTextColorD0, baseFontSize);
    if (ssne.tileDimensions.x != 0 && ssne.tileDimensions.y != 0) {
        std::string s = frmt("(t{}:{} in{}:{})", 
            (int)floor(mousePixelTargetPoint.x / (float)ssne.tileDimensions.x), 
            (int)floor(mousePixelTargetPoint.y / (float)ssne.tileDimensions.y),
            mousePixelTargetPoint.x%ssne.tileDimensions.x,
            mousePixelTargetPoint.y%ssne.tileDimensions.y);
        endpoint = g_fnt->RenderString(s, endpoint.x + 5, endpoint.y, bbTextColor90, baseFontSize);
    }

    if (currentBrush != NULL) {
        static std::string eraserModeText = TL("vsp.maineditor.erasermode");
        g_fnt->RenderString(frmt("{} {}", currentBrush->getName(), eraserMode ? eraserModeText : ""), ixmax(endpoint.x + UISCALED(30), UISCALED(370) + leftX), g_windowH - hOffset, bbTextColorA0, baseFontSize);
    }

    if (!activePatterns.empty()) {
        g_fnt->RenderString(
            frmt("{} {}", activePatterns.front()->getName(), activePatterns.size() <= 1 ? "" : frmt("(+{})", activePatterns.size()-1)),
            UISCALED(620) + leftX, g_windowH - hOffset, bbTextColorA0, baseFontSize);
    }

    SDL_Color textColor = getAccentColor();

    g_fnt->RenderString(secondsTimeToHumanReadable(editTime), 2 + leftX, g_windowH - hOffset * 2, { textColor.r, textColor.g, textColor.b, (u8)(g_windowFocused ? 0x50 : 0x30) }, baseFontSize);

    XY rightOrigin = { g_windowW - ixmax(rightX, 2), g_windowH - UISCALED(50)};
    if (savedFileGitData.found && g_config.editorShowGitRepo) {
        rightOrigin.y -= UISCALED(18);
        std::string s = frmt("git:  {}:{}", savedFileGitData.friendlyRepoName, savedFileGitData.branch);
        int fw = g_fnt->StatStringDimensions(s, UISCALED(13)).x;
        g_fnt->RenderString(s, rightOrigin.x - fw, rightOrigin.y, SDL_Color{ textColor.r, textColor.g, textColor.b,0x70 }, UISCALED(13));
    }
    if (networkRunning) {
        rightOrigin.y -= UISCALED(18);
        std::string s = frmt("hosting network session :{}", networkCanvasPort);
        int fw = g_fnt->StatStringDimensions(s, UISCALED(13)).x;
        g_fnt->RenderString(s, rightOrigin.x - fw, rightOrigin.y, SDL_Color{ textColor.r, textColor.g, textColor.b,0x70 }, UISCALED(13));
    }
    if (changesSinceLastSave != NO_UNSAVED_CHANGES) {
        rightOrigin.y -= UISCALED(20);
        std::string unsavedSymbol = changesSinceLastSave == CHANGES_RECOVERY_AUTOSAVED ? UTF8_EMPTY_DIAMOND : UTF8_DIAMOND;
        int fw = g_fnt->StatStringDimensions(unsavedSymbol, baseFontSize).x;
        g_fnt->RenderString(unsavedSymbol, rightOrigin.x - fw, rightOrigin.y, SDL_Color{ textColor.r, textColor.g, textColor.b,0x70 }, baseFontSize);

        std::string timeString = frmt("({})", secondsTimeToHumanReadable(timerSinceLastSave.elapsedTime() / 1000));
        int fw2 = g_fnt->StatStringDimensions(timeString, UISCALED(12)).x;
        g_fnt->RenderString(timeString, rightOrigin.x - fw - fw2 - 1, rightOrigin.y, SDL_Color{ textColor.r, textColor.g, textColor.b,0x60 }, UISCALED(12));
    }
    if (timelapseRecorder != NULL) {
        rightOrigin.y -= UISCALED(18);
        std::string s = frmt("Recoding timelapse (frame {})", timelapseRecorder->getFramesWritten());
        int fw = g_fnt->StatStringDimensions(s, UISCALED(13)).x;
        g_fnt->RenderString(s, rightOrigin.x - fw, rightOrigin.y, SDL_Color{ textColor.r, textColor.g, textColor.b,0x70 }, UISCALED(13));
    }
}

void MainEditor::renderComments()
{
    if (ssne.commentViewMode == COMMENTMODE_HIDE_ALL) {
        return;
    }
    static VisualConfigFill commentFill = VisualConfigFill("maineditor/comments/fill");
    TooltipsLayer localTtp;
    localTtp.border = false;
    localTtp.tooltipFill = commentFill.f;

    XY origin = canvas.currentDrawPoint;
    for (CommentData& c : getCommentStack()) {
        XY onScreenPosition = canvas.canvasPointToScreenPoint(c.position); //xyAdd(origin, { c.position.x * scale, c.position.y * scale });
        SDL_Rect iconRect = { onScreenPosition.x, onScreenPosition.y, NSCALE*16, NSCALE*16 };
        SDL_SetTextureAlphaMod(g_iconComment->get(g_rd), 0x80);
        SDL_RenderCopy(g_rd, g_iconComment->get(g_rd), NULL, &iconRect);
        if (ssne.commentViewMode == COMMENTMODE_SHOW_ALL || (ssne.commentViewMode == COMMENTMODE_SHOW_HOVERED && xyDistance(onScreenPosition, XY{ g_mouseX, g_mouseY }) < UISCALED(32))) {
            if (!c.hovered) {
                c.animTimer.start();
                c.hovered = true;
            }
            //int yOffset = 16 * (1.0f- XM1PW3P1(c.animTimer.percentElapsedTime(200)));
            //g_fnt->RenderString(c.data, onScreenPosition.x + 17, onScreenPosition.y + yOffset, SDL_Color{ 255,255,255, (uint8_t)(0xff * c.animTimer.percentElapsedTime(200))});
            localTtp.addTooltip(Tooltip{ XY{onScreenPosition.x + (NSCALE*16)+1, onScreenPosition.y}, c.data, {0xff,0xff,0xff,0xff}, c.animTimer.percentElapsedTime(200)});
        } else {
            c.hovered = false;
        }
    }
    localTtp.renderAll();
}

void MainEditor::renderUndoStack()
{
    XY center = { g_windowW / 2, g_windowH - UISCALED(40) };

    double mouseDistance = abs(center.y - g_mouseY);
    SDL_Color accentColor = getAccentColor();

    if (mouseDistance < UISCALED(30)) {
        undoTimelineHoverTimer.startIfNotStarted();
    } else {
        undoTimelineHoverTimer.stop();
    }

    double hoverTimer = undoTimelineHoverTimer.started ? XM1PW3P1(undoTimelineHoverTimer.percentElapsedTime(300)) : 0;
    double hoverTimerFast = undoTimelineHoverTimer.started ? XM1PW3P1(undoTimelineHoverTimer.percentElapsedTime(200)) : 0;

    if (hoverTimer > 0) {
        static std::string undoText = TL("vsp.maineditor.undostack");
        int xw = g_fnt->StatStringDimensions(undoText, UISCALED(14)).x;
        g_fnt->RenderString(undoText, 
            center.x - (xw / 2), 
            center.y - UISCALED(35 + (20 * (1.0-hoverTimer))), 
            SDL_Color{ accentColor.r,accentColor.g,accentColor.b,(u8)(0x50 * hoverTimer) }, UISCALED(14));
    }

    int xOffset = undoTimer.started ? ((lastUndoWasRedo ? -1 : 1) * UISCALED_UP(5) * XM1PW3P1(undoTimer.percentElapsedTime(200))) : 0;
    center.x += xOffset;

    double tickDistance = UISCALED(10.0 + 10.0*hoverTimerFast);

    for (auto& [stack, d] : std::vector<std::pair<std::vector<UndoStackElementV2*>&, int>> 
        { {undoStack, -1}, {redoStack, 1} }) 
    {
        for (int x = 0; x < stack.size(); x++) {
            int xPos = (int)(center.x + (x+1) * tickDistance * d);
            XY screenPos = {xPos, center.y};
            double distPercent = 0;
            if (undoTimelineHoverTimer.started) {
                double tickMouseDistance = abs(screenPos.x - g_mouseX);
                if (tickMouseDistance < tickDistance/2) {
                    g_ttp->addTooltip(Tooltip{screenPos, stack[stack.size()-1-x]->name()});
                }
                distPercent = tickMouseDistance < 80 ? (1.0 - tickMouseDistance/80.0) : 0;
            }
            SDL_SetRenderDrawColor(g_rd, accentColor.r, accentColor.g, accentColor.b, 0x30 + (u8)(0x70*distPercent));
            drawLine(screenPos, xySubtract(screenPos, {0,UISCALED(10)}));
        }
    }

    //center line
    SDL_SetRenderDrawColor(g_rd, accentColor.r, accentColor.g, accentColor.b, 0x50);
    drawLine(
        xyAdd(center, { 0,UISCALED(2) }),
        xyAdd(center, { 0, -UISCALED(15) }),
        dxmax(0.2, XM1PW3P1(undoTimer.started ? undoTimer.percentElapsedTime(200) : 1.0)));
}

void MainEditor::initLayers()
{
    layerPicker->updateLayers();
}

void MainEditor::setUpWidgets()
{
    compactEditor = g_config.compactEditor;

    mainEditorKeyActions = {
        {
            SDL_SCANCODE_F,
            {
                makeNavbarSection(TL("vsp.nav.file"), g_iconNavbarTabFile,
                {
                    {SDL_SCANCODE_N, { TL("vsp.maineditor.nav.newsession"), [this]() { g_addPopup(new PopupNewImage()); }}},
                    {SDL_SCANCODE_S, { TL("vsp.nav.save"), [this]() { this->trySaveImage(); } } },
                    {SDL_SCANCODE_D, { TL("vsp.maineditor.saveas"), [this]() { this->trySaveAsImage(); } } },
                    {SDL_SCANCODE_W, { TL("vsp.maineditor.nav.forceautosave"), [this]() { this->createRecoveryAutosave(); } } },
                    {SDL_SCANCODE_F, { TL("vsp.maineditor.nav.exportscaled"),
                            [this]() {
                                PopupExportScaled* popup = new PopupExportScaled(this);
                                g_addPopup(popup);
                            }
                        }
                    },
                    {SDL_SCANCODE_E, { TL("vsp.maineditor.exportpal"), [this]() { this->tryExportPalettizedImage(); } } },
                    {SDL_SCANCODE_A, { TL("vsp.maineditor.exportind"), [this]() { this->exportTilesIndividually(); } } },
                    {SDL_SCANCODE_H, { TL("vsp.maineditor.nav.mergeframestospritesheet"), [this]() { this->promptMergeFramesToSpritesheet(); }}},
                    {SDL_SCANCODE_R, { TL("vsp.maineditor.paledit"),
                            [this]() {
                                MainEditorPalettized* newEditor = this->toPalettizedSession();
                                if (newEditor != NULL) {
                                    g_addScreen(newEditor);
                                }
                            }
                        }
                    },
                    {SDL_SCANCODE_C, { TL("vsp.maineditor.copyflattoclipboard"), [this]() { this->copyImageToClipboard(); } } },
                    {SDL_SCANCODE_V, { TL("vsp.cmn.paste"), [this]() { this->promptImageActionFromClipboard(); } } },
//todo: only check if any net interface is available
#if VSP_NETWORKING || VSP_STEAMWORKS
                    {SDL_SCANCODE_M, { TL("vsp.maineditor.startcollab"), [this]() { promptStartNetworkSession(); } } },
#endif
                    {SDL_SCANCODE_T, { "Start/stop recording timelapse", [this]() { if (timelapseRecorder == NULL) timelapsePromptStart(); else timelapseStop(); }}},
                    {SDL_SCANCODE_P, { TL("vsp.maineditor.preference"), [this]() { g_addPopup(new PopupGlobalConfig()); } } },
                    {SDL_SCANCODE_X, { TL("vsp.cmn.close"), [this]() { this->requestSafeClose(); } } },
                })
            }
        },
        {
            SDL_SCANCODE_E,
            {
                makeNavbarSection(TL("vsp.nav.edit"), g_iconNavbarTabEdit, {
                    {SDL_SCANCODE_Z, { TL("vsp.maineditor.undo"), [this]() { this->undo(); } } },
                    {SDL_SCANCODE_R, { TL("vsp.maineditor.redo"), [this]() { this->redo(); } } },
                    {SDL_SCANCODE_X, { TL("vsp.maineditor.symx"),
                            [this]() {
                                this->ssne.symmetryEnabled[0] = !this->ssne.symmetryEnabled[0];
                            }
                        }
                    },
                    {SDL_SCANCODE_Y, { TL("vsp.maineditor.symy"),
                            [this]() {
                                this->ssne.symmetryEnabled[1] = !this->ssne.symmetryEnabled[1];
                            }
                        }
                    },
                    {SDL_SCANCODE_F, { TL("vsp.maineditor.flipallx"), [this]() { this->flipAllLayersOnX(); } } },
                    {SDL_SCANCODE_G, { TL("vsp.maineditor.flipally"), [this]() { this->flipAllLayersOnY(); } } },
                    {SDL_SCANCODE_Q, { TL("vsp.maineditor.rotleft"), [this]() { this->rotateAllLayersFromCommand(false); } } },
                    {SDL_SCANCODE_W, { TL("vsp.maineditor.rotright"), [this]() { this->rotateAllLayersFromCommand(true); } } },
                    {SDL_SCANCODE_C, { TL("vsp.maineditor.rescanv"),
                            [this]() {
                                g_addPopup(new PopupCanvasResize(this, TL("vsp.maineditor.rescanv"), "New canvas size:", this->canvas.dimensions, EVENT_MAINEDITOR_RESIZELAYER));
                            }
                        }
                    },
                    {SDL_SCANCODE_S, { TL("vsp.maineditor.dsel"), [this]() { deselectAndCommitToUndoStack(); } } },
                    {SDL_SCANCODE_I, { TL("vsp.maineditor.invertsel"), [this]() { invertSelectionAndCommitToUndoStack(); } } },
                    {SDL_SCANCODE_V, { TL("vsp.maineditor.rescanv_bytile"),
                            [this]() {
                                if (this->ssne.tileDimensions.x == 0 || this->ssne.tileDimensions.y == 0) {
                                    g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Set the pixel grid first."));
                                }
                                else {
                                    g_addPopup(new PopupTileGeneric(this, "Resize canvas by tile size", "New tile size:", XY{ this->ssne.tileDimensions.x, this->ssne.tileDimensions.y }, EVENT_MAINEDITOR_RESIZELAYER_BY_TILE));
                                }
                            }
                        }
                    },
                    {SDL_SCANCODE_B, { TL("vsp.maineditor.rescanv_ntile"),
                            [this]() {
                                if (this->ssne.tileDimensions.x == 0 || this->ssne.tileDimensions.y == 0) {
                                    g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Set the pixel grid first."));
                                }
                                else {
                                    g_addPopup(new PopupTileGeneric(this, "Resize canvas by tile count", "New tile count:", XY{ (int)ceil(this->canvas.dimensions.x / (float)this->ssne.tileDimensions.x), (int)ceil(this->canvas.dimensions.y / (float)this->ssne.tileDimensions.y) }, EVENT_MAINEDITOR_RESIZELAYER_BY_TILECOUNT));
                                }
                            }
                        }
                    },
                    {SDL_SCANCODE_N, { TL("vsp.maineditor.intscale"),
                            [this]() {
                                g_addPopup(new PopupIntegerScale(this, TL("vsp.maineditor.intscale"), "Scale:", canvas.dimensions, XY{ 1,1 }, EVENT_MAINEDITOR_INTEGERSCALE));
                            }
                        }
                    },
                    {SDL_SCANCODE_M, { TL("vsp.maineditor.canvscale"),
                            [this]() {
                                g_addPopup(new PopupTileGeneric(this, TL("vsp.maineditor.canvscale"), "New size:", this->canvas.dimensions, EVENT_MAINEDITOR_RESCALELAYER));
                            }
                        }
                    },
                    {SDL_SCANCODE_COMMA, { TL("vsp.maineditor.rescanv_reorder"),
                            [this]() {
                                g_addPopup(new PopupTileGeneric(this, TL("vsp.maineditor.rescanv_reorder"), "New size:", this->canvas.dimensions, EVENT_MAINEDITOR_RESIZELAYER_REORDER_TILES));
                            }
                        }
                    },
                    {SDL_SCANCODE_P, { TL("vsp.maineditor.nineseg"),
                            [this]() {
                                g_addScreen(new NineSegmentPatternEditorScreen(this));
                            }
                        }
                    },
                    {SDL_SCANCODE_T, { "Set template info",
                            [this]() {
                                g_addPopup(new PopupSetTemplateInfo(this));
                            }
                        }
                    }
                })
            }
        },
        {
            SDL_SCANCODE_L,
            {
                makeNavbarSection(TL("vsp.maineditor.layer"), g_iconNavbarTabLayer,
                {
                    {SDL_SCANCODE_F, { TL("vsp.maineditor.flipx"),[this]() { this->layer_flipHorizontally();}}},
                    {SDL_SCANCODE_G, { TL("vsp.maineditor.flipy"),[this]() { this->layer_flipVertically(); }}},
                    {SDL_SCANCODE_X, { TL("vsp.maineditor.printcol"),
                            [this]() {
                                g_addNotification(Notification("", frmt("{} colors in current layer", this->getCurrentLayer()->numUniqueColors(true))));
                            }
                        }
                    },
                    {SDL_SCANCODE_R, { TL("vsp.maineditor.renlayer"),[this]() { this->layer_promptRenameCurrent(); }}},
                    {SDL_SCANCODE_S, { TL("vsp.maineditor.isolatealpha"),[this]() { this->layer_selectCurrentAlpha(); }}},
                    {SDL_SCANCODE_A, { TL("vsp.maineditor.removealpha"),[this]() { this->layer_setAllAlpha255(); }}},
                    {SDL_SCANCODE_K, { TL("vsp.maineditor.setckey"),
                            [this]() {
                                PopupPickColor* newPopup = new PopupPickColor(TL("vsp.maineditor.setckey"), TL("vsp.maineditor.setckeydesc"));
                                newPopup->setCallbackListener(EVENT_MAINEDITOR_SETCOLORKEY, this);
                                g_addPopup(newPopup);
                            }
                        }
                    },
                    {SDL_SCANCODE_C, { TL("vsp.maineditor.nav.layer.copylayertoclipboard"),[this]() {this->copyLayerToClipboard(this->getCurrentLayer()); }}},
                    {SDL_SCANCODE_V, { TL("vsp.maineditor.nav.layer.transformlayer"),[this]() {this->layer_promptTransform(); }}},
                    {SDL_SCANCODE_E, { TL("vsp.maineditor.nav.layer.clearselection"),[this]() { this->layer_clearSelectedArea(); }}},
                    {SDL_SCANCODE_W, { TL("vsp.maineditor.nav.layer.fillselection"),[this]() { this->layer_fillActiveColor(); }}},
                    {SDL_SCANCODE_M, { TL("vsp.maineditor.nav.layer.newvariant"),[this]() { this->layer_newVariant(); }}},
                    {SDL_SCANCODE_N, { TL("vsp.maineditor.nav.layer.copyvariant"),[this]() { this->layer_duplicateActiveVariant(); }}},
                    {SDL_SCANCODE_T, { TL("vsp.maineditor.nav.layer.renvariant"),[this]() { this->layer_promptRenameCurrentVariant(); }}},
                })
            }
        },
        {
            SDL_SCANCODE_Q,
            {
                TL("vsp.maineditor.tab.filters"),
                {},
                {
                },
                NULL
            }
        },
        {
            SDL_SCANCODE_R,
            {
                TL("vsp.maineditor.tab.render"),
                {},
                {
                },
                NULL
            }
        },
        {
            SDL_SCANCODE_V,
            makeNavbarSection(TL("vsp.nav.view"), g_iconNavbarTabView,
            {
                {SDL_SCANCODE_R, { "Recenter canvas", [this]() { this->recenterCanvas(); }}},
                {SDL_SCANCODE_F, { "Add reference...",
                        [this]() {
                            PopupFilePicker::PlatformAnyImageImportDialog(this, TL("vsp.popup.addreference"), EVENT_MAINEDITOR_ADD_REFERENCE, true);
                        }
                    }
                },
                {SDL_SCANCODE_V, { "Add reference from clipboard...", [this]() { tryAddReferenceFromClipboard(); }}},
                {SDL_SCANCODE_B, { "Toggle background color", [this]() { TOGGLE(this->ssne.alternateBackground); }}},
                {SDL_SCANCODE_C, { "Toggle comments",
                        [this]() {
                            (*(int*)&this->ssne.commentViewMode)++;
                            (*(int*)&this->ssne.commentViewMode) %= 3;
                            g_addNotification(Notification(frmt("{}",
                                this->ssne.commentViewMode == COMMENTMODE_HIDE_ALL ? "All comments hidden" :
                                this->ssne.commentViewMode == COMMENTMODE_SHOW_HOVERED ? "Comments shown on hover" :
                                "All comments shown"), "", 1500
                            ));
                        }
                    }
                },                    
                {SDL_SCANCODE_L, { "Toggle guidelines",
                        [this]() {
                            (*(int*)&this->ssne.guidelineDisplayMode)++;
                            (*(int*)&this->ssne.guidelineDisplayMode) %= 3;
                            g_addNotification(Notification(frmt("{}",
                                this->ssne.guidelineDisplayMode == GUIDELINE_HIDE_ALL ? "All guidelines hidden" :
                                this->ssne.guidelineDisplayMode == GUIDELINE_SHOW_COLORED ? "Guidelines shown in active color" :
                                "Guidelines shown in UI color"), "", 1500
                            ));
                        }
                    }
                },
                {SDL_SCANCODE_G, { "Set pixel grid...",
                        [this]() { g_addPopup(new PopupSetEditorPixelGrid(this, "Set pixel grid", "Enter grid size <w>x<h>:")); }
                    }
                },
                {SDL_SCANCODE_H, { "Toggle pixel grid", [this]() { togglePixelGrid(); }}},
                {SDL_SCANCODE_Q, { "Reset panel positions", [this]() { repositionWidgets(); }}},
                {SDL_SCANCODE_P, { "Open preview panel...", [this]() { openPreviewPanel(); }}},
                {SDL_SCANCODE_T, { "Open touch mode panel...", [this]() { openTouchModePanel(); }}},
                {SDL_SCANCODE_A, { "Open frames panel...",
                        [this]() {
                            framePicker->enabled = true;
                            framePicker->playPanelOpenVFX();
                        }
                    }
                },
            })
        },
        {
            SDL_SCANCODE_P,
            makeNavbarSection(TL("vsp.nav.preview"), {
                {SDL_SCANCODE_F, { "Preview in separate workspace...", [this]() {g_addScreen(new ViewSessionScreen(this)); } }},
                {SDL_SCANCODE_3, { "Preview 3D cube...",
                        [this]() {
                            if (this->ssne.tileDimensions.x == 0 || this->ssne.tileDimensions.y == 0) {
                                g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Tile grid must be set"));
                                return;
                            }
                            MinecraftBlockPreviewScreen* newScreen = new MinecraftBlockPreviewScreen(this);
                            g_addScreen(newScreen);
                        }
                    }
                },
                {SDL_SCANCODE_S, { "Preview spritesheet...",
                        [this]() {
                            if (this->ssne.tileDimensions.x == 0 || this->ssne.tileDimensions.y == 0) {
                                g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Set the pixel grid first."));
                                return;
                            }
                            SpritesheetPreviewScreen* newScreen = new SpritesheetPreviewScreen(this);
                            g_addScreen(newScreen);
                        }
                    }
                },
                {SDL_SCANCODE_T, { "Preview tileset...",
                        [this]() {
                            if (this->ssne.tileDimensions.x == 0 || this->ssne.tileDimensions.y == 0) {
                                g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Set the pixel grid first."));
                                return;
                            }
                            TilemapPreviewScreen* newScreen = new TilemapPreviewScreen(this);
                            g_addScreen(newScreen);
                        }
                    }
                },
                {SDL_SCANCODE_C, { "Preview cubemap...", [this]() { g_addScreen(new ScreenCubemapPreview(this));}}},
                {SDL_SCANCODE_M, { "Preview Minecraft skin...",
                        [this]() {
                            if (!MinecraftSkinPreviewScreen::dimensionsValidForPreview(this->canvas.dimensions)) {
                                g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Invalid size. Aspect must be 1:1 or 2:1."));
                                return;
                            }
                            g_addScreen(new MinecraftSkinPreviewScreen(this));
                        }
                    }
                },
#if VSP_USE_LIBLCF
                {SDL_SCANCODE_R, { "Preview RPG Maker 2K / 2K3 ChipSet...",
                        [this]() {
                            if (!xyEqual(this->canvas.dimensions, {480, 256})) {
                                g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Dimensions must be 480x256"));
                                return;
                            }
                            RPG2KTilemapPreviewScreen* newScreen = new RPG2KTilemapPreviewScreen(this);
                            g_addScreen(newScreen);
                        }
                    }
                },
#endif
            })
        }
    };

    SDL_Scancode keyorder[] = { SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_T, SDL_SCANCODE_Y, SDL_SCANCODE_U, SDL_SCANCODE_I, SDL_SCANCODE_O, SDL_SCANCODE_P,
                               SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L,
                               SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_V, SDL_SCANCODE_B, SDL_SCANCODE_N, SDL_SCANCODE_M };

    //add print
    if (platformSupportsFeature(VSP_FEATURE_OS_PRINTER)) {
        mainEditorKeyActions[SDL_SCANCODE_F].order.insert(mainEditorKeyActions[SDL_SCANCODE_F].order.begin() + 9, SDL_SCANCODE_L);
        mainEditorKeyActions[SDL_SCANCODE_F].actions[SDL_SCANCODE_L] = {
            TL("vsp.maineditor.nav.print"),
            [this]() {
                PopupIntegerScale* printScalePopup = new PopupIntegerScale(this, TL("vsp.maineditor.nav.print.scale"), TL("vsp.maineditor.nav.print.scale.desc"), canvas.dimensions, {1,1}, EVENT_MAINEDITOR_PRINT, false);
                g_addPopup(printScalePopup);
            }
        };
    }
    if (platformSupportsFeature(VSP_FEATURE_OS_SHARE)) {
        mainEditorKeyActions[SDL_SCANCODE_F].order.insert(mainEditorKeyActions[SDL_SCANCODE_F].order.begin() + 9, SDL_SCANCODE_Q);
        mainEditorKeyActions[SDL_SCANCODE_F].actions[SDL_SCANCODE_Q] = {
            TL("vsp.cmn.share"),
            [this]() {
                Layer* flat = flattenImage();
                platformShareImage(flat);
                delete flat;
            }
        };
    }

    if (platformSupportsFeature(VSP_FEATURE_MULTIWINDOW)) {
        mainEditorKeyActions[SDL_SCANCODE_P].order.insert(mainEditorKeyActions[SDL_SCANCODE_P].order.begin(), SDL_SCANCODE_G);
        mainEditorKeyActions[SDL_SCANCODE_P].actions[SDL_SCANCODE_G] = { 
            "Preview in transparent window...",
            [this]() {
                TransparentViewSessionScreen* s = new TransparentViewSessionScreen(this);
                VSPWindow* w = main_newSingleScreenTransparentWindow(s);
                s->assignWindow((SingleScreenTransparentWindow*)w);
            }
        };
    }
    
    //load filters
    int i = 0;
    for (auto& filter : g_filters) {
        mainEditorKeyActions[SDL_SCANCODE_Q].actions[keyorder[i++]] = {
            filter->name(), [this, filter]() { openFilterUI(filter); }
        };
    }
    //load render filters
    i = 0;
    for (auto& filter : g_renderFilters) {
        mainEditorKeyActions[SDL_SCANCODE_R].actions[keyorder[i++]] = {
            filter->name(), [this, filter]() {
                PopupApplyFilter* newPopup = new PopupApplyFilter(this, this->getCurrentLayer(), filter);
                g_addPopup(newPopup);
                if (filter->getParameters().size() == 0) {
                    newPopup->applyAndClose();
                }
            }
        };
    }
    //load actions
    auto editorActions = joinVectors({ g_defaultEditorActions, externalEditorActions });
    if (editorActions.size() > 0) {
        std::vector<std::pair<SDL_Scancode, NamedOperation>> actions;
        int i = 0;
        for (auto& action : editorActions) {
            actions.push_back({ keyorder[i], { action.name, [this, action]() {action.function(this); } } });
            //todo
            if (++i >= 26) {
                break;
            }
        }
        mainEditorKeyActions[SDL_SCANCODE_A] = makeNavbarSection("Actions", actions);
    }

    navbar = new ScreenWideNavBar(this, mainEditorKeyActions, { SDL_SCANCODE_F, SDL_SCANCODE_E, SDL_SCANCODE_L, SDL_SCANCODE_Q, SDL_SCANCODE_R, SDL_SCANCODE_V, SDL_SCANCODE_P, SDL_SCANCODE_A });
    wxsManager.addDrawable(navbar);

    makeActionBar();

    int leftX = g_currentWindow->getSafeAreaLeft();

    if (g_config.useJoystick) {
        joystick = new UIJoystick();
        wxsManager.addDrawable(joystick);
    }

    colorPicker = new EditorColorPicker(this);
    Panel* colorPickerPanel = colorPicker->getPanel();
    
    wxsManager.addDrawable(colorPickerPanel);
    colorPicker->setColorRGB(pickedColor);
    regenerateLastColors();

    brushPicker = new EditorBrushPicker(this);
    brushPicker->scale(g_config.uiScale);
    brushPicker->reanchor();
    wxsManager.addDrawable(brushPicker);

    layerPicker = new EditorLayerPicker(this);
    layerPicker->anchor = XY{ 1,0 };
    wxsManager.addDrawable(layerPicker);

    framePicker = new EditorFramePicker(this);
    if (frames.size() == 1) {
        framePicker->enabled = false;
    }
    wxsManager.addDrawable(framePicker);

    //this must happen after actionbar init
    setActiveBrush(g_brushes[0]);
    setActiveSinglePattern(g_patterns[0]);

    if (g_lastConfirmInputWasTouch || g_config.editorAlwaysOpenTouchPanel) {
        openTouchModePanel();
    }

    if (compactEditor) {
        
        std::vector<CompactEditorSection> createSections = {
            {colorPickerPanel, g_iconCompactColorPicker},
            {brushPicker, g_iconCompactToolPicker},
            {layerPicker, g_iconCompactLayerPicker},
            {framePicker, g_iconCompactFramePicker}
        };

        SetupCompactEditor(createSections);
    }

    wxsManager.applyScalingToAll(g_config.uiScale);
    repositionWidgets();
}

void MainEditor::repositionWidgets()
{
    int leftX = g_currentWindow->getSafeAreaLeft();
    int rightX = g_currentWindow->getSafeAreaRight();

    XY compactEditorOrigin = { g_currentWindow->getSafeAreaLeft() + UISCALED(100), UISCALED(120) };

    int s10 = UISCALED(10);

    if (colorPicker != NULL) {
        ((PanelUserInteractable*)colorPicker->getPanel())->anchor = { 0,0 };
        colorPicker->getPanel()->position = 
            compactEditor ? compactEditorOrigin
            : XY{ s10 + leftX, UISCALED(67) };
    }

    if (brushPicker != NULL && colorPicker != NULL) {
        Panel* colorPickerPanel = colorPicker->getPanel();
        brushPicker->anchor = {0,0};
        brushPicker->position = 
            compactEditor ? compactEditorOrigin
            : XY{ s10 + leftX, colorPickerPanel->position.y + colorPickerPanel->wxHeight + 3 };
    }

    if (layerPicker != NULL) {
        layerPicker->anchor = { 1,0 };
        layerPicker->position = 
            compactEditor ? compactEditorOrigin
            : XY{ g_windowW - (rightX + layerPicker->wxWidth + s10), UISCALED(80) };
    }

    if (framePicker != NULL && colorPicker != NULL) {
        framePicker->anchor = { 0,0 };
        framePicker->position = 
            compactEditor ? compactEditorOrigin
            : XY{ s10 + colorPicker->getPanel()->getDimensions().x + colorPicker->getPanel()->position.x + leftX, UISCALED(67)};
    }

    if (touchModePanel != NULL) {
        touchModePanel->anchor = { 1,1 };
;        this->touchModePanel->position = {
            g_windowW - this->touchModePanel->wxWidth - ixmax(s10, rightX),
            g_windowH - this->touchModePanel->wxHeight - UISCALED(40) };
    }
    XY p = { 50, 50 };
    for (auto*& refPanel : openReferencePanels) {
        refPanel->position = p;
        refPanel->anchor = { 0,0 };
        p = xyAdd(p, { UISCALED_UP(30), UISCALED_UP(30) });
    }

    if (joystick != NULL) {
        joystick->position = { leftX + UISCALED(120), g_windowH - UISCALED(150) };
    }
}

void MainEditor::deselectAndCommitToUndoStack()
{
    if (isolateEnabled) {
        ScanlineMap old = isolatedFragment;
        isolatedFragment.clear();
        commitIsolatedFragmentState(old);
        isolateEnabled = false;
    }
}

void MainEditor::invertSelectionAndCommitToUndoStack()
{
    if (isolateEnabled) {
        ScanlineMap old = isolatedFragment;
        commitIsolatedFragmentState(old);
        isolatedFragment.clear();
        for (int y = 0; y < canvas.dimensions.y; y++) {
            for (int x = 0; x < canvas.dimensions.x; x++) {
                if (!old.pointExists({ x,y })) {
                    isolatedFragment.addPoint({ x,y });
                }
            }
        }
    }
}

void MainEditor::openFilterUI(BaseFilter* filter)
{
    Layer* currentLayer = this->getCurrentLayer();
    filter->setupParamBounds(currentLayer);
    PopupApplyFilter* newPopup = new PopupApplyFilter(this, currentLayer, filter);
    g_addPopup(newPopup);
    if (filter->getParameters().size() == 0) {
        newPopup->applyAndClose();
    }
}

void MainEditor::SetupCompactEditor(std::vector<CompactEditorSection> createSections)
{
    int y = 120;
    int h = 80;
    for (auto& section : createSections) {
        section.targetPanel->enabled = false;

        UIButton* btn = new UIButton();
        btn->icon = section.icon;
        btn->position = { g_currentWindow->getSafeAreaLeft(), y };
        btn->wxWidth = 80;
        btn->wxHeight = h;
        section.targetPanel->position = xyAdd(btn->position, { 100, 0 });
        btn->onClickCallback = [this, section](UIButton* b) {
            section.targetPanel->enabled = !section.targetPanel->enabled;
            //section.targetPanel->tryMoveOutOfOOB();
            this->wxsManager.forceFocusOn(section.targetPanel);
        };
        wxsManager.addDrawable(btn);

        y += h;
    }
}

void MainEditor::openTouchModePanel()
{
    if (this->touchModePanel == NULL) {
        this->touchModePanel = new EditorTouchToggle(this);
        this->touchModePanel->position = { 
            g_windowW - this->touchModePanel->wxWidth - ixmax(10, g_currentWindow->getSafeAreaRight()), 
            g_windowH - this->touchModePanel->wxHeight - 40};
        this->touchModePanel->anchor = { 1,1 };
        this->addWidget(this->touchModePanel);
    }
}

void MainEditor::makeActionBar()
{
    //action bar
    actionbar = new ScreenWideActionBar({});
    actionbar->position = { 0, navbar->wxHeight };

    int actionBarButtonSize = compactEditor ? 60 : 30;

    UIButton* undoButton = new UIButton("", TL("vsp.maineditor.undo"));
    undoButton->icon = g_iconActionBarUndo;
    undoButton->onClickCallback = [this](UIButton* btn) { undo(); };
    undoButton->wxWidth = actionBarButtonSize;
    undoButton->wxHeight = actionBarButtonSize;

    UIButton* redoButton = new UIButton("", TL("vsp.maineditor.redo"));
    redoButton->icon = g_iconActionBarRedo;
    redoButton->onClickCallback = [this](UIButton* btn) { redo(); };
    redoButton->wxWidth = actionBarButtonSize;
    redoButton->wxHeight = actionBarButtonSize;

    UIButton* saveButton = new UIButton("", TL("vsp.nav.save"));
    saveButton->icon = g_iconActionBarSave;
    saveButton->onClickCallback = [this](UIButton* btn) { if (g_shiftModifier) trySaveAsImage(); else trySaveImage(); };
    saveButton->wxWidth = actionBarButtonSize;
    saveButton->wxHeight = actionBarButtonSize;

    UIButton* zoomoutButton = new UIButton("", TL("vsp.cmn.zoomout"));
    zoomoutButton->icon = g_iconActionBarZoomOut;
    zoomoutButton->onClickCallback = [this](UIButton* btn) { canvas.zoom(-1, { g_windowW / 2, g_windowH / 2 }); };
    zoomoutButton->wxWidth = actionBarButtonSize;
    zoomoutButton->wxHeight = actionBarButtonSize;

    UIButton* zoominButton = new UIButton("", TL("vsp.cmn.zoomin"));
    zoominButton->icon = g_iconActionBarZoomIn;
    zoominButton->onClickCallback = [this](UIButton* btn) { canvas.zoom(1, {g_windowW/2, g_windowH/2}); };
    zoominButton->wxWidth = actionBarButtonSize;
    zoominButton->wxHeight = actionBarButtonSize;

    if (!isPalettized && !g_config.simpleMode) {
        std::vector<std::string> blendModes;
        for (auto& op : blendOperations) {
            blendModes.push_back(TL(op.nameTLKey));
        }
        blendModeDropdown = new UIDropdown(blendModes);
        blendModeDropdown->position = { 195, 350 };
        blendModeDropdown->icon = g_iconBlendMode;
        blendModeDropdown->wxWidth = 150;
        blendModeDropdown->text = blendModes[ssne.blendAlphaMode];
        blendModeDropdown->onDropdownItemSelectedCallback = [this](UIDropdown*, int index, std::string) {
            setBlendMode((BlendMode)index);
        };
    }

    int leftX = g_currentWindow->getSafeAreaLeft();

    toolPropertiesPanel = new Panel();
    toolPropertiesPanel->sizeToContent = true;

    UIStackPanel* actionsStack = UIStackPanel::Horizontal(5, {
        undoButton, redoButton, saveButton, zoomoutButton, zoominButton, blendModeDropdown,
        Panel::Space(50,1), toolPropertiesPanel
    });
    actionsStack->position = { ixmax(5, leftX), 5 };
    actionbar->addDrawable(actionsStack);

    wxsManager.addDrawable(actionbar);
}

void MainEditor::initToolParameters()
{
    ONLY_IN_INTERACTIVE_CONTEXT;
    toolPropertiesPanel->subWidgets.freeAllDrawables();
    int x = 0;
    if (currentBrush != NULL) {
        for (auto& [key, prop] : currentBrush->getProperties()) {
            UILabel* label = new UILabel(prop.name);
            label->position = {x, 4};
            x += label->statSize().x + 20;
            toolPropertiesPanel->subWidgets.addDrawable(label);

            UILabel* valueLabel = NULL;
            if (prop.type != 3) {
                valueLabel = new UILabel();
                valueLabel->position = { x, 4 };
                valueLabel->color.a = 0xa0;
                x += 40;
                toolPropertiesPanel->subWidgets.addDrawable(valueLabel);
            }

            switch (prop.type) {
                case 1: //int
                    {
                        UISlider* slider = new UISlider();
                        slider->setValue(prop.min, prop.max, this->toolProperties[key]);
                        valueLabel->setText(std::to_string((int)slider->getValue(prop.min, prop.max)));
                        slider->wxHeight = 18;
                        slider->wxWidth = 150;
                        slider->position = { x, 8 };
                        slider->onChangeValueCallback = [this, prop, key, valueLabel](UISlider* s, float) {
                            int v = s->getValue(prop.min, prop.max);
                            this->toolProperties[key] = v;
                            valueLabel->setText(std::to_string(v));
                            };
                        toolPropertiesPanel->subWidgets.addDrawable(slider);
                        x += 110;
                    }
                    break;
                case 3: //bool
                    {
                        UICheckbox* chkbx = new UICheckbox("", this->toolProperties[key] == 1);
                        chkbx->position = { x, 3 };
                        chkbx->onStateChangeCallback = [this, key, valueLabel](UICheckbox* c, bool state) {
                            this->toolProperties[key] = state ? 1 : 0;
                        };
                        toolPropertiesPanel->subWidgets.addDrawable(chkbx);
                        x += 60;
                    }
                    break;
            }
        }
    }
    actionbar->evalHeight();
    toolPropertiesPanel->subWidgets.applyScalingToAll(g_config.uiScale);
}

void MainEditor::addWidget(Drawable* wx)
{
    wxsManager.addDrawable(wx);
    wx->scale(g_config.uiScale);
}

void MainEditor::removeWidget(Drawable* wx)
{
    if (!wxsManager.removeDrawable(wx) && wx != NULL && wx->isPanel()) {
        auto deleteTarget = ((Panel*)wx)->getTopmostParent();
        wxsManager.removeDrawable(deleteTarget);
    }

    auto findRefPanel = std::find(openReferencePanels.begin(), openReferencePanels.end(), wx);
    if (findRefPanel != openReferencePanels.end()) {
        openReferencePanels.erase(findRefPanel);
    }
    if (wx == (Drawable*)touchModePanel) {
        touchModePanel = NULL;
    }
}

void MainEditor::RecalcMousePixelTargetPoint(int x, int y) {
    mousePixelTargetPoint = canvas.screenPointToCanvasPoint({ x,y });
    mousePixelTargetPoint2xP =
        XY{
            (int)((canvas.currentDrawPoint.x - x) / (float)(-canvas.scale) / 0.5f),
            (int)((canvas.currentDrawPoint.y - y) / (float)(-canvas.scale) / 0.5f),
        };
}

bool MainEditor::requestSafeClose() {
    if (changesSinceLastSave == NO_UNSAVED_CHANGES) {
        closeThisScreen();
        return true;
    }
    else {
        
        std::string timeSinceLastSaveStr = frmt("{} {}", TL("vsp.maineditor.popup.safeclose.desc2"), secondsTimeToHumanReadable(timerSinceLastSave.elapsedTime() / 1000));

        g_addPopup(new PopupChooseAction(
            TL("vsp.maineditor.popup.safeclose"),
            frmt("{}\n\n{}", TL("vsp.maineditor.popup.safeclose.desc"), timeSinceLastSaveStr),
            {
                { SDL_SCANCODE_N, { TL("vsp.cmn.cancel"), [this]() {}}},
                { SDL_SCANCODE_C, { TL("vsp.cmn.discard"), [this]() { closeThisScreen(); }}},
                { SDL_SCANCODE_S, { TL("vsp.nav.save"), [this]() { trySaveImage(); }}},
            }
        ));
    }
    return false;
}

void MainEditor::zoom(int how_much)
{
    canvas.zoom(how_much);
}

bool MainEditor::isInBounds(XY pos)
{
    return
        canvas.pointInCanvasBounds(pos)
        && (!isolateEnabled || (isolateEnabled && isolatedFragment.pointExists(pos)));
}

void MainEditor::takeInput(SDL_Event evt) {

    DrawableManager::processHoverEventInMultiple({ wxsManager }, evt);

    if (evt.type == SDL_QUIT) {
        if (requestSafeClose()) {
            return;
        }
    }

    LALT_TO_SUMMON_NAVBAR;

    if (evt.type == SDL_DROPFILE) {
        std::string path = evt.drop.data;
        if (!stringEndsWithIgnoreCase(path, ".png") && tryInstallPalette(convertStringOnWin32(path))) {
            g_addNotification(SuccessNotification(TL("vsp.launchpad.paletteinstall"), fileNameFromPath(path)));
            g_reloadColorMap();
            colorPicker->reloadColorLists();
        }
        else {
            promptForImageAction(convertStringOnWin32(path));
        }
    }

    g_keybindManager.processKeybinds(evt, "maineditor", this, true);

    if (hideUI || !DrawableManager::processInputEventInMultiple({wxsManager}, evt)) {

        switch (evt.type) {
            case SDL_EVENT_FINGER_UP:
            case SDL_EVENT_FINGER_DOWN:
            case SDL_EVENT_FINGER_MOTION:
                if (touchMode != TOUCHMODE_PAN) {
                    penPressure = dxmin(1.0, (double)evt.tfinger.pressure);
                    evt = convertTouchToMouseEvent(evt);
                    if (evt.type == SDL_EVENT_MOUSE_BUTTON_DOWN || evt.type == SDL_EVENT_MOUSE_BUTTON_UP) {
                        evt.button.button = touchMode == TOUCHMODE_LEFTCLICK ? SDL_BUTTON_LEFT : SDL_BUTTON_RIGHT;
                    }
                }
                break;

        }

        if (!g_keybindManager.processKeybinds(evt, "maineditor", this, false)) {
            switch (evt.type) {
                case SDL_MOUSEBUTTONDOWN:
                case SDL_MOUSEBUTTONUP:
                    if (evt.button.button == SDL_BUTTON_LEFT) {
                        if (middleMouseHold && evt.button.down) {
                            zoomKeyHeld = true;
                            zoomKeyTimer.start();
                            zoomInitial = 0;
                            zoomOrigin = {(int)evt.button.x, (int)evt.button.y};
                        } else {
                            if (!penDown && evt.button.which != SDL_PEN_MOUSEID) {
                                penPressure = 1.0f;
                                inputBrush(evt.button.down, {(int)evt.button.x, (int)evt.button.y});
                            }
                        }
                    }
                    else if (evt.button.button == SDL_BUTTON_MIDDLE) {
                        middleMouseHold = evt.button.down;
                        zoomKeyHeld = false;
                    }
                    else if (evt.button.button == SDL_BUTTON_RIGHT) {
                        inputMouseRight({ (int)evt.button.x, (int)evt.button.y }, evt.button.down);
                    }
                    break;
    #if __ANDROID__ 
                //limiting this to android because on pc you can just rebind these buttons however you want
                case SDL_EVENT_PEN_BUTTON_DOWN:
                case SDL_EVENT_PEN_BUTTON_UP:
                    if (evt.pbutton.button == 1) {    //this should be the s-pen button
                        //inputMouseRight({ (int)(evt.button.x * g_windowW), (int)(evt.button.y * g_windowH) }, evt.pbutton.down);
                    }
                    break;
    #endif
                case SDL_EVENT_PEN_MOTION:
                    //logprintf("SDL_EVENT_PEN_MOTION: %i  %i %i\n", evt.type == SDL_EVENT_PEN_MOTION, (int)evt.pmotion.x, (int)evt.pmotion.y);
                case SDL_EVENT_MOUSE_MOTION:
                    if (!penDown || evt.type != SDL_EVENT_MOUSE_MOTION) {
                        XY xy = evt.type == SDL_EVENT_PEN_MOTION ? XY{(int)evt.pmotion.x, (int)evt.pmotion.y}
                                                                 : XY{(int)evt.motion.x, (int)evt.motion.y};
                        if (middleMouseHold && zoomKeyHeld) {
                            int zoomDiff = xySubtract(xy, zoomOrigin).y / zoomPixelStep;
                            if (zoomDiff != zoomInitial) {
                                zoom(zoomDiff-zoomInitial);
                                zoomInitial = zoomDiff;
                            }
                        } else {
                            RecalcMousePixelTargetPoint(xy.x, xy.y);
                            if (evt.type == SDL_EVENT_MOUSE_MOTION && middleMouseHold) {
                                canvas.panCanvas({
                                    (int)(evt.motion.xrel) * (g_shiftModifier ? 2 : 1),
                                    (int)(evt.motion.yrel) * (g_shiftModifier ? 2 : 1)
                                });
                            }
                            else if (currentBrushMouseDowned) {
                                if (currentBrush != NULL) {
                                    currentBrush->clickDrag(this, 
                                        currentBrush->wantDoublePosPrecision() ? mouseHoldPosition2xP : mouseHoldPosition,
                                        currentBrush->wantDoublePosPrecision() ? mousePixelTargetPoint2xP : mousePixelTargetPoint);
                                }
                                mouseHoldPosition = mousePixelTargetPoint;
                                mouseHoldPosition2xP = mousePixelTargetPoint2xP;
                            }
                            if (currentBrush != NULL) {
                                currentBrush->mouseMotion(this, currentBrush->wantDoublePosPrecision() ? mousePixelTargetPoint2xP : mousePixelTargetPoint);
                            }
                        }
                    }
                    break;
                case SDL_MOUSEWHEEL:
                    if (g_ctrlModifier && !g_config.scrollWithTouchpad) {
                        colorPicker->actionCtrlScroll(evt.wheel.y);
                    }
                    else if (g_shiftModifier && !g_config.scrollWithTouchpad) {
                        colorPicker->actionShiftScroll(evt.wheel.y);
                    }
                    else {
                        if (g_config.scrollWithTouchpad && !g_ctrlModifier) {
                            canvas.panCanvas({
                                (int)(-(g_shiftModifier ? evt.wheel.y : evt.wheel.x) * 20),
                                (int)((g_shiftModifier ? -evt.wheel.x : evt.wheel.y) * 20)
                            });
                        }
                        else {
                            canvas.zoomFromWheelInput(evt.wheel.y);
                        }
                    }
                    break;
                case SDL_EVENT_KEY_DOWN:
                    {
                        switch (evt.key.scancode) {
                            case SDL_SCANCODE_K:
                                if (g_ctrlModifier && g_shiftModifier && getCurrentLayer()->name == "06062000") {
                                    commitStateToCurrentLayer();
                                    for (int x = 0; x < voidsprite_image_w; x++) {
                                        for (int y = 0; y < voidsprite_image_h; y++) {
                                            SetPixel({x, y}, the_creature[x + y * voidsprite_image_w]);
                                        }
                                    }
                                    g_addNotification(
                                        Notification("hiii!!!!", "hello!!", 7500, g_iconNotifTheCreature, COLOR_INFO));
                                }
                                break;
                        }
                    }
                    break;
                case SDL_FINGERMOTION:
                    if (!penDown) {
                        canvas.takeTouchPanZoomInput(evt);
                    }
                    break;
                case SDL_EVENT_PEN_DOWN:
                case SDL_EVENT_PEN_UP:
                    //loginfo(frmt("pen {} at {}:{}", evt.ptouch.down ? "down" : "up", evt.ptouch.x, evt.ptouch.y));
                    if (!middleMouseHold) {
                        penDown = evt.ptouch.down;
                        inputBrush(evt.ptouch.down, { (int)evt.ptouch.x, (int)evt.ptouch.y });
                    }
                    break;
                case SDL_EVENT_PEN_AXIS:
                    if (evt.paxis.axis == 0) {  //should always be the pressure axis
                        penPressure = evt.paxis.value;
                    }
                    break;
            }
        }
    } else {
        leftMouseHold = false;
        penDown = false;
    }
}

void MainEditor::inputBrush(bool down, XY at)
{
    zoomKeyHeld = false;
    RecalcMousePixelTargetPoint(at.x, at.y);
    inputBrushHere(down);
}

void MainEditor::inputBrushHere(bool down)
{
    if (currentBrush != NULL) {
        //loginfo(frmt("brush {} at {}:{}", down ? "down" : "up", at.x, at.y));
        if (down) {
            if (!currentBrush->isReadOnly()) {
                commitStateToCurrentLayer();
            }
            currentBrush->clickPress(this, currentBrush->wantDoublePosPrecision() ? mousePixelTargetPoint2xP : mousePixelTargetPoint);
            currentBrushMouseDowned = true;
        }
        else {
            if (currentBrushMouseDowned) {
                currentBrush->clickRelease(this, currentBrush->wantDoublePosPrecision() ? mousePixelTargetPoint2xP : mousePixelTargetPoint);
                networkCanvasStateUpdated(activeFrame, selLayer);
                currentBrushMouseDowned = false;
                leftMouseReleaseTimer.start();
            }

        }
    }
    leftMouseHold = down;
    mouseHoldPosition = mousePixelTargetPoint;
    mouseHoldPosition2xP = mousePixelTargetPoint2xP;
}

std::vector<std::string> MainEditor::dropEverythingYoureDoingAndSave()
{
    try {
        return { convertStringToUTF8OnWin32(createRecoveryAutosave(frmt("-crash-{}", g_crashsaveIndex++))) };
    }
    catch (std::exception& e) {
        logerr(frmt("failed to crashsave:\n {}", e.what()));
    }
    return {};
}

void MainEditor::screenResized(XY from, XY to)
{
    BaseScreen::screenResized(from, to);
    if (joystick != NULL && joystick->enabled) {
        int left = g_currentWindow->getSafeAreaLeft();
        joystick->position = { left + UISCALED(120), to.y - UISCALED(150) };
    }
}

void MainEditor::focusOnColorInputTextBox()
{
    wxsManager.forceFocusOn(colorPicker->getPanel());
    colorPicker->forceFocusOnColorInputField();
}

void MainEditor::layer_clearSelectedArea()
{
    commitStateToCurrentLayer();
    getCurrentLayer()->clear(isolateEnabled ? &isolatedFragment : NULL);
    g_addNotification(Notification("Area cleared", "", 1000));
}

void MainEditor::onReturnToScreen()
{
#if VSP_PLATFORM == VSP_PLATFORM_WIN32
    if (penDown) {
        SDL_SetWindowMouseGrab(g_wd, false);
        penDown = false;
        //SDL_SetWindowMouseRect(g_wd, NULL);
    }
#endif

    if (currentBrushMouseDowned) {
        inputBrush(false, { g_mouseX, g_mouseY });
    }
}

void MainEditor::exportIndexed(FileExporter* exporter, PlatformNativePathString name, OperationProgressReport* report)
{
    ENSURE_REPORT_VALID(report);
    bool result = false;

    MainEditorPalettized* rgbConvEditor = NULL;
    if (exporter->exportsWholeSession()) {
        MainEditorPalettized* rgbConvEditor = toPalettizedSession();
    }
    else {
        Layer* f = flattenFrame(getCurrentFrame());
        if (f != NULL) {
            MainEditor* tempEditor = new MainEditor({ f });
            rgbConvEditor = tempEditor->toPalettizedSession();
            delete tempEditor;
        }
    }

    if (rgbConvEditor != NULL) {
        if (exporter->exportsWholeSession()) {
            result = exporter->exportData(name, rgbConvEditor, report, &exportParameters);
        }
        else {
            Layer* l = flattenIndexedFrameWithoutTransparencyIndex(rgbConvEditor->getCurrentFrame(), rgbConvEditor->palette);
            result = exporter->exportData(name, l, report, &exportParameters);
            delete l;
        }
        delete rgbConvEditor;

        if (result) {
#if VSP_PLATFORM == VSP_PLATFORM_EMSCRIPTEN
            emDownloadFile(lastConfirmedSavePath);
#endif
            if (lastWasSaveAs && g_config.openSavedPath) {
                platformOpenFileLocation(lastConfirmedSavePath);
            }
            g_addNotification(SuccessNotification("Success", "File exported successfully."));
        }
        else {
            g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.cmn.error.exportfail")));
        }
    }
    else {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.cmn.error.exportfail")));
    }
}

void MainEditor::eventFileSaved(int evt_id, PlatformNativePathString name, int exporterID)
{
    if (evt_id == EVENT_MAINEDITOR_EXPORTTILES) {
        exporterID--;

        FileExporter* exporter = g_fileExporters[exporterID];
        XY tileCounts = { canvas.dimensions.x / ssne.tileDimensions.x, canvas.dimensions.y / ssne.tileDimensions.y };
        PlatformNativePathString pathOfFile = name.substr(0, name.find_last_of(convertStringOnWin32("/\\")));

        Layer* flatImage = flattenImage();
        for (int y = 0; y < tileCounts.y; y++) {
            for (int x = 0; x < tileCounts.x; x++) {
                SDL_Rect clipRect = { x * ssne.tileDimensions.x, y * ssne.tileDimensions.y, ssne.tileDimensions.x, ssne.tileDimensions.y };
                Layer* clip = flatImage->trim(clipRect);
                if (clip != NULL) {
                    PlatformNativePathString tileName = name + convertStringOnWin32(frmt("_{}_{}{}", x, y, exporter->extension()));
                    if (!exporter->exportsWholeSession()) {
                        exporter->exportData(tileName, clip, g_printOnlyProgressReport, &exportParameters);
#if VSP_PLATFORM == VSP_PLATFORM_EMSCRIPTEN
                        emDownloadFile(tileName);
#endif
                        delete clip;
                    }
                    else {
                        MainEditor* session = new MainEditor(clip);
                        session->trySaveWithExporter(tileName, exporter);
                        delete session;
                    }
                }
                else {
                    g_addNotification(ErrorNotification(TL("vsp.cmn.error"), frmt("Failed to export tile {}:{}", x,y)));
                }
            }
        }
        delete flatImage;
        g_addNotification(SuccessNotification("Success", "Tiles exported"));
    }
}

void MainEditor::eventPopupClosed(int evt_id, BasePopup* p)
{
    if (evt_id == EVENT_MAINEDITOR_RESIZELAYER) {
        cropAllLayersFromCommand(buildCropRectFromAnchor(((PopupCanvasResize*)p)->result, ((PopupCanvasResize*)p)->anchorSelect->selectedAnchor));
        //resizeAllLayersByTileSizeFromCommand(((PopupTileGeneric*)p)->result, false);
    }
    else if (evt_id == EVENT_MAINEDITOR_RESIZELAYER_BY_TILE) {
        resizeAllLayersByTileSizeFromCommand(((PopupTileGeneric*)p)->result);
    }
    else if (evt_id == EVENT_MAINEDITOR_RESIZELAYER_BY_TILECOUNT) {
        resizeAllLayersByTilecountFromCommand(((PopupTileGeneric*)p)->result);
    }
    else if (evt_id == EVENT_MAINEDITOR_INTEGERSCALE) {
        integerScaleAllLayersFromCommand(((PopupIntegerScale*)p)->result, ((PopupIntegerScale*)p)->downscaleCheckbox->isChecked());
    } 
    else if (evt_id == EVENT_MAINEDITOR_RESCALELAYER) {
        rescaleAllLayersFromCommand(((PopupTileGeneric*)p)->result);
    }
    else if (evt_id == EVENT_MAINEDITOR_RESIZELAYER_REORDER_TILES) {
        resizeAllLayersReorderingTilesFromCommand(((PopupTileGeneric*)p)->result);
    }
    else if (evt_id == EVENT_MAINEDITOR_PRINT) {
        XY outScale = ((PopupIntegerScale*)p)->result;
        Layer* flat = flattenImage();
        if (flat != NULL) {
            Layer* flatScaled = flat->copyAllVariantsScaled({ flat->w * outScale.x, flat->h * outScale.y });
            delete flat;
            if (flatScaled != NULL) {
                platformPrintDocument(flatScaled);
                delete flatScaled;
            }
            else {
                g_addNotification(NOTIF_MALLOC_FAIL);
            }
        }
        else {
            g_addNotification(NOTIF_MALLOC_FAIL);
        }
    }
}

void MainEditor::eventColorSet(int evt_id, uint32_t color)
{
    if (evt_id == EVENT_MAINEDITOR_SETCOLORKEY) {
        Layer* l = getCurrentLayer();
        l->colorKey = color;
        l->colorKeySet = true;
        l->markLayerDirty();
    }
}

void MainEditor::eventFileOpen(int evt_id, PlatformNativePathString name, int importerId)
{
    if (evt_id == EVENT_MAINEDITOR_ADD_REFERENCE) {
        tryAddReference(name);
    }
}

void MainEditor::FillTexture() {
    Layer* l = getCurrentLayer();
    int* pixels = (int*)l->pixels32();
    //int pitch;
    //SDL_LockTexture(mainTexture, NULL, (void**)&pixels, &pitch);
    for (int x = 0; x < l->w; x++) {
        for (int y = 0; y < l->h; y++) {
            pixels[x + (y * l->w)] = 0x00000000;
        }
    }
    //SDL_UnlockTexture(mainTexture);
}

void MainEditor::SetPixel(XY position, uint32_t color, bool pushToLastColors, u8 symmetry, bool ignoreIsolate) {
    if ((patternsCanDrawAt(position) ^ invertPattern) && (!replaceAlphaMode || (layer_getPixelAt(position) & 0xFF000000) != 0)) {
        if (ignoreIsolate || !isolateEnabled || isolatedFragment.pointExists(position)) {

            u8 targetColorAlpha = (u8)((eraserMode ? 0 : pickedAlpha) * (uint32ToSDLColor(color).a/255.0));
            u32 colorRGB = color & 0xFFFFFF;
            u32 targetColor = (targetColorAlpha << 24) + colorRGB;

            if (eraserMode) {
                targetColor = modAlpha(targetColor, 0);
            }
            else {
                targetColor = blendOperations[(int)ssne.blendAlphaMode].blendFunction(getCurrentLayer()->getPixelAt(position), targetColor);
            }
            getCurrentLayer()->setPixel(position, targetColor);
            if (pushToLastColors) {
                colorPicker->pushLastColor(color);
            }
        }
    }
    if (ssne.symmetryEnabled[0] && !(symmetry & 0b10)) {
        int symmetryXPoint = ssne.symmetryPositions.x / 2;
        bool symXPointIsCentered = ssne.symmetryPositions.x % 2;
        int symmetryFlippedX = symmetryXPoint + (symmetryXPoint - position.x) - (symXPointIsCentered ? 0 : 1);
        SetPixel(XY{symmetryFlippedX, position.y}, color, pushToLastColors, symmetry | 0b10);
    }
    if (ssne.symmetryEnabled[1] && !(symmetry & 0b1)) {
        int symmetryYPoint = ssne.symmetryPositions.y / 2;
        bool symYPointIsCentered = ssne.symmetryPositions.y % 2;
        int symmetryFlippedY = symmetryYPoint + (symmetryYPoint - position.y) - (symYPointIsCentered ? 0 : 1);
        SetPixel(XY{position.x, symmetryFlippedY}, color, pushToLastColors, symmetry | 0b1);
    }
}

void MainEditor::erasePixel(XY position, u8 symmetry)
{
    getCurrentLayer()->setPixel(position, isPalettized ? -1 : 0x00000000);

    if (ssne.symmetryEnabled[0] && !(symmetry & 0b10)) {
        int symmetryXPoint = ssne.symmetryPositions.x / 2;
        bool symXPointIsCentered = ssne.symmetryPositions.x % 2;
        int symmetryFlippedX = symmetryXPoint + (symmetryXPoint - position.x) - (symXPointIsCentered ? 0 : 1);
        erasePixel(XY{ symmetryFlippedX, position.y }, symmetry | 0b10);
    }
    if (ssne.symmetryEnabled[1] && !(symmetry & 0b1)) {
        int symmetryYPoint = ssne.symmetryPositions.y / 2;
        bool symYPointIsCentered = ssne.symmetryPositions.y % 2;
        int symmetryFlippedY = symmetryYPoint + (symmetryYPoint - position.y) - (symYPointIsCentered ? 0 : 1);
        erasePixel(XY{ position.x, symmetryFlippedY }, symmetry | 0b1);
    }
}

void MainEditor::VisualWandSelectWithOperationAt(XY pos, std::function<void(XY)> forEachPoint)
{
    u32 pixel = pickColorFromAllLayers(pos);
    ScanlineMap ret;
    std::vector<XY> openList;
    openList.push_back(pos);
    std::vector<XY> nextList;
    while (!openList.empty()) {
        for (XY& openListElement : openList) {
            uint32_t pixelRn = pickColorFromAllLayers(openListElement);
            if (pointInBox(openListElement, { 0,0,canvas.dimensions.x, canvas.dimensions.y }) &&
                !ret.pointExists(openListElement) &&
                (pixelRn == pixel || (!isPalettized && pixelRn >> 24 == 0 && pixel >> 24 == 0))) {
                ret.addPoint(openListElement);
                forEachPoint(openListElement);
                XY p[] = {
                    {0,  1 },
                    {0,  -1},
                    {1,  0 },
                    {-1, 0 }
                };
                for (XY& pp : p) {
                    nextList.push_back(xyAdd(openListElement, pp));
                }
            }
        }
        openList = nextList;
        nextList.clear();
    }
}

void MainEditor::DrawLine(XY from, XY to, uint32_t color) {
    rasterizeLine(from, to, [&](XY a)->void {
        SetPixel(a, color);
    });
}

void MainEditor::copyImageToClipboard()
{
    Layer* flat = flattenImage();
    if (flat != NULL) {
        copyLayerToClipboard(flat);
        delete flat;
    } 
}

void MainEditor::copyLayerToClipboard(Layer* l)
{
    Layer* copyTarget = l;
    if (isolateEnabled) {
        copyTarget = visualClipLayer(l, &isolatedFragment);
        if (copyTarget == NULL) {
            return;
        }
    }
    if (platformPutImageInClipboard(copyTarget)) {
        g_addNotification(SuccessNotification(TL("vsp.cmn.copiedtoclipboard"), ""));
    }
    else {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.cmn.error.clipboardcopy")));
    }
    if (copyTarget != l) {
        delete copyTarget;
    }
}

void MainEditor::trySaveImage()
{
    if (splitSessionData.set) {
        g_startNewOperation([this](OperationProgressReport* report) {
            if (saveSplitSession(lastConfirmedSavePath, this, report)) {
                g_tryPushLastFilePath(convertStringToUTF8OnWin32(lastConfirmedSavePath));
                mainThreadOps.add([this]() {
                    timerSinceLastSave.start();
                    changesSinceLastSave = NO_UNSAVED_CHANGES;
                });
            }
        });
    }
    else {
        lastWasSaveAs = false;
        if (!lastConfirmedSave) {
            trySaveAsImage();
        }
        else {
            g_startNewOperation([this](OperationProgressReport* report) {
                if (trySaveWithExporter(lastConfirmedSavePath, lastConfirmedExporter, report)) {
                    g_tryPushLastFilePath(convertStringToUTF8OnWin32(lastConfirmedSavePath));
                }
            });
        }
    }
}

bool MainEditor::trySaveWithExporter(PlatformNativePathString name, FileExporter* exporter, OperationProgressReport* progress)
{
    bool result = false;
    if (exporter->exportsWholeSession()) {
        result = exporter->exportData(name, this, progress, &exportParameters);
    }
    else {
        Layer* flat = this->isPalettized ? flattenIndexedFrameWithoutTransparencyIndex(getCurrentFrame(), ((MainEditorPalettized*)this)->palette) : flattenImage();
        flat->importExportExtdata = makeSingleLayerExtdata();
        result = exporter->exportData(name, flat, progress, &exportParameters);
        delete flat;
    }

    if (result) {
        lastConfirmedSave = true;
        setLastConfirmedSavePath(name);
        lastConfirmedExporter = exporter;
        timerSinceLastSave.start();
        changesSinceLastSave = NO_UNSAVED_CHANGES;
#if VSP_PLATFORM == VSP_PLATFORM_EMSCRIPTEN
        emDownloadFile(lastConfirmedSavePath);
#endif
        if (lastWasSaveAs && g_config.openSavedPath) {
            platformOpenFileLocation(lastConfirmedSavePath);
        }
        thumbnails_removeFromCache(name);
        g_addNotificationFromThread(SuccessNotification(TL("vsp.cmn.filesaved"), "Save successful!"));
    }
    else {
        g_addNotificationFromThread(ErrorNotification("File not saved", "Save failed!"));
    }

    return result;
}

void MainEditor::trySaveAsImage()
{
    if (splitSessionData.set) {
        trySaveImage();
    }
    else {
        lastWasSaveAs = true;
        PopupChooseFormat* popup = PopupChooseFormat::withDefaultExportFormats("Choose format", "");
        popup->setHighlightUdata(lastConfirmedExporter);
        popup->chooseFormatAndDoFileSavePrompt(TL("vsp.popup.saveimage"), [this](FormatDef* f, PlatformNativePathString path) {
            FormatDef ff = *f;
            FileExporter* exporter = (FileExporter*)ff.udata;
            ParamList params = exporter->getParameters();
            if (params.empty()) {
                g_startNewOperation([this, path, ff](OperationProgressReport* report) {
                    if (trySaveWithExporter(path, (FileExporter*)ff.udata, report)) {
                        g_tryPushLastFilePath(convertStringToUTF8OnWin32(path));
                    }
                    });
            }
            else {
                PopupSetParameters* setParamsPopup = new PopupSetParameters(frmt("Export options: {}", ff.name), &exportParameters, &params, "vsp.export.option");
                setParamsPopup->onFinishCallback = [this, path, ff]() {
                    g_startNewOperation([this, path, ff](OperationProgressReport* report) {
                        if (trySaveWithExporter(path, (FileExporter*)ff.udata, report)) {
                            g_tryPushLastFilePath(convertStringToUTF8OnWin32(path));
                        }
                        });
                    };
                g_addPopup(setParamsPopup);
            }
        });
    }
}

//deprecated use ssne keyvals instead
std::map<std::string, std::string> MainEditor::makeSingleLayerExtdata()
{
    std::map<std::string, std::string> ret;
    ret["TileX"] = std::to_string(ssne.tileDimensions.x);
    ret["TileY"] = std::to_string(ssne.tileDimensions.y);
    ret["TilePadRX"] = std::to_string(ssne.tileGridPaddingBottomRight.x);
    ret["TilePadBY"] = std::to_string(ssne.tileGridPaddingBottomRight.y);
    ret["SymX"] = std::to_string(ssne.symmetryPositions.x);
    ret["SymY"] = std::to_string(ssne.symmetryPositions.y);
    ret["SymEnabledX"] = ssne.symmetryEnabled[0] ? "1" : "0";
    ret["SymEnabledY"] = ssne.symmetryEnabled[1] ? "1" : "0";
    ret["CommentData"] = makeCommentDataString(getCurrentFrame());
    ret["UsingAltBG"] = usingAltBG() ? "1" : "0";
    return ret;
}
//just get rid of this whole system while you're at it some time in the future
void MainEditor::loadSingleLayerExtdata(Layer* l) {
    try {
        auto kvmap = l->importExportExtdata;
        if (kvmap.contains("TileX")) { ssne.tileDimensions.x = std::stoi(kvmap["TileX"]); }
        if (kvmap.contains("TileY")) { ssne.tileDimensions.y = std::stoi(kvmap["TileY"]); }
        if (kvmap.contains("TilePadRX")) { ssne.tileGridPaddingBottomRight.x = std::stoi(kvmap["TilePadRX"]); }
        if (kvmap.contains("TilePadBY")) { ssne.tileGridPaddingBottomRight.y = std::stoi(kvmap["TilePadBY"]); }
        if (kvmap.contains("SymX")) { ssne.symmetryPositions.x = std::stoi(kvmap["SymX"]); }
        if (kvmap.contains("SymY")) { ssne.symmetryPositions.y = std::stoi(kvmap["SymY"]); }
        if (kvmap.contains("SymEnabledX")) { ssne.symmetryEnabled[0] = kvmap["SymEnabledX"] == "1"; }
        if (kvmap.contains("SymEnabledY")) { ssne.symmetryEnabled[1] = kvmap["SymEnabledY"] == "1"; }
        if (kvmap.contains("CommentData")) { frames.front()->comments = parseCommentDataString(kvmap["CommentData"]); }
        if (kvmap.contains("UsingAltBG")) { setAltBG(kvmap["UsingAltBG"] == "1"); }
    }
    catch (std::exception e) {}
}

std::string MainEditor::makeCommentDataString(Frame* f)
{
    std::string commentsData = "";
    commentsData += std::to_string(f->comments.size()) + ';';
    for (CommentData& c : f->comments) {
        commentsData += std::to_string(c.position.x) + ';';
        commentsData += std::to_string(c.position.y) + ';';
        std::string sanitizedData = c.data;
        std::replace(sanitizedData.begin(), sanitizedData.end(), ';', '\1');
        commentsData += sanitizedData + ';';
    }
    return commentsData;
}

std::vector<CommentData> MainEditor::parseCommentDataString(std::string data)
{
    std::vector<CommentData> ret;
    std::string commentsData = data;
    int nextSC = commentsData.find_first_of(';');
    int commentsCount = std::stoi(commentsData.substr(0, nextSC));
    commentsData = commentsData.substr(nextSC + 1);
    for (int x = 0; x < commentsCount; x++) {
        CommentData newComment;
        nextSC = commentsData.find_first_of(';');
        newComment.position.x = std::stoi(commentsData.substr(0, nextSC));
        commentsData = commentsData.substr(nextSC + 1);
        nextSC = commentsData.find_first_of(';');
        newComment.position.y = std::stoi(commentsData.substr(0, nextSC));
        commentsData = commentsData.substr(nextSC + 1);
        nextSC = commentsData.find_first_of(';');
        newComment.data = commentsData.substr(0, nextSC);
        std::replace(newComment.data.begin(), newComment.data.end(), '\1', ';');
        commentsData = commentsData.substr(nextSC + 1);
        ret.push_back(newComment);
    }
    return ret;
}

void MainEditor::recenterCanvas()
{
    canvas.recenter();
}

void MainEditor::discardEndOfUndoStack() {
    if (!undoStack.empty()) {
        auto*& e = undoStack.front();
        e->discardFromRedo = false;
        delete e;

        undoStack.erase(undoStack.begin());
    }
}

void MainEditor::checkAndDiscardEndOfUndoStack()
{
    while (undoStack.size() > g_config.maxUndoHistory) {
        discardEndOfUndoStack();
    }
}

bool MainEditor::layerExistsInSession(Layer* l)
{
    for (auto*& f : frames) {
        for (auto*& layer : f->layers) {
            if (layer == l) {
                return true;
            }
        }
    }
    return false;
}

void MainEditor::commitStateToLayer(Layer* l)
{
    if (layerExistsInSession(l)) {
        addToUndoStack(UndoLayerModified::fromCurrentState(l));
        networkCanvasStateUpdated(activeFrame, indexOfLayer(l));
        timelapsePush();
    }
    else {
        logerr("(commitStateToLayer) layer does not exist in session");
    }
}

void MainEditor::commitStateToCurrentLayer()
{
    if (!getLayerStack().empty()) {
        commitStateToLayer(getCurrentLayer());
    }
}

void MainEditor::commitIsolatedFragmentState(ScanlineMap old)
{
    addToUndoStack(new UndoSelectionChanged(isolateEnabled ? old : ScanlineMap(), isolatedFragment));
}

uint32_t MainEditor::pickColorFromAllLayers(XY pos)
{
    uint32_t c = 0;
    auto& layerStack = getLayerStack();
    for (int x = layerStack.size() - 1; x >= 0; x--) {
        if (layerStack[x]->hidden) {
            continue;
        }
        uint32_t nextC = layerStack[x]->getPixelAt(pos, false);
        if ((c & 0xff000000) == 0 && (nextC & 0xff000000) == (0xff<<24)) {
            return nextC;
        }
        else {
            c = alphaBlend(nextC, c);
        }
    }
    return c;
}

void MainEditor::addToUndoStack(UndoStackElementV2* undo)
{
    if (!undoCaptureGroups.empty()) {
        undoCaptureGroups.back()->elements.push_back(undo);
    } else {
        lastUndoWasRedo = true;
        undoTimer.start();
        discardRedoStack();
        undoStack.push_back(undo);
        checkAndDiscardEndOfUndoStack();
        changesSinceLastSave = HAS_UNSAVED_CHANGES;
        networkCanvasStateUpdated(activeFrame, indexOfLayer(undo->getAffectedLayer()));
    }
}

void MainEditor::discardUndoStack()
{
    while (!undoStack.empty()) {
        discardEndOfUndoStack();
    }
}

void MainEditor::discardRedoStack()
{
    //clear redo stack
    for (auto& e : redoStack) {
        e->discardFromRedo = true;
        delete e;
    }
    redoStack.clear();
}

void MainEditor::undo()
{
    if (!undoStack.empty()) {
        if (leftMouseHold && !currentBrush->isReadOnly()) {
            inputBrushHere(false);
        }
        undoTimer.start();
        lastUndoWasRedo = false;
        auto*& l = undoStack.back();
        l->undo(this);
        undoStack.pop_back();
        changesSinceLastSave = HAS_UNSAVED_CHANGES;
        redoStack.push_back(l);
        networkCanvasStateUpdated(activeFrame, indexOfLayer(l->getAffectedLayer()));
    }
    else {
        g_addNotification(ErrorNotification("Nothing to undo", ""));
    }
}

void MainEditor::redo()
{
    if (!redoStack.empty()) {
        undoTimer.start();
        lastUndoWasRedo = true;
        auto*& l = redoStack.back();
        l->redo(this);
        redoStack.pop_back();
        changesSinceLastSave = HAS_UNSAVED_CHANGES;
        undoStack.push_back(l);
        networkCanvasStateUpdated(activeFrame, indexOfLayer(l->getAffectedLayer()));
    }
    else {
        g_addNotification(ErrorNotification("Nothing to redo", ""));
    }
}

void MainEditor::newFrame()
{
    std::lock_guard<std::recursive_mutex> lock(framesMutex);
    if (splitSessionData.set) {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Frames not supported in split session mode"));
        return;
    }
    Layer* nlayer = isPalettized ? LayerPalettized::tryAllocIndexedLayer(canvas.dimensions.x, canvas.dimensions.y)
                                 : Layer::tryAllocLayer(canvas.dimensions.x, canvas.dimensions.y);
    if (nlayer != NULL) {
        if (isPalettized) {
            ((LayerPalettized*)nlayer)->palette = (((MainEditorPalettized*)this)->palette);
        }
        Frame* nFrame = new Frame();
        nFrame->layers.push_back(nlayer);
        frames.insert(frames.begin() + activeFrame + 1, nFrame);
        framePicker->enabled = true;
        //loginfo("new frame added");
        framePicker->createFrameButtons();
        addToUndoStack(new UndoFrameCreated(nFrame, activeFrame + 1));
        switchFrame(activeFrame + 1);
        framePicker->flashFrame(activeFrame);
    }
    else {
        g_addNotification(NOTIF_MALLOC_FAIL);
    }
}

void MainEditor::duplicateFrame(int index)
{
    std::lock_guard<std::recursive_mutex> lock(framesMutex);
    if (splitSessionData.set) {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Frames not supported in split session mode"));
        return;
    }
    Frame* nFrame = getCurrentFrame()->copy();
    frames.insert(frames.begin() + index + 1, nFrame);
    framePicker->createFrameButtons();
    framePicker->enabled = true;
    addToUndoStack(new UndoFrameCreated(nFrame, index + 1));
    switchFrame(index + 1);
    framePicker->flashFrame(activeFrame);
}

void MainEditor::deleteFrame(int index)
{
    std::lock_guard<std::recursive_mutex> lock(framesMutex);
    if (index >= 0 && index < frames.size()) {
        if (frames.size() != 1) {
            Frame* target = frames[index];
            frames.erase(frames.begin() + index);
            if (activeFrame >= frames.size()) {
                switchFrame(frames.size() - 1);
            }
            else {
                switchFrame(activeFrame);
            }
            addToUndoStack(new UndoFrameRemoved(target, index));
        } else {
            g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Cannot delete last frame"));
            return;
        }
    }
}

void MainEditor::switchFrame(int index)
{
    if (activeFrame >= 0 && activeFrame < frames.size()) {
        getCurrentFrame()->activeLayer = selLayer;
    }
    activeFrame = ixmax(0, ixmin(frames.size()-1, index));
    //loginfo(frmt("switching to frame {}", index));
    selLayer = ixmin(getCurrentFrame()->layers.size()-1, getCurrentFrame()->activeLayer);
    ONLY_IN_INTERACTIVE_CONTEXT;
    g_fullFramerateThisFrame = true;
    layerPicker->updateLayers();
    framePicker->createFrameButtons();
}

void MainEditor::prerenderAllFrames()
{
    for (auto*& f : frames) {
        for (auto*& l : f->layers) {
            l->prerender();
        }
    }
}

void MainEditor::moveFrameLeft(int index)
{
    std::lock_guard<std::recursive_mutex> lock(framesMutex);
    if (index > 0 && index <= frames.size() - 1) {
        Frame* target = frames[index];
        frames.erase(frames.begin() + index);
        frames.insert(frames.begin() + index - 1, target);
        framePicker->createFrameButtons();
        addToUndoStack(new UndoFrameReordered(target, index, index - 1));
        if (index == activeFrame) {
            switchFrame(index - 1);
        }
    }
}

void MainEditor::moveFrameRight(int index)
{
    std::lock_guard<std::recursive_mutex> lock(framesMutex);
    if (index >= 0 && index < frames.size() - 1) {
        Frame* target = frames[index];
        frames.erase(frames.begin() + index);
        frames.insert(frames.begin() + index + 1, target);
        framePicker->createFrameButtons();
        addToUndoStack(new UndoFrameReordered(target, index, index + 1));
        if (index == activeFrame) {
            switchFrame(index + 1);
        }
    }
}

void MainEditor::toggleFrameAnimation()
{
    frameAnimationPlaying = !frameAnimationPlaying;
    if (frameAnimationPlaying) {
        prerenderAllFrames();
    }
    frameAnimationStartTimer.start();
}

void MainEditor::setAnimFrom(int index)
{
    ssne.animPlayFrom = (index == 0 || index == ssne.animPlayFrom) ? -1 : index;
    if (ssne.animPlayTo != -1 && ssne.animPlayFrom > ssne.animPlayTo) {
        int t = ssne.animPlayFrom;
        ssne.animPlayFrom = ssne.animPlayTo + 1;
        ssne.animPlayTo = t;
    }
}

void MainEditor::setAnimTo(int index)
{
    ssne.animPlayTo = index == ssne.animPlayTo ? -1 : index;
    if (ssne.animPlayFrom != -1 && ssne.animPlayFrom > ssne.animPlayTo) {
        int t = ssne.animPlayFrom;
        ssne.animPlayFrom = ssne.animPlayTo + 1;
        ssne.animPlayTo = t;
    }
}

void MainEditor::setMSPerFrame(int ms)
{
    if (framePicker != NULL) {
        framePicker->msPerFrameInput->setText(std::to_string(ms));
    }
}

void MainEditor::renderFrameTo(Frame* f, SDL_Texture* target, bool clear)
{
    g_pushRenderTarget(target);

    if (clear) {
        SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 0);
        SDL_RenderClear(g_rd);
    }

    for (auto& l : f->layers) {
        if (!l->hidden) {
            l->render({ 0,0,l->w,l->h }, l->layerAlpha);
        }
    }

    g_popRenderTarget();
}

Layer* MainEditor::stitchAllFramesIntoSpritesheet(int numInRow)
{
    numInRow = ixmax(1, numInRow);
    int tilesX = ixmin(numInRow, frames.size());
    int tilesY = align(frames.size(), numInRow) / numInRow;

    int frameW = canvas.dimensions.x;
    int frameH = canvas.dimensions.y;

    XY size = { frameW * tilesX, frameH * tilesY };
    Layer* l = isPalettized ? LayerPalettized::tryAllocIndexedLayer(size.x, size.y) : Layer::tryAllocLayer(size.x, size.y);
    if (l != NULL) {
        if (isPalettized) {
            ((LayerPalettized*)l)->palette = ((MainEditorPalettized*)this)->palette;
        }

        for (int i = 0; i < frames.size(); i++) {
            Layer* flat = isPalettized ? flattenIndexedFrameKeepingTransparencyIndex(frames[i], ((LayerPalettized*)l)->palette) 
                : flattenFrame(frames[i]);

            XY position = { frameW * (i % tilesX), frameH * (i / tilesX) };

            if (flat != NULL) {
                l->blit(flat, position, { 0,0, frameW, frameH }, true);
                delete flat;
            }
            else {
                logerr(frmt("Error flattening frame {}", i));
                g_addNotificationFromThread(NOTIF_MALLOC_FAIL);
            }

        }
    }
    else {
        g_addNotificationFromThread(NOTIF_MALLOC_FAIL);
    }
    return l;
}

void MainEditor::promptMergeFramesToSpritesheet()
{
    ParamList params = {
        INT_PARAM("mergeframes.framesinrow", 1, frames.size(), ixmin(4, frames.size()))
    };
    PopupSetParameters* setParamsPopup = new PopupSetParameters(TL("vsp.maineditor.nav.mergeframestospritesheet"), &exportParameters, &params, "vsp.export.option");
    setParamsPopup->onFinishCallback = [this]() {
        int framesInRow = exportParameters.getInt("mergeframes.framesinrow");
        Layer* l = stitchAllFramesIntoSpritesheet(framesInRow);
        if (l != NULL) {
            g_addScreen(l->isPalettized ? new MainEditorPalettized((LayerPalettized*)l) : new MainEditor(l));
        }
    };
    g_addPopup(setParamsPopup);
}

void MainEditor::setActiveSinglePattern(Pattern* newPattern)
{
    activePatterns.clear();
    activePatterns.push_back(newPattern);
}

bool MainEditor::togglePatternInPatternStack(Pattern* newPattern)
{
    auto find = std::find(activePatterns.begin(), activePatterns.end(), newPattern);
    if (find == activePatterns.end()) {
        activePatterns.push_back(newPattern);
        return true;
    }
    else if (activePatterns.size() > 1) {
        activePatterns.erase(find);
    }
    return false;
}

bool MainEditor::isPatternActive(Pattern* p)
{
    return std::find(activePatterns.begin(), activePatterns.end(), p) != activePatterns.end();
}

bool MainEditor::patternsCanDrawAt(XY pos)
{
    bool r;
    if (ssne.patternAdditiveMode) {
        r = false;
        for (Pattern*& p : activePatterns) {
            r |= p->canDrawAt(pos);
            if (r) { break; }
        }
    }
    else {
        r = true;
        for (Pattern*& p : activePatterns) {
            r &= p->canDrawAt(pos);
            if (!r) { break; }
        }
    }
    return r;
}

Layer* MainEditor::layerAt(int index)
{
    return getLayerStack().size() > index ? getLayerStack()[index] : NULL;
}

Layer* MainEditor::newLayer()
{
    Layer* nl = Layer::tryAllocLayer(canvas.dimensions.x, canvas.dimensions.y);
    if (nl != NULL) {
        auto& layerStack = getLayerStack();
        nl->name = frmt("New Layer {}", layerStack.size() + 1);
        int insertAtIdx = std::find(layerStack.begin(), layerStack.end(), getCurrentLayer()) - layerStack.begin() + 1;
        layerStack.insert(layerStack.begin() + insertAtIdx, nl);
        switchActiveLayer(insertAtIdx);

        addToUndoStack(new UndoLayerCreated(getCurrentFrame(), nl, insertAtIdx));
    }
    else {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.cmn.error.mallocfail")));
    }
    return nl;
}

void MainEditor::deleteLayer(int index) {
    if (getLayerStack().size() <= 1) {
        g_addNotification(ErrorNotification("Can't delete the last layer", ""));
        return;
    }

    auto& layers = getLayerStack();
    Layer* layerAtPos = layers[index];
    layers.erase(layers.begin() + index);
    if (selLayer >= layers.size()) {
        switchActiveLayer(layers.size() - 1);
    }

    addToUndoStack(new UndoLayerRemoved(getCurrentFrame(), layerAtPos, index));
}

void MainEditor::regenerateLastColors()
{
    if (getLayerStack().empty()) {
        return;
    }
    colorPicker->clearLastColors();
    Layer* flatLayer = flattenImage();
    auto colorPalette = flatLayer->get256MostUsedColors();
    delete flatLayer;
    for (auto& c : colorPalette) {
        colorPicker->pushLastColor(c);
    }
}

void MainEditor::setActiveColor(uint32_t col)
{
    ONLY_IN_INTERACTIVE_CONTEXT;
    colorPicker->setColorRGB(col);
}

void MainEditor::setActiveAlpha(uint8_t alpha)
{
    ONLY_IN_INTERACTIVE_CONTEXT;
    if (!isPalettized) {
        pickedAlpha = alpha;
        colorPicker->updateAlphaSlider();
    }
}

uint32_t MainEditor::getActiveColor()
{
    return pickedColor;
}

void MainEditor::playColorPickerVFX(bool inward)
{
    g_newVFX(VFX_COLORPICKER, 500, pickedColor, { g_mouseX, g_mouseY,-1,-1 }, { inward ? 1u : 0u });
}

void MainEditor::setActiveBrush(BaseBrush* b)
{
    ONLY_IN_INTERACTIVE_CONTEXT;
    if (currentBrush != NULL) {
        currentBrush->resetState();
    }
    currentBrush = b;
    for (auto& prop : currentBrush->getProperties()) {
        if (!toolProperties.contains(prop.first)) {
            toolProperties[prop.first] = prop.second.defaultValue;
        }
    }
    brushPicker->updateActiveBrushButton(b);
    if (g_config.resetEraserOnToolSwitch) {
        colorPicker->setEraserMode(false);
    }
    initToolParameters();
}

void MainEditor::setBlendMode(BlendMode b)
{
    b = (BlendMode)ixmax(0, ixmin(blendOperations.size() - 1, (int)b));
    ssne.blendAlphaMode = b;
    ONLY_IN_INTERACTIVE_CONTEXT;
    if (blendModeDropdown != NULL) {
        blendModeDropdown->text = TL(blendOperations[(int)b].nameTLKey);
    }
}

void MainEditor::tickAutosave()
{
    if (!autosaveTimer.started) {
        autosaveTimer.start();
    }

    if (g_config.autosaveInterval > 0 && changesSinceLastSave == HAS_UNSAVED_CHANGES) {
        if (autosaveTimer.elapsedTime() > g_config.autosaveInterval * 1000 * 60) {
            autosaveTimer.start();
            createRecoveryAutosave();
        }
    }
}

PlatformNativePathString MainEditor::createRecoveryAutosave(std::string insertIntoFilename)
{
    tm ltm = getLocalTime();
    std::string autosaveName = "autosave" + frmt("{}_{}-{:02}-{:02}--{:02}-{:02}-{:02}", insertIntoFilename, ltm.tm_year + 1900, ltm.tm_mon + 1, ltm.tm_mday, ltm.tm_hour, ltm.tm_min, ltm.tm_sec) + ".voidsn";
    try {
        std::filesystem::path confPath = platformEnsureDirAndGetConfigFilePath();
        auto autosavePath = confPath.parent_path() / "autosaves" / autosaveName;
        if (voidsnExporter->exportData(autosavePath, this, g_printOnlyProgressReport, &exportParameters)) {
            g_addNotification(SuccessNotification("Recovery autosave", "Autosave successful"));
            changesSinceLastSave = CHANGES_RECOVERY_AUTOSAVED;
            return autosavePath;
        }
        else {
            g_addNotification(ErrorNotification("Recovery autosave", "Autosave failed"));
        }
    }
    catch (std::exception e) {
        g_addNotification(ErrorNotification("Recovery autosave", "Exception during autosave"));
    }
    return PlatformNativePathString();
}

//todo: clean all of that up
bool MainEditor::usingAltBG()
{
    return ssne.alternateBackground;
}
void MainEditor::setAltBG(bool useAltBG)
{
    ssne.alternateBackground = useAltBG;
}

SDL_Color MainEditor::getAccentColor() 
{
    static VisualConfigColor accentMain = VisualConfigColor("maineditor/accent");
    static VisualConfigColor accentAlt = VisualConfigColor("maineditor/accent_alt");
    return usingAltBG() ? (SDL_Color)accentAlt : (SDL_Color)accentMain;
}

bool MainEditor::tryAddReference(PlatformNativePathString path)
{
    MainEditor* ssn = loadAnyIntoSession(convertStringToUTF8OnWin32(path));
    if (ssn != NULL) {
        Layer* flat = ssn->flattenImage();
        delete ssn;
        return addReference(flat);
    }
    return false;
}
bool MainEditor::addReference(Layer* l)
{
    if (l != NULL && g_interactiveContext) {
        PanelReference* referencePanel = new PanelReference(l, this);
        openReferencePanels.push_back(referencePanel);
        addWidget(referencePanel);
        referencePanel->playPanelOpenVFX();
        return true;
    }
    return false;
}
bool MainEditor::tryAddReferenceFromClipboard()
{
    Layer* flat = platformGetImageFromClipboard();
    if (flat != NULL) {
        return addReference(flat);
    } else {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.launchpad.error.clipboard_no_image")));
    }
    return false;
}

void MainEditor::openPreviewPanel()
{
    Panel* previewPanel = new PanelPreview(this);
    addWidget(previewPanel);
    previewPanel->playPanelOpenVFX();
}

void MainEditor::tryToggleTilePreviewLockAtMousePos() 
{
    if (lockedTilePreview.x != -1 && lockedTilePreview.y != -1) {
        lockedTilePreview = {-1, -1};
    } else {
        if (ssne.tileDimensions.x != 0 && ssne.tileDimensions.y != 0) {
            XY tileToLock = canvas.getTilePosAt({g_mouseX, g_mouseY}, ssne.tileDimensions);
            if (g_config.isolateRectOnLockTile) {
                ScanlineMap old = isolatedFragment;
                isolatedFragment.clear();
                isolatedFragment.addRect({tileToLock.x * ssne.tileDimensions.x,
                                          tileToLock.y * ssne.tileDimensions.y, ssne.tileDimensions.x,
                                          ssne.tileDimensions.y});
                commitIsolatedFragmentState(old);
                isolateEnabled = true;
                shouldUpdateRenderedIsolatedFragmentPoints = true;
            }
            if (tileToLock.x >= 0 && tileToLock.y >= 0) {
                lockedTilePreview = tileToLock;
                tileLockTimer.start();
            } else {
                g_addNotification(
                    ErrorNotification(TL("vsp.cmn.error"), "Tile position out of bounds"));
            }
        } else {
            lockedTilePreview = {0, 0};
            tileLockTimer.start();
        }
    }
}

void MainEditor::promptImageActionFromClipboard()
{
    Layer* p = platformGetImageFromClipboard();
    if (p != NULL) {
        promptForImageAction(p);
    }
    else {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.launchpad.error.clipboard_no_image")));
    }
}

void MainEditor::promptPasteImage(Layer* l)
{
    g_addPopup(new PopupFreeformTransform(this, l));
}

void MainEditor::promptForImageAction(Layer* l)
{
    if (l != NULL) {
        PopupChooseAction* popup = new PopupChooseAction("Import image", "Choose what to do with the imported image", {
            {SDL_SCANCODE_C, {"Cancel", [this, l]() { delete l; }}},
            {SDL_SCANCODE_P, {"Paste into layer", [this, l]() {
                if (isPalettized) {
                    if (!l->isPalettized) {
                        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Cannot paste RGB into indexed session"));
                        return;
                    }
                    else {
                        auto& palette = ((MainEditorPalettized*)this)->palette;
                        auto& srcPalette = ((LayerPalettized*)l)->palette;
                        if (palette.size() != srcPalette.size() || memcmp(palette.data(), srcPalette.data(), sizeof(u32) * palette.size()) != 0) {
                            g_addNotification(Notification("Palette mismatch", "Colors may be wrong."));
                        }
                    }
                }
                promptPasteImage(l); 
            }}},
            {SDL_SCANCODE_R, {"Add reference", [this, l]() { addReference(l); }}},
            {SDL_SCANCODE_N, {"New session", [this, l]() { g_addScreen(new MainEditor(l)); }}},
        });
        g_addPopup(popup);
    }
}

void MainEditor::promptForImageAction(PlatformNativePathString path)
{
    PopupChooseAction* popup = new PopupChooseAction("Import file", frmt("Choose what to do with the file:\n {}", fileNameFromPath(convertStringToUTF8OnWin32(path))), 
        {
            {SDL_SCANCODE_C, {"Cancel", [this, path]() {}}},
            {SDL_SCANCODE_P, {"Paste into layer", [this, path]() { 
                Layer* flat = loadAnyIntoFlat(convertStringToUTF8OnWin32(path));
                if (isPalettized) {
                    if (!flat->isPalettized) {
                        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Cannot paste RGB into indexed session"));
                        delete flat;
                        return;
                    }
                    else {
                        auto& palette = ((MainEditorPalettized*)this)->palette;
                        auto& srcPalette = ((LayerPalettized*)flat)->palette;
                        if (palette.size() != srcPalette.size() || memcmp(palette.data(), srcPalette.data(), sizeof(u32) * palette.size()) != 0) {
                            g_addNotification(Notification("Palette mismatch", "Colors may be wrong."));
                        }
                    }
                }
                if (flat != NULL) {
                    promptPasteImage(flat);
                }
                else {
                    g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.cmn.error.fileloadfail")));
                }
            }}},
            {SDL_SCANCODE_R, {"Add reference", [this, path]() { tryAddReference(path); }}},
            {SDL_SCANCODE_N, {"New session", [this, path]() {
                g_startNewOperation([path](OperationProgressReport* report) {
                    auto* ssn = loadAnyIntoSession(convertStringToUTF8OnWin32(path), NULL, report);
                    if (ssn != NULL) {
                        g_startNewMainThreadOperation([ssn]() {
                            g_addScreen(ssn);
                        });
                    }
                    else {
                        g_addNotificationFromThread(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.cmn.error.fileloadfail")));
                    }
                });
            }}},
        });
    g_addPopup(popup);
}

void MainEditor::togglePixelGrid()
{
    TOGGLE(ssne.showTileGrid);
    g_addNotification(Notification(ssne.showTileGrid ? "Pixel grid shown" : "Pixel grid hidden", ""));
}

void MainEditor::setLastConfirmedSavePath(PlatformNativePathString path)
{
    if (g_interactiveContext && g_config.editorShowGitRepo && path != lastConfirmedSavePath) {
        savedFileGitData = tryFindGitDataFromFile(path);
    }

    lastConfirmedSavePath = path;
}

void MainEditor::moveLayerUp(int index) {
    auto& layers = getLayerStack();
    if (index >= layers.size()-1) {
        return;
    }

    Layer* clayer = layers[index];
    layers.erase(layers.begin() + index);
    layers.insert(layers.begin() + index + 1, clayer);

    if (index == selLayer) {
        switchActiveLayer(selLayer + 1);
    }

    addToUndoStack(new UndoLayerReordered(getCurrentFrame(), clayer, index, index + 1));
}

void MainEditor::moveLayerDown(int index) {
    if (index  <= 0) {
        return;
    }
    auto& layers = getLayerStack();

    Layer* clayer = layers[index];
    layers.erase(layers.begin() + index);
    layers.insert(layers.begin() + index - 1, clayer);

    if (index == selLayer) {
        switchActiveLayer(selLayer-1);
    }

    addToUndoStack(new UndoLayerReordered(getCurrentFrame(), clayer, index, index - 1));
}

void MainEditor::mergeLayerDown(int index)
{
    if (index == 0) {
        return;
    }
    auto& layers = getLayerStack();

    UndoStackCaptureGroup undoCaptures;
    undoCaptureGroups.push_back(&undoCaptures);
    
    Layer* topLayer = layers[index];
    Layer* bottomLayer = layers[index - 1];
    deleteLayer(index);
    commitStateToLayer(bottomLayer);
    Layer* merged = mergeLayers(bottomLayer, topLayer);
    memcpy(bottomLayer->pixels32(), merged->pixels32(), bottomLayer->w * bottomLayer->h * 4);
    bottomLayer->markLayerDirty();
    delete merged;

    undoCaptureGroups.pop_back();
    if (!undoCaptures.elements.empty()) {
        addToUndoStack(new UndoStackComposite(undoCaptures.elements));
    }
}

void MainEditor::duplicateLayer(int index)
{
    auto& layers = getLayerStack();
    Layer* currentLayer = layers[index];
    Layer* newL = newLayer();
    memcpy(newL->pixels32(), currentLayer->pixels32(), currentLayer->w * currentLayer->h * 4);
    newL->name = "Copy:" + currentLayer->name;
    newL->markLayerDirty();
}

void MainEditor::layer_flipHorizontally()
{
    commitStateToCurrentLayer();
    getCurrentLayer()->flipHorizontally();
}
void MainEditor::layer_flipVertically()
{
    commitStateToCurrentLayer();
    getCurrentLayer()->flipVertically();
}

void MainEditor::layer_newVariant()
{
    Layer* clayer = getCurrentLayer();
    clayer->newLayerVariant();
    addToUndoStack(new UndoLayerVariantCreated(clayer, clayer->currentLayerVariant));
    layerPicker->updateLayers();
}

void MainEditor::layer_duplicateActiveVariant()
{
    layer_duplicateActiveVariant(getCurrentLayer());
}

void MainEditor::layer_duplicateActiveVariant(Layer* clayer)
{
    layer_duplicateVariant(clayer, clayer->currentLayerVariant);
}

void MainEditor::layer_duplicateVariant(Layer* clayer, int variantIndex)
{
    if (clayer != NULL) {
        clayer->duplicateVariant(variantIndex);
        addToUndoStack(new UndoLayerVariantCreated(clayer, clayer->layerData.size() - 1));
        layerPicker->updateLayers();
    }
}

void MainEditor::layer_removeVariant(Layer* layer, int variantIndex)
{
    if (layer->layerData.size() > 1) {
        LayerVariant v = layer->layerData[variantIndex];
        layer->layerData.erase(layer->layerData.begin() + variantIndex);
        addToUndoStack(new UndoLayerVariantRemoved(layer, variantIndex, v));
        if (variantIndex <= layer->currentLayerVariant) {
            layer_switchVariant(layer, ixmin(variantIndex, layer->layerData.size() - 1));
        }
        layerPicker->updateLayers();
    }
    else {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.maineditor.error.dellastvariant")));
    }
}

void MainEditor::layer_switchVariant(Layer* layer, int variantIndex)
{
    int vidxNow = layer->currentLayerVariant;
    if (layer->switchVariant(variantIndex)) {
        networkCanvasStateUpdated(activeFrame, indexOfLayer(layer));
        layerPicker->updateLayers();
        if (layer == getCurrentLayer()) {
            variantSwitchTimer.start();
            lastVariantSwitchWasRight = vidxNow < variantIndex;
        }
    }
}

void MainEditor::layer_compareVariant(Layer* layer, int variantIndex)
{
    if (layer != NULL) {
        if (layer->currentLayerVariant != variantIndex) {
            if (layer->layerData.size() > layer->currentLayerVariant && layer->layerData.size() > variantIndex) {
                bool cmp = memcmp(layer->pixels8(), layer->layerData[variantIndex].pixelData, 4ULL * layer->w * layer->h) == 0;
                g_addNotification(Notification(
                    cmp ? "Pixel data is the same as the active variant." : "Pixel data differs from the active variant.",
                    "",
                    5000,
                    NULL,
                    cmp ? SDL_Color{ 0xD9,0xFF,0xBA,255 } : SDL_Color{ 0xFF,0xBA,0xBA,255 }));
            }
            else {
                logerr(frmt("trying to compare non-existent variant ({} to {})", layer->currentLayerVariant, variantIndex));
            }
        }
        else {
            g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Switch the active variant to compare."));
        }
    }
}

void MainEditor::layer_promptRenameVariant(Layer* layer, int variantIndex)
{
    std::string nameNow = layer->layerData[variantIndex].name;
    PopupTextBox* ninput = new PopupTextBox("Rename layer variant", "Enter the new layer variant name:", nameNow);
    ninput->onTextInputConfirmedCallback = [this, layer, variantIndex](PopupTextBox* p, std::string newName) {
        layer->layerData[variantIndex].name = newName;
        layerPicker->updateLayers();
    };
    g_addPopup(ninput);
}

void MainEditor::layer_promptRenameCurrentVariant()
{
    Layer* clayer = getCurrentLayer();
    int layerVariantIndex = clayer->currentLayerVariant;
    layer_promptRenameVariant(clayer, layerVariantIndex);
    
}

void MainEditor::timelapsePromptStart()
{
    g_addPopup(new PopupRecordTimelapse(this));
}

void MainEditor::timelapseStart(VideoEncoder* enc, PlatformNativePathString path)
{
    if (timelapseRecorder == NULL) {
        timelapseRecorder = enc;
        timelapseCurrentFrameskip = 0;
    }
    else {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Already recording timelapse."));
    }
}

void MainEditor::timelapseStop()
{
    if (timelapseRecorder != NULL) {
        g_startNewOperation([this]() {
            timelapseCurrentFrameskip = 0;
            timelapsePush(1 + timelapseRepeatLastFrame);
            VideoEncoder* enc = timelapseRecorder;
            enc->stopRecording();
            g_addNotificationFromThread(Notification("Timelapse saved", frmt("Recorded {} frames", enc->getFramesWritten())));
            timelapseRecorder = NULL;
            delete enc;
        });
    }
}

void MainEditor::timelapsePush(int repeat)
{
    if (timelapseRecorder != NULL) {
        if (timelapseCurrentFrameskip-- <= 0) {
            Layer* l = flattenImage();
            if (l != NULL) {

                if (timelapseUpscale > 1) {
                    Layer* ll = l->copyCurrentVariantScaled({ l->w * timelapseUpscale, l->h * timelapseUpscale });
                    if (ll != NULL) {
                        delete l;
                        l = ll;
                    }
                    else {
                        logerr("[timelapsePush] scale failed");
                    }
                }

                while (repeat--> 0) {
                    timelapseRecorder->submitFrame(l);
                }
                delete l;
            }
            else {
                g_addNotification(NOTIF_MALLOC_FAIL);
            }
            timelapseCurrentFrameskip = timelapseSkipNFrames;
        }
    }
}

void MainEditor::addGuideline(int doublePrecisionPos, bool vertical)
{
    auto& guidelines = ssne.guidelines;
    bool exists = false;
    for (Guideline& g : guidelines) {
        if (g.vertical == vertical && g.position == doublePrecisionPos) {
            exists = true;
            break;
        }
    }
    if (!exists) {
        guidelines.push_back(Guideline{ vertical, doublePrecisionPos });
    }
}

void MainEditor::removeGuideline(int doublePrecisionPos, bool vertical)
{
    for (int x = 0; x < ssne.guidelines.size(); x++) {
        if (ssne.guidelines[x].vertical == vertical && ssne.guidelines[x].position == doublePrecisionPos) {
            ssne.guidelines.erase(ssne.guidelines.begin() + x);
            return;
        }
    }
}

int MainEditor::indexOfLayer(Layer* l)
{
    auto& layers = getLayerStack();
    auto it = std::find(layers.begin(), layers.end(), l);
    if (it != layers.end()) {
        return std::distance(layers.begin(), it);
    }
    return -1;
}

void MainEditor::layer_setOpacity(uint8_t opacity) {
    Layer* clayer = getCurrentLayer();
    addToUndoStack(new UndoLayerOpacityChanged(clayer, clayer->lastConfirmedlayerAlpha, opacity));
    clayer->layerAlpha = opacity;
    clayer->lastConfirmedlayerAlpha = clayer->layerAlpha;
}

void MainEditor::layer_promptSetColorTag(int index)
{
    auto& layers = getLayerStack();
    if (!layers.empty() && layers.size() > index) {
        Layer* target = layers[index];
        PopupPickColor* ninput = new PopupPickColor("Set layer tag", "", true);
        ninput->setRGB(target->colorTag | (target->colorTag == 0 ? 0xFF000000 : 0));
        ninput->onColorConfirmedCallback = [this, target](PopupPickColor* p, u32 newColor) {
            target->colorTag = newColor;
            networkCanvasStateUpdated(activeFrame, indexOfLayer(target));
        };
        g_addPopup(ninput);
    }
}

void MainEditor::layer_promptRename(int index)
{
    auto& layers = getLayerStack();
    if (!layers.empty() && layers.size() > index) {
        Layer* target = layers[index];
        PopupRenameLayer* ninput = new PopupRenameLayer(target->name);
        ninput->onTextInputConfirmedCallback = [this, target](PopupTextBox* p, std::string newName) {
            target->name = newName;
            layerPicker->updateLayers();
            networkCanvasStateUpdated(activeFrame, indexOfLayer(target));
        };
        g_addPopup(ninput);
    }
}

void MainEditor::layer_promptRenameCurrent()
{
    layer_promptRename(selLayer);
}

uint32_t MainEditor::layer_getPixelAt(XY pos)
{
    return getCurrentLayer()->getPixelAt(pos);
}

void MainEditor::switchActiveLayer(int index)
{
    selLayer = index;
    layerSwitchTimer.start();
}

void MainEditor::layer_setAllAlpha255()
{
    commitStateToCurrentLayer();
    getCurrentLayer()->setAllAlpha255();
}

Layer* MainEditor::flattenImage()
{
    return flattenFrame(getCurrentFrame());
}

Layer* MainEditor::flattenFrame(Frame* target)
{
    Layer* ret = Layer::tryAllocLayer(canvas.dimensions.x, canvas.dimensions.y);
    if (ret != NULL) {
        int x = 0;
        u32* retppx = ret->pixels32();
        for (Layer*& l : target->layers) {
            if (l->w != canvas.dimensions.x || l->h != canvas.dimensions.y) {
                logerr("flattenFrame LAYER DIMENSIONS DO NOT MATCH EDITOR");
                delete ret;
                return NULL;
            }
            if (l->hidden) {
                continue;
            }
            u32* ppx = l->pixels32();
            if (x++ == 0) {
                if (l->layerAlpha == 255) {
                    memcpy(ret->pixels32(), l->pixels32(), l->w * l->h * 4ull);
                }
                else {
                    for (uint64_t p = 0; p < l->w * l->h; p++) {
                        uint32_t pixel = ppx[p];
                        uint8_t alpha = pixel >> 24;
                        alpha = (uint8_t)((alpha / 255.0f) * (l->layerAlpha / 255.0f) * 255);
                        pixel = (pixel & 0x00ffffff) | (alpha << 24);

                        retppx[p] = pixel;
                    }
                }
            }
            else {
                for (uint64_t p = 0; p < l->w * l->h; p++) {
                    uint32_t pixel = ppx[p];
                    uint8_t alpha = pixel >> 24;
                    alpha = (uint8_t)((alpha / 255.0f) * (l->layerAlpha / 255.0f) * 255);
                    pixel = (pixel & 0x00ffffff) | (alpha << 24);

                    uint32_t srcPixel = retppx[p];
                    uint8_t alpha2 = srcPixel >> 24;
                    alpha2 = (uint8_t)((alpha2 / 255.0f) * (ret->layerAlpha / 255.0f) * 255);
                    srcPixel = (srcPixel & 0x00ffffff) | (alpha2 << 24);

                    retppx[p] = alphaBlend(srcPixel, pixel);
                }
            }
        }
    }
    else {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.cmn.error.mallocfail")));
    }
    return ret;
}

Layer* MainEditor::mergeLayers(Layer* bottom, Layer* top)
{
    return Layer::mergeLayers(bottom, top);
}

Layer* MainEditor::visualClipLayer(Layer* l, ScanlineMap* map)
{
    SDL_Rect clipRect = map->getMinMaxRect();
    XY copyOrigin = { clipRect.x, clipRect.y };
    Layer* copyTarget = Layer::tryAllocLayer(clipRect.w, clipRect.h);
    if (copyTarget == NULL) {
        g_addNotification(NOTIF_MALLOC_FAIL);
        return NULL;
    }
    map->forEachPoint([&](XY p) {
        copyTarget->setPixel(xySubtract(p, copyOrigin), l->getVisualPixelAt(p));
    });
    return copyTarget;
}

void MainEditor::flipAllLayersOnX()
{
    std::vector<UndoStackElementV2*> undos;
    for (auto* l : getLayerStack()) {
        undos.push_back(UndoLayerModified::fromCurrentState(l));
        l->flipHorizontally();
    }

    addToUndoStack(new UndoStackComposite(undos));
}

void MainEditor::flipAllLayersOnY()
{
    std::vector<UndoStackElementV2*> undos;
    for (auto* l : getLayerStack()) {
        undos.push_back(UndoLayerModified::fromCurrentState(l));
        l->flipVertically();
    }

    addToUndoStack(new UndoStackComposite(undos));
}

SDL_Rect MainEditor::buildCropRectFromAnchor(XY newSize, Anchor anchor)
{
    SDL_Rect ret = { 0,0,newSize.x, newSize.y };
    int facX =
        anchor == ANCHOR_TOPCENTER || anchor == ANCHOR_MIDCENTER || anchor == ANCHOR_BOTTOMCENTER ? 1
        : anchor == ANCHOR_TOPRIGHT || anchor == ANCHOR_MIDRIGHT || anchor == ANCHOR_BOTTOMRIGHT ? 2
        : 0;
    int facY =
        anchor == ANCHOR_MIDLEFT || anchor == ANCHOR_MIDCENTER || anchor == ANCHOR_MIDRIGHT ? 1
        : anchor == ANCHOR_BOTTOMLEFT || anchor == ANCHOR_BOTTOMCENTER || anchor == ANCHOR_BOTTOMRIGHT ? 2
        : 0;

    if (facX == 2) {
        ret.x = canvas.dimensions.x - ret.w;
    }
    else if (facX == 1) {
        ret.x = canvas.dimensions.x / 2 - ret.w / 2;
    }


    if (facY == 2) {
        ret.y = canvas.dimensions.y - ret.h;
    }
    else if (facY == 1) {
        ret.y = canvas.dimensions.y / 2 - ret.h / 2;
    }

    return ret;
}

void MainEditor::cropAllLayersFromCommand(SDL_Rect targetRect)
{
    if (xyEqual(canvas.dimensions, { targetRect.w, targetRect.h }) && targetRect.x == 0 && targetRect.y == 0) {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Size and origin must be different to resize."));
        return;
    }
    std::vector<Layer*> layers = getAllLayers();

    std::map<Layer*, LayerScaleData> createdVariants;

    for (Layer* target : layers) {
        LayerScaleData scaleResult = target->crop(targetRect);
        if (scaleResult.success) {
            createdVariants[target] = scaleResult;
        }
        else {
            for (auto& [layer, variants] : createdVariants) {
                for (auto& variant : variants.scaledVariants) {
                    tracked_free(variant.pixelData);
                }
            }
            return;
        }

        target->markLayerDirty();
    }

    XY newSize = createdVariants[layers[0]].newSize;

    UndoLayersResized* undoData = new UndoLayersResized(canvas.dimensions, newSize, ssne.tileDimensions, ssne.tileDimensions);
    for (Layer*& l : layers) {
        undoData->storedLayerData[l] = l->layerData;
    }

    for (auto& [layer, variants] : createdVariants) {
        layer->setLayerData(variants.scaledVariants, variants.newSize);
    }

    canvas.dimensions = newSize;

    addToUndoStack(undoData);
}

void MainEditor::rotateAllLayersFromCommand(bool right)
{
    std::vector<Layer*> layers = getAllLayers();

    std::map<Layer*, LayerScaleData> createdVariants;

    for (Layer* target : layers) {
        LayerScaleData scaleResult = target->rotate(right);
        if (scaleResult.success) {
            createdVariants[target] = scaleResult;
        }
        else {
            for (auto& [layer, variants] : createdVariants) {
                for (auto& variant : variants.scaledVariants) {
                    tracked_free(variant.pixelData);
                }
            }
            return;
        }

        target->markLayerDirty();
    }

    XY newSize = createdVariants[layers[0]].newSize;
    XY newTileDim = { ssne.tileDimensions.y, ssne.tileDimensions.x };

    UndoLayersResized* undoData = new UndoLayersResized(canvas.dimensions, newSize, ssne.tileDimensions, newTileDim);
    for (Layer*& l : layers) {
        undoData->storedLayerData[l] = l->layerData;
    }

    for (auto& [layer, variants] : createdVariants) {
        layer->setLayerData(variants.scaledVariants, variants.newSize);
    }

    canvas.dimensions = newSize;
    ssne.tileDimensions = newTileDim;

    addToUndoStack(undoData);
}

void MainEditor::rescaleAllLayersFromCommand(XY size) {
    if (xyEqual(canvas.dimensions, size)) {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Size must be different to rescale."));
        return;
    }

    UndoLayersResized* undoData = new UndoLayersResized(canvas.dimensions, size, ssne.tileDimensions, ssne.tileDimensions);
    std::vector<Layer*> layers = getAllLayers();

    //todo: detect if copyscaled or malloc fails
    int nElements = layers.size();
    for (Layer* l : layers) {
        undoData->storedLayerData[l] = l->layerData;
        Layer* sc = l->copyAllVariantsScaled(size);
        l->layerData = sc->layerData;
        sc->layerData = {};
        delete sc;
        l->w = size.x;
        l->h = size.y;
        l->markLayerDirty();
    }
    canvas.dimensions = size;

    addToUndoStack(undoData);
}

std::vector<Layer*> MainEditor::getAllLayers()
{
    std::vector<Layer*> ret = {};
    for (auto& f : frames) {
        ret = joinVectors({ ret, f->layers });
    }
    return ret;
}

void MainEditor::resizeAllLayersByTileSizeFromCommand(XY size)
{
    if (xyEqual(ssne.tileDimensions, size)) {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Tile size must be different to resize."));
        return;
    }
    std::vector<Layer*> layers = getAllLayers();

    std::map<Layer*, LayerScaleData> createdVariants;

    for (Layer* target : layers) {
        LayerScaleData scaleResult = target->resizeByTileSizes(ssne.tileDimensions, size);
        if (scaleResult.success) {
            createdVariants[target] = scaleResult;
        }
        else {
            for (auto& [layer, variants] : createdVariants) {
                for (auto& variant : variants.scaledVariants) {
                    tracked_free(variant.pixelData);
                }
            }
            return;
        }
        
        target->markLayerDirty();
    }

    XY newSize = createdVariants[layers[0]].newSize;

    UndoLayersResized* undoData = new UndoLayersResized(canvas.dimensions, newSize, ssne.tileDimensions, size);
    for (Layer*& l : layers) {
        undoData->storedLayerData[l] = l->layerData;
    }

    for (auto& [layer, variants] : createdVariants) {
        layer->setLayerData(variants.scaledVariants, variants.newSize);
    }

    canvas.dimensions = newSize;
    ssne.tileDimensions = size;
    
    addToUndoStack(undoData);

}

void MainEditor::resizeAllLayersByTilecountFromCommand(XY size)
{
    std::vector<Layer*> layers = getAllLayers();

    XY newSize = { size.x * ssne.tileDimensions.x, size.y * ssne.tileDimensions.y };
    UndoLayersResized* undoData = new UndoLayersResized(canvas.dimensions, newSize, ssne.tileDimensions, ssne.tileDimensions);

    int nLayers = layers.size();
    for (Layer* l : layers) {
        undoData->storedLayerData[l] = l->resizeByTileCount(ssne.tileDimensions, size);
        l->markLayerDirty();
    }
    canvas.dimensions = newSize;

    addToUndoStack(undoData);
}

void MainEditor::resizeAllLayersReorderingTilesFromCommand(XY size)
{
    if (ssne.tileDimensions.x == 0 || ssne.tileDimensions.y == 0) {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Tile dimensions must be set."));
        return;
    }
    XY oldTileCount = { 
        (canvas.dimensions.x + (ssne.tileDimensions.x - 1)) / ssne.tileDimensions.x, 
        (canvas.dimensions.y + (ssne.tileDimensions.y - 1)) / ssne.tileDimensions.y
    };
    cropAllLayersFromCommand({ 0,0,size.x, size.y });
    //resizeAllLayersByTileSizeFromCommand(size, false);
    XY newTileCount = {
        (canvas.dimensions.x + (ssne.tileDimensions.x - 1)) / ssne.tileDimensions.x,
        (canvas.dimensions.y + (ssne.tileDimensions.y - 1)) / ssne.tileDimensions.y
    };
    if (!xyEqual(oldTileCount, newTileCount)) {
        std::vector<Layer*> targetLayers = getAllLayers();

        for (Layer* l : targetLayers) {
            SDL_Rect sourceRect = { 0,0, ssne.tileDimensions.x, ssne.tileDimensions.y };
            Layer* temp = l->isPalettized ? LayerPalettized::tryAllocLayer(l->w, l->h)
                          : Layer::tryAllocLayer(l->w, l->h);
            if (temp != NULL) {
                for (int tileInd = 0; tileInd < newTileCount.x * newTileCount.y; tileInd++) {
                    XY srcTilePos = {
                        tileInd % oldTileCount.x,
                        tileInd / oldTileCount.x
                    };
                    XY dstTilePos = {
                        tileInd % newTileCount.x,
                        tileInd / newTileCount.x
                    };
                    SDL_Rect sourceRect = canvas.getTileRectAt(srcTilePos, ssne.tileDimensions);
                    SDL_Rect destRect = canvas.getTileRectAt(dstTilePos, ssne.tileDimensions);

                    temp->blit(l, { destRect.x, destRect.y }, sourceRect, true);
                }

                memcpy(l->pixels32(), temp->pixels32(), l->w * l->h * 4);

                delete temp;
            }
            else {
                logerr("layer malloc failed");
            }
        }
    }
}

void MainEditor::integerScaleAllLayersFromCommand(XY scale, bool downscale)
{
    if (scale.x == 0 || scale.y == 0 || (scale.x == 1 && scale.y == 1)) {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Invalid scale."));
        return;
    }
    else if (downscale && (canvas.dimensions.x % scale.x != 0 || canvas.dimensions.y % scale.y != 0)) {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Dimensions not divisible."));
        return;
    }
    std::vector<Layer*> layers = getAllLayers();

    XY newSize = downscale ? XY{ canvas.dimensions.x / scale.x, canvas.dimensions.y / scale.y }
                           : XY{ canvas.dimensions.x * scale.x, canvas.dimensions.y * scale.y };
    XY newTileSize = downscale ? XY{ ssne.tileDimensions.x / scale.x, ssne.tileDimensions.y / scale.y }
                               : XY{ ssne.tileDimensions.x * scale.x, ssne.tileDimensions.y * scale.y };

    std::map<Layer*, LayerScaleData> createdVariants;

    for (Layer*& target : layers) {
        LayerScaleData scaleResult = downscale ? target->integerDownscale(scale) : target->integerScale(scale);
        if (scaleResult.success) {
            createdVariants[target] = scaleResult;
        }
        else {
            for (auto& [layer, variants] : createdVariants) {
                for (auto& variant : variants.scaledVariants) {
                    tracked_free(variant.pixelData);
                }
            }
            return;
        }

        target->markLayerDirty();
    }

    UndoLayersResized* undoData = new UndoLayersResized(canvas.dimensions, newSize, ssne.tileDimensions, newTileSize);
    for (Layer*& l : layers) {
        undoData->storedLayerData[l] = l->layerData;
    }

    for (auto& [layer, variants] : createdVariants) {
        layer->setLayerData(variants.scaledVariants, variants.newSize);
    }

    canvas.dimensions = { layers[0]->w, layers[0]->h };
    ssne.tileDimensions = newTileSize;

    addToUndoStack(undoData);
}

MainEditorPalettized* MainEditor::toPalettizedSession()
{
    if (isPalettized) {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "?????"));
        return NULL;
    }
    else {
        auto& layers = getLayerStack();

        std::map<u32, bool> usedColors;
        for (Layer*& l : layers) {
            std::vector<u32> cols = l->getUniqueColors();
            for (u32 c : cols) {
                usedColors[c] = true;
            }
        }

        if (usedColors.size() <= 256) {

            std::vector<u32> palette;
            for (auto& c : usedColors) {
                //loginfo(frmt("- {:08X}", c.first));
                palette.push_back(c.first);
            }

            std::vector<LayerPalettized*> outlayers;
            for (Layer*& l : layers) {
                LayerPalettized* newLayer = new LayerPalettized(l->w, l->h);
                newLayer->name = l->name;
                newLayer->hidden = l->hidden;
                newLayer->palette = palette;

                u32* ppx = l->pixels32();
                s32* outpx = (s32*)newLayer->pixels32();
                for (u64 p = 0; p < l->w * l->h; p++) {
                    u32 px = ppx[p];
                    if ((px & 0xFF000000) == 0) {
                        outpx[p] = -1;
                    } else {
                        auto findIdx = std::find(palette.begin(), palette.end(), px);
                        if (findIdx == palette.end()) {
                            logerr(frmt("COLOR {:08X} NOT FOUND IN PALETTE (?)", ppx[p]));
                        }
                        outpx[p] = findIdx - palette.begin();
                    }
                }
                outlayers.push_back(newLayer);
            }
            MainEditorPalettized* ret = new MainEditorPalettized(outlayers);
            ret->palette = palette;
            ret->ssne = ssne;
            return ret;
        }
        else {
            g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Too many colors in current session"));
            return NULL;
        }
    }
}

void MainEditor::tryExportPalettizedImage()
{
    PopupChooseFormat* popup = PopupChooseFormat::withDefaultIndexedExportFormats("Choose format", "");
    popup->setHighlightUdata(lastConfirmedExporter);
    popup->chooseFormatAndDoFileSavePrompt("export image as indexed", [this](FormatDef* f, PlatformNativePathString path) {
        FormatDef ff = *f;
        FileExporter* exporter = (FileExporter*)ff.udata;
        //clean this up please don't repeat code like this....
        ParamList params = exporter->getParameters();
        if (params.empty()) {
            g_startNewOperation([this, path, ff](OperationProgressReport* report) {
                exportIndexed((FileExporter*)ff.udata, path, report);
            });
        }
        else {
            PopupSetParameters* setParamsPopup = new PopupSetParameters(frmt("Export options: {}", ff.name), &exportParameters, &params, "vsp.export.option");
            setParamsPopup->onFinishCallback = [this, path, ff]() {
                g_startNewOperation([this, path, ff](OperationProgressReport* report) {
                    exportIndexed((FileExporter*)ff.udata, path, report);
                });
            };
            g_addPopup(setParamsPopup);
        }
    });
}

void MainEditor::exportTilesIndividually()
{
    if (ssne.tileDimensions.x != 0 && ssne.tileDimensions.y != 0) {
        std::vector<std::pair<std::string, std::string>> formats;
        for (auto f : g_fileExporters) {
            formats.push_back({ f->extension(), f->name() });
        }
        platformTrySaveOtherFile(this, formats, "export tiles", EVENT_MAINEDITOR_EXPORTTILES);
    }
    else {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Set the pixel grid first."));
    }
}

std::string MainEditor::networkGetSocketAddress(NetSocket* sock)
{
    return sock->netIf->getFriendlyAddress(sock);
}

void MainEditor::promptStartNetworkSession()
{
    if (networkCanvasThread != NULL) {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Network session already started"));
        return;
    }
    bool showRPCSettings = VSP_DISCORD_RPC && g_config.useDiscordRPC;
    PopupSetupNetworkCanvas* p = new PopupSetupNetworkCanvas(TL("vsp.maineditor.startcollab"), TL("vsp.collabeditor.popup.host.desc"), false, true, showRPCSettings);
    p->onInputConfirmCallback = [this, showRPCSettings](PopupSetupNetworkCanvas* p, PopupSetNetworkCanvasData d) {
        networkRunning = true;

        networkCanvasPassword = d.password;
        networkCanvasPort = d.port;

        networkCanvasCurrentChatState = new NetworkCanvasChatHostState;
        networkCanvasChatPanel = new EditorNetworkCanvasChatPanel(this);
        networkCanvasChatPanel->position = {730, 64};
        addWidget(networkCanvasChatPanel);

        
        networkCanvasHostPanel = new EditorNetworkCanvasHostPanel(this);
        networkCanvasHostPanel->position = {420, 64};
        addWidget(networkCanvasHostPanel);

        thisClientInfo = new NetworkCanvasClientInfo;
        thisClientInfo->clientIP = "localhost";

        if (showRPCSettings && p->rpcEnabled && g_lockRPCLobbyInfo()) {
            networkCanvasBroadcastRPC = true;
            networkCanvasLobbyID = randomUUID();
            networkCanvasRPCAddress = p->textboxExternalIP->getText();
            networkCanvasRPCPrivate = p->rpcLobbyPrivate;
        }

        networkCanvasThread = new std::thread(&MainEditor::networkCanvasServerThread, this, d);

        g_addNotification(SuccessNotification("Network canvas started", ""));
    };
    g_addPopup(p);
}

void MainEditor::networkCanvasStateUpdated(int whichFrame, int whichLayer)
{
    canvasStateID++;
}

void MainEditor::networkCanvasServerThread(PopupSetNetworkCanvasData startData)
{
    NetServer* server = startData.netIf->createServer("", startData.port);

    thisClientInfo->uid = nextClientUID++;
    thisClientInfo->clientName = startData.username;
    thisClientInfo->clientColor = startData.userColor;
    thisClientInfo->cursorPosition = { 0, 0 };

    if (server == NULL) {
        g_addNotificationFromThread(ErrorNotification(TL("vsp.cmn.error"), "Failed to create network server"));
        return;
    }

    {
        std::lock_guard<std::recursive_mutex> lock(networkClientsListMutex);
        networkClients.clear();
        networkClients.push_back(thisClientInfo);
    }

    networkCanvasBroadcastInterface = server->netIf;
    mainThreadOps.add([this]() {
        networkCanvasHostPanel->updateClientList();
    });
    

    while (networkRunning) {
        NetSocket* clientSocket = server->netIf->acceptNextClient(server);
        if (clientSocket == NULL) {
            SDL_Delay(100);
        }
        else {
            loginfo(frmt("New client connected: {}", networkGetSocketAddress(clientSocket)));
            std::thread* responderThread = new std::thread(&MainEditor::networkCanvasServerResponderThread, this, clientSocket);
            g_startNewMainThreadOperation([this, responderThread]() {
                this->networkCanvasResponderThreads.push_back(responderThread);
            });
        }
    }
    server->netIf->destroyServer(server);
    std::lock_guard<std::recursive_mutex> lock(networkClientsListMutex);
    networkClients.clear();
}

void MainEditor::networkCanvasServerResponderThread(NetSocket* clientSocket)
{
    NetMessage response{};
    Timer64 authTimeout{};
    NetMessage authCmdMsg = clientSocket->netIf->readMessageFromSocket(clientSocket);
    while (authCmdMsg.bytes.size() == 0) {
        if (authTimeout.elapsedTime() > 1000) {
            networkSendCommand(response, "HSDC");
            networkSendString(response, "Authentication timeout");
            clientSocket->netIf->writeMessageToSocket(clientSocket, response);
            clientSocket->netIf->destroySocket(clientSocket);
            return;
        }
        authCmdMsg = clientSocket->netIf->readMessageFromSocket(clientSocket);
    }
    std::string authCommand = networkReadCommand(authCmdMsg);
    if (authCommand != "AUTH" || !networkCanvasProcessAUTHCommand(networkReadString(authCmdMsg))) {
        networkSendCommand(response, "HSDC");
        networkSendString(response, "Authentication failed");
        clientSocket->netIf->writeMessageToSocket(clientSocket, response);
        clientSocket->netIf->destroySocket(clientSocket);
        return;
    }

    //todo: delete this thread from the responder threads list when done
    NetworkCanvasClientInfo clientInfo;
    clientInfo.uid = nextClientUID++;
    clientInfo.clientIP = networkGetSocketAddress(clientSocket);
    bool receivedName = false;

    {
        std::lock_guard<std::recursive_mutex> lock(networkClientsListMutex);
        networkClients.push_back(&clientInfo);
    }


    while (networkRunning && !clientInfo.hostKick && clientSocket->netIf->socketConnected(clientSocket)) {
        try {
            NetMessage nextMsg{};
            if (networkReadCommandIfAvailable(clientSocket, &nextMsg)) {
                std::string commandStr = networkReadCommand(nextMsg);
                networkCanvasProcessCommandFromClient(commandStr, clientSocket, nextMsg, &clientInfo);
                if (!receivedName && commandStr == "INFO") {
                    receivedName = true;
                    networkCanvasSystemMessage(frmt("{} connected", clientInfo.clientName));
                }
            }
            else {
                SDL_Delay(1);
            }
        }
        catch (std::exception& e) {
            logerr(frmt("Error processing command from client: {}", e.what()));
            break;
        }
    }
    if (clientInfo.hostKick) {
        NetMessage kickMsg{};
        networkSendCommand(kickMsg, "HSDC");
        networkSendString(kickMsg, "Kicked by host");
        clientSocket->netIf->writeMessageToSocket(clientSocket, kickMsg);
    }

    {
        std::lock_guard<std::recursive_mutex> lock(networkClientsListMutex);
        networkClients.erase(std::remove(networkClients.begin(), networkClients.end(), &clientInfo), networkClients.end());
    }

    clientSocket->netIf->destroySocket(clientSocket);
    mainThreadOps.add([this]() {
        networkCanvasHostPanel->updateClientList();
    });
    g_addNotificationFromThread(Notification("User disconnected", clientInfo.clientName));
    networkCanvasSystemMessage(frmt("{} disconnected", clientInfo.clientName));
    logerr(frmt("Disconnected from {}", clientInfo.clientName));
}

void MainEditor::networkCanvasProcessCommandFromClient(std::string command, NetSocket* clientSocket, NetMessage& inMessage, NetworkCanvasClientInfo* clientInfo)
{
    clientInfo->lastReportTime = SDL_GetTicks();
    NetMessage response{};
    if (command == "INFO") {
        bool anyDataUpdated = false;
        std::string inputString = networkReadString(inMessage);
        json inputJson = json::parse(inputString);

        std::string newClientName = inputJson.value("clientName", "Unknown Client");
        anyDataUpdated |= (newClientName != clientInfo->clientName);
        clientInfo->clientName = newClientName;

        clientInfo->activeFrame = inputJson.value("activeFrame", 0);

        clientInfo->cursorPosition = XY{ inputJson.value("cursorX", 0), inputJson.value("cursorY", 0)};
        try {
            u32 newClientColor = std::stoi(inputJson.value("clientColor", "C0E1FF"), 0, 16);
            anyDataUpdated |= (newClientColor != clientInfo->clientColor);
            clientInfo->clientColor = newClientColor;
        }
        catch (std::exception&) {
            clientInfo->clientColor = 0xC0E1FF; // default color if parsing fails
        }

        json infoJson = {
            {"yourUserIDIs", clientInfo->uid},
            {"serverName", "---"},
            {"canvasWidth", canvas.dimensions.x},
            {"canvasHeight", canvas.dimensions.y},
            {"tileGridWidth", ssne.tileDimensions.x},
            {"tileGridHeight", ssne.tileDimensions.y},
            {"chatState", (u32)networkCanvasCurrentChatState->messagesState},
            {"frameTime", frameAnimMSPerFrame},
            {"frames", json::array()},
            {"clients", json::array()}
        };
        framesMutex.lock();
        for (Frame*& f : frames) {
            json layersJson = json::array();
            for (Layer*& l : f->layers) {
                json layerJson = {
                    {"name", l->name},
                    {"hidden", l->hidden},
                    {"opacity", l->layerAlpha}
                };
                layersJson.push_back(layerJson);
            }
            infoJson["frames"].push_back({
                {"layers", layersJson}
            });
        }
        framesMutex.unlock();
        
        {
            std::lock_guard<std::recursive_mutex> lock(networkClientsListMutex);
            thisClientInfo->cursorPosition = mousePixelTargetPoint;
            thisClientInfo->lastReportTime = SDL_GetTicks();
            for (NetworkCanvasClientInfo* c : networkClients) {
                json clientJson = {
                    {"uid", c->uid},
                    {"clientName", c->clientName},
                    {"cursorX", c->cursorPosition.x},
                    {"cursorY", c->cursorPosition.y},
                    {"clientColor", frmt("{:06X}", 0xFFFFFF & c->clientColor)},
                    {"lastReportTime", (SDL_GetTicks() - c->lastReportTime)},
                    {"activeFrame", c->activeFrame}
                };
                infoJson["clients"].push_back(clientJson);
            }
        }

        if (anyDataUpdated) {
            mainThreadOps.add([this]() {
                networkCanvasHostPanel->updateClientList();
            });
        }

        networkSendCommand(response, "INFO");
        networkSendString(response, infoJson.dump());
        
    }
    //layer data request
    else if (command == "LRRQ") {
        u32 frameIndex = 0;
        u32 index = 0;
        networkReadBytes(inMessage, (u8*)&frameIndex, 4);
        networkReadBytes(inMessage, (u8*)&index, 4);

        if (frameIndex < frames.size() && index < frames[frameIndex]->layers.size()) {
            Layer* l = frames[frameIndex]->layers[index];
            networkCanvasSendLRDT(response, frameIndex, index, l);
        }
    }
    //layer pixel data update request
    else if (command == "LRDT") {
        u32 frameIndex;
        u32 index;
        u64 dataSize;
        networkReadBytes(inMessage, (u8*)&frameIndex, 4);
        networkReadBytes(inMessage, (u8*)&index, 4);
        networkReadBytes(inMessage, (u8*)&dataSize, 8);
        u8* dataBuffer = (u8*)tracked_malloc(dataSize);
        if (dataBuffer != NULL) {
            networkReadBytes(inMessage, dataBuffer, dataSize);
            if (frames.size() > frameIndex && frames[frameIndex]->layers.size() > index) {
                Layer* l = frames[frameIndex]->layers[index];
                auto decompressed = decompressZlibWithoutUncompressedSize(dataBuffer, dataSize);
                if (decompressed.size() != l->w * l->h * 4) {
                    logerr(frmt("Decompressed data size mismatch: expected {}, got {}", l->w * l->h * 4, decompressed.size()));
                }
                else {
                    if (index != selLayer || !leftMouseHold) {
                        memcpy(l->pixels8(), decompressed.data(), 4ull * l->w * l->h);
                        l->markLayerDirty();
                        changesSinceLastSave = HAS_UNSAVED_CHANGES;
                        networkCanvasStateUpdated(frameIndex, index);
                        mainThreadOps.add([this]() { timelapsePush(); });
                    }
                }
            }
            else {
                logerr(frmt("LRDT into invalid frame/layer ({}f {}l)", frameIndex, index));
            }
            tracked_free(dataBuffer);
        }
        else {
            logerr("Failed to allocate memory for layer pixel data update");
        }
    }
    else if (command == "UPDD") {
        networkSendCommand(response, "UPDD");
        networkSendBytes(response, (u8*)&canvasStateID, 4);
    }
    else if (command == "CHTS") {
        std::string chatState = ((NetworkCanvasChatHostState*)(networkCanvasCurrentChatState))->toJson();
        networkSendCommand(response, "CHTD");
        networkSendString(response, chatState);
    }
    else if (command == "CHTQ") {
        std::string message = networkReadString(inMessage);
        if (message.size() < 720) {
            NetworkCanvasChatMessage msg;
            msg.fromColor = clientInfo->clientColor;
            msg.fromName = clientInfo->clientName;
            msg.message = message;
            msg.messageColor = 0xFFFFFFFF;
            msg.timestamp = std::time(nullptr);
            ((NetworkCanvasChatHostState*)(networkCanvasCurrentChatState))->newMessage(msg);
            g_startNewMainThreadOperation([this]() {
                if (networkCanvasChatPanel != NULL) {
                    networkCanvasChatPanel->updateChat();
                }
            });
        }
    }
    else {
        logerr(frmt("Unknown command from client: {}", command));
    }
    if (!response.bytes.empty()) {
        clientSocket->netIf->writeMessageToSocket(clientSocket, response);
    }
}

bool MainEditor::networkCanvasProcessAUTHCommand(std::string request)
{
    try {
        json inputJson = json::parse(request);
        int version = inputJson.value("version", 1);
        if (version != 2) {
            logerr(frmt("client version mismatch {}", version));
            return false;
        }
        std::string password = inputJson.value("password", "");
        return (networkCanvasPassword == "" || password == networkCanvasPassword);
        
    } catch (std::exception&) {
        return false;
    }
    return false;
}

std::string MainEditor::networkReadCommand(NetMessage& socket)
{
    std::string commandName;
    commandName.resize(8);
    networkReadBytes(socket, (u8*)&commandName[0], 8);
    if (commandName.substr(0, 4) != "VDNC") {
        throw std::runtime_error(frmt("Invalid command prefix: {}", commandName));
    }
    else {
        return commandName.substr(4);
    }
}

bool MainEditor::networkReadCommandIfAvailable(NetSocket* socket, NetMessage* outCommand)
{
    //int bytesToRead = 8 - outCommand.size();
    if (!socket->netIf->messageAvailable(socket)) {
        return false;
    }

    NetMessage newCommand = socket->netIf->readMessageFromSocket(socket);
    if (newCommand.bytes.size() >= 8) {
        std::string cmd;
        cmd.resize(4);
        newCommand.readBytes((u8*)cmd.data(), 4);
        if (cmd != "VDNC") {
            logerr("Invalid command prefix: " + cmd);
            return false;
        }
        newCommand.seekToStart();
        *outCommand = newCommand;
        return true;
    }
    return false;
}

void MainEditor::networkSendCommand(NetMessage& socket, std::string commandName)
{
    std::string fullCommand = "VDNC" + commandName;
    if (fullCommand.size() > 8) {
        throw std::runtime_error("Command name too long");
    }
    networkSendBytes(socket, (u8*)&fullCommand[0], 8);
}

bool MainEditor::networkReadBytes(NetMessage& socket, u8* buffer, u32 count)
{
    socket.readBytes(buffer, count);
    //int read = 0;
    /*while (read < count) {
        int bytesRead = socket.readBytes(buffer + read, count - read);
        if (bytesRead == -1) {
            return false;
        }
        else {
            read += bytesRead;
        }
    }*/
    return true;
}

void MainEditor::networkSendBytes(NetMessage& socket, u8* buffer, u32 count)
{
#if VSP_NETWORKING
    socket.putBytes(buffer, count);
#endif
}

void MainEditor::networkSendString(NetMessage& socket, std::string s)
{
    u32 size = s.size();
    networkSendBytes(socket, (u8*)&size, 4);
    if (size < 8000) {
        networkSendBytes(socket, (u8*)&s[0], size);
    }
    else {
        throw std::runtime_error("networkSendString: size too big");
    }
}

void MainEditor::networkCanvasSendLRDT(NetMessage& socket, int frameIndex, int index, Layer* l)
{
    auto compressedData = compressZlib(l->pixels8(), 4ull * l->w * l->h);
    u64 dataSize = compressedData.size();
    networkSendCommand(socket, "LRDT");
    socket.putU32(frameIndex);
    socket.putU32(index);
    socket.putU64(dataSize);
    socket.putBytes((u8*)&compressedData[0], dataSize);
    
}

std::string MainEditor::networkReadString(NetMessage& socket)
{
    u32 size;
    networkReadBytes(socket, (u8*)&size, 4);
    if (size < 128000) {
        std::string ret;
        ret.resize(size);
        networkReadBytes(socket, (u8*)&ret[0], size);
        return ret;
    }
    else {
        throw std::runtime_error("networkReadString: size too big");
    }
}

void MainEditor::networkCanvasKickUID(u32 uid)
{
    if (thisClientInfo != NULL && thisClientInfo->uid == uid) {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.collabeditor.error.kickhost")));
        return;
    }

    {
        std::lock_guard<std::recursive_mutex> lock(networkClientsListMutex);
        for (auto& client : networkClients) {
            if (client->uid == uid) {
                networkCanvasSystemMessage(frmt("{} kicked", client->clientName));
                client->hostKick = true;
                break;
            }
        }
    }
}

void MainEditor::networkCanvasSystemMessage(std::string msg)
{
    NetworkCanvasChatMessage msgEntry;
    msgEntry.fromColor = 0xFF;
    msgEntry.fromName = "";
    msgEntry.message = frmt(UTF8_DIAMOND "{}", msg);
    if (msgEntry.message.size() > 720) {
        msgEntry.message = msgEntry.message.substr(0, 717);
        msgEntry.message += "...";
    }
    msgEntry.messageColor = 0xFFFFF682;
    msgEntry.timestamp = std::time(nullptr);
    ((NetworkCanvasChatHostState*)networkCanvasCurrentChatState)->newMessage(msgEntry);
    mainThreadOps.add([this]() {
        if (networkCanvasChatPanel != NULL) {
            networkCanvasChatPanel->updateChat();
        }
    });
}

void MainEditor::networkCanvasChatSendCallback(std::string content)
{
    if (content.size() < 720) {
        NetworkCanvasChatMessage msg;
        msg.fromName = thisClientInfo->clientName;
        msg.fromColor = thisClientInfo->clientColor;
        msg.message = content;
        msg.messageColor = 0xFFFFFFFF;
        msg.timestamp = std::time(nullptr);
        ((NetworkCanvasChatHostState*)networkCanvasCurrentChatState)->newMessage(msg);
        networkCanvasChatPanel->updateChat();
    }
}

void MainEditor::networkCanvasBroadcastToLAN()
{
    if (networkCanvasBroadcastInterface != NULL) {
        NetMessage broadcastMsg{};
        broadcastMsg.putString(frmt("vspcollab:{}", networkCanvasPort));

        networkCanvasBroadcastInterface->broadcastMessage(broadcastMsg);
        networkCanvasLastLANBroadcast.start();
    }
}

void MainEditor::endNetworkSession()
{
    networkRunning = false;

    if (networkCanvasBroadcastRPC) {
        g_clearRPCLobbyInfo();
        networkCanvasBroadcastRPC = false;
    }

    for (std::thread* responderThread : networkCanvasResponderThreads) {
        responderThread->join();
        delete responderThread;
    }
    if (networkCanvasThread != NULL) {
        networkCanvasThread->join();
        delete networkCanvasThread;
        networkCanvasThread = NULL;
    }
    if (thisClientInfo != NULL) {
        delete thisClientInfo;
        thisClientInfo = NULL;
    }
    //are these even required
    //yes
    if (networkCanvasHostPanel != NULL) {
        removeWidget(networkCanvasHostPanel);
        networkCanvasHostPanel = NULL;
    }
    if (networkCanvasChatPanel != NULL) {
        removeWidget(networkCanvasChatPanel);
        networkCanvasChatPanel = NULL;
    }

    if (networkCanvasCurrentChatState != NULL) {
        delete networkCanvasCurrentChatState;
        networkCanvasCurrentChatState = NULL;
    }
}

bool MainEditor::canAddCommentAt(XY a)
{
    for (CommentData& c : getCommentStack()) {
        if (xyEqual(c.position, a)) {
            return false;
        }
    }
    return true;
}

void MainEditor::addComment(CommentData c)
{
    if (canAddCommentAt(c.position)) {
        getCommentStack().push_back(c);
        addToUndoStack(new UndoCommentAdded(getCurrentFrame(), c));
    }
}

void MainEditor::addCommentAt(XY a, std::string c)
{
    CommentData newComment = { a, c };
    addComment(newComment);
}

void MainEditor::removeCommentAt(XY a)
{
    CommentData c = _removeCommentAt(a);
    if (c.data[0] != '\1') {
        addToUndoStack(new UndoCommentRemoved(getCurrentFrame(), c));
    }
}

CommentData MainEditor::_removeCommentAt(XY a)
{
    auto& comments = getCommentStack();
    for (int x = 0; x < comments.size(); x++) {
        if (xyEqual(comments[x].position, a)) {
            CommentData c = comments[x];
            comments.erase(comments.begin() + x);
            return c;
        }
    }
    logerr("_removeComment NOT FOUND");
    return { {0,0}, "\1" };
}

void MainEditor::layer_replaceColor(uint32_t from, uint32_t to)
{
    //commitStateToCurrentLayer();
    getCurrentLayer()->replaceColor(from, to, isolateEnabled ? &isolatedFragment : NULL);
}

void MainEditor::layer_hsvShift(hsv shift)
{
    commitStateToCurrentLayer();
    getCurrentLayer()->shiftLayerHSV(shift);
}

void MainEditor::layer_outline(bool wholeImage)
{

    Layer* l = getCurrentLayer();
    uint8_t* placePixelData = (uint8_t*)tracked_malloc(l->w * l->h);
    if (placePixelData == NULL) {
        g_addNotification(NOTIF_MALLOC_FAIL);
        return;
    }
    commitStateToCurrentLayer();

    for (int y = 0; y < l->h; y++) {
        for (int x = 0; x < l->w; x++) {
            ARRAY2DPOINT(placePixelData, x, y, l->w) =
                wholeImage ? 0
                : ((l->isPalettized ? (l->getPixelAt({ x,y }) == -1) : (l->getPixelAt({ x,y }) & 0xFF000000) == 0) ? 0 : 1);
        }
    }

    XY neighbors[4] = { {1,0}, {0,1}, {-1,0}, {0,-1} };

    for (int y = 0; y < l->h; y++) {
        for (int x = 0; x < l->w; x++) {
            XY newPos = { x,y };
            if (ARRAY2DPOINT(placePixelData, newPos.x, newPos.y, l->w) == 1) {
                continue;
            }

            int neighborCount = 0;
            for (XY& neighbor : neighbors) {
                XY checkPos = xyAdd(newPos, neighbor);
                if (pointInBox(checkPos, { 0,0,l->w,l->h })) {
                    if (ARRAY2DPOINT(placePixelData, checkPos.x, checkPos.y, l->w)) {
                        neighborCount++;
                    }
                }
            }
            if (neighborCount > 0) {
                l->setPixel(newPos, getActiveColor());
            }
        }
    }

    tracked_free(placePixelData);
}

void MainEditor::layer_selectCurrentAlpha()
{
    Layer* l = getCurrentLayer();
    ScanlineMap old = isolatedFragment;
    isolatedFragment.clear();
    int p = 0;
    for (int y = 0; y < l->h; y++) {
        for (int x = 0; x < l->w; x++) {
            u32 px = l->getPixelAt({ x,y });
            if (l->isPalettized ? (px != -1) : ((px & 0xFF000000) != 0)) {
                isolatedFragment.addPoint({ x,y });
                p++;
            }
        }
    }
    shouldUpdateRenderedIsolatedFragmentPoints = true;
    commitIsolatedFragmentState(old);
    isolateEnabled = p > 0;
}

void MainEditor::layer_fillActiveColor()
{
    commitStateToCurrentLayer();
    g_startNewOperation([this]() {
        if (!isolateEnabled) {
            for (int x = 0; x < canvas.dimensions.x; x++) {
                for (int y = 0; y < canvas.dimensions.y; y++) {
                    SetPixel({ x,y }, pickedColor, false);
                }
            }
        }
        else {
            Layer* currentLayer = getCurrentLayer();
            isolatedFragment.forEachPoint([this, currentLayer](XY p) {
                SetPixel(p, pickedColor, false);
            });
        }
    });
}

void MainEditor::layer_promptTransform() 
{
    Layer* targetLayer = getCurrentLayer();
    Layer* ll = targetLayer->copyCurrentVariant();

    if (ll != NULL) {
        XY origin = { 0,0 };
        bool usingIsolateFragment = isolateEnabled;

        if (usingIsolateFragment) {
            Layer* llq = ll;
            ll = visualClipLayer(ll, &isolatedFragment);
            SDL_Rect clipRect = isolatedFragment.getMinMaxRect();
            origin = { clipRect.x, clipRect.y };
            delete llq;
            if (ll == NULL) {
                g_addNotification(NOTIF_MALLOC_FAIL);
                return;
            }
        }

        PopupFreeformTransform* popup = new PopupFreeformTransform(this, ll);
        popup->targetPasteRect.x = origin.x;
        popup->targetPasteRect.y = origin.y;
        popup->onFinishCallback = [this, targetLayer, ll, usingIsolateFragment, origin](bool result) {
            if (!result) {
                if (usingIsolateFragment) {
                    isolatedFragment.forEachPoint([this, ll, targetLayer, origin](XY p) {
                        targetLayer->setPixel(p, ll->getPixelAt(xySubtract(p, origin)));
                    });
                }
                else {
                    memcpy(targetLayer->pixels32(), ll->pixels32(), targetLayer->w * targetLayer->h * 4);
                }
                targetLayer->markLayerDirty();
            }
        };
        g_addPopup(popup);
        commitStateToLayer(targetLayer);
        targetLayer->clear(usingIsolateFragment ? &isolatedFragment : NULL);
        targetLayer->markLayerDirty();

    } else {
        g_addNotification(NOTIF_MALLOC_FAIL);
    }
}

EditorNetworkCanvasHostPanel::EditorNetworkCanvasHostPanel(MainEditor* caller, bool clientSide)
{
    this->clientSide = clientSide;
    parent = caller;
    wxWidth = 300;
    wxHeight = 200;

    setupDraggable();
    setupCollapsible();
    addTitleText(TL("vsp.maineditor.panel.netcollab.host.title"));

    clientList = new ScrollingPanel();
    clientList->position = { 5, 30 };
    clientList->wxWidth = wxWidth - 10;
    clientList->wxHeight = wxHeight - 35;
    wxsTarget().addDrawable(clientList);

}

void EditorNetworkCanvasHostPanel::updateClientList()
{
    std::lock_guard<std::recursive_mutex> lock(parent->networkClientsListMutex);

    if (clientListButtons.size() != parent->networkClients.size()) {
        clientList->subWidgets.freeAllDrawables();
        clientListButtons.clear();
        for (auto& client : parent->networkClients) {
            clientListButtons.push_back(new UIButton());
        }
        clientList->subWidgets.addDrawable(UIStackPanel::VerticalExt(0, clientListButtons));
    }

    loginfo("updating client list...");
    int i = 0;
    for (auto*& client : parent->networkClients) {
        UIButton*& clientButton = clientListButtons[i++];
        clientButton->text = std::string((clientSide ? (client->uid == parent->thisClientInfo->uid) : (client == parent->thisClientInfo)) ? UTF8_DIAMOND : "") + client->clientName;
        clientButton->colorTextFocused = clientButton->colorTextUnfocused = uint32ToSDLColor(0xFF000000 | client->clientColor);
        clientButton->onClickCallback = [this, client](UIButton* b) {
            parent->canvas.centerOnPoint(client->cursorPosition);
            };
        u32 uid = client->uid;
        if (!clientSide) {
            clientButton->tooltip = client->clientIP;
            clientButton->onRightClickCallback = [this, uid](UIButton* b) {
                g_openContextMenu({
                    {TL("vsp.collabeditor.ctx.kickuser"),
                        [this, uid]() {
                            parent->networkCanvasKickUID(uid);
                        }
                    }
                    });
                };
        }
    }
    clientList->subWidgets.applyScalingToAll(g_config.uiScale);
}

void NetworkCanvasChatHostState::newMessage(NetworkCanvasChatMessage msg) {
    messagesMutex.lock();
    messages.push_back(msg);
    if (messages.size() > 100) {
        messages.erase(messages.begin(), messages.begin() + (messages.size() - 100));
    }
    nextState();
    messagesMutex.unlock();
}

std::string NetworkCanvasChatHostState::toJson() {
    std::lock_guard<std::mutex> guard(messagesMutex);
    try {
        json jmsgs = json::array();
        for (auto& msg : messages) {
            jmsgs.push_back(json::object({
                { "from", msg.fromName },
                { "fromColor", frmt("{:06X}", msg.fromColor & 0xFFFFFF) },
                { "message", msg.message },
                { "messageColor", frmt("{:06X}", msg.messageColor & 0xFFFFFF) },
                { "timestamp", msg.timestamp }
            }));
        }
        json j = json::object({
            { "messages", jmsgs },
            { "state", (u32)messagesState }
        });
        return j.dump();
    }
    catch (std::exception&) {
        return "{}";
    }
}

void NetworkCanvasChatState::fromJson(std::string jsonStr)
{
    std::lock_guard<std::mutex> guard(messagesMutex);
    try {
        json j = json::parse(jsonStr);
        messages.clear();
        for (auto& jmsg : j["messages"]) {
            NetworkCanvasChatMessage msg;
            msg.fromName = frmt("{}", jmsg.value("from", "???"));
            try {
                msg.fromColor = std::stoi(jmsg.value("fromColor", "C0E1FF"), 0, 16);
            }
            catch (std::exception&) {
                msg.fromColor = 0xC0E1FF;
            }
            msg.message = jmsg.value("message", "");
            try {
                msg.messageColor = std::stoi(jmsg.value("messageColor", "000000"), 0, 16);
            }
            catch (std::exception&) {
                msg.messageColor = 0x000000;
            }
            msg.timestamp = jmsg.value("timestamp", 0);
            messages.push_back(msg);
        }
        messagesState = j.value("state", 0);
    }
    catch (std::exception&) {
        messages.clear();
        messagesState = 0;
    }
}

EditorNetworkCanvasChatPanel::EditorNetworkCanvasChatPanel(MainEditor* caller, bool clientSide)
{
    parent = caller;
    this->clientSide = clientSide;
    wxWidth = 300;
    wxHeight = 250;

    setupDraggable();
    setupCollapsible();
    setupResizable({ 350, 250 });
    addTitleText(TL("vsp.maineditor.panel.netcollab.chat.title"));

    chatMsgPanel = new ScrollingPanel();
    chatMsgPanel->position = { 5, 30 };
    chatMsgPanel->wxWidth = wxWidth - 10;
    chatMsgPanel->wxHeight = wxHeight - 35 - 35;
    wxsTarget().addDrawable(chatMsgPanel);

    inputField = new UITextField();
    inputField->wxHeight = 30;
    inputField->wxWidth = wxWidth - 10;
    inputField->position = { 5, wxHeight - 35 };

    inputField->onTextChangedConfirmCallback = [this](UITextField*, std::string text) {
        parent->networkCanvasChatSendCallback(text);
        inputField->clearText();
    };

    wxsTarget().addDrawable(inputField);
}

void EditorNetworkCanvasChatPanel::panelResized(XY from, XY to)
{
    chatMsgPanel->wxWidth = wxWidth - UISCALED(10);
    chatMsgPanel->wxHeight = wxHeight - UISCALED(35 + 35);

    inputField->wxWidth = wxWidth - UISCALED(10);
    inputField->position.y = wxHeight - inputField->wxHeight - UISCALED(5);
}

void EditorNetworkCanvasChatPanel::updateChat()
{ 
    chatMsgPanel->subWidgets.freeAllDrawables();
    int msgY = 0;
    parent->networkCanvasCurrentChatState->messagesMutex.lock();
    for (auto& msg : parent->networkCanvasCurrentChatState->messages) {
        UILabel* nameText = new UILabel();
        nameText->setText(msg.fromName.empty() ? std::string("") : frmt("<{}>: ", msg.fromName));
        nameText->color = uint32ToSDLColor(0xFF000000 | msg.fromColor);
        nameText->position = { 0, msgY };
        nameText->fontsize = 14;
        chatMsgPanel->subWidgets.addDrawable(nameText);

        UILabel* msgText = new UILabel();
        msgText->setText(msg.message);
        msgText->color = uint32ToSDLColor(0xFF000000 | msg.messageColor);
        msgText->position = { nameText->calcEndpoint().x, msgY};
        msgText->fontsize = 14;
        if (msgText->calcEndpoint().x > chatMsgPanel->wxWidth) {
            std::string remainingText = msg.message;
            UILabel* labelNow = msgText;
            int xNow = nameText->calcEndpoint().x;
            while (!remainingText.empty()) {
                int chrsInLine = 1;
                while (remainingText.size() > 1 && chrsInLine < remainingText.size() && g_fnt->StatStringEndpoint(remainingText.substr(0, chrsInLine + 1), xNow, 0, 14).x < chatMsgPanel->wxWidth) {
                    chrsInLine++;
                }
                labelNow->setText(remainingText.substr(0, chrsInLine));
                chatMsgPanel->subWidgets.addDrawable(labelNow);
                remainingText = remainingText.substr(chrsInLine);

                chrsInLine = ixmax(1, chrsInLine);
                xNow = 0;
                labelNow = new UILabel();
                labelNow->position = { 0, msgY += 22 };
                labelNow->fontsize = 14;
                labelNow->color = uint32ToSDLColor(0xFF000000 | msg.messageColor);
            }
        }
        else {
            chatMsgPanel->subWidgets.addDrawable(msgText);
            msgY += 22;
        }
    }
    parent->networkCanvasCurrentChatState->messagesMutex.unlock();
    chatMsgPanel->subWidgets.applyScalingToAll(g_config.uiScale);
    chatMsgPanel->scrollToBottom();
}

std::map<std::string, std::string> SessionEditorPrefs::serializeToKeyVals() {
    std::string guidelinesData = frmt("{};", guidelines.size());
    for (Guideline& g : guidelines) {
        guidelinesData += frmt("{};", g.Serialize());
    }

    std::string ineditorColorListData = "";
    for (auto& [name, color] : ineditorColorList[0].colors) {
        ineditorColorListData += frmt("{:08X};", color);
    }

    std::map<std::string, std::string> kvs;
    kvs["tile.dim.x"] = std::to_string(tileDimensions.x);
    kvs["tile.dim.y"] = std::to_string(tileDimensions.y);
    kvs["tile.dim.padrx"] = std::to_string(tileGridPaddingBottomRight.x);
    kvs["tile.dim.padby"] = std::to_string(tileGridPaddingBottomRight.y);
    kvs["tile.show"] = showTileGrid ? "1" : "0";
    kvs["sym.x"] = std::to_string(symmetryPositions.x);
    kvs["sym.y"] = std::to_string(symmetryPositions.y);
    kvs["sym.enabled"] = frmt("{}{}", symmetryEnabled[0] ? 1 : 0, symmetryEnabled[1] ? 1 : 0);
    kvs["editor.altbg"] = alternateBackground ? "1" : "0";
    kvs["guidelines"] = guidelinesData;
    kvs["tile.gridalpha"] = std::to_string(tileGridAlpha);
    kvs["tile.gridcolor.override"] = overrideTileGridColor ? "1" : "0";
    kvs["tile.gridcolor"] = frmt("{:06X}", tileGridColor);
    kvs["pattern.additive"] = patternAdditiveMode ? "1" : "0";
    kvs["comments.displaymode"] = std::to_string((int)commentViewMode);
    kvs["guidelines.displaymode"] = std::to_string((int)guidelineDisplayMode);
    kvs["palette.colorlist"] = ineditorColorListData;
    kvs["blendmode.index"] = std::to_string((int)blendAlphaMode);
    kvs["frame.backtrace"] = std::to_string((int)backtraceFrames);
    kvs["frame.fwdtrace"] = std::to_string((int)fwdtraceFrames);
    kvs["frame.traceopacity"] = std::to_string((int)(traceOpacity * 100));
    kvs["frame.animfrom"] = std::to_string(animPlayFrom);
    kvs["frame.animto"] = std::to_string(animPlayTo);
    if (!templateName.empty()) {
        kvs["template.name"] = templateName;
        kvs["template.desc"] = templateDescription;
    }
    return kvs;
}
SessionEditorPrefs SessionEditorPrefs::deserializeFromKeyVals(std::map<std::string, std::string> kvs) {
    SessionEditorPrefs prefs{};
    try { prefs.tileDimensions.x = std::stoi(kvs["tile.dim.x"]); } catch (...) {}
    try { prefs.tileDimensions.y = std::stoi(kvs["tile.dim.y"]); } catch (...) {}
    try { prefs.tileGridPaddingBottomRight.x = std::stoi(kvs["tile.dim.padrx"]); } catch (...) {}
    try { prefs.tileGridPaddingBottomRight.y = std::stoi(kvs["tile.dim.padby"]); } catch (...) {}
    try { prefs.showTileGrid = kvs["tile.show"] == "1"; } catch (...) {}
    try { prefs.symmetryPositions.x = std::stoi(kvs["sym.x"]); } catch (...) {}
    try { prefs.symmetryPositions.y = std::stoi(kvs["sym.y"]); } catch (...) {}
    try { prefs.symmetryEnabled[0] = kvs["sym.enabled"].at(0) == '1'; } catch (...) {}
    try { prefs.symmetryEnabled[1] = kvs["sym.enabled"].at(1) == '1'; } catch (...) {}
    try { prefs.alternateBackground = kvs["editor.altbg"] == "1"; } catch (...) {}
    try { prefs.tileGridAlpha = std::stoi(kvs["tile.gridalpha"]); } catch (...) {}
    try { prefs.overrideTileGridColor = kvs["tile.gridcolor.override"] == "1"; } catch (...) {}
    try { prefs.tileGridColor = std::stoul(kvs["tile.gridcolor"], NULL, 16); } catch (...) {}
    try { prefs.patternAdditiveMode = kvs["pattern.additive"] == "1"; } catch (...) {}
    try { prefs.commentViewMode = (MainEditorCommentMode)std::stoi(kvs["comments.displaymode"]); } catch (...) {}
    try { prefs.guidelineDisplayMode = (GuidelineDisplayMode)std::stoi(kvs["guidelines.displaymode"]); } catch (...) {}
    try { prefs.templateName = kvs["template.name"]; } catch (...) {}
    try { prefs.templateDescription = kvs["template.desc"]; } catch (...) {}
    try { prefs.blendAlphaMode = (BlendMode)ixmax(0, ixmin(blendOperations.size()-1, std::stoi(kvs["blendmode.index"]))); } catch (...) {}
    try { prefs.backtraceFrames = std::stoi(kvs["frame.backtrace"]); } catch (...) {}
    try { prefs.fwdtraceFrames = std::stoi(kvs["frame.fwdtrace"]); } catch (...) {}
    try { prefs.animPlayFrom = std::stoi(kvs["frame.animfrom"]); } catch (...) {}
    try { prefs.animPlayTo = std::stoi(kvs["frame.animto"]); } catch (...) {}
    try { prefs.traceOpacity = std::stoi(kvs["frame.traceopacity"]) / 100.0; } catch (...) {}

    try {
        std::string guidelinesData = kvs["guidelines"];
        auto split = splitString(guidelinesData, ';');
        for (int i = 1; i < split.size() - 1; i++) {
            try {
                prefs.guidelines.push_back(Guideline::Deserialize(split[i]));
            }
            catch (std::exception& e) {
                logerr(frmt("Failed to parse guideline:\n {}", e.what()));
            }
        }
    } catch (...) {}

    try {
        std::string ineditorColorListData = kvs["palette.colorlist"];
        auto split = splitString(ineditorColorListData, ';');
        for (int i = 0; i < split.size() - 1; i++) {
            try {
                prefs.ineditorColorList[0].colors.push_back({frmt("{:02}", i), std::stoul(split[i], NULL, 16)});
            }
            catch (std::exception& e) {
                logerr(frmt("Failed to parse color ({}):\n {}", split[i], e.what()));
            }
        }

    } catch (...) {}

    return prefs;
}

std::string SessionEditorPrefs::serializeToJson() {
    auto kvs = serializeToKeyVals();
    nlohmann::json j = json::object();
    for (auto& [key, val] : kvs) {
        j[key] = val;
    }
    return j.dump();
}


SessionEditorPrefs SessionEditorPrefs::deserializeFromJson(std::string json) {
    try {
        nlohmann::json j = json::parse(json);
        std::map<std::string, std::string> kvs;
        for (auto& [key, val] : j.items()) {
            kvs[key] = val.get<std::string>();
        }
        return deserializeFromKeyVals(kvs);
    }
    catch (std::exception&) {
        return SessionEditorPrefs();
    }
}
