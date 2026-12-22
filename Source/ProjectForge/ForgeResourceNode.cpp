#include "ForgeResourceNode.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "ForgeCharacter.h"
#include "ForgeCombatant.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
constexpr float ShakeSeconds = 0.25f;
constexpr float FallenAngle = 87.f;
constexpr float VeinProbeCm = 600.f;  // Desde dónde se busca la superficie de la roca
constexpr float VeinDepthCm = 161.f;  // Punto de trabajo, por detrás de donde toca el jugador (VeinStandDistance 165 = a 4 cm)

FLinearColor OreColor(const FString& Id)
{
	if (Id == TEXT("veta_cobre")) return FLinearColor(0.75f, 0.27f, 0.08f);
	if (Id == TEXT("veta_estano")) return FLinearColor(0.72f, 0.80f, 0.90f);
	if (Id == TEXT("veta_carbon")) return FLinearColor(0.015f, 0.015f, 0.02f);
	return FLinearColor(0.36f, 0.08f, 0.05f);  // Hierro
}
} // namespace

AForgeResourceNode::AForgeResourceNode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;  // Solo se actualiza mientras cae, tiembla o espera a reaparecer
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	InteractRadius = 240.f;
}

void AForgeResourceNode::BeginPlay()
{
	Super::BeginPlay();
	Def = forge::findResource(TCHAR_TO_UTF8(*ResourceId));
	if (!Def)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Forge] Recurso desconocido: %s"), *ResourceId);
		return;
	}
	forge::NodeConfig Settings;
	Settings.tree = Def->isTree();
	Settings.respawnSeconds = Def->respawnSeconds * RespawnScale;
	Settings.minPlayerDistance = RespawnMinDistance;
	Node = forge::ResourceNode(Settings);
	if (Model)
	{
		ModelHome = Model->GetActorTransform();
	}
	if (!IsTree())
	{
		BuildOre();
	}
}

// ---------------------------------------------------------------- Piezas grises

UStaticMeshComponent* AForgeResourceNode::AddPiece(const TCHAR* MeshPath, const FVector& WorldLocation, const FRotator& Rotation,
	const FVector& SizeCm, const FLinearColor& Color)
{
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, MeshPath));
	Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Piece->SetupAttachment(RootComponent);
	Piece->RegisterComponent();
	Piece->SetWorldLocationAndRotation(WorldLocation, Rotation);
	Piece->SetWorldScale3D(SizeCm / 100.f);
	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Base, this);
		Paint->SetVectorParameterValue(TEXT("Color"), Color);
		Piece->SetMaterial(0, Paint);
	}
	return Piece;
}

void AForgeResourceNode::BuildOre()
{
	// Trozos de mineral del color de la veta, pegados a la superficie de la roca (se busca desde fuera hacia el centro).
	// Mismo dibujo en cada partida: la semilla sale de la posición.
	const FVector Center = GetActorLocation();
	FRandomStream Shape(FMath::RoundToInt(Center.X) * 31 + FMath::RoundToInt(Center.Y));
	const FLinearColor Color = OreColor(ResourceId);
	constexpr int32 Count = 11;
	for (int32 i = 0; i < Count; ++i)
	{
		const float Angle = 2.f * PI * (i + Shape.FRandRange(-0.3f, 0.3f)) / Count;
		const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		const FVector Aim = Center + FVector(0.f, 0.f, Shape.FRandRange(25.f, 105.f));
		FVector Where = Aim + Out * 75.f;
		FHitResult Hit;
		if (Model && Model->ActorLineTraceSingle(Hit, Aim + Out * 400.f, Aim, ECC_Visibility, FCollisionQueryParams(SCENE_QUERY_STAT(ForgeOre), true)))
		{
			Where = Hit.ImpactPoint;
		}
		const float Size = Shape.FRandRange(20.f, 36.f);
		const FRotator Turn(Shape.FRandRange(0.f, 90.f), Shape.FRandRange(0.f, 360.f), Shape.FRandRange(0.f, 90.f));
		OrePieces.Add(AddPiece(TEXT("/Engine/BasicShapes/Cube.Cube"), Where, Turn, FVector(Size, Size * 0.7f, Size * 0.8f), Color));
	}
}

void AForgeResourceNode::BuildStump()
{
	if (!Stump)
	{
		const float Width = FMath::Clamp(TreeHeight * (ResourceId == TEXT("arbol_pino") ? PineStumpShare : OakStumpShare), 15.f, 120.f);
		Stump = AddPiece(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), GetActorLocation() + FVector(0.f, 0.f, 18.f), FRotator::ZeroRotator,
			FVector(Width, Width, 40.f), FLinearColor(0.23f, 0.13f, 0.06f));
	}
	Stump->SetVisibility(true);
}

// ---------------------------------------------------------------- Interacción

