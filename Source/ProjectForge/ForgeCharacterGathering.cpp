// Recolección del personaje (hito 9, GDD 1.2.3 y bloque 4): E empieza una secuencia automática de golpes, el clic en
// el momento del impacto es un golpe preciso (opcional, solo premia), y moverse, defenderse o recibir un ataque la
// cancela. Las reglas viven en forge/Gathering.h; aquí solo entrada, animación, herramienta en la mano y avisos.
#include "ForgeCharacter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ForgeHandPose.h"
#include "ForgeResourceNode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
const FLinearColor GatherColor(1.f, 0.8f, 0.3f);
const FLinearColor RareColor(0.55f, 0.8f, 1.f);
const FLinearColor DeniedColor(1.f, 0.5f, 0.35f);
constexpr float ApproachSeconds = 0.25f;  // Colocarse a la distancia de la herramienta
constexpr float MoveCancelSeconds = 0.2f;

FString Utf8(const std::string& Text)
{
	return FString(UTF8_TO_TCHAR(Text.c_str()));
}

void PaintPiece(UStaticMeshComponent* Piece, const FLinearColor& Color)
{
	UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(0));
	if (!Paint)
	{
		Paint = Piece->CreateAndSetMaterialInstanceDynamic(0);
	}
	if (Paint)
	{
		Paint->SetVectorParameterValue(TEXT("Color"), Color);
	}
}
} // namespace

forge::GatheringConfig AForgeCharacter::GetGatheringConfig() const
{
	forge::GatheringConfig Settings;
	Settings.strikeSeconds = GatherStrikeSeconds;
	Settings.processSeconds = GatherProcessSeconds;
	Settings.preciseBefore = GatherPreciseBefore;
	Settings.preciseAfter = GatherPreciseAfter;
	Settings.preciseProgress = GatherPreciseProgress;
	Settings.staminaPerStrike = GatherStaminaPerStrike;
	Settings.breakPerWear = ToolBreakPerWear;
	return Settings;
}

FString AForgeCharacter::DescribeGather(const AForgeResourceNode& Node) const
{
	const forge::ResourceDef* Def = Node.GetDef();
	if (!Def)
	{
		return TEXT("usar");
	}
	const FString Name = Utf8(Def->name);
	if (Node.GetState() == forge::NodeState::Felled)
	{
		return FString::Printf(TEXT("procesar el tronco (%s)"), *Name.ToLower());
	}
	const FString Skill = UTF8_TO_TCHAR(forge::skillName(Def->skill));
	const forge::ToolDef* Wanted = forge::findTool(Def->skill, Def->tier);
	const FString WantedName = Wanted ? Utf8(Wanted->name).ToLower() : FString(TEXT("otra herramienta"));
	const forge::GatherCheck Check = forge::checkGather(*Def, GatherTools, ProgressionModel.level(Def->skill));
	switch (Check.block)
	{
	case forge::GatherBlock::Level:
		return FString::Printf(TEXT("%s: necesitas %s %d y %s"), *Name, *Skill, Def->level, *WantedName);
	case forge::GatherBlock::NoTool:
	case forge::GatherBlock::ToolTier:
		return FString::Printf(TEXT("%s: necesitas %s"), *Name, *WantedName);
	case forge::GatherBlock::None:
		break;
	}
	return FString::Printf(TEXT("%s %s"), Def->isTree() ? TEXT("talar") : TEXT("extraer"), *Name.ToLower());
}

// ---------------------------------------------------------------- Empezar y parar

bool AForgeCharacter::StartGather(AForgeResourceNode* Node)
{
	const forge::ResourceDef* Def = Node ? Node->GetDef() : nullptr;
	if (!Def || IsDead() || HandsBusy() || !Node->CanInteract(this) || !GetCharacterMovement()->IsMovingOnGround() ||
		(MoveState != EForgeMoveState::Walking && MoveState != EForgeMoveState::Sprinting && MoveState != EForgeMoveState::Exhausted))
	{
		return false;
	}
	if (forge::materialRoom(GetBelongings(), Def->material, InventorySettings) <= 0)
	{
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Inventario lleno: vende o guarda algo en el pueblo"), DeniedColor, 1.3f);
		return false;
	}
	const int32 Level = ProgressionModel.level(Def->skill);
	const bool bProcess = Node->GetState() == forge::NodeState::Felled;
	const forge::ToolDef* Tool = GatherTools.best(Def->skill, Level);
	if (!bProcess)
	{
		const forge::GatherCheck Check = forge::checkGather(*Def, GatherTools, Level);
		if (!Check.ok())
		{
			ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), DescribeGather(*Node), DeniedColor, 1.3f);
			return false;
		}
		GatherRunState = forge::GatherRun(*Def, *Check.tool, Level, GetGatheringConfig());
	}
	GatherTarget = Node;
	GatherToolId = Tool ? Tool->id : std::string();
	bGatherProcessing = bProcess;
	GatherElapsed = 0.f;
	GatherMoveHeld = 0.f;
	GatherFlashLeft = 0.f;
	bAttackHeld = false;
	AttackHeldTime = 0.f;
	bSprinting = false;
	if (LockedTarget.IsValid())
	{
		ToggleLockOn();
	}
	MoveState = EForgeMoveState::Gathering;
	GetCharacterMovement()->StopMovementImmediately();
	ShowTool(Tool);
	if (bProcess)
	{
		PlayGatherAnim(TEXT("procesar"), GatherProcessSeconds);
	}
	return true;
}

