#include <fstream>

#include "StartScreen.h"
#include "FontRenderer.h"
#include "maineditor.h"
#include "NetworkCanvasMainEditor.h"
#include "ASCIIEditor.h"
#include "FileIO.h"
#include "Notification.h"
#include "CustomTemplate.h"
#include "ScreenNonogramPlayer.h"
#include "LayerPalettized.h"
#include "ExtractDataScreen.h"

#include "PopupContextMenu.h"
#include "PopupMessageBox.h"
#include "PopupFilePicker.h"
#include "PopupTextBox.h"
#include "PopupAbout.h"
#include "PopupYesNo.h"
#include "PopupSetupNetworkCanvas.h"
#include "PopupListLAN.h"
#include "PopupPaletteManager.h"
#include "UIButton.h"
#include "MainEditorPalettized.h"
#include "UILabel.h"
#include "PopupQuickConvert.h"
#include "PopupGlobalConfig.h"
#include "SplitSessionEditor.h"
#include "PopupListRecoveryAutosaves.h"
#include "TabbedView.h"
#include "BaseTemplate.h"
#include "background_operation.h"
#include "updatecheck.h"
#include "UIStackPanel.h"
#include "UIColorInputField.h"
#include "ScreenVoxelEditor.h"
#include "PalettizedEditorColorPicker.h"
#include "ScreenPreprocessImage.h"
#include "TooltipsLayer.h"
#include "thumbnail_loader.h"
#include "multiwindow.h"
#include "network.h"
#include "online_community.h"
#include "main.h"

void StartScreen::tick() {
    if (closeNextTick) {
        g_closeScreen(this);
        return;
    }

    if (waitingForUpdateCheckInfo && updateCheckComplete) {
        if (!updateCheckFailed) {
            updateCheckFinished();
        }
        waitingForUpdateCheckInfo = false;
    }
}

StartScreen::StartScreen() {
    if (g_config.checkUpdates) {
        g_startNewAsyncOperation([]() { runUpdateCheck(); });
    }
    if (g_config.showFeaturedUGC && !g_featuredImagesLoaded) {
        g_loadCommunityContent();
    }

    checkAndPromptCrashSaves();

    UILabel* title = new UILabel("voidsprite");
    title->position = { 10, 40 };
    wxsManager.addDrawable(title);

    newImagePanel = new PanelNewImage();
    newImagePanel->position = { 10, 75 };
    wxsManager.addDrawable(newImagePanel);

    int startScreenPanelEndpoint = newImagePanel->getDimensions().x + newImagePanel->position.x;
    startScreenPanelEndpoint = ixmax(560, startScreenPanelEndpoint);

    ScrollingPanel* lastOpenFilesPanelContainer = new ScrollingPanel();
    lastOpenFilesPanelContainer->bgColor = Fill::None();
    lastOpenFilesPanelContainer->borderColor = 0x00000000;
    lastOpenFilesPanelContainer->innerBorderColor = 0x00000000;
    lastOpenFilesPanelContainer->wxWidth = 630;
    lastOpenFilesPanelContainer->wxHeight = 210;

    lastOpenFilesPanel = new UIStackPanel();
    lastOpenFilesPanel->takeMouseWheelEvents = false;
    lastOpenFilesPanel->manuallyRecalculateLayout = true;
    lastOpenFilesPanel->position = { 0,0 };
    lastOpenFilesPanelContainer->subWidgets.addDrawable(lastOpenFilesPanel);

    UIStackPanel* lastOpenFilesSection = UIStackPanel::Vertical(12, {
        new UILabel(TL("vsp.launchpad.lastfiles"), { 0,0 }, 22),
        lastOpenFilesPanelContainer
    });
    lastOpenFilesSection->position = { startScreenPanelEndpoint + UISCALED(20), UISCALED(75) };
    lastOpenFilesSection->scalePosition = false;
    wxsManager.addDrawable(lastOpenFilesSection);

    std::vector<SDL_Scancode> navbarOrder = { SDL_SCANCODE_F, SDL_SCANCODE_E, SDL_SCANCODE_W, SDL_SCANCODE_V, SDL_SCANCODE_H };
    if (!platformSupportsFeature(VSP_FEATURE_MULTIWINDOW)) {
        navbarOrder.erase(std::remove(navbarOrder.begin(), navbarOrder.end(), SDL_SCANCODE_W), navbarOrder.end());
        // remove the window tab if we shouldn't be able to use it
    }

    navbar = new ScreenWideNavBar(this,
        {
            {
                SDL_SCANCODE_F,
                makeNavbarSection(TL("vsp.nav.file"), g_iconNavbarTabFile,
                {
                    { SDL_SCANCODE_O,{ TL("vsp.nav.open"), [this]() { this->openImageLoadDialog();} } },
                    { SDL_SCANCODE_V,{ TL("vsp.launchpad.nav.openclipboard"), [this]() { this->tryOpenImageFromClipboard();} } },
                    { SDL_SCANCODE_E,{ TL("vsp.launchpad.nav.quickconvert"), [this]() { g_addPopup(new PopupQuickConvert(TL("vsp.launchpad.nav.quickconvert"), TL("vsp.launchpad.quickconvert.desc"))); } } },
                    { SDL_SCANCODE_S,{ TL("vsp.launchpad.nav.newsplitsession:v2"),
                        [this]() {
                                platformTrySaveOtherFile(this,{ { ".voidspsn", TL("vsp.cmn.filetype.splitsession") } }, TL("vsp.popup.newsplitsession:v2"), 0);
                            }
                        }
                    },
                    { SDL_SCANCODE_T,{ TL("vsp.launchpad.nav.preprocess"), [this]() { this->openImagePreprocessDialog(); }}},
                    { SDL_SCANCODE_P,{ TL("vsp.launchpad.nav.preferences"), [this]() { g_addPopup(new PopupGlobalConfig());} } },
                    { SDL_SCANCODE_R,{ TL("vsp.launchpad.nav.recoveryautosaves"), [this]() { g_addPopup(new PopupListRecoveryAutosaves());} } },
                    { SDL_SCANCODE_N,{ TL("vsp.launchpad.nav.openurl"), [this]() { this->promptOpenFromURL(); }}},
//todo: only check if any net interface is available
#if VSP_NETWORKING || VSP_STEAMWORKS
                    { SDL_SCANCODE_M,{ TL("vsp.launchpad.nav.connecttocollab"), []() { promptConnectToNetworkCanvas(); }}},
                    { SDL_SCANCODE_F,{ TL("vsp.launchpad.nav.findcollabonlan"), []() { g_addPopup(new PopupListLAN()); }}},
#endif
                })

            },
            {
                SDL_SCANCODE_E,
                makeNavbarSection(TL("vsp.nav.edit"), {
                    {SDL_SCANCODE_P, {"Manage palettes...", []() {g_addPopup(new PopupPaletteManager()); }}}
                })
            },
            {
                SDL_SCANCODE_W,
                makeNavbarSection(TL("vsp.nav.window"),
                {
                    { SDL_SCANCODE_N,{ TL("vsp.launchpad.nav.newwindow"), [this]() { main_newWindow();} } },
                })
            },
            {
                SDL_SCANCODE_V,
                makeNavbarSection(TL("vsp.nav.view"),
                {
                    { SDL_SCANCODE_F, { TL("vsp.launchpad.nav.togglefullscreen"),
                            []() { main_toggleFullscreen(); }
                        }
                    }
                })
            },
            {
                SDL_SCANCODE_H,
                makeNavbarSection(TL("vsp.nav.help"),
                {
                    { SDL_SCANCODE_U,{ TL("vsp.launchpad.nav.opennightlylinkdl"),
                            [this]() { platformOpenWebpageURL("https://nightly.link/counter185/voidsprite/workflows/msbuild/main"); }
                        }
                    },
                    { SDL_SCANCODE_A,{ TL("vsp.launchpad.nav.about"), [this]() { g_addPopup(new PopupAbout());} } },
                    { SDL_SCANCODE_H,{ TL("vsp.launchpad.nav.webmanual"), [this]() { platformOpenWebpageURL("https://counter185.github.io/voidsprite-web-manual"); }}},
#if VSP_PLATFORM == VSP_PLATFORM_ANDROID && !VSP_FDROID_BUILD
                    { SDL_SCANCODE_D, { "Download latest version..." , []() { platformRunAutoUpdate(); } } },
#endif

                })
            }
        }, navbarOrder);
    wxsManager.addDrawable(navbar);

    if (!platformHasFileAccessPermissions()) {
        PopupYesNo* permissionPopup = new PopupYesNo(TL("vsp.launchpad.filepermcheck.title"), TL("vsp.launchpad.filepermcheck.desc"));
        permissionPopup->onFinishCallback = [](PopupYesNo*, bool yes) {
            if (yes) {
                platformRequestFileAccessPermissions();
            }
        };

        g_addPopup(permissionPopup);
    }

    populateLastOpenFiles();
    startupAnimTimer.start();
    wxsManager.applyScalingToAll(g_config.uiScale);
}

