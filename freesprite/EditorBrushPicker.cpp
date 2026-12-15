#include "EditorBrushPicker.h"
#include "brush/BaseBrush.h"
#include "maineditor.h"
#include "UILabel.h"
#include "PopupContextMenu.h"

EditorBrushPicker::EditorBrushPicker(MainEditor* caller) {
    this->caller = caller;

    setupDraggable();
    setupCollapsible();
    addTitleText(TL("vsp.maineditor.panel.brushpicker.title"));

    int sc = g_config.compactEditor ? 2 : 1;

    wxWidth = 260 *sc;
    wxHeight = 210 * sc;

    patternPanelBtn = new UIButton();
    
    patternPanelBtn->text = ">";
    patternPanelBtn->wxWidth = 40 * sc;
    patternPanelBtn->wxHeight = 24 * sc;
    patternPanelBtn->position = { wxWidth - patternPanelBtn->wxWidth - 10, 10 };
    patternPanelBtn->tooltip = "Open pattern menu";
    patternPanelBtn->icon = g_patterns[0]->cachedIcon;
    patternPanelBtn->setCallbackListener(EVENT_BRUSHPICKER_TOGGLE_PATTERN_MENU, this);
    wxsTarget().addDrawable(patternPanelBtn);

    editorReplaceBtn = new UIButton();
    editorReplaceBtn->text = "R";
    editorReplaceBtn->wxWidth = 24 * sc;
    editorReplaceBtn->wxHeight = 24 * sc;
    editorReplaceBtn->position = { wxWidth - 20 - editorReplaceBtn->wxWidth - patternPanelBtn->wxWidth, 10 };
    editorReplaceBtn->tooltip = "Replace mode\nPixels will only be drawn on opaque areas";
    editorReplaceBtn->setCallbackListener(EVENT_MAINEDITOR_TOGGLEREPLACE, this);
    wxsTarget().addDrawable(editorReplaceBtn);

    patternMenuPanel = new PanelUserInteractable();
    patternMenuPanel->addTitleText("PATTERNS");
    patternMenuPanel->enabled = false;
    patternMenuPanel->sizeToContent = true;
    patternMenuPanel->position = { wxWidth + 30, 0 };
    wxsTarget().addDrawable(patternMenuPanel);

    editorInvPatternBtn = new UIButton();
    editorInvPatternBtn->position = { 160*sc, 5 };
    editorInvPatternBtn->text = "I";
    editorInvPatternBtn->wxWidth = 24 * sc;
    editorInvPatternBtn->wxHeight = 24 * sc;
    editorInvPatternBtn->tooltip = "Invert pattern\nThe pattern will be inverted.";
    editorInvPatternBtn->setCallbackListener(EVENT_MAINEDITOR_TOGGLEINVERTPATTERN, this);
    patternMenuPanel->subWidgets.addDrawable(editorInvPatternBtn);

    editorAdditivePatternBtn = new UIButton();
    editorAdditivePatternBtn->position = { 130*sc, 5 };
    editorAdditivePatternBtn->text = "+";
    editorAdditivePatternBtn->wxWidth = 24 * sc;
    editorAdditivePatternBtn->wxHeight = 24 * sc;
    editorAdditivePatternBtn->tooltip = "Additive pattern stacking\nPatterns stacked with Shift+Mouse Left will work additively instead of subtractively.";
    editorAdditivePatternBtn->onClickCallback = [this, caller](...) {
        caller->ssne.patternAdditiveMode = !caller->ssne.patternAdditiveMode;
        editorAdditivePatternBtn->fill = caller->ssne.patternAdditiveMode ? visualConfigFill("maineditor/brushpicker/option_active_bg") : visualConfigFill("maineditor/brushpicker/option_bg");
    };
    patternMenuPanel->subWidgets.addDrawable(editorAdditivePatternBtn);

    patternMenu = new ScrollingPanel();
    patternMenu->scrollHorizontally = false;
    patternMenu->scrollVertically = true;
    patternMenu->wxWidth = 30 * 6 * sc + 20;
    patternMenu->wxHeight = 130 * sc;
    patternMenu->position = { 0,35 };
    //patternMenu->bgColor = Fill::Solid(0x80000000);
    patternMenuPanel->subWidgets.addDrawable(patternMenu);


    //create brush buttons
    XY origin = { 5,40 * sc };

    ScrollingPanel* brushPanel = new ScrollingPanel();
    brushPanel->scrollHorizontally = false;
    brushPanel->scrollVertically = true;
    brushPanel->position = origin;
    brushPanel->wxWidth = wxWidth - 10;
    brushPanel->wxHeight = wxHeight - origin.y - 5;
    brushPanel->bgColor = Fill::None();
    wxsTarget().addDrawable(brushPanel);

    origin = { 0,0 };

    XY current = origin;
    XY currentSection = { 0,0 };
    int horizontalToolsPerSection = 4;

    int numBrushes = 0;
    std::map<u16, std::vector<std::pair<int, BaseBrush*>>> sectionMap;
    for (int x = 0; x < g_brushes.size(); x++) {
        BaseBrush* brush = g_brushes[x];
        if (!brush->showInSimpleMode() && g_config.simpleMode) {
            continue;
        }
        XY sec = brush->getSection();
        u16 sectionCode = (sec.x << 8) + sec.y;
        sectionMap[sectionCode].push_back({ numBrushes++, brush });
    }
    brushButtons.clear();

    int i = 0;
    int buttonXSpace = 30 * sc;
    for (auto& section : sectionMap) {
        for (auto& [toolIndex, brush] : section.second) {

            UIButton* newBtn = new UIButton();
            XY nextSection = brush->getSection();
            if (!xyEqual(currentSection, nextSection)) {
                if (currentSection.x != nextSection.x) {
                    current.y = origin.y;
                    current.x = (buttonXSpace * horizontalToolsPerSection + 10) * nextSection.x + origin.x;
                }
                else {
                    current.x = (buttonXSpace * horizontalToolsPerSection + 10) * currentSection.x + origin.x;
                    current.y += 38 * sc;
                }
                currentSection = brush->getSection();
                i = 0;
            }
            if (i++ >= horizontalToolsPerSection) {
                current.x = (buttonXSpace * horizontalToolsPerSection + 10) * currentSection.x + origin.x;
                current.y += 30 * sc;
                i = 0;
            }

            static VisualConfigColor toolBorder = VisualConfigColor("maineditor/brushpicker/tool_border");
            static VisualConfigColor toolAltBorder = VisualConfigColor("maineditor/brushpicker/tool_withrightclick_border");

            newBtn->position = current;
            current.x += buttonXSpace;
            newBtn->icon = brush->cachedIcon;
            newBtn->tooltip = brush->getName() + (brush->getTooltip() != "" ? ("\n" + brush->getTooltip()) : "");
            //newBtn->text = brush->getName();
            newBtn->wxWidth = 26 * sc;
            newBtn->wxHeight = 26 * sc;
            newBtn->colorBorder = brush->overrideRightClick() ? toolAltBorder.c : toolBorder.c;
            newBtn->onClickCallback = [this, brush](UIButton* b) {
                this->caller->setActiveBrush(brush);
                updateActiveBrushButton(brush);
            };
            brushButtons.push_back({ brush, newBtn });
            brushPanel->subWidgets.addDrawable(newBtn);
        }
    }
    updateActiveBrushButton(caller->currentBrush);

    //create pattern buttons
    int px = 5;
    int py = 0;
    i = 0;
    int patternButtonWSpace = 26 * sc;
    for (Pattern*& pattern : g_patterns) {
        UIButton* newBtn = new UIButton();
        if (px + patternButtonWSpace > patternMenu->wxWidth) {
            py += patternButtonWSpace;
            px = 5;
        }
        newBtn->position = XY{ px, py };
        px += patternButtonWSpace;
        newBtn->icon = pattern->cachedIcon;
        newBtn->tooltip = pattern->getName();
        //newBtn->text = brush->getName();
        newBtn->wxWidth = 24*sc;
        newBtn->wxHeight = 24*sc;
        newBtn->onClickCallback = [this, pattern](...) {
            if (g_shiftModifier) {
                this->caller->togglePatternInPatternStack(pattern);
            }
            else {
                this->caller->setActiveSinglePattern(pattern);
            }
            patternMenu->subWidgets.forceUnfocus();
            updateActivePatternButton();
        };
        newBtn->onRightClickCallback = [this, pattern](...) {
            PopupContextMenu* ctx = new PopupContextMenu({
                {"Add/remove from pattern stack",[this, pattern]() {this->caller->togglePatternInPatternStack(pattern); }}
            });
            g_addPopup(ctx);
        };
        patternButtons.push_back(newBtn);
        patternMenu->subWidgets.addDrawable(newBtn);
    }
}

