// Fabricación y equipo del personaje (hito 10, GDD 1.2.4, bloque 3 y 4.1): E en una estación abre sus recetas, el
// trabajo sigue solo unidad a unidad y, al forjar o tallar, el clic en la franja verde es un golpe preciso opcional.
// Moverse, E, defenderse o recibir un ataque lo deja sin gastar los materiales de la unidad a medias.
// Las reglas viven en forge/Crafting.h, forge/Gear.h y forge/SmithQuest.h.
#include "ForgeCharacter.h"

#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ForgeSmith.h"
#include "ForgeStation.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
const FLinearColor CraftColor(1.f, 0.8f, 0.3f);
const FLinearColor SmithColor(1.f, 0.85f, 0.5f);
const FLinearColor MilestoneColor(0.55f, 0.8f, 1.f);
const FLinearColor DeniedColor(1.f, 0.5f, 0.35f);
constexpr float ApproachSeconds = 0.25f;
constexpr float MoveCancelSeconds = 0.2f;

FString Utf8(const std::string& Text)
{
	return FString(UTF8_TO_TCHAR(Text.c_str()));
}

FString GearName(const forge::GearItem& Item)
{
	const forge::GearDef* Def = forge::findGear(Item.def);
	return Def ? Utf8(Def->name) : Utf8(Item.def);
}
} // namespace

FLinearColor AForgeCharacter::RarityColor(forge::Rarity Rarity)
{
	switch (Rarity)
	{
	case forge::Rarity::Common: return FLinearColor(0.85f, 0.85f, 0.85f);
	case forge::Rarity::Uncommon: return FLinearColor(0.35f, 0.9f, 0.4f);
	case forge::Rarity::Rare: return FLinearColor(0.35f, 0.65f, 1.f);
	case forge::Rarity::Epic: return FLinearColor(0.75f, 0.4f, 1.f);
	case forge::Rarity::Legendary: return FLinearColor(1.f, 0.6f, 0.15f);
	case forge::Rarity::Unique: return FLinearColor(1.f, 0.25f, 0.35f);
	}
	return FLinearColor::White;
}

// ---------------------------------------------------------------- Ajustes

forge::CraftingConfig AForgeCharacter::GetCraftingConfig() const
{
	forge::CraftingConfig Settings;
	Settings.processSeconds = CraftProcessSeconds;
	Settings.componentStrikes = CraftComponentStrikes;
	Settings.equipmentStrikes = CraftEquipmentStrikes;
	Settings.strikes = GetGatheringConfig();  // Misma franja de precisión que al recolectar
	Settings.strikes.strikeSeconds = CraftStrikeSeconds;
	Settings.uniqueChance = CraftUniqueChance;
	Settings.supplementWeight = CraftSupplementWeight;
	return Settings;
}

forge::GearConfig AForgeCharacter::GetGearConfig() const
{
	forge::GearConfig Settings;
	Settings.revealCombatSeconds = GearRevealSeconds;
	return Settings;
}

forge::GauntletConfig AForgeCharacter::GetGauntletConfig() const
{
	forge::GauntletConfig Settings;
	Settings.damage = WeaponDamage;
	Settings.strengthWeight = WeaponStrengthWeight;
	Settings.stability = BlockStability;
	return Settings;
}

// ---------------------------------------------------------------- Equipo

double AForgeCharacter::GetTotalDefence() const
{
	return GetStatDetail(forge::PropertyType::Defence).value();
}

forge::StatValue AForgeCharacter::GetStatDetail(forge::PropertyType Type) const
{
	switch (Type)
	{
	case forge::PropertyType::Defence: return forge::defenceValue(ProgressionModel, EquipmentDefence + EquipStats.defence, AttributeSettings);
	case forge::PropertyType::Health: return forge::withGear(forge::maxHealth(ProgressionModel, AttributeSettings), EquipStats, Type);
	case forge::PropertyType::Stamina: return forge::withGear(forge::maxStamina(ProgressionModel, AttributeSettings), EquipStats, Type);
	case forge::PropertyType::StaminaRegen: return forge::withGear(forge::staminaRegen(ProgressionModel, AttributeSettings), EquipStats, Type);
	default: break;
	}
	forge::StatValue Value;
	Value.base = Type == forge::PropertyType::Poise ? PlayerStability : 0.0;
	return forge::withGear(Value, EquipStats, Type);
}

