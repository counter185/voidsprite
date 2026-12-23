#include "UITextField.h"
#include "FontRenderer.h"
#include "EventCallbackListener.h"
#include "TooltipsLayer.h"
#include "Notification.h"
#include "PopupContextMenu.h"
#include "UIColorPicker.h"
#include "multiwindow.h"

void UITextField::render(XY pos)
{
    if (!enabled) {
        return;
    }
    renderTextField(pos);
#if VSP_PLATFORM == VSP_PLATFORM_ANDROID
    if ((!SDL_IsDeXMode()|| g_debugConfig.debugAlwaysMobileUITextField) && focused) {
        renderOnScreenTextField();
    }
#elif _DEBUG
    if (focused && g_debugConfig.debugAlwaysMobileUITextField) {
        renderOnScreenTextField();
    }
#endif
}

void UITextField::handleInput(SDL_Event evt, XY gPosOffset)
{
    if (!enabled) {
        return;
    }
    if (evt.type == SDL_KEYDOWN) {
        switch (evt.key.scancode) {
            case SDL_SCANCODE_TAB:
                break;
            case SDL_SCANCODE_MENU:
                openActionsMenu();
                break;
            case SDL_SCANCODE_RETURN:
                if (isNumericField && numericFieldCurrentOperation != '\0') {
                    runNumericOperation();
                } else if (multiline) {
                    inputChar('\n');
                } else {
                    if (onTextChangedConfirmCallback != NULL) {
                        onTextChangedConfirmCallback(this, text);
                    }
                    else if (callback != NULL) {
                        callback->eventTextInputConfirm(callback_id, text);
                    }
                }
                break;
            case SDL_SCANCODE_BACKSPACE:
                if (isNumericField && numericFieldCurrentOperation != '\0') {
                    if (numericFieldOperationBuffer.empty()) {
                        numericFieldCurrentOperation = '\0';
                    } else {
                        numericFieldOperationBuffer.pop_back();
                    }
                }
                else if (!text.empty()) {
                    if (g_ctrlModifier) {
                        auto lastSpacePos = text.find_last_of(' ');
                        if (lastSpacePos == std::string::npos) {
                            lastSpacePos = 0;
                        }
                        text = text.substr(0, lastSpacePos);
                    }
                    else {
                        removeLastUTF8Char();
                    }

                    if (onTextChangedCallback != NULL) {
                        onTextChangedCallback(this, text);
                    }
                    else if (callback != NULL) {
                        callback->eventTextInput(callback_id, text);
                    }
                }
                break;
            case SDL_SCANCODE_DELETE:
                clearText();
                break;
            case SDL_SCANCODE_C:
                if (g_ctrlModifier) {
                    copyToClipboard();
                }
                break;
            case SDL_SCANCODE_V:
                if (g_ctrlModifier) {
                    if (replaceOnCtrlV) {
                        replaceFromClipboard();
                    }
                    else {
                        pasteFromClipboard();
                    }
                }
                break;
        }
    }
    else if (evt.type == SDL_TEXTINPUT) {
        bool textAdded = false;
        char* nextc = (char*)evt.text.text;
        while (*nextc != '\0') {
            char c = *nextc;
            textAdded |= inputChar(c);
            nextc++;
        }
        if (textAdded) {
            if (onTextChangedCallback != NULL) {
                onTextChangedCallback(this, text);
            }
            else if (callback != NULL) {
                callback->eventTextInput(callback_id, text);
            }
        }
    }
    else if (evt.type == SDL_EVENT_TEXT_EDITING_CANDIDATES) {
        if (imeCandidates.size() == 0) {
            imeCandidatesTimer.start();
        }
        imeCandidates.clear();
        for (int x = 0; x < evt.edit_candidates.num_candidates; x++) {
            imeCandidates.push_back(evt.edit_candidates.candidates[x]);
        }
        imeCandidateIndex = evt.edit_candidates.selected_candidate;
    }
    else if (evt.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
        if (evt.button.button == SDL_BUTTON_RIGHT) {
            openActionsMenu();
        }
    }
}

void UITextField::openActionsMenu()
{
    g_openContextMenu({
        { TL("vsp.cmn.copy"), [this]() { copyToClipboard(); } },
        { TL("vsp.cmn.paste"), [this]() { pasteFromClipboard(); } },
        { "Paste (replace)", [this]() { replaceFromClipboard(); }},
        { TL("vsp.cmn.erase"), [this]() { clearText(); } },
    });
}

void UITextField::clearText()
{
    text = "";
    if (onTextChangedCallback != NULL) {
        onTextChangedCallback(this, text);
    }
    else if (callback != NULL) {
        callback->eventTextInput(callback_id, text);
    }
}

