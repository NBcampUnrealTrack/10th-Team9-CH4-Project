#pragma once

#include "CoreMinimal.h"
#include "Monster/MonsterBase.h"
#include "BossBase.generated.h"

class ABossArena;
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

// 보스가 쓸 수 있는 패턴 목록. BT의 Blackboard 키(BossPattern)에도 이 enum이 들어감.
UENUM(BlueprintType)
enum class EBossPattern : uint8
{
	None,          // 선택된 패턴 없음 (쓸 수 있는 패턴이 없을 때)
	Stripes,       // ⑤ 줄무늬 (가로/세로 띠 번갈아)
	Barrage,       // ② 기관총 + 원형 탄막
	Pull,          // ⑦ 끌어당기기 (독 장판 쪽으로)
	Pizza,         // ③ 피자 (4방향 부채꼴 순차)
	SafeZone,      // ④ 전체 공격 + 작은 안전지대
	SelfDestruct   // ⑥ 자폭 (3페이즈 전용)
};

// 패턴 테이블 한 줄. "어느 페이즈에서, 얼마나 자주, 몇 초마다" 쓸 수 있는지.
// 같은 패턴을 여러 페이즈에서 쓰고 싶으면 줄을 하나 더 추가함. (예: 줄무늬 → Phase1 줄 + Phase2 줄)
USTRUCT(BlueprintType)
struct FBossPatternEntry
{
	GENERATED_BODY()

	// 어떤 패턴인지
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern")
	EBossPattern Pattern = EBossPattern::None;

	// 이 패턴을 쓸 수 있는 페이즈
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern")
	EBossPhase Phase = EBossPhase::Phase1;

	// 뽑힐 확률 가중치. 2면 1인 패턴보다 두 배 자주 나온다. 0이면 안 나옴.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern", meta = (ClampMin = "0"))
	float Weight = 1.f;

	// 한 번 쓰고 나서 다시 뽑히기까지 기다릴 시간(초)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern", meta = (ClampMin = "0"))
	float Cooldown = 0.f;

	// 이 패턴의 시전 동작 (몸). 비우면 동작 없이 패턴만 실행
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern|Animation")
	TObjectPtr<UAnimMontage> BodyMontage;

	// 낫 몽타주 (2페이즈 _Weapon 짝). 지팡이 패턴이나 낫이 손에 붙어 있는 동작은 비워둠
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern|Animation")
	TObjectPtr<UAnimMontage> WeaponMontage;

	// 재생 속도. 패턴 타이밍에 맞출 때 조절
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pattern|Animation", meta = (ClampMin = "0.1"))
	float MontagePlayRate = 1.f;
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

	// 현재 페이즈에서 쓸 수 있는 패턴 중 하나를 가중치 랜덤으로 뽑음.
	// 쿨타임 중인 패턴은 제외하고, 후보가 2개 이상이면 직전 패턴도 제외함(같은 패턴 연속 방지).
	// 뽑을 게 없으면 None을 반환함. (BT Task에서 호출)
	EBossPattern SelectNextPattern();

	// 방금 뽑힌 패턴(테이블 줄)의 시전 몽타주를 재생. 패턴 Task 시작 시 호출. 반환: 재생 길이(없으면 0)
	float PlayCurrentPatternMontage();

	// public: 보스 방 (패턴 Task에서 사용). 없으면 nullptr.
	ABossArena* GetArena() const { return Arena; }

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

	// 2페이즈(부유) 이동 속도(cm/s). 1페이즈는 스탯의 MoveSpeed를 쓴다.
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Phase", meta = (ClampMin = "0"))
	float Phase2MoveSpeed = 200.f;

	// 현재 페이즈
	UPROPERTY(VisibleInstanceOnly, Category = "Boss|Phase")
	EBossPhase Phase = EBossPhase::Phase1;

	// 상시 독 장판. 1~3페이즈 내내 켜져 있고, 보스가 죽으면 꺼짐.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss|Component")
	TObjectPtr<UDamageAuraComponent> PoisonAura;

	// 사망 시 독 장판을 끄고 부모(MonsterBase)의 사망 처리를 이어감.
	virtual void Die(AActor* Killer) override;

	// 패턴 테이블. BP 디테일 패널에서 줄을 추가하고 페이즈/가중치/쿨타임을 설정함.
	UPROPERTY(EditAnywhere, Category = "Boss|Pattern")
	TArray<FBossPatternEntry> PatternTable;

	// protected: 이 보스가 싸우는 방. 레벨에 놓은 보스는 디테일에서 스포이드로 지정.
	// 비워두면 BeginPlay에서 레벨의 첫 번째 BossArena를 자동으로 찾음.
	UPROPERTY(EditInstanceOnly, Category = "Boss")
	TObjectPtr<ABossArena> Arena;

private:
	// PatternTable[i]를 다시 쓸 수 있게 되는 시각(게임 시간, 초). 인덱스는 PatternTable과 같다.
	TArray<float> PatternReadyTime;

	// 직전에 쓴 패턴 (연속 방지용)
	EBossPattern LastPattern = EBossPattern::None;

	// 마지막으로 뽑힌 PatternTable 인덱스 (몽타주 재생용)
	int32 CurrentEntryIndex = INDEX_NONE;
};

