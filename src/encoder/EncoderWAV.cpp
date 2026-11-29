#ifdef __WIN32
#define UNICODE
#include<winsock2.h>
#endif
#include "Encoder.hpp"
#include "../common/bass.h"
#include "../common/bassenc.h"
#include "../common/wxWidgets.hpp"
#include "../app/App.hpp"
#include<fmt/format.h>
using namespace std;
using fmt::format;

struct EncoderWAV: Encoder {
std::unique_ptr<char[]> acmFormat;

EncoderWAV (): 
Encoder("Wave", "wav", "audio/wav"),
acmFormat(nullptr)
{}

virtual DWORD startEncoderFile (PlaylistItem& item, DWORD input, const std::string& file) final override {
if (acmFormat) return BASS_Encode_StartACMFile(input, &acmFormat[0], BASS_ENCODE_RF64 | BASS_ENCODE_DITHER | BASS_ENCODE_AUTOFREE, const_cast<char*>(file.c_str()) );
else return BASS_Encode_Start(input, const_cast<char*>(file.c_str()), BASS_ENCODE_PCM | BASS_ENCODE_RF64 | BASS_ENCODE_DITHER | BASS_ENCODE_AUTOFREE | BASS_ENCODE_FP_AUTO, nullptr, nullptr);
}

virtual DWORD startEncoderStream (DWORD input) final override {
if (acmFormat) return BASS_Encode_StartACM(input, &acmFormat[0], BASS_ENCODE_DITHER | BASS_ENCODE_AUTOFREE, nullptr, 0);
else return BASS_Encode_Start(input, static_cast<const char*>(nullptr), BASS_ENCODE_PCM | BASS_ENCODE_RF64 | BASS_ENCODE_DITHER | BASS_ENCODE_AUTOFREE | BASS_ENCODE_FP_AUTO, nullptr, nullptr);
}

virtual bool hasFormatDialog () final override { return true; }

virtual bool showFormatDialog (wxWindow* parent) final override {
DWORD source = wxGetApp() .curStream;
int len = BASS_Encode_GetACMFormat(source, nullptr, 0, (char*)nullptr, 0);
auto fmtbuf = std::make_unique<char[]>(len);
len = BASS_Encode_GetACMFormat(source, &fmtbuf[0], len, (char*)nullptr, 0);
if (len<=0) return false;
acmFormat = std::make_unique<char[]>(len);
memcpy(&acmFormat[0], &fmtbuf[0], len);
return true;
}

};

void encAddWAV () {
Encoder::encoders.push_back(make_shared<EncoderWAV>());
}
