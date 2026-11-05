#pragma once

#include "CoreMinimal.h"
#include "NPCDialogueTypes.generated.h"

// 대사 한 줄에 필요한 정보를 저장하는 구조체
USTRUCT(BlueprintType)
struct FDialogueLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText SpeakerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dialogue")
	FText DialogueText;
};