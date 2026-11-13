#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BossArena.generated.h"

class USphereComponent;

/*
 * 보스 방 영역 (원형). 레벨에 하나 놓고 방 바닥 중심에 맞춘 뒤, 반지름을 바닥 끝(기둥 안쪽)까지 맞춤.
 * 줄무늬/피자/안전지대처럼 "방 전체 기준" 패턴이 이 원을 보고 텔레그래프를 배치.
 *
 * - "로컬 좌표" = 방 중심 기준 (X = 방의 앞쪽, Y = 방의 오른쪽). 액터를 Yaw로 돌리면 패턴 방향도 같이 돔.
 * - 스케일은 1로 두고 Sphere Radius로만 크기를 조절할 것.
*/
UCLASS()
class THELASTPAGE_API ABossArena : public AActor
{
	GENERATED_BODY()

public:
	ABossArena();

	// 방 바닥 중심. 액터를 바닥 높이에 놓음.
	FVector GetFloorCenter() const;

	// 방 반지름 (패턴이 닿는 범위)
	float GetRadius() const;

	// 방 방향 (Yaw만). 피자 동서남북, 줄무늬 가로/세로 기준.
	FRotator GetArenaRotation() const;

	// 방 기준 로컬 2D 좌표 → 월드 바닥 위치
	FVector LocalToWorld(const FVector2D& Local) const;

	// 중심에서 옆으로 LocalY만큼 떨어진 곳에서, 원을 가로지르는 선(현) 길이의 절반.
	// 줄무늬 띠 길이를 원에 맞춰 자를 때 쓴다. 원 밖이면 0.
	float GetHalfChordAt(float LocalY) const;

protected:
	// 방 영역. 에디터 디테일에서 Sphere Radius로 크기 조절. (충돌 없음, 영역 표시용)
	UPROPERTY(VisibleAnywhere, Category = "Arena")
	TObjectPtr<USphereComponent> Bounds;
};
