// Armas y habilidades del personaje (hito 6, GDD 1.2.4, 1.6 y 1.6.1): guanteletes y espada modular con sus golpes
// y afinidad, cambio de arma deliberado (X), 8 accesos directos (1–8: habilidades y objetos de recuperación), definitiva con ímpetu (R), menú de
// habilidades (K) con rangos y reasignación fuera de combate, posturas de parry y ondas a distancia.
// Las reglas viven en el núcleo (forge::AbilityBook, forge::Weapon…); aquí solo entrada, estados y efectos.
#include "ForgeCharacter.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "ForgeFeel.h"
#include "ForgeHandPose.h"
#include "ForgeProjectile.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

#include <algorithm>

namespace
{
FString Utf8(const std::string& Text)
{
	return FString(UTF8_TO_TCHAR(Text.c_str()));
}
} // namespace

// ---------------------------------------------------------------- Armas

void AForgeCharacter::SetupWeapons()
{
	for (const FSoftObjectPath& Path : SwordComboAnimPaths)
	{
		SwordComboAnims.Add(Cast<UAnimSequence>(Path.TryLoad()));
	}
	SwordChargedAnim = Cast<UAnimSequence>(SwordChargedAnimPath.TryLoad());
	SwordCounterAnim = Cast<UAnimSequence>(SwordCounterAnimPath.TryLoad());
	for (const FString& Entry : AbilityAnims)
	{
		FString Id, Path;
		if (Entry.Split(TEXT("|"), &Id, &Path))
		{
			if (UAnimSequence* Anim = Cast<UAnimSequence>(FSoftObjectPath(Path.TrimStartAndEnd()).TryLoad()))
			{
				LoadedAbilityAnims.Add(Id.TrimStartAndEnd(), Anim);
			}
		}
	}

	// Las núcleo de nivel 1 llegan solas a las ranuras (1.6). Con partida cargada se respetan sus ranuras tal cual
	// (también las que el jugador vació a propósito).
	if (!bLoadedSave)
	{
		Abilities.autoEquip(forge::WeaponFamily::Gauntlets, ProgressionModel.level(forge::Skill::AffinityGauntlets));
		Abilities.autoEquip(forge::WeaponFamily::Sword, ProgressionModel.level(forge::Skill::AffinitySword));
	}

	RefreshEquipment();
	// El arma con la que se guardó la partida; si no hay partida, la de DefaultGame.ini.
	const FString Family = SavedWeaponFamily.IsEmpty() ? StartWeapon : SavedWeaponFamily;
	EquipFamily(Family.ToLower().StartsWith(TEXT("esp")) ? forge::WeaponFamily::Sword : forge::WeaponFamily::Gauntlets);
}

void AForgeCharacter::EquipFamily(forge::WeaponFamily Family)
{
	InterruptGather();
	if (MoveState == EForgeMoveState::Attacking)
	{
		CancelAttack();
	}
	if (MoveState == EForgeMoveState::Stance)
	{
		EndStance();
	}
	if (Family == forge::WeaponFamily::Sword && !Equipped.swordReady())
	{
		Family = forge::WeaponFamily::Gauntlets;  // Sin hoja y empuñadura no hay espada que empuñar
	}
	ActiveFamily = Family;
	ActiveWeapon = GetWeaponOf(Family);
	Moveset = forge::movesetOf(Family);
	Moveset.comboResetTime *= AttackTimeScale;
	RefreshComboStyle();
	LastHitKind = -1;
	SwordPivot->SetVisibility(Family == forge::WeaponFamily::Sword, true);
	RefreshGauntletVisual();
	RefreshWeaponStats();
}

void AForgeCharacter::RefreshWeaponStats()
{
	Passives = Abilities.passives(ActiveFamily, GetAffinityLevel());
	EquipStats = forge::loadoutStats(Gear, Equipped, ActiveFamily, GetGearConfig());
	Health = FMath::Min(Health, GetMaxHealth());
	StaminaModel.setLimits(GetMaxStamina(), GetStaminaRegen());
	// La empuñadura y Hoja firme amplían la ventana de parry (1.2.4, 1.6.1).
	forge::DefenseConfig Config = Defense.config();
	Config.parryWindow = ParryWindow + ActiveWeapon.parryWindow + Passives.parryWindow;
	Config.playerStability = PlayerStability + EquipStats[forge::PropertyType::Poise];
	Defense.setConfig(Config);
}

void AForgeCharacter::CheckAffinityUnlocks(int32 LevelBefore, forge::WeaponFamily Family)
{
	const int32 Level = ProgressionModel.level(forge::affinityOf(Family));
	if (Level == LevelBefore)
	{
		return;
	}
	// Aviso de las habilidades que llegan con este nivel; las activas entran solas en una ranura libre.
	for (const forge::AbilityDef* Def : forge::abilitiesOf(Family))
	{
		if (Def->unlockLevel > LevelBefore && Def->unlockLevel <= Level)
		{
			ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 150.f),
				FString::Printf(TEXT("Nueva habilidad: %s"), *Utf8(Def->name)), FLinearColor(0.6f, 1.f, 0.6f), 1.6f);
		}
	}
	Abilities.autoEquip(Family, Level, LevelBefore);
	RefreshWeaponStats();
}

