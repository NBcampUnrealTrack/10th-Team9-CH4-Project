#include "Monster/Common/MonsterFXLibrary.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundBase.h"
#include "Camera/CameraShakeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

void UMonsterFXLibrary::PlayFXAtLocation(const UObject* WorldContextObject, UFXSystemAsset* Effect, USoundBase* Sound,
	FVector Location, FRotator Rotation, float EffectScale)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		return;
	}

	const FVector Scale(EffectScale);

	// 이펙트: 종류에 따라 다른 함수로 재생 (비어 있으면 건너뜀)
	if (UNiagaraSystem* Niagara = Cast<UNiagaraSystem>(Effect))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Niagara, Location, Rotation, Scale);
	}
	else if (UParticleSystem* Particle = Cast<UParticleSystem>(Effect))
	{
		UGameplayStatics::SpawnEmitterAtLocation(World, Particle, FTransform(Rotation, Location, Scale));
	}

	// 사운드 (비어 있으면 건너뜀)
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(World, Sound, Location);
	}
}

void UMonsterFXLibrary::PlayFXAttached(UObject* WorldContextObject, UFXSystemAsset* Effect, USoundBase* Sound, USceneComponent* AttachTo, FVector Location, float Scale)
{
	if (!AttachTo) return;

	const FVector ScaleVec(Scale);

	// 나이아가라 / 캐스케이드 둘 다 지원 (PlayFXAtLocation과 같은 방식)
	if (UNiagaraSystem* NS = Cast<UNiagaraSystem>(Effect))
	{
		// KeepWorldPosition: 지정한 월드 위치에 생성하고, 그 상태로 컴포넌트에 붙인다.
		// bAutoDestroy = true: 재생이 끝나면 컴포넌트가 자동 삭제된다.
		UNiagaraFunctionLibrary::SpawnSystemAttached(NS, AttachTo, NAME_None, Location, FRotator::ZeroRotator,
			ScaleVec, EAttachLocation::KeepWorldPosition, true, ENCPoolMethod::None);
	}
	else if (UParticleSystem* PS = Cast<UParticleSystem>(Effect))
	{
		UGameplayStatics::SpawnEmitterAttached(PS, AttachTo, NAME_None, Location, FRotator::ZeroRotator,
			ScaleVec, EAttachLocation::KeepWorldPosition, true);
	}

	// 사운드는 붙일 필요 없이 그 위치에서 한 번 재생
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(WorldContextObject, Sound, Location);
	}
}

void UMonsterFXLibrary::ShakeIfPlayer(AActor* Target, TSubclassOf<UCameraShakeBase> Shake, float Scale)
{
	const APawn* Pawn = Cast<APawn>(Target);
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!Shake || !PC)
	{
		return;  // 흔들림 미지정 or 플레이어가 아님
	}
	PC->ClientStartCameraShake(Shake, Scale);
}

void UMonsterFXLibrary::ShakeAtLocation(const UObject* WorldContextObject, TSubclassOf<UCameraShakeBase> Shake,
	FVector Epicenter, float InnerRadius, float OuterRadius)
{
	if (!Shake)
	{
		return;
	}
	UGameplayStatics::PlayWorldCameraShake(WorldContextObject, Shake, Epicenter, InnerRadius, OuterRadius);
}