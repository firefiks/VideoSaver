#ifndef VIDEOSAVER_PHOTOPANEL_H
#define VIDEOSAVER_PHOTOPANEL_H

#include <wx/bitmap.h>
#include <wx/image.h>
#include <wx/panel.h>
#include <wx/string.h>

#include <memory>

#include "Config.h"

namespace VideoSaver
{

class Transition;

// A panel that renders a photo scaled to the screen. `PhotoSizing::Fill`
// preserves the aspect ratio and crops overflowing edges ("cover");
// `PhotoSizing::Fit` preserves the aspect ratio and leaves black bars
// ("contain"). Supports animated transitions between two bitmaps via a
// Transition object (Fade/Slide).
class PhotoPanel : public wxPanel
{
public:
    explicit PhotoPanel(wxWindow* parent);

    // Select how the next photos are fitted to the panel.
    void SetSizing(PhotoSizing sizing);
    PhotoSizing GetSizing() const { return m_sizing; }

    // Scale `img` to cover/contain `size` (used by the photo preloader too).
    static wxBitmap ScaleForPanel(const wxImage& img, const wxSize& size,
                                  PhotoSizing sizing);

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

    // Start/step/finish an animated transition between two bitmaps.
    void BeginTransition(TransitionType type, const wxBitmap& from, const wxBitmap& to);
    void StepTransition(double t);
    void EndTransition();

    // Currently displayed bitmap (empty if none).
    const wxBitmap& GetBitmap() const { return m_bitmap; }

    // Clear to black.
    void Clear();

private:
    void OnPaint(wxPaintEvent& event);
    void OnSize(wxSizeEvent& event);

    // Size the image is scaled for. If the panel has no size yet (e.g. it was
    // just shown from a hidden state), fall back to the parent's client size.
    wxSize TargetSize() const;

    void ResetTransition();

    PhotoSizing m_sizing = PhotoSizing::Fill;

    wxImage  m_sourceImage; // decoded source, retained for re-scaling on resize
    wxBitmap m_bitmap;      // current (scaled) image
    bool     m_hasImage = false;
    wxSize   m_lastSize;    // last size m_bitmap was scaled for

    // Active transition (valid while m_transition is non-null).
    bool                       m_transitioning = false;
    double                     m_transitionT = 0.0;
    std::unique_ptr<Transition> m_transition;
};

} // namespace VideoSaver

#endif // VIDEOSAVER_PHOTOPANEL_H
