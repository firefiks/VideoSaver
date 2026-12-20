#ifndef VIDEOSAVER_PHOTOPANEL_H
#define VIDEOSAVER_PHOTOPANEL_H

#include <wx/bitmap.h>
#include <wx/image.h>
#include <wx/panel.h>
#include <wx/string.h>

#include "Config.h"

namespace VideoSaver
{

// A panel that renders a photo scaled to the screen. `PhotoSizing::Fill`
// preserves the aspect ratio and crops overflowing edges ("cover");
// `PhotoSizing::Fit` preserves the aspect ratio and leaves black bars
// ("contain"). Supports animated transitions (crossfade / slide) between two
// bitmaps.
class PhotoPanel : public wxPanel
{
public:
    explicit PhotoPanel(wxWindow* parent);

    // Select how the next photos are fitted to the panel.
    void SetSizing(PhotoSizing sizing);

    // Load, scale, and show an image instantly. Returns false on decode
    // failure (panel then shows black).
    bool SetImage(const wxString& path);

    // Show a pre-scaled bitmap instantly (no file access).
    void SetBitmap(const wxBitmap& bmp);

    // Prepare a scaled bitmap for the current client size (empty on error).
    wxBitmap MakeScaledBitmap(const wxString& path) const;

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

    static wxBitmap ScaleForPanel(const wxImage& img, const wxSize& size,
                                  PhotoSizing sizing);
    static wxImage MakePanelImage(const wxBitmap& bmp, const wxSize& panelSize);
    static wxImage ToSmallImage(const wxBitmap& bmp, const wxSize& smallSize,
                                const wxSize& panelSize);
    static wxImage BlendImages(const wxImage& a, const wxImage& b, double t);

    void ResetFadeState();

    PhotoSizing m_sizing = PhotoSizing::Fill;

    wxBitmap m_bitmap;    // current (scaled) image
    bool     m_hasImage = false;

    // Active transition state (valid while m_transitioning is true).
    bool           m_transitioning = false;
    TransitionType m_activeTransition = TransitionType::None;
    wxBitmap       m_transitionFrom;
    wxBitmap       m_transitionTo;
    double         m_transitionT = 0.0;

    // Crossfade is rendered from downscaled, opaque source images that are
    // blended in software into a single opaque frame. This deliberately avoids
    // per-pixel alpha bitmaps / wxGraphicsContext layers, which are fragile in
    // the Windows GDI+ backend.
    wxSize   m_fadeSize;
    wxImage  m_fadeFromSmall;
    wxImage  m_fadeToSmall;
    wxBitmap m_fadeFrame;
    double   m_fadeFrameT = -1.0;
};

} // namespace VideoSaver

#endif // VIDEOSAVER_PHOTOPANEL_H
