// Inventario, almacén, comercio, conjuntos y pociones del personaje (hito 11, GDD bloques 3 y 9): E en el puesto del
// comerciante o en el almacén abre su pantalla, Z bebe una poción (los accesos 1–8 toman la poción o el alimento que tengan) y X pasa al siguiente conjunto guardado.
// Las reglas viven en forge/Inventory.h, forge/Recovery.h, forge/Trade.h y forge/Presets.h; aquí solo entrada, avisos y métricas.
#include "ForgeCharacter.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "ForgeCounter.h"
#include "ForgeVillager.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
const FLinearColor CoinColor(1.f, 0.85f, 0.3f);
const FLinearColor HealColor(0.4f, 1.f, 0.5f);
const FLinearColor PlanColor(0.55f, 0.8f, 1.f);
const FLinearColor DeniedColor(1.f, 0.5f, 0.35f);

FString Utf8(const std::string& Text)
{
	return FString(UTF8_TO_TCHAR(Text.c_str()));
}

std::string FromF(const FString& Text)
{
	return std::string(TCHAR_TO_UTF8(*Text));
}

FString GearName(const forge::GearItem& Item)
{
	const forge::GearDef* Def = forge::findGear(Item.def);
	return Utf8(Def ? Def->name : Item.def);
}
} // namespace

// ---------------------------------------------------------------- Ajustes

void AForgeCharacter::SetupTrade()
{
	InventorySettings.slots = FMath::Max(1, InventorySlots);
	InventorySettings.maxStack = FMath::Max(1, InventoryMaxStack);
	TradeSettings.sellRate = SellRate;
	TradeSettings.restockSeconds = RestockHours * 3600.0;
	for (const FString& Entry : RecoveryItems)
	{
		// «objeto|vida|estamina|reparto|uso|espera»: vida y estamina, parte del máximo; el resto, segundos.
		TArray<FString> Fields;
		Entry.ParseIntoArray(Fields, TEXT("|"));
		bool bFound = false;
		for (forge::RecoveryDef& Def : RecoverySettings.items)
		{
			if (Fields.Num() == 6 && Def.id == FromF(Fields[0].TrimStartAndEnd()))
			{
				Def.health = FMath::Clamp(FCString::Atod(*Fields[1]), 0.0, 1.0);
				Def.stamina = FMath::Clamp(FCString::Atod(*Fields[2]), 0.0, 1.0);
				Def.overSeconds = FMath::Max(0.0, FCString::Atod(*Fields[3]));
				Def.useSeconds = FMath::Max(0.05, FCString::Atod(*Fields[4]));
				Def.cooldownSeconds = FMath::Max(0.0, FCString::Atod(*Fields[5]));
				bFound = true;
			}
		}
		if (!bFound)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Forge] RecoveryItems: no se entiende «%s»"), *Entry);
		}
	}
	for (const FString& Entry : MerchantPrices)
	{
		// «objeto|precio|existencias» (existencias -1 = siempre hay).
		TArray<FString> Fields;
		Entry.ParseIntoArray(Fields, TEXT("|"));
		const std::string Id = Fields.Num() >= 2 ? FromF(Fields[0].TrimStartAndEnd()) : std::string();
		bool bFound = false;
		for (forge::Ware& Ware : TradeSettings.wares)
		{
			if (!Id.empty() && Ware.id == Id)
			{
				Ware.price = FMath::Max(1, FCString::Atoi(*Fields[1]));
				Ware.stock = Fields.Num() >= 3 ? FCString::Atoi(*Fields[2]) : Ware.stock;
				bFound = true;
			}
		}
		if (!bFound)
		{
			UE_LOG(LogTemp, Warning, TEXT("[Forge] MerchantPrices: no se entiende «%s»"), *Entry);
		}
	}
	for (const FString& Entry : MaterialValues)
	{
		FString Name, Value;
		if (Entry.Split(TEXT("|"), &Name, &Value))
		{
			TradeSettings.materialValues[FromF(Name.TrimStartAndEnd())] = FMath::Max(0.0, FCString::Atod(*Value));
		}
	}
}

forge::Belongings AForgeCharacter::GetBelongings() const
{
	// El núcleo recibe referencias para poder mover cosas; las lecturas (menú, HUD) no las tocan.
	AForgeCharacter* Self = const_cast<AForgeCharacter*>(this);
	return {Self->Expedition, Self->Gear, Self->Equipped, Self->SupplyStock};
}

