// Copyright. Loot System.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "LootTypes.generated.h"

class ALootPickup;

/**
 * A single item living inside a rarity pool
 * Weight is relative to the other entries in the same pool (not across pools)
 */
USTRUCT(BlueprintType)
struct FLootItemEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot")
	TSoftClassPtr<ALootPickup> PickupClass;

	// Relative weight within this rarity pool. 0 = never picked
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0.0"))
	float Weight = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "1"))
	int32 MinQuantity = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "1"))
	int32 MaxQuantity = 1;

	bool IsValidEntry() const
	{
		return !PickupClass.IsNull() && Weight > 0.0f;
	}
};

/**
 * One drop attempt
 * A profile is just a list of these
 *  - DropChance decides whether the roll produces anything at all.
 *  - RarityWeights decides WHICH rarity pool it pulls from.
 *
 * Lock a roll to a single rarity { Loot.Rarity.Legendary : 1.0 } for a guaranteed drop
 */
USTRUCT(BlueprintType)
struct FLootRoll
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DropChance = 1.0f;

	// Rarity tag -> relative weight
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loot", meta = (Categories = "Loot.Rarity"))
	TMap<FGameplayTag, float> RarityWeights;
};

/**
 * The outcome of a resolved roll
 * Item waiting to be spawned
 * Produced at enemy spawn time, consumed at enemy death time
 */
USTRUCT()
struct FResolvedLootDrop
{
	GENERATED_BODY()

	UPROPERTY()
	TSoftClassPtr<ALootPickup> PickupClass;

	UPROPERTY()
	FGameplayTag RarityTag;

	UPROPERTY()
	int32 Quantity = 1;
};
