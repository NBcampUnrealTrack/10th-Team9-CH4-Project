#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Engine/DataTable.h"
#include "MonsterBase.generated.h"

// 전방 선언: 헤더에서는 포인터로만 쓰므로 include 대신 선언만 해서 컴파일 속도를 아낌.
class AMonsterBase;
class USphereComponent;
class UAnimMontage;
class UBehaviorTree;
class UFXSystemAsset;
class USoundBase;
class UMaterialInterface;
class UDamageType;

/*
 * 몬스터가 죽었을 때 방송(Broadcast)하는 델리게이트.
 * - Dynamic Multicast: 여러 곳에서 동시에 구독할 수 있고, BP에서도 바인딩 가능.
 * - 사용처 예시: 스테이지 클리어 판정(몬스터 전멸 체크), 스포너(남은 수 관리), 퀘스트 카운트 등.
 * - 파라미터로 죽은 몬스터 자신을 넘겨서, 구독하는 쪽이 "누가 죽었는지" 알 수 있게 함.
*/
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMonsterDied, AMonsterBase*, DeadMonster);

// 체력이 바뀔 때 방송. HP바 UI에서 구독. (몬스터, 현재 체력, 최대 체력)
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnMonsterHealthChanged, AMonsterBase*, Monster, float, CurrentHP, float, MaxHP);

// 풀 몬스터가 사망 연출을 마치고 숨겨졌을 때 (풀 관리자가 구독해서 "빈자리"로 처리). C++ 전용
DECLARE_MULTICAST_DELEGATE_OneParam(FOnMonsterReturnedToPool, AMonsterBase*);

USTRUCT(BlueprintType)
struct FMonsterStatRow : public FTableRowBase
{
	GENERATED_BODY()

	// 최대 체력. 스폰 시 CurrentHP가 이 값으로 채워짐. (기획서: 1스테이지 일반 150)
	UPROPERTY(EditAnywhere, BlueprintReadOnly) 
	float MaxHP = 150.f;

	// 공격 1회당 플레이어에게 주는 피해량. (기획서: 1스테이지 일반 50)
	UPROPERTY(EditAnywhere, BlueprintReadOnly) 
	float AttackDamage = 50.f;

	// 공격과 공격 사이 대기 시간(초). BT의 Cooldown/Wait 등에서 사용. (기획서: 1스테이지 일반 2초)
	UPROPERTY(EditAnywhere, BlueprintReadOnly) 
	float AttackInterval = 2.f;

	// 이 거리(2D, cm) 안에 플레이어가 들어오면 공격을 시작. 기획서에 없어서 임의 값.
	UPROPERTY(EditAnywhere, BlueprintReadOnly) 
	float AttackRange = 150.f;

	// 이동 속도. BeginPlay에서 CharacterMovement의 MaxWalkSpeed에 적용된다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly) 
	float MoveSpeed = 300.f;

	// 사망 시 스킬 책(서적) 드랍 확률. 0.0~1.0. (기획서: 일반 0.1 = 10%, 정예 1.0 = 확정)
	UPROPERTY(EditAnywhere, BlueprintReadOnly) 
	float BookDropChance = 0.1f;
};

UCLASS()
class THELASTPAGE_API AMonsterBase : public ACharacter
{
	GENERATED_BODY()

public:
	// 생성자: 컴포넌트 생성, 이동/회전 기본 설정 등 "에디터에서도 보여야 하는" 초기값을 설정함.
	AMonsterBase();

	/*
	 * 언리얼 기본 데미지 함수 오버라이드.
	 * - 플레이어 쪽에서 UGameplayStatics::ApplyDamage(몬스터, 데미지, ...)를 호출하면 여기로 들어옴.
	 * - 체력을 깎고, 남은 체력에 따라 OnHit(피격) 또는 Die(사망)를 호출.
	 * - 반환값: 실제로 적용된 데미지 (이미 죽었으면 0).
	 * ※ 캐릭터 담당이 데미지를 인터페이스 방식으로 주기로 하면 이 부분을 그쪽에 맞춰 바꿈.
	*/
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	// 죽었는지 여부. BT Decorator나 플레이어 타겟팅에서 "죽은 몬스터 무시"할 때 사용.
	UFUNCTION(BlueprintPure, Category = "Monster") 
	bool IsDead() const { return bIsDead; }

