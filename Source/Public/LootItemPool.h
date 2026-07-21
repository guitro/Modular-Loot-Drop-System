// Copyright. Loot System.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "LootTypes.h"
#include "LootItemPool.generated.h"

/**
 * A global pool of items for ONE rarity. Shared by every enemy in the game
 * Create one asset per rarity: DA_LootPool_Common, DA_LootPool_Rare, DA_LootPool_Legendary, etc
 *
 * Adding a new rarity = new tag + new pool asset + register it in Project Settings > Loot System
 */
UCLASS(BlueprintType)
class LOOTSYSTEM_API ULootItemPool : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (Categories = "Loot.Rarity"))
	FGameplayTag Rarity;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (TitleProperty = "PickupClass"))
	TArray<FLootItemEntry> Items;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
