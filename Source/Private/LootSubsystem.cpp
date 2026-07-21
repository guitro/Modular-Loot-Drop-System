// Copyright. Loot System.

#include "LootSubsystem.h"

#include "LootItemPool.h"
#include "LootProfile.h"
#include "LootSettings.h"
#include "LootPickup.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogLoot, Log, All);

bool ULootSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (!Super::ShouldCreateSubsystem(Outer))
	{
		return false;
	}

	if (const UWorld* World = Cast<UWorld>(Outer))
	{
		return World->IsGameWorld();
	}
	return false;
}

void ULootSubsystem::Deinitialize()
{
	RarityPools.Empty();
	Super::Deinitialize();
}

void ULootSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	BuildPoolRegistry();
}

void ULootSubsystem::BuildPoolRegistry()
{
	RarityPools.Empty();

	const ULootSettings* Settings = ULootSettings::Get();
	if (!Settings)
	{
		return;
	}

	for (const TSoftObjectPtr<ULootItemPool>& PoolRef : Settings->ItemPools)
	{
		if (PoolRef.IsNull())
		{
			continue;
		}

		const ULootItemPool* Pool = PoolRef.LoadSynchronous();
		if (!Pool)
		{
			UE_LOG(LogLoot, Warning, TEXT("Failed to load loot pool %s"), *PoolRef.ToString());
			continue;
		}

		if (!Pool->Rarity.IsValid())
		{
			UE_LOG(LogLoot, Warning, TEXT("Loot pool %s has no rarity tag; skipping."), *Pool->GetName());
			continue;
		}

		if (RarityPools.Contains(Pool->Rarity))
		{
			UE_LOG(LogLoot, Warning, TEXT("Duplicate pool for rarity %s; %s overrides the previous one."),
				*Pool->Rarity.ToString(), *Pool->GetName());
		}

		RarityPools.Add(Pool->Rarity, Pool);
	}

	UE_LOG(LogLoot, Log, TEXT("Loot registry built with %d rarity pool(s)."), RarityPools.Num());
}

bool ULootSubsystem::HasAuthority() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

const ULootItemPool* ULootSubsystem::GetPoolForRarity(const FGameplayTag& Rarity) const
{
	const TObjectPtr<const ULootItemPool>* Found = RarityPools.Find(Rarity);
	return Found ? Found->Get() : nullptr;
}

bool ULootSubsystem::PickRarity(const FLootRoll& Roll, FGameplayTag& OutRarity) const
{
	// Sum only rarities that are valid AND actually have a pool registered
	float TotalWeight = 0.0f;
	for (const TPair<FGameplayTag, float>& Pair : Roll.RarityWeights)
	{
		if (Pair.Key.IsValid() && Pair.Value > 0.0f && RarityPools.Contains(Pair.Key))
		{
			TotalWeight += Pair.Value;
		}
	}

	if (TotalWeight <= 0.0f)
	{
		return false;
	}

	float Roll01 = FMath::FRandRange(0.0f, TotalWeight);
	for (const TPair<FGameplayTag, float>& Pair : Roll.RarityWeights)
	{
		if (!Pair.Key.IsValid() || Pair.Value <= 0.0f || !RarityPools.Contains(Pair.Key))
		{
			continue;
		}

		Roll01 -= Pair.Value;
		if (Roll01 <= 0.0f)
		{
			OutRarity = Pair.Key;
			return true;
		}
	}

	return false;
}

const FLootItemEntry* ULootSubsystem::PickItem(const FGameplayTag& Rarity, const TSet<FSoftObjectPath>* Exclude) const
{
	const ULootItemPool* Pool = GetPoolForRarity(Rarity);
	if (!Pool)
	{
		return nullptr;
	}

	auto IsEligible = [Exclude](const FLootItemEntry& Entry)
	{
		if (!Entry.IsValidEntry())
		{
			return false;
		}
		return !Exclude || !Exclude->Contains(Entry.PickupClass.ToSoftObjectPath());
	};

	float TotalWeight = 0.0f;
	for (const FLootItemEntry& Entry : Pool->Items)
	{
		if (IsEligible(Entry))
		{
			TotalWeight += Entry.Weight;
		}
	}

	if (TotalWeight <= 0.0f)
	{
		return nullptr;
	}

	float Roll01 = FMath::FRandRange(0.0f, TotalWeight);
	for (const FLootItemEntry& Entry : Pool->Items)
	{
		if (!IsEligible(Entry))
		{
			continue;
		}

		Roll01 -= Entry.Weight;
		if (Roll01 <= 0.0f)
		{
			return &Entry;
		}
	}

	return nullptr;
}

TArray<FResolvedLootDrop> ULootSubsystem::ResolveLoot(const ULootProfile* Profile) const
{
	TArray<FResolvedLootDrop> Result;

	if (!Profile || !HasAuthority())
	{
		return Result;
	}

	TSet<FSoftObjectPath> Taken;
	const TSet<FSoftObjectPath>* ExcludePtr = Profile->bPreventDuplicateItems ? &Taken : nullptr;

	for (const FLootRoll& Roll : Profile->Rolls)
	{
		// Does this roll produce anything?
		if (Roll.DropChance < 1.0f && FMath::FRand() > Roll.DropChance)
		{
			continue;
		}

		// Which rarity?
		FGameplayTag Rarity;
		if (!PickRarity(Roll, Rarity))
		{
			continue;
		}

		// Which item within that rarity?
		const FLootItemEntry* Entry = PickItem(Rarity, ExcludePtr);
		if (!Entry)
		{
			continue;
		}

		if (Profile->bPreventDuplicateItems)
		{
			Taken.Add(Entry->PickupClass.ToSoftObjectPath());
		}

		FResolvedLootDrop& Drop = Result.AddDefaulted_GetRef();
		Drop.PickupClass = Entry->PickupClass;
		Drop.RarityTag = Rarity;
		Drop.Quantity = FMath::RandRange(Entry->MinQuantity, FMath::Max(Entry->MinQuantity, Entry->MaxQuantity));
	}

	return Result;
}

void ULootSubsystem::SpawnResolvedLoot(const TArray<FResolvedLootDrop>& Drops, const FVector& Origin)
{
	if (!HasAuthority() || Drops.Num() == 0)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float HeightOffset = ULootSettings::Get() ? ULootSettings::Get()->SpawnHeightOffset : 40.0f;
	const FVector SpawnLocation = Origin + FVector(0.0f, 0.0f, HeightOffset);

	for (const FResolvedLootDrop& Drop : Drops)
	{
		UClass* PickupClass = Drop.PickupClass.Get();
		if (!PickupClass)
		{
			UE_LOG(LogLoot, Warning, TEXT("Pickup class %s was not preloaded; loading synchronously."),
				*Drop.PickupClass.ToString());
			PickupClass = Drop.PickupClass.LoadSynchronous();
		}

		if (!PickupClass)
		{
			continue;
		}

		for (int32 i = 0; i < Drop.Quantity; ++i)
		{
			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

			ALootPickup* Pickup = World->SpawnActor<ALootPickup>(
				PickupClass, SpawnLocation, FRotator::ZeroRotator, SpawnParams);

			if (Pickup)
			{
				Pickup->InitializePickup(Drop.RarityTag);
				Pickup->LaunchWithPop();
			}
		}
	}
}

void ULootSubsystem::ResolveAndSpawnImmediate(const ULootProfile* Profile, const FVector& Origin)
{
	const TArray<FResolvedLootDrop> Drops = ResolveLoot(Profile);
	SpawnResolvedLoot(Drops, Origin);
}
