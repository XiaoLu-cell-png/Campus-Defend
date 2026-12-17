// =============================================================================
//  Renderer.cpp  ·  Direct2D / DirectWrite / D3D11 硬件渲染实现
//  ---------------------------------------------------------------------------
//  对外接口与旧 GDI+ 版完全一致，游戏逻辑零改动。
//  内部流程：
//      beginFrame  -> 清屏 + 设置 1440×810 -> 1920×1080 的缩放变换；
//      绘制        -> 所有图元/文字画到离屏 1920×1080 位图；
//      endFrame    -> 把离屏位图等比贴到窗口，叠加暗角/色调/颗粒后上屏。
// =============================================================================
#include "Renderer.h"

#include "../core/Theme.h"

#include <algorithm>
#include <cmath>

#include <d2d1.h>
#include <d2d1_1.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dxgi1_2.h>
#include <dwrite.h>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwrite.lib")

namespace cwd {
namespace {

// 离屏画布：1920×1080（设计画布 1440×810 的 4/3 倍），与默认窗口 1:1。
constexpr int kBufferW = 1920;
constexpr int kBufferH = 1080;
constexpr float kRenderScale = static_cast<float>(kBufferW) / theme::kCanvasW;

D2D1_COLOR_F toColor(std::uint32_t argb) {
    return D2D1::ColorF(((argb >> 16) & 0xFF) / 255.0f,
                        ((argb >> 8) & 0xFF) / 255.0f,
                        (argb & 0xFF) / 255.0f,
                        ((argb >> 24) & 0xFF) / 255.0f);
}

// 全进程共享一套 D2D/D3D/DWrite 基础设施（设备、工厂）。
struct Shared {
    ID2D1Factory1* factory = nullptr;
    ID3D11Device* d3d = nullptr;
    ID2D1Device* device = nullptr;
    IDWriteFactory* dwrite = nullptr;
};

Shared& shared() {
    static Shared s;
    static bool inited = false;
    if (!inited) {
        inited = true;
        D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                          __uuidof(ID2D1Factory1), nullptr,
                          reinterpret_cast<void**>(&s.factory));
        D3D_FEATURE_LEVEL levels[] = {
            D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
            D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
        D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                          D3D11_CREATE_DEVICE_BGRA_SUPPORT, levels, 4,
                          D3D11_SDK_VERSION, &s.d3d, nullptr, nullptr);
        if (s.factory && s.d3d) {
            IDXGIDevice* dxgi = nullptr;
            s.d3d->QueryInterface(__uuidof(IDXGIDevice),
                                  reinterpret_cast<void**>(&dxgi));
            if (dxgi) {
                s.factory->CreateDevice(dxgi, &s.device);
                dxgi->Release();
            }
        }
        DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,
                            __uuidof(IDWriteFactory),
                            reinterpret_cast<IUnknown**>(&s.dwrite));
    }
    return s;
}

DWRITE_TEXT_ALIGNMENT toAlign(TextAlign a) {
    switch (a) {
        case TextAlign::Left:   return DWRITE_TEXT_ALIGNMENT_LEADING;
        case TextAlign::Center: return DWRITE_TEXT_ALIGNMENT_CENTER;
        case TextAlign::Right:  return DWRITE_TEXT_ALIGNMENT_TRAILING;
    }
    return DWRITE_TEXT_ALIGNMENT_LEADING;
}

DWRITE_PARAGRAPH_ALIGNMENT toVAlign(TextVAlign v) {
    switch (v) {
        case TextVAlign::Top:    return DWRITE_PARAGRAPH_ALIGNMENT_NEAR;
        case TextVAlign::Middle: return DWRITE_PARAGRAPH_ALIGNMENT_CENTER;
        case TextVAlign::Bottom: return DWRITE_PARAGRAPH_ALIGNMENT_FAR;
    }
    return DWRITE_PARAGRAPH_ALIGNMENT_CENTER;
}

} // namespace

