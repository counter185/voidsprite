#include "Notification.h"
#include "FontRenderer.h"
#include "background_operation.h"
std::vector<Notification> g_notifications;
bool renderingNotifications = false;

void g_calcNotifBounds() {
    int notifW = UISCALED_UP(400);
    int notifH = UISCALED_UP(60);
    int notifHCompact = UISCALED(30);

    int notifY = UISCALED(30);
    int notifOriginX = g_windowW - (notifW + UISCALED(50));
    for (auto it = g_notifications.rbegin(); it != g_notifications.rend(); it++) {
        Notification& notif = *it;

        bool compactNotification = (notif.title.empty() || notif.message.empty()) && notif.icon == NULL;

        //bounds
        int notifX = notifOriginX + 30 * (1.0 - XM1PW3P1(notif.timer.percentElapsedTime(300)));
        notif.boundsRect = { notifX, notifY, notifW, compactNotification ? notifHCompact : notifH };

        SDL_Rect closeBounds = notif.boundsRect;
        closeBounds.w /= 6;
        closeBounds.x += notif.boundsRect.w - closeBounds.w;
        notif.closeBoundsRect = closeBounds;

        notifY += (notif.boundsRect.h + UISCALED(5)) 
            * XM1PW3P1(notif.timer.percentElapsedTime(300)  //start
            * (1.0 - notif.timer.percentElapsedTime(500, notif.duration - 500)));   //end
    }
}

void g_renderNotifications()
{
    g_calcNotifBounds();

    renderingNotifications = true;
    for (auto it = g_notifications.rbegin(); it != g_notifications.rend(); it++) {
        Notification& notif = *it;

        bool compactNotification = (notif.title.empty() || notif.message.empty()) && notif.icon == NULL;

        SDL_Rect r = notif.boundsRect;
        int notifX = r.x;
        int notifY = r.y;

        //background
        static VisualConfigColor bgColorC = VisualConfigColor("notification/bg");
        SDL_Color bgColor = bgColorC;

        SDL_SetRenderDrawColor(g_rd, 
            bgColor.r, 
            bgColor.g, 
            bgColor.b, 
            (u8)(bgColor.a * XM1PW3P1(notif.timer.percentElapsedTime(200) * (1.0 - notif.timer.percentElapsedTime(500, notif.duration - 500)))));
        SDL_RenderFillRect(g_rd, &r);

        //animated border lines
        //gradient
        uint32_t color = sdlcolorToUint32(notif.color);
        XY leftEP = statLineEndpoint(XY{ r.x, r.y }, XY{ r.x, r.y + r.h }, XM1PW3P1(notif.timer.percentElapsedTime(300)) * (1.0 - notif.timer.percentElapsedTime(500, notif.duration - 500)));
        renderGradient({ r.x, r.y, r.w / 4, leftEP.y - r.y }, modAlpha(color, 0x40), modAlpha(color, 0), modAlpha(color, 0x40), modAlpha(color, 0));

        SDL_SetRenderDrawColor(g_rd, notif.color.r, notif.color.g, notif.color.b, 0x80 + (uint8_t)(0x60 * (1.0 - XM1PW3P1(notif.timer.percentElapsedTime(500)))));
        //left line
        drawLine(XY{ r.x, r.y }, leftEP);
        //right line
        drawLine(XY{ r.x + r.w, r.y + r.h }, XY{ r.x + r.w, r.y }, XM1PW3P1(notif.timer.percentElapsedTime(300)) * (1.0 - notif.timer.percentElapsedTime(500, notif.duration - 500)));

        //top line [timer]
        XY topLeft = { notifX, notifY };
        XY topRight = { notifX + r.w, notifY };
        drawLine(topLeft, topRight, 1.0 - notif.timer.percentElapsedTime(notif.duration));

        //close bounds
        if (!notif.ignoreMouseTimeExtend && pointInBox({ g_mouseX, g_mouseY }, notif.boundsRect)) {
            if (pointInBox({ g_mouseX, g_mouseY }, notif.closeBoundsRect)) {
                renderGradient(notif.closeBoundsRect, modAlpha(color, 0x30), modAlpha(color, 0x10), modAlpha(color, 0x30), modAlpha(color, 0x10));
            }

            SDL_SetRenderDrawColor(g_rd, notif.color.r, notif.color.g, notif.color.b, 0xa0);
            XY closeTL = { notif.closeBoundsRect.x, notif.closeBoundsRect.y };
            XY closeBL = { notif.closeBoundsRect.x, notif.closeBoundsRect.y + notif.closeBoundsRect.h };
            drawLine(closeTL, closeBL, 1.0);

            XY centerPoint = { 
                notif.closeBoundsRect.x + notif.closeBoundsRect.w / 2,
                notif.closeBoundsRect.y + notif.closeBoundsRect.h / 2
            };
            int closeIconSize = UISCALED(10);
            drawLine(xyAdd(centerPoint, {-closeIconSize,-closeIconSize }), xyAdd(centerPoint, { closeIconSize,closeIconSize }), 1.0);
            drawLine(xyAdd(centerPoint, { closeIconSize,-closeIconSize }), xyAdd(centerPoint, { -closeIconSize,closeIconSize }), 1.0);
        }

        //icon
        int textX = notifX + 10;
        if (notif.icon != NULL && notif.icon->get(g_rd) != NULL) {
            int iconW = 50 * NSCALE;
            SDL_Texture* iconTex = notif.icon->get(g_rd);
            SDL_Rect iconRect = { notifX + 5, notifY + 5, iconW, iconW };
            SDL_SetTextureAlphaMod(iconTex, (uint8_t)(0xff * XM1PW3P1(notif.timer.percentElapsedTime(200, 200)) * (1.0 - notif.timer.percentElapsedTime(500, notif.duration - 500))));
            SDL_RenderCopy(g_rd, iconTex, NULL, &iconRect);
            SDL_SetTextureAlphaMod(iconTex, 0xff);
            textX += iconW;
        }

        //text
        static VisualConfigColor colorNotifTitleC = VisualConfigColor("notification/text_title");
        static VisualConfigColor colorNotifMsgC = VisualConfigColor("notification/text_msg");
        SDL_Color colorNotifTitle = colorNotifTitleC;
        SDL_Color colorNotifMsg = colorNotifMsgC;

        colorNotifTitle.a = (u8)(colorNotifTitle.a
            * XM1PW3P1(notif.timer.percentElapsedTime(200, 100))
            * (1.0 - notif.timer.percentElapsedTime(500, notif.duration - 500)));
        colorNotifMsg.a = (u8)(colorNotifMsg.a
            * XM1PW3P1(notif.timer.percentElapsedTime(200, 150))
            * (1.0 - notif.timer.percentElapsedTime(500, notif.duration - 500)));

        int notifTextMidpoint = notifY + (compactNotification ? 3 : 15);
        int fontSize = UISCALED(compactNotification ? 16 : 18);
        g_fnt->RenderString(notif.title, 
            textX, 
            notif.message != "" ? notifY + UISCALED(5) : notifTextMidpoint, 
            colorNotifTitle, 
            fontSize);
        g_fnt->RenderString(notif.message, 
            textX, 
            notif.title != "" ? notifY + UISCALED(30) : notifTextMidpoint, 
            colorNotifMsg,
            fontSize - 2);

        //pulse outline
        if (g_config.vfxEnabled) {
            double timer800ms = notif.timer.percentElapsedTime(800);
            SDL_SetRenderDrawColor(g_rd, notif.color.r, notif.color.g, notif.color.b, (u8)(0x80 * (1.0 - XM1PW3P1(timer800ms))));
            SDL_Rect rg = offsetRect(r, 1 + UISCALED(20) * XM1PW3P1(timer800ms));
            SDL_RenderDrawRect(g_rd, &rg);

            for (int x = 1; x < 6; x++) {
                XY vline1Origin = { r.x - (int)(40 * x * XM1PW3P1(timer800ms)), r.y };
                drawLine(vline1Origin, xyAdd(vline1Origin, { 0,r.h }), 1.0);
            }
        }
    }
    renderingNotifications = false;
}

