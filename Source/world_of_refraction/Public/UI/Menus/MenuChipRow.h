
#pragma once

#include "CoreMinimal.h"

class UBorder;
class UTextBlock;

namespace WoRMenuStyle
{
	struct FChipState
	{
		FText Name;
		bool bGreyed = false;
		FText Note;
	};

	struct FChipRow
	{
		TArray<TWeakObjectPtr<UBorder>> Chips;
		TArray<TWeakObjectPtr<UTextBlock>> Labels;
		TArray<TWeakObjectPtr<UTextBlock>> Notes;
	};
}
