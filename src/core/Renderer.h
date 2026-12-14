// =============================================================================
//  Renderer.h  ·  极简 GDI+ 2D 渲染器（A 模块）
//  ---------------------------------------------------------------------------
//  为什么不用 EasyX / SFML？
//      · 课程验收机器不一定装了第三方图形库；
//      · GDI+ 是 Windows 自带，链接 gdiplus.lib 即可；
//      · 支持抗锯齿、圆角、中文宋体、透明度和高质量缩放。
//
//  坐标系统：
//      所有模块都按 1440×810 的“设计画布”坐标作画；
//      Renderer::endFrame() 再等比缩放并居中到真实窗口。
//      鼠标坐标在 Game 里做逆变换，因此界面代码不用关心 DPI。
// =============================================================================
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <gdiplus.h>

#include "../core/Types.h"

#include <map>
#include <string>
#include <tuple>
#include <vector>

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

// 文字格式缓存键：对齐 + 是否换行，组合有限，可复用。
struct FormatKey {
    TextAlign align = TextAlign::Left;
    TextVAlign valign = TextVAlign::Middle;
    bool wrap = false;

    bool operator<(const FormatKey& o) const {
        return std::tie(align, valign, wrap) <
               std::tie(o.align, o.valign, o.wrap);
    }
};

class Renderer {
public:
    Renderer();
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool ok() const { return memDC_ != nullptr && graphics_ != nullptr; }

    // 供静态缓存用 BitBlt 直接拷贝像素
    HDC hdc() const { return memDC_; }

    // 每帧开始：清屏并复位裁剪
    void beginFrame(std::uint32_t clear = 0xFF2A3038);

    // 每帧结束：把设计画布等比缩放到窗口，四周留暖色边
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
              const wchar_t* family = L"Noto Sans SC", bool bold = false);

    // 自动换行，用于说明段落
    void paragraph(const std::wstring& content, const RectF& box, float size,
                   std::uint32_t color, float lineHeight = 1.45f,
                   TextAlign align = TextAlign::Left,
                   const wchar_t* family = L"Noto Sans SC", bool bold = false);

    // 英文字母间距（报头小字）
    void spacedText(const std::wstring& content, Vec2 origin, float size,
                    float spacing, std::uint32_t color,
                    const wchar_t* family = L"Noto Sans SC");

    float measureText(const std::wstring& content, float size,
                      const wchar_t* family = L"Noto Sans SC", bool bold = false);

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
    Gdiplus::Font* font(const std::wstring& family, float size, bool bold,
                        bool italic);
    Gdiplus::StringFormat* format(TextAlign align, TextVAlign valign,
                                  bool wrap);
    void makeFormat(Gdiplus::StringFormat& format, TextAlign align,
                    TextVAlign valign, bool wrap) const;
    void drawTextInternal(const std::wstring& content, const RectF& rect,
                          float size, std::uint32_t color, TextAlign align,
                          TextVAlign valign, const wchar_t* family, bool bold,
                          bool wrap, float lineFactor);

    Gdiplus::Bitmap* bitmap_ = nullptr;   // 保留声明兼容旧代码，实际用 DIB
    HDC memDC_ = nullptr;
    HBITMAP dib_ = nullptr;
    HGDIOBJ oldBitmap_ = nullptr;
    Gdiplus::Graphics* graphics_ = nullptr;
    std::map<FontKey, Gdiplus::Font*> fonts_;
    std::map<FormatKey, Gdiplus::StringFormat*> formats_;
    std::vector<Gdiplus::GraphicsState> clips_;
    Gdiplus::SolidBrush brush_;           // 复用，避免每帧成百上千次堆分配
    Gdiplus::Pen pen_;
};

// GDI+ 全局初始化（main 调用一次）
bool initGdiplus();
void shutdownGdiplus();

} // namespace cwd
