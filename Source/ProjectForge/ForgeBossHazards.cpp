#include "ForgeBossHazards.h"

#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ForgeCharacter.h"
#include "ForgeDungeonLook.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
constexpr int32 WavePieces = 56;
constexpr int32 SpikesPerCrack = 7;
constexpr float CollapseSeconds = 0.25f;  // Lo que tardan en hundirse la onda y las grietas si el jugador muere

double FeetOver(const AForgeCharacter* Hero, double Floor)
{
	return Hero->GetActorLocation().Z - Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Floor;
}

void DressHazard(UInstancedStaticMeshComponent* Mesh, const TCHAR* Shape, const FLinearColor& Color, float Strength)
{
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
	Mesh->SetMaterial(0, ForgeDungeonLook::Glow(Mesh, Color, Strength));
}

void MakeHarmless(UInstancedStaticMeshComponent* Mesh)
{
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
}
} // namespace

namespace ForgeBossRing
{
void Fill(UInstancedStaticMeshComponent* Mesh, int32 Pieces)
{
	TArray<FTransform> Start;
	Start.Init(FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector(0.01)), Pieces);
	Mesh->ClearInstances();
	Mesh->AddInstances(Start, /*bShouldReturnIndices=*/false, /*bWorldSpace=*/false);
}

void Lay(UInstancedStaticMeshComponent* Mesh, float Radius, float Thickness, float Height)
{
	const int32 Pieces = Mesh->GetInstanceCount();
	if (Pieces == 0)
	{
		return;
	}
	const double Side = UE_DOUBLE_TWO_PI * Radius / Pieces * 1.08;
	TArray<FTransform> Next;
	Next.Reserve(Pieces);
	for (int32 i = 0; i < Pieces; ++i)
	{
		const FRotator Turn(0.0, 360.0 * i / Pieces, 0.0);
		Next.Emplace(Turn, Turn.Vector() * Radius + FVector(0.0, 0.0, Height * 0.5), FVector(Thickness, Side, Height) / 100.0);
	}
	Mesh->BatchUpdateInstancesTransforms(0, Next, /*bWorldSpace=*/false, /*bMarkRenderStateDirty=*/true, /*bTeleport=*/true);
}
} // namespace ForgeBossRing

// ---------------------------------------------------------------- Onda

AForgeShockWave::AForgeShockWave()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	Ring = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Anillo"));
	Ring->SetupAttachment(RootComponent);
	MakeHarmless(Ring);
}

void AForgeShockWave::Launch(AActor* InSource, AForgeCharacter* InHero, const forge::IncomingAttack& InAttack, const forge::ShockWaveConfig& Config)
{
	Source = InSource;
	Hero = InHero;
	Attack = InAttack;
	Wave = forge::ShockWave(Config);
	DressHazard(Ring, TEXT("Cube"), ForgeBossRing::Hazard, 0.5f);
	ForgeBossRing::Fill(Ring, WavePieces);
	bLaunched = true;
}

void AForgeShockWave::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AForgeCharacter* Target = Hero.Get();
	if (!bLaunched || !Target || !Source.IsValid() || Wave.finished())
	{
		Destroy();
		return;
	}
	if (Target->IsDead())
	{
		// Ya no hay a quien alcanzar: deja de crecer y se hunde en el sitio.
		Collapse += DeltaSeconds;
		if (Collapse >= CollapseSeconds)
		{
			Destroy();
			return;
		}
		SetActorScale3D(FVector(1.f, 1.f, 1.f - Collapse / CollapseSeconds));
		return;
	}
	const FVector Center = GetActorLocation();
	switch (Wave.tick(DeltaSeconds, FVector::Dist2D(Target->GetActorLocation(), Center), FeetOver(Target, Center.Z)))
	{
	case forge::WaveContact::Hit:
		Attack.inReach = true;
		Target->ReceiveEnemyAttack(Attack, Source.Get());
		break;
	case forge::WaveContact::Jumped:
		Target->ShowWorldNotice(Target->GetActorLocation() + FVector(0.f, 0.f, 110.f), TEXT("Saltada"), FLinearColor(0.6f, 1.f, 0.6f), 1.4f);
		break;
	case forge::WaveContact::None:
		break;
	}
	// La cresta baja al alejarse: es tan alta como lo que hay que saltar.
	const forge::ShockWaveConfig& C = Wave.config();
	const float Fade = 1.f - 0.6f * static_cast<float>(Wave.radius() / FMath::Max(1.0, C.maxRadius));
	ForgeBossRing::Lay(Ring, static_cast<float>(Wave.radius() - C.thickness * 0.5), static_cast<float>(C.thickness) * 0.5f, static_cast<float>(C.clearHeight) * Fade);
}

