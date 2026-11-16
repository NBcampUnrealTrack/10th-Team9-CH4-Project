#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/InteractableInterface.h"
#include "SkillUpgradeDesk.generated.h"

class UBoxComponent;
enum class ESkillBookType : uint8;
enum class EPlayerSkill : uint8;

USTRUCT(BlueprintType)
struct FSkillUpgradeInfo
{
	// USTRUCT로 선언한 구조체는 GENERATED_BODY가 있어야 한다.
	GENERATED_BODY()

	// 현재 강화 레벨
	UPROPERTY(BlueprintReadOnly, Category = "Upgrade")
	int32 CurrentLevel = 0;

	// 다음 강화에 필요한 스킬북 권수
	UPROPERTY(BlueprintReadOnly, Category = "Upgrade")
	int32 RequiredCount = 0;

	// 현재 보유한 스킬북 권수
	UPROPERTY(BlueprintReadOnly, Category = "Upgrade")
	int32 OwnedCount = 0;

	// 강화 활성화
	UPROPERTY(BlueprintReadOnly, Category = "Upgrade")
	bool bCanUpgrade = false;

	// 메인 퀘스트 진행으로 해당 스킬이 해금되었는지 여부
	UPROPERTY(BlueprintReadOnly, Category = "Upgrade")
	bool bIsUnlocked = false;
};

UCLASS()
class THELASTPAGE_API ASkillUpgradeDesk : public AActor, public IInteractableInterface
{
	GENERATED_BODY()
	
public:	
	ASkillUpgradeDesk();

	// 강화 데스크와 상호작용했을 때 실행
	virtual void Interact_Implementation(AActor* Interactor) override;

	// 강화 데스크와 상호작용 가능한지 검사
	virtual bool CanInteract_Implementation(AActor* Interactor) override;

	// 상호작용 허용 각도 반환
	virtual float GetInteractionAngle_Implementation() override;

	// 상호작용 허용 거리
	virtual float GetInteractionDistance_Implementation() override;

	// 상호작용 UI 문구(스킬 강화)
	virtual FText GetInteractionText_Implementation() override;

	// 외곽선 표시
	virtual bool ShouldShowInteractionOutline_Implementation() override;

	// 플레이어 스킬에 대응하는 스킬북 종류 반환
	ESkillBookType GetRequiredBookType(EPlayerSkill Skill);

	// 현재 강화 레벨을 기준으로 다음 강화에 필요한 스킬북 수량 반환
	int32 GetRequiredBookCount(int32 CurrentLevel);

	// 선택한 스킬의 강화 실행 및 성공 여부 반환
	UFUNCTION(BlueprintCallable)
	bool TryUpgradeSkill(EPlayerSkill Skill);

	// UI에서 참조용 함수
	UFUNCTION(BlueprintCallable)
	FSkillUpgradeInfo GetSkillUpgradeInfo(EPlayerSkill Skill);

	UFUNCTION()
	void OnBoxBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,	// 이벤트가 발생한 내 컴포넌트(BoxComp)
		AActor* OtherActor,							// 박스에 들어온 액터
		UPrimitiveComponent* OtherComp,				// 상대 액터에서 겹친 컴포넌트
		int32 OtherBodyIndex,						// 상대 컴포넌트의 물리 바디 인덱스
		bool bFromSweep,							// 이동 중 Sweep 검사로 겹침이 발생했는지
		const FHitResult& SweepResult				// Sweep으로 감지한 충돌 정보
	);

	UFUNCTION()
	void OnBoxEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex
	);

protected:
	virtual void BeginPlay() override;

protected:
	// 블루프린트에서 설정할 수 있는 상호작용 허용 각도
	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	float InteractionAngle = 90.f;

	// 상호작용 거리
	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	float InteractionDistance = 250.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> BoxComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> StaticMeshComp;
};
