#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MonsterFXLibrary.generated.h"

class UFXSystemAsset;
class USoundBase;
class UCameraShakeBase;

/*
 * 몬스터/보스 공용 이펙트·사운드 재생 함수 모음.
 *
 * - 이펙트 칸은 UFXSystemAsset*(Niagara와 Cascade 파티클의 공통 부모)라서 둘 중 아무거나 넣을 수 있음.
 *   재생할 때 종류를 보고 Niagara / 파티클 함수로 나눠서 부름.
 * - 칸이 비어 있으면 아무것도 하지 않는다. → 에셋이 아직 없어도 코드는 그대로 둬도 됨.
 * - static 함수라서 어디서든 UMonsterFXLibrary::PlayFXAtLocation(...) 한 줄로 쓴다. BP에서도 호출 가능.
*/
UCLASS()
class THELASTPAGE_API UMonsterFXLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// 지정 위치에 이펙트(Niagara 또는 파티클) + 사운드를 한 번 재생.
	UFUNCTION(BlueprintCallable, Category = "Monster|FX", meta = (WorldContext = "WorldContextObject"))
	static void PlayFXAtLocation(const UObject* WorldContextObject, UFXSystemAsset* Effect, USoundBase* Sound,
		FVector Location, FRotator Rotation, float EffectScale = 1.f);

	// 이펙트를 컴포넌트에 "붙여서" 재생한다. (대상이 움직여도 이펙트가 따라감)
	// Location은 월드 좌표. 붙인 뒤에도 그 상대 위치를 유지한다.
	UFUNCTION(BlueprintCallable, Category = "Monster|FX", meta = (WorldContext = "WorldContextObject"))
	static void PlayFXAttached(UObject* WorldContextObject, UFXSystemAsset* Effect, USoundBase* Sound,
		USceneComponent* AttachTo, FVector Location, float Scale = 1.f);

	// Target이 플레이어(PlayerController가 조종 중인 Pawn)면 그 화면을 흔듦. 아니면 무시.
	UFUNCTION(BlueprintCallable, Category = "Monster|FX")
	static void ShakeIfPlayer(AActor* Target, TSubclassOf<UCameraShakeBase> Shake, float Scale = 1.f);

	// 위치 기준으로 주변 플레이어 화면을 흔듦. Inner 안은 최대, Outer 밖은 0 (폭발용)
	UFUNCTION(BlueprintCallable, Category = "Monster|FX", meta = (WorldContext = "WorldContextObject"))
	static void ShakeAtLocation(const UObject* WorldContextObject, TSubclassOf<UCameraShakeBase> Shake,
		FVector Epicenter, float InnerRadius, float OuterRadius);
};