UAnimSequence* AForgeCharacter::ComboAnimFor(int32 Step) const
{
	// Espada sin su animación importada: la del combo de puños del mismo paso.
	if (ActiveFamily == forge::WeaponFamily::Sword && SwordComboAnims.IsValidIndex(Step) && SwordComboAnims[Step])
	{
		return SwordComboAnims[Step].Get();
	}
	if (UsesDrama() && AnimeComboAnims.IsValidIndex(Step))
	{
		return AnimeComboAnims[Step].Get();
	}
	return ComboAnims.IsValidIndex(Step) ? ComboAnims[Step].Get() : nullptr;
}

UAnimSequence* AForgeCharacter::ChargedAnimFor() const
{
	return (ActiveFamily == forge::WeaponFamily::Sword && SwordChargedAnim) ? SwordChargedAnim.Get() : ChargedAnim.Get();
}

UAnimSequence* AForgeCharacter::CounterAnimFor() const
{
	return (ActiveFamily == forge::WeaponFamily::Sword && SwordCounterAnim) ? SwordCounterAnim.Get() : CounterAnim.Get();
}

UAnimSequence* AForgeCharacter::AbilityAnimFor(const forge::AbilityDef& Def) const
{
	if (const TObjectPtr<UAnimSequence>* Found = LoadedAbilityAnims.Find(Utf8(Def.id)))
	{
		return Found->Get();
	}
	// Provisional hasta el hito 15: se reutilizan las animaciones del combo.
	switch (Def.behavior)
	{
	case forge::AbilityBehavior::Projectile: return ComboAnimFor(1);
	case forge::AbilityBehavior::DashStrike: return ComboAnimFor(0);
	default: break;
	}
	if (Def.action.arcDegrees >= 360.0)
	{
		return ComboAnimFor(3);
	}
	return Def.action.impact >= 60.0 ? ChargedAnimFor() : ComboAnimFor(2);
}

void AForgeCharacter::AttachSwordVisual()
{
	// Hoja fina, guarda y mango: la hoja sale del puño a lo largo del eje que pasa por los nudillos (meñique → índice).
	// La hoja se alarga con el alcance de la pieza y el mango con la empuñadura, para que el cambio se vea.
	const float Length = FMath::Max(20.f, SwordVisualLength * static_cast<float>(SwordWeapon.reach));
	SwordBladeMesh->SetRelativeScale3D(FVector(Length / 100.f, 0.06f, 0.012f));
	SwordBladeMesh->SetRelativeLocation(FVector(Length * 0.5f + 9.f, 0.f, 0.f));
	SwordGuardMesh->SetRelativeScale3D(FVector(0.035f, 0.2f, 0.045f));
	SwordGuardMesh->SetRelativeLocation(FVector(8.f, 0.f, 0.f));
	const int32 GripIndex = static_cast<int32>(SwordWeapon.grip);
	const float GripLength = FMath::Max(6.f, SwordGripLengths.IsValidIndex(GripIndex) ? SwordGripLengths[GripIndex] : 12.f);
	SwordGripMesh->SetRelativeScale3D(FVector(GripLength / 100.f, 0.03f, 0.03f));
	SwordGripMesh->SetRelativeLocation(FVector(8.f - GripLength * 0.5f, 0.f, 0.f));

	USkeletalMeshComponent* MeshComp = GetMesh();
	const USkeletalMesh* Asset = MeshComp ? MeshComp->GetSkeletalMeshAsset() : nullptr;
	const FName Hand(TEXT("hand_r"));
	if (!Asset || !MeshComp->DoesSocketExist(Hand))
	{
		// Sin maniquí (cilindro gris): la espada cuelga a la derecha del cuerpo.
		SwordPivot->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
		SwordPivot->SetRelativeTransform(FTransform(FRotator(0.f, 0.f, 0.f), FVector(10.f, 45.f, 0.f)));
		return;
	}
	SwordPivot->AttachToComponent(MeshComp, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Hand);

	FQuat Rotation = FQuat::Identity;
	FVector Location = FVector::ZeroVector;
	if (bSwordAutoPose)
	{
		ForgeComputeHandGripPose(Asset, Rotation, Location);
	}
	// Ajuste fino configurable (ForgeEspadaPose) encima de la postura calculada.
	const FQuat Final = Rotation * SwordRotation.Quaternion();
	SwordPivot->SetRelativeTransform(FTransform(Final, Location + Rotation.RotateVector(SwordOffset)));
}

