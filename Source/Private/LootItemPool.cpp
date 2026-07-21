// Copyright. Loot System.

#include "LootItemPool.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "LootItemPool"

EDataValidationResult ULootItemPool::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!Rarity.IsValid())
	{
		Context.AddError(LOCTEXT("NoRarity", "Pool has no Rarity tag set."));
		Result = EDataValidationResult::Invalid;
	}

	if (Items.Num() == 0)
	{
		Context.AddWarning(LOCTEXT("NoItems", "Pool contains no items; rolls landing on this rarity will drop nothing."));
	}

	float TotalWeight = 0.0f;
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		const FLootItemEntry& Entry = Items[Index];

		if (Entry.PickupClass.IsNull())
		{
			Context.AddError(FText::Format(LOCTEXT("NullClass", "Item entry {0} has no PickupClass."), Index));
			Result = EDataValidationResult::Invalid;
		}

		if (Entry.MaxQuantity < Entry.MinQuantity)
		{
			Context.AddError(FText::Format(LOCTEXT("BadQty", "Item entry {0} has MaxQuantity < MinQuantity."), Index));
			Result = EDataValidationResult::Invalid;
		}

		TotalWeight += FMath::Max(0.0f, Entry.Weight);
	}

	if (Items.Num() > 0 && TotalWeight <= 0.0f)
	{
		Context.AddError(LOCTEXT("ZeroWeight", "All item weights are zero; nothing can ever be picked from this pool."));
		Result = EDataValidationResult::Invalid;
	}

	return Result;
}

#undef LOCTEXT_NAMESPACE
#endif
