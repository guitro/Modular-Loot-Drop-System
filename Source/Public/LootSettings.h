// Copyright. Loot System.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "LootSettings.generated.h"

class ULootItemPool;

/**
 * Project Settings > Game > Loot System.
 * The place where rarity pools are registered
 */
UCLASS(config = Game, defaultconfig, meta = (DisplayName = "Loot System"))
class LOOTSYSTEM_API ULootSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return FName("Game"); }

	UPROPERTY(EditAnywhere, config, Category = "Pools", meta = (AllowedClasses = "/Script/LootSystem.LootItemPool"))
	TArray<TSoftObjectPtr<ULootItemPool>> ItemPools;

	UPROPERTY(EditAnywhere, config, Category = "Events")
	FGameplayTag DefaultDeathEventTag;

	// Vertical offset applied to the spawn point so pickups don't start clipped into the floor
	// Set to 0 if positioning the mesh above the origin in BP
	UPROPERTY(EditAnywhere, config, Category = "Spawning", meta = (ClampMin = "0.0"))
	float SpawnHeightOffset = 40.0f;

	static const ULootSettings* Get() { return GetDefault<ULootSettings>(); }
};
