#pragma once
#include <mutex>
#include <thread>

#include "globals.h"
#include "BaseScreen.h"
#include "splitsession.h"
#include "network.h"
#include "Layer.h"
#include "Canvas.h"
#include "EventCallbackListener.h"
#include "operation_queue.h"
#include "Panel.h"
#include "PanelUserInteractable.h"
#include "ScreenWideNavBar.h"
#include "IEditorColorPicker.h"
#include "UIAnchorSelect.h"
#include "ParameterStore.h"
#include "git.h"

struct NET_StreamSocket;

enum EditorUnsavedChanges : int { 
    NO_UNSAVED_CHANGES = 0, 
    CHANGES_RECOVERY_AUTOSAVED = 1, 
    HAS_UNSAVED_CHANGES = 2 
};

enum MainEditorCommentMode : int { 
    COMMENTMODE_HIDE_ALL = 0, 
    COMMENTMODE_SHOW_HOVERED = 1, 
    COMMENTMODE_SHOW_ALL = 2 
};

enum GuidelineDisplayMode : int { 
    GUIDELINE_HIDE_ALL = 0, 
    GUIDELINE_SHOW_COLORED = 1, 
    GUIDELINE_SHOW_PRIMARYCOLOR = 2 
};

enum EditorTouchMode : int { 
    TOUCHMODE_PAN = 0, 
    TOUCHMODE_LEFTCLICK = 1, 
    TOUCHMODE_RIGHTCLICK = 2, 
    TOUCHMODE_MAX 
};

struct BlendModeOperation {
    BlendMode type;
    std::string nameTLKey;
    std::function<u32(u32, u32)> blendFunction = NULL;
};

//these must be in the order of the enum (optimization)
static std::vector<BlendModeOperation> blendOperations = {
    {BLENDMODE_REPLACE, "vsp.maineditor.blendmode.replace", [](u32 bottom, u32 top) { return top; }},
    {BLENDMODE_OVERLAY, "vsp.maineditor.blendmode.overlay", [](u32 bottom, u32 top) { return alphaBlend(bottom, top); }},
    {BLENDMODE_ADD, "vsp.maineditor.blendmode.add", [](u32 bottom, u32 top) { return alphaAdd(bottom, top); }},
    {BLENDMODE_MULTIPLY, "vsp.maineditor.blendmode.multiply", [](u32 bottom, u32 top) { return alphaMultiply(bottom, top); }}
};

struct NamedEditorOperation {
    std::string name;
    std::function<void(MainEditor*)> function;
};
inline std::vector<NamedEditorOperation> externalEditorActions;

struct CommentData {
    XY position;
    std::string data;
    Timer64 animTimer;
    bool hovered = false;
};

class Guideline {
public:
    bool vertical;
    int position;

    std::string Serialize() { return frmt("{}-{}", vertical ? "v" : "h", position); }
    static Guideline Deserialize(std::string str) {
        Guideline g;
        auto splt = splitString(str, '-');
        if (splt.size() != 2) {
            throw std::runtime_error("Invalid guideline string");
        } else {
            g.vertical = (splt[0] == "v");
            g.position = std::stoi(splt[1]);
            return g;
        }
    }
};

#define FRAGMENT_DIRECTION_UP 0b0001
#define FRAGMENT_DIRECTION_DOWN 0b0010
#define FRAGMENT_DIRECTION_LEFT 0b0100
#define FRAGMENT_DIRECTION_RIGHT 0b1000
struct IsolatedFragmentPoint {
    XY onCanvasPixelPosition;
    u8 directions = 0;
    u8 directions2x = 0;
    u8 directions4x = 0;
};

struct NetworkCanvasClientInfo {
    u32 uid = -1;
    std::string clientName = "User";
    std::string clientIP = "??";
    XY cursorPosition = {0, 0};
    u64 lastReportTime = 0;
    u32 clientColor = 0xC0E1FF;
    bool chatTyping = false;
    int activeFrame = 0;

    // host hints
    bool hostKick = false;
};