	// 현재 체력. HP바 UI 등에서 사용.
	UFUNCTION(BlueprintPure, Category = "Monster") 
	float GetCurrentHP() const { return CurrentHP; }

	// 현재 적용된 스탯 전체. BT Task에서 사거리/공격력/공격 간격을 꺼내 쓸 때 사용.
	UFUNCTION(BlueprintPure, Category = "Monster") 
	const FMonsterStatRow& GetStats() const { return Stats; }

	/*
	 * 다른 액터까지의 수평 거리(Z 무시).
	 * - 탑뷰에서는 키 차이나 바닥 높이 차이 때문에 3D 거리를 쓰면
	 *   "붙어 있는데 사거리 밖"으로 판정되는 버그가 생기기 쉬워서 2D 거리를 사용.
	 * - Other가 nullptr이면 아주 큰 값을 돌려줘서 "사거리 밖"으로 처리되게 함.
	*/
	UFUNCTION(BlueprintPure, Category = "Monster") 
	float GetDistance2DTo(const AActor* Other) const;

	// 이 몬스터가 실행할 Behavior Tree. AI Controller가 빙의할 때 꺼내서 실행함.
	UFUNCTION(BlueprintPure, Category = "Monster") 
	UBehaviorTree* GetBehaviorTree() const { return BehaviorTree; }

	// 지금 사용 중인 공격 몽타주 (PickAttackMontage로 고른 것. 아직 안 골랐으면 기본 AttackMontage)
	UFUNCTION(BlueprintPure, Category = "Monster")
	UAnimMontage* GetAttackMontage() const { return CurrentAttackMontage ? CurrentAttackMontage : AttackMontage; }

	// 이번 공격에 쓸 몽타주를 고른다. (후보가 있으면 그중 랜덤, 없으면 AttackMontage) BT 공격 Task에서 호출
	UAnimMontage* PickAttackMontage();

	// 사망 알림. 다른 클래스에서 OnMonsterDied.AddDynamic(this, &내클래스::함수)로 구독.
	UPROPERTY(BlueprintAssignable, Category = "Monster") 
	FOnMonsterDied OnMonsterDied;

	// 체력 변경 알림. UI: OnHealthChanged에 바인딩 → HP바 갱신
	UPROPERTY(BlueprintAssignable, Category = "Monster") FOnMonsterHealthChanged OnHealthChanged;

	// 최대 체력 / 체력 비율(0~1, 프로그레스바용)
	UFUNCTION(BlueprintPure, Category = "Monster") float GetMaxHP() const { return Stats.MaxHP; }

	UFUNCTION(BlueprintPure, Category = "Monster") float GetHPRatio() const { return Stats.MaxHP > 0.f ? CurrentHP / Stats.MaxHP : 0.f; }

	// ---------------- Object Pooling ----------------
	// 풀에서 꺼낼 때: 위치 이동 + 살아있는 상태로 초기화 + AI 재시작
	void ActivateFromPool(const FVector& Location, const FRotator& Rotation);

	// 풀로 돌려보낼 때: 숨기고 충돌/이동/AI/애니메이션을 모두 멈춤
	void DeactivateToPool();

	// 풀 관리자가 만든 몬스터인지 (true면 죽어도 Destroy되지 않고 재활용)
	void SetPooled(bool bInPooled) { bPooled = bInPooled; }
	bool IsPooled() const { return bPooled; }

	// 풀 안에서 대기 중인지 (= 꺼내 쓸 수 있는지)
	bool IsInPool() const { return bInPool; }

