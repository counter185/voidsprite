#include "UIColorPicker.h"
#include "UITextField.h"
#include "UILabel.h"
#include "TabbedView.h"
#include "ScrollingPanel.h"
#include "Notification.h"
#include "FileIO.h"
#include "UIStackPanel.h"
#include "PopupPickColor.h"
#include "PopupYesNo.h"
#include "PopupTextBox.h"
#include "UIHueWheel.h"
#include "UIColorInputField.h"
#include "PopupContextMenu.h"
#include "PopupChooseFormat.h"
#include "UICheckbox.h"
#include "PopupPaletteManager.h"
#include "io/io_voidsprite.h"

#if VSP_PLATFORM == VSP_PLATFORM_WIN32
    #include <windows.h>
#elif VSP_PLATFORM == VSP_PLATFORM_LINUX
    #include "platform_universal.h"
    #include <regex>
#endif

ColorPickerColorButton::ColorPickerColorButton(UIColorPicker* parent, u32 color) : UIButton()
{
    this->parent = parent;
    this->color = color;
    this->fill = Fill::Solid(color);
    this->onClickCallback = [this](UIButton*) {
        this->parent->setColorRGB(this->color);
    };
}

UIColorPicker::UIColorPicker()
{
    passThroughMouse = true;

    std::vector<Tab> tabs = {
        { TL("vsp.maineditor.panel.colorpicker.tab.colors")},
        { TL("vsp.maineditor.panel.colorpicker.tab.last")},
        { TL("vsp.maineditor.panel.colorpicker.tab.palettes")},
        { TL("vsp.maineditor.panel.colorpicker.tab.mix")},
    };
    if (g_config.simpleMode) {
        tabs.pop_back();
        tabs.pop_back();
    }

    colorModeTabs = new TabbedView(tabs, 85);
    colorModeTabs->position = XY{ 20,30 };
    subWidgets.addDrawable(colorModeTabs);

    //-----------------
    //| Colors tab

    std::vector<Tab> tabs2 = {
        { TL("vsp.maineditor.panel.colorpicker.tab.visual"), g_iconColorVisual},
        { TL("vsp.maineditor.panel.colorpicker.tab.sliders"), g_iconColorHSV},
        { TL("vsp.maineditor.panel.colorpicker.tab.other")}
    };
    if (g_config.simpleMode) {
        tabs2.pop_back();
    }

    colorTabs = new TabbedView(tabs2, 100);
    colorTabs->position = XY{ 0,5 };
    colorModeTabs->tabs[0].add(colorTabs);

    //   -------------------
    //   | Visual tab

    satValSlider = new UISVPicker(this);

    if (g_config.hueWheelInsteadOfSlider) {
        hueWheel = new UIHueWheel(this);
        hueWheel->wxWidth = 230;
        hueWheel->wxHeight = 230;
        hueWheel->position = { 10,10 };
        colorTabs->tabs[0].add(hueWheel);

        SDL_Rect innerRect = hueWheel->innerRect();

        satValSlider->position = xyAdd(hueWheel->position, XY{ innerRect.x, innerRect.y });
        satValSlider->wxWidth = innerRect.w;
        satValSlider->wxHeight = innerRect.h;
    }
    else {

        hueSlider = new UIHueSlider(this);
        hueSlider->position = XY{ 0,10 };
        colorTabs->tabs[0].add(hueSlider);

        satValSlider->position = XY{ 0,40 };
    }
    colorTabs->tabs[0].add(satValSlider);

    //   -------------------
    //   | Sliders tab 

    txtR = new UINumberInputField(&currentR);
    txtG = new UINumberInputField(&currentG);
    txtB = new UINumberInputField(&currentB);
    txtH = new UITextField();
    txtS = new UITextField();
    txtV = new UITextField();
    txtH->tooltip = txtS->tooltip = txtV->tooltip = "Must be a floating point number";
    txtR->tooltip = txtG->tooltip = txtB->tooltip = "Must be a whole number from 0 to 255.\nFor hex numbers, enter x<number>";
    txtR->textColor = visualConfigColor("maineditor/colorpicker/color_red");
    txtG->textColor = visualConfigColor("maineditor/colorpicker/color_green");
    txtB->textColor = visualConfigColor("maineditor/colorpicker/color_blue");
    txtR->wxWidth = txtG->wxWidth = txtB->wxWidth = 60;
    txtH->wxWidth = txtS->wxWidth = txtV->wxWidth = 120;
    txtR->wxHeight = txtG->wxHeight = txtB->wxHeight = txtH->wxHeight = txtS->wxHeight = txtV->wxHeight = 28;
    txtH->setCallbackListener(EVENT_COLORPICKER_TBOXH, this);
    txtS->setCallbackListener(EVENT_COLORPICKER_TBOXS, this);
    txtV->setCallbackListener(EVENT_COLORPICKER_TBOXV, this);
    txtR->valueUpdatedCallback = txtG->valueUpdatedCallback = txtB->valueUpdatedCallback = [this](int v) { colorUpdatedFromRGBTextBoxes(); };
    txtR->validateFunction = txtG->validateFunction = txtB->validateFunction = [](int v) { return v >= 0 && v <= 255; };

    sliderH = new UIColorSlider();
    sliderS = new UIColorSlider();
    sliderV = new UIColorSlider();
    sliderH->setCallbackListener(EVENT_COLORPICKER_SLIDERH, this);
    sliderS->setCallbackListener(EVENT_COLORPICKER_SLIDERS, this);
    sliderV->setCallbackListener(EVENT_COLORPICKER_SLIDERV, this);

    sliderR = new UIColorSlider();
    sliderG = new UIColorSlider();
    sliderB = new UIColorSlider();
    sliderR->setCallbackListener(EVENT_COLORPICKER_SLIDERR, this);
    sliderG->setCallbackListener(EVENT_COLORPICKER_SLIDERG, this);
    sliderB->setCallbackListener(EVENT_COLORPICKER_SLIDERB, this);

    sliderH->wxWidth = sliderS->wxWidth = sliderV->wxWidth = sliderR->wxWidth = sliderG->wxWidth = sliderB->wxWidth = 200;
    sliderH->wxHeight = sliderS->wxHeight = sliderV->wxHeight = sliderR->wxHeight = sliderG->wxHeight = sliderB->wxHeight = 25;

    UIStackPanel* slidersTabStackPanel = UIStackPanel::Vertical(10, {
        UIStackPanel::Horizontal(10, {
            new UILabel("R"), Panel::Space(10,1), sliderR, txtR,
        }), 
        UIStackPanel::Horizontal(10, {
            new UILabel("G"), Panel::Space(10,1), sliderG, txtG,
        }),
        UIStackPanel::Horizontal(10, {
            new UILabel("B"), Panel::Space(10,1), sliderB, txtB,
        }),
        Panel::Space(1,5),
        UIStackPanel::Horizontal(10, {
            new UILabel("H"), Panel::Space(10,1), sliderH, txtH,
        }),
        UIStackPanel::Horizontal(10, {
            new UILabel("S"), Panel::Space(10,1), sliderS, txtS,
        }),
        UIStackPanel::Horizontal(10, {
            new UILabel("V"), Panel::Space(10,1), sliderV, txtV,
        }),
    });
    slidersTabStackPanel->position = {0, 10};
    colorTabs->tabs[1].add(slidersTabStackPanel);

    if (!g_config.simpleMode) {
        //   -------------------
        //   | Other tab 
        ScrollingPanel* colorModelsPanel = new ScrollingPanel();
        colorModelsPanel->position = XY{ 0, 5 };
        colorModelsPanel->scrollHorizontally = false;
        colorModelsPanel->scrollVertically = true;
        colorModelsPanel->bgColor = visualConfigFill("maineditor/colorpicker/scrollpanel/bg");
        colorModelsPanel->wxWidth = 370;
        colorModelsPanel->wxHeight = 250;
        colorTabs->tabs[2].add(colorModelsPanel);
        {
            int yNow = 5;
            int i = 0;
            for (auto& model : g_colorModels) {
                std::string name = model.first;
                ColorModel* mptr = model.second;

                UILabel* nameLabel = new UILabel(name);
                nameLabel->position = XY{ 5, yNow };
                colorModelsPanel->subWidgets.addDrawable(nameLabel);
                yNow += 30;

                std::map<std::string, ColorModelValue> components;
                auto componentRanges = mptr->componentRanges();

                for (auto& component : mptr->components()) {
                    UILabel* cnameLabel = new UILabel(component);
                    cnameLabel->position = XY{ 10, yNow };
                    colorModelsPanel->subWidgets.addDrawable(cnameLabel);
                    UILabel* cvalueLabel = new UILabel("0");
                    cvalueLabel->position = XY{ 50, yNow };
                    colorModelsPanel->subWidgets.addDrawable(cvalueLabel);
                    UIColorSlider* slider = new UIColorSlider();
                    slider->position = XY{ 120, yNow };
                    slider->wxWidth = 200;
                    slider->wxHeight = 20;
                    slider->setCallbackListener(100 + i, this);
                    colorModelsPanel->subWidgets.addDrawable(slider);
                    yNow += 30;
                    components[component] = { slider, cvalueLabel, 0, componentRanges[component] };
                }

                colorModels.push_back({ name, {mptr, components} });
                i++;
            }

#if VSP_PLATFORM == VSP_PLATFORM_WIN32
            UIButton* oldColorPickerButton = new UIButton(TL("vsp.maineditor.panel.colorpicker.win32picker"));
            oldColorPickerButton->position = XY{ 5, yNow };
            oldColorPickerButton->wxWidth = 210;
            oldColorPickerButton->onClickCallback = [this](UIButton*) { openOldWindowsColorPicker(); };
            colorModelsPanel->subWidgets.addDrawable(oldColorPickerButton);
            yNow += 35;
#elif VSP_PLATFORM == VSP_PLATFORM_LINUX
            if (std::filesystem::exists("/usr/bin/zenity")) {
                UIButton* oldColorPickerButton = new UIButton("Native color picker...");
                oldColorPickerButton->position = XY{ 5, yNow };
                oldColorPickerButton->wxWidth = 210;
                oldColorPickerButton->onClickCallback = [this](UIButton*) { openZenityColorPicker(); };
                colorModelsPanel->subWidgets.addDrawable(oldColorPickerButton);
                yNow += 35;
            }
#endif
        }
    }

    if (!g_config.simpleMode) {
        //-----------------
        //| Palettes tab
        palettePanel = new ScrollingPanel();
        palettePanel->position = XY{ 0,5 };
        palettePanel->bgColor = visualConfigFill("maineditor/colorpicker/scrollpanel/bg");
        palettePanel->scrollHorizontally = false;
        palettePanel->scrollVertically = true;
        palettePanel->wxWidth = 370;
        palettePanel->wxHeight = 270;
        palettePanel->scale(g_config.uiScale);
        reloadColorLists();
        colorModeTabs->tabs[2].add(palettePanel);
    }


    if (!g_config.simpleMode) {
        //-----------------
        //| Mix tab

        mix1Input = new UIColorInputField();
        mix1Input->button->wxWidth = 100;
        mix1Input->onColorChangedCallback = [this](UIColorInputField* uic, u32 c) {
            colorUpdatedFromMixInput();
            };

        UIStackPanel* mxAsp = UIStackPanel::Vertical(4, {
            new UILabel("A"),
            mix1Input
            });

        mix2Input = new UIColorInputField();
        mix2Input->button->wxWidth = 100;
        mix2Input->onColorChangedCallback = [this](UIColorInputField* uic, u32 c) {
            colorUpdatedFromMixInput();
            };

        UIStackPanel* mxBsp = UIStackPanel::Vertical(4, {
            new UILabel("B"),
            mix2Input,
            new UICheckbox("Lock", &this->lockMix2)
            });
        mxBsp->position = { 200, 25 };

        colorModeTabs->tabs[3].add(UIStackPanel::Horizontal(10, {
            mxAsp, UIStackPanel::Vertical(0, {Panel::Space(1,10), new UILabel("+",{}, 22)}), mxBsp
            }, { 20,25 }));

        mixSlider = new UIColorSlider();
        mixSlider->position = XY{ 40, 140 };
        mixSlider->wxWidth = 240;
        mixSlider->onChangeValueCallback = [this](UISlider* s, float f) {
            colorUpdatedFromMixInput();
            };
        colorModeTabs->tabs[3].add(mixSlider);
    }

    //widgets outside of tabs

    colorTextField = new UIColorTextField();
    colorTextField->linkedToColorPicker = this;
    colorTextField->position = XY{ 60, 350 };
    colorTextField->wxWidth = 140;
    colorTextField->tooltip = TL("vsp.maineditor.panel.colorpicker.colorinput.tooltip");
    colorTextField->setCallbackListener(EVENT_COLORPICKER_TEXTFIELD, this);
    subWidgets.addDrawable(colorTextField);
}