// 兼容旧代码：D2D 无需全局初始化。
bool initGdiplus() { return true; }
void shutdownGdiplus() {}

// -----------------------------------------------------------------------------
// 构造 / 析构
// -----------------------------------------------------------------------------
Renderer::Renderer() {
    Shared& sh = shared();
    if (!sh.device || !sh.dwrite) return;
    sh.device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &ctx_);
    if (!ctx_) return;

    D2D1_BITMAP_PROPERTIES1 props =
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,
                                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                                                  D2D1_ALPHA_MODE_PREMULTIPLIED),
                                96.0f, 96.0f);
    ctx_->CreateBitmap(D2D1::SizeU(kBufferW, kBufferH), nullptr, 0, &props,
                       &target_);
    if (!target_) {
        ctx_->Release();
        ctx_ = nullptr;
        return;
    }
    ctx_->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f), &brush_);
    ctx_->SetTarget(target_);
}

Renderer::~Renderer() {
    for (auto& item : fonts_) {
        if (item.second) item.second->Release();
    }
    fonts_.clear();
    if (swapChain_) swapChain_->Release();
    if (brush_) brush_->Release();
    if (target_) target_->Release();
    if (ctx_) ctx_->Release();
}

void Renderer::setBrush(std::uint32_t color) {
    if (brush_) brush_->SetColor(toColor(color));
}

void Renderer::setTransform() {
    if (!ctx_) return;
    D2D1::Matrix3x2F m =
        D2D1::Matrix3x2F::Scale(kRenderScale, kRenderScale);
    if (cameraOffset_.x != 0.0f || cameraOffset_.y != 0.0f) {
        m = m * D2D1::Matrix3x2F::Translation(cameraOffset_.x * kRenderScale,
                                              cameraOffset_.y * kRenderScale);
    }
    ctx_->SetTransform(m);
}

void Renderer::beginFrame(std::uint32_t clear) {
    if (!ctx_) return;
    while (clipDepth_ > 0) {
        ctx_->PopAxisAlignedClip();
        --clipDepth_;
    }
    cameraOffset_ = {0.0f, 0.0f};
    ctx_->SetTarget(target_);
    ctx_->BeginDraw();
    ctx_->Clear(toColor(clear));
    setTransform();
}

void Renderer::setCameraOffset(const Vec2& offset) {
    cameraOffset_ = offset;
    setTransform();
}

