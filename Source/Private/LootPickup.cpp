// Copyright. Loot System.

#include "LootPickup.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Curves/CurveFloat.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"

ALootPickup::ALootPickup()
{
	// Ticks only while popping, disable when hit floor
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	bReplicates = true;
	SetReplicateMovement(false);
	NetPriority = 1.5f;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
	SceneRoot->SetMobility(EComponentMobility::Movable);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(SceneRoot);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetSimulatePhysics(false);
	Mesh->SetEnableGravity(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);

	CollectionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollectionSphere"));
	CollectionSphere->SetupAttachment(SceneRoot);
	CollectionSphere->SetSphereRadius(90.0f);
	CollectionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CollectionSphere->SetCollisionObjectType(ECC_WorldDynamic);
	CollectionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	CollectionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	CollectionSphere->SetGenerateOverlapEvents(true);
	CollectionSphere->SetCanEverAffectNavigation(false);
}

void ALootPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALootPickup, RarityTag);
	DOREPLIFETIME(ALootPickup, PopData);
	DOREPLIFETIME(ALootPickup, bLanded);
}

void ALootPickup::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		CollectionSphere->OnComponentBeginOverlap.AddDynamic(this, &ALootPickup::OnCollectionSphereOverlap);

		if (LifeSpanSeconds > 0.0f)
		{
			SetLifeSpan(LifeSpanSeconds);
		}

		if (!bRequireLandedToCollect && CollectionDelay <= 0.0f)
		{
			EnableCollection();
		}
	}
	else if (PopData.bValid)
	{
		if (bLanded)
		{
			HandleLanded();
		}
		else
		{
			// Join the arc partway through using server time so it doesnt replay from the start
			float AlreadyElapsed = 0.0f;
			if (const AGameStateBase* GS = GetWorld()->GetGameState())
			{
				AlreadyElapsed = FMath::Max(0.0f, GS->GetServerWorldTimeSeconds() - PopData.LaunchServerTime);
			}
			BeginPop(AlreadyElapsed);
		}
	}
}

void ALootPickup::InitializePickup(const FGameplayTag& InRarityTag)
{
	RarityTag = InRarityTag;
	BP_OnRaritySet(RarityTag);
}

void ALootPickup::OnRep_RarityTag()
{
	BP_OnRaritySet(RarityTag);
}

FVector ALootPickup::FindLandingSpot(const FVector& Origin) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return Origin;
	}

	// Random point around the corpse
	const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
	const float Alpha = FMath::Sqrt(FMath::FRand());
	const float Radius = FMath::Lerp(ScatterRadiusMin, FMath::Max(ScatterRadiusMin, ScatterRadiusMax), Alpha);
	const FVector Direction(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);

	FVector Candidate = Origin + Direction * Radius;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(LootLandingSpot), false, this);
	Params.AddIgnoredActor(this);

	// Wall check
	FHitResult WallHit;
	if (World->LineTraceSingleByChannel(WallHit, Origin, Candidate, LandingTraceChannel, Params))
	{
		Candidate = WallHit.Location - Direction * 20.0f;
	}

	// Ground check
	const FVector TraceStart = Candidate + FVector(0.0f, 0.0f, GroundTraceUpDistance);
	const FVector TraceEnd   = Candidate - FVector(0.0f, 0.0f, GroundTraceDownDistance);

	FHitResult GroundHit;
	if (World->LineTraceSingleByChannel(GroundHit, TraceStart, TraceEnd, LandingTraceChannel, Params))
	{
		return GroundHit.ImpactPoint + FVector(0.0f, 0.0f, RestingGroundOffset);
	}

	// No floor = fall back to the corpse's location
	return Origin;
}

void ALootPickup::LaunchWithPop()
{
	if (!HasAuthority() || bLanded || PopData.bValid)
	{
		return;
	}

	const FVector Origin = GetActorLocation();

	PopData.StartLocation = Origin;
	PopData.EndLocation   = FindLandingSpot(Origin);
	PopData.ArcHeight     = FMath::FRandRange(ArcHeightMin, FMath::Max(ArcHeightMin, ArcHeightMax));
	PopData.Duration      = FMath::FRandRange(PopDurationMin, FMath::Max(PopDurationMin, PopDurationMax));
	PopData.SpinRate      = FMath::VRand() * FMath::FRandRange(SpinRateMin, FMath::Max(SpinRateMin, SpinRateMax));
	PopData.LaunchServerTime = GetWorld()->GetTimeSeconds();
	PopData.bValid        = true;

	BeginPop(0.0f);
}

void ALootPickup::OnRep_PopData()
{
	if (PopData.bValid && !bLanded && !bPopping)
	{
		BeginPop(0.0f);
	}
}