int32 AForgeCharacter::GetSupplyCount(const std::string& Id) const
{
	return forge::countOf(SupplyStock.carried, Id);
}

void AForgeCharacter::ResetTrade()
{
	SupplyStock = forge::Supplies();
	Trade = forge::TradeState();
	Presets = forge::PresetList();
	PendingPreset = -1;
	LastPreset = -1;
	DrinkLeft = 0.f;
	Recovery = forge::RecoveryState();
	UsingItem.clear();
	ActiveCounter.Reset();
}

// ---------------------------------------------------------------- Mostrador

AForgeCounter* AForgeCharacter::GetCounter() const
{
	return ActiveCounter.Get();
}

void AForgeCharacter::OpenCounter(AForgeCounter* Counter)
{
	if (!Counter || IsDead())
	{
		return;
	}
	const EForgeMenuTab Tab = Counter->IsMerchant() ? EForgeMenuTab::Merchant : EForgeMenuTab::Storage;
	if (MenuTab == Tab && ActiveCounter == Counter)
	{
		SetMenuTab(EForgeMenuTab::None);  // E otra vez lo cierra
		return;
	}
	ActiveCounter = Counter;
	SetMenuTab(Tab);
}

bool AForgeCharacter::CheckCounter(bool bMerchant)
{
	const AForgeCounter* Counter = ActiveCounter.Get();
	if (!Counter || Counter->IsMerchant() != bMerchant || !Counter->IsInReach(this))
	{
		ShowMenuMessage(bMerchant ? TEXT("Acercate al comerciante") : TEXT("Acercate al almacen"));
		return false;
	}
	return true;
}

// ---------------------------------------------------------------- Comprar y vender

bool AForgeCharacter::UiBuy(const std::string& Id, int32 Count)
{
	if (!CheckCounter(true))
	{
		return false;
	}
	forge::Belongings Own = GetBelongings();
	const forge::TradeResult Result = forge::buy(Trade, Id, Count, Own, GatherTools, CraftTotals, TradeSettings, InventorySettings);
	if (!Result.ok())
	{
		ShowMenuMessage(Utf8(forge::tradeBlockText(Result.block)));
		return false;
	}
	const forge::ToolDef* Tool = forge::findTool(Id);
	ShowMenuMessage(FString::Printf(TEXT("Comprado: %d %s por %d monedas%s"), Result.count, *Utf8(Tool ? Tool->name : Id), Result.coins,
		Result.toStorage ? TEXT(" (al almacen: no cabia)") : TEXT("")));
	forge::MetricEvent& Event = Metrics.add(SessionTime(), "compra");
	Event.tags.push_back({"objeto", Id});
	Event.values.push_back({"unidades", static_cast<double>(Result.count)});
	Event.values.push_back({"monedas", static_cast<double>(Result.coins)});
	RequestSave(forge::SaveTrigger::Trade);
	return true;
}

bool AForgeCharacter::FinishSale(const forge::TradeResult& Result, const FString& Name, const std::string& Id, const char* Kind)
{
	if (!Result.ok())
	{
		ShowMenuMessage(Utf8(forge::tradeBlockText(Result.block)));
		return false;
	}
	ShowMenuMessage(FString::Printf(TEXT("Vendido: %d %s por %d monedas"), Result.count, *Name, Result.coins));
	forge::MetricEvent& Event = Metrics.add(SessionTime(), "venta");
	Event.tags.push_back({"objeto", Id});
	Event.tags.push_back({"tipo", Kind});
	Event.values.push_back({"unidades", static_cast<double>(Result.count)});
	Event.values.push_back({"monedas", static_cast<double>(Result.coins)});
	RequestSave(forge::SaveTrigger::Trade);
	return true;
}

bool AForgeCharacter::UiSellStack(const std::string& Id, int32 Count, bool bSupply)
{
	if (!CheckCounter(true))
	{
		return false;
	}
	forge::Belongings Own = GetBelongings();
	return bSupply ? FinishSale(forge::sellSupply(Trade, Id, Count, Own, TradeSettings), Utf8(Id), Id, "suministro")
				   : FinishSale(forge::sellMaterial(Trade, Id, Count, Own, TradeSettings), Utf8(Id), Id, "material");
}

