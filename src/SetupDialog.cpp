#include "SetupDialog.h"

#include <wx/arrstr.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/choice.h>
#include <wx/dir.h>
#include <wx/dirdlg.h>
#include <wx/listbox.h>
#include <wx/msgdlg.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>

#include "MediaScanner.h"

namespace VideoSaver
{

SetupDialog::SetupDialog(wxWindow* parent, const Config& cfg)
    : wxDialog(parent, wxID_ANY, "VideoSaver Settings",
               wxDefaultPosition, wxDefaultSize,
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_config(cfg)
{
    auto* folderLabel = new wxStaticText(this, wxID_ANY, "Media folders:");
    m_folderList = new wxListBox(this, wxID_ANY, wxDefaultPosition, wxSize(460, 110));
    for (const wxString& folder : cfg.mediaFolders)
        m_folderList->Append(folder);

    auto* addBtn = new wxButton(this, wxID_ANY, "Add...");
    auto* removeBtn = new wxButton(this, wxID_ANY, "Remove");

    auto* folderBtns = new wxBoxSizer(wxHORIZONTAL);
    folderBtns->Add(addBtn, 0, wxRIGHT, 8);
    folderBtns->Add(removeBtn, 0);

    auto* folderBox = new wxBoxSizer(wxVERTICAL);
    folderBox->Add(m_folderList, 1, wxEXPAND);
    folderBox->Add(folderBtns, 0, wxTOP, 6);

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
    grid->Add(folderLabel, 0, wxALIGN_TOP | wxTOP, 4);
    grid->Add(folderBox, 1, wxEXPAND);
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
    mainSizer->Add(grid, 1, wxALL | wxEXPAND, 12);
    mainSizer->Add(buttonSizer, 0, wxALL | wxEXPAND, 12);

    SetSizer(mainSizer);
    SetMinSize(wxSize(560, 430));
    Fit();

    save->Bind(wxEVT_BUTTON, &SetupDialog::OnSave, this);
    cancel->Bind(wxEVT_BUTTON, &SetupDialog::OnCancel, this);
    addBtn->Bind(wxEVT_BUTTON, &SetupDialog::OnAddFolder, this);
    removeBtn->Bind(wxEVT_BUTTON, &SetupDialog::OnRemoveFolder, this);
}

void SetupDialog::OnAddFolder(wxCommandEvent&)
{
    wxDirDialog dlg(this, "Choose a media folder");
    if (dlg.ShowModal() != wxID_OK)
        return;

    const wxString path = dlg.GetPath();
    if (m_folderList->FindString(path) == wxNOT_FOUND)
        m_folderList->Append(path);
}

void SetupDialog::OnRemoveFolder(wxCommandEvent&)
{
    const int sel = m_folderList->GetSelection();
    if (sel != wxNOT_FOUND)
        m_folderList->Delete(sel);
}

void SetupDialog::OnSave(wxCommandEvent&)
{
    m_config.mediaFolders.clear();
    for (unsigned i = 0; i < m_folderList->GetCount(); ++i)
        m_config.mediaFolders.push_back(m_folderList->GetString(i));

    bool anyExists = false;
    for (const wxString& folder : m_config.mediaFolders)
    {
        if (wxDirExists(folder))
        {
            anyExists = true;
            break;
        }
    }

    if (m_config.mediaFolders.empty() || !anyExists)
    {
        wxMessageBox("Please add at least one existing media folder.",
                     "VideoSaver", wxOK | wxICON_WARNING, this);
        return; // keep the dialog open
    }

    m_config.photoDelaySeconds = m_delaySpin->GetValue();
    m_config.videoLengthSeconds = m_videoLenSpin->GetValue();
    m_config.transition = static_cast<TransitionType>(m_transitionChoice->GetSelection());
    m_config.shuffle = m_shuffleCheck->GetValue();
    m_config.enableVideos = m_videosCheck->GetValue();
    m_config.randomVideoStart = m_randomStartCheck->GetValue();

    // Warn when the selected folders contain no supported media; otherwise the
    // screensaver would show nothing at all.
    std::vector<MediaItem> found;
    try
    {
        MediaScanner::Scan(m_config.mediaFolders, m_config.enableVideos, found);
    }
    catch (...)
    {
        found.clear();
    }

    if (found.empty())
    {
        const int answer = wxMessageBox(
            "No supported photos or videos were found in the selected folders.\n\n"
            "Supported photos: jpg, jpeg, png, bmp\n"
            "Supported videos: mp4, avi, wmv\n\n"
            "Save anyway?",
            "VideoSaver", wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this);
        if (answer != wxYES)
            return; // keep the dialog open
    }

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
