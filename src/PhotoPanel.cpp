#include "PhotoPanel.h"

#include <wx/dcbuffer.h>
#include <wx/dcclient.h>
#include <wx/graphics.h>

#include <algorithm>

namespace VideoSaver
{

namespace
{
    // Fade overlays are built from a copy of the destination capped to this
    // size on its longest side; it is stretched to the panel when drawn.
    const int kFadeMaxSide = 1280;

    // Draw a cover-scaled bitmap centered on `size`, optionally offset in x
    // (used by the slide transition).
    void DrawCover(wxGraphicsContext* gc, const wxBitmap& bmp,
                   const wxSize& size, double xOffset)
    {
        if (!gc || !bmp.IsOk())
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

wxBitmap PhotoPanel::ScaleCover(const wxImage& img, const wxSize& size)
{
    try
    {
        if (!img.IsOk() || size.x <= 0 || size.y <= 0)
            return wxBitmap();

        const int iw = img.GetWidth();
        const int ih = img.GetHeight();
        if (iw <= 0 || ih <= 0)
            return wxBitmap();

        const double scale = std::max(static_cast<double>(size.x) / iw,
                                      static_cast<double>(size.y) / ih);
        const int w = static_cast<int>(iw * scale + 0.5);
        const int h = static_cast<int>(ih * scale + 0.5);
        return wxBitmap(img.Scale(w, h, wxIMAGE_QUALITY_HIGH));
    }
    catch (...)
    {
        // Out of memory or a corrupt image: give back an empty bitmap so the
        // caller falls back to a black frame instead of crashing.
        return wxBitmap();
    }
}

wxImage PhotoPanel::MakeFadeImage(const wxBitmap& bmp)
{
    try
    {
        if (!bmp.IsOk())
            return wxImage();

        wxImage img = bmp.ConvertToImage();
        if (!img.IsOk())
            return wxImage();

        const int w = img.GetWidth();
        const int h = img.GetHeight();
        const int maxSide = std::max(w, h);
        if (maxSide <= kFadeMaxSide)
            return img;

        const double scale = static_cast<double>(kFadeMaxSide) / maxSide;
        const int sw = std::max(1, static_cast<int>(w * scale + 0.5));
        const int sh = std::max(1, static_cast<int>(h * scale + 0.5));
        img.Rescale(sw, sh, wxIMAGE_QUALITY_NORMAL);
        return img;
    }
    catch (...)
    {
        return wxImage();
    }
}

bool PhotoPanel::SetImage(const wxString& path)
{
    try
    {
        wxImage img(path);
        if (!img.IsOk())
        {
            Clear();
            return false;
        }

        m_bitmap = ScaleCover(img, GetClientSize());
        m_hasImage = m_bitmap.IsOk();
        m_transitioning = false;
        m_fadeToSmall = wxImage();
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
    m_bitmap = bmp;
    m_hasImage = bmp.IsOk();
    m_transitioning = false;
    m_fadeToSmall = wxImage();
    Refresh();
}

wxBitmap PhotoPanel::MakeCoverBitmap(const wxString& path) const
{
    try
    {
        return ScaleCover(wxImage(path), GetClientSize());
    }
    catch (...)
    {
        return wxBitmap();
    }
}

void PhotoPanel::SetTransition(const wxBitmap& from, const wxBitmap& to,
                               TransitionType type, double t)
{
    m_transitionFrom = from;
    m_transitionTo = to;
    m_activeTransition = type;
    m_transitionT = t;
    m_transitioning = true;

    if (type == TransitionType::Fade)
    {
        // t == 0 marks the start of a new transition; rebuild the downscaled
        // overlay once instead of on every animation tick.
        if (t <= 0.0 || !m_fadeToSmall.IsOk())
            m_fadeToSmall = MakeFadeImage(to);
    }
    else
    {
        m_fadeToSmall = wxImage();
    }

    Refresh();
}

void PhotoPanel::Clear()
{
    m_hasImage = false;
    m_bitmap = wxBitmap();
    m_transitioning = false;
    m_fadeToSmall = wxImage();
    Refresh();
}

void PhotoPanel::OnSize(wxSizeEvent& event)
{
    // A transition in flight is tied to the previous size; drop it.
    if (m_transitioning)
        m_transitioning = false;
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
                // wxGraphicsContext::BeginLayer() is an unimplemented no-op in
                // the Windows GDI+ backend, so crossfade by drawing a per-frame
                // alpha copy of the destination over the source instead.
                DrawCover(gc, m_transitionFrom, size, 0.0);

                const double alpha = std::clamp(m_transitionT, 0.0, 1.0);
                if (m_fadeToSmall.IsOk() && alpha > 0.0 && size.x > 0 && size.y > 0)
                {
                    wxImage overlay = m_fadeToSmall.Copy();
                    if (!overlay.HasAlpha())
                        overlay.InitAlpha();

                    unsigned char* alphaPtr = overlay.GetAlpha();
                    const size_t count = static_cast<size_t>(overlay.GetWidth()) *
                                         static_cast<size_t>(overlay.GetHeight());
                    if (alphaPtr)
                    {
                        std::fill(alphaPtr, alphaPtr + count,
                                  static_cast<unsigned char>(alpha * 255.0 + 0.5));
                    }

                    wxBitmap overlayBmp(overlay);
                    if (overlayBmp.IsOk())
                    {
                        gc->DrawBitmap(overlayBmp, 0, 0,
                                       static_cast<double>(size.x),
                                       static_cast<double>(size.y));
                    }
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
        // A paint fault must never crash the screensaver.
    }
}

} // namespace VideoSaver