bool AForgeCharacter::UiSellGear(int32 Uid)
{
	const forge::GearItem* Item = Gear.find(Uid);
	if (!Item || !CheckCounter(true))
	{
		return false;
	}
	const FString Name = GearName(*Item);
	const std::string Id = Item->def;
	const char* Kind = Item->crafted ? "equipo_fabricado" : "equipo_encontrado";  // Vigilar que fabricar para vender no compense (9.2)
	forge::Belongings Own = GetBelongings();
	return FinishSale(forge::sellGear(Trade, Uid, Own, Presets, TradeSettings), Name, Id, Kind);
}

// ---------------------------------------------------------------- Almacén

bool AForgeCharacter::FinishMove(forge::MoveResult Result)
{
	switch (Result)
	{
	case forge::MoveResult::Ok:
		RequestSave(forge::SaveTrigger::Trade);
		return true;
	case forge::MoveResult::Worn: ShowMenuMessage(TEXT("Lo llevas puesto")); break;
	case forge::MoveResult::NoRoom: ShowMenuMessage(TEXT("Inventario lleno")); break;
	case forge::MoveResult::InPreset: ShowMenuMessage(TEXT("Forma parte de un conjunto guardado")); break;
	case forge::MoveResult::NotFound: ShowMenuMessage(TEXT("Ya no esta ahi")); break;
	}
	return false;
}

bool AForgeCharacter::UiMoveGear(int32 Uid, bool bToStorage)
{
	if (!CheckCounter(false))
	{
		return false;
	}
	forge::Belongings Own = GetBelongings();
	return FinishMove(bToStorage ? forge::storeGear(Own, Uid) : forge::takeGear(Own, Uid, InventorySettings));
}

bool AForgeCharacter::UiMoveSupply(const std::string& Id, int32 Count, bool bToStorage)
{
	if (!CheckCounter(false))
	{
		return false;
	}
	forge::Belongings Own = GetBelongings();
	return FinishMove(bToStorage ? forge::storeSupply(Own, Id, Count) : forge::takeSupply(Own, Id, Count, InventorySettings));
}

bool AForgeCharacter::UiStoreLooseGear()
{
	if (!CheckCounter(false))
	{
		return false;
	}
	// Todo lo que no llevas puesto ni usa un conjunto.
	forge::Belongings Own = GetBelongings();
	int32 Moved = 0;
	for (const forge::InventoryEntry& Entry : forge::inventoryEntries(Own, InventorySettings))
	{
		if (Entry.kind == forge::EntryKind::Gear && !forge::inPreset(Presets, Entry.uid) && forge::storeGear(Own, Entry.uid) == forge::MoveResult::Ok)
		{
			++Moved;
		}
	}
	ShowMenuMessage(FString::Printf(TEXT("%d piezas guardadas en el almacen"), Moved));
	return FinishMove(forge::MoveResult::Ok);
}

// ---------------------------------------------------------------- Tirar

bool AForgeCharacter::UiDiscard(const forge::InventoryEntry& Entry, int32 Count)
{
	const FString Name = Utf8(forge::entryName(Entry));
	forge::Belongings Own = GetBelongings();
	const bool bGear = Entry.kind == forge::EntryKind::Gear;
	if (!FinishMove(bGear ? forge::discardGear(Own, Entry.uid, Presets) : forge::discardStack(Own, Entry, Count)))
	{
		return false;
	}
	ShowMenuMessage(bGear ? FString::Printf(TEXT("Tirado: %s"), *Name) : FString::Printf(TEXT("Tirado: %d %s"), Count, *Name));
	forge::MetricEvent& Event = Metrics.add(SessionTime(), "tirar");
	Event.tags.push_back({"objeto", Entry.id});
	Event.values.push_back({"unidades", static_cast<double>(bGear ? 1 : Count)});
	return true;
}

// ---------------------------------------------------------------- Suministros

bool AForgeCharacter::UiUseSupply(const std::string& Id)
{
	const forge::SupplyDef* Def = forge::findSupply(Id);
	if (!Def)
	{
		return false;
	}
	if (Def->kind == forge::SupplyKind::Recovery)
	{
		UseRecovery(Id);
		return true;
	}
	forge::Belongings Own = GetBelongings();
	if (!forge::learnPlan(Id, Own, CraftTotals))
	{
		ShowMenuMessage(TEXT("Ya sabes hacerlo o el plano esta en el almacen"));
		return false;
	}
	const forge::RecipeDef* Recipe = forge::findRecipe(Def->recipe);
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 150.f), FString::Printf(TEXT("Plano aprendido: %s"), *Utf8(Recipe ? Recipe->name : Def->recipe)), PlanColor, 1.6f);
	Metrics.add(SessionTime(), "plano_aprendido").tags = {{"receta", Def->recipe}};
	RequestSave(forge::SaveTrigger::Craft);
	return true;
}

