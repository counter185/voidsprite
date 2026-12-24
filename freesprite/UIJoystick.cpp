#include "UIJoystick.h"
#include "FontRenderer.h"

void UIJoystick::render(XY at)
{
	if (!enabled) {
		return;
	}
	static VisualConfigColor border = VisualConfigColor("maineditor/joystick/border");
	static VisualConfigFill heldFill = VisualConfigFill("maineditor/joystick/active_bg");

	SDL_Rect r = { at.x, at.y, wxWidth, wxHeight };
	XY joystickCenter = { at.x + wxWidth / 2, at.y + wxHeight / 2 };
	XY inputPos = xyAdd(joystickCenter, { (int)(maxPxDistance.x * input.x), (int)(maxPxDistance.y * input.y) });

	SDL_SetRenderDrawColor(g_rd, border.r, border.g, border.b, border.a);
	SDL_RenderDrawRect(g_rd, &r);

	if (holding) {
		int joystickHoldW = UISCALED(60);
		SDL_Rect r2 = { inputPos.x - joystickHoldW/2, inputPos.y - joystickHoldW/2, joystickHoldW, joystickHoldW};

		heldFill.fill(r2);
		SDL_SetRenderDrawColor(g_rd, border.r, border.g, border.b, border.a);
		SDL_RenderDrawRect(g_rd, &r2);
	}

#if _DEBUG
	//g_fnt->RenderString(frmt("{:.02f}:{:.02f}", input.x, input.y), at.x, at.y);
#endif

}

void UIJoystick::handleInput(SDL_Event evt, XY gPosOffset)
{
	
	XY joystickCenter = { wxWidth / 2, wxHeight / 2 };

	switch (evt.type) {
		case SDL_EVENT_MOUSE_BUTTON_DOWN:
			{
				XY mousePos = xySubtract(XY{ (int)(evt.button.x), (int)(evt.button.y) }, gPosOffset);
				if (pointInBox(mousePos, { 0,0,wxWidth, wxHeight })) {
					holding = true;
					XY pixelDiff = xySubtract(mousePos, joystickCenter);
					input = XYd{ pixelDiff.x / (double)maxPxDistance.x, pixelDiff.y / (double)maxPxDistance.y };
					input.x = dclamp(-1, input.x, 1);
					input.y = dclamp(-1, input.y, 1);
				}
			}
			break;
		case SDL_EVENT_MOUSE_MOTION:
			if (holding) {
				XY mousePos = xySubtract(XY{ (int)(evt.motion.x), (int)(evt.motion.y) }, gPosOffset);
				XY pixelDiff = xySubtract(mousePos, joystickCenter);
				input = XYd{ pixelDiff.x / (double)maxPxDistance.x, pixelDiff.y / (double)maxPxDistance.y };
				input.x = dclamp(-1, input.x, 1);
				input.y = dclamp(-1, input.y, 1);
			}
			break;
		case SDL_EVENT_MOUSE_BUTTON_UP:
			holding = false;
			resetToCenter();
			break;
 	}
}