double AForgeCharacter::GetMaxStamina() const
{
	return GetStatDetail(forge::PropertyType::Stamina).value();
}

double AForgeCharacter::GetStaminaRegen() const
{
	return GetStatDetail(forge::PropertyType::StaminaRegen).value();
}

void AForgeCharacter::RefreshEquipment()
{
	GauntletWeapon = forge::buildWeapon(Gear, Equipped, forge::WeaponFamily::Gauntlets, GetGauntletConfig(), GetGearConfig(), AttributeSettings);
	SwordWeapon = forge::buildWeapon(Gear, Equipped, forge::WeaponFamily::Sword, GetGauntletConfig(), GetGearConfig(), AttributeSettings);
	AttachSwordVisual();
	RefreshGauntletVisual();
	ArmourVisual.Refresh(GetMesh(), Gear, Equipped);
	if (ActiveFamily == forge::WeaponFamily::Sword && !Equipped.swordReady())
	{
		EquipFamily(forge::WeaponFamily::Gauntlets);
		return;
	}
	ActiveWeapon = GetWeaponOf(ActiveFamily);
	RefreshWeaponStats();
}

void AForgeCharacter::ResetEquipment()
{
	// Se empieza con unos guanteletes básicos (4.1) y sin espada: la primera arma propia se fabrica con el herrero.
	Gear = forge::GearBag();
	Equipped = forge::Loadout();
	Equipped[forge::GearSlot::Gauntlets] = Gear.add(forge::GearBag::starterGauntlets());
	ResetTrade();
	CraftTotals = forge::CraftLog();
	SmithState = forge::SmithQuest();
}

bool AForgeCharacter::UiEquip(int32 Uid)
{
	const forge::GearItem* Item = Gear.find(Uid);
	if (!Item)
	{
		return false;
	}
	if (!CanEditAbilities())
	{
		ShowMenuMessage(TEXT("En combate no se puede cambiar el equipo"));
		return false;
	}
	const forge::EquipCheck Check = forge::equip(Gear, Equipped, Uid, ProgressionModel);
	if (Check.block == forge::EquipBlock::Stored)
	{
		ShowMenuMessage(FString::Printf(TEXT("%s esta en el almacen: sacalo primero"), *GearName(*Item)));
		return false;
	}
	if (!Check.ok())
	{
		ShowMenuMessage(FString::Printf(TEXT("%s: necesitas %s %d"), *GearName(*Item), UTF8_TO_TCHAR(forge::skillName(Check.skill)), Check.level));
		return false;
	}
	RefreshEquipment();
	Metrics.add(SessionTime(), "equipar").tags = {{"objeto", Item->def}};
	CheckFirstWeapon();
	RequestSave(forge::SaveTrigger::Craft);
	return true;
}

bool AForgeCharacter::UiUnequip(forge::GearSlot Slot)
{
	if (!CanEditAbilities())
	{
		ShowMenuMessage(TEXT("En combate no se puede cambiar el equipo"));
		return false;
	}
	const forge::GearItem* Item = Slot < forge::GearSlot::Count ? Gear.find(Equipped[Slot]) : nullptr;
	forge::Belongings Own = GetBelongings();
	const forge::MoveResult Result = forge::unequipGear(Own, Slot, InventorySettings);
	if (Result != forge::MoveResult::Ok)
	{
		ShowMenuMessage(Result == forge::MoveResult::NoRoom ? TEXT("Inventario lleno: haz sitio para quitartelo") : TEXT("No llevas nada ahi"));
		return false;
	}
	RefreshEquipment();
	ShowMenuMessage(FString::Printf(TEXT("%s: guardado en el inventario"), *GearName(*Item)));
	Metrics.add(SessionTime(), "quitar").tags = {{"objeto", Item->def}};
	RequestSave(forge::SaveTrigger::Craft);
	return true;
}

void AForgeCharacter::CheckFirstWeapon()
{
	if (!forge::noteFirstWeapon(SmithState, Gear, Equipped, PlayedSeconds))
	{
		return;
	}
	// Métrica de la Parte IV: tiempo desde que se empieza a recolectar hasta equipar el arma.
	const double Seconds = SmithState.equippedAt - SmithState.acceptedAt;
	forge::MetricEvent& Event = Metrics.add(SessionTime(), "primera_arma");
	Event.tags = {{"arma", forge::familyName(SmithState.weapon)}};
	Event.values = {{"segundos", Seconds}};
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 150.f),
		SmithState.weapon == ActiveFamily ? TEXT("Tu primera arma! Ensenasela al herrero") : TEXT("Tu primera arma! Pulsa X para empunarla"), SmithColor, 1.8f);
}

