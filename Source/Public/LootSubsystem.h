// Copyright. Loot System.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "LootTypes.h"
#include "LootSubsystem.generated.h"

class ULootItemPool;
class ULootProfile;
class ALootPickup;

/**
 * World-scoped loot authority
 *
 *   1. ResolveLoot()       - called when an enemy SPAWNS. Rolls the dice, returns what will drop
 *                            The caller then async-loads those assets
 *   2. SpawnResolvedLoot() - called when the enemy DIES. Spawns loot
 */

UCLASS()
class LOOTSYSTEM_API ULootSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Deinitialize() override;

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/**
	 * Roll a profile into a concrete list of drops
	 * Empty return = 0 drops
	 */
	TArray<FResolvedLootDrop> ResolveLoot(const ULootProfile* Profile) const;

	void SpawnResolvedLoot(const TArray<FResolvedLootDrop>& Drops, const FVector& Origin);

	/**
	 * Resolve + spawn immediately loading synchronously
	 * Handy for testing or for cheap enemies you don't want to preload
	 * Prefer the two-phase flow
	 */
	UFUNCTION(BlueprintCallable, Category = "Loot", meta = (WorldContext = "WorldContextObject"))
	void ResolveAndSpawnImmediate(const ULootProfile* Profile, const FVector& Origin);

	const ULootItemPool* GetPoolForRarity(const FGameplayTag& Rarity) const;

protected:
	// Rarity tag -> pool
	UPROPERTY(Transient)
	TMap<FGameplayTag, TObjectPtr<const ULootItemPool>> RarityPools;

private:
	void BuildPoolRegistry();
	bool PickRarity(const FLootRoll& Roll, FGameplayTag& OutRarity) const;
	const FLootItemEntry* PickItem(const FGameplayTag& Rarity, const TSet<FSoftObjectPath>* Exclude) const;
	bool HasAuthority() const;
};
