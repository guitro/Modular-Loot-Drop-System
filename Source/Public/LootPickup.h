// Copyright. Loot System.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "LootPickup.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UCurveFloat;

/**
 * Everything needed to reproduce the pop, replicated once at launch
 * Any client with this data can draw the identical arc
 */
USTRUCT()
struct FLootPopData
{
	GENERATED_BODY()

	UPROPERTY()
	FVector_NetQuantize10 StartLocation = FVector::ZeroVector;

	UPROPERTY()
	FVector_NetQuantize10 EndLocation = FVector::ZeroVector;

	UPROPERTY()
	float ArcHeight = 0.0f;

	UPROPERTY()
	float Duration = 0.0f;

	UPROPERTY()
	FVector_NetQuantize10 SpinRate = FVector::ZeroVector;

	UPROPERTY()
	float LaunchServerTime = 0.0f;

	UPROPERTY()
	bool bValid = false;
};

/**
 * Loot Pickup class.
 *
 * Deterministic arc movement done by interpolation, no physics
 *
 */
UCLASS(Abstract, Blueprintable)
class LOOTSYSTEM_API ALootPickup : public AActor
{
	GENERATED_BODY()

public:
	ALootPickup();

	// Called after spawn, before the pop
	UFUNCTION(BlueprintCallable, Category = "Loot")
	void InitializePickup(const FGameplayTag& InRarityTag);

	UFUNCTION(BlueprintCallable, Category = "Loot")
	void LaunchWithPop();

	UFUNCTION(BlueprintPure, Category = "Loot")
	FGameplayTag GetRarityTag() const { return RarityTag; }

	UFUNCTION(BlueprintPure, Category = "Loot")
	bool HasLanded() const { return bLanded; }

	UFUNCTION(BlueprintPure, Category = "Loot")
	FVector GetLandingLocation() const { return PopData.EndLocation; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Hook for BP: tint the beam, set the icon, play a rarity sting, etc
	UFUNCTION(BlueprintImplementableEvent, Category = "Loot", meta = (DisplayName = "On Rarity Set"))
	void BP_OnRaritySet(const FGameplayTag& InRarityTag);

	// Hook for BP: dust puff, landing sound, etc
	UFUNCTION(BlueprintImplementableEvent, Category = "Loot", meta = (DisplayName = "On Landed"))
	void BP_OnLanded();

	UFUNCTION(BlueprintNativeEvent, Category = "Loot")
	void OnCollected(AActor* Collector);
	virtual void OnCollected_Implementation(AActor* Collector);

	UFUNCTION(BlueprintNativeEvent, Category = "Loot")
	bool CanBeCollectedBy(AActor* Collector) const;
	virtual bool CanBeCollectedBy_Implementation(AActor* Collector) const;

	UFUNCTION()
	void OnCollectionSphereOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnRep_RarityTag();

	UFUNCTION()
	void OnRep_PopData();

	UFUNCTION()
	void OnRep_Landed();

	// --- Scatter ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> CollectionSphere;

	// Minimum distance from the corpse. Try to keep above 0
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Scatter", meta = (ClampMin = "0.0"))
	float ScatterRadiusMin = 60.0f;

	// Maximum distance from the corpse
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Scatter", meta = (ClampMin = "0.0"))
	float ScatterRadiusMax = 200.0f;

	// How far above to start the ground trace (covers uphill terrain)
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Scatter", meta = (ClampMin = "0.0"))
	float GroundTraceUpDistance = 200.0f;

	// How far below to trace (covers ledges and downhill terrain)
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Scatter", meta = (ClampMin = "0.0"))
	float GroundTraceDownDistance = 1000.0f;

	// Resting height above the traced floor. Set to roughly half the mesh's height
	// or set to 0 and position the mesh in BP
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Scatter", meta = (ClampMin = "0.0"))
	float RestingGroundOffset = 10.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Scatter")
	TEnumAsByte<ECollisionChannel> LandingTraceChannel = ECC_WorldStatic;

	// --- Arc ---

	// Peak height of the arc
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Arc", meta = (ClampMin = "0.0"))
	float ArcHeightMin = 120.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Arc", meta = (ClampMin = "0.0"))
	float ArcHeightMax = 220.0f;

	// Flight time, seconds
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Arc", meta = (ClampMin = "0.01"))
	float PopDurationMin = 0.45f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Arc", meta = (ClampMin = "0.01"))
	float PopDurationMax = 0.65f;

	/**
	 * Optional height shape over normalised time. X in 0..1, Y in 0..1 (scaled by ArcHeight)
	 * If unset, a symmetric parabola is used. Set one to get a lazy rise/fast fall
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Arc")
	TObjectPtr<UCurveFloat> ArcHeightCurve;

	/**
	 * Optional horizontal easing over normalised time. X in 0..1, Y in 0..1
	 * If unset, horizontal travel is linear
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Arc")
	TObjectPtr<UCurveFloat> HorizontalEaseCurve;

	// Spin rate when flying
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Arc", meta = (ClampMin = "0.0"))
	float SpinRateMin = 90.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Arc", meta = (ClampMin = "0.0"))
	float SpinRateMax = 360.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot|Pop|Arc")
	bool bAlignUprightOnLand = true;

	// --- Collection/lifetime ---

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot")
	bool bRequireLandedToCollect = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot", meta = (ClampMin = "0.0"))
	float CollectionDelay = 0.1f;

	// Auto-destroy after this many seconds. 0 = never
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Loot", meta = (ClampMin = "0.0"))
	float LifeSpanSeconds = 120.0f;

	UPROPERTY(ReplicatedUsing = OnRep_RarityTag, BlueprintReadOnly, Category = "Loot")
	FGameplayTag RarityTag;

	UPROPERTY(ReplicatedUsing = OnRep_PopData)
	FLootPopData PopData;

	UPROPERTY(ReplicatedUsing = OnRep_Landed, BlueprintReadOnly, Category = "Loot")
	bool bLanded = false;

private:
	FVector FindLandingSpot(const FVector& Origin) const;

	void BeginPop(float InitialElapsed);

	void HandleLanded();

	FVector EvaluateArc(float T) const;

	void EnableCollection();

	float ElapsedTime = 0.0f;
	bool bPopping = false;

	FRotator MeshStartRotation = FRotator::ZeroRotator;

	bool bCollected = false;
	bool bCollectionEnabled = false;
	FTimerHandle CollectionDelayHandle;
};
