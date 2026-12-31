#include "App.hpp"
#include "ConvertDlg.hpp"
#include "PlaylistListView.hpp"
#include "../encoder/Encoder.hpp"
#include <wx/dirdlg.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>
using namespace std;

ConvertDlg::ConvertDlg (App& app0, wxWindow* parent, const wxString& filter):
wxDialog(parent, -1, U(app0.lang.get("ConvertDlg", "ConvertDlg")) ),
app(app0), playlist(app0.playlist)
{
auto lblFilter = new wxStaticText(this, wxID_ANY, U(translate("QuickFilter")) );
tfFilter = new wxTextCtrl(this, 505, filter, wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
auto lblList = new wxStaticText(this, wxID_ANY, U(translate("ConvertItems")) );
lcList = new PlaylistListView(app, this, 506, playlist, true);
lcList->SetMinSize(wxSize(500, 250));
btnCheckAll = new wxButton(this, 507, U(translate("CheckAll")));
btnInvert = new wxButton(this, 508, U(translate("InvertChecked")));
auto lblFormat = new wxStaticText(this, wxID_ANY, U(translate("ConvertFormat")) );
cbFormat = new wxComboBox(this, 501, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, nullptr, wxCB_DROPDOWN | wxCB_READONLY);
btnFormat = new wxButton(this, 502, U(translate("FormatOptionsBtn")));
auto lblDir = new wxStaticText(this, wxID_ANY, U(translate("ConvertDir")) );
tfDir = new wxTextCtrl(this, 503, wxEmptyString, wxDefaultPosition, wxSize(300, -1));
btnBrowse = new wxButton(this, 504, U(translate("Browse")));
auto lblExisting = new wxStaticText(this, wxID_ANY, U(translate("ConvertExisting")) );
cbExisting = new wxComboBox(this, 509, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, nullptr, wxCB_DROPDOWN | wxCB_READONLY);
// Same order as ExistingFilePolicy. The choice isn't saved, so that files are never replaced by surprise
cbExisting->Append(U(translate("ConvertExistingRename")));
cbExisting->Append(U(translate("ConvertExistingSkip")));
cbExisting->Append(U(translate("ConvertExistingReplace")));
cbExisting->SetSelection(0);

if (!Encoder::encoders.size()) encAddAll();
string lastFormat = toml::find_or(app.config, "convert", "format", "mp3");
int selection = 0;
for (int i=0, n=Encoder::encoders.size(); i<n; i++) {
auto& encoder = *Encoder::encoders[i];
cbFormat->Append(U(encoder.name));
if (encoder.extension==lastFormat) selection = i;
}
cbFormat->SetSelection(selection);
string lastDir = toml::find_or(app.config, "convert", "dir", "");
tfDir->SetValue(lastDir.empty()? wxStandardPaths::Get().GetUserDir(wxStandardPaths::Dir_Music) : U(lastDir));

auto fmtSizer = new wxBoxSizer(wxHORIZONTAL);
fmtSizer->Add(cbFormat, 1, wxEXPAND);
fmtSizer->Add(btnFormat, 0);
auto dirSizer = new wxBoxSizer(wxHORIZONTAL);
dirSizer->Add(tfDir, 1, wxEXPAND);
dirSizer->Add(btnBrowse, 0);
auto sizer = new wxFlexGridSizer(2, 0, 0);
sizer->AddGrowableCol(1);
sizer->Add(lblFormat);
sizer->Add(fmtSizer, 1, wxEXPAND);
sizer->Add(lblDir);
sizer->Add(dirSizer, 1, wxEXPAND);
sizer->Add(lblExisting);
sizer->Add(cbExisting, 1, wxEXPAND);
auto dlgSizer = new wxBoxSizer(wxVERTICAL);
auto filterSizer = new wxBoxSizer(wxHORIZONTAL);
filterSizer->Add(lblFilter, 0);
filterSizer->Add(tfFilter, 1, wxEXPAND);
auto checkSizer = new wxBoxSizer(wxHORIZONTAL);
checkSizer->Add(btnCheckAll, 0);
checkSizer->Add(btnInvert, 0);
dlgSizer->Add(filterSizer, 0, wxEXPAND);
dlgSizer->Add(lblList, 0);
dlgSizer->Add(lcList, 1, wxEXPAND);
dlgSizer->Add(checkSizer, 0);
dlgSizer->Add(sizer, 0, wxEXPAND);
auto btnSizer = new wxStdDialogButtonSizer();
btnSizer->AddButton(new wxButton(this, wxID_OK));
btnSizer->AddButton(new wxButton(this, wxID_CANCEL));
btnSizer->Realize();
dlgSizer->Add(btnSizer, 0, wxEXPAND);
SetSizerAndFit(dlgSizer);

tfFilter->Bind(wxEVT_TEXT, &ConvertDlg::OnFilterTextChange, this);
tfFilter->Bind(wxEVT_TEXT_ENTER, &ConvertDlg::OnFilterTextEnter, this);
filterTimer.Bind(wxEVT_TIMER, [&](auto& e){ updateList(); });
btnCheckAll->Bind(wxEVT_BUTTON, [&](auto& e){ lcList->checkAll(); });
btnInvert->Bind(wxEVT_BUTTON, [&](auto& e){ lcList->invertChecked(); });
cbFormat->Bind(wxEVT_COMBOBOX, &ConvertDlg::OnFormatChange, this);
btnFormat->Bind(wxEVT_BUTTON, &ConvertDlg::OnFormatOptions, this);
btnBrowse->Bind(wxEVT_BUTTON, &ConvertDlg::OnBrowse, this);
Bind(wxEVT_BUTTON, &ConvertDlg::OnOK, this, wxID_OK);
btnFormat->Enable(getEncoder()->hasFormatDialog());
updateList();
lcList->SetFocus();
}

void ConvertDlg::updateList () {
filterTimer.Stop();
lcList->fill(U(tfFilter->GetValue()));
if (lcList->GetFirstSelected()<0 && lcList->GetItemCount()>0) {
lcList->Select(0);
lcList->Focus(0);
}}

void ConvertDlg::OnFilterTextChange (wxCommandEvent& e) {
filterTimer.StartOnce(1000);
}

void ConvertDlg::OnFilterTextEnter (wxCommandEvent& e) {
updateList();
lcList->SetFocus();
}

vector<PlaylistItem> ConvertDlg::getSelectedItems () {
vector<PlaylistItem> items;
for (int index: lcList->getShownCheckedItems()) items.push_back(playlist[index]);
return items;
}

shared_ptr<Encoder> ConvertDlg::getEncoder () {
return Encoder::encoders[cbFormat->GetSelection()];
}

wxString ConvertDlg::getOutputDir () {
return tfDir->GetValue().Trim(true).Trim(false);
}

ExistingFilePolicy ConvertDlg::getExistingPolicy () {
return static_cast<ExistingFilePolicy>(cbExisting->GetSelection());
}

void ConvertDlg::OnFormatChange (wxCommandEvent& e) {
btnFormat->Enable(getEncoder()->hasFormatDialog());
}

void ConvertDlg::OnFormatOptions (wxCommandEvent& e) {
getEncoder()->showFormatDialog(this);
btnFormat->SetFocus();
}

void ConvertDlg::OnBrowse (wxCommandEvent& e) {
wxDirDialog dd(this, U(translate("ConvertDir")), getOutputDir(), wxDD_DEFAULT_STYLE);
if (wxID_OK==dd.ShowModal()) tfDir->SetValue(dd.GetPath());
tfDir->SetFocus();
}

void ConvertDlg::OnOK (wxCommandEvent& e) {
wxLogNull logNull;
if (filterTimer.IsRunning()) updateList(); // The filter has just been typed and isn't applied yet
if (lcList->getShownCheckedItems().empty()) {
wxMessageBox(U(translate("ConvertNoneChecked")), U(translate("ConvertDlg")), wxICON_ERROR | wxOK, this);
lcList->SetFocus();
return;
}
wxString dir = getOutputDir();
auto fn = wxFileName::DirName(dir);
if (dir.empty() || !fn.IsAbsolute() || (!fn.DirExists() && !fn.Mkdir(wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL)) || !fn.IsDirWritable()) {
wxMessageBox(U(translate("ConvertBadDir")), U(translate("ConvertDlg")), wxICON_ERROR | wxOK, this);
tfDir->SetFocus();
return;
}
app.config["convert"]["format"] = getEncoder()->extension;
app.config["convert"]["dir"] = U(dir);
e.Skip();
}
