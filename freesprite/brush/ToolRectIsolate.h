#pragma once
#include "BaseBrush.h"
#include "../Timer64.h"

#define PolygonEvalNo 0
#define PolygonEvalMaybe 1
#define PolygonEvalYes 2

class ToolRectIsolate :
    public BaseBrush
{
public:
    XY startPos = XY{ 0,0 };
    XY releasePos = XY{ 0,0 };
    bool heldDown = false;
    XY lastMousePos = XY{ 0,0 };
    Timer64 clickTimer;

    std::string getIconPath() override { return "tool_rectisolate.png"; }
    bool isReadOnly() override { return true; }
    bool overrideRightClick() override { return true; }
    std::string getName() override { return "Isolate rect"; }
    std::string getTooltip() override { return 
        "Select an area with Mouse Left to lock all other brushes to this area.\n"
        "Double click to wand-select a colored area.\n"
        "Shift+Double click to select all areas of the same color.\n"
        "Hold CTRL to add to the current area.\n"
        "In Eraser mode, the area will be subtracted from current selection.\n"
        "Mouse Right for more actions."; }
    std::map<std::string, BrushProperty> getProperties() override
    {
        return {
            {"brush.isolate.locktobounds", BRUSH_BOOL_PROPERTY(TL("vsp.brush.param.lockbounds"),1)},
        };
    }
    XY getSection() override { return XY{ 1,0 }; }

    void clickPress(MainEditor* editor, XY pos) override;
    void clickDrag(MainEditor* editor, XY from, XY to) override { lastMousePos = to; }
    void clickRelease(MainEditor* editor, XY pos) override;
    void renderOnCanvas(MainEditor* editor, int scale) override;
    void rightClickPress(MainEditor* editor, XY pos) override;

    static void openSelectionOptionsContextMenu(MainEditor* editor);

    XY clampPointInsideCanvasIfParam(MainEditor* editor, XY point);
};

class ToolLassoIsolate : public BaseBrush {
protected:
    XY startPos = {0,0};
    XY lastPoint = { 0,0 };
    std::map<int, std::vector<int>> yToXSelectionMap;
    std::map<int, std::vector<int>> xToYSelectionMap;
    bool heldDown = false;

    int evalPolygonBoundsCheckVertical(XY position, bool up);
    int evalPolygonBoundsCheckHorizontal(XY position, bool up);
    int evalPolygonBoundsCheck(XY position);

public:
    std::string getIconPath() override { return "tool_lassoisolate.png"; }
    bool isReadOnly() override { return true; }
    bool overrideRightClick() override { return true; }
    std::string getName() override { return "Isolate Lasso"; }
    std::string getTooltip() override {
        return
            "Select an area with Mouse Left to lock all other brushes to this area.\n"
            "Hold CTRL to add to the current area.\n"
            "In Eraser mode, the area will be subtracted from current selection.\n"
            "Mouse Right for more actions.";
    }
    XY getSection() override { return XY{ 1,0 }; }

    void clickPress(MainEditor* editor, XY pos) override;
    void clickDrag(MainEditor* editor, XY from, XY to) override;
    void clickRelease(MainEditor* editor, XY pos) override;
    void renderOnCanvas(MainEditor* editor, int scale) override;
    void rightClickPress(MainEditor* editor, XY pos) override;
};