	// 반납 알림. 풀 관리자가 구독한다.
	FOnMonsterReturnedToPool OnReturnedToPool;

protected:
	/*
     *   컴포넌트 초기화가 끝난 직후 호출. BeginPlay보다 먼저 불림.
     * - 몬스터는 이 시점(Super 안)에서 AI Controller가 빙의하고 BT가 시작됨.
     * - 그래서 스탯을 BeginPlay가 아니라 여기서 Super보다 "먼저" 읽어야
     *   컨트롤러/BT가 올바른 스탯(공격 간격 등)을 볼 수 있음.
    */
	virtual void PostInitializeComponents() override;

	/*
	 * 피격 시 호출 (죽지 않았을 때만).
	 * - 기본: 피격 번쩍임 + 피격 몽타주.
	 * - virtual이라 자식에서 오버라이드 가능. (예: 보스는 피격 몽타주 없이 번쩍임만 / 페이즈 체크 추가)
	 *   오버라이드할 때 Super::OnHit(...)를 호출하면 기본 연출은 유지.
	*/
	virtual void OnHit(float Damage, AActor* DamageCauser);

	/*
	 * 체력이 0이 되면 1회 호출.
	 * 순서: 사망 플래그 → 이동/콜리전 끄기 → AI 컨트롤러 분리(BT 정지) → 사망 몽타주
	 *       → 드랍 → 사망 알림 방송 → 일정 시간 뒤 액터 제거.
	 * - Killer: 막타를 친 액터 (킬 카운트 등에 쓸 수 있게 넘겨둠).
	*/
	virtual void Die(AActor* Killer);

	/*
	 * 사망 시 드랍 처리.
	 * - Stats.BookDropChance 확률로 BookDropClass를 몬스터 위치에 스폰함.
	 * - 봉인문 조각은 "스테이지 클리어 시" 드랍이라 여기서 처리하지 않음.
	*/
	virtual void SpawnDrops();

	// StatTable에서 StatRowName 행을 찾아 Stats에 복사하고, 체력/이동 속도를 초기화.
	void LoadStats();

	// 메시 머티리얼의 HitFlash 파라미터를 1로 올렸다가 HitFlashDuration 뒤에 0으로 되돌림.
	void PlayHitFlash();

	// PlayHitFlash의 타이머가 끝나면 호출되어 번쩍임을 끔.
	void ClearHitFlash();

	/*
	 * 마우스 커서 타겟팅 전용 콜리전.
	 * - 탑뷰에서는 몬스터가 작아서 이동용 캡슐만으로는 커서를 올리기 어려움.
	 * - 그래서 캡슐보다 큰 구체를 따로 달고, 커서 판정 채널(Visibility)만 Block.
	 * - 이동/물리 충돌에는 영향을 주지 않는다(QueryOnly + 나머지 채널 Ignore).
	*/
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Monster|Component")
	TObjectPtr<USphereComponent> TargetingCollision;

	// ---------------- AI ----------------

	// 이 몬스터가 쓸 BT 에셋. 자식 BP에서 지정 (근접 = BT_Monster_Melee, 원거리 = BT_Monster_Ranged ...)
	// 컨트롤러는 하나로 공유하고, 몬스터 종류마다 BT만 바꿔 끼우는 구조.
	UPROPERTY(EditDefaultsOnly, Category = "Monster|AI") 
	TObjectPtr<UBehaviorTree> BehaviorTree;

	// ---------------- Stat ----------------

	// 스탯 DataTable + 행 선택. 디테일 패널에서 테이블을 고르면 행 이름이 드롭다운으로 나온다. (오타 방지)
	UPROPERTY(EditDefaultsOnly, Category = "Monster|Stat", meta = (RowType = "/Script/TheLastPage.MonsterStatRow"))
	FDataTableRowHandle StatRow;

	// 실제로 적용 중인 스탯. 게임 중 디테일 패널에서 값 확인용(VisibleInstanceOnly = 수정 불가, 보기만).
	UPROPERTY(VisibleInstanceOnly, Category = "Monster|Stat") 
	FMonsterStatRow Stats;

	// 현재 체력.
	UPROPERTY(VisibleInstanceOnly, Category = "Monster|Stat") 
	float CurrentHP = 0.f;