FString AForgeCharacter::DescribeSwap(int32 Uid) const
{
	const forge::GearItem* Item = Gear.find(Uid);
	const forge::GearDef* Def = Item ? forge::findGear(Item->def) : nullptr;
	if (!Def)
	{
		return FString();
	}
	// Se compara con lo puesto en el arma a la que pertenece la pieza; la armadura, con el arma en la mano.
	forge::Loadout Other = Equipped;
	Other[Def->slot] = Uid;
	forge::WeaponFamily Family = ActiveFamily;
	if (Def->slot == forge::GearSlot::Gauntlets) Family = forge::WeaponFamily::Gauntlets;
	if (Def->slot == forge::GearSlot::Blade || Def->slot == forge::GearSlot::Grip) Family = forge::WeaponFamily::Sword;
	const forge::GearConfig Settings = GetGearConfig();
	// Las propiedades sin revelar no se descuentan aquí: se avisa de que faltan.
	const bool bUnrevealed = !Item->revealed;

	FString Out;
	auto Number = [](double Value, int32 Decimals) { return Decimals > 0 ? FString::Printf(TEXT("%.1f"), Value) : FString::Printf(TEXT("%.0f"), Value); };
	auto Line = [&Out, &Number](const TCHAR* What, double Before, double After, const TCHAR* Unit, double Scale, int32 Decimals)
	{
		const double Change = (After - Before) * Scale;
		if (FMath::Abs(Change) < (Decimals > 0 ? 0.05 : 0.5))
		{
			return;
		}
		Out += FString::Printf(TEXT("\n%s: %s%s  (%s%s)"), What, *Number(After * Scale, Decimals), Unit, Change > 0.0 ? TEXT("+") : TEXT(""), *Number(Change, Decimals));
	};
	const bool bWeaponReady = Family != forge::WeaponFamily::Sword || Other.swordReady();
	if (!forge::isArmour(Def->slot) && bWeaponReady)
	{
		const forge::Weapon Now = forge::buildWeapon(Gear, Equipped, Family, GetGauntletConfig(), Settings, AttributeSettings);
		const forge::Weapon Then = forge::buildWeapon(Gear, Other, Family, GetGauntletConfig(), Settings, AttributeSettings);
		Line(TEXT("Dano del arma"), Now.profile.damage, Then.profile.damage, TEXT(""), 1.0, 1);
		if (!bUnrevealed)
		{
			Line(TEXT("Velocidad"), Now.speed, Then.speed, TEXT(" %"), 100.0, 0);
			Line(TEXT("Impacto"), Now.impact, Then.impact, TEXT(" %"), 100.0, 0);
			Line(TEXT("Bloqueo"), Now.profile.stability, Then.profile.stability, TEXT(" %"), 100.0, 0);
		}
		Line(TEXT("Alcance"), Now.reach, Then.reach, TEXT(" %"), 100.0, 0);
		Line(TEXT("Ventana de parry"), Now.parryWindow, Then.parryWindow, TEXT(" ms"), 1000.0, 0);
	}
	if (forge::isArmour(Def->slot))
	{
		const forge::LoadoutStats Now = forge::loadoutStats(Gear, Equipped, Family, Settings);
		// Las propiedades sin revelar se dejan fuera; lo que la pieza da siempre, no.
		forge::GearBag Known = Gear;
		if (bUnrevealed)
		{
			Known.find(Uid)->properties.clear();
		}
		const forge::LoadoutStats Then = forge::loadoutStats(Known, Other, Family, Settings);
		Line(TEXT("Defensa"), Now.defence, Then.defence, TEXT(""), 1.0, 1);
		for (const forge::PropertyDef& P : forge::propertyCatalog())
		{
			if (P.type != forge::PropertyType::Defence)
			{
				Line(UTF8_TO_TCHAR(P.name), Now[P.type], Then[P.type], P.percent ? TEXT(" %") : TEXT(""), P.percent ? 100.0 : 1.0, 1);
			}
		}
		Line(TEXT("Peso (menos es mas agil)"), Now.armourWeight, Then.armourWeight, TEXT(""), 1.0, 1);
	}
	return Out;
}