struct NetworkCanvasChatMessage {
    std::string fromName;
    u32 fromColor = 0xFFFFFF;
    std::string message;
    u32 messageColor = 0xFFFFFF;
    u64 timestamp = 0;
};
class NetworkCanvasChatState {
public:
    std::mutex messagesMutex;
    std::vector<NetworkCanvasChatMessage> messages;
    std::atomic<u32> messagesState = 0;

    virtual ~NetworkCanvasChatState() = default;

    void fromJson(std::string jsonStr);
};
class NetworkCanvasChatHostState : public NetworkCanvasChatState {
protected:
    void nextState() { messagesState++; }

public:
    void newMessage(NetworkCanvasChatMessage msg);
    std::string toJson();
};

class Frame {
public:
    std::vector<Layer*> layers;
    int activeLayer = 0;
    std::vector<CommentData> comments;

    Frame() {}
    Frame(std::vector<Layer*> l) : layers(l) {}

    ~Frame() {
        for (Layer* l : layers) {
            delete l;
        }
    }

    Frame* copy() {
        Frame* f = new Frame();
        *f = *this;
        f->layers.clear();
        for (Layer*& l : layers) {
            f->layers.push_back(l->copyCurrentVariant());
        }
        return f;
    }
};

class EditorNetworkCanvasChatPanel : public PanelUserInteractable {
protected:
    MainEditor* parent = NULL;
    ScrollingPanel* chatMsgPanel = NULL;
    UITextField* inputField = NULL;
    bool clientSide = false;

public:
    EditorNetworkCanvasChatPanel(MainEditor* caller, bool clientSide = false);


    void panelResized(XY from, XY to) override;
    void updateChat();
};

class EditorNetworkCanvasHostPanel : public PanelUserInteractable {
protected:
    MainEditor* parent = NULL;
    ScrollingPanel* clientList = NULL;
    bool clientSide = false;

    std::vector<UIButton*> clientListButtons;

public:
    EditorNetworkCanvasHostPanel(MainEditor* caller, bool clientSide = false);

    void updateClientList();
};

struct CompactEditorSection {
    Panel* targetPanel;
    ReldTex* icon = NULL;
};

//this class should be easily copiable with =
class SessionEditorPrefs {
public:
    XY tileDimensions = XY{0, 0};
    u8 tileGridAlpha = 0x40;
    XY tileGridPaddingBottomRight = XY{0, 0};
    bool overrideTileGridColor = false;
    u32 tileGridColor = 0xFFFFFF;
    bool showTileGrid = true;

    bool alternateBackground = false;
    
    MainEditorCommentMode commentViewMode = COMMENTMODE_SHOW_HOVERED;

    std::vector<Guideline> guidelines;
    GuidelineDisplayMode guidelineDisplayMode = GUIDELINE_SHOW_COLORED;

    PaletteRows ineditorColorList = { {"",{}} };

    std::string templateName = "";
    std::string templateDescription = "";

    bool patternAdditiveMode = false;

    XY symmetryPositions = { 0, 0 };
    bool symmetryEnabled[2] = { false, false };

    BlendMode blendAlphaMode = BLENDMODE_REPLACE;

    int backtraceFrames = 0;
    int fwdtraceFrames = 0;
    double traceOpacity = 0.4;
    int animPlayFrom = -1;
    int animPlayTo = -1;

    std::map<std::string, std::string> serializeToKeyVals();
    std::string serializeToJson();

    static SessionEditorPrefs deserializeFromKeyVals(std::map<std::string, std::string> kvs);
    static SessionEditorPrefs deserializeFromJson(std::string json);
};

class MainEditor : public BaseScreen, public EventCallbackListener {
protected:
    std::vector<IsolatedFragmentPoint> renderedIsolatedFragmentPoints;
    bool compactEditor = false;
    UIJoystick* joystick = NULL;
    // std::vector<Layer*> layers;

    MainEditor() {}

public:

    bool isPalettized = false;

    OperationQueue mainThreadOps;

    SessionEditorPrefs ssne{};

