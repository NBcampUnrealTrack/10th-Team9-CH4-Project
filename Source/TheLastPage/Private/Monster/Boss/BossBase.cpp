#include "Monster/Boss/BossBase.h"

#include "Monster/AI/MonsterAIController.h"   // BB 키 이름
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Monster/Pattern/DamageAuraComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Monster/Boss/BossArena.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"                     // TActorIterator

ABossBase::ABossBase()
{
	// 무기 메시 2개. 몸 메시(GetMesh)의 자식이라 위치/크기도 같이 따라감.
	StaffMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("StaffMesh"));
	StaffMesh->SetupAttachment(GetMesh());
	// 무기는 판정용 아님 (판정은 패턴/텔레그래프)
	StaffMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);  

	ScytheMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ScytheMesh"));
	ScytheMesh->SetupAttachment(GetMesh());
	ScytheMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// 상시 독 장판. 보스 중심(캡슐)에 붙어서 같이 움직인다.
	PoisonAura = CreateDefaultSubobject<UDamageAuraComponent>(TEXT("PoisonAura"));
	PoisonAura->SetupAttachment(RootComponent);

	// 바닥 데칼(독 장판, 텔레그래프)이 보스 몸과 무기에 묻어서 칠해지지 않게
	GetMesh()->SetReceivesDecals(false);
	StaffMesh->SetReceivesDecals(false);
	ScytheMesh->SetReceivesDecals(false);
}

void ABossBase::BeginPlay()
{
	Super::BeginPlay();

	// 지팡이: 몸 포즈를 그대로 따라감 (지팡이 전용 동작이 없어서 Leader Pose로 충분)
	StaffMesh->SetLeaderPoseComponent(GetMesh());

	// 낫: Leader Pose를 쓰지 않음.
	// 낫은 ABP_Scythe(Copy Pose From Mesh + Slot)로 평소엔 몸을 따라가고,
	// 시전 중에는 낫 전용 몽타주(_Weapon)로 손을 떠나 따로 움직일 수 있어야 하기 때문.
	// (Leader Pose가 켜져 있으면 낫 자신의 ABP가 무시됨.)

	// 몸 메시가 먼저 애니메이션을 계산한 뒤에 낫이 복사하도록 순서를 보장
	ScytheMesh->AddTickPrerequisiteComponent(GetMesh());

	// 시작은 1페이즈: 지팡이만
	SetScytheEquipped(false);
	SetPhase(EBossPhase::Phase1);

	// 패턴 쿨타임 기록 초기화. 처음엔 모든 패턴을 바로 쓸 수 있다(0초).
	PatternReadyTime.Init(0.f, PatternTable.Num());

	// 방이 지정 안 됐으면 레벨에서 찾음. (스폰된 보스도 동작하게)
	if (!Arena)
	{
		for (TActorIterator<ABossArena> It(GetWorld()); It; ++It)
		{
			Arena = *It;
			break;
		}
	}
	if (!Arena)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Boss] BossArena가 레벨에 없음. 방 기준 패턴은 실행되지 않음"));
	}
}

float ABossBase::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	// 1. 무적 페이즈면 데미지 무시
	if (IsInvincible() || IsDead())
	{
		return 0.f;
	}

	// 2. 3페이즈 전에는 체력이 1 밑으로 내려가지 않게 데미지를 잘라냄.
	//    (예: 체력 30에 데미지 100 → 29만 적용해서 체력 1)
	const float Allowed = FMath::Min(DamageAmount, CurrentHP - 1.f);
	if (Allowed <= 0.f)
	{
		return 0.f;
	}

	// 3. 실제 체력 감소 / 피격 연출은 부모(MonsterBase)가 처리
	const float Actual = Super::TakeDamage(Allowed, DamageEvent, EventInstigator, DamageCauser);

	// 4. 페이즈 전환 체크
	if (Phase == EBossPhase::Phase1 && CurrentHP <= Stats.MaxHP * Phase2HPRatio)
	{
		SetPhase(EBossPhase::Transition);   // → BT가 변신 몽타주 재생
	}
	else if (Phase == EBossPhase::Phase2 && CurrentHP <= 1.f)
	{
		SetPhase(EBossPhase::Phase3);       // → BT가 자폭 발악기 실행
	}

	return Actual;
}