void AForgeCharacter::InterruptGather()
{
	// Lo que corta la recolección corta también el trabajo en una estación (hito 10).
	StopCraft(false);
	if (MoveState != EForgeMoveState::Gathering)
	{
		return;
	}
	GatherRunState.cancel();
	GatherTarget.Reset();
	ShowTool(nullptr);
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->StopSlotAnimation(0.15f, TEXT("DefaultSlot"));
	}
	ReturnToIdleState();
}

void AForgeCharacter::PressPrecise()
{
	switch (IsCrafting() ? CraftRunState.press() : GatherRunState.press())
	{
	case forge::PreciseResult::Hit:
		GatherFlashLeft = 0.45f;
		bGatherFlashHit = true;
		break;
	case forge::PreciseResult::Miss:
		GatherFlashLeft = 0.25f;
		bGatherFlashHit = false;
		break;
	case forge::PreciseResult::Ignored:
		break;
	}
}

void AForgeCharacter::PlayGatherAnim(const TCHAR* Key, float Seconds)
{
	UAnimSequence* Anim = NamedAnim(Key);
	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (Anim && AnimInstance)
	{
		const float Rate = Anim->GetPlayLength() / FMath::Max(0.05f, Seconds);
		AnimInstance->PlaySlotAnimationAsDynamicMontage(Anim, TEXT("DefaultSlot"), 0.08f, 0.12f, Rate);
	}
}

// ---------------------------------------------------------------- Cada fotograma

void AForgeCharacter::UpdateGather(float DeltaSeconds)
{
	AForgeResourceNode* Node = GatherTarget.Get();
	const forge::ResourceDef* Def = Node ? Node->GetDef() : nullptr;
	GatherMoveHeld = MoveInput.SizeSquared() > 0.01 ? GatherMoveHeld + DeltaSeconds : 0.f;
	if (!Def || GatherMoveHeld >= MoveCancelSeconds)
	{
		InterruptGather();
		return;
	}
	GatherElapsed += DeltaSeconds;
	GatherFlashLeft = FMath::Max(0.f, GatherFlashLeft - DeltaSeconds);

	// De cara al recurso y a la distancia de la herramienta.
	const FVector Point = Node->GetInteractPointFor(this);
	const FVector Away = (GetActorLocation() - Point).GetSafeNormal2D();
	if (!Away.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), (-Away).Rotation(), DeltaSeconds, 14.f));
		if (GatherElapsed < ApproachSeconds)
		{
			const float Gap = Node->GetStandDistance() - FVector::Dist2D(GetActorLocation(), Point);
			const float Share = FMath::Clamp(DeltaSeconds / FMath::Max(DeltaSeconds, ApproachSeconds - GatherElapsed + DeltaSeconds), 0.f, 1.f);
			AddActorWorldOffset(Away * Gap * Share, true);
		}
	}

	if (bGatherProcessing)
	{
		if (GatherElapsed >= GatherProcessSeconds)
		{
			const double Precise = Node->GetPreciseShare();
			Node->OnProcessed();
			FinishGather(*Def, Precise, Point);
			InterruptGather();
		}
		return;
	}

	const forge::GatherRun::Step Step = GatherRunState.tick(DeltaSeconds, StaminaModel.exhausted());
	if (Step.impacts > 0)
	{
		// La estamina baja con cada golpe hasta que la disciplina lo hace gratis (nivel 80); agotado, se golpea más lento.
		const double Cost = forge::gatherStaminaCost(ProgressionModel.level(Def->skill), GetGatheringConfig());
		if (Cost > 0.0)
		{
			StaminaModel.trySpend(Cost);
		}
		Node->OnToolImpact();
		ShakeStrength = FMath::Max(ShakeStrength, 0.12f * CameraShakeScale);
	}
	if (Step.completed)
	{
		const double Precise = GatherRunState.preciseShare();
		Node->OnStrikesDone(this, Precise);
		if (!Def->isTree())
		{
			FinishGather(*Def, Precise, Point);
		}
		InterruptGather();
		return;
	}
	if (Step.strikesStarted > 0)
	{
		const TCHAR* Key = TEXT("talar");
		if (!Def->isTree())
		{
			// Las rocas anchas son bajas por el borde: se mira qué altura tienen donde cae la punta y se pica más abajo.
			const FVector Tip = Point + Away * (Node->GetStandDistance() - PickTipForward);
			const TCHAR* const Keys[] = {TEXT("picar"), TEXT("picar_medio"), TEXT("picar_bajo")};
			float Surface = Node->GetRockHeightAt(Tip);
			if (Surface <= 0.f)
			{
				// La punta se queda a unos cm del borde: manda la pared que tiene justo detrás, no el suelo.
				Surface = Node->GetRockHeightAt(Tip - Away * PickTipSlack);
			}
			const int32 Pick = forge::strikeForSurface(Surface, std::vector<double>(PickTipHeights.GetData(), PickTipHeights.GetData() + PickTipHeights.Num()));
			Key = Keys[FMath::Clamp(Pick, 0, static_cast<int32>(UE_ARRAY_COUNT(Keys)) - 1)];
			Key = NamedAnim(Key) ? Key : Keys[0];  // Sin regenerar las animaciones, la de siempre
		}
		PlayGatherAnim(Key, static_cast<float>(GatherRunState.strikeSeconds()));
	}
}

