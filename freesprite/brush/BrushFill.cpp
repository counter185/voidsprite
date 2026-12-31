#define _USE_MATH_DEFINES
#include <math.h>

#include "BrushFill.h"

#include "../background_operation.h"
#include "../FontRenderer.h"

bool colorEqual(u32 c1, u32 c2, bool indexed) {
    return (c1 == c2) || (!indexed && (c1 >> 24) == 0 && (c2 >> 24) == 0);
}

bool BrushFill::closedListContains(XY a)
{
    return previewClosedList.pointExists(a);
    /*for (int x = previewClosedList.size(); x--> 0;) {
        if (xyEqual(a, previewClosedList[x])) {
            return true;
        }
    }
    return false;*/
}

void BrushFill::resetState() 
{ 
    timeStarted = SDL_GetTicks64();
    timeNextIter = timeStarted;
    previewIterations = 0;
    previewOpenList.clear();
    previewClosedList.clear();
    previewXBList.clear();
}

void BrushFill::clickPress(MainEditor* editor, XY pos)
{
    bool fromVisual = editor->toolProperties["brush.fill.fromvisual"] == 1;

    g_startNewOperation([this, editor, pos, fromVisual]() {
        Layer* currentLayer = editor->getCurrentLayer();

        if (fromVisual) {
            editor->VisualWandSelectWithOperationAt(pos, [editor](XY point) {
                editor->SetPixel(point, editor->getActiveColor());
            });
        }
        else {
            currentLayer->wandSelectWithOperationAt(pos, [editor](XY point) {
                editor->SetPixel(point, editor->getActiveColor());
            });
        }
        editor->getCurrentLayer()->bgOpFinished = true;
    });
}

void BrushFill::clickDrag(MainEditor*, XY, XY)
{
}

void BrushFill::rightClickPress(MainEditor* editor, XY pos)
{
    editor->commitStateToCurrentLayer();
    uint32_t swapTo = editor->eraserMode ? (editor->isPalettized ? -1 : 0x00000000) : editor->getActiveColor();
    previewClosedList.forEachScanline([editor, swapTo](ScanlineMapElement sme) {
        for (int x = 0; x < sme.size.x; x++) {
            editor->SetPixel(xyAdd(sme.origin, {x,0}), swapTo);
        }
    });
    /*for (XY& t : previewClosedList) {
        editor->SetPixel({ t }, swapTo);
    }*/
    for (XY& t : previewOpenList) {
        editor->SetPixel({ t }, swapTo);
    }
}

