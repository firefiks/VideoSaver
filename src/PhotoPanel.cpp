#include "PhotoPanel.h"

#include <wx/dcbuffer.h>
#include <wx/dcclient.h>
#include <wx/graphics.h>
#include <wx/log.h>

#include <algorithm>
#include <cmath>
#include <utility>

#include "Transition.h"

namespace VideoSaver
{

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

void PhotoPanel::ResetTransition()
{
    m_transition.reset();
    m_transitioning = false;
    m_transitionT = 0.0;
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
        ResetTransition();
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
    ResetTransition();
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

void PhotoPanel::BeginTransition(TransitionType type, const wxBitmap& from,
                                 const wxBitmap& to)
{
    try
    {
        m_transition = Transition::Create(type);
        if (m_transition)
            m_transition->Start(from, to, TargetSize());
        m_transitioning = (m_transition != nullptr);
        m_transitionT = 0.0;
        Refresh();
    }
    catch (...)
    {
        ConfigManager::Trace("PhotoPanel::BeginTransition exception");
        ResetTransition();
    }
}

void PhotoPanel::StepTransition(double t)
{
    m_transitionT = t;
    Refresh();
}

void PhotoPanel::EndTransition()
{
    ResetTransition();
    Refresh();
}

void PhotoPanel::Clear()
{
    m_sourceImage = wxImage();
    m_hasImage = false;
    m_bitmap = wxBitmap();
    m_lastSize = wxSize();
    ResetTransition();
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
            ResetTransition();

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

        if (m_transitioning && m_transition)
        {
            m_transition->Draw(*gc, size, m_transitionT);
        }
        else if (m_bitmap.IsOk())
        {
            DrawCoverBitmap(gc, m_bitmap, size, 0.0);
        }

        delete gc;
    }
    catch (...)
    {
        ConfigManager::Trace("PhotoPanel::OnPaint exception");
    }
}

} // namespace VideoSaver
