// 등불 능력: 가시거리 확보
// 기본 버전 (미로 기반 담당이 동작 확인용으로 작성). 등불 담당이 자유롭게 고치고 늘린다.
//   예: F 키로 켜고 끄기, 불빛 색·깜빡임, 기름이 줄어드는 기능
#include <GL/freeglut.h>
#include "Ability.h"
#include "Game.h"

namespace {
const float kLampViewDistance = 14.0f;   // 기본 4.5 → 14 (안개가 끝나는 거리, 불빛 감쇠도 이 값을 따른다)

void OnUnlock(World& w)
{
    w.viewDistance = kLampViewDistance;
    w.game.ShowMessage("등불에 다시 불이 켜졌습니다.\n이제 어두운 통로에서도 더 멀리 볼 수 있습니다.", 5.0f);
}

bool registered = RegisterAbility({ 'L', OnUnlock });
}