// ---------------------------------------------------------------- Estación

AForgeStation* AForgeCharacter::GetStation() const
{
	return ActiveStation.Get();
}

void AForgeCharacter::OpenStation(AForgeStation* Station)
{
	if (!Station || IsDead())
	{
		return;
	}
	if (MenuTab == EForgeMenuTab::Station && ActiveStation == Station)
	{
		SetMenuTab(EForgeMenuTab::None);  // E otra vez la cierra
		return;
	}
	ActiveStation = Station;
	SetMenuTab(EForgeMenuTab::Station);
}

bool AForgeCharacter::UiStartCraft(const forge::RecipeDef& Recipe, int32 Units, const std::string& Supplement)
{
	AForgeStation* Station = ActiveStation.Get();
	if (!Station || !Station->IsInReach(this) || Station->GetKind() != Recipe.station)
	{
		ShowMenuMessage(TEXT("Acercate a la estacion"));
		return false;
	}
	if (IsDead() || HandsBusy() || !GetCharacterMovement()->IsMovingOnGround() ||
		(MoveState != EForgeMoveState::Walking && MoveState != EForgeMoveState::Sprinting && MoveState != EForgeMoveState::Exhausted))
	{
		return false;
	}
	const forge::CraftCheck Check = forge::checkCraft(Recipe, Supplement, ProgressionModel, Expedition, CraftTotals);
	if (!Check.ok())
	{
		switch (Check.block)
		{
		case forge::CraftBlock::Plan: ShowMenuMessage(TEXT("Necesitas aprender su plano")); break;
		case forge::CraftBlock::Level:
			ShowMenuMessage(FString::Printf(TEXT("Necesitas %s %d"), UTF8_TO_TCHAR(forge::skillName(Recipe.skill)), Recipe.level));
			break;
		case forge::CraftBlock::Supplement: ShowMenuMessage(TEXT("Ese suplemento no sirve aqui")); break;
		default: ShowMenuMessage(TEXT("Faltan materiales")); break;
		}
		return false;
	}
	CraftRecipe = &Recipe;
	CraftSupplement = Supplement;
	CraftDone = 0;
	CraftElapsed = 0.f;
	GatherMoveHeld = 0.f;
	GatherFlashLeft = 0.f;
	CraftRunState = forge::CraftRun(Recipe, FMath::Clamp(Units, 1, Check.maxUnits), ProgressionModel.level(Recipe.skill), GetCraftingConfig());
	bAttackHeld = false;
	AttackHeldTime = 0.f;
	bSprinting = false;
	if (LockedTarget.IsValid())
	{
		ToggleLockOn();
	}
	MoveState = EForgeMoveState::Crafting;
	GetCharacterMovement()->StopMovementImmediately();
	SetMenuTab(EForgeMenuTab::None);  // El ratón vuelve al juego: el clic es el golpe preciso
	Station->SetWorking(true);
	ShowCraftTool(Recipe);
	return true;
}

FString AForgeCharacter::GetCraftTitle() const
{
	if (!CraftRecipe)
	{
		return FString();
	}
	const FString Name = Utf8(CraftRecipe->name);
	return CraftRunState.units() > 1 ? FString::Printf(TEXT("%s  (%d de %d)"), *Name, CraftRunState.unit(), CraftRunState.units()) : Name;
}

void AForgeCharacter::StopCraft(bool bFinished)
{
	if (MoveState != EForgeMoveState::Crafting)
	{
		return;
	}
	CraftRunState.cancel();
	CraftRecipe = nullptr;
	if (AForgeStation* Station = ActiveStation.Get())
	{
		Station->SetWorking(false);
	}
	ShowTool(nullptr);
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->StopSlotAnimation(0.15f, TEXT("DefaultSlot"));
	}
	if (CraftDone > 0)
	{
		RequestSave(forge::SaveTrigger::Craft);
	}
	ReturnToIdleState();
	if (bFinished && ActiveStation.IsValid())
	{
		SetMenuTab(EForgeMenuTab::Station);
	}
}

