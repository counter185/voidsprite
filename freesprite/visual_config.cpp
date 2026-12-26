#include <fstream>
#include <unordered_set>

#include "globals.h"
#include "visual_config.h"
#include "mathops.h"
#include "Notification.h"
#include "json/json.hpp"
#include "FileIO.h"

std::unordered_map<std::string, const char*> defaultThemes = {
    {"nightfall", 
    "{\"simple\":{\"bg2\":\"FF060717\",\"bg\":\"FF070737\",\"fg\":\"FFE2ACFF\",\"color_toolalt\":\"0003B8\",\"color_active\":\"0074FF\",\"gen_gradients\":true},\"maineditor\":{\"bg_anim_allowed\":\"1\",\"colorpicker\":{\"bg_autocolor\":\"0\"}},\"meta\":{\"author\":\"cntrpl\",\"description\":\"\",\"name\":\"Nightfall\",\"ver\":\"1\"}}" },
    {"nightfallmidnight",
    "{\"simple\":{\"bg2\":\"02030B\",\"bg\":\"03031C\",\"fg\":\"80C2FF\",\"color_toolalt\":\"0003B8\",\"color_active\":\"7F00FF\",\"gen_gradients\":true},\"maineditor\":{\"bg_anim_allowed\":\"1\",\"colorpicker\":{\"bg_autocolor\":\"0\"}},\"meta\":{\"author\":\"cntrpl\",\"description\":\"\",\"name\":\"Nightfall -midnight-\",\"ver\":\"1\"}}"},
    {"light",
    "{\"simple\":{\"bg2\":\"FFA0A0A0\",\"bg\":\"FFE0E0E0\",\"fg\":\"FF202020\",\"gen_gradients\":true},\"maineditor\":{\"bg_anim_allowed\":\"1\",\"colorpicker\":{\"bg_autocolor\":\"0\"}},\"meta\":{\"author\":\"cntrpl\",\"description\":\"Light mode theme\",\"name\":\"Light [BETA]\",\"ver\":\"1\"}}"},
    {"white",
    "{\"simple\":{\"bg2\":\"DFDFDF\",\"bg\":\"DFDFDF\",\"fg\":\"000000\",\"gen_gradients\":true},\"meta\":{\"author\":\"buj\",\"description\":\"" UTF8_EMPTY_DIAMOND "voidsprite's default visual configuration but white\",\"name\":\"void" UTF8_DIAMOND "sprite white\",\"ver\":\"1\"},\"maineditor\":{\"bg\":\"fill:gradient:FFDFDFDF/FFDFDFDF/FFDFDFDF/FF808080\",\"bg_alt\":\"fill:gradient:FF8F8F8F/FF8F8F8F/FF8F8F8F/FF404040\",\"bg_anim_allowed\":\"1\",\"brushpicker\":{\"tool_bg\":\"fill:gradient:FFDFDFDF/FFDFDFDF/FFDFDFDF/FF808080\",\"tool_withrightclick_bg\":\"fill:gradient:FFDFDFDF/FFDFDFDF/FFDFDFDF/FFDAAFFA\",\"tool_selected_withrightclick_bg\":\"fill:gradient:FF808080/FFA0A0AA/FFA0A0AA/FFDAAFFA\"},\"colorpicker\":{\"bg_autocolor\":\"0\",\"color_red\":\"FFBD3456\",\"color_green\":\"FF12AF23\",\"color_blue\":\"FF3456BD\"}},\"general\":{\"bottombar\":\"fill:gradient:FFDFDFDF/FFDFDFDF/FFDFDFDF/FF808080\"},\"launchpad\":{\"bg\":\"fill:gradient:FFDFDFDF/FFDFDFDF/FFDFDFDF/FF808080\",\"last_open_files\":{\"not_found\":\"FFBD3456\"},\"effects_color\":\"FF000000\",\"hours_color\":\"FF000000\",\"minutes_color\":\"FF000000\",\"seconds_color\":\"FF000000\",\"stars_color\":\"FFFDFFAB\"},\"popup\":{\"bg\":\"fill:solid:D0FFFFFF\",\"chooseformat\":{\"favourite_bg\":\"fill:gradient:FFDADA00/00DADA00/FFDADA00/00DADA00\",\"favourite_text\":\"FF000000\",\"highlight_bg\":\"fill:gradient:FF00DADA/0000DADA/FF00DADA/0000DADA\",\"highlight_text\":\"FF000000\"}},\"navbar\":{\"action_bg\":\"fill:solid:FFDADADA\",\"bg_focused\":\"00000000\",\"bg_unfocused\":\"00000000\",\"button\":{\"bg\":\"fill:solid:00FFFFFF\"}},\"notification\":{\"bg\":\"DEDADADA\"},\"ui\":{\"slider\":{\"bg\":\"fill:solid:00000000\",\"ind_shadow\":\"00000000\"},\"tabs\":{\"bg_focused\":\"fill:solid:FFEAEAEA\",\"bg_unfocused\":\"fill:gradient:FFCFCFCF/FFCFCFCF/FFCFCFCF/FF808080\"},\"scrollpanel\":{\"bg\":\"fill:solid:00000000\"}},\"window\":{\"sessionlist\":{\"bg\":\"fill:gradient:FFA0A0A0/FFA0A0A0/FF909090/FF909090\",\"active_bg\":\"fill:gradient:FFEAEAEA/FFDEDEDE/FFDEDEDE/FFDADADA\"}}}"},
    {"malachite",
    "{\"simple\":{\"bg2\":\"FF0F1010\",\"bg\":\"FF18191C\",\"fg\":\"FF00FFB0\",\"gen_gradients\":true},\"maineditor\":{\"bg_anim_allowed\":\"1\",\"colorpicker\":{\"bg_autocolor\":\"1\"}},\"meta\":{\"author\":\"VerbenaIDK\",\"description\":\"Copper compounds are pretty c:\",\"name\":\"Malachite\",\"ver\":\"1.1\"}}"},
    {"radon",
    "{\"simple\":{\"bg2\":\"FF000000\",\"bg\":\"FF080808\",\"fg\":\"FFFF1531\",\"gen_gradients\":true},\"maineditor\":{\"bg_anim_allowed\":\"1\",\"colorpicker\":{\"bg_autocolor\":\"1\"}},\"meta\":{\"author\":\"VerbenaIDK\",\"description\":\"High voltage! ionized gas! in red(-ish)\",\"name\":\"Radon\",\"ver\":\"1.1\"}}"},
    {"helium",
    "{\"simple\":{\"bg2\":\"FF0C0C0B\",\"bg\":\"FF191816\",\"fg\":\"FFF47E08\",\"gen_gradients\":true},\"maineditor\":{\"bg_anim_allowed\":\"1\",\"colorpicker\":{\"bg_autocolor\":\"1\"}},\"meta\":{\"author\":\"VerbenaIDK\",\"description\":\"High voltage! ionized gas! in orange\",\"name\":\"Helium\",\"ver\":\"1.1\"}}"},
    {"neutralsprite",
    "{\"simple\":{\"bg2\":\"FF2C2C2C\",\"bg\":\"FF656565\",\"fg\":\"FFFFFFFF\",\"gen_gradients\":false},\"maineditor\":{\"accent\":\"90D2FF\",\"canvas_border\":\"FFFFFFFF\",\"bg\":\"fill:solid:FF2C2C2C\",\"bg_anim_allowed\":\"0\",\"colorpicker\":{\"bg_autocolor\":\"0\"}},\"general\":{\"font\":\"\",\"icon_color_mod\":\"FFFFFFFF\"},\"ui\":{\"label\":{\"color\":\"FFFFFFFF\"},\"textfield\":{\"bg\":\"fill:solid:FF2C2C2C\",\"border\":\"FFFFFFFF\",\"text\":\"FFFFFFFF\"}},\"launchpad\":{\"hours_color\":\"FFFFFFFF\",\"minutes_color\":\"FFA9A9A9\",\"seconds_color\":\"FF8D8D8D\",\"last_open_files\":{\"bg\":\"fill:solid:FF2C2C2C\",\"not_found\":\"FFFF5A5A\"}},\"meta\":{\"author\":\"VerbenaIDK\",\"description\":\"Desaturated and gray, should alter your color perception less.\",\"name\":\"NeutralSprite\",\"ver\":\"1.0\"}}"},
    {"overcast",
    "{\"simple\":{\"bg2\":\"000000\",\"bg\":\"242424\",\"fg\":\"7C7C7C\",\"gen_gradients\":true},\"maineditor\":{\"bg_anim_allowed\":\"1\",\"colorpicker\":{\"bg_autocolor\":\"1\"}},\"meta\":{\"author\":\"ZLD1\",\"description\":\"dark gray theme\",\"name\":\"Overcast\",\"ver\":\"1\"}}"},
    {"oledblack",
    "{\"simple\":{\"bg2\":\"000000\",\"bg\":\"000000\",\"fg\":\"E0E0E0\",\"gen_gradients\":false},\"maineditor\":{\"bg_anim_allowed\":\"0\",\"colorpicker\":{\"bg_autocolor\":\"0\"}},\"meta\":{\"author\":\"cntrpl\",\"description\":\"Full black theme with no gradients for OLED displays\",\"name\":\"OLED Black\",\"ver\":\"1\"}}"},
    {"linear",
    "{\"simple\":{\"bg2\":\"000000\",\"bg\":\"000000\",\"fg\":\"FFFFFF\",\"color_toolalt\":\"0066ff\",\"color_active\":\"FF0066\",\"gen_gradients\":false},\"maineditor\":{\"bg_anim_allowed\":\"0\",\"colorpicker\":{\"bg_autocolor\":\"0\"}},\"meta\":{\"author\":\"ZLD1\",\"description\":\"a simple theme\",\"name\":\"Linear\",\"ver\":\"1\"}}"},
    {"mountain",
    "{\"simple\":{\"bg2\":\"212121\",\"bg\":\"797979\",\"fg\":\"BCBCBC\",\"color_toolalt\":\"D99821\",\"color_active\":\"BCBCBC\",\"gen_gradients\":true},\"maineditor\":{\"bg_anim_allowed\":\"1\",\"colorpicker\":{\"bg_autocolor\":\"1\"}},\"meta\":{\"author\":\"ZLD1\",\"description\":\"a rocky theme\",\"name\":\"Mountain\",\"ver\":\"1\"}}"},
    {"ritual",
    "{\"simple\":{\"bg2\":\"2D2C28\",\"bg\":\"3C3A33\",\"fg\":\"948B7D\",\"color_toolalt\":\"6BE9A5\",\"color_active\":\"E8DAC4\",\"gen_gradients\":true},\"maineditor\":{\"bg_anim_allowed\":\"0\",\"colorpicker\":{\"bg_autocolor\":\"0\"}},\"meta\":{\"author\":\"ZLD1\",\"description\":\"a rustic theme\",\"name\":\"Ritual\",\"ver\":\"1\"}}"},
    {"winter",
    "{\"simple\":{\"bg2\":\"172124\",\"bg\":\"202F34\",\"fg\":\"BCBCBC\",\"color_toolalt\":\"6767A5\",\"color_active\":\"BCBCBC\",\"gen_gradients\":true},\"maineditor\":{\"bg_anim_allowed\":\"1\",\"colorpicker\":{\"bg_autocolor\":\"1\"}},\"meta\":{\"author\":\"ZLD1\",\"description\":\"a frigid theme\",\"name\":\"Winter\",\"ver\":\"1\"}}"},
    {"citrus",
    "{\"simple\":{\"bg2\":\"3A0B00\",\"bg\":\"AA3000\",\"fg\":\"FF6600\",\"color_toolalt\":\"FFFFFF\",\"color_active\":\"FFD800\",\"gen_gradients\":true},\"maineditor\":{\"bg_anim_allowed\":\"1\",\"colorpicker\":{\"bg_autocolor\":\"0\"}},\"meta\":{\"author\":\"ZLD1\",\"description\":\"a citric theme\",\"name\":\"Citrus\",\"ver\":\"1\"}}"},
    {"leaflet",
    "{\"simple\":{\"bg2\":\"10150F\",\"bg\":\"263223\",\"fg\":\"DAE9DC\",\"color_toolalt\":\"DAE9DC\",\"color_active\":\"DAE9DC\",\"gen_gradients\":true},\"maineditor\":{\"bg_anim_allowed\":\"1\",\"colorpicker\":{\"bg_autocolor\":\"1\"}},\"meta\":{\"author\":\"ZLD1\",\"description\":\"a leafy theme\",\"name\":\"Leaflet\",\"ver\":\"1\"}}"},
    {"osmium",
    "{\"simple\":{\"fg\":\"e7e7ef\",\"bg\":\"2c2b37\",\"bg2\":\"0e0e14\",\"gen_gradients\":true},\"maineditor\":{\"bg_anim_allowed\":\"1\",\"colorpicker\":{\"bg_autocolor\":\"1\"}},\"meta\":{\"author\":\"ZLD1\",\"description\":\"a metallic theme\",\"name\":\"Osmium\",\"ver\":\"1\"}}"}
};