void EditorBrushPicker::render(XY position)
{
    patternMenuPanel->position = xyAdd({ wxWidth, 0 }, XY{ (int)(30 * XM1PW3P1(patternMenuTimer.percentElapsedTime(200))) , 0 });

    PanelUserInteractable::render(position);
}

void EditorBrushPicker::eventButtonPressed(int evt_id)
{
    static VisualConfigFill optionBtn = VisualConfigFill("maineditor/brushpicker/option_bg");
    static VisualConfigFill optionActiveBtn = VisualConfigFill("maineditor/brushpicker/option_active_bg");

    if (evt_id == EVENT_BRUSHPICKER_TOGGLE_PATTERN_MENU) {
        patternMenuPanel->enabled = !patternMenuPanel->enabled;
        patternMenuTimer.start();
        patternPanelBtn->text = patternMenuPanel->enabled ? "<" : ">";
    }
    else if (evt_id == EVENT_MAINEDITOR_TOGGLEREPLACE) {
        caller->replaceAlphaMode = !caller->replaceAlphaMode;
        editorReplaceBtn->fill = caller->replaceAlphaMode ? optionActiveBtn.f : optionBtn.f;
    }
    else if (evt_id == EVENT_MAINEDITOR_TOGGLEINVERTPATTERN) {
        caller->invertPattern = !caller->invertPattern;
        editorInvPatternBtn->fill = caller->invertPattern ? optionActiveBtn.f : optionBtn.f;
    }
}