void UITextField::removeLastUTF8Char()
{
    if (!text.empty()) {
        char lastChar = text.back();
        text.pop_back();
        
        if (((lastChar >> 6) & 0b11) == 0b10) {
            int charsDeleted = 0;
            while (!text.empty() && ++charsDeleted < 6) {
                lastChar = text.back();
                if (((lastChar >> 6) & 0b11) == 0b10) {
                    text.pop_back();
                }
                else if (
                    ((lastChar >> 5) & 0b111) == 0b110
                    || ((lastChar >> 4) & 0b1111) == 0b1110
                    || ((lastChar >> 3) & 0b11111) == 0b11110
                    || ((lastChar >> 2) & 0b111111) == 0b111110
                    || ((lastChar >> 1) & 0b1111111) == 0b1111110) 
                {
                    text.pop_back();
                    break;
                }
                else {
                    logwarn("weird utf8 sequence");
                    break;
                }
            }
        }
    }
}

bool UITextField::inputChar(char c) {
    if (isNumericField) {
        if (text.empty() && c == '-' && numericAllowNegative) {
            text += c;
            return true;
        } 
        else if (numericOperations.contains(c)) {
            numericFieldOperationTimer.start();
            numericFieldCurrentOperation = c;
        }
        else if ((c >= '0' && c <= '9') || numericFieldCurrentOperation == 'x') {
            if (numericFieldCurrentOperation != '\0') {
                numericFieldOperationBuffer += c;
            } else {
                text += c;
                return true;
            }
        }
    } else {
        text += c;
        return true;
    }
    return false;
}

void UITextField::renderTextFieldText(XY at)
{
    XY textEP = g_fnt->RenderString(text + ((focused && numericFieldCurrentOperation == '\0') ? "_" : ""),
        at.x + 2, at.y + 2,
        SDL_Color{ textColor.r,textColor.g,textColor.b,(u8)(focused ? 0xff : 0xa0) }, fontsize);

    if (numericFieldCurrentOperation != '\0') {
        textEP.x += 10;
        double separatorAnimTimer = XM1PW3P1(numericFieldOperationTimer.percentElapsedTime(400));
        SDL_SetRenderDrawColor(g_rd, textColor.r, textColor.g, textColor.b, 255);
        drawLine({ textEP.x + 2, at.y }, { textEP.x + 2, at.y + wxHeight }, separatorAnimTimer);

        textEP.x += 10;

        textEP = g_fnt->RenderString(frmt("{} ", numericFieldCurrentOperation), textEP.x, textEP.y);
        g_fnt->RenderString(frmt("{}_", numericFieldOperationBuffer), textEP.x, textEP.y, { textColor.r,textColor.g,textColor.b, 0xa0 }, UISCALED(18));
    }
}

void UITextField::renderTextField(XY at)
{
    SDL_Rect drawrect = { at.x, at.y, wxWidth, wxHeight };
    bgFill.fill(drawrect);
    SDL_SetRenderDrawColor(g_rd, borderColor.r, borderColor.g, borderColor.b, borderColor.a);
    SDL_RenderDrawRect(g_rd, &drawrect);

    if (focused) {
        static VisualConfigColor focusHighlight = VisualConfigColor("ui/textfield/focushighlight");

        double lineAnimPercent = XM1PW3P1(focusTimer.percentElapsedTime(500));
        SDL_SetRenderDrawColor(g_rd, focusHighlight.r, focusHighlight.g, focusHighlight.b, focusHighlight.a);
        drawLine(XY{ drawrect.x, drawrect.y }, XY{ drawrect.x + drawrect.w, drawrect.y }, lineAnimPercent);
        drawLine(XY{ drawrect.x, drawrect.y }, XY{ drawrect.x, drawrect.y + drawrect.h }, lineAnimPercent);
        drawLine(XY{ drawrect.x + drawrect.w, drawrect.y + drawrect.h }, XY{ drawrect.x, drawrect.y + drawrect.h }, lineAnimPercent);
        drawLine(XY{ drawrect.x + drawrect.w, drawrect.y + drawrect.h }, XY{ drawrect.x + drawrect.w, drawrect.y }, lineAnimPercent);


        SDL_SetTextInputArea(g_wd, &drawrect, 0);

        if (imeCandidates.size() > 0) {
            XY imeCandsOrigin = xyAdd(at, { 0, wxHeight });
            for (int i = 0; i < imeCandidates.size(); i++) {
                g_ttp->addTooltip(Tooltip{ imeCandsOrigin, imeCandidates[i], i == imeCandidateIndex ? SDL_Color{0,255,0,255} : SDL_Color{ 255,255,255,255 }, XM1PW3P1(imeCandidatesTimer.percentElapsedTime(400)) });
                imeCandsOrigin.y += 30;
            }

        }
    }

    if (hovered) {
        static VisualConfigFill hoverHighlight = VisualConfigFill("ui/textfield/hover_highlight");
        static VisualConfigColor hoverHighlightBorder = VisualConfigColor("ui/textfield/hover_highlight_border");

        hoverHighlight.fill(drawrect);
        SDL_SetRenderDrawColor(g_rd, hoverHighlightBorder.r, hoverHighlightBorder.g, hoverHighlightBorder.b, hoverHighlightBorder.a);
        SDL_RenderDrawRect(g_rd, &drawrect);

        if (!tooltip.empty() && hoverTimer.percentElapsedTime(1000) == 1.0f) {
            g_ttp->addTooltip(Tooltip{ xyAdd(at, {0, wxHeight}), tooltip, {255,255,255,255}, hoverTimer.percentElapsedTime(300, 1000) });
        }
    }

    if (text.empty() && !placeholderText.empty()) {
        g_fnt->RenderString(placeholderText, at.x + 2, at.y + 2, SDL_Color{ textColor.r,textColor.g,textColor.b,(u8)(textColor.a / 4) }, fontsize);
    }
#if _DEBUG
    if (g_debugConfig.debugShowTextFieldUTF8) {
        XY ep = xyAdd(at, { 0, 25 });
        for (char& c : text) {
            ep = g_fnt->RenderString(frmt("{:02X} ", c), ep.x, ep.y, { 255,255,255,80 }, 12);
        }
    }
#endif

    renderTextFieldText(at);
}

