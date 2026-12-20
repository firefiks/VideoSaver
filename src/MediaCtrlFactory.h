#ifndef VIDEOSAVER_MEDIACTRLFACTORY_H
#define VIDEOSAVER_MEDIACTRLFACTORY_H

#include <wx/string.h>

class wxWindow;
class wxMediaCtrl;

namespace VideoSaver
{

// Create a wxMediaCtrl for the best available video backend on this platform.
// Returns nullptr if no backend could be created. On success `backendName`
// receives the backend name used (logged in trace.txt).
wxMediaCtrl* CreateMediaCtrl(wxWindow* parent, wxString& backendName);

} // namespace VideoSaver

#endif // VIDEOSAVER_MEDIACTRLFACTORY_H
