#include "ForgeGameMode.h"

#include "ForgeCharacter.h"
#include "ForgeFeel.h"
#include "ForgeGraphics.h"
#include "ForgeGraphicsBench.h"
#include "ForgeHUD.h"

#include "Animation/SkeletalMeshActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "TimerManager.h"

AForgeGameMode::AForgeGameMode()
{
	DefaultPawnClass = AForgeCharacter::StaticClass();
	HUDClass = AForgeHUD::StaticClass();
}

forge::EliteConfig AForgeGameMode::GetEliteConfig() const
{
	forge::EliteConfig E;
	E.healthMultiplier = EliteHealthMultiplier;
	E.breakMultiplier = EliteBreakMultiplier;
	E.tokenCost = EliteTokenCost;
	E.levelBonus = EliteLevelBonus;
	E.armoredDamageTaken = ArmoredDamageTaken;
	E.armoredBreakResistance = ArmoredBreakResistance;
	E.frenziedTelegraphScale = FrenziedTelegraphScale;
	E.frenziedGapScale = FrenziedGapScale;
	E.frenziedRecoverScale = FrenziedRecoverScale;
	E.immovableStabilityBonus = ImmovableStabilityBonus;
	E.immovableUnblockableChance = ImmovableUnblockableChance;
	E.vengefulHits = VengefulHits;
	E.warlordRecoverScale = WarlordRecoverScale;
	return E;
}

forge::LootConfig AForgeGameMode::GetLootConfig() const
{
	forge::LootConfig L;
	L.eliteChanceMultiplier = EliteLootChanceMultiplier;
	L.eliteExtraCount = EliteLootExtraCount;
	return L;
}

void AForgeGameMode::BeginPlay()
{
	Super::BeginPlay();
	Director.setCapacity(MaxAttackTokens);
	Feel = GetWorld()->SpawnActor<AForgeFeel>();
	Graphics = GetWorld()->SpawnActor<AForgeGraphics>();
	AForgeGraphicsBench::StartFromCommandLine(GetWorld());

	// Árboles de la zona (mallas esqueléticas de Megaplants, etiqueta "ArbolQuieto"): sin huesos calculados se
	// dibujan emborronados, y actualizarlos cada fotograma cuesta ~7 ms en el hilo de juego. Así que se calcula
	// la pose de todos (también los que no se ven ahora) y se congelan medio segundo después.
	TArray<TWeakObjectPtr<USkeletalMeshComponent>> Trees;
	for (TActorIterator<ASkeletalMeshActor> It(GetWorld()); It; ++It)
	{
		USkeletalMeshComponent* Mesh = It->GetSkeletalMeshComponent();
		if (!Mesh || !It->ActorHasTag(TEXT("ArbolQuieto"))) continue;
		Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Mesh->bNoSkeletonUpdate = false;
		Mesh->RefreshBoneTransforms();
		Trees.Add(Mesh);
	}
	FTimerHandle FreezeTrees;
	GetWorldTimerManager().SetTimer(FreezeTrees, [Trees]()
	{
		for (const TWeakObjectPtr<USkeletalMeshComponent>& Mesh : Trees)
		{
			if (!Mesh.IsValid()) continue;
			Mesh->bNoSkeletonUpdate = true;
			Mesh->SetComponentTickEnabled(false);
		}
	}, 0.5f, false);
}