void UIColorPicker::colorUpdatedFromMixInput()
{
    auto color = alphaBlend(modAlpha(this->mix1Input->getColor(), 255), modAlpha(this->mix2Input->getColor(), (u8)(mixSlider->sliderPos * 255)));
    this->colorUpdatedRGB(uint32ToSDLColor(color), MIX_SLIDER);
}

void UIColorPicker::eventTextInput(int evt_id, std::string data)
{
    if (evt_id == EVENT_COLORPICKER_TEXTFIELD) {
        if (data.size() == 6 && colorTextField->isValidOrPartialColor()) {
            data = "#" + data;
        }
        if (data.size() == 7) {
            unsigned int col;
            if (tryRgbStringToColor(data.substr(1), &col)) {
                col |= 0xff000000;
                setColorRGB(col);
            }
        }

    }
    else if (evt_id == EVENT_COLORPICKER_TBOXH) {
        updateHSVTextBoxOnInputEvent(data, &currentH);
    }
    else if (evt_id == EVENT_COLORPICKER_TBOXS) {
        updateHSVTextBoxOnInputEvent(data, &currentS);
    }
    else if (evt_id == EVENT_COLORPICKER_TBOXV) {
        updateHSVTextBoxOnInputEvent(data, &currentV);
    }
}

void UIColorPicker::eventTextInputConfirm(int evt_id, std::string data)
{
    if (evt_id == EVENT_COLORPICKER_TEXTFIELD) {
        if (data == "rand" || data == "random") {
            setColorRGB(PackRGBAtoARGB(rand() % 256, rand() % 256, rand() % 256, 255));
        }
        else if (g_colors.contains(data)) {
            setColorRGB(g_colors[data]);
        }
    }
}

