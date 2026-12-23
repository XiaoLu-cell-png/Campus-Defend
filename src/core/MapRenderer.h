// =============================================================================
//  MapRenderer.h  ·  地图美术（A 模块）
//  ---------------------------------------------------------------------------
//  把 Map 的数据画成深色“夜读校园”考场：
//      深翡翠草坪、网格、暖金道路、虚线路径、入口旗、左下/右下两份答卷。
//  这里只读取 Map，不修改任何占位/路径数据。
// =============================================================================
#pragma once

#include "../core/Map.h"
#include "../core/Renderer.h"

namespace cwd {

struct MapPreview {
    bool active = false;
    Cell cell{-1, -1};
    float rangePx = 0.0f;
    bool valid = false;
    std::uint32_t color = 0xFFC6A14A;
    bool mergeMode = false;
};

class MapRenderer {
public:
    void invalidate() { cacheReady_ = false; }

    void draw(Renderer& renderer, const Map& map, float time,
              const MapPreview* preview = nullptr, int waveNo = 1,
              int usedRouteMask = 0b11, bool inPrep = false);

private:
    void drawPaper(Renderer& renderer, const Map& map, float time);
    void drawGrid(Renderer& renderer, const Map& map);
    void drawCampusDecor(Renderer& renderer, const Map& map, float time);
    void drawRoad(Renderer& renderer, const Map& map, float time);
    void drawTerrain(Renderer& renderer, const Map& map);
    void drawAmbient(Renderer& renderer, const Map& map, int waveNo);
    void drawRouteHighlight(Renderer& renderer, const Map& map,
                            int usedRouteMask, float time);
    void drawEntry(Renderer& renderer, const Map& map, float time);
    void drawAnswerSheet(Renderer& renderer, const Map& map, float time);
    void drawPreview(Renderer& renderer, const Map& map,
                     const MapPreview& preview, float time);
    void drawCornerMarks(Renderer& renderer, const Map& map);

    Renderer cache_;
    bool cacheReady_ = false;
};

} // namespace cwd