void AForgeCharacter::RefreshGauntletVisual()
{
	// Los guanteletes son un arma (GDD 3.1): solo se ven con ellos en uso; sin ninguno puesto, manos desnudas.
	const forge::GearItem* Item = Gear.find(Equipped[forge::GearSlot::Gauntlets]);
	const bool bShow = Item && ActiveFamily == forge::WeaponFamily::Gauntlets;
	if (bShow && !GauntletVisual.IsBuilt())
	{
		forge::GauntletStyle Style;
		Style.clearance = GauntletClearance;
		Style.fingerRadius = GauntletFingerRadius;
		Style.handHeight = GauntletHandHeight;
		Style.wristWidth = GauntletWristWidth;
		Style.wristHeight = GauntletWristHeight;
		Style.cuffLength = GauntletCuffLength;
		Style.cuffFlare = GauntletCuffFlare;
		GauntletVisual.Build(GetMesh(), Style);
	}
	GauntletVisual.SetVisible(bShow);
	if (!bShow)
	{
		return;
	}
	FLinearColor Metal(0.72f, 0.38f, 0.14f), Trim(0.86f, 0.56f, 0.26f);
	float Roughness = 0.38f;
	auto ReadColor = [](const FString& Text, FLinearColor& Out)
	{
		TArray<FString> Parts;
		if (Text.ParseIntoArray(Parts, TEXT(",")) == 3)
		{
			Out = FLinearColor(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]));
		}
	};
	for (const FString& Look : GauntletLooks)
	{
		TArray<FString> Parts;
		if (Look.ParseIntoArray(Parts, TEXT("|")) == 4 && Parts[0] == UTF8_TO_TCHAR(Item->def.c_str()))
		{
			ReadColor(Parts[1], Metal);
			ReadColor(Parts[2], Trim);
			Roughness = FCString::Atof(*Parts[3]);
		}
	}
	GauntletVisual.Paint(Metal, Trim, Roughness);
}

// ---------------------------------------------------------------- Entrada

bool AForgeCharacter::CanEditAbilities() const
{
	// Reasignación gratis en cualquier lugar, siempre fuera de combate (1.6).
	return SinceCombat >= AttributeSettings.outOfCombatDelay;
}

bool AForgeCharacter::CanCastNow() const
{
	if (IsDead() || HandsBusy())
	{
		return false;
	}
	switch (MoveState)
	{
	case EForgeMoveState::Walking:
	case EForgeMoveState::Sprinting:
	case EForgeMoveState::Exhausted:
	case EForgeMoveState::Blocking:
	case EForgeMoveState::Attacking:  // Cancelaciones libres entre ataques y habilidades (2.1)
	case EForgeMoveState::Stance:
		return true;
	default:
		return false;
	}
}

void AForgeCharacter::SlotPressed(int32 Slot)
{
	if (const std::string Item = Abilities.slotItem(Slot); !Item.empty())
	{
		UseRecovery(Item);
		return;
	}
	InterruptGather();
	const forge::AbilityDef* Def = Abilities.slot(ActiveFamily, Slot);
	if (!Def)
	{
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Acceso vacio (K: habilidades, Tab: objetos)"), FLinearColor(0.8f, 0.8f, 0.8f), 1.2f);
		return;
	}
	if (CanBufferInput())
	{
		BufferInput(Slot);  // Sale en cuanto pueda
		return;
	}
	LastPressedSlot = Slot;
	TryCastAbility(*Def, false);
	LastPressedSlot = -1;
}

void AForgeCharacter::SlotReleased(int32 Slot)
{
	// Soltar la tecla que mantiene la Ráfaga la interrumpe sin remate.
	if (bChanneling && ChannelSlot == Slot)
	{
		ChannelRunState.release();
	}
	const forge::AbilityDef* Def = BufferedInput == Slot ? Abilities.slot(ActiveFamily, Slot) : nullptr;
	if (Def && Def->behavior == forge::AbilityBehavior::Channel)
	{
		BufferedInput = -1;  // Una de mantener que ya se ha soltado
	}
}

void AForgeCharacter::UltimatePressed()
{
	InterruptGather();
	const forge::AbilityDef* Def = forge::ultimateOf(ActiveFamily);
	if (Def && CanBufferInput())
	{
		BufferInput(BufferUltimate);
		return;
	}
	if (!Def || !CanCastNow())
	{
		return;
	}
	const FVector At = GetActorLocation() + FVector(0.f, 0.f, 120.f);
	if (!forge::AbilityBook::unlocked(*Def, GetAffinityLevel()))
	{
		ShowFloatingText(At, FString::Printf(TEXT("Definitiva: afinidad %d"), Def->unlockLevel), FLinearColor(0.8f, 0.8f, 0.8f), 1.3f);
		return;
	}
	if (!MomentumMeter.full())
	{
		ShowFloatingText(At, TEXT("Falta impetu"), FLinearColor(0.8f, 0.8f, 0.8f), 1.3f);
		return;
	}
	TryCastAbility(*Def, true);
}

bool AForgeCharacter::CanStartSwap() const
{
	return !IsDead() && !HandsBusy() && (MoveState == EForgeMoveState::Walking || MoveState == EForgeMoveState::Sprinting ||
		MoveState == EForgeMoveState::Exhausted || MoveState == EForgeMoveState::Blocking);
}