std::unordered_map<std::string, std::string> defaultVisualConfig = {
    {"meta/ver", "1"},
    {"meta/name", "void" UTF8_DIAMOND "sprite default"},
    {"meta/description", UTF8_EMPTY_DIAMOND "voidsprite's default visual configuration"},
    {"meta/author", "voidsprite developers"},
    {"general/font", ""},
    {"general/icon_color_mod", "FFFFFFFF"},
    {"general/bottombar", Fill::Solid(0xB0000000).serialize()},
    {"general/otherscreen_bg", Fill::Gradient(0xFF000000,0xFF000000,0xFF000000,0xFF202020).serialize()},
    {"general/otherscreen_bg_lines", "FFFFFFFF"},
    {"general/otherscreen/foreground", "FFFFFFFF"},
    {"tooltips/fill", Fill::Gradient(0xFF000000, 0xFF000000, 0xD0000000, 0xD0000000).serialize()},
    {"launchpad/bg_anim_allowed", "1"},
    {"launchpad/bg", Fill::Gradient(0xFF000000,0xFF000000,0xFF000000,0xFF202020).serialize()},
    {"launchpad/effects_color", "FFFFFFFF"},
    {"launchpad/hours_color", "FFFFFFFF"},
    {"launchpad/minutes_color", "FFFFFFFF"},
    {"launchpad/seconds_color", "FFFFFFFF"},
    {"launchpad/stars_color", "FFFDFFAB"},
    {"launchpad/last_open_files/bg", Fill::Gradient(0x60000000, 0x60000000, 0x90909090, 0x90000000).serialize()},
    {"launchpad/last_open_files/not_found", "78FF8080"},
    {"maineditor/bg_anim_allowed", "1"},
    {"maineditor/accent", "FFFFFFFF"},
    {"maineditor/accent_alt", "FF000000"},
    {"maineditor/canvas_border", "FFFFFFFF"},
    {"maineditor/canvas_border_alt", "FF000000"},
    {"maineditor/bg", Fill::Gradient(0xFF000000,0xFF000000,0xFF000000,0xFF202020).serialize()},
    {"maineditor/bg_alt", Fill::Gradient(0xFFDFDFDF,0xFFDFDFDF,0xFFDFDFDF,0xFF808080).serialize()},
    {"maineditor/comments/fill", Fill::Gradient(0xA0000000, 0xA0000000, 0x70000000, 0x70000000).serialize()},
    {"maineditor/colorpicker/bg_autocolor", "1"},
    {"maineditor/colorpicker/scrollpanel/bg", Fill::Solid(0x40000000).serialize()},
    {"maineditor/colorpicker/eraser_bg", Fill::Gradient(0x80000000, 0x80000000, 0x80707070, 0x80000000).serialize()},
    {"maineditor/colorpicker/eraser_active_bg", Fill::Gradient(0x80707070, 0x80000000, 0x80FFFFFF, 0x80707070).serialize()},
    {"maineditor/colorpicker/color_red", "FFFF3232"},
    {"maineditor/colorpicker/color_green", "FF50FF50"},
    {"maineditor/colorpicker/color_blue", "FF189AFF"},
    {"maineditor/brushpicker/tool_bg", Fill::Gradient(0xD0000000, 0xD0000000, 0xD0000000, 0xD0505050).serialize()},
    {"maineditor/brushpicker/tool_withrightclick_bg", Fill::Gradient(0xD0000000, 0xD0000000, 0xD0000000, 0xD000AEFF).serialize()},
    {"maineditor/brushpicker/tool_selected_bg", Fill::Gradient(0x80FFFFFF, 0x40FFFFFF, 0x40FFFFFF, 0x40000000).serialize()},
    {"maineditor/brushpicker/tool_selected_withrightclick_bg", Fill::Gradient(0x80FFFFFF, 0x40FFFFFF, 0x40FFFFFF, 0xD000AEFF).serialize()},
    {"maineditor/brushpicker/tool_border", "50FFFFFF"},
    {"maineditor/brushpicker/tool_withrightclick_border", "8000AEFF"},
    {"maineditor/brushpicker/pattern_active_bg", Fill::Gradient(0x80000000, 0x80000000, 0x80FFFFFF, 0x80FFFFFF).serialize()},
    {"maineditor/brushpicker/pattern_bg", Fill::Solid(0xD0000000).serialize()},
    {"maineditor/brushpicker/option_active_bg", Fill::Gradient(0xD0000000, 0xD0000000, 0xD0606060, 0xD0606060).serialize()},
    {"maineditor/brushpicker/option_bg", Fill::Solid(0xD0000000).serialize()},
    {"maineditor/layerpicker/hide_active_fill", Fill::Gradient(0x00FFFFFF, 0x70FFFFFF, 0x00FFFFFF, 0x70FFFFFF).serialize()},
    {"maineditor/layerpicker/active_layer_fill", Fill::Gradient(0x70FFFFFF, 0x00FFFFFF, 0x70FFFFFF, 0x00FFFFFF).serialize()},
    {"maineditor/layerpicker/active_variant_fill", Fill::Gradient(0x00FFFFFF, 0x70FFFFFF, 0x00FFFFFF, 0x70FFFFFF).serialize()},
    {"maineditor/framepicker/playpause_button/paused", Fill::Solid(0xA0000000).serialize()},
    {"maineditor/framepicker/playpause_button/playing", Fill::Gradient(0xA0909090, 0xA0000000, 0xA0909090, 0xA0000000).serialize()},
    {"maineditor/framepicker/active_frame_fill", Fill::Gradient(0x80FFFFFF, 0x80FFFFFF, 0x20FFFFFF, 0x20FFFFFF).serialize()},
    {"maineditor/framepicker/traced_frame_fill", Fill::Gradient(0x80808080, 0x80808080, 0x20000000, 0x20000000).serialize()},
    {"maineditor/joystick/border", "3CFFFFFF"},
    {"maineditor/joystick/active_bg", Fill::Solid(0xA0000000).serialize()},
    {"popup/bg", Fill::Solid(0xD0000000).serialize()},
    {"popup/filepicker/directory_color", "FFFFFC7B"},
    {"popup/filepicker/file_matching_color", "FFFFFFFF"},
    {"popup/filepicker/file_nonmatching_color", "FF808080"},
    {"popup/filepicker/symlink_color", "FFC3DBFF"},
    {"popup/filepicker/panel_bg", Fill::Gradient(0xFF000000, 0xFF000000, 0xFF101010, 0xFF101010).serialize()},
    {"popup/chooseformat/favourite_bg", Fill::Gradient(0xD02D2C19, 0xD0000000, 0xD02D2C19, 0xD0000000).serialize()},
    {"popup/chooseformat/favourite_text", "FFFFF38A"},
    {"popup/chooseformat/highlight_bg", Fill::Gradient(0xD0192D2C, 0xD0000000, 0xD0192D2C, 0xD0000000).serialize()},
    {"popup/chooseformat/highlight_text", "FF8AFFFA"},
    {"ui/label/color", "FFFFFFFF"},
    {"ui/slider/bg", Fill::Solid(0xA0000000).serialize()},
    {"ui/slider/border_focused", "80FFFFFF"},
    {"ui/slider/border_unfocused", "30FFFFFF"},
    {"ui/slider/ind_shadow", "FF000000"},
    {"ui/slider/ind_body", "FFFFFFFF"},
    {"ui/tabs/bg_unfocused", Fill::Solid(0xB0000000).serialize()},
    {"ui/tabs/bg_focused", Fill::Gradient(0xC0000000,0xC0000000,0xC0404040,0xC0606060).serialize()},
    {"ui/panel/border", "30FFFFFF"},
    {"ui/panel/focusborder", "FFFFFFFF"},
    {"ui/panel/bg_unfocused", Fill::Gradient(0x90303030,0x90101010,0x90101010,0x90101010).serialize()},
    {"ui/panel/bg_focused", Fill::Gradient(0xA0303030,0xA0101010,0xA0101010,0xA0101010).serialize()},
    {"ui/panel/bg_unfocused_blurbehind", Fill::Gradient(0x90101010,0x90000000,0x90000000,0x90000000).serialize()},
    {"ui/panel/bg_focused_blurbehind", Fill::Gradient(0xA0101010,0xA0000000,0xA0000000,0xA0000000).serialize()},
    {"ui/scrollpanel/bg", Fill::Solid(0xe0000000).serialize()},
    {"ui/scrollpanel/border", "20FFFFFF"},
    {"ui/scrollpanel/scrollbar_border", "40FFFFFF"},
    {"ui/scrollpanel/handle_vertical_fill", Fill::Gradient(0x40FFFFFF,0x90FFFFFF,0x40FFFFFF,0x90FFFFFF).serialize()},
    {"ui/scrollpanel/handle_horizontal_fill", Fill::Gradient(0x40FFFFFF,0x40FFFFFF,0x90FFFFFF,0x90FFFFFF).serialize()},
    {"ui/scrollpanel/handle_border", "A0FFFFFF"},
    {"ui/button/bg", Fill::Solid(0xD0000000).serialize()},
    {"ui/button/border", "30FFFFFF"},
    {"ui/button/focushighlight", "40FFFFFF"},
    {"ui/button/text_focused", "D0FFFFFF"},
    {"ui/button/text_unfocused", "FFFFFFFF"},
    {"ui/button/hover_highlight", Fill::Gradient(0x10FFFFFF, 0x10FFFFFF, 0x40FFFFFF, 0x40FFFFFF).serialize()},
    {"ui/button/hover_highlight_border", "70FFFFFF"},
    {"ui/textfield/bg", Fill::Solid(0xFF000000).serialize()},
    {"ui/textfield/bg_invalid", Fill::Gradient(0xFF600000, 0xFF300000, 0xFF600000, 0xFF300000).serialize()},
    {"ui/textfield/border", "30FFFFFF"},
    {"ui/textfield/text", "FFFFFFFF"},
    {"ui/textfield/hover_highlight", Fill::Gradient(0x10FFFFFF, 0x10FFFFFF, 0x40FFFFFF, 0x40FFFFFF).serialize()},
    {"ui/textfield/hover_highlight_border", "70FFFFFF"},
    {"ui/textfield/focushighlight", "80FFFFFF"},
    {"ui/dropdown/bg", Fill::Solid(0xD0000000).serialize()},
    {"ui/dropdown/bg_highlight", Fill::Gradient(0x10FFFFFF, 0x00FFFFFF, 0x10FFFFFF, 0x00FFFFFF).serialize()},
    {"ui/dropdown/text", "D0FFFFFF"},
    {"ui/dropdown/border", "30FFFFFF"}, 
    {"ui/dropdown/indicator", "FFFFFFFF"}, 
    {"ui/checkbox/checkmark", "FFFFFFFF"},
    {"actionbar/bg", Fill::Gradient(0x80000000, 0x80000000, 0x60000000, 0x60000000).serialize()},
    {"actionbar/separator", "40FFFFFF"},
    {"navbar/bg_unfocused", Fill::Solid(0x90000000).serialize()},
    {"navbar/bg_focused", Fill::Solid(0xA0000000).serialize()},
    {"navbar/button/bg", Fill::Gradient(0x70424242, 0x70424242, 0x70000000, 0x70000000).serialize()},
    {"navbar/sectionhint", "FFC8C8C8"},
    {"navbar/sectionhint_bg", Fill::ThreePointVerticalGradient(0xFF000000, 0xFF000000, 0xE0000000, 0xE0000000, 0x00000000, 0x00000000).serialize()},
    {"navbar/actionhint", "FFE6E6E6"},
    {"navbar/actionhint_bg", Fill::Gradient(0xFF000000, 0x00000000, 0xFF000000, 0x00000000).serialize()},
    {"navbar/action_bg", Fill::Gradient(0xEA121212, 0xEA121212, 0xEA000000, 0xEA000000).serialize()},
    {"window/frameless/frame", "30FFFFFF"},
    {"window/frameless/window_button", Fill::Gradient(0xD0202020, 0xD0202020, 0xD0000000, 0xD0000000).serialize()},
    {"window/frameless/window_button_border", "30FFFFFF"},
    {"window/frameless/window_button_icon", "FFFFFFFF"},
    {"window/frameless/window_button_highlight", Fill::Gradient(0xD0303030, 0xD0303030, 0xD0606060, 0xD0606060).serialize()},
    {"window/frameless/window_close_button_highlight", Fill::Gradient(0xD0300000, 0xD0300000, 0xD0600000, 0xD0600000).serialize()},
    {"window/sessionlist/bg", Fill::Solid(0x20FFFFFF).serialize()},
    {"window/sessionlist/active_bg", Fill::Solid(0x80FFFFFF).serialize()},
    {"window/sessionlist/fav_bg", Fill::Solid(0x2000FF00).serialize()},
    {"window/sessionlist/fav_active_bg", Fill::Solid(0x8000FF00).serialize()},
    {"window/sessionlist/linked_indicator", "FF93D2FF"},
    {"notification/bg", "F0000000"},
    {"notification/text_title", "FFFFFFFF"},
    {"notification/text_msg", "D0FFFFFF"},
};