void AForgeCharacter::FinishGather(const forge::ResourceDef& Def, double PreciseShare, const FVector& Where)
{
	const forge::GatherOutcome Result = forge::completeGather(Def, GatherToolId, PreciseShare, ProgressionModel, GatherTools,
		GatherTotals, Rng, GetGatheringConfig(), ExperienceSettings);
	const double XpBefore = ProgressionModel.xp(Def.skill);
	ApplyAwards(Result.awards, "recoleccion");
	const double Gained = ProgressionModel.xp(Def.skill) - XpBefore;

	FVector TextAt = Where + FVector(0.f, 0.f, 110.f);
	auto Say = [this, &TextAt](const FString& Text, const FLinearColor& Color, float Scale)
	{
		ShowFloatingText(TextAt, Text, Color, Scale);
		TextAt.Z += 32.f;
	};
	Say(FString::Printf(TEXT("+%.0f XP %s"), Gained, UTF8_TO_TCHAR(forge::skillName(Def.skill))), FLinearColor(0.7f, 1.f, 0.7f), 1.2f);
	for (const forge::MaterialStack& Item : Result.materials)
	{
		const int32 Fits = CollectMaterial(Item.id, Item.count);
		const bool bRare = Item.id == Def.rareMaterial;
		if (Fits < Item.count)
		{
			Say(FString::Printf(TEXT("Inventario lleno: %d %s se quedan"), Item.count - Fits, *Utf8(Item.id)), DeniedColor, 1.3f);
		}
		if (Fits <= 0)
		{
			continue;
		}
		Say(FString::Printf(TEXT("+%d %s%s"), Fits, *Utf8(Item.id), bRare ? TEXT("  (hallazgo raro)") : TEXT("")), bRare ? RareColor : GatherColor, 1.5f);
	}
	if (Result.discovery)
	{
		Say(TEXT("Material descubierto"), RareColor, 1.3f);
	}
	if (Result.milestone > 0)
	{
		Say(FString::Printf(TEXT("Hito: %d unidades recogidas"), Result.milestone), RareColor, 1.4f);
	}
	if (!Result.brokenTool.empty())
	{
		const forge::ToolDef* Broken = forge::findTool(Result.brokenTool);
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f),
			FString::Printf(TEXT("Se ha roto: %s"), Broken ? *Utf8(Broken->name) : TEXT("herramienta")), DeniedColor, 1.7f);
	}

	forge::MetricEvent& Event = Metrics.add(SessionTime(), "recoleccion");
	Event.tags.push_back({"recurso", Def.id});
	Event.tags.push_back({"herramienta", GatherToolId});
	Event.values.push_back({"unidades", static_cast<double>(Result.units)});
	Event.values.push_back({"precision", PreciseShare});
	Event.values.push_back({"raro", Result.rare ? 1.0 : 0.0});
	Event.values.push_back({"rota", Result.brokenTool.empty() ? 0.0 : 1.0});
}