void StartScreen::render()
{
    renderBackground();

    static VisualConfigColor textColor = VisualConfigColor("ui/label/color");
    SDL_Color versionTextC = textColor;
    versionTextC.a = 0x50;

    SDL_Rect logoRect = SDL_Rect{ 4, g_windowH - 4 - 40 * 4 * NSCALE, 128 * 4 * NSCALE, 40 * 4 * NSCALE };
    static VisualConfigColor iconColorModC = VisualConfigColor("general/icon_color_mod");
    SDL_Color iconColorMod = iconColorModC;
    SDL_Texture* logoTexture = g_mainlogo->get();
    SDL_SetTextureColorMod(logoTexture, iconColorMod.r, iconColorMod.g, iconColorMod.b);
    SDL_RenderCopy(g_rd, logoTexture, NULL, &logoRect);

    //do not make these two variables static (crashes linux)
    std::string branchInfo = std::string(GIT_HASH) != "" ? frmt("{}-{}", GIT_BRANCH, std::string(GIT_HASH).substr(0, 7)) : frmt("{}", GIT_BRANCH);
    std::string versionInfo =
        std::string(GIT_RELEASE) != "" ? GIT_RELEASE
        : frmt("beta@{}\n{}", __DATE__, branchInfo);

    g_fnt->RenderString(versionInfo, 6, g_windowH - 20 - 20, versionTextC, 14);

    if (g_config.checkUpdates && updateCheckComplete && !updateCheckFailed && latestHash != GIT_HASH) {
        renderUpdateCheck(logoRect);
    }

    renderFeaturedImages();

    static VisualConfigFill panelFill = VisualConfigFill("ui/panel/bg_focused_blurbehind");

    SDL_Rect bgr = SDL_Rect{ 0, UISCALED(35), ixmax(UISCALED(560),newImagePanel->getDimensions().x + newImagePanel->position.x + 5), UISCALED(300) };
    panelFill.fill(bgr);

    /*bgr.x += bgr.w + 10;
    bgr.y += 40;
    bgr.h -= 40;
    renderGradient(bgr, sdlcolorToUint32(colorBG3), 0, sdlcolorToUint32(colorBG2), 0);*/

    BaseScreen::render();

    renderFileDropAnim();

    renderStartupAnim();
}

void StartScreen::renderUpdateCheck(SDL_Rect logoRect)
{
    static std::string tlUpdateAvailable = TL("vsp.launchpad.update.title");
    static std::string tlLatestVer = TL("vsp.launchpad.update.latestver");
    std::string desc = frmt("{} {}/{}/{} - {}", tlLatestVer, latestVersionYear, latestVersionMonth, latestVersionDay, latestHash.substr(0, 7));
    XY position = { logoRect.x, logoRect.y };
    double fadeInTimer = updateCheckTimer.percentElapsedTime(800, -400);
    double fadeInTimer2 = updateCheckTimer.percentElapsedTime(800);
    g_fnt->RenderString(tlUpdateAvailable, position.x + 14 - 30 * (1.0 - XM1PW3P1(fadeInTimer)), position.y, SDL_Color{ 0xFC,0xFF,0x84,(u8)(0x80 * fadeInTimer) }, 20);
    g_fnt->RenderString(desc, position.x + 14 - 30 * (1.0 - XM1PW3P1(fadeInTimer2)), position.y + 24, SDL_Color{ 0xFC,0xFF,0x84,(u8)(0x80 * fadeInTimer2) }, 16);
    XY textB = g_fnt->StatStringDimensions(desc, 16);
    XY p1 = { position.x + 5, position.y + 5 };
    XY p2 = xyAdd(p1, { 0, 24 + textB.y });
    SDL_SetRenderDrawColor(g_rd, 0xFC, 0xFF, 0x84, (u8)(0xd0 * fadeInTimer));
    drawLine(p1, p2, XM1PW3P1(fadeInTimer2));
}

void StartScreen::takeInput(SDL_Event evt)
{
    DrawableManager::processHoverEventInMultiple({ wxsManager }, evt);

    if (evt.type == SDL_QUIT) {
        g_closeScreen(this);
        return;
    }

    LALT_TO_SUMMON_NAVBAR;

    if (evt.type == SDL_DROPFILE) {
        droppingFile = false;
        std::string filePath = evt.drop.data;
        if (stringEndsWithIgnoreCase(filePath, ".zlib")) {
            unZlibFile(convertStringOnWin32(filePath));
        }
        else if (stringEndsWithIgnoreCase(filePath, ".unzlib")) {
            zlibFile(convertStringOnWin32(filePath));
        }
        else if (stringEndsWithIgnoreCase(filePath, ".data")) {
            g_addScreen(new ExtractDataScreen(convertStringOnWin32(filePath)));
        }
        //todo: finish ascii editor and move these somewhere
        else if (stringEndsWithIgnoreCase(filePath, ".nfo")) {
            ASCIISession* ssn = ASCIISession::fromTXT(convertStringOnWin32(filePath));
            if (ssn != NULL) {
                g_addScreen(new ASCIIEditor(ssn));
            }
        }
        else if (stringEndsWithIgnoreCase(filePath, ".xp")) {
            ASCIISession* ssn = ASCIISession::fromRexpaintCompressed(convertStringOnWin32(filePath));
            if (ssn != NULL) {
                g_addScreen(new ASCIIEditor(ssn));
            }
        }
        else if (!stringEndsWithIgnoreCase(filePath, ".png") && tryInstallPalette(convertStringOnWin32(filePath))) {
            g_reloadColorMap();
            g_addNotification(SuccessNotification(TL("vsp.launchpad.paletteinstall"), fileNameFromPath(filePath)));
        }
        else {
            tryLoadFile(filePath);
        }
        return;
    }
    else if (evt.type == SDL_EVENT_DROP_BEGIN) {
        fileDropTimer.start();
        droppingFile = true;
    }
    else if (evt.type == SDL_EVENT_DROP_COMPLETE) {
        droppingFile = false;
    }
    else if (evt.type == SDL_EVENT_DROP_POSITION) {
        fileDropXY = { (int)evt.drop.x, (int)evt.drop.y };
    }

    if (!DrawableManager::processInputEventInMultiple({ wxsManager }, evt)) {
        if (!g_keybindManager.processKeybinds(evt, "startscreen", this)) {
            evt = convertTouchToMouseEvent(evt);
            switch (evt.type) {
                case SDL_MOUSEBUTTONDOWN:
                case SDL_MOUSEBUTTONUP:
                    if (evt.button.button == SDL_BUTTON_LEFT) {
                        if (evt.button.down) {
                            SDL_Rect logoRect = SDL_Rect{ 4, g_windowH - 4 - 40 * 4, 128 * 4, 40 * 4 };
                            if (pointInBox({ (int)evt.button.x, (int)evt.button.y }, logoRect)) {
                                g_addNotification(Notification("voidsprite alpha", "by counter185 & contributors", 6000, g_iconNotifTheCreature, COLOR_INFO));
                            }
                        }
                    }
                    break;
                case SDL_MOUSEMOTION:
                    break;
                case SDL_MOUSEWHEEL:
                    break;
                case SDL_KEYDOWN:
                    if (evt.key.scancode == SDL_SCANCODE_N && g_ctrlModifier) {
                        ScreenNonogramPlayer::StartDebugGame();
                    }                    
                    else if (evt.key.scancode == SDL_SCANCODE_V && g_shiftModifier) {
                        g_addScreen(new ScreenVoxelEditor());
                    }
    #if _DEBUG
                    else if (evt.key.scancode == SDL_SCANCODE_INSERT && g_ctrlModifier && g_shiftModifier) {
                        PopupYesNo* p = new PopupYesNo("Test crash handler", "Testing exception handler. Continue?");
                        p->onFinishCallback = [](PopupYesNo*, bool yes) {
                            if (yes) {
                                throw std::runtime_error("** user-initiated test crash");
                            }
                        };
                        g_addPopup(p);
                    }
                    else if (evt.key.scancode == SDL_SCANCODE_DELETE && g_ctrlModifier && g_shiftModifier) {
                        PopupYesNo* p = new PopupYesNo("Test crash handler", "Testing SEH exception handler. Continue?");
                        p->onFinishCallback = [](PopupYesNo*, bool yes) {
                            if (yes) {
                                int* a = NULL;
                                *a = 5;
                            }
                        };
                        g_addPopup(p);
                    }
    #endif
                    break;
            }
        }
    }
}

