#pragma once
#include "BaseBrush.h"
class Brush1x1ArcY :
    public BaseBrush
{
	std::string getName() override { return TL("vsp.brush.squarepixelarcy"); }
	std::string getIconPath() override { return "brush_px1x1arcy.png"; }
	bool showInSimpleMode() override { return false; }
	void clickPress(MainEditor* editor, XY pos) override;
	void clickDrag(MainEditor* editor, XY from, XY to) override;
	void clickRelease(MainEditor* editor, XY pos) override {}
	void renderOnCanvas(XY canvasDrawPoint, int scale) override {
		SDL_SetRenderDrawColor(g_rd, 0xff, 0xff, 0xff, 0x30);
		drawLocalPoint(canvasDrawPoint, lastMouseMotionPos, scale);
		SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 0x80);
		drawPointOutline(canvasDrawPoint, lastMouseMotionPos, scale);
	}
};

