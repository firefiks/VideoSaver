#ifndef VIDEOSAVER_PHOTOPANEL_H
#define VIDEOSAVER_PHOTOPANEL_H

#include <wx/bitmap.h>
#include <wx/image.h>
#include <wx/panel.h>
#include <wx/string.h>

#include "Config.h"

namespace VideoSaver
{

// A panel that renders a photo scaled to "cover" its client area (aspect ratio
// preserved, overflowing parts cropped), centered on a black background.
// Supports animated transitions (crossfade / slide) between two bitmaps.
class PhotoPanel : public wxPanel
{
public:
    explicit PhotoPanel(wxWindow* parent);

    // Load, cover-scale, and show an image instantly. Returns false on decode
    // failure (panel then shows black).
    bool SetImage(const wxString& path);

    // Show a pre-scaled bitmap instantly (no file access).
    void SetBitmap(const wxBitmap& bmp);

    // Prepare a cover-scaled bitmap for the current client size (empty on error).
    wxBitmap MakeCoverBitmap(const wxString& path) const;

    // Start/update an animated transition between two bitmaps (t in [0, 1]).
    void SetTransition(const wxBitmap& from, const wxBitmap& to,
                       TransitionType type, double t);

    // Currently displayed bitmap (empty if none).
    const wxBitmap& GetBitmap() const { return m_bitmap; }

    // Clear to black.
    void Clear();

private:
    void OnPaint(wxPaintEvent& event);
    void OnSize(wxSizeEvent& event);

    static wxBitmap ScaleCover(const wxImage& img, const wxSize& size);
    static wxImage MakeFadeImage(const wxBitmap& bmp);

    wxBitmap m_bitmap;    // current (cover-scaled) image
    bool     m_hasImage = false;

    // Active transition state (valid while m_transitioning is true).
    bool           m_transitioning = false;
    TransitionType m_activeTransition = TransitionType::None;
    wxBitmap       m_transitionFrom;
    wxBitmap       m_transitionTo;
    double         m_transitionT = 0.0;

    // Downscaled copy of m_transitionTo used to build the alpha-blended fade
    // overlay (cheaper than full-resolution per-frame compositing).
    wxImage        m_fadeToSmall;
};

} // namespace VideoSaver

#endif // VIDEOSAVER_PHOTOPANEL_H