void PanelNewImage::newRGBSession(u32 fill)
{
    const XY maxImgSize = { 16384, 16384 };
    XY imgSize = 
        newImageTabs->openTab == 0 ? newImgSizeTab0 
        : XY{ newImgCellSizeTab1.x * newImgCellCountTab1.x, newImgCellSizeTab1.y * newImgCellCountTab1.y };
    if (imgSize.x > maxImgSize.x || imgSize.y > maxImgSize.y) {
        g_addNotification(NOTIF_MALLOC_FAIL);
        return;
    }

    Layer* newLayer = Layer::tryAllocLayer(imgSize.x, imgSize.y);
    if (newLayer != NULL) {
        std::fill(newLayer->pixels32(), newLayer->pixels32() + (newLayer->w * newLayer->h), fill);
        MainEditor* newMainEditor = new MainEditor(newLayer);
        if (newImageTabs->openTab == 1) {
            newMainEditor->ssne.tileDimensions = newImgCellSizeTab1;
        }
        g_addScreen(newMainEditor);
        runImageCreatedCallback();
    }
    else {
        g_addNotification(ErrorNotification(TL("vsp.launchpad.error.starteditor"), TL("vsp.cmn.error.mallocfail")));
    }
}

void PanelNewImage::newIndexedSession(std::string palette)
{
    const XY maxImgSize = { 16384, 16384 };
    XY imgSize =
        newImageTabs->openTab == 0 ? newImgSizeTab0
        : XY{ newImgCellSizeTab1.x * newImgCellCountTab1.x, newImgCellSizeTab1.y * newImgCellCountTab1.y };
    if (imgSize.x > maxImgSize.x || imgSize.y > maxImgSize.y) {
        g_addNotification(NOTIF_MALLOC_FAIL);
        return;
    }

    LayerPalettized* newLayer = LayerPalettized::tryAllocIndexedLayer(imgSize.x, imgSize.y);
    if (newLayer != NULL) {
        IPalette* plt = g_paletteByID(palette);
        newLayer->palette = plt == NULL ? g_paletteByID(PALETTE_DEFAULT)->toFlatColorValues() : plt->toFlatColorValues();
        MainEditorPalettized* newMainEditor = new MainEditorPalettized(newLayer);
        if (newImageTabs->openTab == 1) {
            newMainEditor->ssne.tileDimensions = newImgCellSizeTab1;
        }
        g_addScreen(newMainEditor);
        runImageCreatedCallback();
    }
    else {
        g_addNotification(ErrorNotification(TL("vsp.launchpad.error.starteditor"), TL("vsp.cmn.error.mallocfail")));
    }
}

void StartScreen::eventFileSaved(int evt_id, PlatformNativePathString name, int importerIndex)
{
    if (evt_id == 0) {
        g_addScreen(new SplitSessionEditor(name));
    }
}

void StartScreen::tryLoadFileUsingImporter(FileImporter* importer, PlatformNativePathString name)
{
    VSPWindow* thisWindow = g_currentWindow;
    g_startNewOperation([name, importer, thisWindow](OperationProgressReport* report) {
        void* importedData = importer->importData(name, report);
        if (importedData != NULL) {
            MainEditor* outSession = NULL;
            if (!importer->importsWholeSession()) {
                Layer* nlayer = (Layer*)importedData;
                outSession = !nlayer->isPalettized ? new MainEditor(nlayer) : new MainEditorPalettized((LayerPalettized*)nlayer);
            }
            else {
                outSession = (MainEditor*)importedData;
            }

            if (importer->getCorrespondingExporter() != NULL) {
                outSession->lastWasSaveAs = false;
                outSession->lastConfirmedSave = true;
                outSession->setLastConfirmedSavePath(name);
                outSession->lastConfirmedExporter = importer->getCorrespondingExporter();
            }
            g_addScreenToWindow(thisWindow, outSession);
        }
        else {
            g_addNotificationFromThread(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.cmn.error.fileloadfail")));
        }
    });
}

void StartScreen::eventFileOpen(int evt_id, PlatformNativePathString name, int importerIndex) {
    //wprintf(L"path: %s, index: %i\n", name.c_str(), importerIndex);
    if (evt_id == 0) {
        if (importerIndex == -1 || importerIndex == 1) {
            tryLoadFile(convertStringToUTF8OnWin32(name));
        }
        else {
            importerIndex -= 2;
            FileImporter* importer = g_fileImporters[importerIndex];
            tryLoadFileUsingImporter(importer, name);
        }
    }
    else if (evt_id == 1) {
        Layer* l = loadAnyIntoFlat(convertStringToUTF8OnWin32(name));
        if (l != NULL) {
            g_addScreen(new ScreenPreprocessImage(l));
        }
        else {
            g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.cmn.error.fileloadfail")));
        }
    }
}

void PanelNewImage::loadFromTemplate(BaseTemplate* templ)
{
    MainEditor* newMainEditor = templ->generateSession();
    if (newMainEditor == NULL) {
        g_addNotification(ErrorNotification(TL("vsp.launchpad.error.starteditor"), TL("vsp.launchpad.error.templatefail")));
        return;
    }
    g_addScreen(newMainEditor);
    runImageCreatedCallback();
}

void StartScreen::populateLastOpenFiles()
{
    lastOpenFilesPanel->subWidgets.freeAllDrawables();

    for (std::string& lastPath : g_config.lastOpenFiles) {
        ButtonLaunchpadLastFile* button = new ButtonLaunchpadLastFile(lastPath);
        button->thumbnailTarget = getPostWidgetsRenderQueue();
        
        button->onClickCallback = [this, lastPath](UIButton*) {
            this->tryLoadFile(lastPath);
        };
        button->onRightClickCallback = [this, lastPath](UIButton* button) {
            g_openContextMenu({
                {TL("vsp.nav.open"), [this, lastPath, button]() { button->click(); }},
                {TL("vsp.launchpad.ctx.removefromlast"), [this, lastPath]() { g_removeFromLastOpenFiles(lastPath); populateLastOpenFiles(); }},
                {TL("vsp.launchpad.ctx.clearlast"), [this, lastPath]() { g_clearLastOpenFiles(); populateLastOpenFiles(); }},
                {TL("vsp.launchpad.ctx.openlocation"), [this, lastPath]() { platformOpenFileLocation(convertStringOnWin32(lastPath)); }},
            });
        };
        button->fill = visualConfigFill("launchpad/last_open_files/bg");
        lastOpenFilesPanel->addWidget(button);
    }
    lastOpenFilesPanel->subWidgets.applyScalingToAll(g_config.uiScale);
}

void PanelNewImage::populateTemplatesPanel()
{
    templatesPanel->subWidgets.freeAllDrawables();
    std::vector<Drawable*> buttons;
    for (auto*& templ : g_templates) {
        Panel* p = new Panel();
        p->sizeToContent = true;
        buttons.push_back(p);

        UIButton* button = new UIButton(templ->getName());
        button->position = { 0,0 };
        button->wxWidth = templatesPanel->wxWidth - 30;
        button->onClickCallback = [this, templ](...) {
            loadFromTemplate(templ);
        };
        p->subWidgets.addDrawable(button);

        if (!templ->getDescription().empty()) {
            button->wxHeight = 50;

            UILabel* descLabel = new UILabel(templ->getDescription(), { 6, 26 }, 14);
            descLabel->color = button->colorTextUnfocused;
            descLabel->color.a = 0x80;
            p->subWidgets.addDrawable(descLabel);
        }
    }

    UIStackPanel* sp = UIStackPanel::Vertical(0, buttons);
    sp->takeMouseWheelEvents = false;
    templatesPanel->subWidgets.addDrawable(sp);
}

void PanelNewImage::runImageCreatedCallback()
{
    if (imageCreatedCallback != NULL) {
        imageCreatedCallback();
    }
}

void StartScreen::renderStartupAnim()
{
    if (startupAnimTimer.started) {
        double textAnimTime = startupAnimTimer.percentElapsedTime(4000, 200);
        double animTime = startupAnimTimer.percentElapsedTime(1300, 200);
        if (textAnimTime > 1.0) {
            startupAnimTimer.stop();
        }
        else {
            SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 255 * (1.0 - animTime));
            SDL_Rect bgRect = { 0, 0, g_windowW, g_windowH * (1.0 - XM1PW3P1(animTime)) };
            SDL_RenderFillRect(g_rd, &bgRect);
            //SDL_RenderFillRect(g_rd, NULL);

            if (animTime < 0.5) {
                SDL_SetRenderDrawColor(g_rd, 255, 255, 255, 0x80);
                drawLine({ 0, 30 }, { g_windowW, 30 }, XM1PW3P1(animTime / 0.5));
            }
            else {
                SDL_SetRenderDrawColor(g_rd, 255, 255, 255, 0x80);
                drawLine({ g_windowW, 30 }, { 0, 30 }, 1.0-XM1PW3P1((animTime - 0.5) / 0.5));
            }

            if (textAnimTime > 0.05 && textAnimTime <= 1) {
                std::string s = g_configWasLoaded ? TL("vsp.launchpad.welcomereturning") : TL("vsp.launchpad.welcome1sttime");
                XY fd = g_fnt->StatStringDimensions(s, 33);
                g_fnt->RenderString(s, g_windowW - fd.x - 2, 0, { 255,255,255, (u8)(255 * (1.0 - XM1PW3P1((textAnimTime - 0.05) / 0.95))) }, 33);
            }
        }
    }
}

