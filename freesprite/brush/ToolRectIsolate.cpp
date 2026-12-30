#include "ToolRectIsolate.h"
#include "../background_operation.h"
#include "../PopupContextMenu.h"

void ToolRectIsolate::clickPress(MainEditor* editor, XY pos)
{
    heldDown = true;
    pos = clampPointInsideCanvasIfParam(editor, pos);
    startPos = pos;
    lastMousePos = pos;
    clickTimer.start();
}

void ToolRectIsolate::clickRelease(MainEditor* editor, XY pos) { 
    pos = clampPointInsideCanvasIfParam(editor, pos);
    if (heldDown) {
        heldDown = false;
        //double click to wand select
        if (xyEqual(startPos, lastMousePos) 
            && xyEqual(startPos, releasePos)
            && clickTimer.started 
            && clickTimer.elapsedTime() < BRUSH_DOUBLE_CLICK_TIME) {
            if (!g_ctrlModifier && !editor->eraserMode) {
                editor->isolatedFragment.clear();
            }
            bool selectAllOfColor = g_shiftModifier;

            Layer* targetLayer = editor->getCurrentLayer();
            g_startNewOperation([targetLayer, editor, pos, selectAllOfColor]() {
                ScanlineMap selectionMap = 
                    selectAllOfColor ? targetLayer->selectAllOfColor(targetLayer->getPixelAt(pos))
                    : targetLayer->wandSelectAt(pos);
                g_startNewMainThreadOperation([editor, selectionMap]() {
                    ScanlineMap old = editor->isolatedFragment;
                    if (editor->eraserMode) {
                        editor->isolatedFragment.removeOtherMap(selectionMap);
                    }
                    else {
                        editor->isolatedFragment.addOtherMap(selectionMap);
                    }
                    editor->commitIsolatedFragmentState(old);
                    editor->isolateEnabled = !editor->isolatedFragment.empty();
                    editor->shouldUpdateRenderedIsolatedFragmentPoints = true;
                });
            });
        } else {
            XY p1 = startPos;
            XY p2 = pos;
            XY minpoint = XY{ixmin(p1.x, p2.x), ixmin(p1.y, p2.y)};
            XY maxpoint = XY{ixmax(p1.x, p2.x), ixmax(p1.y, p2.y)};
            ScanlineMap old = editor->isolatedFragment;
            if (!g_ctrlModifier && !editor->eraserMode) {
                editor->isolatedFragment.clear();
            }
            if (editor->eraserMode) {
                editor->isolatedFragment.removeRect(
                    { minpoint.x, minpoint.y, maxpoint.x - minpoint.x + 1, maxpoint.y - minpoint.y + 1 });
            }
            else {
                editor->isolatedFragment.addRect(
                    { minpoint.x, minpoint.y, maxpoint.x - minpoint.x + 1, maxpoint.y - minpoint.y + 1 });
            }
            editor->commitIsolatedFragmentState(old);
            editor->isolateEnabled = !editor->isolatedFragment.empty();
            editor->shouldUpdateRenderedIsolatedFragmentPoints = true;
        }
        releasePos = lastMousePos;
        if (xyEqual(startPos, lastMousePos)) {
            clickTimer.start();
        }
    }
}

void ToolRectIsolate::renderOnCanvas(MainEditor* editor, int scale)
{
    XY canvasDrawPoint = editor->canvas.currentDrawPoint;
    if (heldDown) {
        XY pointFrom = XY{ ixmin(startPos.x, lastMousePos.x), ixmin(startPos.y, lastMousePos.y) };
        XY pointTo = XY{ ixmax(startPos.x, lastMousePos.x), ixmax(startPos.y, lastMousePos.y) };
        pointFrom = clampPointInsideCanvasIfParam(editor, pointFrom);
        pointTo = clampPointInsideCanvasIfParam(editor, pointTo);
        drawPixelRect(pointFrom, pointTo, canvasDrawPoint, scale);

        g_ttp->addTooltip(Tooltip{
            canvasDrawPoint.x + lastMousePos.x * scale + 25, canvasDrawPoint.y + lastMousePos.y * scale,
            frmt("{}px x {}px", pointTo.x - pointFrom.x + 1, pointTo.y - pointFrom.y + 1),
            {0xff,0xff,0xff,0xff},
            clickTimer.percentElapsedTime(200)
        });
    }
}

