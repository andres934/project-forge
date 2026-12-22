#include "ForgeRift.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ForgeCharacter.h"
#include "ForgeDungeonLook.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
constexpr int32 ShardCount = 9;
constexpr float TearHeight = 330.f;
constexpr float TearWidth = 190.f;
} // namespace

AForgeRift::AForgeRift()
{
	PrimaryActorTick.bCanEverTick = true;
	InteractRadius = 300.f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Base"));
	Tear = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Desgarro"));
	Tear->SetupAttachment(RootComponent);
	Tear->SetRelativeLocation(FVector(0.f, 0.f, TearHeight * 0.5f + 15.f));
	Tear->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Tear->SetCastShadow(false);
	Barrier = CreateDefaultSubobject<UBoxComponent>(TEXT("Barrera"));
	Barrier->SetupAttachment(RootComponent);
	Barrier->SetRelativeLocation(FVector(0.f, 0.f, TearHeight * 0.5f));
	Barrier->SetBoxExtent(FVector(15.f, TearWidth * 0.5f, TearHeight * 0.5f));
	Barrier->SetCollisionProfileName(TEXT("BlockAll"));
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Luz"));
	Light->SetupAttachment(RootComponent);
	Light->SetRelativeLocation(FVector(0.f, 0.f, 180.f));
	Light->SetCastShadows(false);
	Light->SetAttenuationRadius(900.f);
	Light->SetLightColor(ForgeDungeonLook::Anomaly);
	for (int32 i = 0; i < ShardCount; ++i)
	{
		UStaticMeshComponent* Shard = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Esquirla%d"), i));
		Shard->SetupAttachment(RootComponent);
		Shard->SetCollisionProfileName(TEXT("BlockAll"));
		Shards.Add(Shard);
	}
}

void AForgeRift::BeginPlay()
{
	Super::BeginPlay();
	TearPaint = ForgeDungeonLook::Glow(this, ForgeDungeonLook::Anomaly, 6.f);
	ForgeDungeonLook::Dress(Tear, TEXT("Sphere"), TearPaint, FVector(16.f, TearWidth, TearHeight));
	// Bloques de piedra rota en arco alrededor del desgarro (el plano local YZ; X atraviesa la grieta).
	UMaterialInstanceDynamic* Rock = ForgeDungeonLook::Stone(this, FLinearColor(0.10f, 0.09f, 0.13f));
	for (int32 i = 0; i < Shards.Num(); ++i)
	{
		const float Turn = FMath::DegreesToRadians(-30.f + 240.f * i / (ShardCount - 1));  // De un lado del suelo al otro, por arriba
		const float Jitter = (i * 37 % 11) / 11.f;
		const FVector At(0.f, FMath::Cos(Turn) * (TearWidth * 0.5f + 55.f), TearHeight * 0.5f + FMath::Sin(Turn) * (TearHeight * 0.5f + 45.f));
		ForgeDungeonLook::Dress(Shards[i], TEXT("Cube"), Rock, FVector(70.f + 40.f * Jitter, 70.f, 130.f + 60.f * Jitter));
		Shards[i]->SetRelativeLocation(At);
		// Con giro positivo el bloque se inclina hacia +Y: el signo menos lo deja siguiendo el arco, sin tapar el desgarro.
		Shards[i]->SetRelativeRotation(FRotator(12.f * (Jitter - 0.5f), 25.f * (Jitter - 0.5f), 20.f * Jitter - FMath::RadiansToDegrees(Turn)));
	}
}

FString AForgeRift::GetInteractPromptFor(const AActor* User) const
{
	const AForgeCharacter* Hero = Cast<AForgeCharacter>(User);
	if (!Hero)
	{
		return TEXT("usar");
	}
	const forge::DungeonRun& Run = Hero->GetDungeonRun();
	if (bExit)
	{
		return Run.completed() ? TEXT("volver con el botin") : TEXT("salir con el botin (la mazmorra desaparece)");
	}
	if (Run.riftOpen())
	{
		return FString::Printf(TEXT("entrar en la anomalia (nivel %d)"), Run.level());
	}
	const int32 Left = FMath::CeilToInt(static_cast<float>(Run.closedLeft()));
	return FString::Printf(TEXT("la grieta esta cerrada, se abre en %d:%02d"), Left / 60, Left % 60);
}

void AForgeRift::Interact(AActor* User)
{
	if (AForgeCharacter* Hero = Cast<AForgeCharacter>(User))
	{
		Hero->UseRift(this);
	}
}

void AForgeRift::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AForgeCharacter* Hero = Cast<AForgeCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const bool bOpen = bExit || !Hero || Hero->GetDungeonRun().riftOpen();
	Phase += DeltaSeconds;
	Opening = FMath::FInterpTo(Opening, bOpen ? 1.f : 0.f, DeltaSeconds, 2.f);
	const float Pulse = 1.f + 0.06f * FMath::Sin(Phase * 2.1f) + 0.03f * FMath::Sin(Phase * 5.3f);
	Tear->SetRelativeScale3D(FVector(0.16f, TearWidth / 100.f * FMath::Lerp(0.08f, 1.f, Opening) * Pulse, TearHeight / 100.f * FMath::Lerp(0.7f, 1.f, Opening)));
	Light->SetIntensity(FMath::Lerp(1500.f, 20000.f, Opening) * Pulse);
	if (TearPaint)
	{
		TearPaint->SetScalarParameterValue(TEXT("Fuerza"), FMath::Lerp(1.f, 6.f, Opening) * Pulse);
	}
}
