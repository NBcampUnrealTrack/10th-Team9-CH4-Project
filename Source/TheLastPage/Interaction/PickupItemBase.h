#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/InteractableInterface.h"
#include "PickupItemBase.generated.h"

// 스킬북의 세부 종류
UENUM(BlueprintType)
enum class ESkillBookType : uint8
{
	None			UMETA(DisplayName = "없음"),	// 스크롤의 경우에는 스킬이 아니기 때문에 None으로 처리
	Heal			UMETA(DisplayName = "회복"),
	Area			UMETA(DisplayName = "범위"),
	Single			UMETA(DisplayName = "단일"),
	StrongArea		UMETA(DisplayName = "강범위")
};

class USphereComponent;
class UNiagaraComponent;

UCLASS()
class THELASTPAGE_API APickupItemBase : public AActor, public IInteractableInterface
{
	GENERATED_BODY()
	
public:	
	APickupItemBase();

	// 플레이어가 아이템과 상호작용했을 때 실행
	virtual void Interact_Implementation(AActor* Interactor) override;

	// 현재 아이템을 획득할 수 있는지 검사
	virtual bool CanInteract_Implementation(AActor* Interactor) override;

	// 아이템 상호작용 방향의 각도 반환
	virtual float GetInteractionAngle_Implementation() override;

	// 실제 상호작용 허용 거리
	virtual float GetInteractionDistance_Implementation() override;

	// 아이템 상호작용 UI 문구
	virtual FText GetInteractionText_Implementation() override;

	// 외곽선 처리
	virtual bool ShouldShowInteractionOutline_Implementation() override;

	// 상호작용한 책과 겹친 스킬북들을 탐색
	// 아이템 관리 시스템에 획득을 요청하고,
	// 획득에 성공한 책만 월드에서 제거할 예정
	void PickupOverlappingItems();

protected:
	// 블루프린트에서 설정할 수 있는 상호작용 허용 각도
	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	float InteractionAngle = 60.f;

	// 강화서적 상호작용 거리
	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	float InteractionDistance = 160.f;

	// 아이템 루트 컴포넌트
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneComp;

	// 아이템 겹치는 범위 콜리전
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> SphereComp;

	// 아이템 메시 컴포넌트
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> StaticMeshComp;

	// 아이템 이펙트
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UNiagaraComponent> NiagaraComp;

	// 아이템의 스킬북 종류를 저장
	// 블루프린트 클래스별로 기본값 설정 가능
	// None은 스킯구 획득 처리에서 제외
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item")
	ESkillBookType SkillBookType = ESkillBookType::None;
};