    int activeFrame = 0;
    std::recursive_mutex framesMutex;
    std::vector<Frame*> frames = {new Frame()};
    Timer64 frameAnimationStartTimer;
    bool frameAnimationPlaying = false;
    int frameAnimMSPerFrame = 200;
    std::pair<SDL_Renderer*, SDL_Texture*> frameFB = {NULL, NULL};
    XY frameFBSize = {0, 0};
    bool traceColorMod = false;

    int selLayer = 0;

    Timer64 undoTimer;
    Timer64 undoTimelineHoverTimer;
    bool lastUndoWasRedo = false;
    std::vector<UndoStackElementV2*> undoStack, redoStack;
    std::vector<UndoStackCaptureGroup*> undoCaptureGroups;

    SDL_Rect getPaddedTilePosAndDimensions(XY tilePos);
    XY getPaddedTileDimensions();

    Canvas canvas{};

    XY mousePixelTargetPoint = XY{0, 0};
    XY mousePixelTargetPoint2xP = XY{0, 0};
    XY mouseHoldPosition = XY{0, 0};
    XY mouseHoldPosition2xP = XY{0, 0};
    bool closeNextTick = false;
    BaseBrush* currentBrush = NULL;
    bool currentBrushMouseDowned = false;
    bool invertPattern = false;
    std::vector<Pattern*> activePatterns = {};
    Timer64 leftMouseReleaseTimer;
    bool leftMouseHold = false;
    bool middleMouseHold = false;
    Timer64 layerSwitchTimer;
    Timer64 variantSwitchTimer;
    bool lastVariantSwitchWasRight = false;
    bool hideUI = false;
    bool penDown = false;
    bool penAltButtonDown = false;
    double penPressure = 1.0f;

    bool offsetIsolateHold = false;
    XY offsetIsolateHoldOrigin = { 0,0 };
    Timer64 offsetIsolateHoldTimer;

    bool layerMoveHold = false;
    XY layerMoveHoldOrigin = { 0,0 };
    Timer64 layerMoveHoldTimer;

    EditorUnsavedChanges changesSinceLastSave = NO_UNSAVED_CHANGES;
    PlatformNativePathString lastConfirmedSavePath;
    FileExporter* lastConfirmedExporter = NULL;
    bool lastConfirmedSave = false;
    bool lastWasSaveAs = false;
    GitData savedFileGitData{false};
    ParameterStore exportParameters;

    bool replaceAlphaMode = false;
    bool eraserMode = false;
    u32 pickedColor = 0xFFFFFF;
    u32 pickedAlpha = 255;

    bool keybindLoopTileHeld = false;
    XY lockedTilePreview = {-1, -1};
    Timer64 tileLockTimer;

    bool zoomKeyHeld = false;
    XY zoomOrigin{};
    int zoomInitial = 0;
    const int zoomPixelStep = 50;
    Timer64 zoomKeyTimer;

    ScreenWideActionBar* actionbar = NULL;
    IEditorColorPicker* colorPicker = NULL;
    EditorBrushPicker* brushPicker = NULL;
    EditorLayerPicker* layerPicker = NULL;
    EditorFramePicker* framePicker = NULL;

    bool isolateEnabled = false;
    ScanlineMap isolatedFragment;

    std::map<SDL_Scancode, NavbarSection> mainEditorKeyActions;

    std::vector<uint32_t> lastColors;

    SplitSessionData splitSessionData = {false};

    std::vector<BaseScreen*> hintOpenScreensInInteractiveMode;

    UIDropdown* blendModeDropdown = NULL;
    std::map<std::string, double> toolProperties;
    Panel* toolPropertiesPanel = NULL;

    EditorTouchToggle* touchModePanel = NULL;
    EditorTouchMode touchMode = g_config.useJoystick ? TOUCHMODE_LEFTCLICK : TOUCHMODE_PAN;

    u64 editTime = 0;
    u64 lastTimestamp = -1;

    bool shouldUpdateRenderedIsolatedFragmentPoints = false;

    Timer64 autosaveTimer;
    Timer64 timerSinceLastSave;

    std::vector<PanelReference*> openReferencePanels;

    int timelapseSkipNFrames = 0;
    int timelapseCurrentFrameskip = 0;
    int timelapseRepeatLastFrame = 0;
    int timelapseUpscale = 1;
    VideoEncoder* timelapseRecorder = NULL;

