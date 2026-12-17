// =============================================================================
//  Renderer.h  ·  Direct2D / DirectWrite / D3D11 硬件渲染器（A 模块）
//  ---------------------------------------------------------------------------
//  与旧 GDI+ 版保持完全相同的对外接口（所有 draw 方法、坐标、颜色 0xAARRGGBB），
//  因此游戏逻辑 / UI / 地图 / 塔 / 怪 一行都不用改。
//  差异在于：
//      · 硬件加速渲染（D3D11 + Direct2D），帧率远高于 GDI+；
//      · DirectWrite 文字，更锐、支持完整中文字体；
//      · 逐图元抗锯齿 + 每帧后处理（暗角 / 色调分级 / 胶片颗粒）营造电影感。
// =============================================================================
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include "../core/Types.h"

#include <map>
#include <string>
#include <tuple>
#include <vector>

// COM 接口前置声明（完整定义只在 Renderer.cpp 里引入）。
struct ID2D1DeviceContext;
struct ID2D1Bitmap1;
struct ID2D1SolidColorBrush;
struct IDWriteTextFormat;
struct IDXGISwapChain1;

namespace cwd {

enum class TextAlign { Left, Center, Right };
enum class TextVAlign { Top, Middle, Bottom };

struct FontKey {
    std::wstring family;
    int size = 16;
    bool bold = false;
    bool italic = false;

    bool operator<(const FontKey& o) const {
        return std::tie(family, size, bold, italic) <
               std::tie(o.family, o.size, o.bold, o.italic);
    }
};

class Renderer {
public:
    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool ok() const { return ctx_ != nullptr && target_ != nullptr; }

    // 每帧开始：清屏并复位裁剪与相机
    void beginFrame(std::uint32_t clear = 0xFF0F1A2C);

    // 每帧结束：把离屏画布等比缩放到窗口，叠加电影感后处理并上屏。
    void endFrame(HDC target, int windowW, int windowH);
    // 在 beginFrame 之后调用：整屏/战场的相机偏移（用于命中震颤）。
    void setCameraOffset(const Vec2& offset);

    // 把另一张同尺寸画布贴到当前画布（用于地图静态缓存）
    void drawFrom(const Renderer& source, const RectF& dest);

    // ---- 基础图形 -----------------------------------------------------------
    void fillRect(const RectF& r, std::uint32_t color);
    void fillRoundRect(const RectF& r, float radius, std::uint32_t color);
    void gradientRoundRect(const RectF& r, float radius,
                           std::uint32_t top, std::uint32_t bottom);
    void gradientRect(const RectF& r, std::uint32_t top, std::uint32_t bottom);

    void strokeRect(const RectF& r, std::uint32_t color, float width = 1.0f);
    void strokeRoundRect(const RectF& r, float radius, std::uint32_t color,
                         float width = 1.0f);
    void dashedRoundRect(const RectF& r, float radius, std::uint32_t color,
                         float width = 1.0f, float dash = 5.0f);

    void fillCircle(Vec2 center, float radius, std::uint32_t color);
    void fillEllipse(const RectF& r, std::uint32_t color);
    void strokeCircle(Vec2 center, float radius, std::uint32_t color,
                      float width = 1.0f);
    void strokeEllipse(const RectF& r, std::uint32_t color, float width = 1.0f);

    // 柔和辉光：用几层同心圆叠出径向衰减，便宜且无需每帧创建渐变资源。
    void glow(Vec2 center, float radius, std::uint32_t color,
              float strength = 1.0f);
    // 真正的径向渐变光晕（无同心圆带纹，适合大面积的氛围光）。
    void radialGlow(Vec2 center, float radius, std::uint32_t color,
                    float strength = 1.0f);
    void glowRoundRect(const RectF& r, float radius, float spread,
                       std::uint32_t color, float strength = 1.0f);

    void line(Vec2 a, Vec2 b, std::uint32_t color, float width = 1.0f,
              bool dashed = false, float dash = 6.0f);
    void polyline(const std::vector<Vec2>& pts, std::uint32_t color,
                  float width = 1.0f, bool closed = false, bool dashed = false);
    void fillPolygon(const std::vector<Vec2>& pts, std::uint32_t color);

    // 环形进度 / 扇形（用于冷却、进度圈）
    void arc(Vec2 center, float radius, float startDeg, float sweepDeg,
             std::uint32_t color, float width = 3.0f);

    // ---- 文字 ---------------------------------------------------------------
    void text(const std::wstring& content, const RectF& box, float size,
              std::uint32_t color, TextAlign align = TextAlign::Left,
              TextVAlign valign = TextVAlign::Middle,
              const wchar_t* family = L"Microsoft YaHei", bool bold = false);

    // 自动换行，用于说明段落
    void paragraph(const std::wstring& content, const RectF& box, float size,
                   std::uint32_t color, float lineHeight = 1.45f,
                   TextAlign align = TextAlign::Left,
                   const wchar_t* family = L"Microsoft YaHei", bool bold = false);

    // 英文字母间距（报头小字）
    void spacedText(const std::wstring& content, Vec2 origin, float size,
                    float spacing, std::uint32_t color,
                    const wchar_t* family = L"Microsoft YaHei");

    float measureText(const std::wstring& content, float size,
                      const wchar_t* family = L"Microsoft YaHei",
                      bool bold = false);

    float lineHeight(float size, float factor = 1.3f) const {
        return size * factor;
    }

    // ---- 阴影 / 裁剪 --------------------------------------------------------
    void shadow(const RectF& r, float radius, float blur,
                std::uint32_t color = 0x24000000, float dy = 4.0f);
    void pushClip(const RectF& r);
    void popClip();

    // 供 UI 做“纸张纹理”的确定性伪随机
    static float noise01(int x, int y, int salt = 0);

private:
    IDWriteTextFormat* font(const std::wstring& family, float size, bool bold);
    void setBrush(std::uint32_t color);
    void setTransform();
    void drawTextInternal(const std::wstring& content, const RectF& rect,
                          float size, std::uint32_t color, TextAlign align,
                          TextVAlign valign, const wchar_t* family, bool bold,
                          bool wrap, float lineFactor);

    ID2D1DeviceContext* ctx_ = nullptr;
    ID2D1Bitmap1* target_ = nullptr;        // 离屏画布 1920×1080
    ID2D1SolidColorBrush* brush_ = nullptr;
    IDXGISwapChain1* swapChain_ = nullptr;  // 主渲染器上屏用
    int swapChainW_ = 0;
    int swapChainH_ = 0;
    std::map<FontKey, IDWriteTextFormat*> fonts_;
    int clipDepth_ = 0;
    Vec2 cameraOffset_{};
};

// 兼容旧代码：D2D 无需全局初始化，这里恒成功。
bool initGdiplus();
void shutdownGdiplus();

} // namespace cwd