std::unordered_map<std::string, std::string> setupVisualConfigFromSimpleValues(nlohmann::json& simpleObj) {

    std::string strFG = (std::string)simpleObj["fg"];
    std::string strBG = (std::string)simpleObj["bg"];
    std::string strBG2 = (std::string)simpleObj["bg2"];

    u32 backgroundDeep = simpleObj.contains("bg2") ? std::stoul(strBG2, NULL, 16) : 0xFF000000;
    u32 background = simpleObj.contains("bg") ? std::stoul(strBG, NULL, 16) : 0xFF000000;
    u32 foreground = simpleObj.contains("fg") ? std::stoul(strFG, NULL, 16) : 0xFF000000;
    u32 colorToolAlt = simpleObj.contains("color_toolalt") ? std::stoul((std::string)simpleObj["color_toolalt"], NULL, 16) : 0xFF00AEFF;
    u32 colorActive = simpleObj.contains("color_active") ? std::stoul((std::string)simpleObj["color_active"], NULL, 16) : foreground;

    backgroundDeep |= strBG2.size() <= 6 ? 0xFF000000 : 0;
    background |= strBG.size() <= 6 ? 0xFF000000 : 0;
    foreground |= strFG.size() <= 6 ? 0xFF000000 : 0;

    bool generateGradients = simpleObj.contains("gen_gradients") ? (simpleObj["gen_gradients"] == true) : true;

    std::unordered_map<std::string, std::string> r{};

    //background deep
    r["navbar/bg_unfocused"] = Fill::Solid(modAlpha(backgroundDeep, 0x90)).serialize();
    r["navbar/bg_focused"] = Fill::Solid(modAlpha(backgroundDeep, 0xA0)).serialize();
    r["ui/scrollpanel/bg"] = Fill::Solid(backgroundDeep).serialize();
    r["maineditor/colorpicker/scrollpanel/bg"] = Fill::Solid(modAlpha(backgroundDeep, 0x40)).serialize();
    r["actionbar/bg"] = Fill::Solid(modAlpha(backgroundDeep, 0x80)).serialize();
    r["ui/button/bg"] = Fill::Solid(backgroundDeep).serialize();
    r["ui/dropdown/bg"] = Fill::Solid(backgroundDeep).serialize();
    r["ui/textfield/bg"] = Fill::Solid(backgroundDeep).serialize();
    r["ui/slider/bg"] = Fill::Solid(backgroundDeep).serialize();
    r["ui/tabs/bg_unfocused"] = Fill::Solid(modAlpha(backgroundDeep, 0xB0)).serialize();
    r["maineditor/accent_alt"] = frmt("{:08X}", backgroundDeep);
    r["maineditor/canvas_border_alt"] = frmt("{:08X}", backgroundDeep);
    r["notification/bg"] = frmt("{:08X}", backgroundDeep);
    r["maineditor/brushpicker/option_bg"] = Fill::Solid(modAlpha(backgroundDeep, 0xD0)).serialize();
    r["maineditor/brushpicker/pattern_bg"] = Fill::Solid(modAlpha(backgroundDeep, 0xD0)).serialize();
    r["general/bottombar"] = Fill::Solid(modAlpha(backgroundDeep, 0xB0)).serialize();
    r["ui/slider/ind_shadow"] = frmt("{:08X}", backgroundDeep);
    r["navbar/sectionhint_bg"] = Fill::ThreePointVerticalGradient(
        modAlpha(backgroundDeep, 0xFF),
        modAlpha(backgroundDeep, 0xFF),
        modAlpha(backgroundDeep, 0xE0),
        modAlpha(backgroundDeep, 0xE0),
        modAlpha(backgroundDeep, 0x00),
        modAlpha(backgroundDeep, 0x00)).serialize();
    r["navbar/actionhint_bg"] = Fill::Gradient(
        modAlpha(backgroundDeep, 0xFF),
        modAlpha(backgroundDeep, 0x00),
        modAlpha(backgroundDeep, 0xFF),
        modAlpha(backgroundDeep, 0x00)).serialize();
    r["maineditor/joystick/active_bg"] = Fill::Solid(modAlpha(backgroundDeep, 0xA0)).serialize();

    //background
    r["ui/panel/bg_unfocused_blurbehind"] = Fill::Solid(modAlpha(background, 0x90)).serialize();
    r["ui/panel/bg_focused_blurbehind"] = Fill::Solid(modAlpha(background, 0xA0)).serialize();
    r["ui/panel/bg_unfocused"] = Fill::Solid(modAlpha(background, 0xB0)).serialize();
    r["ui/panel/bg_focused"] = Fill::Solid(modAlpha(background, 0xC0)).serialize();
    r["popup/bg"] = Fill::Solid(modAlpha(background, 0xD0)).serialize();

    //foreground
    r["launchpad/effects_color"] = frmt("{:08X}", foreground);
    r["launchpad/hours_color"] = frmt("{:08X}", foreground);
    r["launchpad/minutes_color"] = frmt("{:08X}", foreground);
    r["launchpad/seconds_color"] = frmt("{:08X}", foreground);
    r["ui/label/color"] = frmt("{:08X}", foreground);
    r["ui/scrollpanel/border"] = frmt("{:08X}", modAlpha(foreground, 0x20));
    r["ui/button/border"] = frmt("{:08X}", modAlpha(foreground, 0x30));
    r["ui/button/text_focused"] = frmt("{:08X}", modAlpha(foreground, 0xD0));
    r["ui/button/text_unfocused"] = frmt("{:08X}", foreground);
    r["maineditor/accent"] = frmt("{:08X}", foreground);
    r["maineditor/canvas_border"] = frmt("{:08X}", foreground);
    r["ui/panel/border"] = frmt("{:08X}", modAlpha(foreground, 0x30));
    r["ui/textfield/border"] = frmt("{:08X}", modAlpha(foreground, 0x30));
    r["ui/textfield/text"] = frmt("{:08X}", foreground);
    r["ui/dropdown/border"] = frmt("{:08X}", modAlpha(foreground, 0x30));
    r["ui/dropdown/text"] = frmt("{:08X}", foreground);
    r["navbar/sectionhint"] = frmt("{:08X}", foreground);
    r["navbar/actionhint"] = frmt("{:08X}", foreground);
    r["general/icon_color_mod"] = frmt("{:08X}", foreground);
    r["window/frameless/frame"] = frmt("{:08X}", modAlpha(foreground, 0x30));
    r["window/frameless/window_button_border"] = frmt("{:08X}", modAlpha(foreground, 0x30));
    r["window/frameless/window_button_icon"] = frmt("{:08X}", foreground);
    r["notification/text_title"] = frmt("{:08X}", foreground);
    r["notification/text_msg"] = frmt("{:08X}", modAlpha(foreground, 0xD0));
    r["maineditor/brushpicker/tool_border"] = frmt("{:08X}", modAlpha(foreground, 0x50));
    r["ui/checkbox/checkmark"] = frmt("{:08X}", foreground);
    r["ui/dropdown/indicator"] = frmt("{:08X}", foreground);
    r["ui/slider/border_focused"] = frmt("{:08X}", modAlpha(foreground, 0x80));
    r["ui/slider/border_unfocused"] = frmt("{:08X}", modAlpha(foreground, 0x30));
    r["general/otherscreen_bg_lines"] = frmt("{:08X}", foreground);
    r["general/otherscreen/foreground"] = frmt("{:08X}", foreground);
    r["actionbar/separator"] = frmt("{:08X}", modAlpha(foreground, 0x40));
    r["ui/slider/ind_body"] = frmt("{:08X}", foreground);
    r["window/sessionlist/bg"] = Fill::Solid(modAlpha(foreground, 0x20)).serialize();
    r["window/sessionlist/active_bg"] = Fill::Solid(modAlpha(foreground, 0xFF)).serialize();
    r["maineditor/joystick/border"] = frmt("{:08X}", modAlpha(foreground, 0x3C));

    //alt tool color
    r["maineditor/brushpicker/tool_withrightclick_border"] = frmt("{:08X}", modAlpha(colorToolAlt, 0x80));

    //active color
    r["ui/panel/focusborder"] = frmt("{:08X}", colorActive);
    r["ui/button/focushighlight"] = frmt("{:08X}", modAlpha(colorActive, 0x40));
    r["ui/textfield/focushighlight"] = frmt("{:08X}", modAlpha(colorActive, 0x80));
    r["ui/button/hover_highlight_border"] = frmt("{:08X}", modAlpha(colorActive, 0x70));
    r["ui/button/hover_highlight"] = Fill::Gradient(
        modAlpha(colorActive, 0x10), 
        modAlpha(colorActive, 0x10), 
        modAlpha(colorActive, 0x40), 
        modAlpha(colorActive, 0x40)).serialize();
    r["ui/textfield/hover_highlight_border"] = frmt("{:08X}", modAlpha(colorActive, 0x70));
    r["ui/textfield/hover_highlight"] = Fill::Gradient(
        modAlpha(colorActive, 0x10), 
        modAlpha(colorActive, 0x10), 
        modAlpha(colorActive, 0x40), 
        modAlpha(colorActive, 0x40)).serialize();

    //mix of multiple
    if (generateGradients) {
        r["ui/tabs/bg_focused"] = Fill::Gradient(modAlpha(backgroundDeep, 0xC0),
            modAlpha(backgroundDeep, 0xC0),
            modAlpha(alphaBlend(colorActive, modAlpha(backgroundDeep, 0xA0)), 0xC0),
            modAlpha(alphaBlend(colorActive, modAlpha(backgroundDeep, 0xA0)), 0xC0)).serialize();

        r["navbar/button/bg"] = Fill::Gradient(modAlpha(backgroundDeep, 0x70),
            modAlpha(backgroundDeep, 0x70),
            modAlpha(alphaBlend(foreground, modAlpha(backgroundDeep, 0xA0)), 0x70),
            modAlpha(alphaBlend(foreground, modAlpha(backgroundDeep, 0xA0)), 0x70)).serialize();

        r["launchpad/bg"] = Fill::Gradient(backgroundDeep, backgroundDeep, backgroundDeep, alphaBlend(backgroundDeep, modAlpha(foreground, 0x20))).serialize();

        r["maineditor/bg"] = Fill::Gradient(backgroundDeep, backgroundDeep, backgroundDeep, alphaBlend(backgroundDeep, modAlpha(foreground, 0x20))).serialize();

        r["general/otherscreen_bg"] = Fill::Gradient(backgroundDeep, backgroundDeep, backgroundDeep, alphaBlend(backgroundDeep, modAlpha(foreground, 0x20))).serialize();

        r["maineditor/bg_alt"] = Fill::Gradient(
            alphaBlend(foreground, 0x20000000), 
            alphaBlend(foreground, 0x20000000), 
            alphaBlend(foreground, 0x20000000), 
            alphaBlend(foreground, modAlpha(backgroundDeep, 0x80))).serialize();
        r["ui/dropdown/bg_highlight"] = Fill::Gradient(
            modAlpha(foreground, 0x10),
            modAlpha(foreground, 0x00),
            modAlpha(foreground, 0x10),
            modAlpha(foreground, 0x00)).serialize();

        r["maineditor/layerpicker/active_layer_fill"] = Fill::Gradient(
            modAlpha(colorActive, 0x70),
            modAlpha(colorActive, 0x00),
            modAlpha(colorActive, 0x70),
            modAlpha(colorActive, 0x00)).serialize();

        r["maineditor/layerpicker/active_variant_fill"] = Fill::Gradient(
            modAlpha(colorActive, 0x00),
            modAlpha(colorActive, 0x70),
            modAlpha(colorActive, 0x00),
            modAlpha(colorActive, 0x70)).serialize();

        r["maineditor/layerpicker/hide_active_fill"] = Fill::Gradient(
            modAlpha(colorActive, 0x00),
            modAlpha(colorActive, 0x70),
            modAlpha(colorActive, 0x00),
            modAlpha(colorActive, 0x70)).serialize();

        r["launchpad/last_open_files/bg"] = Fill::Gradient(
            modAlpha(background, 0x70),
            modAlpha(background, 0x70),
            modAlpha(alphaBlend(background, modAlpha(foreground, 0x90)), 0x90),
            modAlpha(background, 0x90)).serialize();

        r["window/frameless/window_button"] = Fill::Gradient(
            alphaBlend(backgroundDeep, modAlpha(foreground, 0x20)), 
            alphaBlend(backgroundDeep, modAlpha(foreground, 0x20)), 
            modAlpha(backgroundDeep, 0xD0), 
            modAlpha(backgroundDeep, 0xD0)).serialize();

        r["maineditor/brushpicker/tool_bg"] = Fill::Gradient(
            modAlpha(backgroundDeep, 0xD0), 
            modAlpha(backgroundDeep, 0xD0), 
            modAlpha(backgroundDeep, 0xD0), 
            modAlpha(alphaBlend(backgroundDeep, modAlpha(foreground, 0x50)), 0xD0)).serialize();

        r["maineditor/brushpicker/tool_selected_bg"] = Fill::Gradient(
            modAlpha(colorActive, 0x80),
            modAlpha(colorActive, 0x40),
            modAlpha(colorActive, 0x40),
            modAlpha(backgroundDeep, 0x40)).serialize();

        r["maineditor/brushpicker/tool_selected_withrightclick_bg"] = Fill::Gradient(
            modAlpha(colorActive, 0x80),
            modAlpha(colorActive, 0x40),
            modAlpha(colorActive, 0x40),
            modAlpha(colorToolAlt, 0xD0)).serialize();

        r["maineditor/brushpicker/option_active_bg"] = Fill::Gradient(
            modAlpha(backgroundDeep, 0xD0),
            modAlpha(backgroundDeep, 0xD0),
            modAlpha(alphaBlend(backgroundDeep, modAlpha(colorActive, 0x60)), 0xD0),
            modAlpha(alphaBlend(backgroundDeep, modAlpha(colorActive, 0x60)), 0xD0)).serialize();

        r["maineditor/brushpicker/pattern_active_bg"] = Fill::Gradient(
            modAlpha(backgroundDeep, 0x80),
            modAlpha(backgroundDeep, 0x80),
            modAlpha(colorActive, 0x80),
            modAlpha(colorActive, 0x80)).serialize();

        r["navbar/action_bg"] = Fill::Gradient(
            modAlpha(alphaBlend(backgroundDeep, modAlpha(foreground, 0x12)), 0xEA), 
            modAlpha(alphaBlend(backgroundDeep, modAlpha(foreground, 0x12)), 0xEA), 
            modAlpha(backgroundDeep, 0xEA), 
            modAlpha(backgroundDeep, 0xEA)).serialize();

        r["maineditor/brushpicker/tool_withrightclick_bg"] = Fill::Gradient(
            modAlpha(backgroundDeep, 0xD0), 
            modAlpha(backgroundDeep, 0xD0), 
            modAlpha(backgroundDeep, 0xD0), 
            modAlpha(colorToolAlt, 0xD0)).serialize();

        r["maineditor/colorpicker/eraser_bg"] = Fill::Gradient(
            modAlpha(backgroundDeep, 0x80),
            modAlpha(backgroundDeep, 0x80),
            modAlpha(alphaBlend(backgroundDeep, modAlpha(foreground, 0x70)), 0x80),
            modAlpha(backgroundDeep, 0x80)).serialize();

        r["maineditor/colorpicker/eraser_active_bg"] = Fill::Gradient(
            modAlpha(alphaBlend(backgroundDeep, modAlpha(colorActive, 0x70)), 0x80),
            modAlpha(backgroundDeep, 0x80),
            modAlpha(colorActive, 0x80),
            modAlpha(alphaBlend(backgroundDeep, modAlpha(colorActive, 0x70)), 0x80)).serialize();

        r["popup/filepicker/panel_bg"] = Fill::Gradient(
            backgroundDeep, 
            backgroundDeep, 
            alphaBlend(backgroundDeep, modAlpha(foreground, 0x10)), 
            alphaBlend(backgroundDeep, modAlpha(foreground, 0x10))).serialize();
    }
    else {
        r["ui/tabs/bg_focused"] = Fill::Solid(background).serialize();
        r["navbar/button/bg"] = Fill::Solid(backgroundDeep).serialize();
        r["launchpad/bg"] = Fill::Solid(backgroundDeep).serialize();
        r["maineditor/bg"] = Fill::Solid(backgroundDeep).serialize();
        r["general/otherscreen_bg"] = Fill::Solid(backgroundDeep).serialize();
        r["maineditor/bg_alt"] = Fill::Solid(alphaBlend(foreground, 0x20000000)).serialize();
        r["ui/dropdown/bg_highlight"] = Fill::None().serialize();
        r["maineditor/layerpicker/active_layer_fill"] = Fill::Solid(modAlpha(colorActive, 0x70)).serialize();
        r["maineditor/layerpicker/active_variant_fill"] = Fill::Solid(modAlpha(colorActive, 0x70)).serialize();
        r["maineditor/layerpicker/hide_active_fill"] = Fill::Solid(modAlpha(colorActive, 0x70)).serialize();
        r["launchpad/last_open_files/bg"] = Fill::Solid(background).serialize();
        r["window/frameless/window_button"] = Fill::Solid(backgroundDeep).serialize();
        r["maineditor/brushpicker/tool_bg"] = Fill::Solid(modAlpha(backgroundDeep, 0xD0)).serialize();
        r["maineditor/brushpicker/tool_selected_bg"] = Fill::Solid(modAlpha(colorActive, 0x70)).serialize();
        r["maineditor/brushpicker/tool_selected_withrightclick_bg"] = Fill::Solid(modAlpha(colorActive, 0x70)).serialize();
        r["maineditor/brushpicker/option_active_bg"] = Fill::Solid(modAlpha(colorActive, 0x60)).serialize();
        r["maineditor/brushpicker/pattern_active_bg"] = Fill::Solid(modAlpha(colorActive, 0x80)).serialize();
        r["navbar/action_bg"] = Fill::Solid(modAlpha(backgroundDeep, 0xEA)).serialize();
        r["maineditor/brushpicker/tool_withrightclick_bg"] = Fill::Solid(modAlpha(backgroundDeep, 0xD0)).serialize();
        r["maineditor/colorpicker/eraser_bg"] = Fill::Solid(modAlpha(backgroundDeep, 0x80)).serialize();
        r["maineditor/colorpicker/eraser_active_bg"] = Fill::Solid(modAlpha(colorActive, 0x80)).serialize();
        r["popup/filepicker/panel_bg"] = backgroundDeep;
    }

    return r;
}

