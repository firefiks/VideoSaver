#include "MediaCtrlFactory.h"

#include <wx/log.h>
#include <wx/mediactrl.h>

#include "Config.h"

// Static MSW build: wxMediaCtrl backends live in their own object files and are
// otherwise discarded by the linker. Force-link them (same as the official
// mediaplayer sample).
#if defined(__WXMSW__) && !defined(WXUSINGDLL)
    #include <wx/link.h>
    wxFORCE_LINK_MODULE(wxmediabackend_am)
    wxFORCE_LINK_MODULE(wxmediabackend_qt)
    wxFORCE_LINK_MODULE(wxmediabackend_wmp10)
#endif

namespace VideoSaver
{

#ifdef __WXMSW__
// On Windows, wxMediaCtrl's default backend selection can pick the legacy
// DirectShow/ActiveMovie control, which on current Windows often doesn't
// deliver wxEVT_MEDIA_LOADED (or fires spurious stop events). Prefer the
// WMP10 ActiveX backend and only fall back to DirectShow if WMP10 can't be
// created at all (e.g. Windows without Media Player Legacy).
wxMediaCtrl* CreateMediaCtrl(wxWindow* parent, wxString& backendName)
{
    const wxString backends[] = { wxMEDIABACKEND_WMP10,
                                  wxMEDIABACKEND_DIRECTSHOW };
    for (const wxString& backend : backends)
    {
        // A missing backend is expected (we try the next one); don't let
        // wxWidgets log it as a user-visible error dialog.
        wxLogNull suppressLogs;
        wxMediaCtrl* ctrl = new wxMediaCtrl();
        if (ctrl->Create(parent, wxID_ANY, wxEmptyString,
                         wxDefaultPosition, wxDefaultSize,
                         wxMEDIACTRLPLAYERCONTROLS_NONE, backend))
        {
            backendName = backend;
            return ctrl;
        }
        ConfigManager::Trace("MediaCtrl creation failed for backend " + backend);
        delete ctrl;
    }
    return nullptr;
}
#else
wxMediaCtrl* CreateMediaCtrl(wxWindow* parent, wxString& backendName)
{
    wxMediaCtrl* ctrl = new wxMediaCtrl(parent, wxID_ANY, wxEmptyString,
                                        wxDefaultPosition, wxDefaultSize,
                                        wxMEDIACTRLPLAYERCONTROLS_NONE);
    if (ctrl->GetHandle() == 0)
    {
        delete ctrl;
        return nullptr;
    }
    backendName = "default";
    return ctrl;
}
#endif

} // namespace VideoSaver