void g_addNotification(Notification a) {
    if (!renderingNotifications) {
        g_notifications.push_back(a);
        loginfo(frmt("New notification:\n  {} | {}", a.title, a.message));
    }
    else {
        logerr("Failed to post notification (currently rendering notifications)");
    }
}
void g_addNotificationFromThread(Notification a) {
    g_startNewMainThreadOperation([a]() {
        g_addNotification(a);
    });
}
void g_tickNotifications() {
    g_fullFramerateThisFrame |= !g_notifications.empty();
    for (int x = 0; x < g_notifications.size(); x++) {
        Notification& notif = g_notifications[x];

        //extend time if hovered
        if (!notif.ignoreMouseTimeExtend && pointInBox({ g_mouseX, g_mouseY }, notif.boundsRect)) {
            notif.timer.setElapsedTime(500);
        }

        //remove if expired
        if (notif.isExpired()) {
            g_notifications.erase(g_notifications.begin() + x);
            x--;
        }
    }
}

bool g_takeInputNotifications(SDL_Event evt)
{
    evt = convertTouchToMouseEvent(evt);
    if (evt.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        for (int x = 0; x < g_notifications.size(); x++) {
            Notification& notif = g_notifications[x];
            if (pointInBox({ (int)evt.button.x, (int)evt.button.y }, notif.boundsRect)) {
                if (!notif.ignoreMouseTimeExtend && pointInBox({ (int)evt.button.x, (int)evt.button.y }, notif.closeBoundsRect)) {
                    g_newVFX(VFX_BUTTONPULSE, 1000, sdlcolorToUint32(notif.color), notif.closeBoundsRect);
                    notif.timer.setElapsedTime(notif.duration - 500);
                    notif.ignoreMouseTimeExtend = true;
                }
                return true;
            }
        }
    }
    return false;
}

bool g_anyNotifications()
{
    return !g_notifications.empty();
}