void UIColorPicker::eventSliderPosChanged(int evt_id, float f)
{
    switch (evt_id) {
    case EVENT_COLORPICKER_SLIDERH:
        currentH = f * 360.0f;
        colorUpdatedFromHSVSliders();
        break;
    case EVENT_COLORPICKER_SLIDERS:
        currentS = f;
        colorUpdatedFromHSVSliders();
        break;
    case EVENT_COLORPICKER_SLIDERV:
        currentV = f;
        colorUpdatedFromHSVSliders();
        break;
    case EVENT_COLORPICKER_SLIDERR:
        currentR = f * 255;
        colorUpdatedFromRGBSliders();
        break;
    case EVENT_COLORPICKER_SLIDERG:
        currentG = f * 255;
        colorUpdatedFromRGBSliders();
        break;
    case EVENT_COLORPICKER_SLIDERB:
        currentB = f * 255;
        colorUpdatedFromRGBSliders();
        break;
    default:
        if (evt_id >= 100 && (evt_id - 100) < colorModels.size()) {
            int modelid = evt_id - 100;
            auto& model = colorModels[modelid];
            std::string modelName = model.first;
            ColorModelData& modelData = model.second;
            ColorModel* mptr = modelData.targetModel;
            std::map<std::string, double> componentData;
            for (auto& component : modelData.components) {
                component.second.valueNow = component.second.valueSlider->getValue(component.second.range.first, component.second.range.second);
                component.second.valueLabel->setText(frmt("{:.2f}", component.second.valueNow));
                componentData[component.first] = component.second.valueNow;
            }

            u32 color = mptr->toRGB(componentData);
            colorUpdatedRGB(uint32ToSDLColor(color), COLORMODELS_SLIDER, modelName);
        }
        break;
    }
}