void AForgeCharacter::SwapPressed()
{
	// Cambio de preset (2.4): deliberado, 1–1,5 s sin pausa; no se ataca mientras dura y un golpe recibido lo corta.
	if (!CanStartSwap())
	{
		return;
	}
	// Con dos o más conjuntos guardados (3.4), X pasa al siguiente; si no, alterna guanteletes y espada.
	const int32 Used = static_cast<int32>(std::count_if(Presets.begin(), Presets.end(), [](const forge::Preset& P) { return P.used; }));
	if (Used >= 2)
	{
		const int32 Current = GetCurrentPreset();
		StartPresetSwap(forge::nextPreset(Presets, Current >= 0 ? Current : LastPreset));
		return;
	}
	if (ActiveFamily != forge::WeaponFamily::Sword && !Equipped.swordReady())
	{
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("No tienes espada: forja una hoja y haz su empunadura"), FLinearColor(1.f, 0.7f, 0.35f), 1.3f);
		return;
	}
	SwapTo = ActiveFamily == forge::WeaponFamily::Sword ? forge::WeaponFamily::Gauntlets : forge::WeaponFamily::Sword;
	SwapLeft = FMath::Max(0.01f, WeaponSwapSeconds);
}

void AForgeCharacter::SkillMenuPressed()
{
	SetMenuTab(MenuTab == EForgeMenuTab::Skills ? EForgeMenuTab::None : EForgeMenuTab::Skills);
}

void AForgeCharacter::InventoryMenuPressed()
{
	SetMenuTab(IsMenuOpen() ? EForgeMenuTab::None : EForgeMenuTab::Inventory);
}

void AForgeCharacter::SetMenuTab(EForgeMenuTab Tab)
{
	const bool bWasOpen = IsMenuOpen();
	MenuTab = Tab;
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || bWasOpen == IsMenuOpen())
	{
		return;
	}
	// El menú no pausa (13.5): el teclado sigue moviendo al personaje y el ratón pasa a la interfaz.
	if (IsMenuOpen())
	{
		bAttackHeld = false;
		AttackHeldTime = 0.f;
		PC->bShowMouseCursor = true;
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
	}
	else
	{
		PC->bShowMouseCursor = false;
		PC->SetInputMode(FInputModeGameOnly());
	}
}

const FString& AForgeCharacter::GetMenuMessage(float& OutAlpha) const
{
	OutAlpha = FMath::Clamp(MenuMessageLeft, 0.f, 1.f);
	return MenuMessage;
}

void AForgeCharacter::ShowMenuMessage(const FString& Text)
{
	MenuMessage = Text;
	MenuMessageLeft = 2.5f;
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), Text, FLinearColor(1.f, 0.7f, 0.35f), 1.2f);
}

double AForgeCharacter::GetBaseDamageFor(forge::WeaponFamily Family) const
{
	return forge::meleeDamage(ProgressionModel, GetWeaponOf(Family).profile, AttributeSettings).value();
}

bool AForgeCharacter::CheckSlotEdit()
{
	// Cambiar las ranuras solo fuera de combate (1.6), como antes en el menú K.
	if (!CanEditAbilities())
	{
		ShowMenuMessage(TEXT("Solo fuera de combate"));
		return false;
	}
	return true;
}

bool AForgeCharacter::UiRaiseRank(const forge::AbilityDef& Def)
{
	if (!Abilities.raiseRank(Def, ProgressionModel.level(forge::affinityOf(Def.family))))
	{
		ShowMenuMessage(TEXT("Sin puntos libres, bloqueada o al maximo"));
		return false;
	}
	RefreshWeaponStats();
	Metrics.add(SessionTime(), "rango").tags = {{"habilidad", Def.id}, {"arma", forge::familyName(Def.family)}};
	return true;
}

bool AForgeCharacter::UiResetPoints(forge::WeaponFamily Family)
{
	if (!CheckSlotEdit())
	{
		return false;
	}
	Abilities.resetPoints(Family);
	RefreshWeaponStats();
	return true;
}

bool AForgeCharacter::UiAssignSlot(const forge::AbilityDef& Def, int32 Slot)
{
	if (Def.family != ActiveFamily)
	{
		ShowMenuMessage(FString::Printf(TEXT("Las ranuras son del arma equipada (%s)"), UTF8_TO_TCHAR(forge::familyTitle(ActiveFamily))));
		return false;
	}
	if (!forge::isSlottable(Def))
	{
		ShowMenuMessage(Def.kind == forge::AbilityKind::Ultimate ? TEXT("La definitiva va siempre en R") :
			(Def.kind == forge::AbilityKind::Passive ? TEXT("Las pasivas no ocupan ranura") : TEXT("Va con el clic izquierdo")));
		return false;
	}
	if (!CheckSlotEdit())
	{
		return false;
	}
	// Si la ranura de destino ya tiene otra y la que llega estaba en otra ranura, se intercambian.
	int32 From = -1;
	for (int32 i = 0; i < Abilities.config().slots; ++i)
	{
		if (Abilities.slotId(ActiveFamily, i) == Def.id)
		{
			From = i;
		}
	}
	if (From >= 0)
	{
		return UiSwapSlots(From, Slot);
	}
	if (!Abilities.equip(ActiveFamily, Slot, Def, GetAffinityLevel()))
	{
		ShowMenuMessage(FString::Printf(TEXT("Bloqueada hasta afinidad %d"), Def.unlockLevel));
		return false;
	}
	Metrics.add(SessionTime(), "ranura").tags = {{"habilidad", Def.id}, {"arma", forge::familyName(ActiveFamily)}, {"ranura", std::to_string(Slot + 1)}};
	return true;
}

