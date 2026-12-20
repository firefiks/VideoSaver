#include "Transition.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace VideoSaver
{

namespace
{
    // Crossfade frames are blended from source images capped to this size on
    // their longest side and stretched to the panel when drawn.
    const int kFadeMaxSide = 1280;

    wxSize FitSmallSize(const wxSize& src, int maxSide)
    {
        if (src.x <= 0 || src.y <= 0)
            return wxSize();

        const int maxDim = std::max(src.x, src.y);
        if (maxDim <= maxSide)
            return src;

        const double scale = static_cast<double>(maxSide) / maxDim;
        return wxSize(std::max(1, static_cast<int>(src.x * scale + 0.5)),
                      std::max(1, static_cast<int>(src.y * scale + 0.5)));
    }

    // Render exactly what the panel shows for `bmp` (centered, cropping
    // overflow) onto an opaque black panel-sized image. Used for fade frames so
    // the crossfade matches the final Fill/Fit rendering instead of squashing
    // the whole source image into the screen aspect ratio.
    wxImage MakePanelImage(const wxBitmap& bmp, const wxSize& panelSize)
    {
        try
        {
            if (!bmp.IsOk() || panelSize.x <= 0 || panelSize.y <= 0)
                return wxImage();

            wxImage src = bmp.ConvertToImage();
            if (!src.IsOk())
                return wxImage();

            wxImage out(panelSize.x, panelSize.y);
            unsigned char* dst = out.GetData();
            const unsigned char* srcData = src.GetData();
            if (!dst || !srcData)
                return wxImage();

            std::memset(dst, 0, static_cast<size_t>(panelSize.x) *
                                     static_cast<size_t>(panelSize.y) * 3u);

            const int copyW = std::min(src.GetWidth(), panelSize.x);
            const int copyH = std::min(src.GetHeight(), panelSize.y);
            if (copyW <= 0 || copyH <= 0)
                return out;

            const int srcX = (src.GetWidth() - copyW) / 2;
            const int srcY = (src.GetHeight() - copyH) / 2;
            const int dstX = (panelSize.x - copyW) / 2;
            const int dstY = (panelSize.y - copyH) / 2;

            for (int y = 0; y < copyH; ++y)
            {
                const unsigned char* srcRow =
                    srcData + (static_cast<size_t>(srcY + y) *
                               static_cast<size_t>(src.GetWidth()) +
                               static_cast<size_t>(srcX)) * 3u;
                unsigned char* dstRow =
                    dst + (static_cast<size_t>(dstY + y) *
                           static_cast<size_t>(panelSize.x) +
                           static_cast<size_t>(dstX)) * 3u;
                std::memcpy(dstRow, srcRow, static_cast<size_t>(copyW) * 3u);
            }

            return out;
        }
        catch (...)
        {
            return wxImage();
        }
    }

    wxImage ToSmallImage(const wxBitmap& bmp, const wxSize& smallSize,
                         const wxSize& panelSize)
    {
        try
        {
            if (!bmp.IsOk() || smallSize.x <= 0 || smallSize.y <= 0)
                return wxImage();

            wxImage img = MakePanelImage(bmp, panelSize);
            if (!img.IsOk())
                return wxImage();

            if (img.GetWidth() != smallSize.x || img.GetHeight() != smallSize.y)
                img.Rescale(smallSize.x, smallSize.y, wxIMAGE_QUALITY_NORMAL);
            return img;
        }
        catch (...)
        {
            return wxImage();
        }
    }

    wxImage BlendImages(const wxImage& a, const wxImage& b, double t)
    {
        try
        {
            if (!a.IsOk() || !b.IsOk())
                return wxImage();

            const int w = a.GetWidth();
            const int h = a.GetHeight();
            if (w <= 0 || h <= 0 || b.GetWidth() != w || b.GetHeight() != h)
                return wxImage();

            const unsigned char* pa = a.GetData();
            const unsigned char* pb = b.GetData();
            if (!pa || !pb)
                return wxImage();

            wxImage out(w, h);
            unsigned char* po = out.GetData();
            if (!po)
                return wxImage();

            const double clamped = std::clamp(t, 0.0, 1.0);
            const int wb = static_cast<int>(clamped * 256.0 + 0.5); // 0..256
            const int wa = 256 - wb;
            const size_t count = static_cast<size_t>(w) * static_cast<size_t>(h) * 3u;
            for (size_t i = 0; i < count; ++i)
                po[i] = static_cast<unsigned char>((pa[i] * wa + pb[i] * wb) >> 8);

            return out;
        }
        catch (...)
        {
            return wxImage();
        }
    }

    // Crossfade: blend two downscaled opaque images into a single opaque frame.
    // Avoids per-pixel alpha bitmaps / wxGraphicsContext layers, which are
    // fragile in the Windows GDI+ backend.
    class FadeTransition : public Transition
    {
    public:
        void Start(const wxBitmap& from, const wxBitmap& to,
                   const wxSize& panelSize) override
        {
            m_fromSmall = wxImage();
            m_toSmall = wxImage();
            m_frame = wxBitmap();
            m_frameT = -1.0;

            const wxSize fadeSize = FitSmallSize(panelSize, kFadeMaxSide);
            if (fadeSize.x > 0 && fadeSize.y > 0)
            {
                m_fromSmall = ToSmallImage(from, fadeSize, panelSize);
                m_toSmall = ToSmallImage(to, fadeSize, panelSize);
            }
        }

        void Draw(wxGraphicsContext& gc, const wxSize& size, double t) override
        {
            if (!m_fromSmall.IsOk() || !m_toSmall.IsOk())
                return;

            if (m_frameT < 0.0 || std::fabs(t - m_frameT) > 1e-6)
            {
                wxImage blended = BlendImages(m_fromSmall, m_toSmall, t);
                m_frame = blended.IsOk() ? wxBitmap(blended) : wxBitmap();
                m_frameT = t;
            }

            if (m_frame.IsOk())
            {
                gc.DrawBitmap(m_frame, 0, 0,
                              static_cast<double>(size.x),
                              static_cast<double>(size.y));
            }
        }

    private:
        wxImage  m_fromSmall;
        wxImage  m_toSmall;
        wxBitmap m_frame;
        double   m_frameT = -1.0;
    };

    class SlideTransition : public Transition
    {
    public:
        void Start(const wxBitmap& from, const wxBitmap& to,
                   const wxSize&) override
        {
            m_from = from;
            m_to = to;
        }

        void Draw(wxGraphicsContext& gc, const wxSize& size, double t) override
        {
            const double w = size.x;
            const double offset = t * w;
            DrawCoverBitmap(&gc, m_from, size, -offset);
            DrawCoverBitmap(&gc, m_to, size, w - offset);
        }

    private:
        wxBitmap m_from;
        wxBitmap m_to;
    };
}

void DrawCoverBitmap(wxGraphicsContext* gc, const wxBitmap& bmp,
                     const wxSize& size, double xOffset)
{
    if (!gc || !bmp.IsOk() || size.x <= 0 || size.y <= 0)
        return;

    const double x = (size.x - bmp.GetWidth()) / 2.0 + xOffset;
    const double y = (size.y - bmp.GetHeight()) / 2.0;

    gc->DrawBitmap(bmp, x, y,
                   static_cast<double>(bmp.GetWidth()),
                   static_cast<double>(bmp.GetHeight()));
}

std::unique_ptr<Transition> Transition::Create(TransitionType type)
{
    switch (type)
    {
    case TransitionType::Fade:  return std::make_unique<FadeTransition>();
    case TransitionType::Slide: return std::make_unique<SlideTransition>();
    default:                    return nullptr;
    }
}

} // namespace VideoSaver