void AForgeCharacter::UpdateCraft(float DeltaSeconds)
{
	AForgeStation* Station = ActiveStation.Get();
	GatherMoveHeld = MoveInput.SizeSquared() > 0.01 ? GatherMoveHeld + DeltaSeconds : 0.f;
	if (!Station || !CraftRecipe || GatherMoveHeld >= MoveCancelSeconds)
	{
		StopCraft(false);
		return;
	}
	CraftElapsed += DeltaSeconds;
	GatherFlashLeft = FMath::Max(0.f, GatherFlashLeft - DeltaSeconds);

	// De cara a la estación y a la distancia de trabajo.
	const FVector Point = Station->GetInteractPoint();
	const FVector Away = (GetActorLocation() - Point).GetSafeNormal2D();
	if (!Away.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), (-Away).Rotation(), DeltaSeconds, 14.f));
		if (CraftElapsed < ApproachSeconds)
		{
			const float Gap = Station->StandDistance - FVector::Dist2D(GetActorLocation(), Point);
			const float Share = FMath::Clamp(DeltaSeconds / FMath::Max(DeltaSeconds, ApproachSeconds - CraftElapsed + DeltaSeconds), 0.f, 1.f);
			AddActorWorldOffset(Away * Gap * Share, true);
		}
	}

	const forge::CraftRun::Step Step = CraftRunState.tick(DeltaSeconds);
	const bool bBench = CraftRecipe->station == forge::CraftStation::Bench;
	if (Step.impacts > 0 && !bBench)
	{
		Station->OnHammer();
		ShakeStrength = FMath::Max(ShakeStrength, 0.1f * CameraShakeScale);
	}
	if (Step.unitDone)
	{
		const bool bMade = FinishCraftUnit(Point);
		if (!bMade || !CraftRunState.next(ProgressionModel.level(CraftRecipe->skill)))
		{
			StopCraft(true);
		}
		return;
	}
	if (Step.strikesStarted > 0)
	{
		const TCHAR* Key = CraftRunState.processing() ? (bBench ? TEXT("serrar") : TEXT("fundir")) : (bBench ? TEXT("tallar") : TEXT("forjar"));
		PlayGatherAnim(Key, CraftRunState.processing() ? CraftProcessSeconds : static_cast<float>(CraftRunState.strikes().strikeSeconds()));
	}
}

bool AForgeCharacter::FinishCraftUnit(const FVector& Where)
{
	const forge::RecipeDef& Recipe = *CraftRecipe;
	const double Precise = CraftRunState.preciseShare();
	const forge::CraftOutcome Out = forge::completeCraft(Recipe, CraftSupplement, Precise, ProgressionModel, Expedition, GatherTools, Gear,
		CraftTotals, Rng, GetCraftingConfig(), GetGearConfig(), ExperienceSettings);
	if (!Out.ok)
	{
		return false;
	}
	++CraftDone;
	// Lo que no cabe en el inventario se queda en el almacén (hito 11).
	bool bStored = false;
	if (Out.gearUid != 0 && forge::usedSlots(GetBelongings(), InventorySettings) > InventorySettings.slots)
	{
		forge::Belongings Own = GetBelongings();
		bStored = forge::storeGear(Own, Out.gearUid) == forge::MoveResult::Ok;
	}
	const double XpBefore = ProgressionModel.xp(Recipe.skill);
	ApplyAwards(Out.awards, "fabricacion");
	const double Gained = ProgressionModel.xp(Recipe.skill) - XpBefore;

	FVector TextAt = Where + FVector(0.f, 0.f, 130.f);
	auto Say = [this, &TextAt](const FString& Text, const FLinearColor& Color, float Scale)
	{
		ShowFloatingText(TextAt, Text, Color, Scale);
		TextAt.Z += 32.f;
	};
	Say(FString::Printf(TEXT("+%.0f XP %s"), Gained, UTF8_TO_TCHAR(forge::skillName(Recipe.skill))), FLinearColor(0.7f, 1.f, 0.7f), 1.2f);
	const forge::GearItem* Item = Gear.find(Out.gearUid);
	if (Item)
	{
		Say(FString::Printf(TEXT("%s: %s, calidad %s%s"), *GearName(*Item), UTF8_TO_TCHAR(forge::rarityName(Item->rarity)), UTF8_TO_TCHAR(forge::qualityName(Item->quality)),
			bStored ? TEXT(" (al almacen)") : TEXT("")),
			RarityColor(Item->rarity), Item->rarity >= forge::Rarity::Epic ? 2.2f : 1.6f);
	}
	else if (const forge::ToolDef* Tool = forge::findTool(Out.toolId))
	{
		Say(FString::Printf(TEXT("%s: nueva, sin desgaste"), *Utf8(Tool->name)), CraftColor, 1.5f);
	}
	else
	{
		Say(FString::Printf(TEXT("+%d %s"), Out.materialCount, *Utf8(Out.material)), CraftColor, 1.5f);
	}
	for (const std::string& Milestone : Out.milestones)
	{
		Say(Utf8(Milestone), MilestoneColor, 1.3f);
	}

	forge::MetricEvent& Event = Metrics.add(SessionTime(), "fabricacion");
	Event.tags.push_back({"receta", Recipe.id});
	if (!CraftSupplement.empty())
	{
		Event.tags.push_back({"suplemento", CraftSupplement});
	}
	if (Item)
	{
		Event.tags.push_back({"rareza", forge::rarityName(Item->rarity)});
		Event.values.push_back({"calidad", Item->quality});
	}
	Event.values.push_back({"precision", Precise});
	Event.values.push_back({"xp", Gained});
	return true;
}