void UIColorPicker::eventFileOpen(int evt_id, PlatformNativePathString name, int importerIndex)
{
    if (evt_id == EVENT_PALETTECOLORPICKER_LOADPALETTE) {
        std::string fname = fileNameFromPath(convertStringToUTF8OnWin32(name));
        if (platformCopyFile(name, platformEnsureDirAndGetConfigFilePath() + convertStringOnWin32("/palettes/" + fname))) {
            g_addNotification(SuccessShortNotification("Success", "Palette imported into colorlist"));
            g_reloadColorMap();
        }
        else {
            g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Failed to import palette"));
        }
    }
}

void UIColorPicker::onColorListModified()
{
    reloadColorLists();
}

ColorPickerColorButton* UIColorPicker::genPaletteColorButton(IPalette* p, int rowIndex, int colorIndex, bool large)
{
    NamedColor& color = p->getColorList()[rowIndex].colors[colorIndex];
    std::string colorName = color.name;
    u32 colorValue = color.value;

    ColorPickerColorButton* b = new ColorPickerColorButton(this, colorValue);
    b->tooltip = colorName;
    b->wxWidth = large ? 48 : 24;
    b->wxHeight = large ? 32 : 20;
    if (canEditPalettes && p->canSave()) {
        b->onRightClickCallback = [colorIndex, this, p, colorValue, rowIndex](UIButton*) {
            PopupContextMenu* menu = new PopupContextMenu({
                { "Remove color",
                    [this, colorIndex, colorValue, p, rowIndex]() {
                        g_addPopup(PopupYesNo::ConfirmPrompt(
                            "Remove color",
                            frmt("Remove the color #{} : {:06X} from palette {}?", colorIndex, colorValue, p->getName()),
                            [p, colorIndex, rowIndex]() {
                                p->removeColor(colorIndex, rowIndex);
                                g_reloadColorMap();
                            }));
                    }
                },
                { "Move color left",
                    [this, colorIndex, colorValue, p, rowIndex]() {
                        p->moveColor(colorIndex, false, rowIndex);
                        g_reloadColorMap();
                    }
                },
                { "Move color right",
                    [this, colorIndex, colorValue, p, rowIndex]() {
                        p->moveColor(colorIndex, true, rowIndex);
                        g_reloadColorMap();
                    }
                },
            });
            g_addPopup(menu);
        };
    }
    return b;
}

