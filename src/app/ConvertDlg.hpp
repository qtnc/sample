#ifndef ___CONVERTDLG___
#define ___CONVERTDLG___
#include "../common/WXWidgets.hpp"
#include<memory>

struct ConvertDlg: wxDialog {
App& app;
wxComboBox *cbFormat;
wxTextCtrl *tfDir;
wxButton *btnFormat, *btnBrowse;

ConvertDlg (App& app, wxWindow* parent);

std::shared_ptr<struct Encoder> getEncoder ();
wxString getOutputDir ();

void OnFormatChange (wxCommandEvent& e);
void OnFormatOptions (wxCommandEvent& e);
void OnBrowse (wxCommandEvent& e);
void OnOK (wxCommandEvent& e);
};

#endif
