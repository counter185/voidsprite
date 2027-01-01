#include "keybinds.h"
#include "maineditor.h"
#include "SplitSessionEditor.h"
#include "EditorLayerPicker.h"
#include "EditorColorPicker.h"
#include "EditorFramePicker.h"
#include "StartScreen.h"
#include "brush/BaseBrush.h"
#include "BaseFilter.h"
#include "main.h"
#include "multiwindow.h"
#include "PopupNewImage.h"

void g_initKeybinds()
{
    g_keybindManager.globalReservedKeys = {
    };

    //global keybinds
    g_keybindManager.newRegion("global", TL("vsp.keybinds.region.global"));
    g_keybindManager.addKeybind("global", "summon_navbar",
        KeyCombo(TL("vsp.keybinds.global.summonnavbar"), SDL_SCANCODE_LALT, false, false, [](void* d) {
            if (g_currentWindow->currentScreen < g_currentWindow->screenStack.size()) {
                BaseScreen* screen = g_currentWindow->screenStack[g_currentWindow->currentScreen];
                ScreenWideNavBar* navbar = screen->getNavbar();
                if (navbar != NULL) {
                    screen->toggleNavbarFocus();
                }
            }
        }));
    g_keybindManager.addKeybind("global", "switch_screen_left",
        KeyCombo(TL("vsp.keybinds.global.screenleft"), SDL_SCANCODE_LEFTBRACKET, false, false, [](void* d) {
            g_currentWindow->switchScreenLeft();
        }));
    g_keybindManager.addKeybind("global", "switch_screen_right",
        KeyCombo(TL("vsp.keybinds.global.screenright"), SDL_SCANCODE_RIGHTBRACKET, false, false, [](void* d) {
            g_currentWindow->switchScreenRight();
        }));
    g_keybindManager.addKeybind("global", "switch_first_screen",
        KeyCombo(TL("vsp.keybinds.global.screenfirst"), SDL_SCANCODE_LEFTBRACKET, true, false, [](void* d) {
            g_currentWindow->switchScreen(0, 1);
        }));
    g_keybindManager.addKeybind("global", "switch_last_screen",
        KeyCombo(TL("vsp.keybinds.global.screenlast"), SDL_SCANCODE_RIGHTBRACKET, true, false, [](void* d) {
            g_currentWindow->switchScreen(g_currentWindow->screenStack.size()-1, 2);
        }));
    if (platformSupportsFeature(VSP_FEATURE_MULTIWINDOW)) {
        g_keybindManager.addKeybind("global", "new_window",
            KeyCombo(TL("vsp.keybinds.global.newwindow"), SDL_SCANCODE_RIGHT, true, false, [](void* d) {
                main_newWindow();
            }));
        g_keybindManager.addKeybind("global", "detach_workspace",
            KeyCombo(TL("vsp.keybinds.global.detachworkspace"), SDL_SCANCODE_UP, true, false, [](void* d) {
                main_currentWorkspaceToNewWindow();
            }));
        g_keybindManager.addKeybind("global", "attach_to_main_window",
            KeyCombo(TL("vsp.keybinds.global.attachtomainwindow"), SDL_SCANCODE_LEFT, true, false, [](void* d) {
                main_attachCurrentWorkspaceToMainWindow();
            }));
        g_keybindManager.addKeybind("global", "rename_window",
            KeyCombo(TL("vsp.keybinds.global.renamewindow"), SDL_SCANCODE_F2, true, false, [](void* d) {
                main_promptRenameCurrentWindow();
            }));
    }
    g_keybindManager.addKeybind("global", "set_fav_workspace",
        KeyCombo(TL("vsp.keybinds.global.setfavworkspace"), SDL_SCANCODE_W, true, false, [](void* d) {
            main_assignFavScreen();
        }));
    g_keybindManager.addKeybind("global", "switch_to_fav_workspace",
        KeyCombo(TL("vsp.keybinds.global.switchfavworkspace"), SDL_SCANCODE_W, true, true, [](void* d) {
            main_switchToFavScreen();
        }));
    g_keybindManager.addKeybind("global", "fullscreen",
        KeyCombo(TL("vsp.keybinds.global.fullscreen"), SDL_SCANCODE_F11, false, false, [](void* d) {
            main_toggleFullscreen();
        }));
    g_keybindManager.addKeybind("global", "render_scale_up",
        KeyCombo(TL("vsp.keybinds.global.renderscaleup"), SDL_SCANCODE_EQUALS, true, false, [](void* d) {
            main_renderScaleUp();
        }));
    g_keybindManager.addKeybind("global", "render_scale_down",
        KeyCombo(TL("vsp.keybinds.global.renderscaledown"), SDL_SCANCODE_MINUS, true, false, [](void* d) {
            main_renderScaleDown();
        }));


    //launchpad keybinds
    g_keybindManager.newRegion("startscreen", TL("vsp.keybinds.region.startscreen"));
    g_keybindManager.addKeybind("startscreen", "open_clipboard", 
        KeyCombo(TL("vsp.keybinds.startscreen.openclipboard"),SDL_SCANCODE_V, true, false, [](void* d) {
            ((StartScreen*)d)->tryOpenImageFromClipboard();
        }));


    //main editor keybinds
    g_keybindManager.newRegion("maineditor", TL("vsp.keybinds.region.maineditor"));
    g_keybindManager.addKeybind("maineditor", "toggle_ui",
        KeyCombo::HighPriorityKeyCombo(TL("vsp.keybinds.maineditor.toggleui"), SDL_SCANCODE_F1, false, false, GAMEPAD_UNASSIGNED,
            [](void* d) { TOGGLE(((MainEditor*)d)->hideUI);}
        ));
    g_keybindManager.addKeybind("maineditor", "new_session", 
        KeyCombo(TL("vsp.maineditor.nav.newsession"), SDL_SCANCODE_N, true, false, GAMEPAD_UNASSIGNED,
            [](void* d) { g_addPopup(new PopupNewImage()); }
        ));
    g_keybindManager.addKeybind("maineditor", "brush_primary", 
        KeyCombo(TL("vsp.keybinds.maineditor.brushleft"), KEY_UNASSIGNED, false, false, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
            [](void* d) { if (!((MainEditor*)d)->leftMouseHold) ((MainEditor*)d)->inputBrushHere(true); },
            [](void* d) { ((MainEditor*)d)->inputBrushHere(false); }
        ));
    g_keybindManager.addKeybind("maineditor", "brush_secondary", 
        KeyCombo(TL("vsp.keybinds.maineditor.brushsecondary"), KEY_UNASSIGNED, false, false, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
            [](void* d) { ((MainEditor*)d)->inputMouseRightHere(true); },
            [](void* d) { ((MainEditor*)d)->inputMouseRightHere(false); }
        ));
    g_keybindManager.addKeybind("maineditor", "toggle_grid", 
        KeyCombo(TL("vsp.keybinds.maineditor.togglegrid"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->togglePixelGrid();
        }));
    g_keybindManager.addKeybind("maineditor", "toggle_eraser", 
        KeyCombo(TL("vsp.keybinds.maineditor.eraser"), SDL_SCANCODE_E, false, false, [](void* d) {
            ((MainEditor*)d)->colorPicker->toggleEraser();
        }));
    g_keybindManager.addKeybind("maineditor", "toggle_blendmode", 
        KeyCombo(TL("vsp.keybinds.maineditor.blend"), SDL_SCANCODE_INSERT, false, false, [](void* d) {
            ((MainEditor*)d)->setBlendMode(
                ((MainEditor*)d)->ssne.blendAlphaMode != BLENDMODE_OVERLAY ? BLENDMODE_OVERLAY : BLENDMODE_REPLACE
            );
        }));
    g_keybindManager.addKeybind("maineditor", "zoom_in_canvas", 
        KeyCombo(TL("vsp.keybinds.maineditor.zoomin"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->zoom(1);
        }));
    g_keybindManager.addKeybind("maineditor", "zoom_out_canvas", 
        KeyCombo(TL("vsp.keybinds.maineditor.zoomout"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->zoom(-1);
        }));
    g_keybindManager.addKeybind("maineditor", "toggle_drag", 
        KeyCombo(TL("vsp.keybinds.maineditor.toggledrag"), SDL_SCANCODE_RCTRL, false, false, [](void* d) {
            TOGGLE(((MainEditor*)d)->middleMouseHold);
        }));
    g_keybindManager.addKeybind("maineditor", "hold_drag", 
        KeyCombo::HighPriorityKeyCombo(TL("vsp.keybinds.maineditor.holddrag"), SDL_SCANCODE_SPACE, false, false, GAMEPAD_UNASSIGNED,
            [](void* d) { ((MainEditor*)d)->middleMouseHold = true;},
            [](void* d) { ((MainEditor*)d)->middleMouseHold = false; }
        ));
    g_keybindManager.addKeybind("maineditor", "focus_color_input", 
        KeyCombo(TL("vsp.keybinds.maineditor.focusoncolortextbox"), SDL_SCANCODE_INSERT, true, false, [](void* d) {
            ((MainEditor*)d)->focusOnColorInputTextBox();
        }));
    g_keybindManager.addKeybind("maineditor", "copy_layer", 
        KeyCombo(TL("vsp.keybinds.maineditor.copylayer"), SDL_SCANCODE_C, true, false, [](void* d) {
            ((MainEditor*)d)->copyLayerToClipboard(((MainEditor*)d)->getCurrentLayer());
        }));
    g_keybindManager.addKeybind("maineditor", "copy_image", 
        KeyCombo(TL("vsp.keybinds.maineditor.copyimage"), SDL_SCANCODE_C, true, true, [](void* d) {
            ((MainEditor*)d)->copyImageToClipboard();
        }));
    g_keybindManager.addKeybind("maineditor", "paste_image", 
        KeyCombo(TL("vsp.keybinds.maineditor.pasteimage"), SDL_SCANCODE_V, true, false, [](void* d) {
            ((MainEditor*)d)->promptImageActionFromClipboard();
        }));
    g_keybindManager.addKeybind("maineditor", "save", 
        KeyCombo(TL("vsp.keybinds.maineditor.save"), SDL_SCANCODE_S, true, false, [](void* d) {
            ((MainEditor*)d)->trySaveImage();
        }));
    g_keybindManager.addKeybind("maineditor", "save_as", 
        KeyCombo(TL("vsp.keybinds.maineditor.saveas"), SDL_SCANCODE_S, true, true, [](void* d) {
            ((MainEditor*)d)->trySaveAsImage();
        }));
    g_keybindManager.addKeybind("maineditor", "force_autosave", 
        KeyCombo(TL("vsp.keybinds.maineditor.forceautosave"), SDL_SCANCODE_R, true, true, [](void* d) {
            ((MainEditor*)d)->createRecoveryAutosave();
        }));
    g_keybindManager.addKeybind("maineditor", "undo", 
        KeyCombo(TL("vsp.keybinds.maineditor.undo"), SDL_SCANCODE_Z, true, false, [](void* d) {
            ((MainEditor*)d)->undo();
        }));
    g_keybindManager.addKeybind("maineditor", "redo", 
        KeyCombo(TL("vsp.keybinds.maineditor.redo"), SDL_SCANCODE_Z, true, true, [](void* d) {
            ((MainEditor*)d)->redo();
        }));
    g_keybindManager.addKeybind("maineditor", "redo_alt", 
        KeyCombo(TL("vsp.keybinds.maineditor.redoalt"), SDL_SCANCODE_Y, true, false, [](void* d) {
            ((MainEditor*)d)->redo();
        }));
    g_keybindManager.addKeybind("maineditor", "tile_loop_preview",
        KeyCombo::HighPriorityKeyCombo(TL("vsp.keybinds.maineditor.tilelooppreview"), SDL_SCANCODE_Q, false, false,
            GAMEPAD_UNASSIGNED,
            [](void* d) { ((MainEditor*)d)->keybindLoopTileHeld = true; },
            [](void* d) { ((MainEditor*)d)->keybindLoopTileHeld = false; }
        ));
    g_keybindManager.addKeybind("maineditor", "lock_tile_preview", 
        KeyCombo(TL("vsp.keybinds.maineditor.locktilepreview:v2"), SDL_SCANCODE_Q, true, false, [](void* d) {
            ((MainEditor*)d)->tryToggleTilePreviewLockAtMousePos();
        }));
    g_keybindManager.addKeybind("maineditor", "layer_rename", 
        KeyCombo(TL("vsp.keybinds.maineditor.renamelayer"), SDL_SCANCODE_F2, false, false, [](void* d) {
            ((MainEditor*)d)->layer_promptRenameCurrent();
        }));
    g_keybindManager.addKeybind("maineditor", "deselect", 
        KeyCombo(TL("vsp.keybinds.maineditor.deselect"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->deselectAndCommitToUndoStack();
        }));
    g_keybindManager.addKeybind("maineditor", "clear_area", 
        KeyCombo(TL("vsp.keybinds.maineditor.cleararea"), SDL_SCANCODE_DELETE, false, false, [](void* d) {
            ((MainEditor*)d)->layer_clearSelectedArea();
        }));
    g_keybindManager.addKeybind("maineditor", "fill_area", 
        KeyCombo(TL("vsp.keybinds.maineditor.fillarea"), SDL_SCANCODE_UNKNOWN, false, false, [](void* d) {
            ((MainEditor*)d)->layer_fillActiveColor();
        }));
    g_keybindManager.addKeybind("maineditor", "flip_layer_x", 
        KeyCombo(TL("vsp.keybinds.maineditor.fliplayerx"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->layer_flipHorizontally();
        }));
    g_keybindManager.addKeybind("maineditor", "flip_layer_y", 
        KeyCombo(TL("vsp.keybinds.maineditor.fliplayery"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->layer_flipVertically();
        }));
    g_keybindManager.addKeybind("maineditor", "flip_image_x", 
        KeyCombo(TL("vsp.keybinds.maineditor.flipimagex"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->flipAllLayersOnX();
        }));
    g_keybindManager.addKeybind("maineditor", "flip_image_y", 
        KeyCombo(TL("vsp.keybinds.maineditor.flipimagey"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->flipAllLayersOnY();
        }));
    g_keybindManager.addKeybind("maineditor", "rotate_image_left", 
        KeyCombo(TL("vsp.keybinds.maineditor.rotimageleft"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->rotateAllLayersFromCommand(false);
        }));
    g_keybindManager.addKeybind("maineditor", "rotate_image_right", 
        KeyCombo(TL("vsp.keybinds.maineditor.rotimageright"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->rotateAllLayersFromCommand(true);
        }));
    g_keybindManager.addKeybind("maineditor", "new_layer", 
        KeyCombo(TL("vsp.keybinds.maineditor.newlayer"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->newLayer(); ((MainEditor*)d)->layerPicker->updateLayers();
        }));
    g_keybindManager.addKeybind("maineditor", "duplicate_layer", 
        KeyCombo(TL("vsp.keybinds.maineditor.duplicatelayer"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->duplicateLayer(((MainEditor*)d)->selLayer); ((MainEditor*)d)->layerPicker->updateLayers();
        }));
    g_keybindManager.addKeybind("maineditor", "layer_variant_new",
        KeyCombo(TL("vsp.keybinds.maineditor.newlayervariant"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->layer_newVariant();
        }));
    g_keybindManager.addKeybind("maineditor", "layer_variant_duplicate",
        KeyCombo(TL("vsp.keybinds.maineditor.duplicatelayervariant"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->layer_duplicateActiveVariant();
        }));
    g_keybindManager.addKeybind("maineditor", "layer_variant_delete",
        KeyCombo(TL("vsp.keybinds.maineditor.deletelayervariant"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->layer_removeVariant(((MainEditor*)d)->getCurrentLayer(), ((MainEditor*)d)->getCurrentLayer()->currentLayerVariant);
        }));
    g_keybindManager.addKeybind("maineditor", "layer_variant_rename",
        KeyCombo(TL("vsp.keybinds.maineditor.renamelayervariant"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->layer_promptRenameCurrentVariant();
        }));
    g_keybindManager.addKeybind("maineditor", "layer_variant_prev",
        KeyCombo(TL("vsp.keybinds.maineditor.prevlayervariant"), KEY_UNASSIGNED, false, false, [](void* d) {
            Layer* l = ((MainEditor*)d)->getCurrentLayer();
            int vNow = l->currentLayerVariant;
            int vMax = l->layerData.size()-1;
            if (vNow-- == 0) {
                vNow = vMax;
            }
            ((MainEditor*)d)->layer_switchVariant(l, vNow);
        }));
    g_keybindManager.addKeybind("maineditor", "layer_variant_next",
        KeyCombo(TL("vsp.keybinds.maineditor.nextlayervariant"), KEY_UNASSIGNED, false, false, [](void* d) {
            Layer* l = ((MainEditor*)d)->getCurrentLayer();
            int vNow = l->currentLayerVariant;
            vNow++;
            vNow %= l->layerData.size();
            ((MainEditor*)d)->layer_switchVariant(l, vNow);
        }));
    g_keybindManager.addKeybind("maineditor", "frame_new",
        KeyCombo(TL("vsp.keybinds.maineditor.newframe"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->newFrame();
        }));
    g_keybindManager.addKeybind("maineditor", "frame_remove",
        KeyCombo(TL("vsp.keybinds.maineditor.removeframe"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->deleteFrame(((MainEditor*)d)->activeFrame);
        }));
    g_keybindManager.addKeybind("maineditor", "frame_prev",
        KeyCombo(TL("vsp.keybinds.maineditor.prevframe"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->switchFrame(((MainEditor*)d)->activeFrame-1);
        }));
    g_keybindManager.addKeybind("maineditor", "frame_next",
        KeyCombo(TL("vsp.keybinds.maineditor.nextframe"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->switchFrame(((MainEditor*)d)->activeFrame+1);
        }));
    g_keybindManager.addKeybind("maineditor", "anim_playpause",
        KeyCombo(TL("vsp.keybinds.maineditor.animplaypause"), KEY_UNASSIGNED, false, false, [](void* d) {
            ((MainEditor*)d)->framePicker->playpauseBtn->click();
        }));
    g_keybindManager.addKeybind("maineditor", "layer_move_hold",
        KeyCombo(TL("vsp.keybinds.maineditor.layerdraghold"), KEY_UNASSIGNED, false, false, GAMEPAD_UNASSIGNED,
            [](void* d) { ((MainEditor*)d)->inputMoveHoldPressed(); },
            [](void* d) { ((MainEditor*)d)->inputMoveHoldReleased(); }
        ));
    g_keybindManager.addKeybind("maineditor", "isolate_offset_hold",
        KeyCombo(TL("vsp.keybinds.maineditor.isolatedraghold"), KEY_UNASSIGNED, false, false, GAMEPAD_UNASSIGNED,
            [](void* d) { ((MainEditor*)d)->inputOffsetIsolateHoldPressed(); },
            [](void* d) { ((MainEditor*)d)->inputOffsetIsolateHoldReleased(); }
        ));


    //split session editor keybinds
    g_keybindManager.newRegion("splitsessioneditor", TL("vsp.keybinds.region.splitsessioneditor"));
    g_keybindManager.addKeybind("splitsessioneditor", "import_image",
        KeyCombo(TL("vsp.keybinds.splitsessioneditor.importimage"), SDL_SCANCODE_O, true, false, [](void* d) {
            ((SplitSessionEditor*)d)->promptAddImageToSplitSession();
        }));
    g_keybindManager.addKeybind("splitsessioneditor", "save",
        KeyCombo(TL("vsp.keybinds.splitsessioneditor.save"), SDL_SCANCODE_S, true, false, [](void* d) {
            ((SplitSessionEditor*)d)->trySave(false);
        }));
    g_keybindManager.addKeybind("splitsessioneditor", "save_and_open",
        KeyCombo(TL("vsp.keybinds.splitsessioneditor.saveandopen"), SDL_SCANCODE_Q, true, false, [](void* d) {
            ((SplitSessionEditor*)d)->trySave(true);
        }));
    

    int i = 0;
    for (auto& brush : g_brushes) {
        KeyCombo kc = KeyCombo(frmt("{}: {}", TL("vsp.keybinds.maineditor.switchtobrush"), brush->getName()),
            KEY_UNASSIGNED, false, false, [brush](void* d) {
                ((MainEditor*)d)->setActiveBrush(brush);
            }
        );
        kc.icon = brush->cachedIcon;
        g_keybindManager.addKeybind("maineditor", frmt("brush_{}", i++), kc);
    }

    for (auto& filter : g_filters) {
        KeyCombo kc = KeyCombo(frmt("{}: {}", "Filter", filter->name()),
            KEY_UNASSIGNED, false, false, [filter](void* d) {
                if (!((MainEditor*)d)->isPalettized) {
                    ((MainEditor*)d)->openFilterUI(filter);
                }
            }
        );
        g_keybindManager.addKeybind("maineditor", frmt("filter_{}", filter->id()), kc);
    }


    for (std::string& kb : g_config.keybinds) {
        g_keybindManager.deserializeKeybindLine(kb);
    }
}
