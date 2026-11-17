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