// ---------------------------------------------------------------- Grietas

AForgeCracks::AForgeCracks()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	Strips = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Franjas"));
	Strips->SetupAttachment(RootComponent);
	MakeHarmless(Strips);
	Spikes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Cristales"));
	Spikes->SetupAttachment(RootComponent);
	MakeHarmless(Spikes);
}

void AForgeCracks::Open(AForgeCharacter* InHero, uint64 Seed, const forge::CrackConfig& Config)
{
	Hero = InHero;
	Field = forge::CrackField(Seed, Config);
	DressHazard(Strips, TEXT("Cube"), ForgeBossRing::Hazard, 0.5f);
	DressHazard(Spikes, TEXT("Cone"), ForgeDungeonLook::Anomaly, 2.5f);
	ForgeBossRing::Fill(Strips, static_cast<int32>(Field.cracks().size()));
	ForgeBossRing::Fill(Spikes, static_cast<int32>(Field.cracks().size()) * SpikesPerCrack);
	bOpen = true;
	Draw();
}

void AForgeCracks::Draw()
{
	// Avisando son una línea fina; abiertas ocupan todo el ancho que daña, con cristales; al final se cierran.
	const forge::CrackConfig& C = Field.config();
	const double Left = C.warningSeconds + C.activeSeconds - Field.time();
	const double Opening = Field.warning() ? 0.0 : FMath::Clamp(FMath::Min((Field.time() - C.warningSeconds) / 0.12, Left / 0.4), 0.0, 1.0);
	const double Width = C.width * FMath::Lerp(0.15, 1.0, Opening);
	TArray<FTransform> Lines, Points;
	for (const forge::Crack& Crack : Field.cracks())
	{
		const FRotator Turn(0.0, Crack.yaw, 0.0);
		const FVector Along = Turn.Vector();
		const FVector Side(-Along.Y, Along.X, 0.0);
		Lines.Emplace(Turn, Along * (C.startOffset + Crack.length * 0.5) + FVector(0.0, 0.0, 1.5), FVector(Crack.length, Width, 3.0) / 100.0);
		for (int32 i = 0; i < SpikesPerCrack; ++i)
		{
			// Alternos a cada lado y de alturas distintas, siempre dentro de la franja.
			const double Height = (35.0 + 25.0 * ((i * 5) % 3)) * Opening;
			const FVector At = Along * (C.startOffset + Crack.length * (i + 0.5) / SpikesPerCrack) + Side * C.width * (i % 2 == 0 ? 0.22 : -0.22);
			Points.Emplace(FRotator(0.0, Crack.yaw, i % 2 == 0 ? 14.0 : -14.0), At + FVector(0.0, 0.0, Height * 0.5), FVector(26.0, 26.0, FMath::Max(1.0, Height)) / 100.0);
		}
	}
	Strips->BatchUpdateInstancesTransforms(0, Lines, false, true, true);
	Spikes->BatchUpdateInstancesTransforms(0, Points, false, true, true);
}

void AForgeCracks::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AForgeCharacter* Target = Hero.Get();
	if (!bOpen || !Target || Field.finished())
	{
		Destroy();
		return;
	}
	if (Target->IsDead())
	{
		Collapse += DeltaSeconds;
		if (Collapse >= CollapseSeconds)
		{
			Destroy();
			return;
		}
		SetActorScale3D(FVector(1.f, 1.f, 1.f - Collapse / CollapseSeconds));
		return;
	}
	const FVector To = Target->GetActorLocation() - GetActorLocation();
	if (Field.tick(DeltaSeconds, To.X, To.Y, FeetOver(Target, GetActorLocation().Z)) && !Target->IsInvulnerable())
	{
		Target->ReceiveTrapHit(Field.config().damageShare, GetActorLocation(), TEXT("grieta"), /*bStagger=*/false);
	}
	Draw();
}