Panel* UIColorPicker::genPaletteRowPanel(IPalette* p, int rowIndex)
{
    std::vector<Drawable*> rowsStackPanel;

    auto& rows = p->getColorList();
    auto& row = rows[rowIndex];
    auto& colors = row.colors;

    if (row.name != "") {
        UILabel* label = new UILabel(row.name, { 0,0 }, 12);
        label->color = uint32ToSDLColor(0xA0FFFFFF);
        rowsStackPanel.push_back(label);
    }

    bool largeColorButtons = colors.size() < 8;
    bool paletteModifiable = canEditPalettes && p->canSave();

    std::vector<Drawable*> currentColorButtonsStack{};

    int maxButtonsInLine = palettePanel->wxWidth / UISCALED(largeColorButtons ? 48 : 24);

    //create all the color buttons
    for (int colorIndex = 0; colorIndex < colors.size(); colorIndex++) {

        ColorPickerColorButton* b = genPaletteColorButton(p, rowIndex, colorIndex, largeColorButtons);
        currentColorButtonsStack.push_back(b);
        if (currentColorButtonsStack.size() >= maxButtonsInLine) {
            rowsStackPanel.push_back(UIStackPanel::Horizontal(0, currentColorButtonsStack));
            currentColorButtonsStack.clear();
        }
    }

    //create the + button if applicable
    if (paletteModifiable) {
        UIButton* addColorButton = new UIButton("+");
        addColorButton->wxWidth = 24;
        addColorButton->wxHeight = 20;
        addColorButton->tooltip = TL("vsp.maineditor.panel.colorpicker.tab.palettes.addcolor.tooltip");
        addColorButton->onClickCallback = [this, rowIndex, p](UIButton*) {
            if (!g_shiftModifier) {
                PopupPaletteManager::promptAddColorToPalette(p, rowIndex, colorNowU32);
            }
            else {
                addColorToPalette(p, rowIndex, colorNowU32);
            }
        };
        currentColorButtonsStack.push_back(addColorButton);
    }

    if (!currentColorButtonsStack.empty()) {
        rowsStackPanel.push_back(UIStackPanel::Horizontal(0, currentColorButtonsStack));
    }

    return UIStackPanel::Vertical(0, rowsStackPanel);
}

void UIColorPicker::reloadColorLists()
{
    if (palettePanel == NULL) {
        return;
    }
    palettePanel->subWidgets.freeAllDrawables();

    UIStackPanel* stack = new UIStackPanel();
    stack->manuallyRecalculateLayout = true;
    stack->takeMouseWheelEvents = false;
    stack->position = { 0,0 };

    palettePanel->subWidgets.addDrawable(stack);

    Panel* topButtonsPanel = new Panel();
    topButtonsPanel->sizeToContent = true;

    UIButton* toggleAllButton = new UIButton(TL("vsp.maineditor.panel.colorpicker.tab.palettes.toggleall"));
    toggleAllButton->position = XY{ 5, 5 };
    toggleAllButton->wxWidth = 100;
    topButtonsPanel->subWidgets.addDrawable(toggleAllButton);

    stack->addWidget(topButtonsPanel);

    std::vector<UIButton*> collapseButtons{};

    std::vector<IPalette*> palettes = extraPalettes;
    for (auto& p : g_loadedPalettes) {
        palettes.push_back(p);
    }
    
    for (IPalette*& p : palettes) {

        if (PopupPaletteManager::paletteIsHidden(p)) {
            continue;
        }

        UIButton* collapseButton = new UIButton("-");
        collapseButton->wxWidth = 20;
        collapseButton->wxHeight = 20;
        collapseButtons.push_back(collapseButton);

        UILabel* nameLabel = new UILabel(p->getName(), {30,10});

        stack->addWidget(UIStackPanel::Horizontal(5, {
            Panel::Space(1,1), collapseButton, nameLabel
        }));

        auto& rows = p->getColorList();
        std::vector<Drawable*> rowPanels{};

        for (int rowIndex = 0; rowIndex < rows.size(); rowIndex++) {

            rowPanels.push_back(genPaletteRowPanel(p, rowIndex));
        }
        UIStackPanel* rowsPanel = UIStackPanel::Vertical(0, rowPanels);
        stack->addWidget(rowsPanel);
        stack->addWidget(Panel::Space(1,10));

        collapseButton->onClickCallback = [rowsPanel, stack](UIButton* btn) {
            rowsPanel->enabled = !rowsPanel->enabled;
            btn->text = rowsPanel->enabled ? "-" : "+";
            stack->recalculateLayout();
        };

        if (p->shouldStartCollapsed()) {
            collapseButton->onClickCallback(collapseButton);
        }
    }

    Panel* otherButtons = new Panel();
    otherButtons->sizeToContent = true;
    otherButtons->passThroughMouse = true;

    UIButton* loadNewButton = new UIButton(TL("vsp.maineditor.panel.colorpicker.tab.palettes.loadpalette"));
    loadNewButton->position = XY{ 5, 20 };
    loadNewButton->wxWidth = 140;
    loadNewButton->onClickCallback = [&](UIButton*) {
        std::vector<std::pair<std::string, std::string>> filetypes;
        for (auto& importer : g_paletteImporters) {
            filetypes.push_back({ importer->extension(), importer->name() });
        }
        platformTryLoadOtherFile(this, filetypes, TL("vsp.popup.openpalette"), EVENT_PALETTECOLORPICKER_LOADPALETTE);
    };
    otherButtons->subWidgets.addDrawable(loadNewButton);

    UIButton* reloadButton = new UIButton(TL("vsp.maineditor.panel.colorpicker.tab.palettes.refresh"));
    reloadButton->position = XY{ 150, 20 };
    reloadButton->wxWidth = 100;
    reloadButton->onClickCallback = [this](UIButton* btn) { g_reloadColorMap(); };
    otherButtons->subWidgets.addDrawable(reloadButton);

    UIButton* newPaletteButton = new UIButton(TL("vsp.maineditor.panel.colorpicker.tab.palettes.newpalette"));
    newPaletteButton->position = XY{ 5, 60 };
    newPaletteButton->wxWidth = 140;
    newPaletteButton->onClickCallback = [this](UIButton*) {
        g_promptCreateNewPalette({}, []() { });
    };
    otherButtons->subWidgets.addDrawable(newPaletteButton);

    stack->addWidget(otherButtons);

    toggleAllButton->onClickCallback = [collapseButtons](UIButton*) {
        for (auto b : collapseButtons) {
            b->click();
        }
    };
}