void AForgeCharacter::RefillBasicTools()
{
	// La herramienta de bronce la vende siempre el comerciante (9.4). Si no te queda ninguna que puedas usar y no te
	// llegan las monedas, el herrero te la da: una rotura nunca bloquea el avance.
	for (const forge::Skill Skill : {forge::Skill::Mining, forge::Skill::Woodcutting})
	{
		const forge::ToolDef* Basic = forge::findTool(Skill, 1);
		if (Basic && !GatherTools.best(Skill, ProgressionModel.level(Skill)) && forge::deservesFreeTool(Trade, Basic->id, TradeSettings))
		{
			GatherTools.give(Basic->id);
			ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 150.f), FString::Printf(TEXT("El herrero te da: %s"), *Utf8(Basic->name)), GatherColor, 1.5f);
			Metrics.add(SessionTime(), "herramienta_repuesta");
		}
	}
}

FString AForgeCharacter::GetToolSummary() const
{
	FString Out;
	for (const auto& Entry : GatherTools.items())
	{
		if (const forge::ToolDef* Tool = forge::findTool(Entry.first))
		{
			Out += FString::Printf(TEXT("%s%s: %s"), Out.IsEmpty() ? TEXT("") : TEXT("   |   "), *Utf8(Tool->name),
				UTF8_TO_TCHAR(forge::toolConditionName(GatherTools.condition(Entry.first))));
		}
	}
	return Out.IsEmpty() ? FString(TEXT("Sin herramientas: compra otras al comerciante")) : Out;
}

float AForgeCharacter::GetGatherProgress() const
{
	return bGatherProcessing ? FMath::Clamp(GatherElapsed / FMath::Max(0.05f, GatherProcessSeconds), 0.f, 1.f)
							 : static_cast<float>(GatherRunState.progress());
}

// ---------------------------------------------------------------- Herramienta en la mano

void AForgeCharacter::ShowTool(const forge::ToolDef* Tool)
{
	// Mientras se recolecta, la herramienta sustituye a la espada en la mano.
	SwordPivot->SetVisibility(!Tool && ActiveFamily == forge::WeaponFamily::Sword, true);
	ToolPivot->SetVisibility(Tool != nullptr, true);
	if (!Tool)
	{
		return;
	}
	// Mango a lo largo de X (la mano izquierda va 26 cm por debajo de la derecha) y filo hacia +Y (los nudillos).
	ToolHandleMesh->SetRelativeScale3D(FVector(0.84f, 0.035f, 0.035f));
	ToolHandleMesh->SetRelativeLocation(FVector(14.f, 0.f, 0.f));
	if (Tool->skill == forge::Skill::Mining)
	{
		ToolHeadMesh->SetRelativeScale3D(FVector(0.05f, 0.52f, 0.045f));
		ToolHeadMesh->SetRelativeLocation(FVector(52.f, 4.f, 0.f));
	}
	else
	{
		ToolHeadMesh->SetRelativeScale3D(FVector(0.14f, 0.18f, 0.03f));
		ToolHeadMesh->SetRelativeLocation(FVector(49.f, 8.f, 0.f));
	}
	PaintPiece(ToolHandleMesh, FLinearColor(0.25f, 0.14f, 0.06f));
	PaintPiece(ToolHeadMesh, Tool->tier >= 2 ? FLinearColor(0.42f, 0.47f, 0.52f) : FLinearColor(0.55f, 0.30f, 0.09f));

	AttachToolPivot();
}

void AForgeCharacter::ShowCraftTool(const forge::RecipeDef& Recipe)
{
	const bool bProcess = Recipe.kind == forge::CraftKind::Processing;
	if (Recipe.station == forge::CraftStation::Furnace)
	{
		ShowTool(nullptr);  // El fuelle se mueve con las dos manos vacías
		SwordPivot->SetVisibility(false, true);
		return;
	}
	SwordPivot->SetVisibility(false, true);
	ToolPivot->SetVisibility(true, true);
	const FLinearColor Wood(0.25f, 0.14f, 0.06f);
	const FLinearColor Metal(0.30f, 0.31f, 0.33f);
	if (Recipe.station == forge::CraftStation::Bench && bProcess)
	{
		// Sierra: mango corto en la mano y hoja larga hacia delante.
		ToolHandleMesh->SetRelativeScale3D(FVector(0.13f, 0.06f, 0.03f));
		ToolHandleMesh->SetRelativeLocation(FVector::ZeroVector);
		ToolHeadMesh->SetRelativeScale3D(FVector(0.11f, 0.58f, 0.006f));
		ToolHeadMesh->SetRelativeLocation(FVector(0.f, 32.f, 0.f));
	}
	else
	{
		// Martillo de forja o maza de carpintero, a una mano.
		const bool bMallet = Recipe.station == forge::CraftStation::Bench;
		ToolHandleMesh->SetRelativeScale3D(FVector(0.36f, 0.03f, 0.03f));
		ToolHandleMesh->SetRelativeLocation(FVector(11.f, 0.f, 0.f));
		ToolHeadMesh->SetRelativeScale3D(bMallet ? FVector(0.09f, 0.15f, 0.08f) : FVector(0.055f, 0.16f, 0.055f));
		ToolHeadMesh->SetRelativeLocation(FVector(27.f, 1.f, 0.f));
	}
	PaintPiece(ToolHandleMesh, Wood);
	PaintPiece(ToolHeadMesh, Recipe.station == forge::CraftStation::Bench && !bProcess ? FLinearColor(0.42f, 0.27f, 0.13f) : Metal);
	AttachToolPivot();
}

