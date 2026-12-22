#include "io_base.h"
#include "io_palettes.h"
#include "../FileIO.h"

IPalette* readPltJASCPAL(PlatformNativePathString name)
{
    std::ifstream f = platformOpenIFStream(name);
    if (f.is_open()) {
        std::vector<uint32_t> newPalette;
        std::string line;
        std::getline(f, line);
        if (line.substr(0, 8) == "JASC-PAL") {
            f >> line;
            //should be 0100
            int count;
            f >> count;
            for (int x = 0; x < count; x++) {
                int r, g, b;
                f >> r >> g >> b;
                newPalette.push_back((0xff << 24) | (r << 16) | (g << 8) | b);
            }
            f.close();
            return new ImportedPalette("", newPalette);
        }
        f.close();
    }
    return NULL;
}

IPalette* readPltGIMPGPL(PlatformNativePathString name)
{
    std::ifstream f = platformOpenIFStream(name);
    if (f.is_open()) {
        std::string magic = "";
        std::string name = "";
        int columns = 0;
        int columnNow = 0;
        int lineN = 0;
        bool oldFormat = false;
        std::vector<u32> ret;

        while (!f.eof()) {
            std::string line;
            std::getline(f, line);

            if (line.substr(0, 1) == "#") {
                continue;
            }
            lineN++;
            if (lineN == 1) {
                magic = line;
                if (magic != "GIMP Palette") {
                    g_addNotification(ErrorNotification(TL("vsp.cmn.error"), "Invalid GIMP palette file"));
                    f.close();
                    return NULL;
                }
            }
            else if (stringStartsWithIgnoreCase(line, "name: ")) {
                name = line.substr(6);
            }
            else if (lineN == 3 && stringStartsWithIgnoreCase(line, "columns: ")) {
                columns = std::stoi(line.substr(9));
            }
            else if (line.size() > 3) {
                int r, g, b;
                std::istringstream iss(line);
                iss >> r >> g >> b;
                ret.push_back(PackRGBAtoARGB(r, g, b, 255));
            }
        }
        f.close();
        return new ImportedPalette(name, ret);
    }
    return NULL;
}

IPalette* readPltHEX(PlatformNativePathString name)
{
    std::ifstream f = platformOpenIFStream(name);
    if (f.is_open()) {
        std::vector<u32> ret;
        bool anyNonEmptyLine = false;
        while (!f.eof()) {
            std::string line;
            std::getline(f, line);
            if (line.size() > 0) {
                anyNonEmptyLine = true;
            }
            if (line.size() == 6 || line.size() == 8) {
                std::string r = line.substr(0, 2);
                std::string g = line.substr(2, 2);
                std::string b = line.substr(4, 2);
                std::string a = line.size() == 8 ? line.substr(6, 2) : "FF";
                int ri = std::stoi(r, 0, 16);
                int gi = std::stoi(g, 0, 16);
                int bi = std::stoi(b, 0, 16);
                int ai = std::stoi(a, 0, 16);
                ret.push_back(PackRGBAtoARGB(ri, gi, bi, ai));
            }
        }
        f.close();
        //allow empty files so that creating a new .hex palette works
        return (!anyNonEmptyLine || ret.size() > 0) ? new ImportedPalette("", ret) : NULL;
    }
    return NULL;
}

IPalette* readPltPDNTXT(PlatformNativePathString name)
{
    std::ifstream f = platformOpenIFStream(name);
    if (f.is_open()) {
        std::vector<uint32_t> ret;
        while (!f.eof()) {
            std::string line;
            std::getline(f, line);
            if (line.size() > 0 && line[0] == ';') {
                continue;
            }
            if (line.size() == 6 || line.size() == 8) {
                int idx = 0;
                std::string a = line.size() == 8 ? line.substr(idx++ * 2, 2) : "FF";
                std::string r = line.substr(idx++ * 2, 2);
                std::string g = line.substr(idx++ * 2, 2);
                std::string b = line.substr(idx++ * 2, 2);

                int ri = std::stoi(r, 0, 16);
                int gi = std::stoi(g, 0, 16);
                int bi = std::stoi(b, 0, 16);
                int ai = std::stoi(a, 0, 16);
                ret.push_back(PackRGBAtoARGB(ri, gi, bi, ai));
            }
        }
        f.close();
        return (ret.size() > 0) ? new ImportedPalette("", ret) : NULL;
    }
    return NULL;
}

u32 ParseKDEColorString(std::string k) {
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

//idea: move this and some other io to io/io_linux.h&cpp?
IPalette* readPltKDEColorScheme(PlatformNativePathString name)
{
    auto s = parseINIWithSections(name);
    if (s.size() > 0) {
        PaletteRows p{};
        for (auto& [sectionName, sectionVals] : s) {
            PaletteRow pr{};
            pr.name = sectionName;
            for (auto& [colorName, colorVal] : sectionVals) {

                std::regex colorParse("[0-9]+,[0-9]+,[0-9]+");
                if (std::regex_match(colorVal, colorParse)) {
                    pr.colors.push_back(NamedColor{ frmt("{}/{}", sectionName, colorName), ParseKDEColorString(colorVal) });
                }
            }
            p.push_back(pr);
        }
        ImportedPalette* newPalette = new ImportedPalette(s["General"]["Name"], p);
        newPalette->description = s["General"]["Description"];
        return newPalette;
    }
    return NULL;
}

bool writePltHEX(PlatformNativePathString path, IPalette* palette)
{
    std::ofstream f(std::filesystem::path(path), std::ios::out);
    if (f.is_open()) {
        for (u32& col : palette->toFlatColorValues()) {
            f << frmt("{:06x}\n", col & 0xFFFFFF);
        }
        f.close();
        return true;
    }
    return false;
}