	// 사망 여부. 죽은 뒤 데미지를 또 받거나 Die가 두 번 불리는 걸 막기.
	UPROPERTY(VisibleInstanceOnly, Category = "Monster|Stat") 
	bool bIsDead = false;

	// ---------------- Animation ----------------

	// 기본 공격 몽타주. 휘두르는 프레임에 AnimNotify(Monster Melee Hit)를 찍어둬야 데미지가 들어감.
	UPROPERTY(EditDefaultsOnly, Category = "Monster|Animation") 
	TObjectPtr<UAnimMontage> AttackMontage;

	// 공격 몽타주 후보. 여러 개 넣으면 공격할 때마다 랜덤으로 고름. (예: 골렘 = 휘두르기 + 로켓 펀치)
	// 비워두면 AttackMontage 하나만 사용 (기존 몬스터는 그대로)
	UPROPERTY(EditDefaultsOnly, Category = "Monster|Animation")
	TArray<TObjectPtr<UAnimMontage>> AttackMontageVariants;

	// 피격 시 재생할 몽타주. 비워두면 재생하지 않음.
	UPROPERTY(EditDefaultsOnly, Category = "Monster|Animation") 
	TObjectPtr<UAnimMontage> HitMontage;

	// 사망 시 재생할 몽타주. 비워두면 재생하지 않음.
	UPROPERTY(EditDefaultsOnly, Category = "Monster|Animation") 
	TObjectPtr<UAnimMontage> DeathMontage;

	// 사망 후 액터가 사라지기까지의 시간(초). 사망 몽타주 길이보다 약간 길게 잡음.
	UPROPERTY(EditDefaultsOnly, Category = "Monster|Animation") 
	float DeathDestroyDelay = 3.f;

	// ---------------- Feedback ----------------
	
	// 탑뷰는 몬스터가 작게 보여서 피격 애니메이션만으로는 맞았는지 잘 안 보임. 그래서 번쩍임을 추가.

	// 피격 시 메시 위에 덮어씌울 오버레이 머티리얼 (M_HitFlash). 에셋 머티리얼을 수정하지 않아도 됨.
	UPROPERTY(EditDefaultsOnly, Category = "Monster|Feedback") 
	TObjectPtr<UMaterialInterface> HitFlashMaterial;

	// 번쩍임 유지 시간(초).
	UPROPERTY(EditDefaultsOnly, Category = "Monster|Feedback")
	float HitFlashDuration = 0.1f;

	// ---- 연출 (비워두면 재생 안 함) ----
	UPROPERTY(EditDefaultsOnly, Category = "Monster|FX", meta = (DisplayName = "Skill Hit Effect"))
	TObjectPtr<UFXSystemAsset> HitEffect;

	UPROPERTY(EditDefaultsOnly, Category = "Monster|FX", meta = (DisplayName = "Skill Hit Sound"))
	TObjectPtr<USoundBase> HitSound;

	// 일반 공격(근접)에 맞았을 때 사운드. 이펙트 없이 소리만 낸다.
	// (스킬에 맞았을 때는 기존 HitEffect + HitSound 사용)
	UPROPERTY(EditDefaultsOnly, Category = "Monster|FX")
	TObjectPtr<USoundBase> BasicHitSound;

	// 이 DamageType(또는 자식)으로 들어온 데미지는 "스킬"로 취급한다.
	// 캐릭터 쪽에서 스킬용 DamageType을 따로 넘겨줄 때 여기에 등록.
	UPROPERTY(EditDefaultsOnly, Category = "Monster|FX")
	TArray<TSubclassOf<UDamageType>> SkillDamageTypes;

	// 피격 이펙트 크기 배율 (몬스터 크기에 맞춰 BP에서 조절)
	UPROPERTY(EditDefaultsOnly, Category = "Monster|FX", meta = (ClampMin = "0.1"))
	float HitEffectScale = 1.f;

	// 플레이어가 이 몬스터를 때렸을 때, 때린 플레이어 화면 흔들림 (손맛용, 아주 약하게)
	UPROPERTY(EditDefaultsOnly, Category = "Monster|FX")
	TSubclassOf<UCameraShakeBase> HitByPlayerCameraShake;