void BrushFill::renderOnCanvas(MainEditor* editor, int scale) {

    bool fromVisual = editor->toolProperties["brush.fill.fromvisual"] == 1;

    previewXBList.iPromiseNotToPutDuplicatePoints = true;
    XY canvasDrawPoint = editor->canvas.currentDrawPoint;
    if ((editor != lastEditor || !xyEqual(lastMouseMotionPos, previewLastPosition))
        && !previewClosedList.pointExists(lastMouseMotionPos) /*&&  std::find_if(previewClosedList.begin(), previewClosedList.end(), [this](XY a) { return xyEqual(a, lastMouseMotionPos); })
            == previewClosedList.end()*/) {
        lastEditor = editor;
        previewLastPosition = lastMouseMotionPos;
        previewSearchingColor = 
            fromVisual ? editor->pickColorFromAllLayers(previewLastPosition)
            : editor->getCurrentLayer()->getPixelAt(previewLastPosition);

        timeStarted = SDL_GetTicks64();
        timeNextIter = timeStarted;
        previewIterations = 0;
        previewOpenList.clear();
        previewClosedList.clear();
        previewXBList.clear();
        previewOpenList.push_back(previewLastPosition);
    }
    if (editor != NULL 
        && editor->isInBounds(previewLastPosition) 
        && g_deltaTime < 0.018
        && SDL_GetTicks64() > timeNextIter + 16) {
        timeNextIter = SDL_GetTicks64();
        XY tilePos = editor->ssne.tileDimensions.x == 0
            ? XY{0,0}
            : XY{
                lastMouseMotionPos.x / editor->ssne.tileDimensions.x,
                lastMouseMotionPos.y / editor->ssne.tileDimensions.y,
            };

        std::vector<XY> nextList;
        for (XY& openListElement : previewOpenList) {
            uint32_t pixelRn = 
                fromVisual ? editor->pickColorFromAllLayers(openListElement)
                : editor->getCurrentLayer()->getPixelAt(openListElement);
            XY tilePosSelected = editor->ssne.tileDimensions.x == 0
                ? XY{0,0}
                : XY{
                    openListElement.x / editor->ssne.tileDimensions.x,
                    openListElement.y / editor->ssne.tileDimensions.y,
                };
            if (editor->isInBounds(openListElement)
                && colorEqual(pixelRn, previewSearchingColor, editor->isPalettized)
                && !closedListContains(openListElement)
                && (editor->ssne.tileDimensions.x == 0 || !g_config.fillToolTileBound || xyEqual(tilePosSelected, tilePos))) {
                XY p[] = {
                    {0,1},
                    {0,-1},
                    {1,0},
                    {-1,0}
                };
                for (XY& pp : p) {
                    nextList.push_back(xyAdd(openListElement, pp));
                }
                previewClosedList.addPoint(openListElement);
                
                if (previewXBList.pointCount < 256000) {
                    previewXBList.addPoint(openListElement.x, openListElement.y - openListElement.x);
                }
            }
        }
        previewOpenList = nextList;
        previewIterations++;
    }
    //g_fnt->RenderString(std::to_string(previewXBList.pointCount), 50, 50);
    hsl hslC = rgb2hsl(u32ToRGB(previewSearchingColor));
    u32 previewColor = hslC.l > 0.7 ? 0x000000 : 0xFFFFFF;
    uint64_t distanceTicks = SDL_GetTicks64() - timeStarted;
    double distanceTime = dxmax(1, distanceTicks / 16.0);

    previewClosedList.forEachScanline([this, editor, canvasDrawPoint, scale, distanceTime, previewColor](ScanlineMapElement sme) {

        SDL_Rect r = { canvasDrawPoint.x + sme.origin.x * scale, canvasDrawPoint.y + sme.origin.y * scale, scale * sme.size.x, scale };
        if (!((r.y < g_windowH || (r.y + r.h) > 0))) {
            return;
        }

        //double alphaModifier = xyDistance(statLineEndpoint({0,1}, sme.size, 0.5), previewLastPosition) / distanceTime;
        double alphaModifierAtLeft = xyDistance(sme.origin, previewLastPosition) / distanceTime;
        double alphaModifierAtCenter = xyDistance(xyAdd(sme.origin, {sme.size.x/2, sme.size.y/2}), previewLastPosition) / distanceTime;
        double alphaModifierAtRight = xyDistance(xyAdd(sme.origin, sme.size), previewLastPosition) / distanceTime;
        uint8_t alphaL = ixmax(0, 0xd0 * dxmin(alphaModifierAtLeft, 1));
        uint8_t alphaC = ixmax(0, 0xd0 * dxmin(alphaModifierAtCenter, 1));
        uint8_t alphaR = ixmax(0, 0xd0 * dxmin(alphaModifierAtRight, 1));
        
        //u32 baseColor = scale > 5 ? 0xFFFFFF : 0x707070;
        u32 colL = (alphaL << 24) | previewColor;
        u32 colC = (alphaC << 24) | previewColor;
        u32 colR = (alphaR << 24) | previewColor;

        //SDL_SetRenderDrawColor(g_rd, 0xff, 0xff, 0xff, alpha);
        
        if (sme.size.x >= 2) {
            SDL_Rect r1 = { r.x, r.y, r.w / 2, r.h };
            SDL_Rect r2 = { r.x + r.w / 2, r.y, r.w / 2, r.h };
            renderGradient(r1, colL, colC, colL, colC);
            renderGradient(r2, colC, colR, colC, colR);
        }
        else {
            SDL_SetRenderDrawColor(g_rd, 0xff, 0xff, 0xff, alphaC);
            SDL_RenderFillRect(g_rd, &r);
        }
        if (scale > 5) {
            //SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 0x40);
            
            for (int x = 0; x < sme.size.x; x++) {
                XY point = xyAdd(sme.origin, { x,0 });

                int b = point.y - point.x;
                //xbmapPtr->addPoint(point.x, b);

                /*SDL_Rect r = {canvasDrawPoint.x + point.x * scale, canvasDrawPoint.y + point.y * scale, scale, scale};
                bool cPre = r.x + r.w >= 0;
                bool cPost = r.x < g_windowW;
                if (!cPost) {
                    break;  // stop because we're outside the window
                }
                if (cPre) {
                    SDL_RenderDrawLine(g_rd, r.x, r.y, r.x + scale - 1, r.y + scale - 1);
                }*/
            }
        }
    });
    int lineDrawcalls = 0;
    int* ll = &lineDrawcalls;
    if (scale >= 2) {
        SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 0x40);
        previewXBList.forEachScanline([canvasDrawPoint, scale, ll](IntLineMapElement ilme, int b) {
            if (scale <= 4 && ((b & 0b11) != 0)) {
                return;
            }
            else if (scale < 9 && ((b & 1) != 0)) {
                return;
            }
            XY pointOrigin = { ilme.x, b + ilme.x };
            SDL_Rect r = { canvasDrawPoint.x + pointOrigin.x * scale, canvasDrawPoint.y + pointOrigin.y * scale, scale * ilme.w, scale * ilme.w };
            
            //test bottom left and top right intersect
            int bb = r.y - r.x;

            XY origin = { r.x, r.y };
            if (origin.y < g_windowH && bb < g_windowH && (g_windowW + bb) >= 0) {
                XY endpoint = { r.x + r.w - 1 , r.y + r.w - 1 };

                if (endpoint.y > g_windowH) {
                    int diff = endpoint.y - g_windowH;
                    endpoint.y -= diff;
                    endpoint.x -= diff;
                }
                if (origin.x < 0) {
                    int diff = 0 - origin.x;
                    origin.x += diff;
                    origin.y += diff;
                }

                SDL_RenderDrawLine(g_rd, origin.x, origin.y, endpoint.x, endpoint.y);
                (*ll)++;
            }
        });
    }
    //g_fnt->RenderString(frmt("Line DCs {}", lineDrawcalls), 50, 50);

    SDL_SetRenderDrawColor(g_rd, 0xff, 0xff, 0xff, 0x30);
    drawLocalPoint(canvasDrawPoint, lastMouseMotionPos, scale);
    SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 0x80);
    drawPointOutline(canvasDrawPoint, lastMouseMotionPos, scale);
}