void ToolRectIsolate::rightClickPress(MainEditor* editor, XY pos)
{
    openSelectionOptionsContextMenu(editor);
}

void ToolRectIsolate::openSelectionOptionsContextMenu(MainEditor* editor)
{
    g_addPopup(new PopupContextMenu({
        { "Deselect", [editor]() {editor->deselectAndCommitToUndoStack(); } },
        { "Invert selection", [editor]() {editor->invertSelectionAndCommitToUndoStack(); } },
        { "Select layer alpha", [editor]() {editor->layer_selectCurrentAlpha(); } },
        { "Fill area", [editor]() {editor->layer_fillActiveColor(); } },
        { "Clear area", [editor]() {editor->layer_clearSelectedArea(); } },
        { "Copy (layer)", [editor]() {editor->copyLayerToClipboard(editor->getCurrentLayer()); } },
        { "Copy (whole image)", [editor]() {editor->copyImageToClipboard(); } },
    }));
}

XY ToolRectIsolate::clampPointInsideCanvasIfParam(MainEditor* editor, XY point)
{
    return editor->toolProperties["brush.isolate.locktobounds"] == 1 ?
        XY{
            ixmin(ixmax(point.x, 0), editor->canvas.dimensions.x - 1),
            ixmin(ixmax(point.y, 0), editor->canvas.dimensions.y - 1)
    }
    : point;
}



int ToolLassoIsolate::evalPolygonBoundsCheckVertical(XY position, bool up)
{
    struct edge {
        int y, h;
    };

    int x = position.x;
    auto& ys = xToYSelectionMap[x];

    if (ys.empty()) {
        return PolygonEvalNo;
    }

    int minY = ys.front();
    int maxY = ys.back();

    std::vector<edge> edges;
    edges.resize(ys.size());
    int nEdge = -1;
    edge* edgesP = edges.data();

    int ly = 0;
    for (int& y : ys) {
        if (y == ly + 1 && nEdge != -1) {
            edgesP[nEdge].h++;
        }
        else {
            edgesP[++nEdge] = { y,1 };
        }
        ly = y;
    }

    edges.resize(nEdge+1);

    int y = position.y;

    int numIntersect = 0;
    for (auto& e : edges) {
        if (y >= e.y && y <= (e.y + e.h)) {
            return PolygonEvalYes;
        }
        else if ((up && y < e.y) || (!up && y > e.y)) {
            if (e.h > 1) {
                return PolygonEvalMaybe;
            }
            numIntersect++;
        }
    }
    return ((numIntersect % 2) == 1) ? PolygonEvalYes : PolygonEvalNo;
}

int ToolLassoIsolate::evalPolygonBoundsCheckHorizontal(XY position, bool up)
{
    struct edge {
        int x, w;
    };

    int y = position.y;
    auto& xs = yToXSelectionMap[y];

    //these should all be sorted already
    //std::sort(xs.begin(), xs.end());
    int minX = xs.front();
    int maxX = xs.back();

    std::vector<edge> edges;
    edges.resize(xs.size());
    int nEdge = -1;
    edge* edgesP = edges.data();

    int lx = 0;
    for (int& x : xs) {
        if (x == lx + 1 && nEdge != -1) {
            edgesP[nEdge].w++;
        }
        else {
            edgesP[++nEdge] = { x,1 };
        }
        lx = x;
    }
    edges.resize(nEdge+1);

    int x = position.x;
    int numIntersect = 0;
    for (auto& e : edges) {
        if (x >= e.x && x <= (e.x + e.w)) {
            return PolygonEvalYes;
        }
        else if ((up && x < e.x) || (!up && x > e.x)) {
            if (e.w > 1) {
                return PolygonEvalMaybe;
            }
            numIntersect++;
        }
    }
    return ((numIntersect % 2) == 1) ? PolygonEvalYes : PolygonEvalNo;
}