    u32 canvasStateID;
    std::atomic<bool> networkRunning = false;
    std::thread* networkCanvasThread = NULL;
    std::recursive_mutex networkClientsListMutex{};
    std::vector<NetworkCanvasClientInfo*> networkClients{};
    std::vector<std::thread*> networkCanvasResponderThreads;
    NetworkCanvasClientInfo* thisClientInfo = NULL;
    std::atomic<int> nextClientUID = 0;
    EditorNetworkCanvasHostPanel* networkCanvasHostPanel = NULL;
    EditorNetworkCanvasChatPanel* networkCanvasChatPanel = NULL;
    NetworkCanvasChatState* networkCanvasCurrentChatState = NULL;
    int networkCanvasPort = -1;
    std::string networkCanvasPassword = "";
    bool networkCanvasBroadcastRPC = false;
    std::string networkCanvasLobbyID = "";
    bool networkCanvasRPCPrivate = false;
    std::string networkCanvasRPCAddress = "";
    Timer64 networkCanvasLastLANBroadcast;
    NetInterface* networkCanvasBroadcastInterface = NULL;

    MainEditor(XY dimensions);
    MainEditor(SDL_Surface* srf);
    MainEditor(Layer* srf);
    MainEditor(std::vector<Layer*> layers);
    MainEditor(std::vector<Frame*> frames);
    ~MainEditor();

    void render() override;
    void tick() override;
    void takeInput(SDL_Event evt) override;
    std::vector<std::string> dropEverythingYoureDoingAndSave() override;
    void screenResized(XY from, XY to) override;

    std::string getName() override {
        return TL("vsp.maineditor") 
            + ((lastConfirmedSave || splitSessionData.set)
                ? ": " + fileNameFromPath(convertStringToUTF8OnWin32(lastConfirmedSavePath))
                : std::string(""))
            + (changesSinceLastSave != NO_UNSAVED_CHANGES ? "*" : "");
    }
    void onReturnToScreen() override;
    bool takesTouchEvents() override { return true; }


    void eventFileSaved(int evt_id, PlatformNativePathString name, int exporterId) override;
    void eventPopupClosed(int evt_id, BasePopup* p) override;
    void eventColorSet(int evt_id, uint32_t color) override;
    void eventFileOpen(int evt_id, PlatformNativePathString name, int importerId) override;

    bool usingAltBG();
    void setAltBG(bool useAltBG);
    SDL_Color getAccentColor();
    void RenderCanvas();
    void renderCheckerboard();
    void DrawBackground();
    void DrawForeground();
    void renderComments();
    void renderUndoStack();
    void drawSymmetryLines();
    void evalIsolatedFragmentRender();
    void drawIsolatedFragment();
    void drawTileGrid();
    void renderGuidelines();
    void drawSplitSessionFragments();
    void drawZoomLines();
    void drawRowColNumbers();
    virtual void drawNetworkCanvasClients();

    void inputBrush(bool down, XY at);
    void inputBrushHere(bool down);
    void inputMouseRight(XY at, bool down);
    void inputMouseRightHere(bool down);

    void inputMoveHoldPressed();
    void inputMoveHoldReleased();
    XY inputMoveHoldOffset();

    void inputOffsetIsolateHoldPressed();
    void inputOffsetIsolateHoldReleased();
    XY inputOffsetIsolateHoldOffset();

