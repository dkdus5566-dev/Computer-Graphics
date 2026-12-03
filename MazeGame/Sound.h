#pragma once
// 소리: Windows MCI(mciSendString, winmm)로 Sounds/<이름>.mp3를 재생한다. 추가 라이브러리 없이 mp3를 바로 쓰고,
// 여러 소리를 동시에 낼 수 있다. 이름은 확장자 없이 ("footstep1" → Sounds/footstep1.mp3)
//   - Play: 한 번 재생 (같은 소리가 겹치면 최대 3개까지 동시에)
//   - Loop: 반복 재생을 켜 두고 매 프레임 불러도 된다 (이미 돌고 있으면 음량만 바꾼다). StopLoop로 끈다
//   - music이 true면 배경음 크기, false면 효과음 크기를 곱한다 (설정 메뉴)
// 파일이 없거나 열지 못하면 조용히 넘어간다 (게임은 계속).
namespace Sound {
void Preload(const char* name);                                   // 처음 재생할 때 끊기지 않게 미리 열어 둔다
void Play(const char* name, float volume = 1.0f, bool music = false);
void Loop(const char* name, float volume, bool music = false);
void StopLoop(const char* name);
void StopAll();
void SetVolumes(float sfx, float music);                          // 0~1. 돌고 있는 반복 소리에도 바로 적용
void SetMuted(bool muted);                                        // 시험용: 실제로 소리를 내지 않고 횟수만 센다
int  PlayCount(const char* name);                                 // 시험용: Play로 재생한 횟수
bool Looping(const char* name);                                   // 시험용: 반복 재생 중인지
}
