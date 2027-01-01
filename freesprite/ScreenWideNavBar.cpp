#include "ScreenWideNavBar.h"
#include "FontRenderer.h"
#include "UIButton.h"
#include "multiwindow.h"

ScreenWideNavBar::ScreenWideNavBar(BaseScreen* caller, std::map<SDL_Scancode, NavbarSection> actions, std::vector<SDL_Scancode> order) {
    for (int i = 0; i < order.size(); i++) {
        if (!actions.contains(order[i])) {
            order.erase(order.begin() + i);
            i--;
        }
    }

    wxHeight = 32;
    parent = caller;
    submenuOrder = order;
    keyBinds = actions;

    submenuPanel = new Panel();
    submenuPanel->enabled = false;
    subWidgets.addDrawable(submenuPanel);

    int x = ixmax(42, g_currentWindow->getSafeAreaLeft());
    int xDist = 120;

    //determine the right width
    for (auto& editorSection : submenuOrder) {
        std::string fullSectionName = keyBinds[editorSection].name + frmt("({})", SDL_GetScancodeName(editorSection));
        int w = g_fnt->StatStringDimensions(fullSectionName).x + 10 + (keyBinds[editorSection].icon != NULL ? 30 : 0) + 10;
        xDist = ixmax(xDist, w);
    }

    position = XY{ 0,0 };
    for (auto& editorSection : submenuOrder) {
        UIButton* sectionButton = new UIButton();
        sectionButton->position = { x, 1 };
        sectionButton->text = keyBinds[editorSection].name;
        sectionButton->fill = visualConfigFill("navbar/button/bg");
        sectionButton->colorTextFocused = sectionButton->colorTextUnfocused;
        sectionButton->wxWidth = xDist - 10;
        sectionButton->wxHeight = wxHeight - 1;
        if (keyBinds[editorSection].icon != NULL) {
            sectionButton->icon = keyBinds[editorSection].icon;
        }
        sectionButton->onClickCallback = [this, editorSection](UIButton* btn) {
            this->openSubmenu(editorSection);
        };
        keyBinds[editorSection].button = sectionButton;
        subWidgets.addDrawable(sectionButton);
        x += xDist;
    }
}

void ScreenWideNavBar::render(XY position) {
    wxWidth = g_windowW;

    //fill navbar background
    static VisualConfigFill bgUnfocused = VisualConfigFill("navbar/bg_unfocused");
    static VisualConfigFill bgFocused = VisualConfigFill("navbar/bg_focused");
    static VisualConfigFill bgSectionHint = VisualConfigFill("navbar/sectionhint_bg");
    static VisualConfigFill bgActionHint = VisualConfigFill("navbar/actionhint_bg");

    static VisualConfigColor iconColorModC = VisualConfigColor("general/icon_color_mod");
    static VisualConfigColor sectionHintColorC = VisualConfigColor("navbar/sectionhint");
    static VisualConfigColor actionHintColorC = VisualConfigColor("navbar/actionhint");

    SDL_Color iconColorMod = iconColorModC;;
    SDL_Color sectionHintColor = sectionHintColorC;
    SDL_Color actionHintColor = actionHintColorC;

    SDL_Rect r = SDL_Rect{ 0,0,g_windowW, wxHeight };
    (focused ? bgFocused : bgUnfocused).fill(r);

    SDL_Rect iconRect = { 1,1,32*NSCALE,32*NSCALE };
    SDL_Texture* tex = g_iconVSP32x32->get();
    SDL_SetTextureColorMod(tex, iconColorMod.r, iconColorMod.g, iconColorMod.b);
    SDL_RenderCopy(g_rd, tex, NULL, &iconRect);

    if (focused) {
        if (currentSubmenuOpen == SCANCODE_NONE) {
            for (auto& [scancode, section] : keyBinds) {
                if (section.button != NULL) {
                    XY underButton = xyAdd(section.button->position, { 0, (int)(section.button->wxHeight * XM1PW3P1(focusTimer.percentElapsedTime(200))) });
                    SDL_Rect underButtonRect = { underButton.x, underButton.y, section.button->wxWidth, UISCALED(60) };
                    bgSectionHint.fill(underButtonRect);
                    g_fnt->RenderString(frmt("[{}]", SDL_GetScancodeName(scancode)), underButton.x + 5, underButton.y, 
                        { sectionHintColor.r,sectionHintColor.g,sectionHintColor.b,(u8)(220 * focusTimer.percentElapsedTime(200))}, UISCALED(26));
                }
            }
        }
        else {
            int i = 0;
            for (auto& [subScancode, action] : keyBinds[(SDL_Scancode)currentSubmenuOpen].actions) {
                if (i >= submenuActionsNow.size() || submenuPanel == NULL) {
                    logerr("[ScreenWideNavBar] this should not happen");
                }
                else {
                    UIButton* btn = submenuActionsNow[i];
                    XY buttonEndpoint = xyAdd(xyAdd(submenuPanel->position, btn->position), { (int)(btn->wxWidth - 30 + (30 * XM1PW3P1(submenuOpenTimer.percentElapsedTime(200)))), 0 });
                    SDL_Rect rightOfButtonRect = { buttonEndpoint.x, buttonEndpoint.y, 90, btn->wxHeight };
                    bgActionHint.fill(rightOfButtonRect);
                    g_fnt->RenderString(frmt("[{}]", SDL_GetScancodeName(subScancode)), buttonEndpoint.x + 5, buttonEndpoint.y, 
                        { actionHintColor.r, actionHintColor.g, actionHintColor.b, (u8)(220 * submenuOpenTimer.percentElapsedTime(200)) }, UISCALED(18));
                }
                i++;
            }
        }

        SDL_SetRenderDrawColor(g_rd, 255, 255, 255, 0xa0);
        drawLine(XY{ 0, wxHeight }, XY{ g_windowW, wxHeight }, XM1PW3P1(focusTimer.percentElapsedTime(600)));
    }
    submenuPanel->position.y = (int)(wxHeight * XM1PW3P1(submenuOpenTimer.percentElapsedTime(200)));
    subWidgets.renderAll(position);
}