std::vector<VisualConfigObserver*> VisualConfigObserver::observers = {};
std::map<SDL_Renderer*, std::map<std::string, SDL_Texture*>> visualConfigTextureCache = {};

std::unordered_map<std::string, std::string> customVisualConfig = {};
PlatformNativePathString customVisualConfigRoot;
bool customVisualConfigLoaded = false;

std::string visualConfigValue(std::string key) {
    if (customVisualConfig.contains(key)) {
        return customVisualConfig[key];
    }
    else if (defaultVisualConfig.contains(key)) {
        return defaultVisualConfig[key];
    } 
    else {
        return "";
    }
}
Fill visualConfigFill(std::string key) {
    return Fill::deserialize(visualConfigValue(key));
}

u32 visualConfigHexU32(std::string key)
{
    std::string value = visualConfigValue(key);
    if (!value.empty()) {
        try {
            return std::stoul(value, nullptr, 16) | (value.size() <= 6 ? 0xFF000000 : 0);
        }
        catch (std::exception& e) {
            logerr(frmt("Error parsing hex value for key {}: {}", key, e.what()));
            
        }
    }
    return 0xFFFFFFFF;
}

SDL_Color visualConfigColor(std::string key)
{
    u32 hex = visualConfigHexU32(key);
    return uint32ToSDLColor(hex);
}