bool AForgeCharacter::UiSwapSlots(int32 From, int32 To)
{
	if (From == To || !CheckSlotEdit())
	{
		return false;
	}
	return Abilities.swapSlots(ActiveFamily, From, To);
}

bool AForgeCharacter::UiClearSlot(int32 Slot)
{
	if (!CheckSlotEdit())
	{
		return false;
	}
	Abilities.unequip(ActiveFamily, Slot);
	return true;
}

bool AForgeCharacter::UiAssignItem(const std::string& ItemId, int32 Slot)
{
	if (!forge::isRecovery(ItemId))
	{
		ShowMenuMessage(TEXT("Solo van pociones y alimentos de recuperacion"));
		return false;
	}
	if (!CheckSlotEdit())
	{
		return false;
	}
	if (Slot < 0)
	{
		for (int32 i = 0; i < Abilities.config().slots; ++i)
		{
			if (Abilities.slotItem(i) == ItemId)
			{
				ShowMenuMessage(FString::Printf(TEXT("Ya esta en el acceso %d"), i + 1));
				return false;
			}
		}
		// Mejor uno de los que no llenan solas las habilidades, y vacío con las dos armas.
		for (int32 i = Abilities.config().autoSlots; i < Abilities.config().slots && Slot < 0; ++i)
		{
			if (Abilities.slotId(forge::WeaponFamily::Gauntlets, i).empty() && Abilities.slotId(forge::WeaponFamily::Sword, i).empty())
			{
				Slot = i;
			}
		}
		Slot = Slot >= 0 ? Slot : Abilities.freeSlot(ActiveFamily);
		if (Slot < 0)
		{
			ShowMenuMessage(TEXT("No quedan accesos libres: arrastralo encima de uno"));
			return false;
		}
	}
	if (!Abilities.equipItem(Slot, ItemId))
	{
		return false;
	}
	ShowMenuMessage(FString::Printf(TEXT("%s en el acceso %d"), *Utf8(ItemId), Slot + 1));
	Metrics.add(SessionTime(), "ranura").tags = {{"objeto", ItemId}, {"ranura", std::to_string(Slot + 1)}};
	return true;
}

// ---------------------------------------------------------------- Ejecución

bool AForgeCharacter::TryCastAbility(const forge::AbilityDef& Def, bool bUltimate)
{
	if (!CanCastNow())
	{
		return false;
	}
	const FVector At = GetActorLocation() + FVector(0.f, 0.f, 120.f);
	if (!bUltimate && !bNoCooldowns && !AbilityCooldowns.ready(Def.id))
	{
		ShowFloatingText(At, FString::Printf(TEXT("%s: %.0f s"), *Utf8(Def.name), FMath::CeilToFloat(AbilityCooldowns.remaining(Def.id))),
			FLinearColor(0.7f, 0.7f, 0.7f), 1.1f);
		return false;
	}
	if (bUltimate && !MomentumMeter.consume())
	{
		return false;
	}
	const int32 Rank = FMath::Max(1, Abilities.rank(Def, GetAffinityLevel()));
	if (MoveState == EForgeMoveState::Attacking)
	{
		CancelAttack();
	}
	if (MoveState == EForgeMoveState::Stance)
	{
		EndStance();
	}
	if (!bNoCooldowns)
	{
		AbilityCooldowns.start(Def.id, forge::rankedCooldown(Def, Rank, Abilities.config()) * (1.0 - EquipStats[forge::PropertyType::Cooldown]));
	}
	forge::MetricEvent& Event = Metrics.add(SessionTime(), "habilidad");
	Event.tags.push_back({"habilidad", Def.id});
	Event.tags.push_back({"arma", forge::familyName(ActiveFamily)});
	Event.tags.push_back({"tipo", forge::abilityKindName(Def.kind)});
	Event.values.push_back({"rango", static_cast<double>(Rank)});

	FeelChargeDone = 0.f;
	if (bUltimate && FeelsFists())
	{
		AuraPulse = 1.6f;
		AForgeFeel::Sound(this, "definitiva", GetActorLocation());
	}
	ExecuteAbility(Def, Rank);
	if (bUltimate && bUltimateInvulnerable)
	{
		const float Duration = MoveState == EForgeMoveState::Attacking ?
			static_cast<float>(CurrentAttack.windup + FMath::Max(0, CurrentAttack.hits - 1) * CurrentAttack.hitInterval + CurrentAttack.recovery) : 1.f;
		UltimateLeft = Duration + 0.2f;
	}
	return true;
}