void StartScreen::renderFileDropAnim()
{
    if (droppingFile) {
        g_fullFramerateThisFrame = true;
        SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 0xa0 * fileDropTimer.percentElapsedTime(200));
        SDL_Rect r = { 0,0,g_windowW,g_windowH };
        SDL_RenderFillRect(g_rd, &r);

        SDL_SetRenderDrawColor(g_rd, 0, 0, 0, 255);
        SDL_Rect r2 = { 0,0, g_windowW, (g_windowH / 6) * XM1PW3P1(fileDropTimer.percentElapsedTime(1500)) };
        SDL_RenderFillRect(g_rd, &r2);
        r2.y = g_windowH - r2.h;
        SDL_RenderFillRect(g_rd, &r2);

        g_fnt->RenderString("Drop an image here to open it in a new workspace...", 50, 50, { 255,255,255,(u8)(255 * fileDropTimer.percentElapsedTime(200)) }, 22);

        if (g_config.vfxEnabled) {
            for (int x = 0; x < 3; x++) {
                SDL_SetRenderDrawColor(g_rd, 255, 255, 255, (255 / (x + 1)) * fileDropTimer.percentLoopingTime(2000, x * 700));
                XY origin = fileDropXY;
                SDL_Rect r3 = offsetRect({ origin.x, origin.y,1,1 }, ixpow(4, x + 1) * XM1PW3P1(fileDropTimer.percentLoopingTime(1000)));
                SDL_RenderDrawRect(g_rd, &r3);
            }


            double tick1 = 1.0 - XM1PW3P1(fileDropTimer.percentLoopingTime(1500));
            double tick2 = 1.0 - XM1PW3P1(fileDropTimer.percentLoopingTime(1500, 700));
            double tick3 = 1.0 - XM1PW3P1(fileDropTimer.percentLoopingTime(1500, 700));
            double tick4 = 1.0 - XM1PW3P1(fileDropTimer.percentLoopingTime(1500));
            SDL_SetRenderDrawColor(g_rd, 255, 255, 255, 255 * tick1);
            drawLine(xyAdd(fileDropXY, { -60,-60 }), xyAdd(fileDropXY, { -20,-20 }), tick1);
            drawLine(xyAdd(fileDropXY, { -60, 60 }), xyAdd(fileDropXY, { -20, 20 }), tick1);
            drawLine(xyAdd(fileDropXY, { 60,-60 }), xyAdd(fileDropXY, { 20,-20 }), tick1);
            drawLine(xyAdd(fileDropXY, { 60, 60 }), xyAdd(fileDropXY, { 20, 20 }), tick1);

        }
    }
}

