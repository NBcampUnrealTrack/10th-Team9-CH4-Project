#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/InteractableInterface.h"
#include "PickupItemBase.generated.h"

// 아이템의 큰 분류
UENUM(BlueprintType)
enum class EPickupItemType : uint8
{
	SkillBook,
	SealScroll
};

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

protected:
	// 블루프린트에서 설정할 수 있는 상호작용 허용 각도
	UPROPERTY(EditDefaultsOnly, Category = "Interaction")
	float InteractionAngle = 180.f;

	// 아이템 루트 컴포넌트
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneComp;

	// 아이템 메시 컴포넌트
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> StaticMeshComp;

	// 자신이 어떤 아이템인지 기억하기 위한 멤버 변수 ItemType과 SkillBookType이다.
	// 블루프린트 클래스의 기본값에서 설정 가능하게 만들었다.
	// 아이템의 종류 (스킬북 / 봉인문 스크롤)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item")
	EPickupItemType ItemType = EPickupItemType::SkillBook;
	// 스킬북의 종류 (회복 / 범위 / 단일 / 강범위)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Item")
	ESkillBookType SkillBookType = ESkillBookType::None;
};
