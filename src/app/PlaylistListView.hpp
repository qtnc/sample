#ifndef _____PLLISTVIEW0_____
#define _____PLLISTVIEW0_____
#include "../common/WXWidgets.hpp"
#include <wx/listctrl.h>
#include<string>
#include<vector>

/** List of playlist items with quick filter and type-ahead search, shared by the playlist window and the conversion dialog.
The data of each row is the index of the item in the playlist */
struct PlaylistListView: wxListView {
App& app;
struct Playlist& playlist;

PlaylistListView (App& app, wxWindow* parent, wxWindowID id, struct Playlist& playlist, bool checkable = false);

/** Show only the items matching the filter, and return their total length in seconds. Checked state of hidden items is kept. */
int fill (const std::string& filter);

/** Check or uncheck all the items currently shown */
void checkAll (bool check = true);
/** Invert the checked state of all the items currently shown */
void invertChecked ();
/** Indices in the playlist of the items which are both shown and checked */
std::vector<int> getShownCheckedItems ();

private:
std::vector<bool> checked;
bool filling = false;
std::string input;
long lastInputTime = 0;

void OnKeyChar (wxKeyEvent& e);
void OnCheckKeyDown (wxKeyEvent& e);
void OnCheckChange (long row, bool check);
};

#endif