void evalVisualConfigJsonTree(nlohmann::json& object, std::unordered_map<std::string, std::string>& target, std::string jsonPathNow = "") {
    for (auto& [key, value] : object.items()) {
        if (value.is_string()) {
            target[jsonPathNow + key] = value.get<std::string>();
        }
        else if (value.is_number_integer()) {
            target[jsonPathNow + key] = std::to_string(value.get<int>());
        }
        else if (value.is_boolean()) {
            target[jsonPathNow + key] = value.get<bool>() ? "true" : "false";
        }
        else if (value.is_object()) {
            evalVisualConfigJsonTree(value, target, jsonPathNow + key + "/");
        }
        else {
            logerr(frmt("Unknown type in visual config JSON: {}", value.dump().c_str()));
        }
    }
}

std::unordered_map<std::string, std::string> loadVisualConfigFromString(std::string str) {
    try {
        nlohmann::json j = nlohmann::json::parse(str);
        std::unordered_map<std::string, std::string> conf;
        if (j.contains("simple")) {
            conf = setupVisualConfigFromSimpleValues(j["simple"]);
        }
        evalVisualConfigJsonTree(j, conf);
        return conf;
    }
    catch (std::exception& e) {
        logerr(frmt("Error reading visual configuration:\n  {}", e.what()));
        return {};
    }
}