void AForgeCharacter::AttachToolPivot()
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	const USkeletalMesh* Asset = MeshComp->GetSkeletalMeshAsset();
	const FName Hand(TEXT("hand_r"));
	if (!Asset || !MeshComp->DoesSocketExist(Hand))
	{
		ToolPivot->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
		ToolPivot->SetRelativeTransform(FTransform(FRotator(60.f, 0.f, 0.f), FVector(35.f, 35.f, 0.f)));
		return;
	}
	ToolPivot->AttachToComponent(MeshComp, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Hand);
	FQuat Rotation = FQuat::Identity;
	FVector Location = FVector::ZeroVector;
	ForgeComputeHandGripPose(Asset, Rotation, Location);
	ToolPivot->SetRelativeTransform(FTransform(Rotation, Location));
}

// ---------------------------------------------------------------- Panel de pruebas

void AForgeCharacter::ForgeHerramienta(const FString& Id)
{
	const FString Wanted = Id.TrimStartAndEnd().ToLower();
	EnsureTestSlot();
	bool bAny = false;
	for (const forge::ToolDef& Tool : forge::toolCatalog())
	{
		// «acero» da las dos; «pico_acero», solo esa.
		if (!Wanted.IsEmpty() && Utf8(Tool.id).Contains(Wanted))
		{
			GatherTools.give(Tool.id);
			bAny = true;
		}
	}
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), bAny ? GetToolSummary() : FString(TEXT("Herramientas: bronce, acero, pico_acero, hacha_acero...")),
		bAny ? GatherColor : DeniedColor, 1.2f);
}

void AForgeCharacter::ForgeDesgaste(float Usos)
{
	EnsureTestSlot();
	std::map<std::string, double> Items = GatherTools.items();
	for (auto& Entry : Items)
	{
		Entry.second = FMath::Max(0.f, Usos);
	}
	GatherTools.restore(Items);
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), GetToolSummary(), GatherColor, 1.2f);
}

void AForgeCharacter::ForgeRecursos()
{
	InterruptGather();
	for (TActorIterator<AForgeResourceNode> It(GetWorld()); It; ++It)
	{
		It->ResetNode();
	}
}

void AForgeCharacter::ForgeRecolectar(const FString& Id)
{
	// Te lleva junto al recurso más cercano de ese tipo y empieza (también sirve para probar sin teclado).
	const FString Wanted = Id.TrimStartAndEnd().ToLower();
	AForgeResourceNode* Best = nullptr;
	double BestDistance = TNumericLimits<double>::Max();
	for (TActorIterator<AForgeResourceNode> It(GetWorld()); It; ++It)
	{
		const double Distance = FVector::DistSquared2D(It->GetInteractPointFor(this), GetActorLocation());
		if (It->CanInteract(this) && It->ResourceId.Contains(Wanted) && Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = *It;
		}
	}
	if (!Best)
	{
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Recursos: cobre, estano, carbon, hierro, pino, roble"), DeniedColor, 1.2f);
		return;
	}
	InterruptGather();
	if (!Best->IsInReach(this))
	{
		// Del lado del pueblo, que es el despejado.
		const FVector Side = (-Best->GetInteractPointFor(this)).GetSafeNormal2D();
		const FVector Point = Best->GetWorkPoint(this, Best->GetInteractPointFor(this) + Side * 500.f);
		SetActorLocation(Point + Side * Best->GetStandDistance() + FVector(0.f, 0.f, 105.f), false, nullptr, ETeleportType::TeleportPhysics);
		SetActorRotation((-Side).Rotation());
		if (Controller)
		{
			Controller->SetControlRotation((-Side).Rotation());
		}
	}
	StartGather(Best);
}