	UPROPERTY(EditDefaultsOnly, Category = "Monster|FX")
	TObjectPtr<UFXSystemAsset> DeathEffect;

	UPROPERTY(EditDefaultsOnly, Category = "Monster|FX")
	TObjectPtr<USoundBase> DeathSound;

	// ---- 피 데칼 (비워두면 안 뿌림) ----
	// 데칼 머티리얼 (Material Domain = Deferred Decal)
	UPROPERTY(EditDefaultsOnly, Category = "Monster|FX|Blood")
	TObjectPtr<UMaterialInterface> BloodDecal;

	// 데칼 크기 (X = 투영 깊이, Y/Z = 가로/세로 반지름, cm)
	UPROPERTY(EditDefaultsOnly, Category = "Monster|FX|Blood")
	FVector BloodDecalSize = FVector(60.f, 60.f, 60.f);

	// 사라지기까지 시간(초). 마지막 30% 동안 서서히 흐려짐
	UPROPERTY(EditDefaultsOnly, Category = "Monster|FX|Blood", meta = (ClampMin = "0.1"))
	float BloodDecalLifeSpan = 8.f;

	// 맞을 때 피가 뿌려질 확률 (0~1)
	UPROPERTY(EditDefaultsOnly, Category = "Monster|FX|Blood", meta = (ClampMin = "0", ClampMax = "1"))
	float HitBloodChance = 1.0f;

	// 죽을 때 데칼 크기 배율
	UPROPERTY(EditDefaultsOnly, Category = "Monster|FX|Blood", meta = (ClampMin = "0"))
	float DeathBloodScale = 2.f;

	// 데칼이 겹칠 때 순서. 보스 텔레그래프(0)보다 아래에 그려지게 음수
	UPROPERTY(EditDefaultsOnly, Category = "Monster|FX|Blood")
	int32 BloodDecalSortOrder = -1;

	// ---------------- Drop ----------------

	// 드랍할 스킬 책 액터 클래스. 오브젝트 담당이 만든 BP를 지정. 비워두면 드랍하지 않음.
	UPROPERTY(EditDefaultsOnly, Category = "Monster|Drop")
	TSubclassOf<AActor> BookDropClass;

	// ---------------- UI ----------------

	// 현재 체력을 OnHealthChanged로 방송. CurrentHP를 바꾼 곳에서 호출한다.
	void BroadcastHealth() { OnHealthChanged.Broadcast(this, CurrentHP, Stats.MaxHP); }

private:

	// 피격 번쩍임을 끄는 타이머 핸들. 연속으로 맞으면 타이머가 갱신되어 번쩍임이 이어짐.
	FTimerHandle HitFlashTimer;

	// 사망 연출이 끝난 뒤 숨기고 반납 알림을 보낸다 (타이머로 호출)
	void ReturnToPool();

	bool bPooled = false;   // 풀 몬스터인지
	bool bInPool = false;   // 지금 풀에서 대기 중인지
	FTimerHandle ReturnToPoolTimer;

	// 처음 충돌 설정을 기억해 두었다가 다시 꺼낼 때 복원 (Die에서 NoCollision으로 바꾸므로)
	ECollisionEnabled::Type DefaultCapsuleCollision = ECollisionEnabled::QueryAndPhysics;
	ECollisionEnabled::Type DefaultTargetingCollision = ECollisionEnabled::QueryOnly;

	// 발밑에 피 데칼을 뿌린다 (SizeScale: 크기 배율)
	void SpawnBloodDecal(float SizeScale);

	// 이번 피격이 스킬인지 (TakeDamage에서 판정 → OnHit에서 사용)
	bool bLastHitWasSkill = false;

	// 스킬 공격인지 판정
	bool IsSkillDamage(const FDamageEvent& DamageEvent, AActor* DamageCauser) const;

	// PickAttackMontage로 고른 이번 공격 몽타주
	UPROPERTY()
	TObjectPtr<UAnimMontage> CurrentAttackMontage;

};
