#include "PhotoPanel.h"

#include <wx/dcbuffer.h>
#include <wx/dcclient.h>
#include <wx/graphics.h>
#include <wx/log.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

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

    // Draw a cover-scaled bitmap centered on `size`, optionally offset in x
    // (used by the slide transition).
    void DrawCover(wxGraphicsContext* gc, const wxBitmap& bmp,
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
}

PhotoPanel::PhotoPanel(wxWindow* parent)
    : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxFULL_REPAINT_ON_RESIZE)
{
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, &PhotoPanel::OnPaint, this);
    Bind(wxEVT_SIZE, &PhotoPanel::OnSize, this);
}

void PhotoPanel::SetSizing(PhotoSizing sizing)
{
    if (m_sizing == sizing)
        return;
    m_sizing = sizing;

    // Re-scale the already-decoded source so the new mode takes effect
    // immediately, even if no new image is loaded afterwards.
    if (m_sourceImage.IsOk())
    {
        m_bitmap = ScaleForPanel(m_sourceImage, TargetSize(), m_sizing);
        m_hasImage = m_bitmap.IsOk();
        Refresh();
    }
}

void PhotoPanel::ResetFadeState()
{
    m_fadeSize = wxSize();
    m_fadeFromSmall = wxImage();
    m_fadeToSmall = wxImage();
    m_fadeFrame = wxBitmap();
    m_fadeFrameT = -1.0;
}

wxBitmap PhotoPanel::ScaleForPanel(const wxImage& img, const wxSize& size,
                                   PhotoSizing sizing)
{
    try
    {
        if (!img.IsOk() || size.x <= 0 || size.y <= 0)
            return wxBitmap();

        const int iw = img.GetWidth();
        const int ih = img.GetHeight();
        if (iw <= 0 || ih <= 0)
            return wxBitmap();

        const double scaleX = static_cast<double>(size.x) / iw;
        const double scaleY = static_cast<double>(size.y) / ih;
        // Fill = cover (crop overflow), Fit = contain (black bars).
        const double scale = (sizing == PhotoSizing::Fit)
            ? std::min(scaleX, scaleY)
            : std::max(scaleX, scaleY);

        const int w = std::max(1, static_cast<int>(iw * scale + 0.5));
        const int h = std::max(1, static_cast<int>(ih * scale + 0.5));
        return wxBitmap(img.Scale(w, h, wxIMAGE_QUALITY_HIGH));
    }
    catch (...)
    {
        // Out of memory or a corrupt image: give back an empty bitmap so the
        // caller falls back to a black frame instead of crashing.
        return wxBitmap();
    }
}

// Render exactly what the panel shows for `bmp` (centered, cropping overflow)
// onto an opaque black panel-sized image. Used for fade frames so the
// crossfade matches the final Fill/Fit rendering instead of squashing the
// whole source image into the screen aspect ratio.
wxImage PhotoPanel::MakePanelImage(const wxBitmap& bmp, const wxSize& panelSize)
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

