#include "PhotoPanel.h"

#include <wx/dcbuffer.h>
#include <wx/dcclient.h>
#include <wx/graphics.h>

#include <algorithm>

namespace VideoSaver
{

namespace
{
    // Draw a cover-scaled bitmap centered on `size`, optionally offset in x
    // (used by the slide transition) and with the given opacity.
    void DrawCover(wxGraphicsContext* gc, const wxBitmap& bmp,
                   const wxSize& size, double alpha, double xOffset)
    {
        if (!gc || !bmp.IsOk())
            return;

        const double x = (size.x - bmp.GetWidth()) / 2.0 + xOffset;
        const double y = (size.y - bmp.GetHeight()) / 2.0;

        // wxGraphicsContext has no SetAlpha(); draw into a temporary layer and
        // composite it back with the requested opacity (portable across the
        // GDI+ (Windows) and Cairo (Linux) backends).
        gc->BeginLayer(alpha);
        gc->DrawBitmap(bmp, x, y,
                       static_cast<double>(bmp.GetWidth()),
                       static_cast<double>(bmp.GetHeight()));
        gc->EndLayer();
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
    Refresh();
}

void PhotoPanel::Clear()
{
    m_hasImage = false;
    m_bitmap = wxBitmap();
    m_transitioning = false;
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
                DrawCover(gc, m_transitionFrom, size, 1.0, 0.0);
                DrawCover(gc, m_transitionTo, size, m_transitionT, 0.0);
            }
            else // Slide
            {
                const double w = size.x;
                const double offset = m_transitionT * w;
                DrawCover(gc, m_transitionFrom, size, 1.0, -offset);
                DrawCover(gc, m_transitionTo, size, 1.0, w - offset);
            }
        }
        else if (m_bitmap.IsOk())
        {
            DrawCover(gc, m_bitmap, size, 1.0, 0.0);
        }

        delete gc;
    }
    catch (...)
    {
        // A paint fault must never crash the screensaver.
    }
}

} // namespace VideoSaver