void ABossBase::FinishPhaseTransition()
{
	if (Phase != EBossPhase::Transition) return;

	SetScytheEquipped(true);  // 노티파이를 놓쳤어도 낫으로 확정

	// 1페이즈에서 한 방에 체력 1까지 떨어진 경우 → 2페이즈를 건너뛰고 바로 발악기
	SetPhase(CurrentHP <= 1.f ? EBossPhase::Phase3 : EBossPhase::Phase2);
}

void ABossBase::FinishDesperation()
{
	if (Phase != EBossPhase::Phase3) return;

	// 발악기가 끝나면 스스로 사망 (MonsterBase의 사망 처리: 드랍, OnMonsterDied 방송 등)
	CurrentHP = 0.f;
	BroadcastHealth();
	Die(nullptr);
}

void ABossBase::SetPhase(EBossPhase NewPhase)
{
	Phase = NewPhase;

	// 페이즈별 이동 속도
	if (NewPhase == EBossPhase::Phase2)
	{
		GetCharacterMovement()->MaxWalkSpeed = Phase2MoveSpeed;
	}

	// BT가 볼 수 있게 BB에 기록 (BB에 BossPhase 키가 없으면 그냥 무시됨)
	if (AAIController* AIC = Cast<AAIController>(GetController()))
	{
		if (UBlackboardComponent* BB = AIC->GetBlackboardComponent())
		{
			BB->SetValueAsEnum(AMonsterAIController::Key_BossPhase, static_cast<uint8>(NewPhase));
		}
	}

	OnBossPhaseChanged.Broadcast(NewPhase);
	UE_LOG(LogTemp, Log, TEXT("%s: Phase -> %d"), *GetName(), static_cast<int32>(NewPhase));
}

void ABossBase::SetScytheEquipped(bool bScythe)
{
	// 하나만 보이게 (둘 다 켜면 손잡이가 겹쳐서 깜빡임)
	StaffMesh->SetVisibility(!bScythe);
	ScytheMesh->SetVisibility(bScythe);
}