int ToolLassoIsolate::evalPolygonBoundsCheck(XY position)
{
    int results[3] = { 0,0,0 };
    results[evalPolygonBoundsCheckHorizontal(position, true)]++;
    results[evalPolygonBoundsCheckHorizontal(position, false)]++;
    results[evalPolygonBoundsCheckVertical(position, true)]++;
    results[evalPolygonBoundsCheckVertical(position, false)]++;

    return
        results[PolygonEvalYes] > results[PolygonEvalNo] ? PolygonEvalYes
        : results[PolygonEvalNo] > results[PolygonEvalYes] ? PolygonEvalNo
        : PolygonEvalMaybe;
}

void ToolLassoIsolate::clickPress(MainEditor* editor, XY pos)
{
    heldDown = true;
    startPos = lastPoint = pos;
    yToXSelectionMap = {};
    xToYSelectionMap = {};
}

void ToolLassoIsolate::clickDrag(MainEditor* editor, XY from, XY to)
{
    if (heldDown) {
        if (!xyEqual(lastPoint, to) /*&& xyDistance(lastPoint, to) > 1*/) {
            rasterizeLine(lastPoint, to, [this](XY p) {
                if (!xyEqual(lastPoint, p)) {
                    yToXSelectionMap[p.y].push_back(p.x);
                    xToYSelectionMap[p.x].push_back(p.y);
                }
            });
            lastPoint = to;
        }
    }
}

void ToolLassoIsolate::clickRelease(MainEditor* editor, XY pos)
{
    if (heldDown) {
        heldDown = false;
        rasterizeLine(pos, startPos, [this, pos](XY p) {
            if (!xyEqual(pos, p)) {
                yToXSelectionMap[p.y].push_back(p.x);
                xToYSelectionMap[p.x].push_back(p.y);
            }
        });

        std::vector<u64> maybePositions{};
        std::unordered_map<u64, bool> maybePosLookup{};

        for (auto& [x, ys] : xToYSelectionMap) {
            std::sort(ys.begin(), ys.end());
        }

        ScanlineMap sm{};
        for (auto& [y, xs] : yToXSelectionMap) {
            std::sort(xs.begin(), xs.end());
            int minX = xs.front();
            int maxX = xs.back();

            for (int x = minX; x <= maxX; x++) {
                int result = evalPolygonBoundsCheck({ x,y });
                if (result == PolygonEvalYes) {
                    sm.addPoint({ x,y });
                }
                else if (result == PolygonEvalMaybe) {
                    u64 enc = encodeXY({ x,y });
                    maybePositions.push_back(enc);
                    maybePosLookup[enc] = true;
                }
            }
        }

        XY dirs[] = {
            {-1,-1}, {-1, 0}, {-1, 1},
            {0,-1}, {0, 1},
            {1,-1}, {1, 0}, {1, 1},
        };
        for (u64& maybePos : maybePositions) {
            XY p = decodeXY(maybePos);
            int yn[] = {0,0};
            for (XY& d : dirs) {
                XY addedPos = xyAdd(p, d);
                if (!maybePosLookup[encodeXY(addedPos)]) {
                    yn[sm.pointExists(addedPos) ? 1 : 0]++;
                }
            }
            if (yn[1] >= yn[0]) {
                sm.addPoint(p);
            }
        }

        editor->commitIsolatedFragmentState(editor->isolatedFragment);
        if (editor->eraserMode) {
            editor->isolatedFragment.removeOtherMap(sm);
        }
        else {
            if (g_ctrlModifier) {
                editor->isolatedFragment.addOtherMap(sm);
            }
            else {
                editor->isolatedFragment = sm;
            }
        }
        editor->isolateEnabled = !sm.empty();
        editor->shouldUpdateRenderedIsolatedFragmentPoints = true;

        yToXSelectionMap.clear();
        xToYSelectionMap.clear();
    }
}

void ToolLassoIsolate::renderOnCanvas(MainEditor* editor, int scale)
{
    if (heldDown) {
        for (auto& [y, xs] : yToXSelectionMap) {
            for (int& x : xs) {
                drawSelectedPoint(editor, { x,y });
            }
        }
        rasterizeLine(startPos, lastMouseMotionPos, [this, editor](XY p) {
            drawSelectedPoint(editor, p);
        });
    }
    drawSelectedPoint(editor, lastMouseMotionPos);
}

void ToolLassoIsolate::rightClickPress(MainEditor* editor, XY pos)
{
    ToolRectIsolate::openSelectionOptionsContextMenu(editor);
}