void AForgeCharacter::ExecuteAbility(const forge::AbilityDef& Def, int32 Rank)
{
	BrokenThisUse.Reset();
	forge::AttackAction Action = forge::rankedAction(Def.action, Rank, Abilities.config());
	UAnimSequence* Anim = AbilityAnimFor(Def);
	switch (Def.behavior)
	{
	case forge::AbilityBehavior::Strike:
		StartAttack(Action, Anim, &Def);
		break;
	case forge::AbilityBehavior::Projectile:
		// Cada «impacto» de la acción es un lanzamiento de ondas.
		Action.hits = FMath::Max(1, Def.projectile.volleys);
		Action.hitInterval = Def.projectile.volleyInterval;
		StartAttack(Action, Anim, &Def);
		break;
	case forge::AbilityBehavior::DashStrike:
		StartDashStrike(Action, Anim, Def.dashRange, &Def, true);
		break;
	case forge::AbilityBehavior::Stance:
		StartStance(Def, Rank);
		break;
	case forge::AbilityBehavior::Channel:
		StartChannel(Def, Rank);
		break;
	default:
		break;
	}
}

void AForgeCharacter::StartStance(const forge::AbilityDef& Def, int32 Rank)
{
	MoveState = EForgeMoveState::Stance;
	bSprinting = false;
	GetCharacterMovement()->StopMovementImmediately();
	// Cada rango alarga un poco la postura.
	StanceLeft = static_cast<float>(Def.stance.duration * (1.0 + 0.03 * (Rank - 1)));
	bStanceAutoCounter = Def.stance.autoCounter;
	StanceCounter = forge::rankedAction(Def.counterStrike, Rank, Abilities.config());
	StanceAbility = &Def;
	Defense.startParryStance(StanceLeft);
	FeelStance();
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), Utf8(Def.name), FLinearColor(0.3f, 1.f, 1.f), 1.3f);
}

UAnimSequence* AForgeCharacter::NamedAnim(const TCHAR* Key) const
{
	const TObjectPtr<UAnimSequence>* Found = LoadedAbilityAnims.Find(FString(Key));
	return Found ? Found->Get() : nullptr;
}

UAnimSequence* AForgeCharacter::AbilityExtraAnim(const forge::AbilityDef* Def, const TCHAR* Suffix) const
{
	return Def ? NamedAnim(*(Utf8(Def->id) + Suffix)) : nullptr;
}

// ---------------------------------------------------------------- Habilidades de mantener (Ráfaga)

void AForgeCharacter::StartChannel(const forge::AbilityDef& Def, int32 Rank)
{
	// Postura fija: no se mueve, no la empujan y recibe menos daño; cada puño es un golpe pequeño (Def.action)
	// y el ritmo lo lleva el núcleo (forge::ChannelRun), que acelera golpe a golpe y dice cuándo toca el remate.
	CurrentAttack = forge::applyWeapon(forge::rankedAction(Def.action, Rank, Abilities.config()), ActiveWeapon);
	CurrentAbility = &Def;
	AttackPress = EAttackPress::None;
	bStrikeHeld = false;
	AttackElapsed = 0.f;
	HitsDone = 0;
	WhooshesDone = 0;
	HitboxIndex = -1;
	HitboxPending.Reset();
	bQueuedLight = false;
	bGroundFinisherPending = false;
	MoveState = EForgeMoveState::Attacking;
	bSprinting = false;
	AttackTarget = FaceAttackTarget();
	AttackStopDistance = StopDistanceFor(CurrentAttack.reach, AttackTarget.Get());
	ChannelStepLeft = ChannelStepMax;
	GetCharacterMovement()->StopMovementImmediately();
	SetAnimRootMotionTranslationScale(0.f);

	bChanneling = true;
	ChannelRunState = forge::ChannelRun(Def.channel, Rank);
	ChannelAbility = &Def;
	ChannelRank = Rank;
	ChannelSlot = LastPressedSlot;  // Desde la consola (ForgeUsar) no hay tecla: llega al final
	ChannelAnimTime = 0.f;
	ChannelAnimRate = ChannelLoopFirstContact / FMath::Max(0.05f, static_cast<float>(Def.channel.firstInterval));
	ChannelMontage.Reset();
	if (UAnimSequence* Loop = AbilityAnimFor(Def))
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			ChannelMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage(Loop, FName(TEXT("DefaultSlot")), 0.08f, 0.12f, ChannelAnimRate, 1000);
		}
	}
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), Utf8(Def.name), FLinearColor(1.f, 0.75f, 0.3f), 1.2f);
}

