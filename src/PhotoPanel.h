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
    // failure (panel then shows black). The source image is retained so a
    // later size change can re-scale it instead of leaving a wrongly-scaled
    // bitmap on screen.
    bool SetImage(const wxString& path);
    bool SetImage(wxImage image);

    // Show a pre-scaled bitmap instantly (no file access, no retained source).
    void SetBitmap(const wxBitmap& bmp);

    // Decode an image file (empty on error). Logging is suppressed.
    wxImage LoadImage(const wxString& path) const;

    // Prepare a bitmap scaled for the current client size (empty on error).
    wxBitmap MakeScaledBitmap(const wxImage& img) const;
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

    // Size the image is scaled for. If the panel has no size yet (e.g. it was
    // just shown from a hidden state), fall back to the parent's client size.
    wxSize TargetSize() const;
    void ResetFadeState();

    PhotoSizing m_sizing = PhotoSizing::Fill;

    wxImage  m_sourceImage; // decoded source, retained for re-scaling on resize
    wxBitmap m_bitmap;      // current (scaled) image
    bool     m_hasImage = false;
    wxSize   m_lastSize;    // last size m_bitmap was scaled for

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