void StartScreen::renderBackground()
{
    static VisualConfigFill backgroundFill = VisualConfigFill("launchpad/bg");
    backgroundFill.fill({ 0,0,g_windowW,g_windowH });

    struct StartScreenEffect {
        int type;
        XY pos;
        Timer64 timer;
    };
    static std::vector<StartScreenEffect> effects;

    static bool bgAnimAllowed = visualConfigValue("launchpad/bg_anim_allowed") == "1";

    if (!g_config.animatedBackground || !bgAnimAllowed) {
        return;
    }

    while (effects.size() < 15) {
        StartScreenEffect e;
        e.type = rand() % 7;
        e.pos = { rand() % 960, rand() % 960 };
        e.timer.start();
        effects.push_back(e);
    }

    static VisualConfigColor vfxColorC = VisualConfigColor("launchpad/effects_color");
    SDL_Color vfxColor = vfxColorC.c;

    for (int x = 0; x < effects.size(); x++) {
        bool remove = false;
        XY normPosition = { g_windowW * (effects[x].pos.x / 960.0), g_windowH * (effects[x].pos.y / 960.0) };
        switch (effects[x].type) {
            case 0:
            {
                //long 2s line
                remove = effects[x].timer.percentElapsedTime(2000) == 1.0;
                XY normPosition2 = { g_windowW * ((effects[x].pos.x + 120) / 960.0), g_windowH * ((effects[x].pos.y - 120) / 960.0) };
                SDL_SetRenderDrawColor(g_rd, vfxColor.r, vfxColor.g, vfxColor.b, 0x30 * (1.0 - effects[x].timer.percentElapsedTime(2000)));
                drawArcLine(normPosition, normPosition2, 1.0);
            }
            break;
            case 1:
            {
                //long 0.7s trail
                remove = effects[x].timer.percentElapsedTime(1000) == 1.0;
                XY normPosition2 = { g_windowW * ((effects[x].pos.x + 500) / 960.0), g_windowH * ((effects[x].pos.y - 500) / 960.0) };
                SDL_SetRenderDrawColor(g_rd, vfxColor.r, vfxColor.g, vfxColor.b, 0x30 - 0x20 * effects[x].timer.percentElapsedTime(700));
                drawArcLine(normPosition, normPosition2, 1.0-XM1PW3P1(effects[x].timer.percentElapsedTime(700)));
            }
                break;
            case 2:
            {
                //short 3s line
                remove = effects[x].timer.percentElapsedTime(3000) == 1.0;
                XY normPosition2 = { g_windowW * ((effects[x].pos.x + 40) / 960.0), g_windowH * ((effects[x].pos.y - 40) / 960.0) };
                SDL_SetRenderDrawColor(g_rd, vfxColor.r, vfxColor.g, vfxColor.b, 0x20 * (1.0 - effects[x].timer.percentElapsedTime(3000)));
                drawArcLine(normPosition, normPosition2, 1.0);
            }
                break;
            case 3:
            {
                //mid length 2.5s line
                remove = effects[x].timer.percentElapsedTime(2500) == 1.0;
                XY normPosition2 = { g_windowW * ((effects[x].pos.x + 90) / 960.0), g_windowH * ((effects[x].pos.y - 90) / 960.0) };
                SDL_SetRenderDrawColor(g_rd, vfxColor.r, vfxColor.g, vfxColor.b, 0x20 * (1.0 - effects[x].timer.percentElapsedTime(2500)));
                drawArcLine(normPosition, normPosition2, 1.0);
            }
                break;
            case 4:
            {
                //short 1s star
                remove = effects[x].timer.percentElapsedTime(1000) == 1.0;
                XY normPosition2 = { g_windowW * ((effects[x].pos.x + 15) / 960.0), g_windowH * ((effects[x].pos.y - 15) / 960.0) };
                XY normPosition3 = { g_windowW * ((effects[x].pos.x - 15) / 960.0), g_windowH * ((effects[x].pos.y + 15) / 960.0) };
                SDL_SetRenderDrawColor(g_rd, vfxColor.r, vfxColor.g, vfxColor.b, 0x50 - 0x50 * effects[x].timer.percentElapsedTime(1000));
                drawArcLine(normPosition, normPosition2, 1.0 - XM1PW3P1(effects[x].timer.percentElapsedTime(1000)));
                drawArcLine(normPosition, normPosition3, 1.0 - XM1PW3P1(effects[x].timer.percentElapsedTime(1000)));
            }
                break;
            case 5:
            {
                //short 0.6s diamond
                remove = effects[x].timer.percentElapsedTime(600) == 1.0;
                XY posLeft = normPosition;
                XY posRight = { g_windowW * ((effects[x].pos.x + 30) / 960.0), g_windowH * ((effects[x].pos.y) / 960.0) };
                XY posUp = { g_windowW * ((effects[x].pos.x + 15) / 960.0), g_windowH * ((effects[x].pos.y - 12) / 960.0) };
                XY posDown = { g_windowW * ((effects[x].pos.x + 15) / 960.0), g_windowH * ((effects[x].pos.y + 12) / 960.0) };
                SDL_SetRenderDrawColor(g_rd, vfxColor.r, vfxColor.g, vfxColor.b, 0x24 - 0x24 * effects[x].timer.percentElapsedTime(600));
                drawArcLine(posLeft, posUp, 1.0 - XM1PW3P1(effects[x].timer.percentElapsedTime(600)));
                drawArcLine(posLeft, posDown, 1.0 - XM1PW3P1(effects[x].timer.percentElapsedTime(600)));
                drawArcLine(posRight, posUp, 1.0 - XM1PW3P1(effects[x].timer.percentElapsedTime(600)));
                drawArcLine(posRight, posDown, 1.0 - XM1PW3P1(effects[x].timer.percentElapsedTime(600)));
            }
                break;
            case 6:
            {
                //long 1.3s big diamond
                remove = effects[x].timer.percentElapsedTime(1300) == 1.0;
                XY posLeft = normPosition;
                XY posRight = { g_windowW * ((effects[x].pos.x + 60) / 960.0), g_windowH * ((effects[x].pos.y) / 960.0) };
                XY posUp = { g_windowW * ((effects[x].pos.x + 30) / 960.0), g_windowH * ((effects[x].pos.y - 24) / 960.0) };
                XY posDown = { g_windowW * ((effects[x].pos.x + 30) / 960.0), g_windowH * ((effects[x].pos.y + 24) / 960.0) };
                SDL_SetRenderDrawColor(g_rd, vfxColor.r, vfxColor.g, vfxColor.b, 0x19 - 0x19 * effects[x].timer.percentElapsedTime(1300));
                drawArcLine(posLeft, posUp, 1.0 - XM1PW3P1(effects[x].timer.percentElapsedTime(1300)));
                drawArcLine(posLeft, posDown, 1.0 - XM1PW3P1(effects[x].timer.percentElapsedTime(1300)));
                drawArcLine(posRight, posUp, 1.0 - XM1PW3P1(effects[x].timer.percentElapsedTime(1300)));
                drawArcLine(posRight, posDown, 1.0 - XM1PW3P1(effects[x].timer.percentElapsedTime(1300)));
            }
                break;
        }
        if (remove) {
            effects.erase(effects.begin() + x);
            x--;
            continue;
        }
    }

    if (g_config.vfxEnabled && g_config.checkUpdates && g_config.animatedBackground != 0) {
        renderBGStars();
    }

    auto timeNow = std::chrono::system_clock::now();
    std::tm tmNow = getLocalTime();

    int yearNow = tmNow.tm_year + 1900;
    int monthNow = tmNow.tm_mon;
    int dayNow = tmNow.tm_mday;

    int hourNow = tmNow.tm_hour;
    int minuteNow = tmNow.tm_min;
    int secondNow = tmNow.tm_sec;
    int msNow = std::chrono::duration_cast<std::chrono::milliseconds>(timeNow.time_since_epoch()).count() % 1000;

    int xOrigin = g_windowW - 10;
    int yOrigin = 40;

    static SDL_Color hourColor = visualConfigColor("launchpad/hours_color");
    static SDL_Color minuteColor = visualConfigColor("launchpad/minutes_color");
    static SDL_Color secondColor = visualConfigColor("launchpad/seconds_color");

    //draw hour lines
    double sep = (g_windowH - (60 + yOrigin)) / (23.0);
    for (int x = 0; x < 24; x++) {
        XY lineP1 = { xOrigin, yOrigin + x * sep };
        XY lineP2 = { xOrigin - g_windowW/32, yOrigin + x * sep };

        SDL_SetRenderDrawColor(g_rd, hourColor.r, hourColor.g, hourColor.b, 0x20);
        drawLine(lineP1, lineP2, 1.0);

        if (x == hourNow) {
            //progress line
            SDL_SetRenderDrawColor(g_rd, hourColor.r, hourColor.g, hourColor.b, 0x42);
            drawLine(lineP1, lineP2, (minuteNow / 60.0));
        }
        
        else if (x < hourNow) {
            SDL_SetRenderDrawColor(g_rd, hourColor.r, hourColor.g, hourColor.b, 0x29);
            drawLine(lineP1, lineP2, 1.0);
        }
    }

    //draw minute lines
    xOrigin -= g_windowW / 32 + 20;
    sep = (g_windowH - (60 + yOrigin)) / (59.0);
    for (int x = 0; x < 60; x++) {
        XY lineP1 = { xOrigin, yOrigin + x * sep };
        XY lineP2 = { xOrigin - g_windowW / 20, yOrigin + x * sep };
        if (x % 2) {
            lineP1 = xyAdd(lineP1, { -20, 0 });
            lineP2 = xyAdd(lineP2, { -20, 0 });
            XY t = lineP1;
            lineP1 = lineP2;
            lineP2 = t;
        }

        SDL_SetRenderDrawColor(g_rd, minuteColor.r, minuteColor.g, minuteColor.b, 0x1A);
        drawLine(lineP1, lineP2, 1.0);

        if (x == minuteNow) {
            //progress line
            SDL_SetRenderDrawColor(g_rd, minuteColor.r, minuteColor.g, minuteColor.b, 0x39);
            drawLine(lineP1, lineP2, (secondNow / 60.0));
        }
        else if (x < minuteNow) {
            SDL_SetRenderDrawColor(g_rd, minuteColor.r, minuteColor.g, minuteColor.b, 0x20);
            drawLine(lineP1, lineP2, 1.0);
        }
    }

    //draw second lines
    xOrigin -= g_windowW / 20 + 20 + 20;
    sep = (g_windowH - (60 + yOrigin)) / (59.0);
    for (int x = 0; x < 60; x++) {
        XY lineP1 = { xOrigin, yOrigin + x * sep };
        XY lineP2 = { xOrigin - g_windowW / 16, yOrigin + x * sep };
        if (x % 2) {
            lineP1 = xyAdd(lineP1, { -40, 0 });
            lineP2 = xyAdd(lineP2, { -40, 0 });
            XY t = lineP1;
            lineP1 = lineP2;
            lineP2 = t;
        }

        SDL_SetRenderDrawColor(g_rd, secondColor.r, secondColor.g, secondColor.b, 0x13);
        drawLine(lineP1, lineP2, 1.0);

        if (x == secondNow) {
            //progress line
            SDL_SetRenderDrawColor(g_rd, secondColor.r, secondColor.g, secondColor.b, 0x2F);
            drawLine(lineP1, lineP2, XM1PW3P1(msNow / 1000.0));
        }
        else if (x < secondNow) {
            SDL_SetRenderDrawColor(g_rd, secondColor.r, secondColor.g, secondColor.b, 0x1A);
            drawLine(lineP1, lineP2, 1.0);
        }
    }

    //g_fnt->RenderString(frmt("{:04}-{:02}-{:02}", yearNow, monthNow, dayNow), g_windowW - 120, g_windowH - 90, SDL_Color{255,255,255,0x50});
    //g_fnt->RenderString(frmt("{:02}:{:02}:{:02}", hourNow, minuteNow, secondNow), g_windowW - 120, g_windowH - 70, SDL_Color{255,255,255,0x50});
}

