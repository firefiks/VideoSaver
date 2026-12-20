#ifndef VIDEOSAVER_TRANSITION_H
#define VIDEOSAVER_TRANSITION_H

#include <wx/bitmap.h>
#include <wx/gdicmn.h>
#include <wx/graphics.h>

#include <memory>

#include "Config.h"

namespace VideoSaver
{

// Draw a cover-scaled bitmap centered on `size`, optionally offset horizontally
// by `xOffset` (used by the slide transition).
void DrawCoverBitmap(wxGraphicsContext* gc, const wxBitmap& bmp,
                     const wxSize& size, double xOffset);

// Animated transition between two cover-scaled bitmaps. One object is created
// per active transition: Start() prepares the sources, Draw() renders one frame
// for progress t in [0, 1]. Adding a new effect means adding one class here,
// not editing a switch statement in the panel/controller.
class Transition
{
public:
    virtual ~Transition() = default;

    virtual void Start(const wxBitmap& from, const wxBitmap& to,
                       const wxSize& panelSize) = 0;

    virtual void Draw(wxGraphicsContext& gc, const wxSize& size, double t) = 0;

    // Create the transition for `type` (returns nullptr for None/unknown).
    static std::unique_ptr<Transition> Create(TransitionType type);
};

} // namespace VideoSaver

#endif // VIDEOSAVER_TRANSITION_H