void AForgeCharacter::UpdateEquipment(float DeltaSeconds)
{
	// La pantalla de una estación se cierra al alejarse.
	if (MenuTab == EForgeMenuTab::Station && (!ActiveStation.IsValid() || !ActiveStation->IsInReach(this)))
	{
		SetMenuTab(EForgeMenuTab::None);
	}
	if (MenuTab == EForgeMenuTab::Smith && (!ActiveSmith.IsValid() || !ActiveSmith->IsInReach(this)))
	{
		SetMenuTab(EForgeMenuTab::None);
	}
	// Las propiedades ocultas se descubren peleando un rato con el objeto (3.4).
	if (SinceCombat < AttributeSettings.outOfCombatDelay && !IsDead())
	{
		float Rise = 150.f;
		for (const int Uid : forge::tickReveal(Gear, Equipped, ActiveFamily, DeltaSeconds, GetGearConfig()))
		{
			ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, Rise), FString::Printf(TEXT("Propiedades reveladas: %s"), *GearName(*Gear.find(Uid))), MilestoneColor, 1.5f);
			Rise += 32.f;
		}
	}
}

// ---------------------------------------------------------------- Herrero

FString AForgeCharacter::GetQuestText() const
{
	return Utf8(forge::smithProgress(SmithState, Expedition, Gear).text);
}

bool AForgeCharacter::SmithHasNews() const
{
	const forge::SmithStep Step = forge::smithProgress(SmithState, Expedition, Gear).step;
	return Step == forge::SmithStep::Talk || Step == forge::SmithStep::Return;
}

void AForgeCharacter::TalkToSmith(AForgeSmith* Smith)
{
	if (MenuTab == EForgeMenuTab::Smith)
	{
		SetMenuTab(EForgeMenuTab::None);  // E otra vez lo cierra
		return;
	}
	const FVector At = GetActorLocation() + FVector(0.f, 0.f, 130.f);
	const int32 Revealed = forge::revealAll(Gear);
	if (Revealed > 0)
	{
		ShowFloatingText(At + FVector(0.f, 0.f, 64.f), FString::Printf(TEXT("El herrero revela las propiedades de %d objetos (Tab, Equipo)"), Revealed), MilestoneColor, 1.4f);
	}
	switch (forge::talkToSmith(SmithState))
	{
	case forge::SmithTalk::Choose:
		// Elegir la primera arma, o cambiarla mientras no esté hecha.
		if (Smith)
		{
			ActiveSmith = Smith;
			SetMenuTab(EForgeMenuTab::Smith);
		}
		else
		{
			ShowFloatingText(At, TEXT("Herrero: ") + GetQuestText(), SmithColor, 1.4f);
		}
		break;
	case forge::SmithTalk::Finished:
		ShowFloatingText(At, TEXT("Herrero: buen trabajo. El horno, el yunque y el banco son tuyos cuando quieras"), SmithColor, 1.4f);
		Metrics.add(SessionTime(), "encargo_terminado").values = {{"segundos", PlayedSeconds - SmithState.acceptedAt}};
		RequestSave(forge::SaveTrigger::Craft);
		break;
	case forge::SmithTalk::Nothing:
		if (Revealed == 0)
		{
			ShowFloatingText(At, TEXT("Herrero: traeme lo que forjes y te dire que propiedades tiene"), SmithColor, 1.4f);
		}
		break;
	}
}