void StartScreen::renderBGStars()
{
    static SDL_Color starColor = visualConfigColor("launchpad/stars_color");
    int i = 0;
    for (LaunchpadBGStar& star : stars) {
        int sizePlus1 = star.size + 1;
        XY realPosition = bgSpaceTransform(star.pos);
        XY endPos = bgSpaceTransform(xyAdd(star.pos, { 2* sizePlus1,2* sizePlus1 }));

        const int blinkDistance = 12 * sizePlus1;
        XY center = {star.pos.x + 1, star.pos.y + 1};
        XY centerInBgSpace = bgSpaceTransform(center);
        XY pUR = bgSpaceTransform(xyAdd(center, { blinkDistance, -blinkDistance }));
        XY pUL = bgSpaceTransform(xyAdd(center, { -blinkDistance, -blinkDistance }));
        XY pLL = bgSpaceTransform(xyAdd(center, { -blinkDistance, blinkDistance }));
        XY pLR = bgSpaceTransform(xyAdd(center, { blinkDistance, blinkDistance }));

        double blinkTimer = star.timer.percentLoopingTime(1100 + 400*sizePlus1, -star.blinkOffset);
        u8 alpha = 0x20 + star.opacity * (1.0 - blinkTimer);
        switch (star.size) {
            case 0:
                SDL_SetRenderDrawColor(g_rd, starColor.r, starColor.g, starColor.b, alpha);
                drawArcLine(realPosition, endPos, XM1PW3P1(star.timer.percentElapsedTime(1000)));

                SDL_SetRenderDrawColor(g_rd, starColor.r, starColor.g, starColor.b, alpha / 2);
                drawArcLine(pUR, centerInBgSpace, 1.0 - XM1PW3P1(dxmin(blinkTimer, 0.3) / 0.3));
                drawArcLine(pLL, centerInBgSpace, 1.0 - XM1PW3P1(dxmin(blinkTimer, 0.3) / 0.3));
                break;
            case 1:
                SDL_SetRenderDrawColor(g_rd, starColor.r, starColor.g, starColor.b, alpha);
                drawArcLine(realPosition, endPos, XM1PW3P1(star.timer.percentElapsedTime(1000)));

                {
                    XY pURx2 = bgSpaceTransform(xyAdd(center, { blinkDistance*2, -blinkDistance*2 }));
                    XY pLLx2 = bgSpaceTransform(xyAdd(center, { -blinkDistance*2, blinkDistance*2 }));

                    SDL_SetRenderDrawColor(g_rd, starColor.r, starColor.g, starColor.b, alpha);
                    drawArcLine(pURx2, centerInBgSpace, 1.0 - XM1PW3P1(dxmin(blinkTimer, 0.6) / 0.6));
                    drawArcLine(pLLx2, centerInBgSpace, 1.0 - XM1PW3P1(dxmin(blinkTimer, 0.6) / 0.6));
                }

                SDL_SetRenderDrawColor(g_rd, starColor.r, starColor.g, starColor.b, alpha/3*2);
                drawArcLine(pUR, pUL, 1.0 - XM1PW3P1(dxmin(blinkTimer, 0.3) / 0.3));
                drawArcLine(pLL, pUL, 1.0 - XM1PW3P1(dxmin(blinkTimer, 0.3) / 0.3));
                drawArcLine(pLL, pLR, 1.0 - XM1PW3P1(dxmin(blinkTimer, 0.3) / 0.3));
                drawArcLine(pUR, pLR, 1.0 - XM1PW3P1(dxmin(blinkTimer, 0.3) / 0.3));
                break;
        }
        i++;
    }
}

void StartScreen::renderFeaturedImages()
{
    if (g_config.showFeaturedUGC && g_featuredImagesLoaded && !g_featured.empty()) {
        featuredImagesTimer.startIfNotStarted();

        static VisualConfigColor textColor = VisualConfigColor("ui/label/color");
        SDL_Color textColor127 = textColor, 
            textColor180 = textColor, 
            textColor220 = textColor;
        textColor127.a = 127;
        textColor180.a = 127;
        textColor220.a = 220;

        const int featuredImageAppearTime = 10000;
        double percentElapsed = featuredImagesTimer.percentElapsedTime(featuredImageAppearTime);
        if (percentElapsed >= 1.0) {
            featuredCurrentImage++;
            featuredCurrentImage %= g_featured.size();
            featuredImagesTimer.start();
            featuredImageHoverTimer.stop();
        }
        featuredCurrentImage %= g_featured.size();

        bool compactLayout = true;
        XY origin = { newImagePanel->getDimensions().x + newImagePanel->position.x + 20, UISCALED(330) };
        XY targetSize = { 400, 256 };

        if (g_windowW >= UISCALED(630 + 400) + newImagePanel->getDimensions().x) {
            compactLayout = false;
            origin = { newImagePanel->getDimensions().x + UISCALED(630 + 30) + newImagePanel->position.x, newImagePanel->position.y };
            targetSize = { 512, 512 };
        }

        g_fnt->RenderString("Featured", origin.x, origin.y, textColor, UISCALED(22));
        origin.y += UISCALED(26);
        if (g_motd != "") {
            g_fnt->RenderString(g_motd, origin.x, origin.y, textColor127, UISCALED(16));
            origin.y += UISCALED(24);
        }
        if (!g_featured.empty()) {
            auto& feat = g_featured[featuredCurrentImage];

            Layer* ll = feat.image;
            XY imgSize = { ll->w, ll->h };

            SDL_Rect clipRect = { 0,0,imgSize.x, imgSize.y };
            
            if (imgSize.x > targetSize.x || imgSize.y > targetSize.y) {
                //auto fit = fitInside({ 0,0,targetSize.x, targetSize.y }, { 0,0,imgSize.x, imgSize.y });
                imgSize = {ixmin(targetSize.x, imgSize.x), ixmin(targetSize.y, imgSize.y)}; //{ fit.w, fit.h };
                clipRect = { ll->w/2-imgSize.x/2, ll->h/2-imgSize.y/2, imgSize.x, imgSize.y };
            }
            else if (imgSize.x <= targetSize.x / 4 && imgSize.y <= targetSize.y / 4) {
                imgSize = { imgSize.x * 4, imgSize.y * 4 };
            }
            else if (imgSize.x <= targetSize.x / 2 && imgSize.y <= targetSize.y / 2) {
                imgSize = { imgSize.x * 2, imgSize.y * 2 };
            }

            SDL_Rect imgRect = { origin.x, origin.y, imgSize.x, imgSize.y };
            ll->render(imgRect, clipRect);
            SDL_SetRenderDrawColor(g_rd, textColor.r, textColor.g, textColor.b, 80);
            SDL_RenderDrawRect(g_rd, &imgRect);

            //render hovered image
            if (pointInBox({ g_mouseX, g_mouseY }, imgRect) && !g_currentWindow->hasPopupsOpen()) {
                featuredImageHoverTimer.startIfNotStarted();
                double hoverTimer = XM1PW3P1(featuredImageHoverTimer.percentElapsedTime(600));
                postWidgetsRenderQueue.enqueue([ll, imgRect, hoverTimer]() {
                    SDL_SetRenderDrawColor(g_rd, 0, 0, 0, (u8)(180 * hoverTimer));
                    SDL_RenderFillRect(g_rd, (SDL_Rect*)NULL);

                    SDL_Rect clipRect = { 0,0,ll->w, (int)(ll->h * hoverTimer) };

                    SDL_Rect fullRect = imgRect;
                    fullRect.w = ll->w;
                    fullRect.h = ll->h;

                    if (ll->w < g_windowW / 2.5f && ll->h < g_windowH / 2.5f) {
                        fullRect.w *= 2;
                        fullRect.h *= 2;
                    }

                    fullRect.h *= hoverTimer;
                    if (fullRect.x + fullRect.w > g_windowW) {
                        fullRect.x = ixmax(0, g_windowW - fullRect.w);
                    }
                    if (fullRect.y + fullRect.h > g_windowH) {
                        fullRect.y = ixmax(0, g_windowH - fullRect.h);
                    }
                    ll->render(fullRect, clipRect, 255);

                    SDL_SetRenderDrawColor(g_rd, textColor.r, textColor.g, textColor.b, 80);
                    SDL_RenderDrawRect(g_rd, &fullRect);
                });
            }
            else {
                featuredImageHoverTimer.stop();
            }

            SDL_Rect timeBarRect = imgRect;
            timeBarRect.h = 3;
            timeBarRect.y += imgRect.h;
            timeBarRect.w *= percentElapsed;
            if (g_featured.size() > 0) {
                SDL_SetRenderDrawColor(g_rd, textColor.r, textColor.g, textColor.b, 120);
                SDL_RenderFillRect(g_rd, &timeBarRect);
            }

            g_fnt->RenderString(frmt("{}/{}", featuredCurrentImage + 1, g_featured.size()), timeBarRect.x + imgRect.w + 2, timeBarRect.y - UISCALED(22), textColor127, UISCALED(18));

            if (compactLayout) {
                origin.x += imgRect.w + UISCALED(10);
            }
            else {
                origin.y += imgRect.h + UISCALED(4);
            }
            XY ep = origin;
            ep = g_fnt->RenderString(feat.title + " ", origin.x, origin.y, textColor220, UISCALED(18));
            origin.y += UISCALED(20);
            if (feat.artistName != "") {
                g_fnt->RenderString(frmt("by {}", feat.artistName), origin.x, origin.y, textColor180, UISCALED(14));
                origin.y += UISCALED(18);
            }
            if (feat.artistLinks != "") {
                g_fnt->RenderString(feat.artistLinks, origin.x, origin.y, textColor127, UISCALED(12));
                origin.y += UISCALED(16);
            }
        }
    }
}