void ALootPickup::BeginPop(float InitialElapsed)
{
	if (!PopData.bValid || PopData.Duration <= 0.0f)
	{
		HandleLanded();
		return;
	}

	if (InitialElapsed >= PopData.Duration)
	{
		HandleLanded();
		return;
	}

	ElapsedTime       = InitialElapsed;
	MeshStartRotation = Mesh->GetRelativeRotation();
	bPopping          = true;

	SetActorLocation(EvaluateArc(ElapsedTime / PopData.Duration), false);
	SetActorTickEnabled(true);
}

FVector ALootPickup::EvaluateArc(float T) const
{
	T = FMath::Clamp(T, 0.0f, 1.0f);

	// Horizontal
	float HorizontalAlpha = T;
	if (HorizontalEaseCurve)
	{
		HorizontalAlpha = HorizontalEaseCurve->GetFloatValue(T);
	}

	FVector Position = FMath::Lerp<FVector>(PopData.StartLocation, PopData.EndLocation, HorizontalAlpha);

	// Vertical: symmetric parabola, peaks at 1.0 when t = 0.5, and is exactly 0 at both ends
	// Arc starts precisely at start and ends precisely at end
	float HeightAlpha = 4.0f * T * (1.0f - T);
	if (ArcHeightCurve)
	{
		HeightAlpha = ArcHeightCurve->GetFloatValue(T);
	}

	Position.Z += PopData.ArcHeight * HeightAlpha;
	return Position;
}

void ALootPickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bPopping)
	{
		return;
	}

	ElapsedTime += DeltaSeconds;
	const float T = FMath::Clamp(ElapsedTime / PopData.Duration, 0.0f, 1.0f);

	SetActorLocation(EvaluateArc(T), false);

	const FVector Spin = PopData.SpinRate;
	Mesh->SetRelativeRotation(MeshStartRotation + FRotator(Spin.X, Spin.Y, Spin.Z) * ElapsedTime);

	if (T >= 1.0f)
	{
		HandleLanded();
	}
}

void ALootPickup::HandleLanded()
{
	if (bPopping)
	{
		bPopping = false;
		SetActorTickEnabled(false);
	}

	if (PopData.bValid)
	{
		SetActorLocation(PopData.EndLocation, false);
	}

	if (bAlignUprightOnLand)
	{
		// Level out the mesh on land
		const FRotator MeshRot = Mesh->GetRelativeRotation();
		Mesh->SetRelativeRotation(FRotator(0.0f, MeshRot.Yaw, 0.0f));
	}

	if (HasAuthority())
	{
		bLanded = true;

		if (bRequireLandedToCollect || !bCollectionEnabled)
		{
			if (CollectionDelay > 0.0f)
			{
				GetWorldTimerManager().SetTimer(CollectionDelayHandle, this,
					&ALootPickup::EnableCollection, CollectionDelay, false);
			}
			else
			{
				EnableCollection();
			}
		}
	}

	BP_OnLanded();
}

void ALootPickup::OnRep_Landed()
{
	if (bLanded)
	{
		HandleLanded();
	}
}

void ALootPickup::EnableCollection()
{
	if (!HasAuthority())
	{
		return;
	}

	bCollectionEnabled = true;

	// Someone may already be standing on the landing spot, catch that instead of waiting for
	// an overlap event that will never fire
	TArray<AActor*> Overlapping;
	CollectionSphere->GetOverlappingActors(Overlapping, APawn::StaticClass());
	for (AActor* Actor : Overlapping)
	{
		if (bCollected)
		{
			break;
		}

		if (Actor && CanBeCollectedBy(Actor))
		{
			bCollected = true;
			OnCollected(Actor);
		}
	}
}

void ALootPickup::OnCollectionSphereOverlap(UPrimitiveComponent* /*OverlappedComp*/, AActor* OtherActor,
	UPrimitiveComponent* /*OtherComp*/, int32 /*OtherBodyIndex*/, bool /*bFromSweep*/, const FHitResult& /*SweepResult*/)
{
	if (!HasAuthority() || bCollected || !bCollectionEnabled || !OtherActor || OtherActor == this)
	{
		return;
	}

	if (bRequireLandedToCollect && !bLanded)
	{
		return;
	}

	if (!CanBeCollectedBy(OtherActor))
	{
		return;
	}

	bCollected = true;
	OnCollected(OtherActor);
}

bool ALootPickup::CanBeCollectedBy_Implementation(AActor* Collector) const
{
	return Collector && Collector->IsA(APawn::StaticClass());
}

void ALootPickup::OnCollected_Implementation(AActor* Collector)
{
	// Override this in your BP/subclass

	Destroy();
}