void AForgeCharacter::UpdateChannel(float DeltaSeconds)
{
	if (!ChannelAbility || !ChannelRunState.active())
	{
		EndChannel();  // Soltó la tecla
		return;
	}
	// Resistencia progresiva: cuanto más se mantiene, más estamina por segundo.
	if (!StaminaModel.drain(ChannelRunState.staminaPerSecond(), DeltaSeconds))
	{
		ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Sin estamina"), FLinearColor(1.f, 0.6f, 0.3f), 1.2f);
		EndChannel();
		return;
	}
	// Inamovible: plantado en el sitio (solo la gravedad).
	GetCharacterMovement()->Velocity = FVector(0.f, 0.f, GetCharacterMovement()->Velocity.Z);
	StepInDownhill(DeltaSeconds);
	AttackElapsed += DeltaSeconds;

	const int32 Due = ChannelRunState.tick(DeltaSeconds);
	for (int32 i = 0; i < Due; ++i)
	{
		++HitsDone;
		PerformHitCheck();
		if (!bChanneling || MoveState != EForgeMoveState::Attacking)
		{
			return;  // El golpe acabó la acción (p. ej. el jugador murió)
		}
	}

	if (ChannelRunState.reachedEnd())
	{
		// Mantenida hasta el final: remate.
		const forge::AbilityDef* Def = ChannelAbility;
		const forge::AttackAction Finisher = forge::rankedAction(Def->channel.finisher, ChannelRank, Abilities.config());
		Metrics.add(SessionTime(), "rafaga").values = {{"segundos", ChannelRunState.elapsed()}, {"golpes", static_cast<double>(ChannelRunState.hitsDone())}, {"remate", 1.0}};
		bChanneling = false;
		ChannelAbility = nullptr;
		ChannelMontage.Reset();
		StartAttack(Finisher, AbilityExtraAnim(Def, TEXT("_remate")), Def);
		return;
	}

	// La animación del bucle se acelera con los golpes: cada puño del bucle cae justo en su golpe.
	ChannelAnimTime += ChannelAnimRate * DeltaSeconds;
	const float Target = ChannelLoopFirstContact + ChannelLoopPunchInterval * ChannelRunState.hitsDone();
	const float Remaining = FMath::Max(0.02f, static_cast<float>(ChannelRunState.timeToNextHit()));
	ChannelAnimRate = FMath::Clamp((Target - ChannelAnimTime) / Remaining, 0.2f, 4.f);
	if (UAnimMontage* Montage = ChannelMontage.Get())
	{
		if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
		{
			AnimInstance->Montage_SetPlayRate(Montage, ChannelAnimRate);
		}
	}
}

void AForgeCharacter::EndChannel()
{
	// Soltar o quedarse sin estamina: se acaba sin remate.
	if (bChanneling)
	{
		Metrics.add(SessionTime(), "rafaga").values = {{"segundos", ChannelRunState.elapsed()}, {"golpes", static_cast<double>(ChannelRunState.hitsDone())}, {"remate", 0.0}};
	}
	CancelAttack();
}

void AForgeCharacter::EndStance()
{
	StanceLeft = 0.f;
	Defense.endParryStance();
	if (MoveState == EForgeMoveState::Stance)
	{
		ReturnToIdleState();
	}
}

void AForgeCharacter::FireVolley()
{
	if (!CurrentAbility)
	{
		return;
	}
	const forge::ProjectileSpec& Spec = CurrentAbility->projectile;
	const int32 Count = FMath::Max(1, Spec.count);
	const bool bSword = CurrentAbility->family == forge::WeaponFamily::Sword;
	const FLinearColor Color = bSword ? FLinearColor(0.85f, 0.95f, 1.f) : FLinearColor(0.25f, 0.75f, 1.f);
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	for (int32 i = 0; i < Count; ++i)
	{
		const float Yaw = Count > 1 ? FMath::Lerp(-0.5f, 0.5f, static_cast<float>(i) / (Count - 1)) * static_cast<float>(Spec.spreadDegrees) : 0.f;
		const FVector Dir = Forward.RotateAngleAxis(Yaw, FVector::UpVector);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.Owner = this;
		const FVector At = GetActorLocation() + Dir * 70.f;
		if (AForgeProjectile* P = GetWorld()->SpawnActor<AForgeProjectile>(AForgeProjectile::StaticClass(), At, Dir.Rotation(), Params))
		{
			P->Launch(this, CurrentAttack, Spec, Dir, bSword, Color);
		}
	}
	ShakeStrength = FMath::Max(ShakeStrength, static_cast<float>(CurrentAttack.cameraShake) * CameraShakeScale);
}

void AForgeCharacter::AddMomentum(double Amount)
{
	MomentumMeter.add(Amount * Passives.momentumGain);
}

void AForgeCharacter::UpdateAbilities(float DeltaSeconds)
{
	AbilityCooldowns.tick(DeltaSeconds);
	MomentumMeter.tick(DeltaSeconds, SinceCombat);
	UltimateLeft = FMath::Max(0.f, UltimateLeft - DeltaSeconds);
	UpdateInputBuffer();

	if (SwapLeft > 0.f)
	{
		SwapLeft -= DeltaSeconds;
		if (SwapLeft <= 0.f)
		{
			SwapLeft = 0.f;
			if (PendingPreset >= 0)
			{
				FinishPresetSwap();
			}
			else
			{
				EquipFamily(SwapTo);
				Metrics.add(SessionTime(), "cambio_arma").tags = {{"arma", forge::familyName(ActiveFamily)}};
				ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), UTF8_TO_TCHAR(forge::familyTitle(ActiveFamily)),
					FLinearColor(1.f, 0.9f, 0.5f), 1.4f);
			}
		}
	}

	if (MoveState == EForgeMoveState::Stance)
	{
		StanceLeft -= DeltaSeconds;
		if (StanceLeft <= 0.f)
		{
			EndStance();
		}
	}
}

