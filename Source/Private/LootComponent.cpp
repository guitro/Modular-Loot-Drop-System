// Copyright. Loot System.

#include "LootComponent.h"

#include "LootProfile.h"
#include "LootSettings.h"
#include "LootSubsystem.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemGlobals.h"
#include "GameplayEffectTypes.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

DEFINE_LOG_CATEGORY_STATIC(LogLoot, Log, All);

ULootComponent::ULootComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(false);   // pure server-side bookkeeping; nothing here needs to reach clients
}

void ULootComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}

	ResolveAndPreload();

	if (bAutoBindToDeathEvent)
	{
		BindToDeathEvent();
	}
}

void ULootComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindFromDeathEvent();

	if (LoadHandle.IsValid())
	{
		const bool bSpawnPending = bDeathHandled && !LoadHandle->HasLoadCompleted();
		if (!bSpawnPending)
		{
			LoadHandle->ReleaseHandle();
		}
		LoadHandle.Reset();
	}

	Super::EndPlay(EndPlayReason);
}

void ULootComponent::ResolveAndPreload()
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || !LootProfile)
	{
		return;
	}

	UWorld* World = GetWorld();
	ULootSubsystem* Loot = World ? World->GetSubsystem<ULootSubsystem>() : nullptr;
	if (!Loot)
	{
		return;
	}

	// Drop any previous preload before re-rolling
	if (LoadHandle.IsValid())
	{
		LoadHandle->ReleaseHandle();
		LoadHandle.Reset();
	}

	// The dice are cast here at spawn. Empty result = no drops
	ResolvedDrops = Loot->ResolveLoot(LootProfile);
	if (ResolvedDrops.Num() == 0)
	{
		return;
	}

	TArray<FSoftObjectPath> ToLoad;
	ToLoad.Reserve(ResolvedDrops.Num());
	for (const FResolvedLootDrop& Drop : ResolvedDrops)
	{
		if (!Drop.PickupClass.IsNull())
		{
			ToLoad.AddUnique(Drop.PickupClass.ToSoftObjectPath());
		}
	}

	if (ToLoad.Num() == 0)
	{
		return;
	}

	LoadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
		ToLoad, FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority, /*bManageActiveHandle=*/false);
}

void ULootComponent::BindToDeathEvent()
{
	AActor* Owner = GetOwner();
	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Owner);
	if (!ASC)
	{
		UE_LOG(LogLoot, Verbose, TEXT("%s has no ASC; LootComponent will wait for a manual HandleDeath() call."),
			*GetNameSafe(Owner));
		return;
	}

	FGameplayTag TagToUse = DeathEventTag;
	if (!TagToUse.IsValid() && ULootSettings::Get())
	{
		TagToUse = ULootSettings::Get()->DefaultDeathEventTag;
	}

	if (!TagToUse.IsValid())
	{
		UE_LOG(LogLoot, Warning, TEXT("%s: no death event tag set on the component or in Loot settings."),
			*GetNameSafe(Owner));
		return;
	}

	BoundDeathTags.Reset();
	BoundDeathTags.AddTag(TagToUse);

	// Container delegate rather than GenericGameplayEventCallbacks (matches child tags too)
	DeathEventHandle = ASC->AddGameplayEventTagContainerDelegate(
		BoundDeathTags,
		FGameplayEventTagMulticastDelegate::FDelegate::CreateUObject(this, &ULootComponent::OnDeathGameplayEvent));
}

void ULootComponent::UnbindFromDeathEvent()
{
	if (!DeathEventHandle.IsValid())
	{
		return;
	}

	if (UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner()))
	{
		ASC->RemoveGameplayEventTagContainerDelegate(BoundDeathTags, DeathEventHandle);
	}

	DeathEventHandle.Reset();
	BoundDeathTags.Reset();
}

void ULootComponent::OnDeathGameplayEvent(FGameplayTag /*Tag*/, const FGameplayEventData* /*Payload*/)
{
	HandleDeath();
}

FVector ULootComponent::GetDropOrigin() const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FVector::ZeroVector;
	}

	if (DropOriginSocket != NAME_None)
	{
		if (const USkeletalMeshComponent* SkelMesh = Owner->FindComponentByClass<USkeletalMeshComponent>())
		{
			if (SkelMesh->DoesSocketExist(DropOriginSocket))
			{
				return SkelMesh->GetSocketLocation(DropOriginSocket);
			}
		}
	}

	return Owner->GetActorLocation();
}

void ULootComponent::HandleDeath()
{
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())
	{
		return;
	}

	if (bDeathHandled || ResolvedDrops.Num() == 0)
	{
		return;
	}
	bDeathHandled = true;

	if (LoadHandle.IsValid() && !LoadHandle->HasLoadCompleted())
	{
		UWorld* World = GetWorld();
		ULootSubsystem* Loot = World ? World->GetSubsystem<ULootSubsystem>() : nullptr;
		if (!Loot)
		{
			return;
		}

		TArray<FResolvedLootDrop> DropsCopy = ResolvedDrops;
		const FVector Origin = GetDropOrigin();
		TWeakObjectPtr<ULootSubsystem> WeakLoot(Loot);

		// Keep the handle alive past destruction until the load completes
		TSharedPtr<FStreamableHandle> HandleCopy = LoadHandle;

		HandleCopy->BindCompleteDelegate(FStreamableDelegate::CreateLambda(
			[WeakLoot, DropsCopy, Origin, HandleCopy]()
			{
				if (ULootSubsystem* LoadedLoot = WeakLoot.Get())
				{
					LoadedLoot->SpawnResolvedLoot(DropsCopy, Origin);
				}
			}));
		return;
	}

	SpawnNow();
}

void ULootComponent::SpawnNow()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (ULootSubsystem* Loot = World->GetSubsystem<ULootSubsystem>())
	{
		Loot->SpawnResolvedLoot(ResolvedDrops, GetDropOrigin());
	}
}
