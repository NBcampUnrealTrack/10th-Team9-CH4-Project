// Copyright Epic Games, Inc. All Rights Reserved.

#include "TheLastPagePlayerController.h"
#include "GameFramework/Pawn.h"
#include "Blueprint/AIBlueprintHelperLibrary.h"
#include "NiagaraSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "TheLastPageCharacter.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "InputAction.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "TheLastPage.h"
#include "Character/DashComponent.h"
#include "Interaction/InteractionComponent.h"


ATheLastPagePlayerController::ATheLastPagePlayerController()
{
	bIsTouch = false;
	bMoveToMouseCursor = false;

	// configure the controller
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Default;
	CachedDestination = FVector::ZeroVector;
	FollowTime = 0.f;
}

void ATheLastPagePlayerController::SetupInputComponent()
{
	// set up gameplay key bindings
	Super::SetupInputComponent();

	// Only set up input on local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(DefaultMappingContext, 0);
		}

		// Set up action bindings
		if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent))
		{
			// Setup mouse input events
			EnhancedInputComponent->BindAction(SetDestinationClickAction, ETriggerEvent::Started, this, &ATheLastPagePlayerController::OnInputStarted);
			EnhancedInputComponent->BindAction(SetDestinationClickAction, ETriggerEvent::Triggered, this, &ATheLastPagePlayerController::OnSetDestinationTriggered);
			EnhancedInputComponent->BindAction(SetDestinationClickAction, ETriggerEvent::Completed, this, &ATheLastPagePlayerController::OnSetDestinationReleased);
			EnhancedInputComponent->BindAction(SetDestinationClickAction, ETriggerEvent::Canceled, this, &ATheLastPagePlayerController::OnSetDestinationReleased);

			// Setup touch input events
			EnhancedInputComponent->BindAction(SetDestinationTouchAction, ETriggerEvent::Started, this, &ATheLastPagePlayerController::OnInputStarted);
			EnhancedInputComponent->BindAction(SetDestinationTouchAction, ETriggerEvent::Triggered, this, &ATheLastPagePlayerController::OnTouchTriggered);
			EnhancedInputComponent->BindAction(SetDestinationTouchAction, ETriggerEvent::Completed, this, &ATheLastPagePlayerController::OnTouchReleased);
			EnhancedInputComponent->BindAction(SetDestinationTouchAction, ETriggerEvent::Canceled, this, &ATheLastPagePlayerController::OnTouchReleased);

			if (IsValid(DashAction))
			{
				EnhancedInputComponent->BindAction(
					DashAction,
					ETriggerEvent::Started,
					this,
					&ATheLastPagePlayerController::HandleDash
				);
			}
			else
			{
				UE_LOG(
					LogTheLastPage,
					Warning,
					TEXT("'%s' 대시 입력 액션이 지정되지 않았습니다."),
					*GetNameSafe(this)
				);
			}
		}
		else
		{
			UE_LOG(LogTheLastPage, Error, TEXT("'%s' Failed to find an Enhanced Input Component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
		}
	}
}

void ATheLastPagePlayerController::OnInputStarted()
{
	if (!IsCharacterDashing())
	{
		StopMovement();
	}
}

void ATheLastPagePlayerController::OnSetDestinationTriggered()
{
	// We flag that the input is being pressed
	FollowTime += GetWorld()->GetDeltaSeconds();
	
	// We look for the location in the world where the player has pressed the input
	FHitResult Hit;
	bool bHitSuccessful = false;
	if (bIsTouch)
	{
		bHitSuccessful = GetHitResultUnderFinger(ETouchIndex::Touch1, ECollisionChannel::ECC_Visibility, true, Hit);
	}
	else
	{
		bHitSuccessful = GetHitResultUnderCursor(ECollisionChannel::ECC_Visibility, true, Hit);
	}

	// If we hit a surface, cache the location
	if (bHitSuccessful)
	{
		CachedDestination = Hit.Location;
	}
	
	// 대시 중이 아닐 때만 일반 이동 입력 적용
	if (!IsCharacterDashing())
	{
		APawn* ControlledPawn = GetPawn();
		if (IsValid(ControlledPawn))
		{
			const FVector WorldDirection =
				(CachedDestination - ControlledPawn->GetActorLocation()).GetSafeNormal();

			ControlledPawn->AddMovementInput(WorldDirection, 1.0f, false);
		}
	}
}

void ATheLastPagePlayerController::OnSetDestinationReleased()
{
	// 대시 중에는 클릭 목적지로 자동 이동하거나 이동 표시를 생성하지 않음
	if (!IsCharacterDashing())
	{
		if (FollowTime <= ShortPressThreshold)
		{
			UAIBlueprintHelperLibrary::SimpleMoveToLocation(
				this,
				CachedDestination
			);

			UNiagaraFunctionLibrary::SpawnSystemAtLocation(
				this,
				FXCursor,
				CachedDestination,
				FRotator::ZeroRotator,
				FVector(1.0f, 1.0f, 1.0f),
				true,
				true,
				ENCPoolMethod::None,
				true
			);
		}
	}

	// 다음 입력을 위해 대시 여부와 관계없이 초기화
	FollowTime = 0.f;
}

// Triggered every frame when the input is held down
void ATheLastPagePlayerController::OnTouchTriggered()
{
	bIsTouch = true;
	OnSetDestinationTriggered();
}

void ATheLastPagePlayerController::OnTouchReleased()
{
	bIsTouch = false;
	OnSetDestinationReleased();
}

// 캐릭터에 장착된 대시 컴포넌트로 커서 방향 대시 요청
void ATheLastPagePlayerController::HandleDash()
{
	APawn* ControlledPawn = GetPawn();
	if (!IsValid(ControlledPawn))
	{
		return;
	}

	// 캐릭터의 상호작용 컴포넌트 찾기
	UInteractionComponent* InteractionComponent =
		ControlledPawn->FindComponentByClass<UInteractionComponent>();

	// 대화 중이라면 Space 키로 다음 대사 진행
	if (IsValid(InteractionComponent) &&
		InteractionComponent->IsDialogueActive())
	{
		InteractionComponent->AdvanceDialogue();
		return;
	}

	// 대화 중이 아니라면 기존 대시 실행
	UDashComponent* DashComponent =
		ControlledPawn->FindComponentByClass<UDashComponent>();

	if (IsValid(DashComponent))
	{
		DashComponent->TryDashForward();
	}
}

// 기존 이동 코드에서 사용할 캐릭터 대시 상태 반환
bool ATheLastPagePlayerController::IsCharacterDashing() const
{
	const APawn* ControlledPawn = GetPawn();
	if (!IsValid(ControlledPawn))
	{
		return false;
	}

	const UDashComponent* DashComponent =
		ControlledPawn->FindComponentByClass<UDashComponent>();

	return IsValid(DashComponent) && DashComponent->IsDashing();
}