void UIColorPicker::addColorToPalette(IPalette* p, int row, u32 color)
{
    p->addColor("", color, row);
    if (p->save()) {
        g_reloadColorMap();
    }
}

void UIColorPicker::updateColorModelSliders(std::string dontUpdate)
{
    for (auto& model : colorModels) {
        ColorModel* mptr = model.second.targetModel;
        std::map<std::string, double> modelColorValue;
        if (model.first != dontUpdate) {
            modelColorValue = mptr->fromRGB(PackRGBAtoARGB((u8)currentR, (u8)currentG, (u8)currentB, 255));
        }
        else {
            for (auto& component : model.second.components) {
                modelColorValue[component.first] = component.second.valueNow;
            }
        }

        for (auto& component : model.second.components) {
            UIColorSlider* slider = component.second.valueSlider;
            UILabel* label = component.second.valueLabel;

            auto modelColorMin = modelColorValue;
            auto modelColorMid = modelColorValue;
            auto modelColorMax = modelColorValue;

            modelColorMin[component.first] = component.second.range.first;
            modelColorMid[component.first] = component.second.range.first + (component.second.range.second - component.second.range.first) / 2;
            modelColorMax[component.first] = component.second.range.second;

            double val = modelColorValue[component.first];
            if (model.first != dontUpdate) {
                slider->sliderPos = (val - component.second.range.first) / (component.second.range.second - component.second.range.first);
                label->setText(frmt("{:.2f}", val));
                component.second.valueNow = val;
            }
            slider->colors = { component.first == "H" ? 0x80000000 : mptr->toRGB(modelColorMin),
                              component.first == "H" ? 0x80000000 : mptr->toRGB(modelColorMid),
                              component.first == "H" ? 0x80000000 : mptr->toRGB(modelColorMax) };
        }
    }
}

void UIColorPicker::updateHSVTextBoxOnInputEvent(std::string data, double* value)
{
    try {
        double val = std::stod(data);
        if ((value != &currentH && val >= 0 && val <= 1) || (value == &currentH && val >= 0 && val <= 360)) {
            *value = val;
            colorUpdatedFromHSVTextBoxes();
        }
    }
    catch (std::exception&) {

    }
}

void UIColorPicker::colorUpdatedFromVisualHSV()
{
    colorUpdatedHSV(hsv{ currentH, currentS, currentV }, VISUAL_HSV);
}

void UIColorPicker::colorUpdatedFromHSVSliders()
{
    colorUpdatedHSV(hsv{ currentH, currentS, currentV }, SLIDERS_HSV_SLIDER);
}

void UIColorPicker::colorUpdatedFromHSVTextBoxes()
{;
    colorUpdatedHSV(hsv{ currentH, currentS, currentV }, SLIDERS_HSV_TBOX);
}

