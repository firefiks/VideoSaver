#include "SetupDialog.h"

#include <wx/arrstr.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/dir.h>
#include <wx/filepicker.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>

namespace VideoSaver
{

SetupDialog::SetupDialog(wxWindow* parent, const Config& cfg)
    : wxDialog(parent, wxID_ANY, "VideoSaver Settings",
               wxDefaultPosition, wxDefaultSize,
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_config(cfg)
{
    auto* folderLabel = new wxStaticText(this, wxID_ANY, "Media folder:");
    m_dirPicker = new wxDirPickerCtrl(this, wxID_ANY, cfg.mediaFolder,
                                      "Choose a folder containing photos and videos",
                                      wxDefaultPosition, wxDefaultSize,
                                      wxDIRP_USE_TEXTCTRL | wxDIRP_DIR_MUST_EXIST);

    auto* delayLabel = new wxStaticText(this, wxID_ANY, "Seconds per photo:");
    m_delaySpin = new wxSpinCtrl(this, wxID_ANY, wxEmptyString,
                                 wxDefaultPosition, wxDefaultSize,
                                 wxSP_ARROW_KEYS, 1, 3600, cfg.photoDelaySeconds);

    auto* videoLenLabel = new wxStaticText(this, wxID_ANY,
                                           "Video length (seconds, 0 = full):");
    m_videoLenSpin = new wxSpinCtrl(this, wxID_ANY, wxEmptyString,
                                    wxDefaultPosition, wxDefaultSize,
                                    wxSP_ARROW_KEYS, 0, 3600, cfg.videoLengthSeconds);

    auto* transitionLabel = new wxStaticText(this, wxID_ANY, "Transition:");
    wxArrayString transitions;
    transitions.Add("None");
    transitions.Add("Fade");
    transitions.Add("Slide");
    transitions.Add("Random");
    m_transitionChoice = new wxChoice(this, wxID_ANY, wxDefaultPosition,
                                      wxDefaultSize, transitions);
    m_transitionChoice->SetSelection(static_cast<int>(cfg.transition));

    m_shuffleCheck = new wxCheckBox(this, wxID_ANY, "Shuffle order");
    m_shuffleCheck->SetValue(cfg.shuffle);

    m_videosCheck = new wxCheckBox(this, wxID_ANY, "Enable videos");
    m_videosCheck->SetValue(cfg.enableVideos);

    m_randomStartCheck = new wxCheckBox(this, wxID_ANY,
                                        "Random video start position");
    m_randomStartCheck->SetValue(cfg.randomVideoStart);

    auto* save = new wxButton(this, wxID_OK, "Save");
    auto* cancel = new wxButton(this, wxID_CANCEL, "Cancel");

    auto* grid = new wxFlexGridSizer(2, 8, 8);
    grid->AddGrowableCol(1, 1);
    grid->Add(folderLabel, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(m_dirPicker, 1, wxEXPAND);
    grid->Add(delayLabel, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(m_delaySpin, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(videoLenLabel, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(m_videoLenSpin, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(transitionLabel, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(m_transitionChoice, 0, wxALIGN_CENTER_VERTICAL);
    grid->AddStretchSpacer();
    grid->Add(m_shuffleCheck, 0);
    grid->AddStretchSpacer();
    grid->Add(m_videosCheck, 0);
    grid->AddStretchSpacer();
    grid->Add(m_randomStartCheck, 0);

    auto* buttonSizer = new wxBoxSizer(wxHORIZONTAL);
    buttonSizer->AddStretchSpacer();
    buttonSizer->Add(save, 0, wxRIGHT, 8);
    buttonSizer->Add(cancel, 0);

    auto* mainSizer = new wxBoxSizer(wxVERTICAL);
    mainSizer->Add(grid, 0, wxALL | wxEXPAND, 12);
    mainSizer->Add(buttonSizer, 0, wxALL | wxEXPAND, 12);

    SetSizer(mainSizer);
    SetMinSize(wxSize(520, -1));
    Fit();

    save->Bind(wxEVT_BUTTON, &SetupDialog::OnSave, this);
    cancel->Bind(wxEVT_BUTTON, &SetupDialog::OnCancel, this);
}

void SetupDialog::OnSave(wxCommandEvent&)
{
    const wxString folder = m_dirPicker->GetPath();
    if (folder.empty() || !wxDirExists(folder))
    {
        wxMessageBox("Please choose an existing media folder.",
                     "VideoSaver", wxOK | wxICON_WARNING, this);
        return; // keep the dialog open
    }

    m_config.mediaFolder = folder;
    m_config.photoDelaySeconds = m_delaySpin->GetValue();
    m_config.videoLengthSeconds = m_videoLenSpin->GetValue();
    m_config.transition = static_cast<TransitionType>(m_transitionChoice->GetSelection());
    m_config.shuffle = m_shuffleCheck->GetValue();
    m_config.enableVideos = m_videosCheck->GetValue();
    m_config.randomVideoStart = m_randomStartCheck->GetValue();

    if (!ConfigManager::Save(m_config))
    {
        wxMessageBox("Could not save the configuration file.",
                     "VideoSaver", wxOK | wxICON_ERROR, this);
        return;
    }

    EndModal(wxID_OK);
}

void SetupDialog::OnCancel(wxCommandEvent&)
{
    EndModal(wxID_CANCEL);
}

} // namespace VideoSaver