void EditorBrushPicker::updateActiveBrushButton(BaseBrush* id)
{
    static VisualConfigFill fillBrushBtn = VisualConfigFill("maineditor/brushpicker/tool_bg");
    static VisualConfigFill fillBrushSelectedBtn = VisualConfigFill("maineditor/brushpicker/tool_selected_bg");
    static VisualConfigFill fillBrushAltBtn = VisualConfigFill("maineditor/brushpicker/tool_withrightclick_bg");
    static VisualConfigFill fillBrushSelectedAltBtn = VisualConfigFill("maineditor/brushpicker/tool_selected_withrightclick_bg");

    for (auto& [brush, btn] : brushButtons) {
        bool hasRightClickAction = brush->overrideRightClick();
        btn->fill = hasRightClickAction ? fillBrushAltBtn.f : fillBrushBtn.f;

        if (id == brush) {
            btn->fill = brush->overrideRightClick() ? fillBrushSelectedAltBtn.f : fillBrushSelectedBtn.f;
        }
    }
}

void EditorBrushPicker::updateActivePatternButton()
{
    static VisualConfigFill fillPatternBtn = VisualConfigFill("maineditor/brushpicker/pattern_bg");
    static VisualConfigFill fillPatternActiveBtn = VisualConfigFill("maineditor/brushpicker/pattern_active_bg");

    for (int x = 0; x < patternButtons.size(); x++) {
        patternButtons[x]->fill = caller->isPatternActive(g_patterns[x]) ? fillPatternActiveBtn.f : fillPatternBtn.f;
    }
    patternPanelBtn->icon = caller->activePatterns.front()->cachedIcon;
}