    void focusOnColorInputTextBox();
    void initLayers();
    virtual void setUpWidgets();
    void repositionWidgets();
    void openFilterUI(BaseFilter* filter);
    void SetupCompactEditor(std::vector<CompactEditorSection> createSections);
    void openTouchModePanel();
    void makeActionBar();
    void initToolParameters();
    void addWidget(Drawable* wx);
    void removeWidget(Drawable* wx);
    void RecalcMousePixelTargetPoint(int x, int y);
    void FillTexture();
    virtual void SetPixel(XY position, uint32_t color, bool pushToLastColors = true, u8 symmetry = 0, bool ignoreIsolate = false);
    void erasePixel(XY position, u8 symmetry = 0);
    void VisualWandSelectWithOperationAt(XY pos, std::function<void(XY)> forEachPoint);
    void DrawLine(XY from, XY to, uint32_t color);
    void copyImageToClipboard();
    void copyLayerToClipboard(Layer* l);
    virtual void trySaveImage();
    virtual bool trySaveWithExporter(PlatformNativePathString name, FileExporter* exporter, OperationProgressReport* progress = NULL);
    virtual void trySaveAsImage();
    void exportIndexed(FileExporter* exporter, PlatformNativePathString name, OperationProgressReport* report);
    std::map<std::string, std::string> makeSingleLayerExtdata();
    void loadSingleLayerExtdata(Layer* l);
    std::string makeCommentDataString(Frame* f);
    static std::vector<CommentData> parseCommentDataString(std::string data);
    void recenterCanvas();
    bool requestSafeClose();
    void zoom(int how_much);
    bool isInBounds(XY pos);
    virtual uint32_t pickColorFromAllLayers(XY);
    void regenerateLastColors();
    virtual void setActiveColor(uint32_t);
    void setActiveAlpha(uint8_t alpha);
    virtual uint32_t getActiveColor();
    virtual void playColorPickerVFX(bool inward);
    void setActiveBrush(BaseBrush* b);
    void setBlendMode(BlendMode b);
    virtual void tickAutosave();
    PlatformNativePathString createRecoveryAutosave(std::string insertIntoFilename = "");
    bool tryAddReferenceFromClipboard();
    bool tryAddReference(PlatformNativePathString path);
    bool addReference(Layer* l);
    void openPreviewPanel();
    void tryToggleTilePreviewLockAtMousePos();
    void promptImageActionFromClipboard();
    void promptPasteImage(Layer* l);
    void promptForImageAction(Layer* l);
    void promptForImageAction(PlatformNativePathString path);
    void togglePixelGrid();
    void setLastConfirmedSavePath(PlatformNativePathString path);

    void discardEndOfUndoStack();
    void checkAndDiscardEndOfUndoStack();
    bool layerExistsInSession(Layer* l);
    void commitStateToLayer(Layer* l);
    void commitStateToCurrentLayer();
    void commitIsolatedFragmentState(ScanlineMap old);
    void deselectAndCommitToUndoStack();
    void invertSelectionAndCommitToUndoStack();
    void addToUndoStack(UndoStackElementV2* undo);
    void discardUndoStack();
    void discardRedoStack();
    void undo();
    void redo();

    Frame* getCurrentFrame() { return frames[activeFrame]; }
    virtual void newFrame();
    virtual void duplicateFrame(int index);
    virtual void deleteFrame(int index);
    void switchFrame(int index);
    void prerenderAllFrames();
    virtual void moveFrameLeft(int index);
    virtual void moveFrameRight(int index);
    void toggleFrameAnimation();
    void setAnimFrom(int index);
    void setAnimTo(int index);
    void setMSPerFrame(int ms);
    void renderFrameTo(Frame* f, SDL_Texture* target, bool clear = true);
    Layer* stitchAllFramesIntoSpritesheet(int numInRow);
    void promptMergeFramesToSpritesheet();

    void setActiveSinglePattern(Pattern* newPattern);
    bool togglePatternInPatternStack(Pattern* newPattern);
    bool isPatternActive(Pattern* p);
    bool patternsCanDrawAt(XY pos);

