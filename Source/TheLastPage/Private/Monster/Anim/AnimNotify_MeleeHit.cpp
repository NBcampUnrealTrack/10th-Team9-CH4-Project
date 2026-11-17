#include "Monster/Anim/AnimNotify_MeleeHit.h"

#include "Monster/MonsterBase.h"
#include "Monster/Common/MonsterFXLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"      // ApplyDamage
#include "DrawDebugHelpers.h"

void UAnimNotify_MeleeHit::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	// 노티파이는 몽타주 에디터 미리보기에서도 호출. 이때 Owner는 몬스터가 아니라서 여기서 걸러짐.
	AMonsterBase* Monster = MeshComp ? Cast<AMonsterBase>(MeshComp->GetOwner()) : nullptr;
	if (!Monster || Monster->IsDead())
	{
		return;
	}

	UWorld* World = Monster->GetWorld();
	if (!World)
	{
		return;
	}

	// 판정 위치: 몬스터 앞쪽 ForwardOffset 지점
	const FVector Center = Monster->GetActorLocation() + Monster->GetActorForwardVector() * ForwardOffset;

	// 구체 범위 안의 Pawn 타입 오브젝트를 전부 찾음. (플레이어 캡슐의 오브젝트 타입 = Pawn)
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MonsterMeleeHit), false, Monster);  // 자기 자신은 제외
	FCollisionObjectQueryParams ObjectParams(ECC_Pawn);
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, ObjectParams,
		FCollisionShape::MakeSphere(Radius), Params);

	// 한 액터의 여러 컴포넌트가 겹쳐도 데미지는 한 번만 주기 위해 TSet으로 중복 제거
	TSet<AActor*> HitActors;
	const float Damage = Monster->GetStats().AttackDamage * DamageMultiplier;

	for (const FOverlapResult& Result : Overlaps)
	{
		AActor* HitActor = Result.GetActor();

		// 비어 있거나, 다른 몬스터(아군 피해 방지)거나, 이미 때린 대상이면 건너뜀
		if (!HitActor || HitActor->IsA<AMonsterBase>() || HitActors.Contains(HitActor))
		{
			continue;
		}
		HitActors.Add(HitActor);

		// 언리얼 기본 데미지 시스템으로 전달 → 플레이어 쪽 TakeDamage가 받음.
		UGameplayStatics::ApplyDamage(HitActor, Damage, Monster->GetController(), Monster, UDamageType::StaticClass());

		// 명중 연출: 맞은 대상 위치에 이펙트/사운드 + 플레이어면 화면 흔들림
		UMonsterFXLibrary::PlayFXAtLocation(Monster, HitEffect, HitSound, HitActor->GetActorLocation(), FRotator::ZeroRotator);
		UMonsterFXLibrary::ShakeIfPlayer(HitActor, HitCameraShake, ShakeScale);
	}

#if ENABLE_DRAW_DEBUG
	if (bDrawDebug)
	{
		// 맞은 대상이 있으면 빨강, 없으면 초록. 0.5초 동안 표시.
		const FColor Color = HitActors.Num() > 0 ? FColor::Red : FColor::Green;
		DrawDebugSphere(World, Center, Radius, 12, Color, false, 0.5f);
	}
#endif
}