void Renderer::endFrame(HDC target, int windowW, int windowH) {
    if (!ctx_ || !target_ || windowW <= 0 || windowH <= 0) return;

    // 结束离屏绘制。
    ctx_->EndDraw();

    HWND hwnd = WindowFromDC(target);
    if (!hwnd) return;

    // 懒创建交换链。
    if (!swapChain_) {
        Shared& sh = shared();
        if (!sh.d3d) return;
        IDXGIDevice* dxgiDevice = nullptr;
        sh.d3d->QueryInterface(__uuidof(IDXGIDevice),
                               reinterpret_cast<void**>(&dxgiDevice));
        IDXGIAdapter* adapter = nullptr;
        if (dxgiDevice) dxgiDevice->GetAdapter(&adapter);
        IDXGIFactory2* dxgiFactory = nullptr;
        if (adapter) {
            adapter->GetParent(__uuidof(IDXGIFactory2),
                               reinterpret_cast<void**>(&dxgiFactory));
        }
        if (dxgiFactory) {
            DXGI_SWAP_CHAIN_DESC1 desc = {};
            desc.Width = static_cast<UINT>(windowW);
            desc.Height = static_cast<UINT>(windowH);
            desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            desc.BufferCount = 2;
            desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
            dxgiFactory->CreateSwapChainForHwnd(sh.d3d, hwnd, &desc, nullptr,
                                                nullptr, &swapChain_);
        }
        if (dxgiFactory) dxgiFactory->Release();
        if (adapter) adapter->Release();
        if (dxgiDevice) dxgiDevice->Release();
        if (swapChain_) {
            swapChainW_ = windowW;
            swapChainH_ = windowH;
        }
    }
    if (!swapChain_) return;

    // 窗口尺寸变化（最大化/全屏/拖动）时重建交换链后缓冲。
    if (swapChainW_ != windowW || swapChainH_ != windowH) {
        ctx_->SetTarget(nullptr);
        swapChain_->ResizeBuffers(2, static_cast<UINT>(windowW),
                                  static_cast<UINT>(windowH),
                                  DXGI_FORMAT_B8G8R8A8_UNORM, 0);
        swapChainW_ = windowW;
        swapChainH_ = windowH;
    }

    // 取交换链后缓冲作为 D2D 位图。
    ID3D11Texture2D* backTex = nullptr;
    swapChain_->GetBuffer(0, __uuidof(ID3D11Texture2D),
                          reinterpret_cast<void**>(&backTex));
    if (!backTex) return;
    IDXGISurface* surf = nullptr;
    backTex->QueryInterface(__uuidof(IDXGISurface),
                            reinterpret_cast<void**>(&surf));
    ID2D1Bitmap1* backBitmap = nullptr;
    if (surf) {
        ctx_->CreateBitmapFromDxgiSurface(surf, nullptr, &backBitmap);
        surf->Release();
    }
    backTex->Release();
    if (!backBitmap) return;

    // 计算等比缩放 + 居中（黑边）。
    const float scale =
        std::min(static_cast<float>(windowW) / theme::kCanvasW,
                 static_cast<float>(windowH) / theme::kCanvasH);
    const float dw = theme::kCanvasW * scale;
    const float dh = theme::kCanvasH * scale;
    const float dx = (windowW - dw) * 0.5f;
    const float dy = (windowH - dh) * 0.5f;

    ctx_->SetTarget(backBitmap);
    ctx_->BeginDraw();
    ctx_->SetTransform(D2D1::Matrix3x2F::Identity());
    ctx_->Clear(D2D1::ColorF(0.031f, 0.059f, 0.110f, 1.0f));

    // 贴离屏画布（双线性缩放，比 GDI 的 COLORONCOLOR 平滑得多）。
    ctx_->DrawBitmap(target_,
                     D2D1::RectF(dx, dy, dx + dw, dy + dh), 1.0f,
                     D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);

    // ---- 电影感后处理：色调分级 + 暗角 + 颗粒 -------------------------------
    const D2D1_RECT_F area{dx, dy, dx + dw, dy + dh};

    // 1) 暖金色调分级（极淡，深蓝底上暖金高光，电影感）。
    setBrush(0x0BFFD9A0);
    ctx_->FillRectangle(area, brush_);

    // 2) 暗角：中心透明、四周压暗的径向渐变（夜空深靛色而非纯黑）。
    {
        ID2D1GradientStopCollection* coll = nullptr;
        const D2D1_GRADIENT_STOP stops[3] = {
            {0.00f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f)},
            {0.64f, D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f)},
            {1.00f, D2D1::ColorF(0.012f, 0.027f, 0.062f, 0.46f)},
        };
        ctx_->CreateGradientStopCollection(stops, 3, &coll);
        ID2D1RadialGradientBrush* radial = nullptr;
        const float cx = dx + dw * 0.5f;
        const float cy = dy + dh * 0.5f;
        const float rr = std::max(dw, dh) * 0.75f;
        ctx_->CreateRadialGradientBrush(
            D2D1::RadialGradientBrushProperties(
                D2D1::Point2F(cx, cy), D2D1::Point2F(0.0f, 0.0f), rr, rr),
            coll, &radial);
        if (radial) {
            ctx_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), rr, rr),
                              radial);
            radial->Release();
        }
        if (coll) coll->Release();
    }

    // 3) 漂浮辉光粒子：缓缓上浮的金色辉光，柔光 + 亮核双层。
    static int frame = 0;
    ++frame;
    const float t = frame * 0.016f;
    for (int i = 0; i < 56; ++i) {
        const float drift = 0.10f + 0.28f * noise01(i, 5, 3);
        float px = dx + std::fmod(noise01(i, 1, 31) + t * drift * 0.035f, 1.0f) *
                            dw;
        float py = dy + std::fmod(noise01(i, 2, 37) - t * drift * 0.085f, 1.0f) *
                            dh;
        if (px < dx) px += dw;
        if (py < dy) py += dh;
        const float pr = 1.4f + 2.8f * noise01(i, 3, 41);
        const float alpha = 0.035f + 0.055f * noise01(i, 4, 43);
        // 外层柔光
        setBrush(static_cast<std::uint32_t>(alpha * 255.0f) << 24 | 0xFFE4A0);
        ctx_->FillEllipse(
            D2D1::Ellipse(D2D1::Point2F(px, py), pr * 2.4f, pr * 2.4f), brush_);
        // 亮核
        setBrush(static_cast<std::uint32_t>((alpha * 2.6f) * 255.0f) << 24 |
                 0xFFFFF2);
        ctx_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(px, py), pr, pr), brush_);
    }

    ctx_->EndDraw();
    swapChain_->Present(1, 0);
    backBitmap->Release();
}