float ABossBase::PlayCastMontage(UAnimMontage* BodyMontage, UAnimMontage* WeaponMontage, float PlayRate)
{
	float Duration = 0.f;

	// 몸: ABP_Librarian의 DefaultSlot에서 재생
	if (BodyMontage)
	{
		if (UAnimInstance* BodyAnim = GetMesh()->GetAnimInstance())
		{
			Duration = BodyAnim->Montage_Play(BodyMontage, PlayRate);
		}
	}

	// 낫: ABP_Scythe의 DefaultSlot에서 같은 프레임에 같은 속도로 재생
	// → 손을 펼치는 구간에서 낫은 자기 애니메이션대로 공중에 떠 있음.
	// (WeaponMontage가 비어 있으면 = 지팡이 패턴 등 → 낫은 손을 그대로 따라감)
	if (WeaponMontage && ScytheMesh) 
	{
		if (UAnimInstance* WeaponAnim = ScytheMesh->GetAnimInstance())
		{
			WeaponAnim->Montage_Play(WeaponMontage, PlayRate);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[Boss] 몽타주 재생: %s / %s (%.2f초)"),
		BodyMontage ? *BodyMontage->GetName() : TEXT("없음"),
		WeaponMontage ? *WeaponMontage->GetName() : TEXT("없음"),
		Duration);

	return Duration;
}

void ABossBase::StopCastMontage(float BlendOutTime)
{
	// 몸과 낫을 같은 시간에 같이 멈춰야 낫이 손에서 어긋나지 않음.
	if (UAnimInstance* BodyAnim = GetMesh()->GetAnimInstance())
	{
		BodyAnim->Montage_Stop(BlendOutTime);
	}
	if (UAnimInstance* WeaponAnim = ScytheMesh->GetAnimInstance())
	{
		WeaponAnim->Montage_Stop(BlendOutTime);
	}
}

void ABossBase::Die(AActor* Killer)
{
	// 죽으면 독 장판부터 끈다. (시체 옆에서 계속 데미지를 받으면 안 되니까)
	if (PoisonAura)
	{
		PoisonAura->SetAuraActive(false);
	}

	// 나머지 사망 처리(콜리전 끄기, 드랍, OnMonsterDied 방송 등)는 부모가 함.
	Super::Die(Killer);
}

void ABossBase::DebugKill()
{
	if (IsDead()) return;
	CurrentHP = 0.f;
	BroadcastHealth();
	Die(nullptr);   // 독 장판 끄기 → 드랍 → OnMonsterDied 방송까지 실제 사망과 똑같이 진행
}

EBossPattern ABossBase::SelectNextPattern()
{
	const UWorld* World = GetWorld();
	if (!World || IsDead())
	{
		return EBossPattern::None;
	}
	// ※ IsInvincible()로 막으면 안 됨. Phase3(무적)에서도 자폭 패턴을 뽑아야 하기 때문.
	//   Transition 페이즈는 테이블에 줄이 없으니 자연스럽게 None이 나옴.

	// 안전장치: 테이블 크기와 쿨타임 배열 크기가 다르면 다시 맞춤.
	if (PatternReadyTime.Num() != PatternTable.Num())
	{
		PatternReadyTime.Init(0.f, PatternTable.Num());
	}

	const float Now = World->GetTimeSeconds();  // 게임 시간(일시정지하면 같이 멈춤)

	// 1. 후보 모으기: 현재 페이즈 + 가중치 > 0 + 쿨타임 끝난 줄
	TArray<int32> Candidates;  // PatternTable의 인덱스를 담음
	for (int32 i = 0; i < PatternTable.Num(); ++i)
	{
		const FBossPatternEntry& Entry = PatternTable[i];
		if (Entry.Pattern == EBossPattern::None || Entry.Phase != Phase || Entry.Weight <= 0.f)
		{
			continue;
		}
		if (Now < PatternReadyTime[i])
		{
			continue;  // 아직 쿨타임 중
		}
		Candidates.Add(i);
	}

	// 2. 같은 패턴 연속 방지: 직전 패턴을 뺀 목록이 비어 있지 않을 때만 뺌.
	//    (후보가 직전 패턴 하나뿐이면 어쩔 수 없이 그걸 다시 씀)
	TArray<int32> WithoutLast = Candidates.FilterByPredicate([this](int32 Index)
		{
			return PatternTable[Index].Pattern != LastPattern;
		});
	if (WithoutLast.Num() > 0)
	{
		Candidates = MoveTemp(WithoutLast);
	}

	if (Candidates.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Boss] 사용할 수 있는 패턴 없음 (Phase: %s)"),
			*UEnum::GetValueAsString(Phase));
		return EBossPattern::None;
	}

	// 3. 가중치 랜덤
	//    예) 줄무늬 2, 탄막 1 → 합계 3 → 0~3 사이에서 뽑아 0~2면 줄무늬, 2~3이면 탄막
	float TotalWeight = 0.f;
	for (int32 Index : Candidates)
	{
		TotalWeight += PatternTable[Index].Weight;
	}

	float Roll = FMath::FRandRange(0.f, TotalWeight);
	int32 Chosen = Candidates.Last();  // 부동소수 오차 대비 기본값
	for (int32 Index : Candidates)
	{
		Roll -= PatternTable[Index].Weight;
		if (Roll <= 0.f)
		{
			Chosen = Index;
			break;
		}
	}

	// 4. 기록: 쿨타임 시작 + 직전 패턴 저장
	const FBossPatternEntry& Picked = PatternTable[Chosen];
	PatternReadyTime[Chosen] = Now + Picked.Cooldown;
	LastPattern = Picked.Pattern;
	CurrentEntryIndex = Chosen;

	UE_LOG(LogTemp, Log, TEXT("[Boss] 패턴 선택: %s (Phase: %s, 후보 %d개)"),
		*UEnum::GetValueAsString(Picked.Pattern), *UEnum::GetValueAsString(Phase), Candidates.Num());

	return Picked.Pattern;
}

float ABossBase::PlayCurrentPatternMontage()
{
	if (!PatternTable.IsValidIndex(CurrentEntryIndex))
	{
		return 0.f;
	}

	const FBossPatternEntry& Entry = PatternTable[CurrentEntryIndex];
	if (!Entry.BodyMontage)
	{
		return 0.f;  // 몽타주 미지정 → 동작 없이 진행
	}

	// 몸 + 낫(있으면) 동시에, 같은 속도로
	return PlayCastMontage(Entry.BodyMontage, Entry.WeaponMontage, Entry.MontagePlayRate);
}