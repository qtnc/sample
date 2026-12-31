#include "App.hpp"
#include "PlaylistListView.hpp"
#include "../playlist/Playlist.hpp"
#include "../common/stringUtils.hpp"
#include<fmt/format.h>
using namespace std;
using fmt::format;

PlaylistListView::PlaylistListView (App& app0, wxWindow* parent, wxWindowID id, Playlist& playlist0, bool checkable):
wxListView(parent, id, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL),
app(app0), playlist(playlist0)
{
Bind(wxEVT_CHAR, &PlaylistListView::OnKeyChar, this);
if (checkable) {
EnableCheckBoxes();
checked.assign(playlist.size(), true);
Bind(wxEVT_CHAR_HOOK, &PlaylistListView::OnCheckKeyDown, this);
Bind(wxEVT_LIST_ITEM_CHECKED, [&](auto& e){ OnCheckChange(e.GetIndex(), true); e.Skip(); });
Bind(wxEVT_LIST_ITEM_UNCHECKED, [&](auto& e){ OnCheckChange(e.GetIndex(), false); e.Skip(); });
}}

int PlaylistListView::fill (const string& filter) {
int totalTime = 0;
int selection = GetFirstSelected(), newSelection = wxNOT_FOUND;
if (selection>=0) selection = GetItemData(selection);
else selection = playlist.curIndex;
filling = true;
Freeze();
ClearAll();
AppendColumn(wxEmptyString);
AppendColumn(U(translate("hdr_pos")));
AppendColumn(U(translate("hdr_title")));
AppendColumn(U(translate("hdr_length")), wxLIST_FORMAT_RIGHT);
for (int i=0, k=0, n=playlist.size(); i<n; i++) {
auto& item = playlist[i];
if (filter.size() && !item.match(filter)) continue;
if (item.length>0) totalTime += item.length;
auto lastSlash = item.file.find_last_of("/\\");
string sFile = item.file.substr(lastSlash==string::npos? 0 : lastSlash+1);
string sTitle = item.title.size()? item.title : sFile;
string sLength = item.length>0? formatTime(item.length) : translate("Unknown");
InsertItem(k, wxEmptyString);
SetItem(k, 1, U(format("{}.", i+1)));
SetItem(k, 2, U(sTitle));
SetItem(k, 3, U(sLength));
SetItemData(k, i);
if (HasCheckBoxes()) CheckItem(k, checked[i]);
if (selection==i) newSelection=k;
k++;
}
Thaw();
filling = false;
Select(newSelection);
Focus(newSelection);
return totalTime;
}

void PlaylistListView::OnKeyChar (wxKeyEvent& e) {
wxChar ch[2] = {0,0};
ch[0] = e.GetUnicodeKey();
if (ch[0]<=32) { e.Skip(); return; }
long time = e.GetTimestamp();
if (time-lastInputTime>600) input.clear();
lastInputTime=time;
input += U(ch);
int selection = GetFirstSelected(), len = GetItemCount();
for (int i=input.size()>1?0:1; i<len; i++) {
int indexInList = (selection + i)%len;
int index = GetItemData(indexInList);
if (playlist[index].match(input, index)) {
selection=indexInList;
break;
}}
Select(selection);
Focus(selection);
}

void PlaylistListView::OnCheckKeyDown (wxKeyEvent& e) {
int key = e.GetKeyCode(), mod = e.GetModifiers();
if (key=='A' && mod==wxMOD_CONTROL) checkAll();
else if (key=='I' && mod==wxMOD_CONTROL) invertChecked();
else e.Skip();
}

void PlaylistListView::OnCheckChange (long row, bool check) {
if (filling || row<0) return; // Inserting rows also sends events, before their data is set
checked[GetItemData(row)] = check;
}

void PlaylistListView::checkAll (bool check) {
for (int i=0, n=GetItemCount(); i<n; i++) CheckItem(i, check);
}

void PlaylistListView::invertChecked () {
for (int i=0, n=GetItemCount(); i<n; i++) CheckItem(i, !IsItemChecked(i));
}

vector<int> PlaylistListView::getShownCheckedItems () {
vector<int> indices;
for (int i=0, n=GetItemCount(); i<n; i++) if (IsItemChecked(i)) indices.push_back(GetItemData(i));
return indices;
}