void Renderer::drawFrom(const Renderer& source, const RectF& dest) {
    (void)dest;
    if (!ctx_ || !source.ctx_ || !source.target_) return;
    // 地图缓存只 BeginDraw 从不 EndDraw，这里把它的待绘制批次提交到位图，
    // 否则缓存位图一直是空的（地图会“丢失”）。
    source.ctx_->EndDraw();
    D2D1_MATRIX_3X2_F saved;
    ctx_->GetTransform(&saved);
    ctx_->SetTransform(D2D1::Matrix3x2F::Identity());
    ctx_->DrawBitmap(source.target_,
                     D2D1::RectF(0.0f, 0.0f, static_cast<float>(kBufferW),
                                 static_cast<float>(kBufferH)),
                     1.0f, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR);
    ctx_->SetTransform(saved);
}

// -----------------------------------------------------------------------------
// 文字
// -----------------------------------------------------------------------------
IDWriteTextFormat* Renderer::font(const std::wstring& family, float size,
                                  bool bold) {
    const int rounded = std::max(8, static_cast<int>(std::lround(size)));
    const FontKey key{family, rounded, bold, false};
    auto it = fonts_.find(key);
    if (it != fonts_.end()) return it->second;

    Shared& sh = shared();
    IDWriteTextFormat* fmt = nullptr;
    if (sh.dwrite) {
        sh.dwrite->CreateTextFormat(
            family.c_str(), nullptr,
            bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
            DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            static_cast<FLOAT>(rounded), L"", &fmt);
    }
    fonts_[key] = fmt;
    return fmt;
}

void Renderer::drawTextInternal(const std::wstring& content, const RectF& rect,
                                float size, std::uint32_t color,
                                TextAlign align, TextVAlign valign,
                                const wchar_t* family, bool bold, bool wrap,
                                float lineFactor) {
    (void)lineFactor;
    if (!ctx_ || content.empty()) return;
    IDWriteTextFormat* fmt = font(family ? family : L"Microsoft YaHei", size,
                                  bold);
    if (!fmt) return;

    IDWriteTextLayout* layout = nullptr;
    shared().dwrite->CreateTextLayout(
        content.c_str(), static_cast<UINT32>(content.size()), fmt, rect.w,
        rect.h, &layout);
    if (!layout) return;
    layout->SetTextAlignment(toAlign(align));
    layout->SetParagraphAlignment(toVAlign(valign));
    layout->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP
                                 : DWRITE_WORD_WRAPPING_NO_WRAP);
    setBrush(color);
    ctx_->DrawTextLayout(D2D1::Point2F(rect.x, rect.y), layout, brush_,
                         D2D1_DRAW_TEXT_OPTIONS_NONE);
    layout->Release();
}

