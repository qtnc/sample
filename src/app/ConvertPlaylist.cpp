#include "App.hpp"
#include "MainWindow.hpp"
#include "WorkerThread.hpp"
#include "../encoder/Encoder.hpp"
#include "../loader/Loader.hpp"
#include "../common/stringUtils.hpp"
#include "../common/println.hpp"
#include <fmt/format.h>
#include <wx/filename.h>
#include <wx/filefn.h>
#include <wx/log.h>
#include<set>
using namespace std;
using fmt::format;

extern void ldrAddAll ();

struct ConvertEntry {
PlaylistItem item;
int depth;
};

// Name of the source without its path. Archive entries look like archive://path/file.zip?folder/entry.mod
static wxString getSourceName (const string& file) {
size_t start = 0;
if (starts_with(file, "archive://") || starts_with(file, "zip://")) {
auto qm = file.find('?');
if (qm!=string::npos) start = qm+1;
}
auto lastSlash = file.find_last_of("/\\");
if (lastSlash!=string::npos && lastSlash>=start) start = lastSlash+1;
return UI(file.substr(start));
}

static wxString getOutputBaseName (const string& file) {
wxString name = getSourceName(file);
auto dot = name.rfind('.');
if (dot!=wxString::npos && dot>0) name.erase(dot);
wxString forbidden = wxFileName::GetForbiddenChars() + "/\\:";
for (size_t i=0; i<name.size(); i++) if (name[i]<32 || forbidden.find(name[i])!=wxString::npos) name[i]='_';
if (name.size()>150) name.erase(150);
while (name.size() && (name.Last()=='.' || name.Last()==' ')) name.RemoveLast();
if (name.empty()) name = "audio";
return name;
}

// Never overwrite anything: neither a source, nor another output file having the same name
static wxString getFreeOutputPath (const wxString& dir, const wxString& baseName, const wxString& extension) {
wxString path = wxFileName(dir, baseName + "." + extension).GetFullPath();
for (int i=2; wxFileExists(path) || wxDirExists(path); i++) path = wxFileName(dir, wxString::Format("%s (%d).%s", baseName, i, extension)).GetFullPath();
return path;
}

// BASS and the encoders take ANSI file names, but UFN silently falls back to UTF-8 (wxConvWhateverWorks); use the short path if the name can't be represented that way
// Return an empty string if there is no usable name
static string getNativePath (const wxString& path) {
for (auto& p: { path, wxFileName(path).GetShortPath() }) {
string re = p.ToStdString(wxConvLocal);
if (re.size() && wxString(re.data(), wxConvLocal, re.size())==p) return re;
}
return string();
}

// Items coming from directories or playlists are in UTF-8, while those chosen in dialog boxes are in ANSI
static string getNativeSource (const string& file) {
wxString path = UI(file);
if (path.IsAscii() || !wxFileExists(path)) return file;
string re = getNativePath(path);
return re.empty()? file : re;
}

// Directories, archives and playlists which have been added but never played are still a single item
static vector<PlaylistItem> expandItem (const string& file) {
Playlist list;
vector<PlaylistItem> items;
try {
// Loading works with UTF-8 names for directories and playlists, but ANSI ones for archives
if (list.load(U(UI(file))) || list.load(file)) for (auto& item: list.items) if (item->file.size()) items.push_back(*item);
} catch (std::exception& e) {
println("Couldn't expand {}: {}", file, e.what());
}
return items;
}

