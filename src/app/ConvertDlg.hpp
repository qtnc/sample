#ifndef ___CONVERTDLG___
#define ___CONVERTDLG___
#include "../common/WXWidgets.hpp"
#include "App.hpp"
#include "../playlist/Playlist.hpp"
#include <wx/timer.h>
#include<memory>
#include<vector>

struct ConvertDlg: wxDialog {
App& app;
Playlist playlist; // Copy, because the current track can change and folders be expanded while the dialog is open
struct PlaylistListView *lcList;
wxTextCtrl *tfFilter;
wxTimer filterTimer;
wxComboBox *cbFormat, *cbExisting;
wxTextCtrl *tfDir;
wxButton *btnFormat, *btnBrowse, *btnCheckAll, *btnInvert;

ConvertDlg (App& app, wxWindow* parent, const wxString& filter = wxEmptyString);

std::shared_ptr<struct Encoder> getEncoder ();
wxString getOutputDir ();
ExistingFilePolicy getExistingPolicy ();
std::vector<PlaylistItem> getSelectedItems ();

void updateList ();
void OnFilterTextChange (wxCommandEvent& e);
void OnFilterTextEnter (wxCommandEvent& e);

void OnFormatChange (wxCommandEvent& e);
void OnFormatOptions (wxCommandEvent& e);
void OnBrowse (wxCommandEvent& e);
void OnOK (wxCommandEvent& e);
};

#endif
