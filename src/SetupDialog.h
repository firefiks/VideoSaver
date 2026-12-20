#ifndef VIDEOSAVER_SETUPDIALOG_H
#define VIDEOSAVER_SETUPDIALOG_H

#include <wx/dialog.h>

#include "Config.h"

class wxListBox;
class wxSpinCtrl;
class wxCheckBox;
class wxChoice;

namespace VideoSaver
{

// Original hand-written configuration dialog (no wxFormBuilder / generated
// code): media folder list (Add/Remove), per-photo delay, video length cap,
// transition style, shuffle, video toggle, and random video start.
class SetupDialog : public wxDialog
{
public:
    SetupDialog(wxWindow* parent, const Config& cfg);

    // The validated configuration chosen by the user (populated after Save).
    const Config& GetConfig() const { return m_config; }

private:
    void OnSave(wxCommandEvent& event);
    void OnCancel(wxCommandEvent& event);
    void OnAddFolder(wxCommandEvent& event);
    void OnRemoveFolder(wxCommandEvent& event);

    wxListBox*   m_folderList;
    wxSpinCtrl*  m_delaySpin;
    wxSpinCtrl*  m_videoLenSpin;
    wxChoice*    m_transitionChoice;
    wxCheckBox*  m_shuffleCheck;
    wxCheckBox*  m_videosCheck;
    wxCheckBox*  m_randomStartCheck;

    Config m_config;
};

} // namespace VideoSaver

#endif // VIDEOSAVER_SETUPDIALOG_H