void AForgeCharacter::QuickItemPressed()
{
	UseRecovery(forge::kMinorPotion);
}

void AForgeCharacter::UseRecovery(const std::string& Id)
{
	const FVector At = GetActorLocation() + FVector(0.f, 0.f, 120.f);
	const forge::RecoveryDef* Def = forge::findRecovery(Id, RecoverySettings);
	if (!Def || IsDead() || HandsBusy())
	{
		return;
	}
	const FString Name = Utf8(Def->shortName);
	if (GetSupplyCount(Id) <= 0)
	{
		ShowFloatingText(At, FString::Printf(TEXT("%s: no te queda, lo vende el comerciante"), *Name), DeniedColor, 1.2f);
		return;
	}
	if (!Recovery.ready(Def->kind))
	{
		ShowFloatingText(At, FString::Printf(TEXT("%s: %.0f s"), *Name, FMath::CeilToDouble(Recovery.cooldown(Def->kind))), DeniedColor, 1.1f);
		return;
	}
	if (!forge::wouldRecover(*Def, Health / GetMaxHealth(), StaminaModel.fraction()))
	{
		ShowFloatingText(At, Def->health > 0.0 ? TEXT("Vida completa") : TEXT("Estamina completa"), DeniedColor, 1.1f);
		return;
	}
	InterruptGather();
	if (!CanDrinkNow())
	{
		return;
	}
	bAttackHeld = false;
	AttackHeldTime = 0.f;
	UsingItem = Id;
	DrinkLeft = FMath::Max(0.05f, static_cast<float>(Def->useSeconds));
	UpdateSpeed();
}

bool AForgeCharacter::CanDrinkNow() const
{
	return !IsDead() && (MoveState == EForgeMoveState::Walking || MoveState == EForgeMoveState::Sprinting || MoveState == EForgeMoveState::Exhausted);
}

float AForgeCharacter::GetDrinkFraction() const
{
	const forge::RecoveryDef* Def = DrinkLeft > 0.f ? forge::findRecovery(UsingItem, RecoverySettings) : nullptr;
	// Nunca 0 mientras toma algo: 0 es «no está tomando nada».
	return Def ? FMath::Clamp(1.f - DrinkLeft / FMath::Max(0.05f, static_cast<float>(Def->useSeconds)), 0.001f, 1.f) : 0.f;
}

FString AForgeCharacter::GetDrinkName() const
{
	const forge::RecoveryDef* Def = forge::findRecovery(UsingItem, RecoverySettings);
	return Def ? Utf8(Def->shortName) : FString();
}

void AForgeCharacter::InterruptHands()
{
	const FVector At = GetActorLocation() + FVector(0.f, 0.f, 150.f);
	if (DrinkLeft > 0.f)
	{
		DrinkLeft = 0.f;  // No se gasta
		ShowFloatingText(At, FString::Printf(TEXT("%s: interrumpido"), *GetDrinkName()), DeniedColor, 1.2f);
	}
	if (SwapLeft > 0.f)
	{
		SwapLeft = 0.f;
		PendingPreset = -1;
		ShowFloatingText(At, TEXT("Cambio interrumpido"), DeniedColor, 1.2f);
	}
}

// ---------------------------------------------------------------- Conjuntos

int32 AForgeCharacter::GetCurrentPreset() const
{
	for (int32 i = 0; i < static_cast<int32>(forge::kPresetCount); ++i)
	{
		const forge::Preset& Preset = Presets[static_cast<std::size_t>(i)];
		if (Preset.used && Preset.family == ActiveFamily && Preset.loadout.slots == Equipped.slots)
		{
			return i;
		}
	}
	return -1;
}