void UITextField::renderOnScreenTextField()
{
    XY onScreenPos = { g_windowW / 2, g_windowH / 6 };
    onScreenPos.x -= wxWidth / 2;
    onScreenPos.y -= wxHeight / 2;

    double focusTime = focusTimer.percentElapsedTime(600);
    //g_pushClip({ 0,0,g_windowW, g_windowH });
    g_currentWindow->overlayRenderQueue.enqueue([this, focusTime, onScreenPos]() {
        SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 0xd0 * focusTime);
        SDL_RenderFillRect(g_rd, (SDL_Rect*)NULL);

        renderTextField(onScreenPos);
    });
    //g_popClip();
}

void UITextField::copyToClipboard()
{
    g_copyStringToClipboard(text);
}

void UITextField::pasteFromClipboard()
{
    if (char* clip = SDL_GetClipboardText()) {
        std::string t = clip;
        for (char& c : t) {
            inputChar(c);
        }
        //clean this shit up
        if (onTextChangedCallback != NULL) {
            onTextChangedCallback(this, text);
        }
        else if (callback != NULL) {
            callback->eventTextInput(callback_id, text);
        }
        SDL_free(clip);
    }
    else {
        g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.cmn.error.clipboardtextpaste")));
    }
}

void UITextField::replaceFromClipboard()
{
    clearText();
    pasteFromClipboard();
}

bool UIColorTextField::isValidOrPartialColor()
{
    for (int x = 0; x < text.size(); x++) {
        char c = tolower(text[x]);
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c == '#' && x == 0))) {
            return false;
        }
    }
    return true;
}

void UIColorTextField::copyParenthCommaSeparatedRGB() {
    if (linkedToColorPicker != NULL) {
        SDL_Color col = uint32ToSDLColor(linkedToColorPicker->colorNowU32);
        g_copyStringToClipboard(frmt("({:.03f}, {:.03f}, {:.03f})", col.r/255.0f, col.g/255.0f, col.b/255.0f));
    }
}

void UIColorTextField::copyParenthCommaSeparatedRGBA() {
    if (linkedToColorPicker != NULL) {
        SDL_Color col = uint32ToSDLColor(linkedToColorPicker->colorNowU32);
        g_copyStringToClipboard(frmt("({:.03f}, {:.03f}, {:.03f}, 1.0)", col.r/255.0f, col.g/255.0f, col.b/255.0f));
    }
}

void UIColorTextField::copyParenthCommaSeparatedRGB24() {
    if (linkedToColorPicker != NULL) {
        SDL_Color col = uint32ToSDLColor(linkedToColorPicker->colorNowU32);
        g_copyStringToClipboard(frmt("({}, {}, {})", col.r, col.g, col.b));
    }
}

void UIColorTextField::copyUnityEngineColor() {
    if (linkedToColorPicker != NULL) {
        SDL_Color col = uint32ToSDLColor(linkedToColorPicker->colorNowU32);
        g_copyStringToClipboard(frmt("new Color({:.03f}f,{:.03f}f,{:.03f}f,1.0f)", col.r/255.0f, col.g/255.0f, col.b/255.0f));
    }
}

