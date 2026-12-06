#pragma once
#include "../globals.h"
#include "../MainEditorPalettized.h"
#include "../mathops.h"
#include "../TooltipsLayer.h"

#define BRUSH_INT_PROPERTY(name,min,max,defaultvalue) BrushProperty{name,1,min,max,defaultvalue}
#define BRUSH_DOUBLE_PROPERTY(name,min,max,defaultvalue) BrushProperty{name,2,min,max,defaultvalue}
#define BRUSH_BOOL_PROPERTY(name,defaultvalue) BrushProperty{name,3,0,1,defaultvalue}

#define BRUSH_DOUBLE_CLICK_TIME 600
//todo: use parameterstore for all of this
struct BrushProperty {
    std::string name;
    int type;
    double min;
    double max;
    double defaultValue;
};

class BaseBrush
{
public:
    HotReloadableTexture* cachedIcon = NULL;
    XY lastMouseMotionPos = XY{ 0,0 };

    virtual void resetState() {}
    virtual bool isReadOnly() { return false; }
    virtual bool wantDoublePosPrecision() { return false; }
    virtual bool overrideRightClick() { return false; }
    virtual std::string getIconPath() { return "brush_default.png"; }
    virtual std::string getName() { return TL("vsp.brush.undefined"); }
    virtual std::string getTooltip() { return ""; }
    virtual XY getSection() { return XY{ 0,0 }; }
    virtual std::map<std::string, BrushProperty> getProperties() { return {}; }
    virtual bool showInSimpleMode() { return true; }

    virtual void mouseMotion(MainEditor* editor, XY pos) {
        lastMouseMotionPos = pos;
    }
    virtual void clickPress(MainEditor* editor, XY pos) {}
    virtual void clickDrag(MainEditor* editor, XY from, XY to) {}
    virtual void clickRelease(MainEditor* editor, XY pos) {}
    virtual void rightClickPress(MainEditor* editor, XY pos) {}
    virtual void rightClickRelease(MainEditor* editor, XY pos) {}
    virtual void renderOnCanvas(XY canvasDrawPoint, int scale) {}
    // Get canvasDrawPoint with editor->canvas.currentDrawPoint
    virtual void renderOnCanvas(MainEditor* editor, int scale);

    void drawLocalPoint(XY canvasOrigin, XY point, int scale) {
        SDL_Rect r = { canvasOrigin.x + point.x * scale, canvasOrigin.y + point.y * scale, scale, scale };
        SDL_RenderFillRect(g_rd, &r);
    }

    void drawPointStrikethrough(XY canvasOrigin, XY point, int scale) {
        SDL_Rect r = { canvasOrigin.x + point.x * scale, canvasOrigin.y + point.y * scale, scale, scale };
        if (r.x < g_windowW && r.x + r.w >= 0) {
            SDL_RenderDrawLine(g_rd, r.x, r.y, r.x + scale - 1, r.y + scale - 1);
        }
    }
    void drawPointOutline(XY canvasOrigin, XY point, int scale) {
        SDL_Rect r = { canvasOrigin.x + point.x * scale, canvasOrigin.y + point.y * scale, scale, scale };

        SDL_RenderDrawRect(g_rd, &r);
        drawPointStrikethrough(canvasOrigin, point, scale);
        //SDL_RenderDrawLine(g_rd, r.x, r.y+scale/2, r.x + scale/2-1, r.y + scale-1);
        //SDL_RenderDrawLine(g_rd, r.x+scale/2, r.y, r.x + scale-1, r.y + scale/2-1);
    }

    void drawWholeSelectedPoint(XY canvasDrawPoint, XY onCanvasPoint, int scale);
    void drawActiveColorPoint(MainEditor* e, XY onCanvasPoint);
    void drawSelectedPoint(MainEditor* e, XY onCanvasPoint);

    SDL_Rect calcPixelRect(XY from, XY to, XY canvasDrawPoint, int scale);
    void drawPixelRect(XY from, XY to, XY canvasDrawPoint, int scale);
};

class LineSelectBrush : public BaseBrush {
protected:
    XY startPos = { 0,0 };
    bool dragging = false;

    //should lineselected not give an already snapped end point
    virtual bool snapManuallyOnRelease() { return false; }
    virtual void lineSelected(MainEditor* editor, XY start, XY end) {}

    void renderLineOnCanvas(MainEditor* editor, XY from, XY to, int pointSize, bool roundPoint);
    void renderSnappedLineOnCanvas(MainEditor* editor, PointSnapResult snap, int pointSize, bool roundPoint);

    void defaultRenderOnCanvas(MainEditor* editor, int pointSize, bool roundPoint);

public:
    void resetState() override { startPos = XY{ 0,0 }; dragging = false; }
    void clickPress(MainEditor* editor, XY pos) override { startPos = pos; dragging = true; };
    void clickRelease(MainEditor* editor, XY pos) override;
    void renderOnCanvas(MainEditor* editor, int scale) override;
};

class RectSelectBrush : public LineSelectBrush {
    virtual void rectSelected(MainEditor* editor, SDL_Rect rect) {}
};

void g_loadBrushes();