bool AForgeCharacter::UiSavePreset(int32 Index)
{
	if (Index < 0 || Index >= static_cast<int32>(forge::kPresetCount) || !CheckSlotEdit())
	{
		return false;
	}
	Presets[static_cast<std::size_t>(Index)] = forge::makePreset(Equipped, ActiveFamily, Abilities);
	LastPreset = Index;
	ShowMenuMessage(FString::Printf(TEXT("Conjunto %d guardado: arma, armadura y habilidades"), Index + 1));
	RequestSave(forge::SaveTrigger::Craft);
	return true;
}

bool AForgeCharacter::UiClearPreset(int32 Index)
{
	if (Index < 0 || Index >= static_cast<int32>(forge::kPresetCount))
	{
		return false;
	}
	Presets[static_cast<std::size_t>(Index)] = forge::Preset();
	RequestSave(forge::SaveTrigger::Craft);
	return true;
}

bool AForgeCharacter::StartPresetSwap(int32 Index)
{
	if (Index < 0 || Index >= static_cast<int32>(forge::kPresetCount) || !CanStartSwap())
	{
		return false;
	}
	const forge::PresetCheck Check = forge::checkPreset(Presets[static_cast<std::size_t>(Index)], Gear, ProgressionModel);
	if (!Check.ok())
	{
		FString Why;
		if (Check.empty)
		{
			Why = TEXT("vacio");
		}
		else if (!Check.stored.empty())
		{
			Why = FString::Printf(TEXT("%s esta en el almacen"), *GearName(*Gear.find(Check.stored.front())));
		}
		else if (!Check.level.empty())
		{
			Why = FString::Printf(TEXT("no tienes nivel para %s"), *GearName(*Gear.find(Check.level.front())));
		}
		else
		{
			Why = TEXT("falta una pieza, guardalo otra vez");
		}
		ShowMenuMessage(FString::Printf(TEXT("Conjunto %d: %s"), Index + 1, *Why));
		return false;
	}
	InterruptGather();
	PendingPreset = Index;
	SwapTo = Presets[static_cast<std::size_t>(Index)].family;
	SwapLeft = FMath::Max(0.01f, WeaponSwapSeconds);
	return true;
}

void AForgeCharacter::FinishPresetSwap()
{
	const int32 Index = PendingPreset;
	PendingPreset = -1;
	forge::WeaponFamily Family = ActiveFamily;
	if (!forge::applyPreset(Presets[static_cast<std::size_t>(Index)], Gear, ProgressionModel, Equipped, Family, Abilities))
	{
		ShowMenuMessage(FString::Printf(TEXT("Conjunto %d: ya no esta completo"), Index + 1));
		return;
	}
	LastPreset = Index;
	RefreshEquipment();
	EquipFamily(Family);
	CheckFirstWeapon();
	Metrics.add(SessionTime(), "cambio_conjunto").tags = {{"conjunto", std::to_string(Index + 1)}, {"arma", forge::familyName(ActiveFamily)}};
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), FString::Printf(TEXT("Conjunto %d: %s"), Index + 1, UTF8_TO_TCHAR(forge::familyTitle(ActiveFamily))),
		FLinearColor(1.f, 0.9f, 0.5f), 1.4f);
}

FString AForgeCharacter::GetSwapTargetName() const
{
	return PendingPreset >= 0 ? FString::Printf(TEXT("conjunto %d"), PendingPreset + 1) : FString(UTF8_TO_TCHAR(forge::familyTitle(SwapTo)));
}

// ---------------------------------------------------------------- Botín