void UIColorTextField::copyUnityTMP()
{
    if (linkedToColorPicker != NULL) {
        u32 col = linkedToColorPicker->colorNowU32 & 0xFFFFFF;
        g_copyStringToClipboard(frmt("<#{:06X}>", col));
    }
}

void UIColorTextField::copyCSSRGB()
{
    if (linkedToColorPicker != NULL) {
        SDL_Color col = uint32ToSDLColor(linkedToColorPicker->colorNowU32);
        g_copyStringToClipboard(frmt("rgb({} {} {})", col.r, col.g, col.b));
    }
}

void UIColorTextField::copyCSSHSL()
{
    if (linkedToColorPicker != NULL) {
        auto hsl = g_colorModels["HSL"]->fromRGB(linkedToColorPicker->colorNowU32);
        g_copyStringToClipboard(frmt("hsl({:.1f} {:.1f}% {:.1f}%)", hsl["H"], hsl["S"]*100, hsl["L"]*100));
    }
}

void UIColorTextField::renderTextFieldText(XY at)
{
    if (!isValidOrPartialColor() || text.empty()) {
        UITextField::renderTextFieldText(at);
    }
    else {

        static VisualConfigColor colorR = VisualConfigColor("maineditor/colorpicker/color_red");
        static VisualConfigColor colorG = VisualConfigColor("maineditor/colorpicker/color_green");
        static VisualConfigColor colorB = VisualConfigColor("maineditor/colorpicker/color_blue");

        int textPtr = 0;
        XY origin = xyAdd(at, { 2,2 });
        if (text[0] == '#') {
            origin = g_fnt->RenderString("#", origin.x, origin.y, SDL_Color{ 0x80,0x80,0x80,255 }, fontsize);
            textPtr++;
        }
        origin = g_fnt->RenderString(text.substr(textPtr, ixmin(2, text.size() - textPtr)), origin.x, origin.y, colorR, fontsize);
        textPtr += 2;
        if (textPtr < text.size()) {
            origin = g_fnt->RenderString(text.substr(textPtr, ixmin(2, text.size() - textPtr)), origin.x, origin.y, colorG, fontsize);
            textPtr += 2;
        }
        if (textPtr < text.size()) {
            origin = g_fnt->RenderString(text.substr(textPtr, ixmin(2, text.size() - textPtr)), origin.x, origin.y, colorB, fontsize);
            textPtr += 2;
        }
        if (textPtr < text.size()) {
            origin = g_fnt->RenderString(text.substr(textPtr), origin.x, origin.y, { 255,255,255,255 }, fontsize);
        }
        if (focused) {
            g_fnt->RenderString("_", origin.x, origin.y, { 255,255,255,255 }, fontsize);

        }
    }
}

void UIColorTextField::openActionsMenu()
{
    if (linkedToColorPicker == NULL) {
        UITextField::openActionsMenu();
    }
    else {
        g_openContextMenu({
            { TL("vsp.cmn.copy"), [this]() { copyToClipboard(); } },
            { "Copy as (r,g,b) [0-1 range]", [this]() { copyParenthCommaSeparatedRGB(); }},
            { "Copy as (r,g,b) [0-255 range]", [this]() { copyParenthCommaSeparatedRGB24(); }},
            { "Copy as (r,g,b,1) [0-1 range]", [this]() { copyParenthCommaSeparatedRGBA(); }},
            { "Copy as TextMeshPro tag", [this]() { copyUnityTMP(); }},
            { "Copy as CSS rgb()", [this]() { copyCSSRGB(); }},
            { "Copy as CSS hsl()", [this]() { copyCSSHSL(); }},
            { "Copy as C# UnityEngine.Color", [this]() { copyUnityEngineColor(); }},
            { TL("vsp.cmn.paste"), [this]() { pasteFromClipboard(); } },
            { "Paste (replace)", [this]() { replaceFromClipboard(); }},
            { TL("vsp.cmn.erase"), [this]() { clearText(); } },
        });
    }
}

void UITextField::runNumericOperation() {
    if (isNumericField && numericFieldCurrentOperation != '\0') {
        try {
            int v1 = std::atoi(text.c_str());
            int v2 = std::atoi(numericFieldOperationBuffer.c_str());
            if (numericOperations.contains(numericFieldCurrentOperation)) {
                int result = numericOperations[numericFieldCurrentOperation](v1, numericFieldOperationBuffer);
                if (!numericAllowNegative) {
                    result = ixmax(0,result);
                }
                setText(std::to_string(result));
            } else {
                logerr(frmt("invalid operation: {}", numericFieldCurrentOperation)); 
            }
        }
        catch (std::exception&) {
            g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Invalid input"));
        }
        numericFieldCurrentOperation = '\0';
        numericFieldOperationBuffer = "";
    }
}