bool AForgeCharacter::UiChooseFirstWeapon(forge::WeaponFamily Family)
{
	const forge::FirstWeapon* Weapon = forge::findFirstWeapon(Family);
	forge::SmithQuestConfig Settings;
	Settings.giftIngots = SmithGiftIngots;
	const forge::SmithChoice Choice = forge::chooseFirstWeapon(SmithState, Family, Expedition, PlayedSeconds, Settings);
	if (!Weapon || Choice == forge::SmithChoice::Nothing)
	{
		return false;
	}
	const FVector At = GetActorLocation() + FVector(0.f, 0.f, 130.f);
	const FString Name = Utf8(Weapon->name);
	if (Choice == forge::SmithChoice::Accepted)
	{
		ShowFloatingText(At, FString::Printf(TEXT("Herrero: te ensenare a hacer %s. Toma %d lingote de bronce para empezar"), *Name, Settings.giftIngots), SmithColor, 1.4f);
	}
	else
	{
		ShowFloatingText(At, FString::Printf(TEXT("Herrero: de acuerdo, haremos %s"), *Name), SmithColor, 1.4f);
	}
	Metrics.add(SessionTime(), Choice == forge::SmithChoice::Accepted ? "encargo_aceptado" : "encargo_cambiado").tags = {{"arma", forge::familyName(Family)}};
	SetMenuTab(EForgeMenuTab::None);
	CheckFirstWeapon();  // Por si ya la llevaba puesta
	RequestSave(forge::SaveTrigger::Craft);
	return true;
}

// ---------------------------------------------------------------- Panel de pruebas

int32 AForgeCharacter::GiveTestGear(const std::string& Id)
{
	const forge::RecipeDef* Recipe = forge::findRecipe(Id);
	if (!Recipe || Recipe->output != forge::CraftOutput::Gear)
	{
		return 0;
	}
	return Gear.add(forge::rollGear(*Recipe, ProgressionModel.level(Recipe->skill), 0.0, std::string(), Rng, GetCraftingConfig(), GetGearConfig()));
}

void AForgeCharacter::ForgeDar(const FString& Id, int32 Cantidad)
{
	const FString Wanted = Id.TrimStartAndEnd().ToLower();
	const int32 Count = FMath::Clamp(Cantidad <= 0 ? 1 : Cantidad, 1, 999);
	EnsureTestSlot();
	FString Given;
	std::string Material;
	if (Wanted == TEXT("cuero")) Material = "Cuero curtido";
	else if (Wanted == TEXT("hueso")) Material = "Hueso";
	else if (Wanted == TEXT("resina")) Material = "Resina";
	else if (Wanted == TEXT("cuarzo")) Material = "Esquirla de cuarzo";
	else if (Wanted == TEXT("restos")) Material = "Restos de bronce";
	else if (Wanted == TEXT("nucleo")) Material = "Nucleo de anomalia";
	else if (const forge::RecipeDef* Recipe = forge::findRecipe(TCHAR_TO_UTF8(*Wanted)))
	{
		if (Recipe->output == forge::CraftOutput::Material)
		{
			Material = Recipe->outputId;
		}
		else if (Recipe->output == forge::CraftOutput::Tool)
		{
			GatherTools.give(Recipe->outputId);
			Given = Utf8(Recipe->name);
		}
		else
		{
			for (int32 i = 0; i < FMath::Min(Count, 20); ++i)
			{
				GiveTestGear(Recipe->outputId);
			}
			Given = Utf8(Recipe->name);
		}
	}
	else if (!Wanted.IsEmpty())
	{
		for (const forge::ResourceDef& Resource : forge::resourceCatalog())
		{
			if (Material.empty() && Utf8(Resource.id).Contains(Wanted))
			{
				Material = Resource.material;
			}
		}
	}
	if (!Material.empty())
	{
		Expedition.store(Material, Count);
		Given = FString::Printf(TEXT("%d %s"), Count, *Utf8(Material));
	}
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f),
		Given.IsEmpty() ? FString(TEXT("ForgeDar cobre 10 | lingote_acero 5 | tablones_pino 4 | hueso | hoja_acero | coraza_bronce...")) : TEXT("Recibido: ") + Given,
		Given.IsEmpty() ? DeniedColor : CraftColor, 1.3f);
}

