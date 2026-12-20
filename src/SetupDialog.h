#ifndef VIDEOSAVER_SETUPDIALOG_H
#define VIDEOSAVER_SETUPDIALOG_H

#include <wx/dialog.h>

#include "Config.h"

class wxCheckBox;
class wxChoice;
class wxListBox;
class wxSpinCtrl;
class wxSpinCtrlDouble;

namespace VideoSaver
{

// Original hand-written configuration dialog (no wxFormBuilder / generated
// code): media folders (+ subfolder toggle), photo delay, photo sizing,
// transition style and duration, video length cap, shuffle, video toggle,
// random start item, random video start, mute, and Restore Defaults.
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
    void OnResetDefaults(wxCommandEvent& event);

    wxListBox*        m_folderList;
    wxSpinCtrl*       m_delaySpin;
    wxSpinCtrl*       m_videoLenSpin;
    wxSpinCtrlDouble* m_transitionDurationSpin;
    wxChoice*         m_photoSizingChoice;
    wxChoice*         m_transitionChoice;
    wxCheckBox*       m_shuffleCheck;
    wxCheckBox*       m_recursiveCheck;
    wxCheckBox*       m_videosCheck;
    wxCheckBox*       m_randomStartItemCheck;
    wxCheckBox*       m_randomStartCheck;
    wxCheckBox*       m_muteCheck;

    Config m_config;
};

} // namespace VideoSaver

#endif // VIDEOSAVER_SETUPDIALOG_H