void Renderer::text(const std::wstring& content, const RectF& box, float size,
                    std::uint32_t color, TextAlign align, TextVAlign valign,
                    const wchar_t* family, bool bold) {
    drawTextInternal(content, box, size, color, align, valign, family, bold,
                     false, 1.2f);
}

void Renderer::paragraph(const std::wstring& content, const RectF& box,
                         float size, std::uint32_t color, float lineHeightFactor,
                         TextAlign align, const wchar_t* family, bool bold) {
    if (!ctx_ || content.empty()) return;
    const float lineH = size * lineHeightFactor;
    float y = box.y;

    std::wstring currentLine;
    for (wchar_t ch : content) {
        if (ch == L'\n') {
            if (!currentLine.empty()) {
                text(currentLine, RectF(box.x, y, box.w, lineH), size, color,
                     align, TextVAlign::Top, family, bold);
                currentLine.clear();
            }
            y += lineH;
            if (y > box.bottom() + lineH) return;
            continue;
        }
        if (ch == L'\r') continue;
        std::wstring candidate = currentLine;
        candidate.push_back(ch);
        if (!currentLine.empty() &&
            measureText(candidate, size, family, bold) > box.w) {
            text(currentLine, RectF(box.x, y, box.w, lineH), size, color,
                 align, TextVAlign::Top, family, bold);
            y += lineH;
            currentLine.assign(1, ch);
        } else {
            currentLine = candidate;
        }
    }
    if (!currentLine.empty()) {
        text(currentLine, RectF(box.x, y, box.w, lineH), size, color, align,
             TextVAlign::Top, family, bold);
    }
}

void Renderer::spacedText(const std::wstring& content, Vec2 origin, float size,
                          float spacing, std::uint32_t color,
                          const wchar_t* family) {
    if (!ctx_) return;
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
    if (!ctx_ || content.empty()) return 0.0f;
    IDWriteTextFormat* fmt =
        font(family ? family : L"Microsoft YaHei", size, bold);
    if (!fmt) return 0.0f;
    IDWriteTextLayout* layout = nullptr;
    shared().dwrite->CreateTextLayout(content.c_str(),
                                      static_cast<UINT32>(content.size()), fmt,
                                      100000.0f, 100000.0f, &layout);
    if (!layout) return 0.0f;
    DWRITE_TEXT_METRICS m;
    layout->GetMetrics(&m);
    layout->Release();
    return m.width;
}

// -----------------------------------------------------------------------------
// 基础形状
// -----------------------------------------------------------------------------
void Renderer::fillRect(const RectF& r, std::uint32_t color) {
    if (!ctx_ || r.w <= 0 || r.h <= 0) return;
    setBrush(color);
    ctx_->FillRectangle(D2D1::RectF(r.x, r.y, r.right(), r.bottom()), brush_);
}

void Renderer::fillRoundRect(const RectF& r, float radius,
                             std::uint32_t color) {
    if (!ctx_ || r.w <= 0 || r.h <= 0) return;
    setBrush(color);
    ctx_->FillRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(r.x, r.y, r.right(), r.bottom()), radius,
                          radius),
        brush_);
}

void Renderer::gradientRect(const RectF& r, std::uint32_t top,
                            std::uint32_t bottom) {
    if (!ctx_ || r.w <= 0 || r.h <= 0) return;
    ID2D1GradientStopCollection* coll = nullptr;
    const D2D1_GRADIENT_STOP stops[2] = {{0.0f, toColor(top)},
                                         {1.0f, toColor(bottom)}};
    ctx_->CreateGradientStopCollection(stops, 2, D2D1_GAMMA_2_2,
                                       D2D1_EXTEND_MODE_CLAMP, &coll);
    ID2D1LinearGradientBrush* g = nullptr;
    ctx_->CreateLinearGradientBrush(
        D2D1::LinearGradientBrushProperties(
            D2D1::Point2F(r.x, r.y), D2D1::Point2F(r.x, r.bottom())),
        coll, &g);
    if (g) {
        ctx_->FillRectangle(D2D1::RectF(r.x, r.y, r.right(), r.bottom()), g);
        g->Release();
    }
    if (coll) coll->Release();
}