wxImage PhotoPanel::ToSmallImage(const wxBitmap& bmp, const wxSize& smallSize,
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

wxImage PhotoPanel::BlendImages(const wxImage& a, const wxImage& b, double t)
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

wxSize PhotoPanel::TargetSize() const
{
    wxSize size = GetClientSize();
    if ((size.x <= 0 || size.y <= 0) && GetParent())
        size = GetParent()->GetClientSize();
    return size;
}

bool PhotoPanel::SetImage(const wxString& path)
{
    return SetImage(LoadImage(path));
}

bool PhotoPanel::SetImage(wxImage image)
{
    try
    {
        if (!image.IsOk())
        {
            Clear();
            return false;
        }

        m_sourceImage = std::move(image);
        m_lastSize = TargetSize();
        m_bitmap = ScaleForPanel(m_sourceImage, m_lastSize, m_sizing);
        m_hasImage = m_bitmap.IsOk();
        m_transitioning = false;
        ResetFadeState();
        Refresh();
        return m_hasImage;
    }
    catch (...)
    {
        Clear();
        return false;
    }
}

void PhotoPanel::SetBitmap(const wxBitmap& bmp)
{
    m_sourceImage = wxImage();
    m_bitmap = bmp;
    m_hasImage = bmp.IsOk();
    m_lastSize = TargetSize();
    m_transitioning = false;
    ResetFadeState();
    Refresh();
}

wxImage PhotoPanel::LoadImage(const wxString& path) const
{
    try
    {
        // Corrupt images may make wxWidgets image handlers log errors; never let
        // those turn into a user-visible dialog.
        wxLogNull suppressLogs;
        return wxImage(path);
    }
    catch (...)
    {
        return wxImage();
    }
}

wxBitmap PhotoPanel::MakeScaledBitmap(const wxImage& img) const
{
    return ScaleForPanel(img, TargetSize(), m_sizing);
}

wxBitmap PhotoPanel::MakeScaledBitmap(const wxString& path) const
{
    return MakeScaledBitmap(LoadImage(path));
}

void PhotoPanel::SetTransition(const wxBitmap& from, const wxBitmap& to,
                               TransitionType type, double t)
{
    try
    {
        m_transitionFrom = from;
        m_transitionTo = to;
        m_activeTransition = type;
        m_transitionT = t;
        m_transitioning = true;

        if (type == TransitionType::Fade)
        {
            // t <= 0 marks the start of a new transition: rebuild the small
            // opaque source images and drop any cached blended frame.
            if (t <= 0.0 || !m_fadeFromSmall.IsOk() || !m_fadeToSmall.IsOk())
            {
                const wxSize panelSize = TargetSize();
                m_fadeSize = FitSmallSize(panelSize, kFadeMaxSide);
                if (m_fadeSize.x > 0 && m_fadeSize.y > 0)
                {
                    m_fadeFromSmall = ToSmallImage(from, m_fadeSize, panelSize);
                    m_fadeToSmall = ToSmallImage(to, m_fadeSize, panelSize);
                }
                else
                {
                    m_fadeFromSmall = wxImage();
                    m_fadeToSmall = wxImage();
                }
                m_fadeFrame = wxBitmap();
                m_fadeFrameT = -1.0;
            }

            if (m_fadeFromSmall.IsOk() && m_fadeToSmall.IsOk() &&
                (m_fadeFrameT < 0.0 || std::fabs(t - m_fadeFrameT) > 1e-6))
            {
                wxImage blended = BlendImages(m_fadeFromSmall, m_fadeToSmall, t);
                m_fadeFrame = blended.IsOk() ? wxBitmap(blended) : wxBitmap();
                m_fadeFrameT = t;
            }
        }
        else
        {
            ResetFadeState();
        }

        Refresh();
    }
    catch (...)
    {
        ConfigManager::Trace("PhotoPanel::SetTransition exception");
        m_transitioning = false;
    }
}

void PhotoPanel::Clear()
{
    m_sourceImage = wxImage();
    m_hasImage = false;
    m_bitmap = wxBitmap();
    m_lastSize = wxSize();
    m_transitioning = false;
    ResetFadeState();
    Refresh();
}

void PhotoPanel::OnSize(wxSizeEvent& event)
{
    const wxSize size = GetClientSize();
    if (size != m_lastSize)
    {
        m_lastSize = size;

        // A transition in flight is tied to the previous size; drop it.
        if (m_transitioning)
        {
            m_transitioning = false;
            ResetFadeState();
        }

        // Re-scale the retained source to the new size instead of leaving a
        // bitmap that no longer matches the panel (which would look stretched).
        if (m_sourceImage.IsOk() && size.x > 0 && size.y > 0)
        {
            m_bitmap = ScaleForPanel(m_sourceImage, size, m_sizing);
            m_hasImage = m_bitmap.IsOk();
            Refresh();
        }
    }
    event.Skip();
}

void PhotoPanel::OnPaint(wxPaintEvent&)
{
    try
    {
        wxAutoBufferedPaintDC dc(this);
        dc.SetBackground(wxBrush(*wxBLACK));
        dc.Clear();

        const wxSize size = GetClientSize();
        if (size.x <= 0 || size.y <= 0)
            return;

        wxGraphicsContext* gc = wxGraphicsContext::Create(dc);
        if (!gc)
        {
            // GDI+ unavailable: fall back to a plain centered draw.
            if (!m_transitioning && m_bitmap.IsOk())
            {
                dc.DrawBitmap(m_bitmap,
                              (size.x - m_bitmap.GetWidth()) / 2,
                              (size.y - m_bitmap.GetHeight()) / 2,
                              false);
            }
            return;
        }

        if (m_transitioning)
        {
            if (m_activeTransition == TransitionType::Fade)
            {
                // Draw the pre-blended opaque frame (no alpha bitmaps/layers).
                if (m_fadeFrame.IsOk())
                {
                    gc->DrawBitmap(m_fadeFrame, 0, 0,
                                   static_cast<double>(size.x),
                                   static_cast<double>(size.y));
                }
                else if (m_transitionT >= 0.5)
                {
                    DrawCover(gc, m_transitionTo, size, 0.0);
                }
                else
                {
                    DrawCover(gc, m_transitionFrom, size, 0.0);
                }
            }
            else // Slide
            {
                const double w = size.x;
                const double offset = m_transitionT * w;
                DrawCover(gc, m_transitionFrom, size, -offset);
                DrawCover(gc, m_transitionTo, size, w - offset);
            }
        }
        else if (m_bitmap.IsOk())
        {
            DrawCover(gc, m_bitmap, size, 0.0);
        }

        delete gc;
    }
    catch (...)
    {
        ConfigManager::Trace("PhotoPanel::OnPaint exception");
    }
}

} // namespace VideoSaver