void StartScreen::openImageLoadDialog()
{
    PopupFilePicker::PlatformAnyImageImportDialog(this, TL("vsp.popup.openimage"), 0, true);
}

void StartScreen::openImagePreprocessDialog()
{
    PopupFilePicker::PlatformAnyImageImportDialog(this, TL("vsp.popup.preprocessimage"), 1, true);
}

void StartScreen::promptOpenFromURL()
{
    PopupTextBox* urlPrompt = new PopupTextBox(TL("vsp.launchpad.popup.openfromurl"), TL("vsp.launchpad.popup.openfromurl.desc"));
    urlPrompt->onTextInputConfirmedCallback = [this](PopupTextBox*, std::string url) {
        if (stringStartsWithIgnoreCase(url, "http://")
            || stringStartsWithIgnoreCase(url, "https://")) {
            tryLoadURL(url);
        }
        else {
            g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.launchpad.error.badurl")));
        }
    };
    g_addPopup(urlPrompt);
}

void StartScreen::checkAndPromptCrashSaves()
{
    std::filesystem::path configPath = platformEnsureDirAndGetConfigFilePath();
    auto crashSavesPath = configPath / "crashsaves.txt";
    if (std::filesystem::exists(crashSavesPath)) {
        PopupYesNo* popup = new PopupYesNo(TL("vsp.launchpad.popup.crashsaves"), TL("vsp.launchpad.popup.crashsaves.desc"));
        popup->onFinishCallback = [crashSavesPath](PopupYesNo* p, bool yes) {
            try {
                if (yes) {
                    std::ifstream crashSavesFile(crashSavesPath);
                    std::vector<MainEditor*> sessions;
                    std::string line;
                    while (std::getline(crashSavesFile, line)) {
                        std::string path = line;

                        MainEditor* newSession = loadAnyIntoSession(path);
                        if (newSession != NULL) {
                            sessions.push_back(newSession);
                        }
                        else {
                            logerr(frmt("Failed to open: {}", path));
                        }
                    }
                    crashSavesFile.close();

                    for (MainEditor* session : sessions) {
                        g_addScreen(session);
                    }
                }
                std::filesystem::remove(crashSavesPath);
            }
            catch (std::exception& e) {
                logerr(frmt("Error in crashsave prompt:\n {}", e.what()));
            }
        };
        g_addPopup(popup);
    }
}