void AForgeCharacter::CollectLoot(const std::vector<forge::LootItem>& Loot, bool bElite, const FVector& Where)
{
	forge::Belongings Own = GetBelongings();
	forge::GearDropConfig Drops;
	Drops.uniqueChance = CraftUniqueChance;  // La misma probabilidad fija para todo lo Único (3.7)
	const forge::PickupResult Result = forge::pickUpLoot(Loot, bElite, ProgressionModel, Own, Rng, InventorySettings, Drops, GetGearConfig());
	Trade.coins += Result.coins;

	// Una línea por objeto, apiladas hacia arriba.
	FVector TextAt = Where;
	auto Say = [this, &TextAt](const FString& Text, const FLinearColor& Color, float Scale)
	{
		ShowFloatingText(TextAt, Text, Color, Scale);
		TextAt.Z += 35.f;
	};
	for (const forge::MaterialStack& Item : Result.materials)
	{
		Say(FString::Printf(TEXT("+%d %s"), Item.count, *Utf8(Item.id)), CoinColor, 1.4f);
	}
	if (Result.coins > 0)
	{
		Say(FString::Printf(TEXT("+%d monedas"), Result.coins), CoinColor, 1.4f);
		Metrics.add(SessionTime(), "monedas_botin").values = {{"monedas", static_cast<double>(Result.coins)}};
	}
	for (const forge::MaterialStack& Item : Result.supplies)
	{
		Say(FString::Printf(TEXT("+%d %s"), Item.count, *Utf8(Item.id)), HealColor, 1.5f);
	}
	for (const int Uid : Result.gear)
	{
		const forge::GearItem& Item = *Gear.find(Uid);
		Say(FString::Printf(TEXT("%s (%s)%s"), *GearName(Item), UTF8_TO_TCHAR(forge::rarityName(Item.rarity)), Item.stored ? TEXT(", al almacen") : TEXT("")),
			RarityColor(Item.rarity), Item.rarity >= forge::Rarity::Epic ? 2.2f : 1.7f);
		// Con «fabricacion» sirve para comparar lo fabricado con lo encontrado (3.8).
		forge::MetricEvent& Event = Metrics.add(SessionTime(), "equipo_encontrado");
		Event.tags.push_back({"objeto", Item.def});
		Event.tags.push_back({"rareza", forge::rarityName(Item.rarity)});
		Event.values.push_back({"calidad", Item.quality});
	}
	for (const forge::MaterialStack& Item : Result.lost)
	{
		Say(FString::Printf(TEXT("Inventario lleno: %d %s se quedan"), Item.count, *Utf8(Item.id)), DeniedColor, 1.4f);
	}
	if (!Result.gear.empty())
	{
		RequestSave(forge::SaveTrigger::Trade);
	}
}

int32 AForgeCharacter::CollectMaterial(const std::string& Id, int32 Count)
{
	const int32 Fits = FMath::Min(Count, forge::materialRoom(GetBelongings(), Id, InventorySettings));
	Expedition.collect(Id, Fits);
	return Fits;
}

// ---------------------------------------------------------------- Cada fotograma

void AForgeCharacter::UpdateTrade(float DeltaSeconds)
{
	if (forge::tickRestock(Trade, DeltaSeconds, TradeSettings) && MenuTab == EForgeMenuTab::Merchant)
	{
		ShowMenuMessage(TEXT("El comerciante ha repuesto"));
	}
	// La pantalla del mostrador se cierra al alejarse.
	if ((MenuTab == EForgeMenuTab::Merchant || MenuTab == EForgeMenuTab::Storage) && (!ActiveCounter.IsValid() || !ActiveCounter->IsInReach(this)))
	{
		SetMenuTab(EForgeMenuTab::None);
	}
	auto Recover = [this](const forge::RecoveryGain& Gain)
	{
		Health = FMath::Min(GetMaxHealth(), Health + GetMaxHealth() * Gain.health);
		if (Gain.stamina > 0.0)
		{
			StaminaModel.restore(GetMaxStamina() * Gain.stamina);
		}
	};
	const forge::RecoveryGain Gradual = Recovery.tick(DeltaSeconds);
	if (!IsDead())
	{
		Recover(Gradual);
	}
	if (DrinkLeft <= 0.f)
	{
		return;
	}
	if (!CanDrinkNow())
	{
		DrinkLeft = 0.f;  // Esquivar, bloquear, escalar… lo deja sin gastar
		return;
	}
	DrinkLeft -= DeltaSeconds;
	if (DrinkLeft > 0.f)
	{
		return;
	}
	DrinkLeft = 0.f;
	const forge::RecoveryDef* Def = forge::findRecovery(UsingItem, RecoverySettings);
	forge::Belongings Own = GetBelongings();
	if (!Def || !forge::spendSupply(Own, UsingItem))
	{
		return;
	}
	const double Before = Health;
	Recover(Recovery.consume(*Def));
	FString Text = FString::Printf(TEXT("+%.0f vida"), Health - Before);
	if (Def->overSeconds > 0.0)
	{
		Text = Def->health > 0.0 ? FString::Printf(TEXT("+%.0f vida en %.0f s"), GetMaxHealth() * Def->health, Def->overSeconds) : FString();
		if (Def->stamina > 0.0)
		{
			Text += FString::Printf(TEXT("%s+%.0f estamina en %.0f s"), Text.IsEmpty() ? TEXT("") : TEXT("  "), GetMaxStamina() * Def->stamina, Def->overSeconds);
		}
	}
	else if (Def->stamina > 0.0)
	{
		Text += FString::Printf(TEXT("  +%.0f estamina"), GetMaxStamina() * Def->stamina);
	}
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), Text, HealColor, 1.8f);
	forge::MetricEvent& Event = Metrics.add(SessionTime(), Def->kind == forge::RecoveryKind::Potion ? "pocion" : "alimento");
	Event.tags.push_back({"objeto", Def->id});
	Event.values.push_back({"curado", Health - Before});
	Event.values.push_back({"en_combate", SinceCombat < AttributeSettings.outOfCombatDelay ? 1.0 : 0.0});
}

