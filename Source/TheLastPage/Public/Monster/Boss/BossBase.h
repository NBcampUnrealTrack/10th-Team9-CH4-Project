#pragma once

#include "CoreMinimal.h"
#include "Monster/MonsterBase.h"
#include "BossBase.generated.h"

class USkeletalMeshComponent;
class UDamageAuraComponent;

// 보스 페이즈
UENUM(BlueprintType)
enum class EBossPhase : uint8
{
	Phase1,      // 지팡이: 탄막 / 줄무늬 / 흡입
	Transition,  // 2페이즈 변신 중 (무적)
	Phase2,      // 낫(부유): 피자 / 안전지대 / 줄무늬
	Phase3       // 체력 1: 무적 + 자폭 발악기 → 사망
};

// 페이즈가 바뀔 때 방송. 보스 HP바 UI, 연출 등에서 구독
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBossPhaseChanged, EBossPhase, NewPhase);

/**
 * 보스 공통 베이스.
 * 몬스터 기능(스탯, 피격, 사망, 드랍)은 AMonsterBase에서 물려받고,
 * 여기서는 보스만의 기능인 "무기 2종"과 "페이즈 관리"만 다룸.
 *
 * [페이즈 규칙]
 * - 3페이즈 전에는 체력이 1 밑으로 내려가지 않음. (발악기가 반드시 나오게)
 * - Transition / Phase3 동안은 무적. (SetCanBeDamaged는 "사망" 전용 규칙이라 쓰지 않음)
 * - 패턴 실행은 BT 담당. 보스는 페이즈만 바꾸고 BB(BossPhase)와 델리게이트로 알림.
 */
UCLASS()
class THELASTPAGE_API ABossBase : public AMonsterBase
{
	GENERATED_BODY()

public:
	ABossBase();

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
		AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintPure, Category = "Boss") EBossPhase GetPhase() const { return Phase; }

	// 지금 무적인지 (변신 중 / 발악기 중)
	UFUNCTION(BlueprintPure, Category = "Boss") bool IsInvincible() const
	{
		return Phase == EBossPhase::Transition || Phase == EBossPhase::Phase3;
	}

	// 변신 연출(Phase2_Enter)이 끝났을 때 호출 → Phase2 확정. (BT Task나 몽타주 노티파이에서)
	UFUNCTION(BlueprintCallable, Category = "Boss") void FinishPhaseTransition();

	// 발악기(자폭)가 끝났을 때 호출 → 보스 사망. (자폭 패턴 Task에서)
	UFUNCTION(BlueprintCallable, Category = "Boss") void FinishDesperation();

	// 무기 교체. true = 낫, false = 지팡이. 변신 몽타주 중간(노티파이)에서 호출
	UFUNCTION(BlueprintCallable, Category = "Boss") void SetScytheEquipped(bool bScythe);

	// 페이즈 변경 알림
	UPROPERTY(BlueprintAssignable, Category = "Boss") FOnBossPhaseChanged OnBossPhaseChanged;

	// 몸 몽타주와 낫 몽타주를 "동시에, 같은 속도로" 재생함.
	// 낫이 손을 떠나는 시전 동작(CastRelease 등)용. 반환값: 몸 몽타주 재생 길이(초)
	UFUNCTION(BlueprintCallable, Category = "Boss|Animation")
	float PlayCastMontage(UAnimMontage* BodyMontage, UAnimMontage* WeaponMontage, float PlayRate = 1.f);

	// 시전 몽타주를 몸/낫 둘 다 같은 블렌드로 멈춤. (패턴 중단, 페이즈 전환 등)
	UFUNCTION(BlueprintCallable, Category = "Boss|Animation")
	void StopCastMontage(float BlendOutTime = 0.25f);

	// [테스트용] 페이즈와 상관없이 즉시 사망. 플레이 중에 아웃라이너에서 보스를 선택하면 Details에 버튼이 생김.
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Boss|Debug")
	void DebugKill();

protected:
	virtual void BeginPlay() override;

	// 페이즈를 바꾸고, BB와 델리게이트로 알림. 페이즈는 반드시 이 함수로만 바꿈.
	void SetPhase(EBossPhase NewPhase);

	// 지팡이 메시 (1페이즈)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss|Component")
	TObjectPtr<USkeletalMeshComponent> StaffMesh;

	// 낫 메시 (2페이즈~)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss|Component")
	TObjectPtr<USkeletalMeshComponent> ScytheMesh;

	// 이 비율 이하로 체력이 떨어지면 2페이즈로 (0.5 = 50%)
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Phase", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Phase2HPRatio = 0.5f;

	// 현재 페이즈
	UPROPERTY(VisibleInstanceOnly, Category = "Boss|Phase")
	EBossPhase Phase = EBossPhase::Phase1;

	// 상시 독 장판. 1~3페이즈 내내 켜져 있고, 보스가 죽으면 꺼짐.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss|Component")
	TObjectPtr<UDamageAuraComponent> PoisonAura;

	// 사망 시 독 장판을 끄고 부모(MonsterBase)의 사망 처리를 이어감.
	virtual void Die(AActor* Killer) override;
};