FVector AForgeResourceNode::GetInteractPointFor(const AActor* User) const
{
	return User ? GetWorkPoint(User, User->GetActorLocation()) : GetActorLocation();
}

FVector AForgeResourceNode::GetWorkPoint(const AActor* User, const FVector& From) const
{
	const FVector Base = GetActorLocation();
	if (Node.state() == forge::NodeState::Felled)
	{
		// Tronco caído: vale cualquier punto a lo largo (desde la base, para no plantarse dentro del tocón).
		return FMath::ClosestPointOnSegment(From, Base, Base + FallDirection * FallenLength());
	}
	UPrimitiveComponent* Rock = !IsTree() && Model ? Model->FindComponentByClass<UPrimitiveComponent>() : nullptr;
	const FVector Side = (From - Base).GetSafeNormal2D();
	if (!Rock || Side.IsNearlyZero() || FVector::DistSquared2D(From, Base) > FMath::Square(VeinProbeCm * 2.f))
	{
		return Base;
	}
	// Las rocas miden entre 1 y 3 m de radio según el modelo y el lado: se busca dónde toca el cuerpo del jugador y se
	// mide desde ahí, para que ninguna quede fuera de alcance ni el personaje se plante dentro.
	float Radius = 0.f;
	float HalfHeight = 0.f;
	User->GetSimpleCollisionCylinder(Radius, HalfHeight);
	const FVector Up(0.f, 0.f, HalfHeight + 8.f);
	FHitResult Hit;
	if (!Rock->SweepComponent(Hit, Base + Up + Side * VeinProbeCm, Base + Up, FQuat::Identity, FCollisionShape::MakeCapsule(Radius, HalfHeight)))
	{
		return Base;
	}
	return Base + Side * (FVector::Dist2D(Hit.Location, Base) - VeinDepthCm);
}

float AForgeResourceNode::GetRockHeightAt(const FVector& Where) const
{
	UPrimitiveComponent* Rock = !IsTree() && Model ? Model->FindComponentByClass<UPrimitiveComponent>() : nullptr;
	const float Floor = GetActorLocation().Z;
	const FVector Foot(Where.X, Where.Y, Floor);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ForgeRockHeight), /*bTraceComplex=*/true);
	return Rock && Rock->LineTraceComponent(Hit, Foot + FVector(0.f, 0.f, 400.f), Foot, Params) ? static_cast<float>(Hit.ImpactPoint.Z) - Floor : 0.f;
}

float AForgeResourceNode::FallenLength() const
{
	return FMath::Clamp(TreeHeight * 0.6f, 150.f, 900.f);
}

bool AForgeResourceNode::CanInteract(const AActor* User) const
{
	return Def && !bFalling && Node.state() != forge::NodeState::Depleted;
}

FString AForgeResourceNode::GetInteractPromptFor(const AActor* User) const
{
	const AForgeCharacter* Hero = Cast<AForgeCharacter>(User);
	return Hero ? Hero->DescribeGather(*this) : GetInteractPrompt();
}

void AForgeResourceNode::Interact(AActor* User)
{
	if (AForgeCharacter* Hero = Cast<AForgeCharacter>(User))
	{
		Hero->StartGather(this);
	}
}

// ---------------------------------------------------------------- Estado

void AForgeResourceNode::OnToolImpact()
{
	ShakeLeft = ShakeSeconds;
	SetActorTickInterval(0.f);
	SetActorTickEnabled(true);
}

