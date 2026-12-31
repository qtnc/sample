#ifndef _____MAIN_WINDOW_0
#define _____MAIN_WINDOW_0
#include "../common/WXWidgets.hpp"
#include<atomic>

struct MainWindow: wxFrame {
struct App& app;

struct wxSlider *slPosition, *slVolume, *slPitch, *slRate, *slFreq, *slEqualizer[7], *slPreviewVolume=nullptr, *slPreviewPosition=nullptr;
struct wxButton* btnPlay, *btnNext, *btnPrev, *btnOptions;
struct wxStaticText *stPosition, *stInfo, *stVolume, *stRate, *stPitch, *stFreq, *stLive;
struct wxTextCtrl *tfText;
struct wxToggleButton *tbPreviewLoop = nullptr;

struct wxTimer *refreshTimer = nullptr, *otherTimer = nullptr;
struct PlaylistWindow* playlistWindow = nullptr;
struct LevelsWindow* levelsWindow = nullptr;
struct MIDIWindow* midiWindow = nullptr;
struct wxProgressDialog* progressDialog = nullptr;
std::atomic<bool> progressCancelled{false};
std::function<void()> timerFunc = nullptr;
int statusDisplayModes[6] = {0};

MainWindow (App& app);
void showAboutBox (wxWindow* parent);

void openProgress (const std::string& title, const std::string& message, int maxValue);
void closeProgress ();
void updateProgress (int value);
void setProgressText (const std::string& msg);
void setProgressTitle (const std::string& msg);
void setProgressMax (int max);
bool isProgressCancelled ();
void OnProgress (struct wxThreadEvent& e);
void setTimeout (int ms, const std::function<void()>& func);

int popupMenu (const std::vector<std::string>& items, int selection=-1);

void OnClose (wxCloseEvent& e);

void SetLiveText (const wxString& text);
void OnTrackChanged ();
void OnTrackUpdate (struct wxTimerEvent& e);
void restart ();
bool seekPosition (double secs, bool update=true);
void OnSeekPosition (wxScrollEvent& e);
void OnJumpDlg (wxCommandEvent& e);
void changeVol (float vol, bool update=true, bool updateInLevels=true);
void OnVolChange (wxScrollEvent& e);
void changeRate (double ratio, bool update=true);
void OnRateChange (wxScrollEvent& e);
void changeFreq (double ratio, bool update=true);
void OnFreqChange (wxScrollEvent& e);
void changePitch (int pitch, bool update=true);
void OnPitchChange (wxScrollEvent& e);
void changeEqualizer (int index, float gain, bool update=true);
void OnEqualizerChange (wxScrollEvent& e, int index);
void OnLoopChange ();
void OnLoopChange (wxCommandEvent& e) { OnLoopChange(); }
void OnRandomChange ();
void OnRandomChange (wxCommandEvent& e) { OnRandomChange(); }
void OnMicChange (int n);
void OnMic1Change (wxCommandEvent& e) { OnMicChange(0); }
void OnMic2Change (wxCommandEvent& e) { OnMicChange(1); }
void OnToggleEffect (int id);
void OnToggleEffect (wxCommandEvent& e) { OnToggleEffect(e.GetId()); }
void OnSubtitle (const wxString& text, bool append);
void OnStatusBarContextMenu (int fieldIndex);
void OnStatusBarContextMenu (wxContextMenuEvent& e);
void OnStatusBarClick (int fieldIndex);
void OnStatusBarClick (wxMouseEvent& e);

void OnPlayPause ();
void OnPlayPause (wxCommandEvent& e) { OnPlayPause(); }
void OnPlayPauseHK (wxKeyEvent& e) { OnPlayPause(); }
void OnNextTrack ();
void OnNextTrack (wxCommandEvent& e) { OnNextTrack(); }
void OnPrevNextTrackHK (wxKeyEvent& e, bool next);
void OnNextTrackHK (wxKeyEvent& e) { OnPrevNextTrackHK(e, true); }
void OnPrevTrack ();
void OnPrevTrack (wxCommandEvent& e) { OnPrevTrack(); }
void OnPrevTrackHK (wxKeyEvent& e) { OnPrevNextTrackHK(e, false); }
void OnOptions ();
void OnOptions (wxCommandEvent& e) { OnOptions(); }
void OnCharHook (wxKeyEvent& e);

void OnShowPlaylist (wxCommandEvent& e);
void OnShowLevels (wxCommandEvent& e);
void OnShowMIDIWindow (wxCommandEvent& e);
void OnShowItemInfo (wxCommandEvent& e);
void OnPreferencesDlg (wxCommandEvent& e);
void OnAboutDlg (wxCommandEvent& e);
void OnSaveDlg (wxCommandEvent& e);
void OnSavePlaylistDlg (wxCommandEvent& e);
void OnConvertPlaylistDlg (wxCommandEvent& e);
void showConvertDialog (wxWindow* parent);

void OnOpenFile (wxCommandEvent& e);
void OnAppendFile (wxCommandEvent& e);
void OnOpenFileDlg (bool append);
void OnOpenDir (wxCommandEvent& e);
void OnAppendDir (wxCommandEvent& e);
void OnOpenDirDlg (bool append);
void OnOpenURL (wxCommandEvent& e);
void OnAppendURL (wxCommandEvent& e);
void OnOpenURLDlg (bool append);
void OnCastStreamDlg (wxCommandEvent& e);
};

#endif