void Renderer::gradientRoundRect(const RectF& r, float radius,
                                 std::uint32_t top, std::uint32_t bottom) {
    if (!ctx_ || r.w <= 0 || r.h <= 0) return;
    ID2D1GradientStopCollection* coll = nullptr;
    const D2D1_GRADIENT_STOP stops[2] = {{0.0f, toColor(top)},
                                         {1.0f, toColor(bottom)}};
    ctx_->CreateGradientStopCollection(stops, 2, D2D1_GAMMA_2_2,
                                       D2D1_EXTEND_MODE_CLAMP, &coll);
    ID2D1LinearGradientBrush* g = nullptr;
    ctx_->CreateLinearGradientBrush(
        D2D1::LinearGradientBrushProperties(
            D2D1::Point2F(r.x, r.y), D2D1::Point2F(r.x, r.bottom())),
        coll, &g);
    if (g) {
        ctx_->FillRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(r.x, r.y, r.right(), r.bottom()),
                              radius, radius),
            g);
        g->Release();
    }
    if (coll) coll->Release();
}

void Renderer::strokeRect(const RectF& r, std::uint32_t color, float width) {
    if (!ctx_ || r.w <= 0 || r.h <= 0) return;
    setBrush(color);
    ctx_->DrawRectangle(D2D1::RectF(r.x, r.y, r.right(), r.bottom()), brush_,
                        width);
}

void Renderer::strokeRoundRect(const RectF& r, float radius,
                               std::uint32_t color, float width) {
    if (!ctx_ || r.w <= 0 || r.h <= 0) return;
    setBrush(color);
    ctx_->DrawRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(r.x, r.y, r.right(), r.bottom()), radius,
                          radius),
        brush_, width);
}

void Renderer::dashedRoundRect(const RectF& r, float radius,
                               std::uint32_t color, float width, float dash) {
    if (!ctx_ || r.w <= 0 || r.h <= 0) return;
    setBrush(color);
    ID2D1StrokeStyle* style = nullptr;
    const float pattern[2] = {dash, dash * 0.9f};
    shared().factory->CreateStrokeStyle(
        D2D1::StrokeStyleProperties(
            D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
            D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f),
        pattern, 2, &style);
    ctx_->DrawRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(r.x, r.y, r.right(), r.bottom()), radius,
                          radius),
        brush_, width, style);
    if (style) style->Release();
}

void Renderer::fillCircle(Vec2 center, float radius, std::uint32_t color) {
    if (!ctx_ || radius <= 0) return;
    setBrush(color);
    ctx_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(center.x, center.y), radius,
                                    radius),
                      brush_);
}

void Renderer::fillEllipse(const RectF& r, std::uint32_t color) {
    if (!ctx_ || r.w <= 0 || r.h <= 0) return;
    setBrush(color);
    ctx_->FillEllipse(
        D2D1::Ellipse(D2D1::Point2F(r.cx(), r.cy()), r.w * 0.5f, r.h * 0.5f),
        brush_);
}

void Renderer::strokeCircle(Vec2 center, float radius, std::uint32_t color,
                            float width) {
    if (!ctx_ || radius <= 0) return;
    setBrush(color);
    ctx_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(center.x, center.y), radius,
                                    radius),
                      brush_, width);
}

void Renderer::strokeEllipse(const RectF& r, std::uint32_t color, float width) {
    if (!ctx_ || r.w <= 0 || r.h <= 0) return;
    setBrush(color);
    ctx_->DrawEllipse(
        D2D1::Ellipse(D2D1::Point2F(r.cx(), r.cy()), r.w * 0.5f, r.h * 0.5f),
        brush_, width);
}