void AForgeResourceNode::OnStrikesDone(AForgeCharacter* Hero, double PreciseShare)
{
	Node.fell(PreciseShare);
	ShakeLeft = 0.f;
	if (IsTree())
	{
		const FVector Away = Hero ? (GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal2D() : FVector::ForwardVector;
		FallDirection = Away.IsNearlyZero() ? FVector::ForwardVector : Away;
		FallElapsed = 0.f;
		bFalling = true;
		if (Trunk)
		{
			Trunk->SetActorEnableCollision(false);
		}
		BuildStump();
	}
	ApplyState();
}

void AForgeResourceNode::OnProcessed()
{
	Node.deplete();
	ApplyState();
}

void AForgeResourceNode::ResetNode()
{
	Node.reset();
	bFalling = false;
	ShakeLeft = 0.f;
	ApplyState();
}

void AForgeResourceNode::ApplyState()
{
	const forge::NodeState State = Node.state();
	const bool bWhole = State == forge::NodeState::Available;
	for (UStaticMeshComponent* Piece : OrePieces)
	{
		if (Piece)
		{
			Piece->SetVisibility(bWhole);  // Veta agotada: queda la roca pelada
		}
	}
	if (IsTree())
	{
		if (Model)
		{
			const bool bGone = State == forge::NodeState::Depleted;
			Model->SetActorHiddenInGame(bGone);
			TArray<AActor*> Parts;  // La copa del árbol gris va enganchada al tronco
			Model->GetAttachedActors(Parts);
			for (AActor* Part : Parts)
			{
				Part->SetActorHiddenInGame(bGone);
			}
		}
		if (bWhole)
		{
			if (Trunk)
			{
				Trunk->SetActorEnableCollision(true);
			}
			if (Stump)
			{
				Stump->SetVisibility(false);
			}
		}
	}
	if (bWhole)
	{
		SetModelTilt(0.f);
	}
	SetActorRelativeScale3D(FVector::OneVector);  // Por si el último golpe la dejó a medio temblor
	SetActorTickEnabled(!bWhole);
	SetActorTickInterval(bFalling ? 0.f : 0.5f);
}

void AForgeResourceNode::SetModelTilt(float Degrees)
{
	if (!Model)
	{
		return;
	}
	// Gira alrededor de la base del tronco, hacia FallDirection.
	const FVector Base = GetActorLocation();
	const FVector Axis = FVector::CrossProduct(FVector::UpVector, FallDirection).GetSafeNormal();
	const FQuat Turn(Axis, FMath::DegreesToRadians(Degrees));
	Model->SetActorLocationAndRotation(Base + Turn.RotateVector(ModelHome.GetLocation() - Base), Turn * ModelHome.GetRotation(),
		false, nullptr, ETeleportType::TeleportPhysics);
}

bool AForgeResourceNode::IsInPlayerView() const
{
	// Sin mirar si algo lo tapa: un árbol asoma por encima de casi todo.
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC || !PC->PlayerCameraManager)
	{
		return false;
	}
	const FVector To = GetActorLocation() - PC->PlayerCameraManager->GetCameraLocation();
	return (To.GetSafeNormal() | PC->PlayerCameraManager->GetCameraRotation().Vector()) > 0.3f;
}

void AForgeResourceNode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bFalling)
	{
		// Cae acelerando, como un péndulo invertido.
		FallElapsed += DeltaSeconds;
		const float T = FMath::Clamp(FallElapsed / FMath::Max(0.1f, FallSeconds), 0.f, 1.f);
		SetModelTilt(FallenAngle * FMath::Pow(T, 2.6f));
		if (T >= 1.f)
		{
			bFalling = false;
			SetActorTickInterval(0.5f);
			HitEnemiesUnderTree();
		}
		return;
	}
	if (ShakeLeft > 0.f && Node.state() == forge::NodeState::Available)
	{
		// Temblor corto con cada golpe: el árbol se cimbrea y la roca apenas vibra.
		ShakeLeft = FMath::Max(0.f, ShakeLeft - DeltaSeconds);
		const float Fade = ShakeLeft / ShakeSeconds;
		if (IsTree())
		{
			SetModelTilt(0.7f * Fade * FMath::Sin(ShakeLeft * 60.f));
		}
		else
		{
			// El mineral cuelga de la base: al escalarla, los trozos dan un respingo.
			SetActorRelativeScale3D(FVector(1.f + 0.05f * Fade));
		}
		if (ShakeLeft <= 0.f)
		{
			SetActorTickEnabled(false);
		}
		return;
	}
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	const double Distance = Hero ? FVector::Dist2D(Hero->GetActorLocation(), GetActorLocation()) : 1e9;
	if (Node.tick(DeltaSeconds, Distance, IsInPlayerView()))
	{
		ApplyState();
	}
}

void AForgeResourceNode::HitEnemiesUnderTree()
{
	const FVector From = GetActorLocation();
	const FVector To = From + FallDirection * FMath::Max(TreeHeight * 0.9f, 150.f);
	TArray<AActor*> Candidates;
	UGameplayStatics::GetAllActorsWithInterface(GetWorld(), UForgeCombatant::StaticClass(), Candidates);
	AForgeCharacter* Hero = Cast<AForgeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	for (AActor* Actor : Candidates)
	{
		IForgeCombatant* Victim = Cast<IForgeCombatant>(Actor);
		if (!Victim || !Victim->IsAlive() || Actor->IsHidden() || FallDamage <= 0.f)
		{
			continue;
		}
		const FVector Where = Actor->GetActorLocation();
		const FVector Flat(Where.X, Where.Y, From.Z);
		if (FMath::PointDistToSegment(Flat, From, To) > FallHalfWidth || FMath::Abs(Where.Z - From.Z) > 400.f)
		{
			continue;
		}
		forge::HitOutcome Blow;
		Blow.damage = FallDamage;
		Blow.effectiveDamage = FMath::Min(static_cast<double>(FallDamage), Victim->GetHealth());
		Blow.impact = FallImpact;
		Victim->ReceiveHit(Blow, FallDirection);
		if (Hero)
		{
			Hero->ShowWorldNotice(Where + FVector(0.f, 0.f, 120.f), FString::Printf(TEXT("%.0f  ARBOL"), FallDamage), FLinearColor(1.f, 0.6f, 0.2f), 1.9f);
		}
	}
}
