#include "ForgeDungeonParts.h"

#include "Components/StaticMeshComponent.h"
#include "ForgeCharacter.h"
#include "ForgeDungeonLook.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

// ---------------------------------------------------------------- Sello

AForgeDungeonSeal::AForgeDungeonSeal()
{
	PrimaryActorTick.bCanEverTick = true;
	InteractRadius = 350.f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	Slab = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Losa"));
	Slab->SetupAttachment(RootComponent);
	Slab->SetCollisionProfileName(TEXT("BlockAll"));
}

void AForgeDungeonSeal::Setup(float Width, float Height, bool bInBoss)
{
	bBoss = bInBoss;
	SlabHeight = Height;
	UMaterialInstanceDynamic* Paint = bBoss ? ForgeDungeonLook::Glow(this, ForgeDungeonLook::Danger, 1.2f) : ForgeDungeonLook::Glow(this, ForgeDungeonLook::Anomaly, 1.2f);
	ForgeDungeonLook::Dress(Slab, TEXT("Cube"), Paint, FVector(40.f, Width, Height));
	ApplyLift();
}

void AForgeDungeonSeal::ApplyLift()
{
	Slab->SetRelativeLocation(FVector(0.f, 0.f, SlabHeight * 0.5f - Sunk * (SlabHeight + 5.f)));
	Slab->SetVisibility(Sunk < 0.999f);
}

void AForgeDungeonSeal::SetOpen(bool bInOpen, bool bInstant)
{
	if (bOpen != bInOpen)
	{
		bOpen = bInOpen;
		// Se puede pasar en cuanto empieza a abrirse; al cerrarse bloquea desde el principio.
		Slab->SetCollisionEnabled(bOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	}
	if (bInstant)
	{
		Sunk = bOpen ? 1.f : 0.f;
		ApplyLift();
	}
}

void AForgeDungeonSeal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Want = bOpen ? 1.f : 0.f;
	if (Sunk != Want)
	{
		Sunk = FMath::FInterpConstantTo(Sunk, Want, DeltaSeconds, bOpen ? 1.4f : 3.f);
		ApplyLift();
	}
}

bool AForgeDungeonSeal::CanInteract(const AActor* User) const
{
	const AForgeCharacter* Hero = Cast<AForgeCharacter>(User);
	return bBoss && !bOpen && Hero && Hero->GetDungeonRun().canOpenBossDoor();
}

void AForgeDungeonSeal::Interact(AActor* User)
{
	if (AForgeCharacter* Hero = Cast<AForgeCharacter>(User))
	{
		Hero->GetDungeonRun().openBossDoor();
	}
}

// ---------------------------------------------------------------- Cofre

AForgeChest::AForgeChest()
{
	PrimaryActorTick.bCanEverTick = true;
	InteractRadius = 220.f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	Box = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Caja"));
	Box->SetupAttachment(RootComponent);
	Box->SetRelativeLocation(FVector(0.f, 0.f, 35.f));
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Bisagra"));
	Hinge->SetupAttachment(RootComponent);
	Hinge->SetRelativeLocation(FVector(-40.f, 0.f, 70.f));
	Lid = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Tapa"));
	Lid->SetupAttachment(Hinge);
	Lid->SetRelativeLocation(FVector(40.f, 0.f, 10.f));
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	Lid->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AForgeChest::Setup(int32 InRoom, bool bAlreadyOpen)
{
	Room = InRoom;
	bOpened = bAlreadyOpen;
	LidAngle = bOpened ? 100.f : 0.f;
	ForgeDungeonLook::Dress(Box, TEXT("Cube"), ForgeDungeonLook::Stone(this, FLinearColor(0.28f, 0.15f, 0.06f)), FVector(80.f, 130.f, 70.f));
	ForgeDungeonLook::Dress(Lid, TEXT("Cube"), ForgeDungeonLook::Glow(this, ForgeDungeonLook::Gold, 0.6f), FVector(84.f, 134.f, 20.f));
	Hinge->SetRelativeRotation(FRotator(LidAngle, 0.f, 0.f));
}

bool AForgeChest::CanInteract(const AActor* User) const
{
	const AForgeCharacter* Hero = Cast<AForgeCharacter>(User);
	return !bOpened && !IsHidden() && Hero && Hero->GetDungeonRun().chestAvailable(Room);
}

void AForgeChest::Interact(AActor* User)
{
	if (AForgeCharacter* Hero = Cast<AForgeCharacter>(User))
	{
		bOpened = true;
		Hero->OpenDungeonChest(Room, GetActorLocation() + FVector(0.f, 0.f, 110.f));
	}
}

void AForgeChest::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Want = bOpened ? 100.f : 0.f;
	if (LidAngle != Want)
	{
		LidAngle = FMath::FInterpConstantTo(LidAngle, Want, DeltaSeconds, 220.f);
		Hinge->SetRelativeRotation(FRotator(LidAngle, 0.f, 0.f));
	}
}