void UIColorPicker::colorUpdatedFromRGBSliders()
{
    colorUpdatedRGB({ (u8)currentR, (u8)currentG, (u8)currentB }, SLIDERS_RGB_SLIDER);
}

void UIColorPicker::colorUpdatedFromRGBTextBoxes()
{
    colorUpdatedRGB({ (u8)currentR, (u8)currentG, (u8)currentB }, SLIDERS_RGB_TBOX);
}

void UIColorPicker::setColorHSV(double h, double s, double v)
{
    colorUpdatedHSV(hsv{h,s,v}, COLORCHANGE_EXTERNAL);
}

void UIColorPicker::setColorRGB(u32 col)
{
    colorUpdatedRGB(SDL_Color{ (uint8_t)((col >> 16) & 0xff), (uint8_t)((col >> 8) & 0xff), (uint8_t)(col & 0xff) }, COLORCHANGE_EXTERNAL);
}

void UIColorPicker::colorUpdatedRGB(SDL_Color col, ColorChangeSource from, std::string dontUpdateThisColorModel)
{
    hsv a = rgb2hsv(rgb{ col.r / 255.0f, col.g / 255.0f, col.b / 255.0f });
    colorNowU32 = sdlcolorToUint32(col) | 0xFF000000; //(0xFF << 24) + (col.r << 16) + (col.g << 8) + col.b;

    currentH = (float)a.h;
    currentS = (float)a.s;
    currentV = (float)a.v;
    currentR = col.r;
    currentG = col.g;
    currentB = col.b;

    if (onColorChangedCallback) {
        onColorChangedCallback(this, colorNowU32);
    }

    updateUIFrom(from, dontUpdateThisColorModel);
}

void UIColorPicker::colorUpdatedHSV(hsv col, ColorChangeSource from, std::string dontUpdateThisColorModel)
{
    rgb a = hsv2rgb(col);
    SDL_Color b = rgb2sdlcolor(a);
    colorNowU32 = sdlcolorToUint32(b);

    currentH = col.h;
    currentS = col.s;
    currentV = col.v;
    currentR = b.r;
    currentG = b.g;
    currentB = b.b;

    if (onColorChangedCallback) {
        onColorChangedCallback(this, colorNowU32);
    }

    updateUIFrom(from, dontUpdateThisColorModel);
}

void UIColorPicker::updateUIFrom(ColorChangeSource from, std::string dontUpdateThisColorModel)
{
    if (from != SLIDERS_HSV_SLIDER) {
        updateSliderTabHSVSliders();
    }

    if (from != VISUAL_HSV) {
        updateVisualTabHSVPicker();
    }

    if (from != SLIDERS_RGB_SLIDER) {
        updateSliderTabRGBSliders();
    }

    if (from != SLIDERS_RGB_TBOX) {
        updateSliderTabRGBTextboxes();
    }

    if (from != SLIDERS_HSV_TBOX) {
        updateSliderTabHSVTextboxes();
    }

    if (from != MIX_SLIDER && mixSlider != NULL) {
        mixSlider->setValue(0,1,0);
        mix1Input->setColor(colorNowU32, false);
        if (!lockMix2) {
            mix2Input->setColor(colorNowU32, false);
        }
    }

    updateAllSliderColors();
    colorTextField->setText(frmt("#{:02X}{:02X}{:02X}", currentR, currentG, currentB), false);
    updateColorModelSliders(dontUpdateThisColorModel);
}

void UIColorPicker::updateSliderTabRGBTextboxes()
{
}

void UIColorPicker::updateSliderTabHSVTextboxes()
{
    if (txtH != NULL) {
        txtH->setText(std::to_string(currentH));
        txtS->setText(std::to_string(currentS));
        txtV->setText(std::to_string(currentV));
    }
}

void UIColorPicker::updateSliderTabRGBSliders()
{
    if (sliderR != NULL) {
        sliderR->sliderPos = (float)(currentR / 255.0f);
        sliderG->sliderPos = (float)(currentG / 255.0f);
        sliderB->sliderPos = (float)(currentB / 255.0f);
    }
}

void UIColorPicker::updateVisualTabHSVPicker()
{
    if (hueSlider != NULL) {
        hueSlider->sliderPos = (float)(currentH / 360.0);
    }
    if (hueWheel != NULL) {
        hueWheel->value = currentH;
    }
    satValSlider->sPos = (float)currentS;
    satValSlider->vPos = (float)currentV;
}

void UIColorPicker::updateSliderTabHSVSliders()
{
    if (sliderH != NULL) {
        sliderH->sliderPos = (float)(currentH / 360.0f);
        sliderS->sliderPos = (float)currentS;
        sliderV->sliderPos = (float)currentV;
    }
}

