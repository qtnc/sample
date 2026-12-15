#ifdef __WIN32
#define UNICODE
#include<winsock2.h>
#endif
#include "Encoder.hpp"
#include "../common/bass.h"
#include "../common/bassenc.h"
#include "../common/bassmix.h"
#include "../common/wxWidgets.hpp"
#include "../app/App.hpp"
#include<fmt/format.h>
using namespace std;
using fmt::format;

struct FormatOptionsDlgWAV: wxDialog {
static const std::vector<int> freqs;
static const std::vector<wxString> sBits;
static const std::vector<int> flbits;

wxComboBox *cbFreq, *cbBits, *cbChans;

FormatOptionsDlgWAV (App& app, wxWindow* parent):
wxDialog(parent, -1, U(translate("FormatOptionsDlg"))) 
{
wxString sFreqs[freqs.size()], sChans[8];
for (int i=0, n=freqs.size(); i<n; i++) sFreqs[i] = U(format("{} Hz", freqs[i]));
for (int i=0; i<8; i++) sChans[i] = U(format("{}", i+1));
auto lblFreq = new wxStaticText(this, wxID_ANY, U(translate("WAVFreq")) );
cbFreq = new wxComboBox(this, 501, wxEmptyString, wxDefaultPosition, wxDefaultSize, freqs.size(), sFreqs, wxCB_DROPDOWN | wxCB_READONLY);
auto lblBits = new wxStaticText(this, wxID_ANY, U(translate("lblBits")) );
cbBits = new wxComboBox(this, 502, wxEmptyString, wxDefaultPosition, wxDefaultSize, sBits.size(), &sBits[0], wxCB_DROPDOWN | wxCB_READONLY);
auto lblChans = new wxStaticText(this, wxID_ANY, U(translate("WAVChans")) );
cbChans = new wxComboBox(this, 503, wxEmptyString, wxDefaultPosition, wxDefaultSize, 8, sChans, wxCB_DROPDOWN | wxCB_READONLY);

auto sizer = new wxFlexGridSizer(2, 0, 0);
sizer->Add(lblFreq);
sizer->Add(cbFreq);
sizer->Add(lblBits);
sizer->Add(cbBits);
sizer->Add(lblChans);
sizer->Add(cbChans);

auto dlgSizer = new wxBoxSizer(wxVERTICAL);
dlgSizer->Add(sizer, 1, wxEXPAND);
auto btnSizer = new wxStdDialogButtonSizer();
btnSizer->AddButton(new wxButton(this, wxID_OK));
btnSizer->AddButton(new wxButton(this, wxID_CANCEL));
btnSizer->Realize();
dlgSizer->Add(btnSizer, 0, wxEXPAND);
SetSizerAndFit(dlgSizer);

cbFreq->SetFocus();
}

void fillTo (int& freq, int& bits, int& chans) {
freq = freqs[cbFreq->GetSelection()];
chans = 1 + cbChans->GetSelection();
bits = flbits[cbBits->GetSelection()];
}

void fillFrom (int freq, int bits, int chans) {
int fIndex = std::find(freqs.begin(), freqs.end(), freq) -freqs.begin();
int bIndex = std::find_if(flbits.begin(), flbits.end(), [&](int i){ return (bits&i)==i; }) -flbits.begin();
cbFreq->SetSelection(fIndex);
cbBits->SetSelection(bIndex);
cbChans->SetSelection(chans -1);
}

};
const std::vector<int> FormatOptionsDlgWAV::freqs = { 192000, 128000, 96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 6000  };
const std::vector<wxString> FormatOptionsDlgWAV::sBits = { "Auto", "Float", "32 bits", "24 bits", "16 bits", "8 bits" };
const std::vector<int> FormatOptionsDlgWAV::flbits = { BASS_ENCODE_FP_AUTO, 0, BASS_ENCODE_FP_32BIT, BASS_ENCODE_FP_24BIT, BASS_ENCODE_FP_16BIT, BASS_ENCODE_FP_8BIT };

struct EncoderWAV: Encoder {
int freq=44100, chans=2, bits=BASS_ENCODE_FP_AUTO;

EncoderWAV (): 
Encoder("Wave", "wav", "audio/wav")
{}

virtual DWORD transformSource (DWORD source) {
DWORD mixer = BASS_Mixer_StreamCreate(freq, chans, BASS_SAMPLE_FLOAT | BASS_STREAM_DECODE | BASS_MIXER_END);
BASS_Mixer_StreamAddChannel(mixer, source, BASS_MIXER_CHAN_DOWNMIX | BASS_STREAM_AUTOFREE);
return mixer;
}

virtual DWORD startEncoderFile (PlaylistItem& item, DWORD input, const std::string& file) final override {
return BASS_Encode_Start(input, reinterpret_cast<const char*>(W(file).c_str()), BASS_UNICODE | BASS_ENCODE_PCM | BASS_ENCODE_RF64 | BASS_ENCODE_DITHER | BASS_ENCODE_AUTOFREE | bits, nullptr, nullptr);
}

virtual DWORD startEncoderStream (DWORD input) final override {
return BASS_Encode_Start(input, static_cast<const char*>(nullptr), BASS_ENCODE_PCM | BASS_ENCODE_RF64 | BASS_ENCODE_DITHER | BASS_ENCODE_AUTOFREE | bits, nullptr, nullptr);
}

virtual bool hasFormatDialog () final override { return true; }

virtual bool showFormatDialog (wxWindow* parent) final override {
FormatOptionsDlgWAV fod(wxGetApp(), parent);
fod.fillFrom(freq, bits, chans);
if (wxID_OK==fod.ShowModal()) {
fod.fillTo(freq, bits, chans);
return true;
}
return false;
}

};

void encAddWAV () {
Encoder::encoders.push_back(make_shared<EncoderWAV>());
}