// ---------------------------------------------------------------- Placa de púas

AForgeDungeonTrap::AForgeDungeonTrap()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	PlateMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Placa"));
	PlateMesh->SetupAttachment(RootComponent);
	PlateMesh->SetRelativeLocation(FVector(0.f, 0.f, 1.f));
	PlateMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlateMesh->SetCastShadow(false);
	SpikeRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Puas"));
	SpikeRoot->SetupAttachment(RootComponent);
	SpikeRoot->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
}

void AForgeDungeonTrap::Setup(const forge::TrapPlate& InPlate, const forge::TrapConfig& InConfig)
{
	Plate = InPlate;
	Config = InConfig;
	PlatePaint = ForgeDungeonLook::Glow(this, FLinearColor(0.05f, 0.05f, 0.06f), 0.3f);
	ForgeDungeonLook::Dress(PlateMesh, TEXT("Cube"), PlatePaint, FVector(Plate.sx, Plate.sy, 4.f));
	UMaterialInstanceDynamic* Metal = ForgeDungeonLook::Stone(this, FLinearColor(0.35f, 0.35f, 0.4f));
	const int32 Across = 4, Along = 6;
	const bool bLongX = Plate.sx > Plate.sy;
	const int32 CountX = bLongX ? Along : Across, CountY = bLongX ? Across : Along;
	for (int32 X = 0; X < CountX; ++X)
	{
		for (int32 Y = 0; Y < CountY; ++Y)
		{
			UStaticMeshComponent* Spike = NewObject<UStaticMeshComponent>(this);
			Spike->SetupAttachment(SpikeRoot);
			Spike->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			ForgeDungeonLook::Dress(Spike, TEXT("Cone"), Metal, FVector(22.f, 22.f, 80.f));
			Spike->SetRelativeLocation(FVector(((X + 0.5) / CountX - 0.5) * Plate.sx, ((Y + 0.5) / CountY - 0.5) * Plate.sy, 40.0));
			Spike->RegisterComponent();
			Spikes.Add(Spike);
		}
	}
}

void AForgeDungeonTrap::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	const forge::TrapPhase Phase = forge::trapPhase(Time, Plate, Config);
	if (Phase != Last)
	{
		Last = Phase;
		bHitThisCycle = false;
		if (PlatePaint)
		{
			const FLinearColor Color = Phase == forge::TrapPhase::Safe ? FLinearColor(0.05f, 0.05f, 0.06f)
				: Phase == forge::TrapPhase::Warning                   ? FLinearColor(1.f, 0.45f, 0.05f)
																	   : ForgeDungeonLook::Danger;
			PlatePaint->SetVectorParameterValue(TEXT("Color"), Color);
			PlatePaint->SetScalarParameterValue(TEXT("Fuerza"), Phase == forge::TrapPhase::Safe ? 0.3f : 2.f);
		}
	}
	const float Up = Phase == forge::TrapPhase::Active ? 0.f : -90.f;
	SpikeRoot->SetRelativeLocation(FVector(0.f, 0.f, FMath::FInterpTo(SpikeRoot->GetRelativeLocation().Z, Up, DeltaSeconds, 18.f)));

	AForgeCharacter* Hero = Cast<AForgeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (Phase != forge::TrapPhase::Active || bHitThisCycle || !Hero || Hero->IsDead())
	{
		return;
	}
	const FVector Offset = Hero->GetActorLocation() - GetActorLocation();
	const double Feet = Offset.Z - Hero->GetSimpleCollisionHalfHeight();
	if (FMath::Abs(Offset.X) <= Plate.sx * 0.5 && FMath::Abs(Offset.Y) <= Plate.sy * 0.5 && Feet < 60.0 && !Hero->IsInvulnerable())
	{
		bHitThisCycle = true;
		Hero->ReceiveTrapHit(Config.damageShare, GetActorLocation());
	}
}
