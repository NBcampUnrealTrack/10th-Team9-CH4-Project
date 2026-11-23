#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AnimNotify_MeleeHit.generated.h"

class UCameraShakeBase;
class UFXSystemAsset;
class USoundBase;

/*
 * 몬스터 근접 공격 판정 AnimNotify.
 * 공격 몽타주에서 "무기가 휘둘러지는 프레임"에 찍어두면, 그 순간 몬스터 앞쪽 구체 범위 안의
 * 대상에게 데미지를 줌.
 *
 * - 일반 / 정예 / 보스 근접 공격 모두 이 노티파이를 재사용.
 * - 노티파이마다 범위/거리/배율을 다르게 줄 수 있어서, 모션마다 판정을 다르게 설정 가능.
 *   (예: 보스 내려찍기 = Radius 250, DamageMultiplier 2.0)
 * - 몽타주 에디터의 노티파이 트랙에서 우클릭 → Add Notify → "Monster Melee Hit"
*/
UCLASS(meta = (DisplayName = "Monster Melee Hit"))
class THELASTPAGE_API UAnimNotify_MeleeHit : public UAnimNotify
{
	GENERATED_BODY()

public:
	// 노티파이 위치에 도달하면 호출된다. 여기서 범위 검사 + 데미지.
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

	// 몽타주 타임라인에 표시될 이름
	virtual FString GetNotifyName_Implementation() const override { return TEXT("MeleeHit"); }

protected:
	// 판정 구체 반지름(cm)
	UPROPERTY(EditAnywhere, Category = "MeleeHit") float Radius = 100.f;

	// 몬스터 중심에서 앞쪽으로 얼마나 떨어진 곳을 구체 중심으로 할지(cm)
	UPROPERTY(EditAnywhere, Category = "MeleeHit") float ForwardOffset = 80.f;

	// 스탯의 AttackDamage에 곱할 배율. 강공격 모션이면 1.5, 2.0 등.
	UPROPERTY(EditAnywhere, Category = "MeleeHit") float DamageMultiplier = 1.f;

	// 판정 범위를 디버그 구체로 그릴지. (맞으면 빨강, 빗나가면 초록) 밸런싱 끝나면 끄기.
	UPROPERTY(EditAnywhere, Category = "MeleeHit") bool bDrawDebug = false;

	// ---- 명중 연출 (비워두면 재생 안 함) ----
	// 맞은 플레이어 화면 흔들림
	UPROPERTY(EditAnywhere, Category = "MeleeHit|FX") TSubclassOf<UCameraShakeBase> HitCameraShake;
	UPROPERTY(EditAnywhere, Category = "MeleeHit|FX", meta = (ClampMin = "0")) float ShakeScale = 1.f;

	// 맞은 위치 이펙트 / 사운드
	UPROPERTY(EditAnywhere, Category = "MeleeHit|FX") TObjectPtr<UFXSystemAsset> HitEffect;
	UPROPERTY(EditAnywhere, Category = "MeleeHit|FX") TObjectPtr<USoundBase> HitSound;
};
