// Copyright. Loot System.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "LootTypes.h"
#include "LootProfile.generated.h"

/**
 * Per-enemy-tier drop behaviour
 * The number of rolls = how many items can drop
 * The weights = how the tier leans
 *
 * Examples:
 *   DA_LootProfile_Common : 1 roll, DropChance 0.7, { Common:80, Rare:20 }
 *   DA_LootProfile_Elite  : 1 roll, DropChance 1.0, { Rare:70, Legendary:30 }
 *   DA_LootProfile_Boss   : 5 rolls -> { Legendary:1 } (guaranteed),
 *                                      { Rare:1 } (guaranteed),
 *                                      3x { Common:40, Rare:40, Legendary:20 }
 */
UCLASS(BlueprintType)
class LOOTSYSTEM_API ULootProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// Each element is one independent drop attempt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
	TArray<FLootRoll> Rolls;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
	bool bPreventDuplicateItems = false;
};
