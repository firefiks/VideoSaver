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

#include <vector>

#include "MediaScanner.h"

namespace VideoSaver
{

namespace
{
    wxString TrimFolder(const wxString& folder)
    {
        wxString trimmed = folder;
        trimmed.Trim(true);
        trimmed.Trim(false);
        return trimmed;
    }
}

SetupDialog::SetupDialog(wxWindow* parent, const Config& cfg)
    : wxDialog(parent, wxID_ANY, "VideoSaver Settings",
               wxDefaultPosition, wxDefaultSize,
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_config(cfg)
{
    // ---- Media folders ----------------------------------------------------
    auto* folderLabel = new wxStaticText(this, wxID_ANY, "Media folders:");
    m_folderList = new wxListBox(this, wxID_ANY, wxDefaultPosition, wxSize(480, 120));
    for (const wxString& folder : cfg.mediaFolders)
        m_folderList->Append(folder);

    auto* addBtn = new wxButton(this, wxID_ANY, "Add...");
    auto* removeBtn = new wxButton(this, wxID_ANY, "Remove");

    m_recursiveCheck = new wxCheckBox(this, wxID_ANY,
                                      "Include files in subfolders (recursive)");
    m_recursiveCheck->SetValue(cfg.includeSubfolders);

    auto* folderBtns = new wxBoxSizer(wxHORIZONTAL);
    folderBtns->Add(addBtn, 0, wxRIGHT, 8);
    folderBtns->Add(removeBtn, 0);
    folderBtns->AddStretchSpacer();
    folderBtns->Add(m_recursiveCheck, 0, wxALIGN_CENTER_VERTICAL);

    auto* folderBox = new wxBoxSizer(wxVERTICAL);
    folderBox->Add(m_folderList, 1, wxEXPAND);
    folderBox->Add(folderBtns, 0, wxTOP | wxEXPAND, 6);

    // ---- Timing, sizing, transitions --------------------------------------
    auto* delayLabel = new wxStaticText(this, wxID_ANY, "Seconds per photo:");
    m_delaySpin = new wxSpinCtrl(this, wxID_ANY, wxEmptyString,
                                 wxDefaultPosition, wxDefaultSize,
                                 wxSP_ARROW_KEYS, 1, 3600, cfg.photoDelaySeconds);

    auto* sizingLabel = new wxStaticText(this, wxID_ANY, "Photo sizing:");
    wxArrayString sizings;
    sizings.Add("Fill screen (crop)");
    sizings.Add("Fit whole photo");
    m_photoSizingChoice = new wxChoice(this, wxID_ANY, wxDefaultPosition,
                                       wxDefaultSize, sizings);
    int sizingSel = static_cast<int>(cfg.photoSizing);
    if (sizingSel < 0 || sizingSel >= static_cast<int>(sizings.size()))
        sizingSel = 0;
    m_photoSizingChoice->SetSelection(sizingSel);

    auto* transitionLabel = new wxStaticText(this, wxID_ANY, "Transition:");
    wxArrayString transitions;
    transitions.Add("None");
    transitions.Add("Fade");
    transitions.Add("Slide");
    transitions.Add("Random");
    m_transitionChoice = new wxChoice(this, wxID_ANY, wxDefaultPosition,
                                      wxDefaultSize, transitions);
    int transitionSel = static_cast<int>(cfg.transition);
    if (transitionSel < 0 || transitionSel > 3)
        transitionSel = static_cast<int>(TransitionType::Random);
    m_transitionChoice->SetSelection(transitionSel);

    auto* transitionDurationLabel = new wxStaticText(
        this, wxID_ANY, "Transition duration (seconds):");
    m_transitionDurationSpin = new wxSpinCtrlDouble(
        this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
        wxSP_ARROW_KEYS, 0.1, 5.0, cfg.transitionDurationMs / 1000.0, 0.1);
    m_transitionDurationSpin->SetDigits(1);

    auto* videoLenLabel = new wxStaticText(this, wxID_ANY,
                                           "Video length (seconds, 0 = full):");
    m_videoLenSpin = new wxSpinCtrl(this, wxID_ANY, wxEmptyString,
                                    wxDefaultPosition, wxDefaultSize,
                                    wxSP_ARROW_KEYS, 0, 3600, cfg.videoLengthSeconds);

    // ---- Playback options --------------------------------------------------
    auto* optionsLabel = new wxStaticText(this, wxID_ANY, "Options:");

    m_shuffleCheck = new wxCheckBox(this, wxID_ANY, "Shuffle playlist order");
    m_shuffleCheck->SetValue(cfg.shuffle);

    m_randomStartItemCheck = new wxCheckBox(this, wxID_ANY,
                                            "Start playlist at a random item");
    m_randomStartItemCheck->SetValue(cfg.randomStartItem);

    m_videosCheck = new wxCheckBox(this, wxID_ANY, "Enable videos");
    m_videosCheck->SetValue(cfg.enableVideos);

    m_randomStartCheck = new wxCheckBox(this, wxID_ANY,
                                        "Start videos at a random position");
    m_randomStartCheck->SetValue(cfg.randomVideoStart);

    m_muteCheck = new wxCheckBox(this, wxID_ANY, "Mute video sound");
    m_muteCheck->SetValue(cfg.muteVideos);

    auto* optionsBox = new wxBoxSizer(wxVERTICAL);
    optionsBox->Add(m_shuffleCheck, 0, wxBOTTOM, 4);
    optionsBox->Add(m_randomStartItemCheck, 0, wxBOTTOM, 4);
    optionsBox->Add(m_videosCheck, 0, wxBOTTOM, 4);
    optionsBox->Add(m_randomStartCheck, 0, wxBOTTOM, 4);
    optionsBox->Add(m_muteCheck, 0);

    // ---- Layout ------------------------------------------------------------
    auto* grid = new wxFlexGridSizer(2, 10, 10);
    grid->AddGrowableCol(1, 1);
    grid->Add(folderLabel, 0, wxALIGN_TOP | wxTOP, 4);
    grid->Add(folderBox, 1, wxEXPAND);
    grid->Add(delayLabel, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(m_delaySpin, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(sizingLabel, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(m_photoSizingChoice, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(transitionLabel, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(m_transitionChoice, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(transitionDurationLabel, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(m_transitionDurationSpin, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(videoLenLabel, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(m_videoLenSpin, 0, wxALIGN_CENTER_VERTICAL);
    grid->Add(optionsLabel, 0, wxALIGN_TOP | wxTOP, 4);
    grid->Add(optionsBox, 1, wxEXPAND);

    auto* defaults = new wxButton(this, wxID_ANY, "Restore Defaults");
    auto* save = new wxButton(this, wxID_OK, "Save");
    auto* cancel = new wxButton(this, wxID_CANCEL, "Cancel");

    auto* buttonSizer = new wxBoxSizer(wxHORIZONTAL);
    buttonSizer->Add(defaults, 0, wxRIGHT, 8);
    buttonSizer->AddStretchSpacer();
    buttonSizer->Add(save, 0, wxRIGHT, 8);
    buttonSizer->Add(cancel, 0);

    auto* mainSizer = new wxBoxSizer(wxVERTICAL);
    mainSizer->Add(grid, 1, wxALL | wxEXPAND, 12);
    mainSizer->Add(buttonSizer, 0, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 12);

    SetSizer(mainSizer);
    SetMinSize(wxSize(640, 560));
    Fit();

    save->Bind(wxEVT_BUTTON, &SetupDialog::OnSave, this);
    cancel->Bind(wxEVT_BUTTON, &SetupDialog::OnCancel, this);
    addBtn->Bind(wxEVT_BUTTON, &SetupDialog::OnAddFolder, this);
    removeBtn->Bind(wxEVT_BUTTON, &SetupDialog::OnRemoveFolder, this);
    defaults->Bind(wxEVT_BUTTON, &SetupDialog::OnResetDefaults, this);
}

void SetupDialog::OnAddFolder(wxCommandEvent&)
{
    wxDirDialog dlg(this, "Choose a media folder");
    if (dlg.ShowModal() != wxID_OK)
        return;

    const wxString path = TrimFolder(dlg.GetPath());
    if (!path.empty() && m_folderList->FindString(path, true) == wxNOT_FOUND)
        m_folderList->Append(path);
}

void SetupDialog::OnRemoveFolder(wxCommandEvent&)
{
    const int sel = m_folderList->GetSelection();
    if (sel != wxNOT_FOUND)
        m_folderList->Delete(sel);
}

void SetupDialog::OnResetDefaults(wxCommandEvent&)
{
    const Config defaults;

    m_folderList->Clear();
    for (const wxString& folder : ConfigManager::DefaultFolders())
        m_folderList->Append(folder);

    m_delaySpin->SetValue(defaults.photoDelaySeconds);
    m_videoLenSpin->SetValue(defaults.videoLengthSeconds);
    m_transitionDurationSpin->SetValue(defaults.transitionDurationMs / 1000.0);
    m_photoSizingChoice->SetSelection(static_cast<int>(defaults.photoSizing));
    m_transitionChoice->SetSelection(static_cast<int>(defaults.transition));
    m_shuffleCheck->SetValue(defaults.shuffle);
    m_recursiveCheck->SetValue(defaults.includeSubfolders);
    m_videosCheck->SetValue(defaults.enableVideos);
    m_randomStartItemCheck->SetValue(defaults.randomStartItem);
    m_randomStartCheck->SetValue(defaults.randomVideoStart);
    m_muteCheck->SetValue(defaults.muteVideos);
}

void SetupDialog::OnSave(wxCommandEvent&)
{
    // Collect folders, trimming whitespace and dropping empty/duplicate rows.
    std::vector<wxString> folders;
    for (unsigned i = 0; i < m_folderList->GetCount(); ++i)
    {
        const wxString folder = TrimFolder(m_folderList->GetString(i));
        if (folder.empty())
            continue;

        bool duplicate = false;
        for (const wxString& existing : folders)
        {
            if (existing.CmpNoCase(folder) == 0)
            {
                duplicate = true;
                break;
            }
        }
        if (!duplicate)
            folders.push_back(folder);
    }

    bool anyExists = false;
    for (const wxString& folder : folders)
    {
        if (wxDirExists(folder))
        {
            anyExists = true;
            break;
        }
    }

    if (folders.empty() || !anyExists)
    {
        wxMessageBox("Please add at least one existing media folder.",
                     "VideoSaver", wxOK | wxICON_WARNING, this);
        return; // keep the dialog open
    }

    m_config.mediaFolders = folders;
    m_config.photoDelaySeconds = m_delaySpin->GetValue();
    m_config.videoLengthSeconds = m_videoLenSpin->GetValue();

    int sizingSel = m_photoSizingChoice->GetSelection();
    m_config.photoSizing = (sizingSel == static_cast<int>(PhotoSizing::Fit))
        ? PhotoSizing::Fit
        : PhotoSizing::Fill;

    int transitionSel = m_transitionChoice->GetSelection();
    if (transitionSel < 0 || transitionSel > 3)
        transitionSel = static_cast<int>(TransitionType::Random);
    m_config.transition = static_cast<TransitionType>(transitionSel);

    int durationMs = static_cast<int>(m_transitionDurationSpin->GetValue() * 1000.0 + 0.5);
    if (durationMs < 100)
        durationMs = 100;
    else if (durationMs > 5000)
        durationMs = 5000;
    m_config.transitionDurationMs = durationMs;

    m_config.shuffle = m_shuffleCheck->GetValue();
    m_config.enableVideos = m_videosCheck->GetValue();
    m_config.randomVideoStart = m_randomStartCheck->GetValue();
    m_config.randomStartItem = m_randomStartItemCheck->GetValue();
    m_config.muteVideos = m_muteCheck->GetValue();
    m_config.includeSubfolders = m_recursiveCheck->GetValue();

    // Warn when the selected folders contain no supported media; otherwise the
    // screensaver would show nothing at all.
    std::vector<MediaItem> found;
    try
    {
        MediaScanner::Scan(m_config.mediaFolders, m_config.enableVideos, found,
                           m_config.includeSubfolders);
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