std::unordered_map<std::string, std::string> loadVisualConfig(PlatformNativePathString path) {
    if (path.starts_with(convertStringOnWin32("default:"))) {
        std::string vcName = convertStringToUTF8OnWin32(path).substr(8);
        return defaultThemes.contains(vcName) ? loadVisualConfigFromString(defaultThemes[vcName]) : std::unordered_map<std::string, std::string>{};
    }

    std::ifstream infile = platformOpenIFStream(path);
    if (infile.is_open()) {
        nlohmann::json j;
        try {
            infile >> j;
            std::unordered_map<std::string, std::string> conf;
            if (j.contains("simple")) {
                conf = setupVisualConfigFromSimpleValues(j["simple"]);
            }
            evalVisualConfigJsonTree(j, conf);
            infile.close();
            return conf;
        }
        catch (std::exception& e) {
            logerr(frmt("Error reading visual configuration {}:\n  {}", convertStringToUTF8OnWin32(path), e.what()));
            g_addNotificationFromThread(ErrorNotification(frmt("Error reading {}", fileNameFromPath(convertStringToUTF8OnWin32(path))), e.what()));
            return {};
        }
    }
    else {
        logerr(frmt("Error opening file for reading: {}", convertStringToUTF8OnWin32(path)));
        return {};
    }
}