void Renderer::glow(Vec2 center, float radius, std::uint32_t color,
                    float strength) {
    if (!ctx_ || radius <= 0.0f) return;
    // 由外向内四层，alpha 逐层递增，叠出柔和的径向光晕。
    const float scale[4] = {1.00f, 0.74f, 0.50f, 0.28f};
    const float alpha[4] = {0.07f, 0.10f, 0.14f, 0.18f};
    for (int i = 0; i < 4; ++i) {
        fillCircle(center, radius * scale[i],
                   withAlpha(color, alpha[i] * strength));
    }
}

void Renderer::radialGlow(Vec2 center, float radius, std::uint32_t color,
                          float strength) {
    if (!ctx_ || radius <= 0.0f) return;
    ID2D1GradientStopCollection* coll = nullptr;
    const D2D1_GRADIENT_STOP stops[4] = {
        {0.00f, toColor(withAlpha(color, 1.0f * strength))},
        {0.40f, toColor(withAlpha(color, 0.42f * strength))},
        {0.74f, toColor(withAlpha(color, 0.12f * strength))},
        {1.00f, toColor(withAlpha(color, 0.0f))},
    };
    ctx_->CreateGradientStopCollection(stops, 4, D2D1_GAMMA_2_2,
                                       D2D1_EXTEND_MODE_CLAMP, &coll);
    ID2D1RadialGradientBrush* rb = nullptr;
    const D2D1_POINT_2F pc = D2D1::Point2F(center.x, center.y);
    ctx_->CreateRadialGradientBrush(
        D2D1::RadialGradientBrushProperties(pc, D2D1::Point2F(0.0f, 0.0f),
                                            radius, radius),
        coll, &rb);
    if (rb) {
        ctx_->FillEllipse(D2D1::Ellipse(pc, radius, radius), rb);
        rb->Release();
    }
    if (coll) coll->Release();
}

void Renderer::glowRoundRect(const RectF& r, float radius, float spread,
                             std::uint32_t color, float strength) {
    if (!ctx_ || r.w <= 0.0f || r.h <= 0.0f) return;
    const float scale[3] = {1.00f, 0.55f, 0.22f};
    const float alpha[3] = {0.10f, 0.14f, 0.18f};
    for (int i = 0; i < 3; ++i) {
        const float grow = spread * scale[i];
        const RectF area{r.x - grow, r.y - grow, r.w + grow * 2.0f,
                         r.h + grow * 2.0f};
        fillRoundRect(area, radius + grow,
                      withAlpha(color, alpha[i] * strength));
    }
}

void Renderer::line(Vec2 a, Vec2 b, std::uint32_t color, float width,
                    bool dashed, float dash) {
    if (!ctx_) return;
    setBrush(color);
    ID2D1StrokeStyle* style = nullptr;
    if (dashed) {
        const float pattern[2] = {dash, dash * 0.9f};
        shared().factory->CreateStrokeStyle(
            D2D1::StrokeStyleProperties(
                D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f),
            pattern, 2, &style);
    }
    ctx_->DrawLine(D2D1::Point2F(a.x, a.y), D2D1::Point2F(b.x, b.y), brush_,
                   width, style);
    if (style) style->Release();
}