// ---------------------------------------------------------------- Panel de pruebas

AForgeCounter* AForgeCharacter::GoToCounter(bool bMerchant)
{
	for (TActorIterator<AForgeCounter> It(GetWorld()); It; ++It)
	{
		if (It->IsMerchant() != bMerchant)
		{
			continue;
		}
		InterruptGather();
		if (!It->IsInReach(this))
		{
			// El frente del mostrador es su eje X (lo orienta el script del mapa).
			const FVector Front = It->GetActorForwardVector().GetSafeNormal2D();
			SetActorLocation(It->GetActorLocation() + Front * 80.f + FVector(0.f, 0.f, 105.f), false, nullptr, ETeleportType::TeleportPhysics);
			SetActorRotation((-Front).Rotation());
			if (Controller)
			{
				Controller->SetControlRotation((-Front).Rotation());
			}
		}
		ActiveCounter = *It;
		return *It;
	}
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Falta en el mapa: vuelve a generar la zona con create_test_zone.py"), DeniedColor, 1.2f);
	return nullptr;
}

void AForgeCharacter::ForgeComerciante()
{
	if (AForgeCounter* Counter = GoToCounter(true); Counter && MenuTab != EForgeMenuTab::Merchant)
	{
		OpenCounter(Counter);
	}
}

void AForgeCharacter::ForgeAlmacen()
{
	if (AForgeCounter* Counter = GoToCounter(false); Counter && MenuTab != EForgeMenuTab::Storage)
	{
		OpenCounter(Counter);
	}
}

void AForgeCharacter::ForgeVecino(const FString& Id)
{
	const FString Wanted = Id.TrimStartAndEnd().ToLower();
	for (TActorIterator<AForgeVillager> It(GetWorld()); It; ++It)
	{
		if (!It->VillagerId.StartsWith(Wanted))
		{
			continue;
		}
		InterruptGather();
		SetMenuTab(EForgeMenuTab::None);
		// Delante de él (su eje X lo orienta el script del mapa) y por el mismo camino que la tecla E.
		const FVector Front = It->GetActorForwardVector().GetSafeNormal2D();
		SetActorLocation(It->GetActorLocation() + Front * 170.f + FVector(0.f, 0.f, 105.f), false, nullptr, ETeleportType::TeleportPhysics);
		SetActorRotation((-Front).Rotation());
		if (Controller)
		{
			Controller->SetControlRotation((-Front).Rotation());
		}
		InteractPressed();
		return;
	}
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), TEXT("Vecinos: herrero, comerciante, almacen, carpintero, vigia"), DeniedColor, 1.2f);
}

void AForgeCharacter::ForgeMonedas(int32 Cantidad)
{
	EnsureTestSlot();
	Trade.coins = FMath::Clamp(Trade.coins + Cantidad, 0, 1000000);
	ShowFloatingText(GetActorLocation() + FVector(0.f, 0.f, 120.f), FString::Printf(TEXT("Monedas: %d"), Trade.coins), CoinColor, 1.4f);
}

void AForgeCharacter::ForgeComprar(const FString& Id, int32 Cantidad)
{
	// Acepta parte del nombre: pocion, carbon, pico...
	const FString Wanted = Id.TrimStartAndEnd();
	for (const forge::Ware& Ware : TradeSettings.wares)
	{
		if (!Wanted.IsEmpty() && Utf8(Ware.id).Contains(Wanted))
		{
			if (GoToCounter(true))
			{
				UiBuy(Ware.id, FMath::Max(1, Cantidad));
			}
			return;
		}
	}
	ShowMenuMessage(TEXT("ForgeComprar pocion 2 | pan 3 | cecina 3 | carbon 5 | lingote 1 | pico | hacha | corte | vegetal | aleacion"));
}

