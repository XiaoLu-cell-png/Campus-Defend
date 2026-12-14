// =============================================================================
//  Renderer.cpp  ·  GDI+ 绘制实现
//  ---------------------------------------------------------------------------
//  这层只关心“怎么画”，不关心“画什么”：
//      Game      决定场景顺序
//      Map       决定地图内容
//      Tower     决定塔的形状
//      UI        决定文字与面板
//  所有绘制 API 都接收 0xAARRGGBB，内部转 Gdiplus::Color。
// =============================================================================
#include "Renderer.h"

#include "../core/Theme.h"

#include <algorithm>
#include <cmath>
#include <cwchar>

using namespace Gdiplus;

namespace cwd {
namespace {

using GpRectF = Gdiplus::RectF;

GpRectF toGp(const RectF& r) {
    return GpRectF(r.x, r.y, r.w, r.h);
}

ULONG_PTR g_gdiplusToken = 0;

// 内部渲染倍率：1× 直接按 1440×810 设计画布渲染。
// 内部渲染直接按 1920×1080 出图（设计画布 1440×810 的 4/3 倍），
// 与默认窗口 1:1 上屏：既不放大也不缩小 → 文字清晰、无马赛克，
// 而且像素量只比 1× 多 78%（远小于 2× 的 4 倍），帧率稳。
constexpr int kBufferW = 1920;
constexpr int kBufferH = 1080;
constexpr float kRenderScale = static_cast<float>(kBufferW) / theme::kCanvasW;

Color toColor(std::uint32_t argb) {
    return Color(argb);
}

// 生成圆角矩形路径。radius 会自动收敛到短边的一半。
void buildRoundPath(GraphicsPath& path, const RectF& r, float radius) {
    const float maxRadius = std::min(r.w, r.h) * 0.5f;
    radius = std::max(0.0f, std::min(radius, maxRadius));
    if (radius <= 0.25f) {
        path.AddRectangle(toGp(r));
        return;
    }

    const float d = radius * 2.0f;
    path.AddArc(r.x, r.y, d, d, 180.0f, 90.0f);
    path.AddArc(r.right() - d, r.y, d, d, 270.0f, 90.0f);
    path.AddArc(r.right() - d, r.bottom() - d, d, d, 0.0f, 90.0f);
    path.AddArc(r.x, r.bottom() - d, d, d, 90.0f, 90.0f);
    path.CloseFigure();
}

void setupPen(Pen& pen, float width, bool dashed) {
    pen.SetWidth(width);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
    // 复用同一个 Pen 时必须显式复位，否则虚线会“传染”给实线。
    pen.SetDashStyle(dashed ? DashStyleDash : DashStyleSolid);
}

std::vector<std::wstring> splitLines(const std::wstring& text) {
    std::vector<std::wstring> lines;
    std::wstring current;
    for (wchar_t ch : text) {
        if (ch == L'\n') {
            lines.push_back(current);
            current.clear();
        } else if (ch != L'\r') {
            current.push_back(ch);
        }
    }
    lines.push_back(current);
    return lines;
}

} // namespace

// -----------------------------------------------------------------------------
// GDI+ 生命周期
// -----------------------------------------------------------------------------
bool initGdiplus() {
    if (g_gdiplusToken != 0) return true;
    GdiplusStartupInput input;
    return GdiplusStartup(&g_gdiplusToken, &input, nullptr) == Ok;
}

void shutdownGdiplus() {
    if (g_gdiplusToken != 0) {
        GdiplusShutdown(g_gdiplusToken);
        g_gdiplusToken = 0;
    }
}

// -----------------------------------------------------------------------------
// 构造 / 析构
// -----------------------------------------------------------------------------
Renderer::Renderer()
    : brush_(Gdiplus::Color(0, 0, 0)),
      pen_(Gdiplus::Color(0, 0, 0), 1.0f) {
    // 直接画到 32 位 DIB：这样最后上屏可以用 GDI 的 BitBlt/StretchBlt，
    // 比 GDI+ 的 DrawImage 快一个数量级（实测 35ms -> 2ms）。
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = kBufferW;
    bmi.bmiHeader.biHeight = -kBufferH;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    dib_ = CreateDIBSection(nullptr, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (dib_) {
        memDC_ = CreateCompatibleDC(nullptr);
        if (memDC_) {
            oldBitmap_ = SelectObject(memDC_, dib_);
            graphics_ = new Graphics(memDC_);
            graphics_->SetSmoothingMode(SmoothingModeAntiAlias);
            graphics_->SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
            graphics_->SetCompositingMode(CompositingModeSourceOver);
            graphics_->SetCompositingQuality(CompositingQualityHighSpeed);
            graphics_->SetPixelOffsetMode(PixelOffsetModeHighSpeed);
        }
    }
}

Renderer::~Renderer() {
    for (auto& item : fonts_) {
        delete item.second;
    }
    fonts_.clear();
    for (auto& item : formats_) {
        delete item.second;
    }
    formats_.clear();
    delete graphics_;
    graphics_ = nullptr;
    if (memDC_) {
        SelectObject(memDC_, oldBitmap_);
        DeleteDC(memDC_);
        memDC_ = nullptr;
    }
    delete bitmap_;
    bitmap_ = nullptr;
    if (dib_) {
        DeleteObject(dib_);
        dib_ = nullptr;
    }
}

void Renderer::beginFrame(std::uint32_t clear) {
    if (!graphics_) return;
    while (!clips_.empty()) clips_.pop_back();
    graphics_->ResetClip();
    graphics_->Clear(toColor(clear));
    graphics_->SetSmoothingMode(SmoothingModeAntiAlias);
    graphics_->SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    graphics_->SetCompositingQuality(CompositingQualityHighSpeed);
    graphics_->SetInterpolationMode(InterpolationModeNearestNeighbor);
    graphics_->SetPixelOffsetMode(PixelOffsetModeHighSpeed);
    // 设计坐标（1440×810）→ 1920×1080 物理像素，最后 1:1 上屏。
    graphics_->ResetTransform();
    graphics_->ScaleTransform(kRenderScale, kRenderScale);
}

void Renderer::setCameraOffset(const Vec2& offset) {
    if (!graphics_) return;
    if (offset.x == 0.0f && offset.y == 0.0f) return;
    // GDI+ 默认在已有 ScaleTransform 之前叠加平移，平移量使用物理像素。
    graphics_->TranslateTransform(offset.x * kRenderScale,
                                  offset.y * kRenderScale);
}

void Renderer::endFrame(HDC target, int windowW, int windowH) {
    if (!memDC_ || windowW <= 0 || windowH <= 0) return;

    // 只填“画布之外”的黑边，绝对不要整窗清屏：
    // 整窗 FillRect 再贴图会在每一帧闪一下黑底，是肉眼可见的闪烁来源。
    const float scale = std::min(static_cast<float>(windowW) / theme::kCanvasW,
                                 static_cast<float>(windowH) / theme::kCanvasH);
    const int dw = static_cast<int>(theme::kCanvasW * scale + 0.5f);
    const int dh = static_cast<int>(theme::kCanvasH * scale + 0.5f);
    const int dx = (windowW - dw) / 2;
    const int dy = (windowH - dh) / 2;

    HBRUSH back = CreateSolidBrush(RGB(36, 32, 25));
    if (dy > 0) {
        RECT top{0, 0, windowW, dy};
        RECT bottom{0, dy + dh, windowW, windowH};
        FillRect(target, &top, back);
        FillRect(target, &bottom, back);
    }
    if (dx > 0) {
        RECT left{0, dy, dx, dy + dh};
        RECT right{dx + dw, dy, windowW, dy + dh};
        FillRect(target, &left, back);
        FillRect(target, &right, back);
    }
    DeleteObject(back);

    if (dw == kBufferW && dh == kBufferH) {
        BitBlt(target, dx, dy, dw, dh, memDC_, 0, 0, SRCCOPY);
    } else {
        // COLORONCOLOR 最快，适合逐帧缩放上屏（GDI 硬件路径，不卡顿）。
        SetStretchBltMode(target, COLORONCOLOR);
        SetBrushOrgEx(target, 0, 0, nullptr);
        StretchBlt(target, dx, dy, dw, dh, memDC_, 0, 0,
                   kBufferW, kBufferH, SRCCOPY);
    }
}

void Renderer::drawFrom(const Renderer& source, const RectF& dest) {
    (void)dest;
    if (!memDC_ || !source.memDC_) return;
    // 两张画布都是 kBufferW×kBufferH 的缓冲，直接整块拷贝。
    BitBlt(memDC_, 0, 0, kBufferW, kBufferH, source.memDC_, 0, 0, SRCCOPY);
}

// -----------------------------------------------------------------------------
// 字体缓存
// -----------------------------------------------------------------------------
Font* Renderer::font(const std::wstring& family, float size, bool bold,
                     bool italic) {
    const int rounded = std::max(8, static_cast<int>(std::lround(size)));
    FontKey key{family, rounded, bold, italic};
    auto it = fonts_.find(key);
    if (it != fonts_.end()) return it->second;

    // 字体不存在时回退到 Noto Sans SC / 微软雅黑，保证中文一定能显示。
    FontFamily requested(family.c_str());
    std::wstring effective = family;
    if (!requested.IsAvailable()) {
        effective = L"Noto Sans SC";
        FontFamily fallback(effective.c_str());
        if (!fallback.IsAvailable()) effective = L"Microsoft YaHei UI";
    }

    INT style = FontStyleRegular;
    if (bold) style |= FontStyleBold;
    if (italic) style |= FontStyleItalic;

    auto* created = new Font(effective.c_str(), static_cast<REAL>(rounded),
                             style, UnitPixel);
    if (created->GetLastStatus() != Ok) {
        delete created;
        created = new Font(L"Microsoft YaHei UI", static_cast<REAL>(rounded),
                           style, UnitPixel);
    }
    fonts_[key] = created;
    return created;
}

void Renderer::makeFormat(StringFormat& format, TextAlign align,
                          TextVAlign valign, bool wrap) const {
    switch (align) {
        case TextAlign::Left:   format.SetAlignment(StringAlignmentNear); break;
        case TextAlign::Center: format.SetAlignment(StringAlignmentCenter); break;
        case TextAlign::Right:  format.SetAlignment(StringAlignmentFar); break;
    }
    switch (valign) {
        case TextVAlign::Top:    format.SetLineAlignment(StringAlignmentNear); break;
        case TextVAlign::Middle: format.SetLineAlignment(StringAlignmentCenter); break;
        case TextVAlign::Bottom: format.SetLineAlignment(StringAlignmentFar); break;
    }
    format.SetHotkeyPrefix(HotkeyPrefixNone);
    format.SetTrimming(StringTrimmingEllipsisCharacter);
    if (!wrap) {
        format.SetFormatFlags(StringFormatFlagsNoWrap |
                              StringFormatFlagsNoClip);
    }
}

StringFormat* Renderer::format(TextAlign align, TextVAlign valign, bool wrap) {
    const FormatKey key{align, valign, wrap};
    auto it = formats_.find(key);
    if (it != formats_.end()) return it->second;

    auto* created = new StringFormat();
    makeFormat(*created, align, valign, wrap);
    formats_[key] = created;
    return created;
}

void Renderer::drawTextInternal(const std::wstring& content,
                                const RectF& rect, float size,
                                std::uint32_t color, TextAlign align,
                                TextVAlign valign, const wchar_t* family,
                                bool bold, bool wrap, float lineFactor) {
    if (!graphics_ || content.empty()) return;
    (void)lineFactor;
    Font* f = font(family, size, bold, false);
    brush_.SetColor(toColor(color));
    graphics_->DrawString(content.c_str(), -1, f, toGp(rect),
                          format(align, valign, wrap), &brush_);
}

// -----------------------------------------------------------------------------
// 基础形状
// -----------------------------------------------------------------------------
void Renderer::fillRect(const RectF& r, std::uint32_t color) {
    if (!graphics_ || r.w <= 0 || r.h <= 0) return;
    brush_.SetColor(toColor(color));
    graphics_->FillRectangle(&brush_, toGp(r));
}

void Renderer::fillRoundRect(const RectF& r, float radius,
                             std::uint32_t color) {
    if (!graphics_ || r.w <= 0 || r.h <= 0) return;
    GraphicsPath path;
    buildRoundPath(path, r, radius);
    brush_.SetColor(toColor(color));
    graphics_->FillPath(&brush_, &path);
}

void Renderer::gradientRect(const RectF& r, std::uint32_t top,
                            std::uint32_t bottom) {
    if (!graphics_ || r.w <= 0 || r.h <= 0) return;
    LinearGradientBrush brush(toGp(r), toColor(top),
                              toColor(bottom), LinearGradientModeVertical);
    graphics_->FillRectangle(&brush, toGp(r));
}

void Renderer::gradientRoundRect(const RectF& r, float radius,
                                 std::uint32_t top, std::uint32_t bottom) {
    if (!graphics_ || r.w <= 0 || r.h <= 0) return;
    GraphicsPath path;
    buildRoundPath(path, r, radius);
    LinearGradientBrush brush(toGp(r), toColor(top),
                              toColor(bottom), LinearGradientModeVertical);
    graphics_->FillPath(&brush, &path);
}

void Renderer::strokeRect(const RectF& r, std::uint32_t color, float width) {
    if (!graphics_ || r.w <= 0 || r.h <= 0) return;
    pen_.SetColor(toColor(color));
    setupPen(pen_, width, false);
    graphics_->DrawRectangle(&pen_, toGp(r));
}

void Renderer::strokeRoundRect(const RectF& r, float radius,
                               std::uint32_t color, float width) {
    if (!graphics_ || r.w <= 0 || r.h <= 0) return;
    GraphicsPath path;
    buildRoundPath(path, r, radius);
    pen_.SetColor(toColor(color));
    setupPen(pen_, width, false);
    graphics_->DrawPath(&pen_, &path);
}

void Renderer::dashedRoundRect(const RectF& r, float radius,
                               std::uint32_t color, float width, float dash) {
    if (!graphics_ || r.w <= 0 || r.h <= 0) return;
    GraphicsPath path;
    buildRoundPath(path, r, radius);
    pen_.SetColor(toColor(color));
    setupPen(pen_, width, true);
    if (dash > 0.0f) {
        const REAL pattern[] = {dash, dash * 0.9f};
        pen_.SetDashPattern(pattern, 2);
    }
    graphics_->DrawPath(&pen_, &path);
}

void Renderer::fillCircle(Vec2 center, float radius, std::uint32_t color) {
    if (!graphics_ || radius <= 0) return;
    brush_.SetColor(toColor(color));
    graphics_->FillEllipse(&brush_, center.x - radius, center.y - radius,
                           radius * 2.0f, radius * 2.0f);
}

void Renderer::fillEllipse(const RectF& r, std::uint32_t color) {
    if (!graphics_ || r.w <= 0 || r.h <= 0) return;
    brush_.SetColor(toColor(color));
    graphics_->FillEllipse(&brush_, toGp(r));
}

void Renderer::strokeCircle(Vec2 center, float radius, std::uint32_t color,
                            float width) {
    if (!graphics_ || radius <= 0) return;
    pen_.SetColor(toColor(color));
    setupPen(pen_, width, false);
    graphics_->DrawEllipse(&pen_, center.x - radius, center.y - radius,
                           radius * 2.0f, radius * 2.0f);
}

void Renderer::strokeEllipse(const RectF& r, std::uint32_t color, float width) {
    if (!graphics_ || r.w <= 0 || r.h <= 0) return;
    pen_.SetColor(toColor(color));
    setupPen(pen_, width, false);
    graphics_->DrawEllipse(&pen_, toGp(r));
}

void Renderer::line(Vec2 a, Vec2 b, std::uint32_t color, float width,
                    bool dashed, float dash) {
    if (!graphics_) return;
    pen_.SetColor(toColor(color));
    setupPen(pen_, width, dashed);
    if (dashed && dash > 0.0f) {
        const REAL pattern[] = {dash, dash * 0.9f};
        pen_.SetDashPattern(pattern, 2);
    }
    graphics_->DrawLine(&pen_, PointF(a.x, a.y), PointF(b.x, b.y));
}

void Renderer::polyline(const std::vector<Vec2>& pts, std::uint32_t color,
                        float width, bool closed, bool dashed) {
    if (!graphics_ || pts.size() < 2) return;
    pen_.SetColor(toColor(color));
    setupPen(pen_, width, dashed);
    std::vector<PointF> points;
    points.reserve(pts.size());
    for (const auto& p : pts) points.emplace_back(p.x, p.y);
    if (closed) {
        graphics_->DrawPolygon(&pen_, points.data(),
                               static_cast<INT>(points.size()));
    } else {
        graphics_->DrawLines(&pen_, points.data(),
                             static_cast<INT>(points.size()));
    }
}

void Renderer::fillPolygon(const std::vector<Vec2>& pts, std::uint32_t color) {
    if (!graphics_ || pts.size() < 3) return;
    brush_.SetColor(toColor(color));
    std::vector<PointF> points;
    points.reserve(pts.size());
    for (const auto& p : pts) points.emplace_back(p.x, p.y);
    graphics_->FillPolygon(&brush_, points.data(),
                           static_cast<INT>(points.size()));
}

void Renderer::arc(Vec2 center, float radius, float startDeg, float sweepDeg,
                   std::uint32_t color, float width) {
    if (!graphics_ || radius <= 0) return;
    pen_.SetColor(toColor(color));
    setupPen(pen_, width, false);
    graphics_->DrawArc(&pen_, center.x - radius, center.y - radius,
                       radius * 2.0f, radius * 2.0f, startDeg, sweepDeg);
}

// -----------------------------------------------------------------------------
// 文字
// -----------------------------------------------------------------------------
void Renderer::text(const std::wstring& content, const RectF& box, float size,
                    std::uint32_t color, TextAlign align, TextVAlign valign,
                    const wchar_t* family, bool bold) {
    drawTextInternal(content, box, size, color, align, valign, family, bold,
                     false, 1.2f);
}

void Renderer::paragraph(const std::wstring& content, const RectF& box,
                         float size, std::uint32_t color, float lineHeightFactor,
                         TextAlign align, const wchar_t* family, bool bold) {
    if (!graphics_ || content.empty()) return;

    Font* f = font(family, size, bold, false);
    const float lineH = size * lineHeightFactor;
    float y = box.y;

    const auto logicalLines = splitLines(content);
    for (const auto& logical : logicalLines) {
        if (logical.empty()) {
            y += lineH;
            continue;
        }

        std::wstring current;
        for (wchar_t ch : logical) {
            std::wstring candidate = current;
            candidate.push_back(ch);
            const float width = measureText(candidate, size, family, bold);
            if (width > box.w && !current.empty()) {
                text(current, RectF(box.x, y, box.w, lineH), size, color,
                     align, TextVAlign::Top, family, bold);
                y += lineH;
                current.assign(1, ch);
            } else {
                current = candidate;
            }
        }
        if (!current.empty()) {
            text(current, RectF(box.x, y, box.w, lineH), size, color,
                 align, TextVAlign::Top, family, bold);
            y += lineH;
        }
        if (y > box.bottom() + lineH) break;
    }
}

void Renderer::spacedText(const std::wstring& content, Vec2 origin, float size,
                          float spacing, std::uint32_t color,
                          const wchar_t* family) {
    if (!graphics_) return;
    float x = origin.x;
    for (wchar_t ch : content) {
        const std::wstring glyph(1, ch);
        const float w = measureText(glyph, size, family, false);
        text(glyph, RectF(x, origin.y, w + 2.0f, size * 1.35f), size, color,
             TextAlign::Left, TextVAlign::Top, family, false);
        x += w + spacing;
    }
}

float Renderer::measureText(const std::wstring& content, float size,
                            const wchar_t* family, bool bold) {
    if (!graphics_ || content.empty()) return 0.0f;
    Font* f = font(family, size, bold, false);
    // 用 1:1 变换测量，返回“设计坐标”宽度，不受 2× 缩放影响。
    const Gdiplus::GraphicsState saved = graphics_->Save();
    graphics_->ResetTransform();
    GpRectF bounds;
    graphics_->MeasureString(
        content.c_str(), -1, f, PointF(0.0f, 0.0f),
        format(TextAlign::Left, TextVAlign::Top, false), &bounds);
    graphics_->Restore(saved);
    return bounds.Width;
}

// -----------------------------------------------------------------------------
// 阴影 / 裁剪
// -----------------------------------------------------------------------------
void Renderer::shadow(const RectF& r, float radius, float blur,
                      std::uint32_t color, float dy) {
    if (!graphics_ || blur <= 0.0f) return;
    // 阴影只画 2 层：从 6 层降到 2 层，省掉 2/3 的圆角矩形填充，
    // 对帧率最友好，观感上仍保留一点立体感（阴影与清晰度无关）。
    const int layers = 2;
    for (int i = layers; i >= 1; --i) {
        const float t = static_cast<float>(i) / layers;
        const float grow = blur * t;
        const std::uint32_t layerColor =
            withAlpha(color, t * 0.20f);
        fillRoundRect(RectF(r.x - grow * 0.5f, r.y - grow * 0.5f + dy,
                            r.w + grow, r.h + grow),
                      radius + grow * 0.5f, layerColor);
    }
}

void Renderer::pushClip(const RectF& r) {
    if (!graphics_) return;
    clips_.push_back(graphics_->Save());
    graphics_->SetClip(toGp(r), CombineModeReplace);
}

void Renderer::popClip() {
    if (!graphics_ || clips_.empty()) return;
    graphics_->Restore(clips_.back());
    clips_.pop_back();
}

float Renderer::noise01(int x, int y, int salt) {
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u +
                      static_cast<std::uint32_t>(y) * 668265263u +
                      static_cast<std::uint32_t>(salt) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFu) / 65535.0f;
}

} // namespace cwd