void Renderer::polyline(const std::vector<Vec2>& pts, std::uint32_t color,
                        float width, bool closed, bool dashed) {
    if (!ctx_ || pts.size() < 2) return;
    setBrush(color);
    ID2D1StrokeStyle* style = nullptr;
    if (dashed) {
        const float pattern[2] = {6.0f, 5.4f};
        shared().factory->CreateStrokeStyle(
            D2D1::StrokeStyleProperties(
                D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f),
            pattern, 2, &style);
    }
    ID2D1PathGeometry* geo = nullptr;
    shared().factory->CreatePathGeometry(&geo);
    ID2D1GeometrySink* sink = nullptr;
    geo->Open(&sink);
    sink->BeginFigure(D2D1::Point2F(pts[0].x, pts[0].y),
                      closed ? D2D1_FIGURE_BEGIN_FILLED
                             : D2D1_FIGURE_BEGIN_HOLLOW);
    for (size_t i = 1; i < pts.size(); ++i) {
        sink->AddLine(D2D1::Point2F(pts[i].x, pts[i].y));
    }
    sink->EndFigure(closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
    sink->Close();
    sink->Release();
    ctx_->DrawGeometry(geo, brush_, width, style);
    geo->Release();
    if (style) style->Release();
}

void Renderer::fillPolygon(const std::vector<Vec2>& pts, std::uint32_t color) {
    if (!ctx_ || pts.size() < 3) return;
    setBrush(color);
    ID2D1PathGeometry* geo = nullptr;
    shared().factory->CreatePathGeometry(&geo);
    ID2D1GeometrySink* sink = nullptr;
    geo->Open(&sink);
    sink->BeginFigure(D2D1::Point2F(pts[0].x, pts[0].y),
                      D2D1_FIGURE_BEGIN_FILLED);
    for (size_t i = 1; i < pts.size(); ++i) {
        sink->AddLine(D2D1::Point2F(pts[i].x, pts[i].y));
    }
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    sink->Release();
    ctx_->FillGeometry(geo, brush_);
    geo->Release();
}

void Renderer::arc(Vec2 center, float radius, float startDeg, float sweepDeg,
                   std::uint32_t color, float width) {
    if (!ctx_ || radius <= 0) return;
    const float sa = startDeg * 3.14159265359f / 180.0f;
    const float ea = (startDeg + sweepDeg) * 3.14159265359f / 180.0f;
    const D2D1_POINT_2F start{center.x + std::cos(sa) * radius,
                              center.y + std::sin(sa) * radius};
    const D2D1_POINT_2F end{center.x + std::cos(ea) * radius,
                            center.y + std::sin(ea) * radius};
    ID2D1PathGeometry* geo = nullptr;
    shared().factory->CreatePathGeometry(&geo);
    ID2D1GeometrySink* sink = nullptr;
    geo->Open(&sink);
    sink->BeginFigure(start, D2D1_FIGURE_BEGIN_HOLLOW);
    D2D1_ARC_SEGMENT seg = {end,
                            {radius, radius},
                            0.0f,
                            sweepDeg >= 0 ? D2D1_SWEEP_DIRECTION_CLOCKWISE
                                          : D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
                            std::fabs(sweepDeg) >= 180.0f
                                ? D2D1_ARC_SIZE_LARGE
                                : D2D1_ARC_SIZE_SMALL};
    sink->AddArc(seg);
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    sink->Release();
    setBrush(color);
    ctx_->DrawGeometry(geo, brush_, width);
    geo->Release();
}

// -----------------------------------------------------------------------------
// 阴影 / 裁剪
// -----------------------------------------------------------------------------
void Renderer::shadow(const RectF& r, float radius, float blur,
                      std::uint32_t color, float dy) {
    if (!ctx_ || blur <= 0.0f) return;
    const int layers = 2;
    for (int i = layers; i >= 1; --i) {
        const float t = static_cast<float>(i) / layers;
        const float grow = blur * t;
        fillRoundRect(RectF(r.x - grow * 0.5f, r.y - grow * 0.5f + dy,
                            r.w + grow, r.h + grow),
                      radius + grow * 0.5f, withAlpha(color, t * 0.20f));
    }
}

void Renderer::pushClip(const RectF& r) {
    if (!ctx_) return;
    ctx_->PushAxisAlignedClip(D2D1::RectF(r.x, r.y, r.right(), r.bottom()),
                              D2D1_ANTIALIAS_MODE_ALIASED);
    ++clipDepth_;
}

void Renderer::popClip() {
    if (!ctx_ || clipDepth_ <= 0) return;
    ctx_->PopAxisAlignedClip();
    --clipDepth_;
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