    std::vector<Layer*>& getLayerStack() { return getCurrentFrame()->layers; }
    std::vector<Layer*> getAllLayers();
    Layer* layerAt(int index);
    virtual Layer* newLayer();
    virtual void deleteLayer(int index);
    virtual void moveLayerUp(int index);
    virtual void moveLayerDown(int index);
    virtual void mergeLayerDown(int index);
    virtual void duplicateLayer(int index);
    void switchActiveLayer(int index);
    Layer* getCurrentLayer() { return getLayerStack()[selLayer]; }
    int indexOfLayer(Layer* l);
    void layer_setOpacity(uint8_t alpha);
    void layer_promptSetColorTag(int index);
    void layer_promptRename(int index);
    void layer_promptRenameCurrent();
    void layer_flipHorizontally();
    void layer_flipVertically();
    uint32_t layer_getPixelAt(XY pos);
    void layer_setAllAlpha255();
    void layer_replaceColor(uint32_t from, uint32_t to);
    void layer_hsvShift(hsv shift);
    void layer_outline(bool wholeImage = false);
    void layer_clearSelectedArea();
    void layer_selectCurrentAlpha();
    void layer_fillActiveColor();
    void layer_promptTransform();
    Layer* flattenImage();
    virtual Layer* flattenFrame(Frame* target);
    virtual Layer* mergeLayers(Layer* bottom, Layer* top);
    Layer* visualClipLayer(Layer* l, ScanlineMap* map);
    void flipAllLayersOnX();
    void flipAllLayersOnY();

    SDL_Rect buildCropRectFromAnchor(XY newSize, Anchor anchor);
    virtual void cropAllLayersFromCommand(SDL_Rect targetRect);
    virtual void rotateAllLayersFromCommand(bool right);
    virtual void rescaleAllLayersFromCommand(XY size);
    virtual void resizeAllLayersByTileSizeFromCommand(XY size);
    virtual void resizeAllLayersByTilecountFromCommand(XY size);
    virtual void resizeAllLayersReorderingTilesFromCommand(XY size);
    virtual void integerScaleAllLayersFromCommand(XY scale, bool downscale = false);
    MainEditorPalettized* toPalettizedSession();
    void tryExportPalettizedImage();
    virtual void exportTilesIndividually();

    std::string networkGetSocketAddress(NetSocket* sock);
    virtual void promptStartNetworkSession();
    virtual void networkCanvasStateUpdated(int whichFrame, int whichLayer);
    void networkCanvasServerThread(PopupSetNetworkCanvasData startData);
    void networkCanvasServerResponderThread(NetSocket* clientSocket);
    void networkCanvasProcessCommandFromClient(std::string command, NetSocket* clientSocket,
                                               NetMessage& inMessage, NetworkCanvasClientInfo* clientInfo);
    bool networkCanvasProcessAUTHCommand(std::string request);
    std::string networkReadCommand(NetMessage& socket);
    bool networkReadCommandIfAvailable(NetSocket* socket, NetMessage* outCommand);
    bool networkReadBytes(NetMessage& socket, u8* buffer, u32 count);
    std::string networkReadString(NetMessage& socket);
    void networkSendCommand(NetMessage& socket, std::string commandName);
    void networkSendBytes(NetMessage& socket, u8* buffer, u32 count);
    void networkSendString(NetMessage& socket, std::string s);
    void networkCanvasSendLRDT(NetMessage& socket, int frameIndex, int index, Layer* l);
    void networkCanvasKickUID(u32 uid);
    void networkCanvasSystemMessage(std::string msg);
    virtual void networkCanvasChatSendCallback(std::string content);
    void networkCanvasBroadcastToLAN();
    void endNetworkSession();

    void layer_newVariant();
    void layer_duplicateActiveVariant();
    void layer_duplicateActiveVariant(Layer* layer);
    void layer_duplicateVariant(Layer* layer, int variantIndex);
    void layer_removeVariant(Layer* layer, int variantIndex);
    void layer_switchVariant(Layer* layer, int variantIndex);
    void layer_compareVariant(Layer* layer, int variantIndex);
    void layer_promptRenameVariant(Layer* layer, int variantIndex);
    void layer_promptRenameCurrentVariant();

    void timelapsePromptStart();
    void timelapseStart(VideoEncoder* enc, PlatformNativePathString path);
    void timelapseStop();
    void timelapsePush(int repeat = 1);

    void addGuideline(int doublePrecisionPos, bool vertical);
    void removeGuideline(int doublePrecisionPos, bool vertical);

    std::vector<CommentData>& getCommentStack() { return getCurrentFrame()->comments; }
    bool canAddCommentAt(XY a);
    void addComment(CommentData c);
    void addCommentAt(XY a, std::string c);
    void removeCommentAt(XY a);

private:
    CommentData _removeCommentAt(XY a);
};