// ---------------------------------------------------------------- Panel de pruebas

void AForgeCharacter::ForgeArma(const FString& Arma)
{
	SwapLeft = 0.f;
	PendingPreset = -1;
	EquipFamily(Arma.ToLower().StartsWith(TEXT("esp")) ? forge::WeaponFamily::Sword : forge::WeaponFamily::Gauntlets);
}

void AForgeCharacter::ForgeEspada(const FString& Hoja, const FString& Empunadura)
{
	// Espada de pruebas: hace la hoja y la empuñadura pedidas y se las pone, sin pedir nivel.
	const forge::BladePart* Blade = forge::findBlade(forge::bladeCatalog(), TCHAR_TO_UTF8(*Hoja));
	const forge::GripPart* Grip = forge::findGrip(forge::gripCatalog(), TCHAR_TO_UTF8(*Empunadura));
	if (!Blade || !Grip)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor::Orange,
				TEXT("Hojas: bronce, acero, anomalia. Empunaduras: unamano, manoymedia, dosmanos, roble_dos_manos, ancestral"));
		}
		return;
	}
	EnsureTestSlot();
	Equipped[forge::GearSlot::Blade] = GiveTestGear(Blade->id);
	Equipped[forge::GearSlot::Grip] = GiveTestGear(Grip->id);
	RefreshEquipment();
	if (GEngine)
	{
		// La postura de manos (la izquierda en el mango) llega con las animaciones de espada; ahora cambian
		// las cifras, el alcance y el largo del mango.
		GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor::Green, Utf8(SwordWeapon.name) +
			FString::Printf(TEXT("  |  velocidad x%.2f, impacto x%.2f, alcance x%.2f"),
				SwordWeapon.speed, SwordWeapon.impact, SwordWeapon.reach));
	}
}

void AForgeCharacter::ForgeAfinidad(int32 Nivel)
{
	EnsureTestSlot();
	const int32 Level = FMath::Clamp(Nivel, 1, 99);
	ProgressionModel.setLevel(forge::Skill::AffinityGauntlets, Level);
	ProgressionModel.setLevel(forge::Skill::AffinitySword, Level);
	Abilities.autoEquip(forge::WeaponFamily::Gauntlets, Level);
	Abilities.autoEquip(forge::WeaponFamily::Sword, Level);
	RefreshWeaponStats();
	SyncWatchedLevels();
}

void AForgeCharacter::ForgeHabilidad(int32 Ranura, const FString& Id)
{
	const forge::AbilityDef* Def = forge::findAbility(TCHAR_TO_UTF8(*Id.ToLower()));
	if (!Def || !Abilities.equip(Def->family, Ranura - 1, *Def, ProgressionModel.level(forge::affinityOf(Def->family))))
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor::Orange, TEXT("No se puede: id, ranura 1-8 o nivel de afinidad"));
		}
	}
}

void AForgeCharacter::ForgeImpetu(float Valor)
{
	MomentumMeter.set(Valor);
}

void AForgeCharacter::ForgeEnfriamientos(int32 Activos)
{
	bNoCooldowns = Activos == 0;
	if (bNoCooldowns)
	{
		AbilityCooldowns.clear();
	}
}

void AForgeCharacter::ForgeEspadaPose(float X, float Y, float Z, float Pitch, float Yaw, float Roll)
{
	SwordOffset = FVector(X, Y, Z);
	SwordRotation = FRotator(Pitch, Yaw, Roll);
	AttachSwordVisual();
	SwordPivot->SetVisibility(ActiveFamily == forge::WeaponFamily::Sword, true);
}

void AForgeCharacter::ForgeUsar(int32 Ranura)
{
	if (Ranura <= 0)
	{
		UltimatePressed();
	}
	else
	{
		SlotPressed(Ranura - 1);
		if (bChanneling)
		{
			ChannelSlot = -1;  // Sin tecla que soltar: la Ráfaga de consola llega al remate
		}
	}
}

void AForgeCharacter::ForgeGuantelete(const FString& Medida, float Valor)
{
	const TPair<const TCHAR*, float*> Sizes[] = {{TEXT("holgura"), &GauntletClearance}, {TEXT("dedos"), &GauntletFingerRadius}, {TEXT("dorso"), &GauntletHandHeight},
		{TEXT("ancho"), &GauntletWristWidth}, {TEXT("alto"), &GauntletWristHeight}, {TEXT("largo"), &GauntletCuffLength}, {TEXT("vuelo"), &GauntletCuffFlare}};
	for (const TPair<const TCHAR*, float*>& Size : Sizes)
	{
		if (Medida.ToLower() == Size.Key)
		{
			*Size.Value = FMath::Clamp(Valor, 0.f, 40.f);
			GauntletVisual.Clear();
		}
	}
	RefreshGauntletVisual();
}
