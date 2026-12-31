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

// Form of a path suitable for comparison
static wxString getPathKey (const wxString& path) {
wxFileName fn(path);
fn.MakeAbsolute();
return fn.GetLongPath().Lower();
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

// Directories and playlists of the batch may not have been expanded yet, so look inside them as well
static void collectSources (const string& file, set<wxString>& sources, int depth) {
wxString path = UI(file);
bool isDir = wxDirExists(path);
if (!isDir && !wxFileExists(path)) return; // URL or archive entry
if (!sources.insert(getPathKey(path)).second || depth<=0) return;
// Checking if a file is a playlist may read it completely, and playlists are never that big
const wxULongLong maxPlaylistSize = 4<<20;
if (!isDir && wxFileName::GetSize(path)>maxPlaylistSize) return;
for (auto& child: expandItem(file)) collectSources(child.file, sources, depth -1);
}

// Decides where to write output files
struct OutputChooser {
wxString dir, extension;
ExistingFilePolicy policy;
const vector<PlaylistItem>& items;
int maxDepth;
set<wxString> used = {}; // Names already taken by an item of this batch
set<wxString> sources = {};
bool sourcesCollected = false;

bool isSource (const wxString& key) {
if (!sourcesCollected) for (auto& item: items) collectSources(item.file, sources, maxDepth);
sourcesCollected = true;
return sources.count(key);
}

// Two items of the batch having the same name are always numbered, and a source is never replaced, regardless of the policy
// skip is set if the item has to be skipped because the file already exists
wxString choose (const wxString& baseName, bool& skip) {
skip = false;
for (int i=1; ; i++) {
wxString name = i>1? wxString::Format("%s (%d).%s", baseName, i, extension) : baseName + "." + extension;
wxString path = wxFileName(dir, name).GetFullPath();
wxString key = getPathKey(path);
if (used.count(key) || wxDirExists(path)) continue;
if (!wxFileExists(path)) return path;
if (policy==ExistingFilePolicy::Skip) { skip=true; return path; }
if (policy==ExistingFilePolicy::Replace && !isSource(key)) return path;
}}

void markUsed (const wxString& path) { used.insert(getPathKey(path)); }
};

static bool moveFile (const wxString& from, const wxString& to, bool overwrite) {
return MoveFileExW(from.wc_str(), to.wc_str(), MOVEFILE_COPY_ALLOWED | (overwrite? MOVEFILE_REPLACE_EXISTING : 0));
}

void App::convertItems (const vector<PlaylistItem>& items, const shared_ptr<Encoder>& encoder, const wxString& outputDir, ExistingFilePolicy existingPolicy, wxWindow* parent) {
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
OutputChooser output { outputDir, U(encoder->extension), existingPolicy, items, maxDepth };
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
const wxString baseName = getOutputBaseName(entry.item.file);
auto skipExisting = [&](const wxString& path){
output.markUsed(path);
skipped++;
problems.push_back(format("{} ({})", name, translate("ConvertExists")));
};
bool exists = false;
wxString outputPath = output.choose(baseName, exists);
if (exists) {
// Avoid encoding for nothing, but folders, archives and playlists still have to be expanded
DWORD stream = loadFileOrURL(source.file, false, true);
if (stream) {
BASS_ChannelFree(stream);
skipExisting(outputPath);
win->updateProgress(std::min<int>(1000 * entries.size() -1, 1000 * (i+1)));
continue;
}}
auto result = encodeFile(source, tmpFile, *encoder, false, [&](double progress){
double total = (i + progress) / entries.size();
int percent = 100 * total;
if (percent!=lastPercent) win->setProgressTitle(format(translate("ConvertProgressDlg"), percent));
lastPercent = percent;
win->updateProgress(std::min<int>(1000 * entries.size() -1, 1000 * (i + progress)));
return !win->isProgressCancelled();
});
bool writeError = false;
if (result==EncodeResult::Ok) {
outputPath = output.choose(baseName, exists); // Something may have changed during encoding
if (exists) {
wxRemoveFile(wxTmpFile);
skipExisting(outputPath);
continue;
}
if (moveFile(wxTmpFile, outputPath, existingPolicy==ExistingFilePolicy::Replace)) output.markUsed(outputPath);
else {
writeError = true;
result = EncodeResult::EncodeError;
}}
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
problems.push_back(format("{} ({})", name, writeError? translate("ConvertWriteError") : translate("ConvertEncodeError")));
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
wxMessageBox(U(report), U(translate("ConvertDlg")), (failed? wxICON_WARNING : wxICON_INFORMATION) | wxOK, parent->IsShown()? parent : win);
});
});
}