u32 ParseKDEColor(std::string k) {
    try {
        auto s = splitString(k, ',');
        return PackRGBAtoARGB(
            std::stoul(s[0]),
            std::stoul(s[1]),
            std::stoul(s[2]),
            255
        );
    }
    catch (std::exception&) {
        return 0xFF000000;
    }
}

std::unordered_map<std::string, std::string> loadVisualConfigFromKDEColorScheme(PlatformNativePathString path) {
    auto ini = parseINIWithSections(path);
    if (!ini.empty()) {
        nlohmann::json j = nlohmann::json::object();
        j["meta"] = nlohmann::json::object();
        j["meta"]["ver"] = "1";
        j["meta"]["name"] = ini["General"]["Name"];
        j["meta"]["description"] = ini["General"]["Description"];
        j["meta"]["author"] = "[KDE theme importer]";

        j["maineditor"] = nlohmann::json::object();
        j["maineditor"]["colorpicker"] = nlohmann::json::object();
        j["maineditor"]["colorpicker"]["bg_autocolor"] = "0";

        j["simple"] = nlohmann::json::object();
        j["simple"]["bg2"] = frmt("{:08X}", ParseKDEColor(ini["Colors:View"]["BackgroundNormal"]));
        j["simple"]["bg"] = frmt("{:08X}", ParseKDEColor(ini["Colors:View"]["BackgroundAlternate"]));
        j["simple"]["fg"] = frmt("{:08X}", ParseKDEColor(ini["Colors:Window"]["ForegroundNormal"]));
        j["simple"]["color_active"] = frmt("{:08X}", ParseKDEColor(ini["Colors:Selection"]["BackgroundNormal"]));
        j["simple"]["gen_gradients"] = true;

        j["ui"] = nlohmann::json::object();
        j["ui"]["button"] = nlohmann::json::object();
        j["ui"]["button"]["bg"] = Fill::Solid(ParseKDEColor(ini["Colors:Button"]["BackgroundNormal"])).serialize();

        return loadVisualConfigFromString(j.dump());
    }
    else {
        logerr(frmt("Error opening file for reading: {}", convertStringToUTF8OnWin32(path)));
        return {};
    }
}

