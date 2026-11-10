#include "Monster/Boss/BossBase.h"

#include "Monster/AI/MonsterAIController.h"   // BB 키 이름
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Monster/Pattern/DamageAuraComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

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
	Die(nullptr);
}

void ABossBase::SetPhase(EBossPhase NewPhase)
{
	Phase = NewPhase;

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
	if (WeaponMontage)
	{
		if (UAnimInstance* WeaponAnim = ScytheMesh->GetAnimInstance())
		{
			WeaponAnim->Montage_Play(WeaponMontage, PlayRate);
		}
	}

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
	Die(nullptr);   // 독 장판 끄기 → 드랍 → OnMonsterDied 방송까지 실제 사망과 똑같이 진행
}