void StartScreen::promptConnectToNetworkCanvas(std::string ip, std::string port)
{
    VSPWindow* thisWindow = g_currentWindow;
    PopupSetupNetworkCanvas* prompt = new PopupSetupNetworkCanvas(TL("vsp.launchpad.popup.connectcollab"), TL("vsp.launchpad.popup.connectcollab.desc"));
    prompt->textboxIP->setText(ip);
    prompt->textboxPort->setText(port);
    prompt->onInputConfirmCallback = [thisWindow](PopupSetupNetworkCanvas*, PopupSetNetworkCanvasData input) {
        g_startNewOperation([input, thisWindow](OperationProgressReport* report) {

            report->enterSection("Connecting...");

            report->enterSection("Resolving hostname");
            NetSocket* s = input.netIf->createClient(input.ip, input.port);
            if (s != NULL) {
                g_startNewMainThreadOperation([input, s, thisWindow]() {
                    g_addScreenToWindow(thisWindow, new NetworkCanvasMainEditor(frmt("{} :{}", input.ip, input.port), input, s));
                });
            } else {
                g_addNotificationFromThread(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.launchpad.error.connectfail")));
            }
        });
    };
    g_addPopup(prompt);
}

void StartScreen::tryLoadURL(std::string url)
{
    g_startNewOperation([url]() {
        try {
            std::vector<u8> data = platformFetchBinFile(url);
            PlatformNativePathString temp = newTempFile();
            FILE* f = platformOpenFile(temp, PlatformFileModeWB);
            if (f == NULL) {
                logerr("failed to open temp file");
                throw std::runtime_error("Failed to open temporary file for writing");
            }
            fwrite(data.data(), 1, data.size(), f);
            fclose(f);
            

            g_startNewMainThreadOperation([temp]() {
                DoOnReturn a([temp]() { std::filesystem::remove(temp); });

                void* importedData = NULL;
                bool importedDataIsSession = false;
                for (auto& importer : g_fileImporters) {
                    if (importer->hasCheckFunction() && importer->canImport(temp)) {
                        importedData = importer->importData(temp, g_printOnlyProgressReport);
                        if (importedData != NULL) {
                            importedDataIsSession = importer->importsWholeSession();
                            break;
                        }
                    }
                }

                if (importedData == NULL) {
                    g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.cmn.error.unsupportedformat")));
                }
                else {
                    MainEditor* outSession = NULL;
                    if (importedDataIsSession) {
                        outSession = (MainEditor*)importedData;
                    }
                    else {
                        Layer* nlayer = (Layer*)importedData;
                        outSession = nlayer->isPalettized ? new MainEditorPalettized((LayerPalettized*)nlayer)
                                     : new MainEditor(nlayer);
                    }
                    g_addScreen(outSession);
                }
            });

        }
        catch (std::exception& e) {
            g_startNewMainThreadOperation([url, e]() {
                g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.launchpad.error.urlfetchfail")));
                logerr(frmt("Failed to fetch URL {}\n {}", url, e.what()));
            });
        }
    });
}

void StartScreen::tryLoadFile(std::string path)
{
    VSPWindow* thisWindow = g_currentWindow;
    g_startNewOperation([thisWindow, path](OperationProgressReport* report) {
        MainEditor* newSession = loadAnyIntoSession(path, NULL, report);
        if (newSession != NULL) {
            g_startNewMainThreadOperation([thisWindow, newSession, path]() {
                g_addScreenToWindow(thisWindow, newSession);
                g_tryPushLastFilePath(path);
            });
        }
        else {
            g_addNotificationFromThread(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.cmn.error.fileloadfail")));
        }
    });
}

void StartScreen::tryOpenImageFromClipboard()
{
    Layer* l = platformGetImageFromClipboard();
    if (l != NULL) {
        g_addScreen(new MainEditor(l));
    }
    else {
        char* clipboard = SDL_GetClipboardText();
        Layer* foundLayer = NULL;
        if (clipboard != NULL) {
            std::string clipboardText = clipboard;
            //base64 png
            if (clipboardText.size() > 0) {
                if (clipboardText.find("iVBO") != std::string::npos) {
                    foundLayer = readPNGFromBase64String(clipboardText);
                }
            }
        }

        if (foundLayer != NULL) {
            g_addScreen(foundLayer->isPalettized ? new MainEditorPalettized((LayerPalettized*)foundLayer) : new MainEditor(foundLayer));
        }
        else {
            g_addNotification(ErrorNotification(TL("vsp.cmn.error"), TL("vsp.launchpad.error.clipboard_no_image")));
        }
        SDL_free(clipboard);
    }
}

void StartScreen::updateCheckFinished()
{
    if (g_config.checkUpdates && updateCheckComplete && !updateCheckFailed && latestHash == GIT_HASH) {
        loginfo(frmt("Latest version: {}", latestHash));
    }
    genBGStars();
    updateCheckTimer.start();
}

void StartScreen::genBGStars() {
    stars.clear();
    const int groupSize = 35;
    int smallStars = githubStars;
    int bigStars = ixmax(0, smallStars - groupSize/2) / groupSize;
    smallStars -= bigStars * groupSize;

    loginfo(frmt("BG star count: {}, {}", smallStars, bigStars));

    for (int x = 0; x < ixmin(bigStars, 100); x++) {
        LaunchpadBGStar s = {
            XY{ randomInt(0, 960), randomInt(0,960) },
            1,
            randomInt(0x60,0xa0),
            randomInt(0, 1400),
        };
        stars.push_back(s);
        stars.back().timer.start();
    }

    for (int x = 0; x < ixmin(smallStars, 100); x++) {
        LaunchpadBGStar s = {
            XY{ randomInt(0, 960), randomInt(0,960) },
            0,
            randomInt(0x60,0xa0),
            randomInt(0, 1400),
        };
        stars.push_back(s);
        stars.back().timer.start();
    }
}

XY StartScreen::bgSpaceTransform(XY p)
{
    return XY {
        (int)((p.x / 960.0f) * g_windowW),
        (int)((p.y / 960.0f) * g_windowH)
    };
}

PanelNewImage::PanelNewImage()
{
    XY initialOrigin = { 10,75 };
    sizeToContent = true;
    subWidgets.addDrawable(new UILabel(TL("vsp.launchpad.newimage"), { 0,0 }, 22));

    newImageTabs = new TabbedView({ 
        { TL("vsp.launchpad.tab.pixeldim"), g_iconMenuPxDim },
        { TL("vsp.launchpad.tab.spritesheet"), g_iconMenuSpritesheet },
        { TL("vsp.launchpad.tab.templates"), g_iconMenuTemplates } 
    }, 180);
    newImageTabs->position = XY{ 0, 35 };
    subWidgets.addDrawable(newImageTabs);


    //tab 0
    tab0TextFieldW = new UINumberInputField(&newImgSizeTab0.x);
    tab0TextFieldH = new UINumberInputField(&newImgSizeTab0.y);

    tab0TextFieldW->wxWidth = tab0TextFieldH->wxWidth = 200;

    tab0TextFieldW->onTextChangedConfirmCallback = tab0TextFieldH->onTextChangedConfirmCallback = 
        [this](UITextField*, std::string s) { rgbTabCreateButtons[0]->click(); };

    tab0TextFieldW->validateFunction = tab0TextFieldH->validateFunction = 
        [](int v) { return v > 0; };

    HAlign* align = new HAlign();

    UIStackPanel* wOptions = 
        UIStackPanel::Horizontal(2, {
            new UILabel(TL("vsp.cmn.width")),
            Panel::Space(4,1),
            align->alignPoint(),
            tab0TextFieldW
        });
    UIStackPanel* hOptions = 
        UIStackPanel::Horizontal(2, {
            new UILabel(TL("vsp.cmn.height")),
            Panel::Space(4,1),
            align->alignPoint(),
            tab0TextFieldH
        });
    wOptions->recalculateLayout();
    hOptions->recalculateLayout();
    newImageTabs->tabs[0].add(UIStackPanel::Vertical(5, {
        wOptions,
        hOptions
    }, {0, 10}));


    //tab 1
    tab1TextFieldCW = new UINumberInputField(&newImgCellSizeTab1.x);
    tab1TextFieldCWX = new UINumberInputField(&newImgCellCountTab1.x);
    tab1TextFieldCH = new UINumberInputField(&newImgCellSizeTab1.y);
    tab1TextFieldCHX = new UINumberInputField(&newImgCellCountTab1.y);

    tab1TextFieldCW->wxWidth = tab1TextFieldCH->wxWidth = 160;
    tab1TextFieldCWX->wxWidth = tab1TextFieldCHX->wxWidth = 40;

    tab1TextFieldCW->onTextChangedConfirmCallback = 
        tab1TextFieldCWX->onTextChangedConfirmCallback = 
        tab1TextFieldCH->onTextChangedConfirmCallback = 
        tab1TextFieldCHX->onTextChangedConfirmCallback = [this](UITextField*, std::string s) { rgbTabCreateButtons[1]->click(); };

    tab1TextFieldCW->validateFunction = 
        tab1TextFieldCWX->validateFunction = 
        tab1TextFieldCH->validateFunction = 
        tab1TextFieldCHX->validateFunction = [](int v) { return v > 0; };

    align = new HAlign();
    auto* cellWOptions =
        UIStackPanel::Horizontal(2, {
            new UILabel(TL("vsp.launchpad.tab.cellw")),
            Panel::Space(4,1),
            align->alignPoint(),
            tab1TextFieldCW,
            new UILabel("x"),
            tab1TextFieldCWX
        });
    auto* cellHOptions = 
        UIStackPanel::Horizontal(2, {
            new UILabel(TL("vsp.launchpad.tab.cellh")),
            Panel::Space(4,1),
            align->alignPoint(),
            tab1TextFieldCH,
            new UILabel("x"),
            tab1TextFieldCHX
        });
    cellWOptions->recalculateLayout();
    cellHOptions->recalculateLayout();

    newImageTabs->tabs[1].add(UIStackPanel::Vertical(5, {
        cellWOptions,
        cellHOptions
    }, {0,10}));


    templatesPanel = new ScrollingPanel();
    templatesPanel->position = XY{ 40, 5 };
    //templatesPanel->text = TL("vsp.launchpad.tab.picktemplate");
    templatesPanel->wxWidth = 480;
    templatesPanel->wxHeight = 300;
    templatesPanel->takeMouseWheelEvents = false;
    newImageTabs->tabs[2].add(templatesPanel);
    populateTemplatesPanel();

    std::vector<std::string> palettes;
    for (auto& pal : g_loadedPalettes) {
        palettes.push_back(pal->getID());
    }

    for (int x = 0; x < 2; x++) {

        newImageTabs->tabs[x].add(new UILabel(TL("vsp.launchpad.tab.rgbfill"), { 30,100 }));

        UIColorInputField* rgbFillField = new UIColorInputField(true);
        rgbFillField->setColor(0);
        rgbFillField->position = { 110,100 };
        rgbFillField->button->wxWidth = 80;
        newImageTabs->tabs[x].add(rgbFillField);

        UIButton* buttonNewImageRGB = new UIButton();
        buttonNewImageRGB->onClickCallback = [this, rgbFillField](UIButton*) { newRGBSession(rgbFillField->getColor()); };
        buttonNewImageRGB->position = XY{ 30,140 };
        buttonNewImageRGB->wxWidth = 160;
        buttonNewImageRGB->text = TL("vsp.launchpad.tab.creatergb");
        buttonNewImageRGB->tooltip = TL("vsp.launchpad.tab.creatergb.tooltip");
        newImageTabs->tabs[x].add(buttonNewImageRGB);

        rgbTabCreateButtons[x] = buttonNewImageRGB;

        UIDropdown* palettePicker = new UIDropdown(palettes);
        palettePicker->customButtonGenFunction = [](std::string name, int index) {
            IPalette* p = g_paletteByID(name);
            PaletteButton* ret = new PaletteButton(p != NULL ? p->toFlatColorValues() : std::vector<u32>{}, 36);
            ret->text = name;
            ret->wxWidth = 300;
            ret->wxHeight = 70;
            return ret;
        };
        palettePicker->text = PALETTE_DEFAULT;
        palettePicker->position = XY{ 230, 100 };
        palettePicker->wxWidth = 300;
        palettePicker->wxHeight = 30;
        palettePicker->setTextToSelectedItem = true;
        newImageTabs->tabs[x].add(palettePicker);

        UIButton* buttonNewImagePalettized = new UIButton();
        buttonNewImagePalettized->onClickCallback = [this, palettePicker](UIButton*) { newIndexedSession(palettePicker->text); };
        buttonNewImagePalettized->position = XY{ 230,140 };
        buttonNewImagePalettized->wxWidth = 200;
        buttonNewImagePalettized->text = TL("vsp.launchpad.tab.createindexed");
        buttonNewImagePalettized->tooltip = TL("vsp.launchpad.tab.createindexed.tooltip");
        newImageTabs->tabs[x].add(buttonNewImagePalettized);
    }
}

ButtonLaunchpadLastFile::ButtonLaunchpadLastFile(std::string file)
{
    setTargetFilePath(convertStringOnWin32(file));
    fullPath = file;
    fileName = fileNameFromPath(fullPath);
    path = fullPath.substr(0, fullPath.size() - fileName.size());
    try {
        size = fileExists ? bytesToFriendlyString(std::filesystem::file_size(convertStringOnWin32(fullPath))) : "";
    }
    catch (std::exception&) {}

    tooltip = fullPath;
    /*std::string s = fullPath;
    bool ellipsis = false;
    const int maxW = 600;
    while (s.size() > 3 && g_fnt->StatStringDimensions(s).x > maxW) {
        s = s.substr(1);
        ellipsis = true;
    }
    if (ellipsis) {
        s = "..." + s;
    }*/
    XY textDim = xyAdd({ 10, 0 }, g_fnt->StatStringDimensions(fileName));
    text = fileName;
    wxWidth = textDim.x;
}

void ButtonLaunchpadLastFile::renderText(XY pos)
{
    static SDL_Color fileNotFoundColor = visualConfigColor("launchpad/last_open_files/not_found");

    SDL_Color textColor = focused ? colorTextFocused : colorTextUnfocused;

    SDL_Color col2 = textColor, col3 = textColor;
    col2.a = 120;
    col3.a = 180;

    int textX = pos.x + UISCALED(5);

    XY textEP = g_fnt->RenderString(text, textX, pos.y + 2, fileExists ? textColor : fileNotFoundColor, fontSize);
    g_fnt->RenderString(path, pos.x+wxWidth + UISCALED(3), pos.y - 3, col2, UISCALED(14));
    g_fnt->RenderString(size, pos.x+wxWidth + UISCALED(3), pos.y + UISCALED(11), col3, UISCALED(14));
}