void AForgeCharacter::ForgeEquipar(const FString& Id)
{
	// La última pieza de ese tipo que tengas.
	const std::string Wanted = TCHAR_TO_UTF8(*Id.TrimStartAndEnd().ToLower());
	int32 Uid = 0;
	for (const forge::GearItem& Item : Gear.items())
	{
		Uid = Item.def == Wanted && !Item.stored ? Item.uid : Uid;
	}
	if (Uid == 0 || !UiEquip(Uid))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Forge] No se puede equipar %s"), *Id);
	}
}

void AForgeCharacter::ForgeArmadura(const FString& Metal)
{
	EnsureTestSlot();
	const std::string Wanted = TCHAR_TO_UTF8(*Metal.TrimStartAndEnd().ToLower());
	bool bAny = false;
	for (const forge::GearDef& Def : forge::gearCatalog())
	{
		if (!forge::isArmour(Def.slot))
		{
			continue;
		}
		if (Wanted.empty() || Wanted == "nada")
		{
			Equipped[Def.slot] = 0;
			bAny = true;
		}
		else if (Def.id.size() > Wanted.size() && Def.id.compare(Def.id.size() - Wanted.size() - 1, std::string::npos, "_" + Wanted) == 0)
		{
			forge::equip(Gear, Equipped, GiveTestGear(Def.id), ProgressionModel);
			bAny = true;
		}
	}
	RefreshEquipment();
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f),
		bAny ? FString::Printf(TEXT("Defensa %.0f, vida %.0f, estamina %.0f"), GetTotalDefence(), GetMaxHealth(), GetMaxStamina()) : FString(TEXT("ForgeArmadura cuero | bronce | placas | acero | nada")), CraftColor, 1.4f);
}

void AForgeCharacter::ForgePlano(const FString& Id)
{
	const forge::RecipeDef* Recipe = forge::findRecipe(TCHAR_TO_UTF8(*Id.TrimStartAndEnd().ToLower()));
	if (!Recipe || !Recipe->needsPlan)
	{
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Planos: corte_fino_pino, carbon_vegetal, aleacion_cuidada, hoja_anomalia, empunadura_ancestral"), DeniedColor, 1.3f);
		return;
	}
	EnsureTestSlot();
	CraftTotals.plans.insert(Recipe->id);
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), FString::Printf(TEXT("Plano aprendido: %s"), *Utf8(Recipe->name)), MilestoneColor, 1.4f);
}

void AForgeCharacter::ForgeFabricar(const FString& Id, int32 Cantidad)
{
	// Te lleva a la estación que toca y empieza (sirve para probar sin ratón).
	const forge::RecipeDef* Recipe = forge::findRecipe(TCHAR_TO_UTF8(*Id.TrimStartAndEnd().ToLower()));
	AForgeStation* Station = nullptr;
	for (TActorIterator<AForgeStation> It(GetWorld()); It && Recipe; ++It)
	{
		Station = It->GetKind() == Recipe->station ? *It : Station;
	}
	if (!Station)
	{
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Recetas: lingote_bronce, hoja_bronce, tablones_pino, empunadura_pino_una_mano..."), DeniedColor, 1.2f);
		return;
	}
	InterruptGather();
	if (!Station->IsInReach(this))
	{
		// El frente de la estación es su eje X (lo orienta el script del mapa).
		const FVector Front = Station->GetActorForwardVector().GetSafeNormal2D();
		SetActorLocation(Station->GetActorLocation() + Front * Station->StandDistance + FVector(0.f, 0.f, 105.f), false, nullptr, ETeleportType::TeleportPhysics);
		SetActorRotation((-Front).Rotation());
		if (Controller)
		{
			Controller->SetControlRotation((-Front).Rotation());
		}
	}
	ActiveStation = Station;
	UiStartCraft(*Recipe, FMath::Max(1, Cantidad), std::string());
}

void AForgeCharacter::ForgeHerrero()
{
	TalkToSmith();
}

void AForgeCharacter::ForgePrimerArma(const FString& Arma)
{
	if (!UiChooseFirstWeapon(Arma.TrimStartAndEnd().ToLower().StartsWith(TEXT("esp")) ? forge::WeaponFamily::Sword : forge::WeaponFamily::Gauntlets))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Forge] El encargo no admite ese cambio de arma"));
	}
}