bool g_usingDefaultVisualConfig()
{
    return !customVisualConfigLoaded;
}
PlatformNativePathString g_getCustomVisualConfigRoot() {
    return customVisualConfigRoot;
}

VisualConfigMeta makeVisualConfigMeta(std::unordered_map<std::string, std::string>& vc) {
    VisualConfigMeta meta{};
    meta.name = vc["meta/name"];
    meta.description = vc["meta/description"];
    try {
        meta.previewBG = vc.contains("ui/button/bg") ? Fill::deserialize(vc["ui/button/bg"])
            : meta.previewBG;
        meta.previewColor = vc.contains("ui/button/text_focused") ? uint32ToSDLColor(std::stoul(vc["ui/button/text_focused"], NULL, 16))
            : meta.previewColor;
    }
    catch (std::exception&) {}
    return meta;
}

std::vector<VisualConfigMeta> g_getAvailableVisualConfigs()
{
    PlatformNativePathString vcpath = platformEnsureDirAndGetConfigFilePath() + convertStringOnWin32("/visualconfigs");
    std::vector<VisualConfigMeta> ret;
    for (auto& [key, vc] : defaultThemes) {
        auto newvc = loadVisualConfigFromString(vc);
        VisualConfigMeta meta = makeVisualConfigMeta(newvc);
        meta.path = convertStringOnWin32("default:" + key);
        ret.push_back(meta);
    }

    for (auto& vc : platformListFilesInDir(vcpath)) {
        if (stringEndsWithIgnoreCase(convertStringToUTF8OnWin32(vc), ".json") 
            && !stringEndsWithIgnoreCase(convertStringToUTF8OnWin32(vc), "sample_config.json")) {

            auto newvc = loadVisualConfig(vc);
            VisualConfigMeta meta = makeVisualConfigMeta(newvc);
            meta.path = vc;
            ret.push_back(meta);
        }
        else if (stringEndsWithIgnoreCase(convertStringToUTF8OnWin32(vc), ".colors")) {
            auto newvc = loadVisualConfigFromKDEColorScheme(vc);
            VisualConfigMeta meta = makeVisualConfigMeta(newvc);
            meta.path = vc;
            ret.push_back(meta);
        }
        else if (std::filesystem::is_directory(vc)) {
            if (std::filesystem::exists(vc + convertStringOnWin32("/config.json"))) {
                try {
                    auto newvc = loadVisualConfig(vc + convertStringOnWin32("/config.json"));
                    VisualConfigMeta meta = makeVisualConfigMeta(newvc);
                    meta.path = vc;
                    ret.push_back(meta);
                }
                catch (std::exception& e) {
                    logerr(frmt("Error loading visual config {}: {}", convertStringToUTF8OnWin32(vc), e.what()));
                    continue;
                }
            }
        }
    }
    return ret;
}
bool g_loadVisualConfig(PlatformNativePathString path) {
    if (path.empty()) {
        clearVisualConfigTextureCache();
        customVisualConfig = {};
        customVisualConfigLoaded = false;
        customVisualConfigRoot = convertStringOnWin32("");
        return true;
    }
    else if (path.starts_with(convertStringOnWin32("default:"))) {
        clearVisualConfigTextureCache();
        customVisualConfig = loadVisualConfig(path);
        customVisualConfigLoaded = customVisualConfig.size() > 0;
        customVisualConfigRoot = convertStringOnWin32("");
        return customVisualConfigLoaded;
    }
    else if (std::filesystem::exists(path)) {
        if (stringEndsWithIgnoreCase(convertStringToUTF8OnWin32(path), ".json")) {
            customVisualConfig = loadVisualConfig(path);
            customVisualConfigLoaded = customVisualConfig.size() > 0;
            customVisualConfigRoot = platformEnsureDirAndGetConfigFilePath() + convertStringOnWin32("/visualconfigs");
            return customVisualConfigLoaded;
        }
        else if (stringEndsWithIgnoreCase(convertStringToUTF8OnWin32(path), ".colors")) {
            customVisualConfig = loadVisualConfigFromKDEColorScheme(path);
            customVisualConfigLoaded = customVisualConfig.size() > 0;
            customVisualConfigRoot = platformEnsureDirAndGetConfigFilePath() + convertStringOnWin32("/visualconfigs");
            return customVisualConfigLoaded;
        }
        else if (std::filesystem::exists(path + convertStringOnWin32("/config.json"))) {
            clearVisualConfigTextureCache();
            customVisualConfig = loadVisualConfig(path + convertStringOnWin32("/config.json"));
            customVisualConfigLoaded = customVisualConfig.size() > 0;
            customVisualConfigRoot = path;
            return customVisualConfigLoaded;
        }
    }
    return false;
}

std::unordered_map<std::string, std::string>& getDefaultVisualConf()
{
    return defaultVisualConfig;
}

void serializeVisualConfig(std::unordered_map<std::string, std::string>& conf, std::string path) {
    nlohmann::json j;
    for (auto& [key, value] : conf) {
        std::vector<std::string> path = splitString(key, '/');
        nlohmann::json* current = &j;
        for (const auto& part : path) {
            if (current->find(part) == current->end()) {
                (*current)[part] = nlohmann::json::object();
            }
            current = &(*current)[part];
        }
        (*current) = value;
    }
    std::ofstream fileout = platformOpenOFStream(convertStringOnWin32(path));
    if (fileout.is_open()) {
        fileout << j.dump(4);
    }
    else {
        logerr(frmt("Error opening file for writing: {}", path));
    }
    fileout.close();
}

SDL_Texture* getVisualConfigTexture(std::string key, SDL_Renderer* rd) {
    rd = rd == NULL ? g_rd : rd;
    if (visualConfigTextureCache[rd].contains(key)) {
        return visualConfigTextureCache[rd][key];
    }
    else {
        SDL_Texture* tex = IMGLoadAssetToTexture(key, rd);
        visualConfigTextureCache[rd][key] = tex;
        return tex;
    }
}

void clearVisualConfigTextureCache() {
    for (auto& [rd, texmap] : visualConfigTextureCache) {
        for (auto& [key, tex] : texmap) {
            tracked_destroyTexture(tex);
        }
    }
    visualConfigTextureCache.clear();
}