inline void ScreenWideNavBar::handleInput(SDL_Event evt, XY gPosOffset) {

    DrawableManager::processHoverEventInMultiple({ subWidgets }, evt, position);

    //special case here
    if (evt.type == SDL_KEYDOWN) {
        tryPressHotkey(evt.key.scancode);
    }
    else if (focused && evt.type == SDL_EVENT_WINDOW_FOCUS_LOST && SDL_GetWindowID(g_wd) == evt.window.windowID) {
        parentManager->forceUnfocus();
    }

    DrawableManager::processInputEventInMultiple({ subWidgets }, evt, position);

}

void ScreenWideNavBar::tryPressHotkey(SDL_Scancode k) {
    if (currentSubmenuOpen == SCANCODE_NONE) {
        if (keyBinds.contains(k)) {
            //openSubmenu(k);
            keyBinds[k].button->click();
        }
        else if (k == SDL_SCANCODE_ESCAPE) {
            parentManager->forceUnfocus();
        }
    }
    else {
        if (k == SDL_SCANCODE_ESCAPE) {
            openSubmenu(SCANCODE_NONE);
        }
        else {
            doSubmenuAction(k);
        }
    }
}

void ScreenWideNavBar::openSubmenu(SDL_Scancode which) {
    if (currentSubmenuOpen == which) {
        currentSubmenuOpen = SCANCODE_NONE;
        updateCurrentSubmenu();
        return;
    }
    currentSubmenuOpen = SCANCODE_NONE;
    submenuOpenTimer.start();
    updateCurrentSubmenu();
    if (which != SCANCODE_NONE) {
        currentSubmenuOpen = which;
        updateCurrentSubmenu();
    }
}

void ScreenWideNavBar::doSubmenuAction(SDL_Scancode which) {
    if (currentSubmenuOpen != SCANCODE_NONE && keyBinds[(SDL_Scancode)currentSubmenuOpen].actions.contains(which)) {
        auto& action = keyBinds[(SDL_Scancode)currentSubmenuOpen].actions[which];
        if (action.function != NULL) {
            action.function();
            openSubmenu(SCANCODE_NONE);
            parentManager->forceUnfocus();
        }
    }
}

void ScreenWideNavBar::updateCurrentSubmenu() {
    if (currentSubmenuOpen == SCANCODE_NONE) {
        submenuPanel->subWidgets.freeAllDrawables();
        submenuActionsNow.clear();
        submenuPanel->enabled = false;
    }
    else {
        submenuPanel->enabled = true;
        auto submenuNow = keyBinds[(SDL_Scancode)currentSubmenuOpen];
        submenuActionsNow.clear();
        XY submenuOrigin = { submenuNow.button->position.x, 0 };

        //find the button width
        int buttonW = 30;
        for (auto& [scancode, action] : submenuNow.actions) {
            buttonW = ixmax(g_fnt->StatStringDimensions(action.name, 18).x + 40, buttonW);
        }
        if ((submenuOrigin.x + buttonW) > g_windowW) {
            submenuOrigin.x = g_windowW - buttonW;
        }
        submenuPanel->position = { submenuOrigin.x, 0 };

        //generate the buttons
        int outOfOrderY = submenuNow.order.size() * 30;
        for (auto& [scancode, action] : submenuNow.actions) {
            if (action.function != NULL) {
                UIButton* newBtn = new UIButton(action.name);
                newBtn->wxHeight = 30;
                std::vector<SDL_Scancode> order = submenuNow.order;
                int indexInOrder = (std::find(order.begin(), order.end(), scancode) - order.begin());
                int yPosition = indexInOrder * 30;
                //handle bindings that aren't in the order list
                if (indexInOrder == order.size()) {
                    yPosition = outOfOrderY;
                    outOfOrderY += 30;
                }
                newBtn->position = XY{ 0, order.empty() ? submenuOrigin.y : (int)(yPosition) };
                submenuOrigin.y += newBtn->wxHeight;
                newBtn->wxWidth = buttonW;
                newBtn->fill = visualConfigFill("navbar/action_bg");
                newBtn->onClickCallback = [this, scancode](UIButton*) {
                    this->doSubmenuAction((SDL_Scancode)scancode);
                };
                submenuActionsNow.push_back(newBtn);
                submenuPanel->subWidgets.addDrawable(newBtn);
            }
        }
        submenuPanel->subWidgets.applyScalingToAll(g_config.uiScale);
    }
}
