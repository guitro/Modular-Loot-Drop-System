// Copyright. Loot System.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Engine/StreamableManager.h"
#include "LootTypes.h"
#include "LootComponent.generated.h"

class ULootProfile;
struct FGameplayEventData;

/**
 * Drop this on any enemy and point it at a ULootProfile
 *
 * Lifecycle:
 *   BeginPlay  -> ask the subsystem to resolve the drops, then async-load only what was rolled
 *   Death      -> tell the subsystem to spawn them. No load, no hitch
 *   EndPlay    -> release the streamable handle so the assets can unload
 *
 * Death is detected either by GAS gameplay event or by calling HandleDeath()
 */
UCLASS(ClassGroup = (Loot), meta = (BlueprintSpawnableComponent))
class LOOTSYSTEM_API ULootComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULootComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	TObjectPtr<ULootProfile> LootProfile;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Death")
	bool bAutoBindToDeathEvent = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot|Death",
		meta = (EditCondition = "bAutoBindToDeathEvent"))
	FGameplayTag DeathEventTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	FName DropOriginSocket = NAME_None;

	UFUNCTION(BlueprintCallable, Category = "Loot")
	void HandleDeath();

	UFUNCTION(BlueprintPure, Category = "Loot")
	bool WillDropLoot() const { return ResolvedDrops.Num() > 0; }

	UFUNCTION(BlueprintCallable, Category = "Loot")
	void ResolveAndPreload();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	void BindToDeathEvent();
	void UnbindFromDeathEvent();
	void OnDeathGameplayEvent(FGameplayTag Tag, const FGameplayEventData* Payload);

	FVector GetDropOrigin() const;
	void SpawnNow();

	UPROPERTY(Transient)
	TArray<FResolvedLootDrop> ResolvedDrops;

private:
	TSharedPtr<FStreamableHandle> LoadHandle;

	FDelegateHandle DeathEventHandle;
	FGameplayTagContainer BoundDeathTags;

	bool bDeathHandled = false;
};