void App::convertItems (const vector<PlaylistItem>& items, const shared_ptr<Encoder>& encoder, const wxString& outputDir) {
auto& app = *this;
// These lists are lazily created and not protected, so make sure it's done before starting
Playlist::initFormats();
if (!Loader::loaders.size()) ldrAddAll();
win->openProgress(format(translate("ConvertProgressDlg"), 0), format(translate("ConvertProgressMsg"), 1, items.size(), U(getSourceName(items[0].file))), 1000 * items.size());
worker->submit([=, &app](){
wxLogNull logNull;
const int maxDepth = 8;
vector<ConvertEntry> entries;
for (auto& item: items) entries.push_back({ item, 0 });
set<string> expanded;
vector<string> problems;
int converted=0, skipped=0, failed=0, lastPercent=-1;
bool cancelled = false;
// Encode under a temporary name, so that a cancelled or failed conversion leaves nothing behind
const wxString tmpDir = getNativePath(outputDir).empty()? wxFileName::GetTempDir() : outputDir;
const wxString wxTmpFile = wxFileName(tmpDir, format("~6player{}.tmp", wxGetProcessId())).GetFullPath();
const string tmpFile = format("{}/~6player{}.tmp", getNativePath(tmpDir), wxGetProcessId());
for (size_t i=0; i<entries.size() && !cancelled; i++) {
if (win->isProgressCancelled()) { cancelled=true; break; }
auto entry = entries[i];
string name = U(getSourceName(entry.item.file));
win->setProgressText(format(translate("ConvertProgressMsg"), i+1, entries.size(), name));
println("Converting {}...", entry.item.file);
PlaylistItem source = entry.item;
source.file = getNativeSource(source.file);
auto result = encodeFile(source, tmpFile, *encoder, false, [&](double progress){
double total = (i + progress) / entries.size();
int percent = 100 * total;
if (percent!=lastPercent) win->setProgressTitle(format(translate("ConvertProgressDlg"), percent));
lastPercent = percent;
win->updateProgress(std::min<int>(1000 * entries.size() -1, 1000 * (i + progress)));
return !win->isProgressCancelled();
});
if (result==EncodeResult::Ok && !wxRenameFile(wxTmpFile, getFreeOutputPath(outputDir, getOutputBaseName(entry.item.file), U(encoder->extension)), false)) result = EncodeResult::EncodeError;
if (result!=EncodeResult::Ok && wxFileExists(wxTmpFile)) wxRemoveFile(wxTmpFile);
if (result==EncodeResult::LoadError && entry.depth<maxDepth && expanded.insert(entry.item.file).second) {
auto children = expandItem(entry.item.file);
if (!children.empty()) {
vector<ConvertEntry> newEntries;
for (auto& child: children) newEntries.push_back({ child, entry.depth+1 });
entries.erase(entries.begin()+i);
entries.insert(entries.begin()+i, newEntries.begin(), newEntries.end());
win->setProgressMax(1000 * entries.size());
i--;
continue;
}}
switch(result) {
case EncodeResult::Ok: 
converted++; 
break;
case EncodeResult::Cancelled: 
cancelled=true; 
break;
case EncodeResult::UnknownLength:
skipped++;
problems.push_back(format("{} ({})", name, translate("ConvertUnknownLength")));
break;
case EncodeResult::LoadError:
// Folders and archives often contain pictures, texts, etc. it isn't an error
if (entry.depth>0) skipped++;
else failed++;
problems.push_back(format("{} ({})", name, translate("ConvertUnreadable")));
break;
case EncodeResult::EncodeError:
failed++;
problems.push_back(format("{} ({})", name, translate("ConvertEncodeError")));
break;
}}

string report = format(translate("ConvertReport"), converted, skipped, failed);
if (cancelled) report = translate("ConvertCancelled") + "\n" + report;
const size_t maxProblems = 15;
for (size_t i=0; i<problems.size() && i<maxProblems; i++) report += "\n" + problems[i];
if (problems.size()>maxProblems) report += "\n" + format(translate("ConvertMore"), problems.size() -maxProblems);
println("{}", report);
RunEDT([=, &app](){
win->closeProgress();
wxMessageBox(U(report), U(translate("ConvertDlg")), (failed? wxICON_WARNING : wxICON_INFORMATION) | wxOK, win);
});
});
}