void AForgeCharacter::ForgeVender(const FString& Id, int32 Cantidad)
{
	const FString Wanted = Id.TrimStartAndEnd();
	if (Wanted.IsEmpty() || !GoToCounter(true))
	{
		return;
	}
	for (const forge::GearItem& Item : Gear.items())
	{
		if (Utf8(Item.def).Equals(Wanted, ESearchCase::IgnoreCase) && !Equipped.wears(Item.uid))
		{
			UiSellGear(Item.uid);
			return;
		}
	}
	const forge::Belongings Own = GetBelongings();
	for (const std::vector<forge::InventoryEntry>& List : {forge::inventoryEntries(Own, InventorySettings), forge::storageEntries(Own, InventorySettings)})
	{
		for (const forge::InventoryEntry& Entry : List)
		{
			if (Entry.kind != forge::EntryKind::Gear && Utf8(Entry.id).Contains(Wanted))
			{
				UiSellStack(Entry.id, FMath::Max(1, Cantidad), Entry.kind == forge::EntryKind::Supply);
				return;
			}
		}
	}
	ShowMenuMessage(TEXT("No tienes eso"));
}

void AForgeCharacter::ForgeConjunto(int32 Numero, const FString& Accion)
{
	if (Accion.ToLower().StartsWith(TEXT("guard")))
	{
		UiSavePreset(Numero - 1);
	}
	else
	{
		StartPresetSwap(Numero - 1);
	}
}

void AForgeCharacter::ForgePocion()
{
	QuickItemPressed();
}

void AForgeCharacter::ForgeAcceso(int32 Ranura, const FString& Objeto)
{
	const FString Wanted = Objeto.TrimStartAndEnd();
	if (Wanted.IsEmpty())
	{
		UiClearSlot(Ranura - 1);
		return;
	}
	for (const forge::RecoveryDef& Def : RecoverySettings.items)
	{
		if (Utf8(Def.id).Contains(Wanted))
		{
			UiAssignItem(Def.id, Ranura - 1);
			return;
		}
	}
	ShowMenuMessage(TEXT("ForgeAcceso 5 pocion | 6 pan | 7 cecina"));
}

void AForgeCharacter::ForgeQuitar(const FString& Ranura)
{
	for (std::size_t s = 0; s < forge::kGearSlotCount; ++s)
	{
		const forge::GearSlot Slot = static_cast<forge::GearSlot>(s);
		if (Ranura.TrimStartAndEnd().Equals(UTF8_TO_TCHAR(forge::gearSlotKey(Slot)), ESearchCase::IgnoreCase))
		{
			UiUnequip(Slot);
			return;
		}
	}
	ShowMenuMessage(TEXT("ForgeQuitar guanteletes | hoja | empunadura | cabeza | torso | piernas"));
}

void AForgeCharacter::ForgeTirar(const FString& Id, int32 Cantidad)
{
	const FString Wanted = Id.TrimStartAndEnd();
	for (const forge::InventoryEntry& Entry : forge::inventoryEntries(GetBelongings(), InventorySettings))
	{
		if (!Wanted.IsEmpty() && Utf8(Entry.id).Contains(Wanted))
		{
			UiDiscard(Entry, FMath::Clamp(Cantidad, 1, Entry.count));
			return;
		}
	}
	ShowMenuMessage(TEXT("No llevas eso"));
}

void AForgeCharacter::ForgeBotin(const FString& Pieza, int32 Elite)
{
	// Como si lo soltara un enemigo: «ForgeBotin espada», «ForgeBotin armadura 1» (élite).
	const forge::GearDropConfig Drops;
	for (const forge::GearDropSource& Source : Drops.sources)
	{
		if (Utf8(Source.item).Contains(Pieza.TrimStartAndEnd()))
		{
			EnsureTestSlot();
			CollectLoot({{Source.item, 1}}, Elite != 0, GetActorLocation() + FVector(0.f, 0.f, 120.f));
			return;
		}
	}
}

void AForgeCharacter::ForgeReponer()
{
	EnsureTestSlot();
	forge::tickRestock(Trade, TradeSettings.restockSeconds, TradeSettings);
	ShowMenuMessage(TEXT("El comerciante ha repuesto"));
}
