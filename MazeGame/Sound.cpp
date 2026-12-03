// 소리 재생 (설명은 Sound.h)
// MCI 명령 문자열: open "파일" type mpegvideo alias 이름 → setaudio 이름 volume to 0~1000 → play 이름 from 0 (repeat이면 반복)
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib, "winmm.lib")   // 프로젝트 설정을 바꾸지 않고 winmm 라이브러리를 연결한다

#include "Sound.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace {
const int kVoices = 3;                    // 같은 소리를 동시에 낼 수 있는 개수 (발자국이 겹칠 때 등)

struct Clip {
    std::wstring path;                    // 전체 경로 (비어 있으면 아직 찾지 않음)
    bool missing = false;                 // 파일이 없음 → 조용히 넘어간다
    std::vector<std::wstring> voices;     // 한 번 재생용으로 열어 둔 MCI 장치 이름
    int plays = 0;                        // Play 횟수 (시험용)
    std::wstring loop;                    // 반복 재생 중인 장치 이름 (비어 있으면 꺼짐)
    float loopBase = 0; bool loopMusic = false;   // 반복 소리의 기본 음량과 종류 (설정 음량이 바뀌면 다시 곱한다)
};
std::map<std::string, Clip> clips;
float sfxVol = 1, musicVol = 1;
bool  muted = false;
int   nextId = 0;

bool Cmd(const std::wstring& s, std::wstring* out = nullptr)
{
    wchar_t buf[128] = L"";
    const MCIERROR e = mciSendStringW(s.c_str(), buf, 128, nullptr);
    if (out) *out = buf;
    return e == 0;
}

Clip& Get(const char* name)
{
    Clip& c = clips[name];
    if (c.path.empty() && !c.missing) {
        std::wstring rel = L"Sounds\\";
        for (const char* p = name; *p; ++p) rel += (wchar_t)(unsigned char)*p;   // 이름은 영문
        rel += L".mp3";
        wchar_t full[MAX_PATH];
        if (GetFullPathNameW(rel.c_str(), MAX_PATH, full, nullptr) && GetFileAttributesW(full) != INVALID_FILE_ATTRIBUTES) c.path = full;
        else { c.missing = true; std::printf("소리 파일 없음: Sounds/%s.mp3\n", name); }
    }
    return c;
}

bool Open(const Clip& c, std::wstring& alias)
{
    alias = L"snd" + std::to_wstring(nextId++);
    if (Cmd(L"open \"" + c.path + L"\" type mpegvideo alias " + alias)) return true;
    alias.clear();
    return false;
}

bool IsPlaying(const std::wstring& alias)
{
    std::wstring mode;
    return Cmd(L"status " + alias + L" mode", &mode) && mode == L"playing";
}

void SetVol(const std::wstring& alias, float v)
{
    const int n = std::clamp((int)std::lround(v * 1000), 0, 1000);
    Cmd(L"setaudio " + alias + L" volume to " + std::to_wstring(n));
}
}

namespace Sound {
void Preload(const char* name)
{
    Clip& c = Get(name);
    if (muted || c.missing || !c.voices.empty()) return;
    std::wstring a;
    if (Open(c, a)) c.voices.push_back(a);
}

void Play(const char* name, float volume, bool music)
{
    Clip& c = Get(name);
    ++c.plays;
    if (muted || c.missing) return;
    std::wstring alias;
    for (const std::wstring& v : c.voices) if (!IsPlaying(v)) { alias = v; break; }   // 쉬고 있는 장치
    if (alias.empty() && (int)c.voices.size() < kVoices && Open(c, alias)) c.voices.push_back(alias);
    if (alias.empty()) { if (c.voices.empty()) return; alias = c.voices[0]; }        // 모두 재생 중이면 가장 오래된 것을 다시
    SetVol(alias, volume * (music ? musicVol : sfxVol));
    Cmd(L"play " + alias + L" from 0");
}

void Loop(const char* name, float volume, bool music)
{
    Clip& c = Get(name);
    if (c.missing) return;
    if (c.loop.empty()) {
        c.loopBase = volume; c.loopMusic = music;
        if (muted) { c.loop = L"muted"; return; }
        if (!Open(c, c.loop)) return;
        SetVol(c.loop, volume * (music ? musicVol : sfxVol));
        Cmd(L"play " + c.loop + L" from 0 repeat");
    } else if (std::fabs(volume - c.loopBase) > 0.01f) {   // 음량만 바뀜 (조금 바뀐 것은 무시해 명령을 줄인다)
        c.loopBase = volume;
        if (!muted) SetVol(c.loop, volume * (music ? musicVol : sfxVol));
    }
}

void StopLoop(const char* name)
{
    auto it = clips.find(name);
    if (it == clips.end() || it->second.loop.empty()) return;
    if (it->second.loop != L"muted") { Cmd(L"stop " + it->second.loop); Cmd(L"close " + it->second.loop); }
    it->second.loop.clear();
}

void StopAll()
{
    for (auto& [name, c] : clips) {
        if (!muted) for (const std::wstring& v : c.voices) Cmd(L"stop " + v);
        StopLoop(name.c_str());
    }
}

void SetVolumes(float sfx, float music)
{
    sfxVol = std::clamp(sfx, 0.0f, 1.0f); musicVol = std::clamp(music, 0.0f, 1.0f);
    if (muted) return;
    for (auto& [name, c] : clips)
        if (!c.loop.empty()) SetVol(c.loop, c.loopBase * (c.loopMusic ? musicVol : sfxVol));
}

void SetMuted(bool m) { muted = m; }
int  PlayCount(const char* name) { auto it = clips.find(name); return it == clips.end() ? 0 : it->second.plays; }
bool Looping(const char* name) { auto it = clips.find(name); return it != clips.end() && !it->second.loop.empty(); }
}