void UIColorPicker::updateAllSliderColors()
{
    //hsv
    rgb colorSMin = hsv2rgb(hsv{ currentH, 0, currentV });
    rgb colorSMax = hsv2rgb(hsv{ currentH, 1, currentV });
    rgb colorVMin = hsv2rgb(hsv{ currentH, currentS, 0 });
    rgb colorVMax = hsv2rgb(hsv{ currentH, currentS, 1 });

    std::vector<u32> hueColors = {
        0xFFFF0000,
        0xFFFFFF00,
        0xFF00FF00,
        0xFF00FFFF,
        0xFF0000FF,
        0xFFFF00FF,
        0xFFFF0000
    };
    std::transform(hueColors.begin(), hueColors.end(), hueColors.begin(), [this](u32 col) {
        hsv c = rgb2hsv(u32ToRGB(col));
        c.s = currentS;
        c.v = currentV;
        return sdlcolorToUint32(rgb2sdlcolor(hsv2rgb(c)));
    });

    if (sliderH != NULL) {
        sliderH->colors = hueColors;

        sliderS->colors = { PackRGBAtoARGB(colorSMin.r * 255, colorSMin.g * 255, colorSMin.b * 255, 255),
                           PackRGBAtoARGB(colorSMax.r * 255, colorSMax.g * 255, colorSMax.b * 255, 255) };

        sliderV->colors = { PackRGBAtoARGB(colorVMin.r * 255, colorVMin.g * 255, colorVMin.b * 255, 255),
                           PackRGBAtoARGB(colorVMax.r * 255, colorVMax.g * 255, colorVMax.b * 255, 255) };
    }

    //rgb
    if (sliderR != NULL) {
        sliderR->colors = {
           colorNowU32 & 0x00FFFF,
           colorNowU32 | 0xFF0000
        };
        sliderG->colors = {
            colorNowU32 & 0xFF00FF,
            colorNowU32 | 0x00FF00
        };
        sliderB->colors = {
            colorNowU32 & 0xFFFF00,
            colorNowU32 | 0x0000FF
        };
    }

    //mix
    if (mixSlider != NULL) {
        mixSlider->colors = {
            modAlpha(mix1Input->getColor(), 255),
            modAlpha(mix2Input->getColor(), 255)
        };
    }
}

#if VSP_PLATFORM == VSP_PLATFORM_WIN32
void UIColorPicker::openOldWindowsColorPicker()
{
    CHOOSECOLOR cc{};
    static COLORREF customColorList[16] = {
        RGB(0, 0, 0),RGB(0, 0, 0),RGB(0, 0, 0),RGB(0, 0, 0),RGB(0, 0, 0),RGB(0, 0, 0),RGB(0, 0, 0),RGB(0, 0, 0),
        RGB(0, 0, 0),RGB(0, 0, 0),RGB(0, 0, 0),RGB(0, 0, 0),RGB(0, 0, 0),RGB(0, 0, 0),RGB(0, 0, 0),RGB(0, 0, 0)
    };
    cc.lStructSize = sizeof(CHOOSECOLOR);
    cc.hwndOwner = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(g_wd), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);;
    cc.hInstance = NULL;
    SDL_Color sdlc = uint32ToSDLColor(colorNowU32);
    cc.rgbResult = RGB(sdlc.r, sdlc.g, sdlc.b);
    cc.lpCustColors = customColorList;
    cc.Flags = CC_RGBINIT | CC_FULLOPEN;
    cc.lCustData = 0;
    cc.lpfnHook = NULL;
    cc.lpTemplateName = NULL;

    if (ChooseColor(&cc)) {
        SDL_Color colorbgr = uint32ToSDLColor(cc.rgbResult);
        setColorRGB(PackRGBAtoARGB(colorbgr.b, colorbgr.g, colorbgr.r, 255));
        logprintf("win32 picked color: %x\n", cc.rgbResult);
    }
}
#endif

#if VSP_PLATFORM == VSP_PLATFORM_LINUX
void UIColorPicker::openZenityColorPicker() {
    std::string command = "zenity --color-selection --show-palette --title \"voidsprite: choose color\"";
    std::string result = universal_runCommandAndGetOutput(command);

    try {
        std::regex regex("rgb\\((\\d+),\\s?(\\d+),\\s?(\\d+)\\)");
        std::smatch matches;
        if (std::regex_search(result, matches, regex)) {
            int r = std::stoi(matches[1]);
            int g = std::stoi(matches[2]);
            int b = std::stoi(matches[3]);
            setColorRGB(PackRGBAtoARGB(r, g, b, 255));
        }
    } catch (std::exception&) {}
}
#endif