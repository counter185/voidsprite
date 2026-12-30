#pragma once
#include "maineditor.h"

class MainEditorPalettized :
    public MainEditor
{
public:

    int32_t pickedPaletteIndex = 0;

    std::vector<uint32_t> palette;
    //std::vector<LayerPalettized*> pltLayers;

    MainEditorPalettized(XY dimensions);
    MainEditorPalettized(LayerPalettized* layer);
    MainEditorPalettized(std::vector<LayerPalettized*> layers);
    MainEditorPalettized(std::vector<Frame*> framess);

    void eventFileSaved(int evt_id, PlatformNativePathString name, int exporterId) override;


    void SetPixel(XY position, uint32_t color, bool pushToLastColors = true, u8 symmetry = 0, bool ignoreIsolate = false) override;
    uint32_t getActiveColor() override;
    void setActiveColor(uint32_t col) override;
    uint32_t pickColorFromAllLayers(XY) override;
    void setPaletteIndex(u32 index, u32 color);
    void setPalette(std::vector<uint32_t> palette);
    void updatePalette();

    void playColorPickerVFX(bool inward) override;

    void setUpWidgets() override;
    void trySaveAsImage() override;
    void exportRGB(FileExporter* exporter, PlatformNativePathString name, OperationProgressReport* report);
    Layer* flattenFrame(Frame* f) override;
    Layer* newLayer() override;
    Layer* mergeLayers(Layer* bottom, Layer* top) override;
    void exportTilesIndividually() override;

    int32_t* makeFlatIndicesTable(Frame* f);
    Layer* flattenImageAndConvertToRGB(Frame* f);
    Layer* flattenImageWithoutConvertingToRGB();
    Layer* flattenFrameWithoutConvertingToRGB(Frame* fr);

    void tryExportRGB();
    void trySaveAsPalettizedImage();
    MainEditor* toRGBSession();
    void openInNormalRGBEditor();
};