void BrushRaycastFill::clickPress(MainEditor* editor, XY pos)
{
    g_startNewOperation([this, editor, pos]() {

        double precision = dxmax(1, editor->toolProperties["brush.rtfill.precision"]);
        bool invert = editor->toolProperties["brush.rtfill.invert"] != 0;

        u32 activeColor = editor->getActiveColor();
        Layer* currentLayer = editor->getCurrentLayer();
        u32 colorNow = currentLayer->getPixelAt(pos);

        ScanlineMap evalPoints;
        evalPoints.iPromiseNotToPutDuplicatePoints = true;

        for (double x = 0; x < 360; x += (1 / precision)) {
            double angle = x * M_PI / 180.0;
            XYd rayVector = { cos(angle), sin(angle) };
            XYd rayPos = { pos.x, pos.y };
            XY iPos = { rayPos.x, rayPos.y };

            while (editor->isInBounds(iPos)) {
                rayPos.x += rayVector.x;
                rayPos.y += rayVector.y;
                XY newIPos = { (int)round(rayPos.x), (int)round(rayPos.y) };
                if (evalPoints.pointExists(newIPos)) {
                    continue;
                }
                iPos = newIPos;
                if (colorEqual(currentLayer->getPixelAt(newIPos), colorNow, editor->isPalettized)) {
                    evalPoints.addPoint(iPos);
                    if (!invert) {
                        editor->SetPixel(iPos, activeColor);
                    }
                }
                else {
                    break;
                }
            }
        }

        if (invert) {
            currentLayer->wandSelectWithOperationAt(pos, [editor, activeColor, &evalPoints](XY point) {
                if (!evalPoints.pointExists(point)) {
                    editor->SetPixel(point, activeColor);
                }
            });
        }
    });
}
