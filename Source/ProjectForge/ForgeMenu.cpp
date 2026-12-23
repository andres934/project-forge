#include "ForgeMenu.h"

#include "ForgeCharacter.h"
#include "ForgeStation.h"
#include "GameFramework/PlayerController.h"
#include "Input/DragAndDrop.h"
#include "Brushes/SlateColorBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "forge/Abilities.h"
#include "forge/Crafting.h"
#include "forge/Experience.h"
#include "forge/Gear.h"
#include "forge/Inventory.h"
#include "forge/Presets.h"
#include "forge/Recovery.h"
#include "forge/Trade.h"

#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <vector>

namespace
{
// ---------------------------------------------------------------- Estilo (provisional hasta el hito 15)

const FLinearColor PanelColor(0.02f, 0.035f, 0.045f, 0.86f);
const FLinearColor CardColor(0.09f, 0.1f, 0.1f, 0.92f);
const FLinearColor CardDim(0.06f, 0.065f, 0.07f, 0.8f);
const FLinearColor Gold(0.93f, 0.78f, 0.42f);
const FLinearColor TextMain(0.92f, 0.9f, 0.85f);
const FLinearColor TextDim(0.55f, 0.55f, 0.55f);
const FLinearColor Risk(1.f, 0.62f, 0.25f);
const FLinearColor Safe(0.45f, 0.9f, 0.55f);

// Medidas: el menú ocupa la izquierda y deja ver al personaje en el centro.
constexpr float MenuWidth = 470.f;
constexpr float SlotW = 80.f;   // Ocho accesos y la definitiva caben en 756 de ancho
constexpr float SlotH = 40.f;

const FSlateBrush* White()
{
	static FSlateColorBrush Brush(FLinearColor::White);
	return &Brush;
}

FSlateFontInfo Font(int32 Size, bool bBold = false)
{
	return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}

FText Txt(const FString& S)
{
	return FText::FromString(S);
}

FString Utf8(const std::string& S)
{
	return FString(UTF8_TO_TCHAR(S.c_str()));
}

AForgeCharacter* HeroOf(const TWeakObjectPtr<APlayerController>& Owner)
{
	return Owner.IsValid() ? Cast<AForgeCharacter>(Owner->GetPawn()) : nullptr;
}

forge::WeaponFamily FamilyAt(int32 i)
{
	return i == 0 ? forge::WeaponFamily::Gauntlets : forge::WeaponFamily::Sword;
}

// Texto de la descripción emergente: qué hace y su daño base con el arma de su familia.
FString AbilityTooltip(const AForgeCharacter& Hero, const forge::AbilityDef& Def)
{
	const forge::AbilityBook& Book = Hero.GetAbilityBook();
	const int32 Level = Hero.GetProgression().level(forge::affinityOf(Def.family));
	const int32 Rank = FMath::Max(1, Book.rank(Def, Level));
	FString Out = Utf8(Def.name) + TEXT("\n") + Utf8(Def.description);
	const double Base = Hero.GetBaseDamageFor(Def.family);
	auto DamageLine = [&](const forge::AttackAction& Raw, int32 Hits, const TCHAR* What)
	{
		const forge::AttackAction A = forge::rankedAction(Raw, Rank, Book.config());
		const double PerHit = Base * A.damageMultiplier;
		Out += Hits > 1 ? FString::Printf(TEXT("\n%s: %.0f por golpe x %d golpes (%.0f en total)"), What, PerHit, Hits, PerHit * Hits)
						: FString::Printf(TEXT("\n%s: %.0f"), What, PerHit);
	};
	switch (Def.behavior)
	{
	case forge::AbilityBehavior::Passive:
		Out += FString::Printf(TEXT("\nPasiva: +%.0f %% por rango (rango %d de %d)"), Def.passivePerRank * 100.0, Rank, Def.maxRank);
		break;
	case forge::AbilityBehavior::Projectile:
		DamageLine(Def.action, Def.projectile.count * Def.projectile.volleys * Def.action.hits, TEXT("Dano base"));
		break;
	case forge::AbilityBehavior::Stance:
		Out += FString::Printf(TEXT("\nPostura de %.1f s"), Def.stance.duration);
		if (Def.stance.autoCounter)
		{
			DamageLine(Def.counterStrike, Def.counterStrike.hits, TEXT("Contraataque"));
		}
		break;
	case forge::AbilityBehavior::Channel:
	{
		const int32 Hits = static_cast<int32>(forge::channelHitTimes(Def.channel, Rank).size());
		DamageLine(Def.action, Hits, TEXT("Dano base si se mantiene"));
		DamageLine(Def.channel.finisher, Def.channel.finisher.hits, TEXT("Remate"));
		break;
	}
	default:
		DamageLine(Def.action, Def.action.hits, TEXT("Dano base"));
		break;
	}
	if (Def.kind != forge::AbilityKind::Passive && Def.cooldown > 0.0)
	{
		Out += FString::Printf(TEXT("\nEnfriamiento: %.0f s"), forge::rankedCooldown(Def, Rank, Book.config()));
	}
	Out += FString::Printf(TEXT("\n(dano por golpe del arma con tus niveles: %.0f)"), Base);
	return Out;
}

// Qué recupera un objeto, cuánto tarda y cuánto hay que esperar.
FString RecoveryTooltip(const AForgeCharacter& Hero, const forge::RecoveryDef& Def)
{
	auto Amount = [&Def](double Share, double Max, const TCHAR* What)
	{
		return FString::Printf(TEXT("\nRecupera %.0f de %s (%.0f %%)%s"), Max * Share, What, Share * 100.0,
			Def.overSeconds > 0.0 ? *FString::Printf(TEXT(" en %.0f s"), Def.overSeconds) : TEXT(" al momento"));
	};
	FString Out = FString::Printf(TEXT("%s  (llevas %d)"), *Utf8(Def.id), Hero.GetSupplyCount(Def.id));
	Out += Def.health > 0.0 ? Amount(Def.health, Hero.GetMaxHealth(), TEXT("vida")) : FString();
	Out += Def.stamina > 0.0 ? Amount(Def.stamina, Hero.GetMaxStamina(), TEXT("estamina")) : FString();
	Out += FString::Printf(TEXT("\nSe toma en %.1f s; un golpe lo interrumpe sin gastarlo.\nEspera: %.0f s hasta %s"), Def.useSeconds, Def.cooldownSeconds,
		Def.kind == forge::RecoveryKind::Potion ? TEXT("otra pocion") : TEXT("otro alimento"));
	return Out;
}

// ---------------------------------------------------------------- Arrastrar habilidades y objetos

class FForgeAbilityDragOp : public FDragDropOperation
{
public:
	DRAG_DROP_OPERATOR_TYPE(FForgeAbilityDragOp, FDragDropOperation)

	FString AbilityId;    // Id de la habilidad u «objeto:<nombre>» (forge::itemSlotId)
	int32 FromSlot = -1;  // -1: viene de la lista de K o del inventario
	TWeakObjectPtr<APlayerController> Owner;

	static TSharedRef<FForgeAbilityDragOp> New(const FString& Id, int32 From, TWeakObjectPtr<APlayerController> InOwner)
	{
		TSharedRef<FForgeAbilityDragOp> Op = MakeShared<FForgeAbilityDragOp>();
		Op->AbilityId = Id;
		Op->FromSlot = From;
		Op->Owner = InOwner;
		Op->Construct();
		return Op;
	}

	virtual TSharedPtr<SWidget> GetDefaultDecorator() const override
	{
		const std::string Id = TCHAR_TO_UTF8(*AbilityId);
		const forge::AbilityDef* Def = forge::findAbility(Id);
		return SNew(SBorder)
			.BorderImage(White())
			.BorderBackgroundColor(FLinearColor(0.15f, 0.12f, 0.05f, 0.92f))
			.Padding(FMargin(8.f, 4.f))
			[
				SNew(STextBlock).Font(Font(10, true)).ColorAndOpacity(Gold).Text(Txt(Utf8(Def ? Def->name : forge::itemOfSlotId(Id))))
			];
	}

	// Soltar algo de la barra fuera de cualquier ranura la quita del acceso rápido.
	virtual void OnDrop(bool bDropWasHandled, const FPointerEvent& MouseEvent) override
	{
		if (!bDropWasHandled && FromSlot >= 0)
		{
			if (AForgeCharacter* Hero = HeroOf(Owner))
			{
				Hero->UiClearSlot(FromSlot);
			}
		}
		FDragDropOperation::OnDrop(bDropWasHandled, MouseEvent);
	}
};

// Zona que se puede arrastrar (una fila de la lista, una casilla del inventario o una ranura) y, si DropSlot >= 0, que
// acepta habilidades y objetos. OnPicked es un clic sin arrastrar y OnActivated, el doble clic.
class SForgeDragZone : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SForgeDragZone) : _DropSlot(-1), _FromSlot(-1) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_ATTRIBUTE(FString, AbilityId)
		SLATE_ARGUMENT(int32, DropSlot)
		SLATE_ARGUMENT(int32, FromSlot)
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, Owner)
		SLATE_EVENT(FSimpleDelegate, OnPicked)
		SLATE_EVENT(FSimpleDelegate, OnActivated)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		AbilityId = Args._AbilityId;
		DropSlot = Args._DropSlot;
		FromSlot = Args._FromSlot;
		Owner = Args._Owner;
		OnPicked = Args._OnPicked;
		OnActivated = Args._OnActivated;
		ChildSlot[Args._Content.Widget];
	}

	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		const AForgeCharacter* Hero = HeroOf(Owner);
		if (Event.GetEffectingButton() == EKeys::LeftMouseButton && Hero && Hero->IsMenuOpen() && !AbilityId.Get().IsEmpty())
		{
			return FReply::Handled().DetectDrag(SharedThis(this), EKeys::LeftMouseButton);
		}
		return OnPicked.IsBound() && Event.GetEffectingButton() == EKeys::LeftMouseButton ? FReply::Handled() : FReply::Unhandled();
	}

	// Se elige al soltar, no al pulsar: elegir rehace el menú y cortaría el arrastre.
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		if (Event.GetEffectingButton() != EKeys::LeftMouseButton || !OnPicked.IsBound())
		{
			return FReply::Unhandled();
		}
		OnPicked.Execute();
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		if (Event.GetEffectingButton() != EKeys::LeftMouseButton || !OnActivated.IsBound())
		{
			return OnMouseButtonDown(Geometry, Event);
		}
		OnActivated.Execute();
		return FReply::Handled();
	}

	virtual FReply OnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		const FString Id = AbilityId.Get();
		if (Id.IsEmpty())
		{
			return FReply::Unhandled();
		}
		return FReply::Handled().BeginDragDrop(FForgeAbilityDragOp::New(Id, FromSlot, Owner));
	}

	virtual FReply OnDragOver(const FGeometry& Geometry, const FDragDropEvent& Event) override
	{
		return DropSlot >= 0 && Event.GetOperationAs<FForgeAbilityDragOp>().IsValid() ? FReply::Handled() : FReply::Unhandled();
	}

	virtual FReply OnDrop(const FGeometry& Geometry, const FDragDropEvent& Event) override
	{
		TSharedPtr<FForgeAbilityDragOp> Op = Event.GetOperationAs<FForgeAbilityDragOp>();
		AForgeCharacter* Hero = HeroOf(Owner);
		if (DropSlot < 0 || !Op.IsValid() || !Hero)
		{
			return FReply::Unhandled();
		}
		// De ranura a ranura: se intercambian (o se mueve si la otra está vacía). De la lista: se pone aquí.
		if (Op->FromSlot >= 0)
		{
			Hero->UiSwapSlots(Op->FromSlot, DropSlot);
		}
		else if (const forge::AbilityDef* Def = forge::findAbility(TCHAR_TO_UTF8(*Op->AbilityId)))
		{
			Hero->UiAssignSlot(*Def, DropSlot);
		}
		else if (const std::string Item = forge::itemOfSlotId(TCHAR_TO_UTF8(*Op->AbilityId)); !Item.empty())
		{
			Hero->UiAssignItem(Item, DropSlot);
		}
		return FReply::Handled();  // Aunque no se pueda, no cuenta como soltar al vacío
	}

private:
	TAttribute<FString> AbilityId;
	int32 DropSlot = -1;
	int32 FromSlot = -1;
	TWeakObjectPtr<APlayerController> Owner;
	FSimpleDelegate OnPicked;
	FSimpleDelegate OnActivated;
};

// ---------------------------------------------------------------- Accesos directos 1–8 y R

class SForgeAbilityBar : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SForgeAbilityBar) {}
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Owner = Args._Owner;
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (int32 i = 0; i < forge::kMaxSlots; ++i)
		{
			Row->AddSlot().AutoWidth().Padding(2.f, 0.f)[MakeSlot(i)];
		}
		Row->AddSlot().AutoWidth().Padding(2.f, 0.f)[MakeUltimate()];

		ChildSlot
		[
			SNew(SVerticalBox)
			.Visibility_Lambda([this]() { return HeroOf(Owner) && !HeroOf(Owner)->IsDead() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 4.f)
			[
				SNew(STextBlock).Font(Font(9)).ColorAndOpacity(FLinearColor(1.f, 0.92f, 0.7f)).Text_Lambda([this]()
				{
					const AForgeCharacter* Hero = HeroOf(Owner);
					if (!Hero)
					{
						return FText::GetEmpty();
					}
					if (Hero->GetSwapFraction() > 0.f)
					{
						return Txt(FString::Printf(TEXT("Cambiando a %s... %.0f %%"), *Hero->GetSwapTargetName(), Hero->GetSwapFraction() * 100.f));
					}
					return Txt(FString::Printf(TEXT("%s  |  Afinidad %d  |  X: cambiar de arma"), *Utf8(Hero->GetActiveWeapon().name), Hero->GetAffinityLevel()));
				})
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Row]
		];
	}

private:
	TSharedRef<SWidget> MakeSlot(int32 Index)
	{
		auto DefAt = [this, Index]() -> const forge::AbilityDef*
		{
			const AForgeCharacter* Hero = HeroOf(Owner);
			return Hero ? Hero->GetAbilityBook().slot(Hero->GetActiveFamily(), Index) : nullptr;
		};
		// Lo de recuperación puesto en este acceso (nullptr si hay una habilidad o nada).
		auto ItemAt = [this, Index]() -> const forge::RecoveryDef*
		{
			const AForgeCharacter* Hero = HeroOf(Owner);
			return Hero ? forge::findRecovery(Hero->GetAbilityBook().slotItem(Index), Hero->GetRecoveryConfig()) : nullptr;
		};
		auto CooldownFraction = [this, DefAt, ItemAt]() -> float
		{
			const AForgeCharacter* Hero = HeroOf(Owner);
			if (const forge::RecoveryDef* Item = ItemAt())
			{
				return Item->cooldownSeconds > 0.0 ? static_cast<float>(FMath::Clamp(Hero->GetRecovery().cooldown(Item->kind) / Item->cooldownSeconds, 0.0, 1.0)) : 0.f;
			}
			const forge::AbilityDef* Def = DefAt();
			if (!Hero || !Def)
			{
				return 0.f;
			}
			const double Left = Hero->GetCooldowns().remaining(Def->id);
			const int32 Rank = FMath::Max(1, Hero->GetAbilityBook().rank(*Def, Hero->GetAffinityLevel()));
			const double Full = forge::rankedCooldown(*Def, Rank, Hero->GetAbilityBook().config());
			return Full > 0.0 ? static_cast<float>(FMath::Clamp(Left / Full, 0.0, 1.0)) : 0.f;
		};

		TSharedRef<SForgeDragZone> Zone = SNew(SForgeDragZone)
			.Owner(Owner)
			.DropSlot(Index)
			.FromSlot(Index)
			.AbilityId_Lambda([this, Index]()
			{
				const AForgeCharacter* Hero = HeroOf(Owner);
				return Hero ? Utf8(Hero->GetAbilityBook().slotId(Hero->GetActiveFamily(), Index)) : FString();
			})
			[
				SNew(SBox).WidthOverride(SlotW).HeightOverride(SlotH)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()[SNew(SImage).Image(White()).ColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.62f))]
					// Enfriamiento: la parte oscura se va vaciando de derecha a izquierda.
					+ SOverlay::Slot().HAlign(HAlign_Left)
					[
						SNew(SBox).WidthOverride_Lambda([CooldownFraction]() { return FOptionalSize(SlotW * CooldownFraction()); })
						[
							SNew(SImage).Image(White()).ColorAndOpacity(FLinearColor(0.25f, 0.25f, 0.32f, 0.85f))
						]
					]
					+ SOverlay::Slot().Padding(5.f, 3.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(Font(8, true)).OverflowPolicy(ETextOverflowPolicy::Ellipsis).Text_Lambda([DefAt, ItemAt, Index]()
							{
								if (const forge::RecoveryDef* Item = ItemAt())
								{
									return Txt(FString::Printf(TEXT("%d  %s"), Index + 1, *Utf8(Item->shortName)));
								}
								const forge::AbilityDef* Def = DefAt();
								return Txt(FString::Printf(TEXT("%d  %s"), Index + 1, Def ? *Utf8(Def->name) : TEXT("(vacia)")));
							})
							.ColorAndOpacity_Lambda([this, DefAt, ItemAt, CooldownFraction]()
							{
								const AForgeCharacter* Hero = HeroOf(Owner);
								const forge::RecoveryDef* Item = ItemAt();
								const bool bUsable = Item ? Hero->GetSupplyCount(Item->id) > 0 : DefAt() != nullptr;
								return FSlateColor(!bUsable ? TextDim : CooldownFraction() > 0.f ? FLinearColor(0.6f, 0.6f, 0.6f) : Item ? Safe : TextMain);
							})
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(Font(8)).Text_Lambda([this, DefAt, ItemAt]()
							{
								const AForgeCharacter* Hero = HeroOf(Owner);
								if (const forge::RecoveryDef* Item = ItemAt())
								{
									const double Wait = Hero->GetRecovery().cooldown(Item->kind);
									const int32 Count = Hero->GetSupplyCount(Item->id);
									return Txt(Wait > 0.0 ? FString::Printf(TEXT("x%d  %.0f s"), Count, FMath::CeilToDouble(Wait)) : FString::Printf(TEXT("x%d"), Count));
								}
								const forge::AbilityDef* Def = DefAt();
								if (!Hero || !Def)
								{
									return FText::GetEmpty();
								}
								const double Left = Hero->GetCooldowns().remaining(Def->id);
								return Left > 0.0 ? Txt(FString::Printf(TEXT("%.1f s"), Left))
												  : Txt(FString::Printf(TEXT("rango %d"), Hero->GetAbilityBook().rank(*Def, Hero->GetAffinityLevel())));
							})
							.ColorAndOpacity(FLinearColor(0.6f, 0.9f, 0.6f))
						]
					]
				]
			];
		Zone->SetToolTipText(TAttribute<FText>::CreateLambda([this, DefAt, ItemAt]()
		{
			const AForgeCharacter* Hero = HeroOf(Owner);
			const forge::AbilityDef* Def = DefAt();
			if (const forge::RecoveryDef* Item = ItemAt())
			{
				return Hero->IsMenuOpen() ? Txt(RecoveryTooltip(*Hero, *Item) + TEXT("\n\nVale con las dos armas. Arrastralo a otro acceso para cambiarlo de sitio o fuera para quitarlo."))
										  : FText::GetEmpty();
			}
			return Hero && Def && Hero->IsMenuOpen() ? Txt(AbilityTooltip(*Hero, *Def) + TEXT("\n\nArrastra a otra ranura para cambiarla de sitio o fuera para quitarla."))
													 : FText::GetEmpty();
		}));
		return Zone;
	}

	TSharedRef<SWidget> MakeUltimate()
	{
		auto State = [this](float& Fraction, bool& bUnlocked, bool& bFull, FString& Name, int32& Needed)
		{
			const AForgeCharacter* Hero = HeroOf(Owner);
			Fraction = 0.f;
			bUnlocked = bFull = false;
			Name = TEXT("Definitiva");
			Needed = 30;
			if (!Hero)
			{
				return;
			}
			const forge::AbilityDef* Ult = forge::ultimateOf(Hero->GetActiveFamily());
			bUnlocked = Ult && forge::AbilityBook::unlocked(*Ult, Hero->GetAffinityLevel());
			bFull = Hero->GetMomentum().full();
			Fraction = static_cast<float>(Hero->GetMomentum().fraction());
			if (Ult)
			{
				Name = Utf8(Ult->name);
				Needed = Ult->unlockLevel;
			}
		};
		return SNew(SBox).WidthOverride(SlotW).HeightOverride(SlotH)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[SNew(SImage).Image(White()).ColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.62f))]
				+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom)
				[
					SNew(SBox).HeightOverride(6.f).WidthOverride_Lambda([State]()
					{
						float F; bool U, Full; FString N; int32 L;
						State(F, U, Full, N, L);
						return FOptionalSize(SlotW * F);
					})
					[
						SNew(SImage).Image(White()).ColorAndOpacity(FLinearColor(1.f, 0.55f, 0.1f, 0.85f))
					]
				]
				+ SOverlay::Slot().Padding(5.f, 3.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Font(8, true)).Text_Lambda([State]()
						{
							float F; bool U, Full; FString N; int32 L;
							State(F, U, Full, N, L);
							return Txt(TEXT("R  ") + N);
						})
						.ColorAndOpacity_Lambda([State]()
						{
							float F; bool U, Full; FString N; int32 L;
							State(F, U, Full, N, L);
							return FSlateColor(U ? FLinearColor(1.f, 0.8f, 0.4f) : TextDim);
						})
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Font(8)).ColorAndOpacity(FLinearColor(0.8f, 0.8f, 0.8f)).Text_Lambda([State]()
						{
							float F; bool U, Full; FString N; int32 L;
							State(F, U, Full, N, L);
							if (!U)
							{
								return Txt(FString::Printf(TEXT("afinidad %d"), L));
							}
							return Full ? Txt(TEXT("LISTA")) : Txt(FString::Printf(TEXT("impetu %.0f %%"), F * 100.f));
						})
					]
				]
			];
	}

	TWeakObjectPtr<APlayerController> Owner;
};

// ---------------------------------------------------------------- Menú lateral

class SForgeMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SForgeMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Owner = Args._Owner;
		ChildSlot
		[
			SNew(SBox)
			.WidthOverride(MenuWidth)
			.Visibility_Lambda([this]() { const AForgeCharacter* Hero = HeroOf(Owner); return Hero && Hero->IsMenuOpen() && !Hero->IsDead() ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				SNew(SBorder)
				.BorderImage(White())
				.BorderBackgroundColor(PanelColor)
				.Padding(14.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[MakeTab(EForgeMenuTab::Inventory, TEXT("Inventario"))]
						+ SHorizontalBox::Slot().FillWidth(0.8f).Padding(2.f)[MakeTab(EForgeMenuTab::Equipment, TEXT("Equipo"))]
						+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[MakeTab(EForgeMenuTab::Progress, TEXT("Progreso"))]
						+ SHorizontalBox::Slot().FillWidth(1.3f).Padding(2.f)[MakeTab(EForgeMenuTab::Skills, TEXT("Habilidades (K)"))]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(2.f, 2.f, 2.f, 0.f)
					[
						// Solo mientras estás en una estación o en un mostrador.
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[MakePlaceTab(EForgeMenuTab::Station, TEXT("Estacion de fabricacion (E: cerrar)"))]
						+ SVerticalBox::Slot().AutoHeight()[MakePlaceTab(EForgeMenuTab::Merchant, TEXT("Comerciante (E: cerrar)"))]
						+ SVerticalBox::Slot().AutoHeight()[MakePlaceTab(EForgeMenuTab::Storage, TEXT("Almacen del pueblo (E: cerrar)"))]
						+ SVerticalBox::Slot().AutoHeight()[MakePlaceTab(EForgeMenuTab::Smith, TEXT("Herrero (E: cerrar)"))]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f)
					[
						SNew(STextBlock).Font(Font(8)).ColorAndOpacity(TextDim)
						.Text(Txt(TEXT("Tab: abrir o cerrar  |  El juego sigue corriendo  |  WASD para moverte")))
					]
					+ SVerticalBox::Slot().FillHeight(1.f)[SAssignNew(Body, SBox)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
					[
						SNew(STextBlock).Font(Font(9, true)).ColorAndOpacity_Lambda([this]()
						{
							float Alpha = 0.f;
							if (const AForgeCharacter* Hero = HeroOf(Owner))
							{
								Hero->GetMenuMessage(Alpha);
							}
							return FSlateColor(FLinearColor(Risk.R, Risk.G, Risk.B, Alpha));
						})
						.Text_Lambda([this]()
						{
							float Alpha = 0.f;
							const AForgeCharacter* Hero = HeroOf(Owner);
							return Hero ? Txt(Hero->GetMenuMessage(Alpha)) : FText::GetEmpty();
						})
					]
				]
			]
		];
	}

	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override
	{
		SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
		const AForgeCharacter* Hero = HeroOf(Owner);
		if (!Hero || !Body.IsValid())
		{
			return;
		}
		// Al abrir las habilidades se muestra el arma equipada; luego se puede mirar la otra.
		if (Hero->GetMenuTab() != LastTab)
		{
			SelectedFamily = Hero->GetActiveFamily();
			SellConfirmUid = 0;
			SelectedKey.Reset();
			DiscardConfirm = 0;
		}
		// Se rehace el contenido solo cuando cambia lo que enseña (las cifras que cambian a cada momento van con
		// lambdas), para que la descripción emergente y el arrastre no parpadeen.
		const FString Signature = MakeSignature(*Hero);
		if (Signature != LastSignature)
		{
			LastSignature = Signature;
			LastTab = Hero->GetMenuTab();
			switch (LastTab)
			{
			case EForgeMenuTab::Inventory: Body->SetContent(BuildInventory(*Hero)); break;
			case EForgeMenuTab::Progress: Body->SetContent(BuildProgress(*Hero)); break;
			case EForgeMenuTab::Skills: Body->SetContent(BuildSkills(*Hero)); break;
			case EForgeMenuTab::Equipment: Body->SetContent(BuildEquipment(*Hero)); break;
			case EForgeMenuTab::Station: Body->SetContent(BuildStation(*Hero)); break;
			case EForgeMenuTab::Merchant: Body->SetContent(BuildMerchant(*Hero)); break;
			case EForgeMenuTab::Storage: Body->SetContent(BuildStorage(*Hero)); break;
			case EForgeMenuTab::Smith: Body->SetContent(BuildSmith(*Hero)); break;
			default: Body->SetContent(SNullWidget::NullWidget); break;
			}
		}
	}

private:
	TSharedRef<SWidget> MakeTab(EForgeMenuTab Tab, const TCHAR* Label)
	{
		return SNew(SButton)
			.IsFocusable(false)  // Si el botón se queda el foco, Tab dejaría de cerrar el menú
			.HAlign(HAlign_Center)
			.ButtonColorAndOpacity_Lambda([this, Tab]()
			{
				const AForgeCharacter* Hero = HeroOf(Owner);
				return FSlateColor(Hero && Hero->GetMenuTab() == Tab ? Gold : FLinearColor(0.25f, 0.27f, 0.28f));
			})
			.OnClicked_Lambda([this, Tab]()
			{
				if (AForgeCharacter* Hero = HeroOf(Owner))
				{
					Hero->SetMenuTab(Tab);
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Font(Font(10, true)).Text(Txt(Label))
			];
	}

	TSharedRef<SWidget> MakePlaceTab(EForgeMenuTab Tab, const TCHAR* Label)
	{
		return SNew(SBox)
			.Visibility_Lambda([this, Tab]() { const AForgeCharacter* Hero = HeroOf(Owner); return Hero && Hero->GetMenuTab() == Tab ? EVisibility::Visible : EVisibility::Collapsed; })
			[
				MakeTab(Tab, Label)
			];
	}

	// Botón pequeño que llama a una acción del personaje.
	TSharedRef<SWidget> MakeAction(const FString& Label, TFunction<void(AForgeCharacter&)> Action, bool bEnabled = true, const FString& Tip = FString())
	{
		return SNew(SButton)
			.IsFocusable(false)
			.IsEnabled(bEnabled)
			.ToolTipText(Txt(Tip))
			.OnClicked_Lambda([this, Action]()
			{
				if (AForgeCharacter* H = HeroOf(Owner))
				{
					Action(*H);
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Font(Font(9)).Text(Txt(Label))
			];
	}

	// Fila de lista: título, detalle y botones a la derecha.
	TSharedRef<SWidget> MakeRow(const FString& Title, const FLinearColor& TitleColor, const FString& Detail, const FLinearColor& DetailColor, const TSharedRef<SWidget>& Buttons)
	{
		return SNew(SBorder)
			.BorderImage(White())
			.BorderBackgroundColor(CardColor)
			.Padding(FMargin(8.f, 5.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(10, true)).ColorAndOpacity(TitleColor).Text(Txt(Title))]
					+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(8)).AutoWrapText(true).ColorAndOpacity(DetailColor).Text(Txt(Detail))]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f, 0.f, 0.f)[Buttons]
			];
	}

	static TSharedRef<SWidget> MakeHeading(const FString& Text, int32 Size = 13)
	{
		return SNew(STextBlock).Font(Font(Size, true)).ColorAndOpacity(Gold).Text(Txt(Text));
	}

	static TSharedRef<SWidget> MakeNote(const FString& Text, const FLinearColor& Color = TextDim)
	{
		return SNew(STextBlock).Font(Font(8)).AutoWrapText(true).ColorAndOpacity(Color).Text(Txt(Text));
	}

	static FString GearDetail(const forge::GearItem& Item)
	{
		return FString::Printf(TEXT("%s, calidad %s (%.0f %%)"), UTF8_TO_TCHAR(forge::rarityName(Item.rarity)), UTF8_TO_TCHAR(forge::qualityName(Item.quality)), Item.quality * 100.0);
	}

	// Todo lo que se posee, para saber cuándo rehacer una pantalla.
	static FString BelongingsSignature(const AForgeCharacter& Hero)
	{
		FString S;
		const forge::Belongings Own = Hero.GetBelongings();
		for (const std::vector<forge::InventoryEntry>& List : {forge::inventoryEntries(Own, Hero.GetInventoryConfig()), forge::storageEntries(Own, Hero.GetInventoryConfig())})
		{
			for (const forge::InventoryEntry& Entry : List)
			{
				S += FString::Printf(TEXT("%s:%d:%d:%d;"), *Utf8(Entry.id), Entry.uid, Entry.count, static_cast<int32>(Entry.state));
			}
			S += TEXT("/");
		}
		return S;
	}

	static FString PresetSignature(const AForgeCharacter& Hero)
	{
		FString S = FString::Printf(TEXT("|%d:"), Hero.GetCurrentPreset());
		for (const forge::Preset& Preset : Hero.GetPresets())
		{
			S += FString::Printf(TEXT("%d,%d"), Preset.used ? 1 : 0, static_cast<int32>(Preset.family));
			for (const int Uid : Preset.loadout.slots)
			{
				S += FString::Printf(TEXT(",%d"), Uid);
			}
			S += TEXT(";");
		}
		return S;
	}

	FString MakeSignature(const AForgeCharacter& Hero) const
	{
		FString S = FString::Printf(TEXT("%d|%d|%d|"), static_cast<int32>(Hero.GetMenuTab()), static_cast<int32>(SelectedFamily),
			static_cast<int32>(Hero.GetActiveFamily()));
		switch (Hero.GetMenuTab())
		{
		case EForgeMenuTab::Inventory:
			S += Hero.GetToolSummary() + BelongingsSignature(Hero) + PresetSignature(Hero) + SelectedKey;
			S += FString::Printf(TEXT("|%d,%d,%d,%d,%d,%d,%d"), Hero.GetTrade().coins, static_cast<int32>(Filter), static_cast<int32>(Sort), DiscardConfirm,
				Hero.CanEditAbilities() ? 1 : 0, Hero.GetProgression().level(forge::Skill::Attack), Hero.GetProgression().level(forge::Skill::Defence));
			break;
		case EForgeMenuTab::Merchant:
			S += BelongingsSignature(Hero) + PresetSignature(Hero) + FString::Printf(TEXT("|%d|%d|%d|"), Hero.GetTrade().coins, SellConfirmUid, static_cast<int32>(Hero.GetCraftLog().plans.size()));
			for (const auto& Pair : Hero.GetTrade().bought)
			{
				S += FString::Printf(TEXT("%s=%d;"), *Utf8(Pair.first), Pair.second);
			}
			break;
		case EForgeMenuTab::Smith:
			S += FString::Printf(TEXT("%d,%d|"), Hero.GetSmithQuest().accepted ? 1 : 0, static_cast<int32>(Hero.GetSmithQuest().weapon)) + BelongingsSignature(Hero);
			break;
		case EForgeMenuTab::Storage:
			S += BelongingsSignature(Hero) + PresetSignature(Hero);
			break;
		case EForgeMenuTab::Equipment:
			for (const forge::GearItem& Item : Hero.GetGear().items())
			{
				S += FString::Printf(TEXT("%d:%d:%d:%d;"), Item.uid, Item.revealed ? 1 : 0, Hero.GetLoadout().wears(Item.uid) ? 1 : 0, Item.stored ? 1 : 0);
			}
			S += PresetSignature(Hero);
			S += FString::Printf(TEXT("%d,%d,%d,%.1f"), Hero.CanEditAbilities() ? 1 : 0, Hero.GetProgression().level(forge::Skill::Attack),
				Hero.GetProgression().level(forge::Skill::Defence), Hero.GetTotalDefence());
			break;
		case EForgeMenuTab::Station:
			S += (Hero.GetStation() ? Hero.GetStation()->StationId : FString()) + TEXT("|") + Utf8(Supplement);
			S += FString::Printf(TEXT("|%d,%d|"), Hero.GetProgression().level(forge::Skill::Smithing), Hero.GetProgression().level(forge::Skill::Carpentry));
			S += BelongingsSignature(Hero);
			S += FString::FromInt(static_cast<int32>(Hero.GetCraftLog().plans.size()));
			break;
		case EForgeMenuTab::Progress:
			for (std::size_t i = 0; i < forge::kSkillCount; ++i)
			{
				S += FString::Printf(TEXT("%d,"), Hero.GetProgression().level(static_cast<forge::Skill>(i)));
			}
			break;
		case EForgeMenuTab::Skills:
		{
			const forge::AbilityBook& Book = Hero.GetAbilityBook();
			S += FString::Printf(TEXT("%d,%d,%d|"), Hero.GetProgression().level(forge::Skill::AffinityGauntlets),
				Hero.GetProgression().level(forge::Skill::AffinitySword), Hero.CanEditAbilities() ? 1 : 0);
			for (const auto& Pair : Book.boughtRanks())
			{
				S += FString::Printf(TEXT("%s=%d;"), *Utf8(Pair.first), Pair.second);
			}
			for (int32 f = 0; f < 2; ++f)
			{
				for (int32 i = 0; i < forge::kMaxSlots; ++i)
				{
					S += Utf8(Book.slotId(FamilyAt(f), i)) + TEXT(",");
				}
			}
			break;
		}
		default: break;
		}
		return S;
	}

	// ---- Inventario (GDD 3.2: 40 espacios, pilas de hasta 999) ----

	static FString EntryKey(const forge::InventoryEntry& Entry)
	{
		return FString::Printf(TEXT("%d:%d:%d:%s"), static_cast<int32>(Entry.kind), static_cast<int32>(Entry.state), Entry.uid, *Utf8(Entry.id));
	}

	static bool IsPlan(const forge::InventoryEntry& Entry)
	{
		return forge::passesFilter(Entry, forge::InventoryFilter::Plans);
	}

	// Lo principal que se hace con una casilla: ponérselo, tomarlo o aprenderlo. Los materiales no tienen.
	static void ActivateEntry(AForgeCharacter& Hero, const forge::InventoryEntry& Entry)
	{
		if (Entry.kind == forge::EntryKind::Gear)
		{
			Hero.UiEquip(Entry.uid);
		}
		else if (Entry.kind == forge::EntryKind::Supply)
		{
			Hero.UiUseSupply(Entry.id);
		}
	}

	TSharedRef<SWidget> MakeToggle(const FString& Label, bool bOn, TFunction<void()> Action)
	{
		return SNew(SButton)
			.IsFocusable(false)
			.ButtonColorAndOpacity(bOn ? Gold : FLinearColor(0.25f, 0.27f, 0.28f))
			.OnClicked_Lambda([Action]()
			{
				Action();
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Font(Font(9)).Text(Txt(Label))
			];
	}

	TSharedRef<SWidget> MakeInventoryTools(const std::vector<forge::InventoryEntry>& Entries)
	{
		TSharedRef<SWrapBox> Row = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(3.f, 3.f));
		for (int32 i = 0; i < static_cast<int32>(forge::InventoryFilter::Count); ++i)
		{
			const forge::InventoryFilter Kind = static_cast<forge::InventoryFilter>(i);
			const int32 Count = static_cast<int32>(std::count_if(Entries.begin(), Entries.end(), [Kind](const forge::InventoryEntry& E) { return forge::passesFilter(E, Kind); }));
			Row->AddSlot()[MakeToggle(FString::Printf(TEXT("%s (%d)"), UTF8_TO_TCHAR(forge::inventoryFilterName(Kind)), Count), Filter == Kind, [this, Kind]() { Filter = Kind; })];
		}
		Row->AddSlot()
		[
			MakeToggle(FString::Printf(TEXT("Orden: %s"), UTF8_TO_TCHAR(forge::inventorySortName(Sort))), false, [this]()
			{
				Sort = static_cast<forge::InventorySort>((static_cast<int32>(Sort) + 1) % static_cast<int32>(forge::InventorySort::Count));
			})
		];
		return Row;
	}

	// Ficha de la casilla elegida: qué es y qué se puede hacer con ella.
	TSharedRef<SWidget> MakeEntryPanel(const AForgeCharacter& Hero, const forge::InventoryEntry& Entry)
	{
		const forge::Belongings Own = Hero.GetBelongings();
		TSharedRef<SWrapBox> Buttons = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(4.f, 4.f));
		FString Title = Utf8(forge::entryName(Entry));
		FString Detail;
		FLinearColor Color = TextMain;
		bool bInPreset = false;
		if (const forge::GearItem* Item = Entry.kind == forge::EntryKind::Gear ? Own.gear.find(Entry.uid) : nullptr)
		{
			const forge::GearDef* Def = forge::findGear(Item->def);
			const forge::EquipCheck Check = forge::checkEquip(*Item, Hero.GetProgression());
			const bool bPart = Def && (Def->slot == forge::GearSlot::Blade || Def->slot == forge::GearSlot::Grip);
			Color = AForgeCharacter::RarityColor(Item->rarity);
			Detail = GearDetail(*Item);
			if (!Item->revealed)
			{
				Detail += FString::Printf(TEXT("\n%d propiedades ocultas"), static_cast<int32>(Item->properties.size()));
			}
			else
			{
				for (const forge::GearProperty& P : Item->properties)
				{
					Detail += TEXT("\n") + PropertyLine(P);
				}
			}
			const FString Change = Hero.DescribeSwap(Entry.uid);
			Detail += Change.IsEmpty() ? FString(TEXT("\nSin cambios en las cifras con lo que llevas")) : TEXT("\nSi te lo pones:") + Change;
			bInPreset = forge::inPreset(Hero.GetPresets(), Entry.uid);
			Detail += bInPreset ? TEXT("\nLo usa un conjunto guardado: no se puede tirar") : TEXT("");
			const FString Label = !Check.ok() ? FString::Printf(TEXT("Necesitas %s %d"), UTF8_TO_TCHAR(forge::skillName(Check.skill)), Check.level)
				: FString(bPart ? TEXT("Combinar") : TEXT("Equipar"));
			Buttons->AddSlot()[MakeAction(Label, [Entry](AForgeCharacter& H) { ActivateEntry(H, Entry); }, Check.ok() && Hero.CanEditAbilities(),
				Hero.CanEditAbilities() ? FString() : FString(TEXT("En combate no se puede cambiar el equipo")))];
		}
		else if (Entry.kind == forge::EntryKind::Supply)
		{
			Title += FString::Printf(TEXT(" x%d"), Entry.count);
			if (const forge::RecoveryDef* Def = forge::findRecovery(Entry.id, Hero.GetRecoveryConfig()))
			{
				Detail = RecoveryTooltip(Hero, *Def);
				const std::string Id = Entry.id;
				Buttons->AddSlot()[MakeAction(TEXT("Tomar"), [Entry](AForgeCharacter& H) { ActivateEntry(H, Entry); })];
				Buttons->AddSlot()[MakeAction(TEXT("Poner en acceso directo"), [Id](AForgeCharacter& H) { H.UiAssignItem(Id, -1); }, true,
					TEXT("En el primer acceso libre; tambien puedes arrastrarlo al que quieras"))];
			}
			else
			{
				Detail = TEXT("Al aprenderlo se gasta");
				Buttons->AddSlot()[MakeAction(TEXT("Aprender"), [Entry](AForgeCharacter& H) { ActivateEntry(H, Entry); })];
			}
		}
		else
		{
			Title += FString::Printf(TEXT(" x%d"), Entry.count);
			Detail = Entry.state == forge::StackState::Dungeon ? TEXT("Botin de la mazmorra: se asegura al salir con el boton")
				: TEXT("Sin asegurar: si mueres se queda en tu bolsa. Llevalo al pueblo.");
		}
		// Tirar no tiene vuelta atrás: pide un segundo clic.
		std::vector<int32> Lots{1};
		if (Entry.count > 1)
		{
			Lots.push_back(Entry.count);
		}
		for (const int32 Units : Lots)
		{
			const bool bAsk = DiscardConfirm != Units;
			const FString Label = !bAsk ? FString(TEXT("Seguro?")) : Entry.count == 1 ? FString(TEXT("Tirar")) : Units == 1 ? FString(TEXT("Tirar 1")) : FString::Printf(TEXT("Tirar todo (%d)"), Units);
			Buttons->AddSlot()[MakeAction(Label, [this, Entry, Units, bAsk](AForgeCharacter& H)
			{
				DiscardConfirm = bAsk ? Units : 0;
				if (!bAsk)
				{
					H.UiDiscard(Entry, Units);
				}
			}, !bInPreset, TEXT("Desaparece para siempre"))];
		}
		return SNew(SBorder)
			.BorderImage(White())
			.BorderBackgroundColor(CardColor)
			.Padding(FMargin(8.f, 6.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(11, true)).ColorAndOpacity(Color).Text(Txt(Title))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 6.f)[MakeNote(Detail, TextMain)]
				+ SVerticalBox::Slot().AutoHeight()[Buttons]
			];
	}

	TSharedRef<SWidget> BuildInventory(const AForgeCharacter& Hero)
	{
		const forge::InventoryConfig& Config = Hero.GetInventoryConfig();
		const forge::Belongings Own = Hero.GetBelongings();
		const std::vector<forge::InventoryEntry> Entries = forge::inventoryEntries(Own, Config);
		const std::vector<forge::InventoryEntry> Shown = forge::arrangeEntries(Entries, Own.gear, Filter, Sort);
		constexpr int32 Columns = 5;
		TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(3.f)).MinDesiredSlotWidth(80.f).MinDesiredSlotHeight(66.f);
		const int32 Used = static_cast<int32>(Entries.size());
		const int32 ShownCount = static_cast<int32>(Shown.size());
		// Sin filtro se ven también los espacios libres.
		const int32 Cells = Filter == forge::InventoryFilter::All ? FMath::Max(Config.slots, Used) : ShownCount;
		int32 AtRisk = 0;
		for (const forge::InventoryEntry& Entry : Entries)
		{
			AtRisk += Entry.state != forge::StackState::Kept ? Entry.count : 0;
		}
		const forge::InventoryEntry* Selected = nullptr;
		for (int32 i = 0; i < Cells; ++i)
		{
			const forge::InventoryEntry* Entry = i < ShownCount ? &Shown[static_cast<std::size_t>(i)] : nullptr;
			FLinearColor Edge = FLinearColor(0.2f, 0.2f, 0.2f, 0.6f);
			FLinearColor NameColor = TextMain;
			FString Name, Count, Tip, DragId;
			if (Entry)
			{
				Edge = Entry->state != forge::StackState::Kept ? Risk : Safe;
				Name = Utf8(forge::entryName(*Entry));
				Tip = Name;
				if (const forge::GearItem* Item = Entry->kind == forge::EntryKind::Gear ? Own.gear.find(Entry->uid) : nullptr)
				{
					NameColor = AForgeCharacter::RarityColor(Item->rarity);
					Tip += TEXT("\n") + GearDetail(*Item) + TEXT("\nClic: ver que cambia. Doble clic: ponertelo.");
				}
				else
				{
					Count = FString::FromInt(Entry->count);
					Tip += FString::Printf(TEXT(" x%d"), Entry->count);
					if (Entry->kind == forge::EntryKind::Supply && IsPlan(*Entry))
					{
						Tip += TEXT("\nDoble clic: aprender la receta. El plano se gasta.");
					}
					else if (Entry->kind == forge::EntryKind::Supply)
					{
						DragId = Utf8(forge::itemSlotId(Entry->id));
						Tip += TEXT("\nDoble clic: tomarlo. Arrastralo a un acceso directo (1-8) para usarlo con su tecla.");
					}
				}
				if (Entry->overflow)
				{
					Tip += TEXT("\nNo cabe: no podras recoger nada nuevo hasta hacer sitio.");
				}
				if (!Selected && !SelectedKey.IsEmpty() && EntryKey(*Entry) == SelectedKey)
				{
					Selected = Entry;
					Edge = Gold;
				}
			}
			TSharedRef<SWidget> Cell = SNew(SBorder)
				.BorderImage(White())
				.BorderBackgroundColor(Edge)
				.Padding(Entry && Entry == Selected ? 3.f : 1.5f)
				[
					SNew(SBorder)
					.BorderImage(White())
					.BorderBackgroundColor(Entry ? CardColor : CardDim)
					.Padding(4.f)
					[
						SNew(SOverlay)
						+ SOverlay::Slot().VAlign(VAlign_Top)
						[
							// Ancho fijo: con AutoWrapText la casilla medía una sola línea y cortaba los nombres largos
							SNew(STextBlock).Font(Font(8)).WrapTextAt(70.f).ColorAndOpacity(NameColor).Text(Txt(Name))
						]
						+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
						[
							SNew(STextBlock).Font(Font(10, true)).ColorAndOpacity(Gold).Text(Txt(Count))
						]
					]
				];
			if (Entry)
			{
				const FString Key = EntryKey(*Entry);
				const forge::InventoryEntry Copy = *Entry;
				Cell = SNew(SForgeDragZone)
					.Owner(Owner)
					.AbilityId(DragId)
					.OnPicked_Lambda([this, Key]()
					{
						DiscardConfirm = SelectedKey == Key ? DiscardConfirm : 0;
						SelectedKey = Key;
					})
					.OnActivated_Lambda([this, Copy]()
					{
						if (AForgeCharacter* H = HeroOf(Owner))
						{
							ActivateEntry(*H, Copy);
						}
					})
					[
						Cell
					];
				Cell->SetToolTipText(Txt(Tip));
			}
			Grid->AddSlot(i % Columns, i / Columns)[Cell];
		}

		FString Stored;
		for (const forge::InventoryEntry& Entry : forge::storageEntries(Own, Config))
		{
			const forge::GearDef* Def = Entry.kind == forge::EntryKind::Gear ? forge::findGear(Entry.id) : nullptr;
			Stored += (Stored.IsEmpty() ? TEXT("") : TEXT(", ")) + Utf8(Def ? Def->name : Entry.id) + (Def ? FString() : FString::Printf(TEXT(" %d"), Entry.count));
		}
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
			[
				MakeHeading(FString::Printf(TEXT("INVENTARIO   %d / %d espacios   |   %d monedas"), Used, Config.slots, Hero.GetTrade().coins))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
			[
				MakeNote(FString::Printf(TEXT("Borde naranja: %d materiales sin asegurar (van a la bolsa si mueres; pasan solos al almacen al llegar al pueblo). Borde verde: no se pierde al morir."), AtRisk))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
			[
				SNew(STextBlock).Font(Font(9)).AutoWrapText(true).ColorAndOpacity(TextMain).Text(Txt(TEXT("Herramientas:  ") + Hero.GetToolSummary()))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[MakeInventoryTools(Entries)]
			+ SVerticalBox::Slot().FillHeight(1.f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()[Grid]
				+ SScrollBox::Slot().Padding(0.f, 8.f, 0.f, 0.f)[MakeNote(TEXT("En el almacen: ") + (Stored.IsEmpty() ? FString(TEXT("nada")) : Stored), TextMain)]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
			[
				Selected ? MakeEntryPanel(Hero, *Selected) : MakeNote(TEXT("Clic en un objeto para ver que puedes hacer con el; doble clic para ponertelo o tomarlo."))
			];
	}

	// ---- Comerciante (GDD 9.2 y 9.4) ----

	TSharedRef<SWidget> BuildMerchant(const AForgeCharacter& Hero)
	{
		const forge::TradeConfig& Config = Hero.GetTradeConfig();
		const forge::TradeState& State = Hero.GetTrade();
		const forge::Belongings Own = Hero.GetBelongings();
		TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
		auto Add = [&List](const TSharedRef<SWidget>& Widget, float Top = 2.f)
		{
			List->AddSlot().AutoHeight().Padding(0.f, Top, 0.f, 2.f)[Widget];
		};

		Add(MakeHeading(TEXT("Vende"), 10));
		for (const forge::Ware& Ware : Config.wares)
		{
			const int32 Left = forge::stockLeft(State, Ware);
			const forge::ToolDef* Tool = Ware.kind == forge::WareKind::Tool ? forge::findTool(Ware.id) : nullptr;
			const forge::TradeBlock Block = forge::checkBuy(State, Ware, 1, Own, Hero.GetCraftLog());
			const FString Stock = Left < 0 ? FString(TEXT("siempre hay")) : FString::Printf(TEXT("quedan %d"), Left);
			FString Detail = FString::Printf(TEXT("%d monedas, %s"), Ware.price, *Stock);
			if (Block != forge::TradeBlock::None)
			{
				Detail += TEXT("  |  ") + Utf8(forge::tradeBlockText(Block));
			}
			const std::string Id = Ware.id;
			TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox);
			for (const int32 Count : {1, 5})
			{
				if (Count == 1 || (Ware.kind != forge::WareKind::Tool && Ware.stock >= 5))
				{
					Buttons->AddSlot().AutoWidth().Padding(2.f, 0.f)
					[
						MakeAction(Count == 1 ? FString(TEXT("Comprar")) : FString::Printf(TEXT("x%d"), Count), [Id, Count](AForgeCharacter& H) { H.UiBuy(Id, Count); },
							forge::checkBuy(State, Ware, Count, Own, Hero.GetCraftLog()) == forge::TradeBlock::None)
					];
				}
			}
			Add(MakeRow(Utf8(Tool ? Tool->name : Ware.id), TextMain, Detail, Block == forge::TradeBlock::None ? Safe : Risk, Buttons));
		}

		Add(MakeHeading(FString::Printf(TEXT("Compra (al %.0f %% de su valor)"), Config.sellRate * 100.0), 10), 10.f);
		// Lo que llevas y lo que hay en el almacén, junto.
		std::map<std::string, int32> Stacks[2];  // Materiales y suministros
		std::vector<int> GearUids;
		for (const std::vector<forge::InventoryEntry>& Source : {forge::inventoryEntries(Own, Hero.GetInventoryConfig()), forge::storageEntries(Own, Hero.GetInventoryConfig())})
		{
			for (const forge::InventoryEntry& Entry : Source)
			{
				if (Entry.kind == forge::EntryKind::Gear)
				{
					GearUids.push_back(Entry.uid);
				}
				else
				{
					Stacks[Entry.kind == forge::EntryKind::Supply ? 1 : 0][Entry.id] += Entry.count;
				}
			}
		}
		for (const int Uid : GearUids)
		{
			const forge::GearItem* Item = Own.gear.find(Uid);
			const forge::GearDef* Def = Item ? forge::findGear(Item->def) : nullptr;
			if (!Def)
			{
				continue;
			}
			const bool bPreset = forge::inPreset(Hero.GetPresets(), Uid);
			const int32 Price = forge::sellPrice(forge::gearValue(*Item, Config), 1, Config);
			// Vender una pieza no tiene vuelta atrás: pide un segundo clic.
			const bool bAsk = SellConfirmUid != Uid;
			Add(MakeRow(Utf8(Def->name), AForgeCharacter::RarityColor(Item->rarity),
				GearDetail(*Item) + (bPreset ? TEXT("  |  en un conjunto guardado") : Item->stored ? TEXT("  |  en el almacen") : TEXT("")), TextDim,
				MakeAction(bAsk ? FString::Printf(TEXT("Vender: %d"), Price) : FString(TEXT("Seguro?")), [this, Uid, bAsk](AForgeCharacter& H)
				{
					SellConfirmUid = bAsk ? Uid : 0;
					if (!bAsk)
					{
						H.UiSellGear(Uid);
					}
				}, !bPreset)));
		}
		for (int32 Kind = 0; Kind < 2; ++Kind)
		{
			for (const auto& Pair : Stacks[Kind])
			{
				const std::string Id = Pair.first;
				const int32 Count = Pair.second;
				const bool bSupply = Kind == 1;
				const double Value = bSupply ? forge::supplyValue(Id, Config) : forge::materialValue(Id, Config);
				TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox);
				std::vector<int32> Lots{1};
				if (Count > 10)
				{
					Lots.push_back(10);
				}
				if (Count > 1)
				{
					Lots.push_back(Count);
				}
				for (const int32 Units : Lots)
				{
					const FString Tip = FString::Printf(TEXT("%d por %d monedas"), Units, forge::sellPrice(Value, Units, Config));
					Buttons->AddSlot().AutoWidth().Padding(2.f, 0.f)
					[
						MakeAction(Units == Count && Count > 1 ? FString::Printf(TEXT("Todo (%d)"), Count) : FString::FromInt(Units),
							[Id, Units, bSupply](AForgeCharacter& H) { H.UiSellStack(Id, Units, bSupply); }, true, Tip)
					];
				}
				Add(MakeRow(FString::Printf(TEXT("%s x%d"), *Utf8(Id), Count), TextMain, FString::Printf(TEXT("todo por %d monedas"), forge::sellPrice(Value, Count, Config)), TextDim, Buttons));
			}
		}
		if (GearUids.empty() && Stacks[0].empty() && Stacks[1].empty())
		{
			Add(MakeNote(TEXT("No tienes nada que vender.")));
		}

		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)[MakeHeading(FString::Printf(TEXT("COMERCIANTE   |   %d monedas"), State.coins))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
			[
				SNew(STextBlock).Font(Font(8)).AutoWrapText(true).ColorAndOpacity(TextDim)
				.Text_Lambda([this]()
				{
					const AForgeCharacter* H = HeroOf(Owner);
					const double Left = H ? FMath::Max(0.0, H->GetTradeConfig().restockSeconds - H->GetTrade().sinceRestock) : 0.0;
					return Txt(FString::Printf(TEXT("Repone en %.0f min de juego. Vende tambien lo que tienes en el almacen."), FMath::CeilToDouble(Left / 60.0)));
				})
			]
			+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[List]];
	}

	// ---- Almacén (GDD 3.2) ----

	TSharedRef<SWidget> BuildStorage(const AForgeCharacter& Hero)
	{
		const forge::Belongings Own = Hero.GetBelongings();
		const forge::InventoryConfig& Config = Hero.GetInventoryConfig();
		TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
		for (const bool bToStorage : {true, false})
		{
			const std::vector<forge::InventoryEntry> Entries = bToStorage ? forge::inventoryEntries(Own, Config) : forge::storageEntries(Own, Config);
			List->AddSlot().AutoHeight().Padding(0.f, bToStorage ? 0.f : 10.f, 0.f, 2.f)
			[
				MakeHeading(bToStorage ? FString::Printf(TEXT("Llevas encima (%d / %d)"), forge::usedSlots(Own, Config), Config.slots) : FString(TEXT("En el almacen (sin limite)")), 10)
			];
			if (Entries.empty())
			{
				List->AddSlot().AutoHeight()[MakeNote(TEXT("Nada."))];
			}
			for (const forge::InventoryEntry& Entry : Entries)
			{
				FString Name = Utf8(Entry.id);
				FString Detail;
				FLinearColor Color = TextMain;
				TSharedRef<SWidget> Buttons = SNullWidget::NullWidget;
				const FString Label = bToStorage ? TEXT("Guardar") : TEXT("Sacar");
				if (const forge::GearItem* Item = Entry.kind == forge::EntryKind::Gear ? Own.gear.find(Entry.uid) : nullptr)
				{
					const forge::GearDef* Def = forge::findGear(Item->def);
					Name = Utf8(Def ? Def->name : Item->def);
					Color = AForgeCharacter::RarityColor(Item->rarity);
					Detail = GearDetail(*Item) + (forge::inPreset(Hero.GetPresets(), Entry.uid) ? TEXT("  |  la usa un conjunto guardado") : TEXT(""));
					const int32 Uid = Entry.uid;
					Buttons = MakeAction(Label, [Uid, bToStorage](AForgeCharacter& H) { H.UiMoveGear(Uid, bToStorage); });
				}
				else if (Entry.kind == forge::EntryKind::Supply)
				{
					Name += FString::Printf(TEXT(" x%d"), Entry.count);
					Detail = TEXT("Solo se usa lo que llevas encima");
					const std::string Id = Entry.id;
					const int32 Count = Entry.count;
					Buttons = MakeAction(Label, [Id, Count, bToStorage](AForgeCharacter& H) { H.UiMoveSupply(Id, Count, bToStorage); });
				}
				else
				{
					Name += FString::Printf(TEXT(" x%d"), Entry.count);
					Detail = bToStorage ? TEXT("Pasa solo al almacen al estar en el pueblo") : TEXT("Se usa desde aqui al fabricar y al vender");
				}
				List->AddSlot().AutoHeight().Padding(0.f, 2.f)[MakeRow(Name, Color, Detail, TextDim, Buttons)];
			}
		}
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)[MakeHeading(TEXT("ALMACEN"))]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 0.f, 0.f, 6.f)
			[
				MakeAction(TEXT("Guardar el equipo suelto"), [](AForgeCharacter& H) { H.UiStoreLooseGear(); }, true, TEXT("Todo lo que no llevas puesto ni usa un conjunto guardado"))
			]
			+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[List]];
	}

	// ---- Conjuntos guardados (GDD 3.4) ----

	TSharedRef<SWidget> MakePresets(const AForgeCharacter& Hero)
	{
		TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
		Box->AddSlot().AutoHeight()[MakeHeading(TEXT("Conjuntos (X: pasar al siguiente)"), 10)];
		const forge::Belongings Own = Hero.GetBelongings();
		for (int32 i = 0; i < static_cast<int32>(forge::kPresetCount); ++i)
		{
			const forge::Preset& Preset = Hero.GetPresets()[static_cast<std::size_t>(i)];
			const bool bCurrent = Hero.GetCurrentPreset() == i;
			const forge::PresetCheck Check = forge::checkPreset(Preset, Own.gear, Hero.GetProgression());
			FString Detail = TEXT("Vacio: guarda aqui el arma, la armadura y las habilidades que llevas");
			if (Preset.used)
			{
				Detail = UTF8_TO_TCHAR(forge::familyTitle(Preset.family));
				for (const int Uid : Preset.loadout.slots)
				{
					const forge::GearItem* Item = Uid != 0 ? Own.gear.find(Uid) : nullptr;
					const forge::GearDef* Def = Item ? forge::findGear(Item->def) : nullptr;
					Detail += Def ? TEXT(", ") + Utf8(Def->name) : FString();
				}
				Detail += bCurrent ? TEXT("  |  puesto") : !Check.stored.empty() ? TEXT("  |  falta sacar algo del almacen") : !Check.ok() ? TEXT("  |  no esta completo") : TEXT("");
			}
			TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[MakeAction(TEXT("Usar"), [i](AForgeCharacter& H) { H.StartPresetSwap(i); }, Preset.used && !bCurrent)]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[MakeAction(TEXT("Guardar"), [i](AForgeCharacter& H) { H.UiSavePreset(i); }, Hero.CanEditAbilities(), TEXT("Guarda aqui lo que llevas ahora"))]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2.f, 0.f)[MakeAction(TEXT("Borrar"), [i](AForgeCharacter& H) { H.UiClearPreset(i); }, Preset.used)];
			Box->AddSlot().AutoHeight().Padding(0.f, 2.f)
			[
				MakeRow(FString::Printf(TEXT("Conjunto %d"), i + 1), bCurrent ? Gold : TextMain, Detail, Preset.used && !Check.ok() ? Risk : TextDim, Buttons)
			];
		}
		return Box;
	}

	// ---- Equipo: lo puesto, lo que suma y las piezas para cambiar o combinar (GDD 1.2.4 y 3.4) ----

	static FString PropertyLine(const forge::GearProperty& Property)
	{
		const forge::PropertyDef& Def = forge::propertyDef(Property.type);
		return Def.percent ? FString::Printf(TEXT("+%.1f %% %s"), Property.value * 100.0, UTF8_TO_TCHAR(Def.name))
						   : FString::Printf(TEXT("+%.1f %s"), Property.value, UTF8_TO_TCHAR(Def.name));
	}

	TSharedRef<SWidget> MakeGearRow(const AForgeCharacter& Hero, const forge::GearItem& Item, const forge::GearDef& Def)
	{
		const bool bWorn = Hero.GetLoadout().wears(Item.uid);
		const bool bLevel = forge::checkEquip(Item, Hero.GetProgression()).ok();
		const bool bPart = Def.slot == forge::GearSlot::Blade || Def.slot == forge::GearSlot::Grip;
		FString Detail = FString::Printf(TEXT("%s, calidad %s (%.0f %%)"), UTF8_TO_TCHAR(forge::rarityName(Item.rarity)), UTF8_TO_TCHAR(forge::qualityName(Item.quality)), Item.quality * 100.0);
		FString Properties;
		if (!Item.revealed)
		{
			Properties = FString::Printf(TEXT("%d ocultas: pelea con ella o ensenasela al herrero"), static_cast<int32>(Item.properties.size()));
		}
		else
		{
			for (const forge::GearProperty& P : Item.properties)
			{
				Properties += (Properties.IsEmpty() ? TEXT("") : TEXT("   ")) + PropertyLine(P);
			}
		}
		FString Base;
		if (Def.defence > 0.0)
		{
			const double Quality = forge::baseMultiplier(Item, Hero.GetGearConfig());
			Base = FString::Printf(TEXT("+%.1f Defensa"), Def.defence * Quality);
			for (const forge::GearProperty& P : Def.base)
			{
				Base += TEXT("   ") + PropertyLine({P.type, P.value * Quality});
			}
		}
		const int32 Uid = Item.uid;
		TSharedRef<SVerticalBox> Texts = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(Font(10, true)).ColorAndOpacity(AForgeCharacter::RarityColor(Item.rarity)).Text(Txt(Utf8(Def.name)))
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(Font(8)).ColorAndOpacity(TextDim).Text(Txt(Detail))
			];
		if (!Base.IsEmpty())
		{
			Texts->AddSlot().AutoHeight()
			[
				SNew(STextBlock).Font(Font(8)).AutoWrapText(true).ColorAndOpacity(Safe).Text(Txt(Base))
			];
		}
		if (!Properties.IsEmpty())
		{
			Texts->AddSlot().AutoHeight()
			[
				SNew(STextBlock).Font(Font(8)).AutoWrapText(true).ColorAndOpacity(Item.revealed ? TextMain : Risk).Text(Txt(Properties))
			];
		}
		TSharedRef<SWidget> Row = SNew(SBorder)
			.BorderImage(White())
			.BorderBackgroundColor(bWorn ? FLinearColor(0.17f, 0.15f, 0.08f, 0.95f) : CardColor)
			.Padding(FMargin(8.f, 5.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)[Texts]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f, 0.f, 0.f)
				[
					SNew(SButton)
					.IsFocusable(false)
					.ToolTipText(Txt(bWorn ? TEXT("Vuelve al inventario y la ranura queda vacia") : TEXT("")))
					.OnClicked_Lambda([this, Uid, bWorn, Slot = Def.slot]()
					{
						if (AForgeCharacter* H = HeroOf(Owner))
						{
							bWorn ? H->UiUnequip(Slot) : H->UiEquip(Uid);
						}
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Font(Font(9)).ColorAndOpacity(bLevel || bWorn ? TextMain : Risk)
						.Text(Txt(bWorn ? FString(TEXT("Quitar")) : !bLevel ? FString::Printf(TEXT("Nivel %d"), Def.level) : FString(bPart ? TEXT("Combinar") : TEXT("Equipar"))))
					]
				]
			];
		Row->SetToolTipText(TAttribute<FText>::CreateLambda([this, Uid, bWorn]()
		{
			const AForgeCharacter* H = HeroOf(Owner);
			if (!H || bWorn)
			{
				return bWorn ? Txt(TEXT("Lo llevas puesto")) : FText::GetEmpty();
			}
			const FString Change = H->DescribeSwap(Uid);
			return Txt(Change.IsEmpty() ? FString(TEXT("Sin cambios en las cifras con lo que llevas")) : TEXT("Si te lo pones:") + Change);
		}));
		return Row;
	}

	// «Vida 130 = 110 tuya + 20 del equipo»: las disciplinas y el equipo suman por separado (1.5.1).
	static FString StatLine(const TCHAR* Name, const forge::StatValue& Value)
	{
		double Gear = 0.0;
		for (const forge::Contribution& Part : Value.parts)
		{
			Gear += Part.source == "Equipo" ? Part.flat : 0.0;
		}
		return FString::Printf(TEXT("%s %.0f = %.0f por ti + %.0f del equipo"), Name, Value.value(), Value.value() - Gear, Gear);
	}

	TSharedRef<SWidget> BuildEquipment(const AForgeCharacter& Hero)
	{
		const forge::Loadout& Worn = Hero.GetLoadout();
		const forge::GearBag& Bag = Hero.GetGear();
		auto WeaponText = [](const forge::Weapon& W)
		{
			return FString::Printf(TEXT("dano %.1f, velocidad %.0f %%, impacto %.0f %%, bloqueo %.0f %%"), W.profile.damage, W.speed * 100.0, W.impact * 100.0, W.profile.stability * 100.0);
		};
		FString Sword;
		if (Worn.swordReady())
		{
			const forge::GearItem* Blade = Bag.find(Worn[forge::GearSlot::Blade]);
			const forge::GearItem* Grip = Bag.find(Worn[forge::GearSlot::Grip]);
			Sword = FString::Printf(TEXT("Espada: %s + %s\n%s"), *Utf8(forge::findGear(Blade->def)->name), *Utf8(forge::findGear(Grip->def)->name).ToLower(),
				*WeaponText(Hero.GetWeaponOf(forge::WeaponFamily::Sword)));
		}
		else
		{
			Sword = TEXT("Espada: elige una hoja y una empunadura para combinarla (gratis, y puedes cambiarlas cuando quieras)");
		}
		const TCHAR* Weight = Hero.GetWeightClass() == forge::WeightClass::Heavy ? TEXT("pesada (salto corto)")
			: Hero.GetWeightClass() == forge::WeightClass::Medium ? TEXT("media (rodada)") : TEXT("ligera (dash)");
		const FString Totals = StatLine(TEXT("Defensa"), Hero.GetStatDetail(forge::PropertyType::Defence)) + TEXT("\n")
			+ StatLine(TEXT("Vida"), Hero.GetStatDetail(forge::PropertyType::Health)) + TEXT("\n")
			+ StatLine(TEXT("Estamina"), Hero.GetStatDetail(forge::PropertyType::Stamina)) + TEXT("\n")
			+ StatLine(TEXT("Aguante"), Hero.GetStatDetail(forge::PropertyType::Poise)) + TEXT("\n")
			+ FString::Printf(TEXT("Clase %s"), Weight);

		TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
		List->AddSlot().AutoHeight().Padding(0.f, 4.f)[MakePresets(Hero)];
		for (std::size_t s = 0; s < forge::kGearSlotCount; ++s)
		{
			const forge::GearSlot Slot = static_cast<forge::GearSlot>(s);
			std::vector<const forge::GearItem*> Items;
			for (const forge::GearItem& Item : Bag.items())
			{
				const forge::GearDef* Def = forge::findGear(Item.def);
				if (Def && Def->slot == Slot && !Item.stored)  // Lo del almacén se saca allí
				{
					// Lo puesto, lo primero; el resto, de lo más nuevo a lo más viejo.
					Items.insert(Worn.wears(Item.uid) || Items.empty() || !Worn.wears(Items.front()->uid) ? Items.begin() : Items.begin() + 1, &Item);
				}
			}
			List->AddSlot().AutoHeight().Padding(0.f, 6.f, 0.f, 2.f)
			[
				SNew(STextBlock).Font(Font(10, true)).ColorAndOpacity(Items.empty() ? TextDim : Gold)
				.Text(Txt(FString::Printf(TEXT("%s%s"), UTF8_TO_TCHAR(forge::gearSlotName(Slot)), Items.empty() ? TEXT(": nada todavia") : TEXT(""))))
			];
			for (const forge::GearItem* Item : Items)
			{
				List->AddSlot().AutoHeight().Padding(0.f, 2.f)[MakeGearRow(Hero, *Item, *forge::findGear(Item->def))];
			}
		}
		auto Info = [](const FString& Text, const FLinearColor& Color)
		{
			return SNew(STextBlock).Font(Font(9)).AutoWrapText(true).ColorAndOpacity(Color).Text(Txt(Text));
		};
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)[SNew(STextBlock).Font(Font(13, true)).ColorAndOpacity(Gold).Text(Txt(TEXT("EQUIPO")))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)[Info(Totals, TextMain)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
			[
				Info(FString::Printf(TEXT("%s: %s"), *Utf8(Hero.GetWeaponOf(forge::WeaponFamily::Gauntlets).name), *WeaponText(Hero.GetWeaponOf(forge::WeaponFamily::Gauntlets))), TextMain)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)[Info(Sword, Worn.swordReady() ? TextMain : Risk)]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Font(Font(8)).AutoWrapText(true).ColorAndOpacity(Hero.CanEditAbilities() ? TextDim : Risk)
				.Text(Txt(Hero.CanEditAbilities() ? TEXT("Pasa el raton por una pieza para ver que mejora o empeora.") : TEXT("En combate no se puede cambiar el equipo.")))
			]
			+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[List]];
	}

	// ---- Estación: sus recetas con lo que piden y lo que tienes (GDD 1.2.4) ----

	TSharedRef<SWidget> MakeCraftButton(const std::string& RecipeId, int32 Units, const FString& Label, bool bEnabled)
	{
		return SNew(SButton)
			.IsFocusable(false)
			.IsEnabled(bEnabled)
			.OnClicked_Lambda([this, RecipeId, Units]()
			{
				AForgeCharacter* H = HeroOf(Owner);
				const forge::RecipeDef* R = forge::findRecipe(RecipeId);
				if (H && R)
				{
					// El suplemento solo va con las recetas que lo admiten.
					const std::vector<std::string> Allowed = forge::supplementsFor(*R);
					const bool bUse = std::find(Allowed.begin(), Allowed.end(), Supplement) != Allowed.end();
					H->UiStartCraft(*R, Units, bUse ? Supplement : std::string());
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Font(Font(9)).Text(Txt(Label))
			];
	}

	TSharedRef<SWidget> MakeRecipeRow(const AForgeCharacter& Hero, const forge::RecipeDef& Recipe)
	{
		const std::vector<std::string> Allowed = forge::supplementsFor(Recipe);
		const std::string Extra = std::find(Allowed.begin(), Allowed.end(), Supplement) != Allowed.end() ? Supplement : std::string();
		const forge::CraftCheck Check = forge::checkCraft(Recipe, Extra, Hero.GetProgression(), Hero.GetExpedition(), Hero.GetCraftLog());
		const bool bLocked = Check.block == forge::CraftBlock::Plan || Check.block == forge::CraftBlock::Level;
		FString Needs;
		for (const forge::MaterialStack& M : Recipe.inputs)
		{
			Needs += FString::Printf(TEXT("%s%s %d/%d"), Needs.IsEmpty() ? TEXT("") : TEXT("   "), *Utf8(M.id), Hero.GetExpedition().available(M.id), M.count);
		}
		if (!Extra.empty())
		{
			Needs += FString::Printf(TEXT("   %s %d/1"), *Utf8(Extra), Hero.GetExpedition().available(Extra));
		}
		FString Title = Utf8(Recipe.name);
		if (Recipe.outputCount > 1)
		{
			Title += FString::Printf(TEXT(" x%d"), Recipe.outputCount);
		}
		TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox);
		if (bLocked)
		{
			Buttons->AddSlot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Risk)
				.Text(Txt(Check.block == forge::CraftBlock::Plan ? FString(TEXT("falta el plano")) : FString::Printf(TEXT("%s %d"), UTF8_TO_TCHAR(forge::skillName(Recipe.skill)), Recipe.level)))
			];
		}
		else if (Recipe.kind == forge::CraftKind::Processing)
		{
			Buttons->AddSlot().AutoWidth().Padding(2.f, 0.f)[MakeCraftButton(Recipe.id, 1, TEXT("1"), Check.ok())];
			Buttons->AddSlot().AutoWidth().Padding(2.f, 0.f)[MakeCraftButton(Recipe.id, 5, TEXT("5"), Check.ok() && Check.maxUnits >= 5)];
			Buttons->AddSlot().AutoWidth().Padding(2.f, 0.f)[MakeCraftButton(Recipe.id, Check.maxUnits, FString::Printf(TEXT("Todo (%d)"), Check.ok() ? Check.maxUnits : 0), Check.ok())];
		}
		else
		{
			Buttons->AddSlot().AutoWidth()[MakeCraftButton(Recipe.id, 1, TEXT("Fabricar"), Check.ok())];
		}

		TSharedRef<SWidget> Row = SNew(SBorder)
			.BorderImage(White())
			.BorderBackgroundColor(bLocked ? CardDim : CardColor)
			.Padding(FMargin(8.f, 5.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Font(10, true)).ColorAndOpacity(bLocked ? TextDim : TextMain).Text(Txt(Title))
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Font(8)).AutoWrapText(true).ColorAndOpacity(Check.maxUnits > 0 ? Safe : bLocked ? TextDim : Risk).Text(Txt(Needs))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f, 0.f, 0.f)[Buttons]
			];

		FString Tip = FString::Printf(TEXT("%s  (%s nivel %d)"), *Title, UTF8_TO_TCHAR(forge::skillName(Recipe.skill)), Recipe.level);
		if (const forge::GearDef* Def = Recipe.output == forge::CraftOutput::Gear ? forge::findGear(Recipe.outputId) : nullptr)
		{
			const int32 Level = Hero.GetProgression().level(Recipe.skill);
			const forge::CraftingConfig Settings = Hero.GetCraftingConfig();
			const std::array<double, 4> Chances = forge::rarityChances(forge::craftMastery(Recipe, Level, 0.0, Settings), Settings);
			if (Def->defence > 0.0)
			{
				Tip += FString::Printf(TEXT("\nDefensa %.0f, peso %.1f"), Def->defence, Def->weight);
				for (const forge::GearProperty& P : Def->base)
				{
					Tip += TEXT("\n") + PropertyLine(P);
				}
			}
			if (const forge::BladePart* Blade = Def->slot == forge::GearSlot::Blade ? forge::findBlade(forge::bladeCatalog(), Def->id) : nullptr)
			{
				Tip += FString::Printf(TEXT("\nDano %.0f, impacto %.0f %%, alcance %.0f %%"), Blade->damage, Blade->impact * 100.0, Blade->reach * 100.0);
			}
			if (const forge::GripPart* Grip = Def->slot == forge::GearSlot::Grip ? forge::findGrip(forge::gripCatalog(), Def->id) : nullptr)
			{
				Tip += FString::Printf(TEXT("\nVelocidad %.0f %%, dano %.0f %%, impacto %.0f %%, bloqueo +%.0f %%, parry +%.0f ms"), Grip->speed * 100.0, Grip->damage * 100.0,
					Grip->impact * 100.0, Grip->stability * 100.0, Grip->parryWindow * 1000.0);
			}
			Tip += FString::Printf(TEXT("\nPara llevarlo: %s %d"), UTF8_TO_TCHAR(forge::skillName(forge::equipSkill(Def->slot))), Def->level);
			Tip += FString::Printf(TEXT("\nPoco comun %.1f %%, raro %.1f %%, epico %.1f %%, legendario %.1f %%"), Chances[0] * 100.0, Chances[1] * 100.0, Chances[2] * 100.0, Chances[3] * 100.0);
			Tip += forge::uniquePossible(Recipe, Level, Settings) ? FString::Printf(TEXT("\nUnico: %.2f %%"), Settings.uniqueChance * 100.0)
																	 : FString(TEXT("\nUnico: ya no (receta muy por debajo de tu nivel)"));
			Tip += TEXT("\nLos golpes precisos mejoran calidad, rareza y XP.");
		}
		Row->SetToolTipText(Txt(Tip));
		return Row;
	}

	TSharedRef<SWidget> BuildStation(const AForgeCharacter& Hero)
	{
		const AForgeStation* Station = Hero.GetStation();
		if (!Station)
		{
			return SNullWidget::NullWidget;
		}
		const forge::CraftStation Kind = Station->GetKind();
		TSharedRef<SVerticalBox> Box = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
			[
				SNew(STextBlock).Font(Font(13, true)).ColorAndOpacity(Gold).Text(Txt(FString(UTF8_TO_TCHAR(forge::stationName(Kind))).ToUpper()))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
			[
				SNew(STextBlock).Font(Font(8)).AutoWrapText(true).ColorAndOpacity(TextDim)
				.Text(Txt(Kind == forge::CraftStation::Furnace
					? TEXT("Fundir es automatico. Si lo dejas a medias no pierdes los materiales que falten. Lo hecho va directo al almacen del pueblo.")
					: TEXT("Clic cuando la marca cruce la franja verde: golpe preciso, opcional. Mejora la calidad, la rareza y la XP; fallar no penaliza.")))
			];
		if (Kind != forge::CraftStation::Furnace)
		{
			// Material suplementario: uno por objeto; inclina el sorteo de propiedades sin garantizar nada.
			// En varias líneas si no cabe: con los cuatro botones se salía del panel.
			TSharedRef<SWrapBox> Row = SNew(SWrapBox).UseAllottedSize(true)
				+ SWrapBox::Slot().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)[SNew(STextBlock).Font(Font(9)).ColorAndOpacity(TextMain).Text(Txt(TEXT("Suplemento:")))];
			for (const char* Name : {"", "Hueso", "Resina", "Esquirla de cuarzo"})
			{
				const std::string Id = Name;
				const FString Label = Id.empty() ? FString(TEXT("Ninguno")) : FString::Printf(TEXT("%s (%d)"), *Utf8(Id), Hero.GetExpedition().available(Id));
				const forge::PropertyType OnWeapon = forge::supplementProperty(Id, false);
				const forge::PropertyType OnArmour = forge::supplementProperty(Id, true);
				FString Tip = TEXT("Sin suplemento");
				if (OnWeapon != forge::PropertyType::Count)
				{
					Tip = FString::Printf(TEXT("Mas facil que salga: %s en armas"), *FString(UTF8_TO_TCHAR(forge::propertyDef(OnWeapon).name)).ToLower());
					if (OnArmour != forge::PropertyType::Count)
					{
						Tip += FString::Printf(TEXT(", %s en armadura"), *FString(UTF8_TO_TCHAR(forge::propertyDef(OnArmour).name)).ToLower());
					}
				}
				Row->AddSlot().Padding(2.f, 1.f)
				[
					SNew(SButton)
					.IsFocusable(false)
					.ToolTipText(Txt(Tip))
					.ButtonColorAndOpacity(Supplement == Id ? Gold : FLinearColor(0.25f, 0.27f, 0.28f))
					.OnClicked_Lambda([this, Id]()
					{
						Supplement = Id;
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Font(Font(8)).Text(Txt(Label))
					]
				];
			}
			Box->AddSlot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)[Row];
		}
		TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
		for (const forge::RecipeDef* Recipe : forge::recipesOf(Kind))
		{
			List->AddSlot().AutoHeight().Padding(0.f, 2.f)[MakeRecipeRow(Hero, *Recipe)];
		}
		Box->AddSlot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[List]];
		return Box;
	}

	// ---- Herrero: elegir la primera arma (GDD 4.1). Se puede cambiar mientras no esté hecha ----

	TSharedRef<SWidget> BuildSmith(const AForgeCharacter& Hero)
	{
		const forge::SmithQuest& Quest = Hero.GetSmithQuest();
		auto Info = [](const FString& Text, const FLinearColor& Color, int32 Size)
		{
			return SNew(STextBlock).Font(Font(Size)).AutoWrapText(true).ColorAndOpacity(Color).Text(Txt(Text));
		};
		TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
		for (const forge::FirstWeapon& Weapon : forge::firstWeapons())
		{
			const forge::WeaponFamily Family = Weapon.family;
			const bool bCurrent = Quest.accepted && Quest.weapon == Family;
			FString Needs;
			for (const forge::MaterialStack& M : forge::firstWeaponCost(Weapon))
			{
				Needs += FString::Printf(TEXT("%s%s %d/%d"), Needs.IsEmpty() ? TEXT("") : TEXT("   "), *Utf8(M.id), Hero.GetExpedition().available(M.id), M.count);
			}
			List->AddSlot().AutoHeight().Padding(0.f, 4.f)
			[
				SNew(SBorder).BorderImage(White()).BorderBackgroundColor(CardColor).Padding(FMargin(10.f, 8.f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).Font(Font(12, true)).ColorAndOpacity(bCurrent ? Gold : TextMain).Text(Txt(UTF8_TO_TCHAR(forge::familyTitle(Family))))]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 3.f)[Info(Utf8(Weapon.summary), TextMain, 9)]
						+ SVerticalBox::Slot().AutoHeight()[Info(TEXT("Materiales: ") + Needs, TextDim, 9)]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 0.f, 0.f)
					[
						MakeAction(bCurrent ? TEXT("Elegida") : Quest.accepted ? TEXT("Cambiar") : TEXT("Elegir"), [Family](AForgeCharacter& H) { H.UiChooseFirstWeapon(Family); }, !bCurrent)
					]
				]
			];
		}
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)[SNew(STextBlock).Font(Font(13, true)).ColorAndOpacity(Gold).Text(Txt(TEXT("TU PRIMERA ARMA")))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
			[
				Info(Quest.accepted ? TEXT("Ahora: ") + Hero.GetQuestText() : FString(TEXT("Que arma quieres aprender a hacer? Te guiare paso a paso. Podras cambiar de idea hasta que la tengas, y hacer las demas despues.")), TextMain, 9)
			]
			+ SVerticalBox::Slot().AutoHeight()[List];
	}

	// ---- Progreso: cada disciplina con su nivel y el máximo (referencia: captura de Paola del 20 dic) ----

	TSharedRef<SWidget> BuildProgress(const AForgeCharacter& /*Hero*/)
	{
		TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(3.f)).MinDesiredSlotHeight(58.f);
		int32 Cell = 0;
		for (std::size_t i = 0; i < forge::kDisciplineCount; ++i)
		{
			const forge::Skill Skill = static_cast<forge::Skill>(i);
			Grid->AddSlot(Cell % 3, Cell / 3)[MakeSkillCard(Skill)];
			++Cell;
		}
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 4.f)
			[
				SNew(STextBlock).Font(Font(15, true)).ColorAndOpacity(Gold)
				.Text_Lambda([this]() { const AForgeCharacter* H = HeroOf(Owner); return Txt(FString::Printf(TEXT("NIVEL TOTAL  %d"), H ? H->GetProgression().totalLevel() : 0)); })
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 8.f)
			[
				SNew(STextBlock).Font(Font(9)).ColorAndOpacity(TextDim)
				.Text_Lambda([this]() { const AForgeCharacter* H = HeroOf(Owner); return Txt(FString::Printf(TEXT("Nivel de combate %.1f  |  apagadas: llegan en MVP 1.x"), H ? forge::combatLevel(H->GetProgression()) : 1.0)); })
			]
			+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[Grid]];
	}

	TSharedRef<SWidget> MakeSkillCard(forge::Skill Skill)
	{
		const bool bPlayable = forge::isInMvp1(Skill);
		FLinearColor Accent;
		switch (forge::categoryOf(Skill))
		{
		case forge::SkillCategory::Combat: Accent = FLinearColor(0.85f, 0.55f, 0.3f); break;
		case forge::SkillCategory::Physical: Accent = FLinearColor(0.85f, 0.3f, 0.3f); break;
		case forge::SkillCategory::Gathering: Accent = FLinearColor(0.4f, 0.75f, 0.4f); break;
		default: Accent = FLinearColor(0.45f, 0.65f, 0.95f); break;
		}
		if (!bPlayable)
		{
			Accent *= 0.45f;
		}
		const FString Name = UTF8_TO_TCHAR(forge::skillName(Skill));
		auto Fraction = [this, Skill]() -> float
		{
			const AForgeCharacter* H = HeroOf(Owner);
			if (!H)
			{
				return 0.f;
			}
			const forge::Progression& P = H->GetProgression();
			const forge::CurveConfig& C = P.config().curves[forge::index(Skill)];
			const int32 L = P.level(Skill);
			const double From = forge::xpForLevel(C, L), To = forge::xpForLevel(C, FMath::Min(L + 1, C.maxLevel));
			return To > From ? static_cast<float>(FMath::Clamp((P.xp(Skill) - From) / (To - From), 0.0, 1.0)) : 1.f;
		};
		TSharedRef<SWidget> Card = SNew(SBorder)
			.BorderImage(White())
			.BorderBackgroundColor(bPlayable ? CardColor : CardDim)
			.Padding(FMargin(6.f, 5.f))
			[
				SNew(SHorizontalBox)
				// Icono provisional: inicial de la disciplina sobre el color de su categoría (iconos en el hito 15).
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(34.f).HeightOverride(34.f)
					[
						SNew(SBorder).BorderImage(White()).BorderBackgroundColor(Accent).HAlign(HAlign_Center).VAlign(VAlign_Center)
						[
							SNew(STextBlock).Font(Font(13, true)).ColorAndOpacity(FLinearColor(0.05f, 0.05f, 0.05f)).Text(Txt(Name.Left(2)))
						]
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(6.f, 0.f, 0.f, 0.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[
						SNew(STextBlock).Font(Font(14, true)).ColorAndOpacity(bPlayable ? TextMain : TextDim)
						.Text_Lambda([this, Skill]() { const AForgeCharacter* H = HeroOf(Owner); return Txt(FString::Printf(TEXT("%02d"), H ? H->GetProgression().level(Skill) : 1)); })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 1.f)
					[
						SNew(SBox).HeightOverride(4.f)
						[
							SNew(SOverlay)
							+ SOverlay::Slot()[SNew(SImage).Image(White()).ColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.5f))]
							+ SOverlay::Slot().HAlign(HAlign_Left)
							[
								SNew(SBox).WidthOverride_Lambda([Fraction]() { return FOptionalSize(80.f * Fraction()); })
								[
									SNew(SImage).Image(White()).ColorAndOpacity(Gold)
								]
							]
						]
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[
						SNew(STextBlock).Font(Font(9)).ColorAndOpacity(TextDim)
						.Text_Lambda([this, Skill]() { const AForgeCharacter* H = HeroOf(Owner); return Txt(FString::Printf(TEXT("/ %d"), H ? H->GetProgression().config().curves[forge::index(Skill)].maxLevel : 99)); })
					]
				]
			];
		Card->SetToolTipText(TAttribute<FText>::CreateLambda([this, Skill, Name, bPlayable]()
		{
			const AForgeCharacter* H = HeroOf(Owner);
			if (!H)
			{
				return FText::GetEmpty();
			}
			const forge::Progression& P = H->GetProgression();
			const forge::CurveConfig& C = P.config().curves[forge::index(Skill)];
			const int32 L = P.level(Skill);
			const double Next = forge::xpForLevel(C, FMath::Min(L + 1, C.maxLevel));
			FString Tip = FString::Printf(TEXT("%s  nivel %d de %d\n%.0f XP"), *Name, L, C.maxLevel, P.xp(Skill));
			if (L < C.maxLevel)
			{
				Tip += FString::Printf(TEXT("\nFaltan %.0f XP para el nivel %d"), Next - P.xp(Skill), L + 1);
			}
			if (!bPlayable)
			{
				Tip += TEXT("\nTodavia no se puede practicar (llega en MVP 1.x)");
			}
			return Txt(Tip);
		}));
		return Card;
	}

	// ---- Habilidades: armas con su afinidad y la lista de la elegida ----

	TSharedRef<SWidget> BuildSkills(const AForgeCharacter& Hero)
	{
		TSharedRef<SHorizontalBox> Weapons = SNew(SHorizontalBox);
		for (int32 f = 0; f < 2; ++f)
		{
			const forge::WeaponFamily Family = FamilyAt(f);
			const bool bEquipped = Hero.GetActiveFamily() == Family;
			const bool bSelected = SelectedFamily == Family;
			Weapons->AddSlot().FillWidth(1.f).Padding(2.f)
			[
				SNew(SBorder)
				.BorderImage(White())
				.BorderBackgroundColor(bEquipped ? Gold : FLinearColor(0.2f, 0.2f, 0.2f, 0.8f))  // Resalta el arma equipada
				.Padding(2.f)
				[
					SNew(SButton)
					.IsFocusable(false)
					.ButtonColorAndOpacity(bSelected ? FLinearColor(0.35f, 0.32f, 0.22f) : FLinearColor(0.14f, 0.15f, 0.16f))
					.OnClicked_Lambda([this, Family]()
					{
						SelectedFamily = Family;
						return FReply::Handled();
					})
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(Font(11, true)).ColorAndOpacity(TextMain)
							.Text(Txt(FString::Printf(TEXT("%s%s"), UTF8_TO_TCHAR(forge::familyTitle(Family)), bEquipped ? TEXT("  (equipada)") : TEXT(""))))
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(Font(9)).ColorAndOpacity(Gold)
							.Text(Txt(FString::Printf(TEXT("Afinidad %d / 99"), Hero.GetProgression().level(forge::affinityOf(Family)))))
						]
					]
				]
			];
		}

		const forge::WeaponFamily Family = SelectedFamily;
		const forge::AbilityBook& Book = Hero.GetAbilityBook();
		const int32 Level = Hero.GetProgression().level(forge::affinityOf(Family));
		const bool bEquippedFamily = Hero.GetActiveFamily() == Family;

		TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
		for (const forge::AbilityDef* DefPtr : forge::abilitiesOf(Family))
		{
			const forge::AbilityDef& Def = *DefPtr;
			const int32 Rank = Book.rank(Def, Level);
			const bool bUnlocked = Rank > 0;
			int32 InSlot = -1;
			for (int32 s = 0; s < Book.config().slots; ++s)
			{
				if (Book.slotId(Family, s) == Def.id)
				{
					InSlot = s;
				}
			}
			FString KindTag = UTF8_TO_TCHAR(forge::abilityKindName(Def.kind));
			if (Def.behavior == forge::AbilityBehavior::Held) KindTag += TEXT(" - clic izq.");
			else if (Def.kind == forge::AbilityKind::Ultimate) KindTag += TEXT(" - R");
			else if (InSlot >= 0) KindTag += FString::Printf(TEXT(" - ranura %d"), InSlot + 1);
			const bool bDraggable = bUnlocked && bEquippedFamily && forge::isSlottable(Def);
			const std::string Id = Def.id;

			TSharedRef<SForgeDragZone> Zone = SNew(SForgeDragZone)
				.Owner(Owner)
				.AbilityId(bDraggable ? Utf8(Id) : FString())
				[
					SNew(SBorder)
					.BorderImage(White())
					.BorderBackgroundColor(bUnlocked ? CardColor : CardDim)
					.Padding(FMargin(8.f, 5.f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(STextBlock).Font(Font(10, true)).ColorAndOpacity(bUnlocked ? (bDraggable ? TextMain : FLinearColor(0.8f, 0.8f, 0.75f)) : TextDim)
								.Text(Txt(Utf8(Def.name)))
							]
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(STextBlock).Font(Font(8)).ColorAndOpacity(TextDim).Text(Txt(KindTag))
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f)
						[
							SNew(STextBlock).Font(Font(9)).ColorAndOpacity(bUnlocked ? Safe : Risk)
							.Text(Txt(bUnlocked ? FString::Printf(TEXT("rango %d/%d"), Rank, Def.maxRank) : FString::Printf(TEXT("nivel %d"), Def.unlockLevel)))
						]
					]
				];
			Zone->SetToolTipText(TAttribute<FText>::CreateLambda([this, Id, bDraggable, bUnlocked]()
			{
				const AForgeCharacter* H = HeroOf(Owner);
				const forge::AbilityDef* D = forge::findAbility(Id);
				if (!H || !D)
				{
					return FText::GetEmpty();
				}
				FString Tip = AbilityTooltip(*H, *D) + FString::Printf(TEXT("\nNivel de afinidad requerido: %d"), D->unlockLevel);
				if (bDraggable)
				{
					Tip += TEXT("\n\nArrastrala a una ranura de la barra 1-8.");
				}
				else if (bUnlocked && forge::isSlottable(*D) && D->family != H->GetActiveFamily())
				{
					Tip += TEXT("\n\nEquipa esta arma (X) para ponerla en la barra.");
				}
				return Txt(Tip);
			}));

			List->AddSlot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)[Zone]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f, 0.f, 0.f)
				[
					SNew(SButton)
					.IsFocusable(false)
					.ToolTipText(Txt(TEXT("Subir un rango con un punto libre")))
					.Visibility(bUnlocked && Rank < Def.maxRank ? EVisibility::Visible : EVisibility::Hidden)
					.OnClicked_Lambda([this, Id]()
					{
						AForgeCharacter* H = HeroOf(Owner);
						if (const forge::AbilityDef* D = forge::findAbility(Id); H && D)
						{
							H->UiRaiseRank(*D);
						}
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Font(Font(10, true)).Text(Txt(TEXT("+")))
					]
				]
			];
		}

		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Weapons]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 4.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(Font(10, true)).ColorAndOpacity(Gold)
					.Text(Txt(FString::Printf(TEXT("%s: %d puntos libres"), UTF8_TO_TCHAR(forge::familyTitle(Family)), Book.pointsAvailable(Family, Level))))
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SButton)
					.IsFocusable(false)
					.ToolTipText(Txt(TEXT("Devuelve todos los puntos de esta arma (solo fuera de combate)")))
					.OnClicked_Lambda([this, Family]()
					{
						if (AForgeCharacter* H = HeroOf(Owner))
						{
							H->UiResetPoints(Family);
						}
						return FReply::Handled();
					})
					[
						SNew(STextBlock).Font(Font(9)).Text(Txt(TEXT("Reasignar puntos")))
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
			[
				SNew(STextBlock).Font(Font(8)).AutoWrapText(true)
				.ColorAndOpacity(Hero.CanEditAbilities() ? TextDim : Risk)
				.Text(Txt(Hero.CanEditAbilities()
					? TEXT("Arrastra una activa a la barra 1-8. De ranura a ranura se intercambian; fuera de la barra se quita. Pasa el raton por encima para ver que hace.")
					: TEXT("En combate: puedes subir rangos, pero las ranuras solo se cambian fuera de combate.")))
			]
			+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[List]];
	}

	TWeakObjectPtr<APlayerController> Owner;
	TSharedPtr<SBox> Body;
	FString LastSignature;
	EForgeMenuTab LastTab = EForgeMenuTab::None;
	forge::WeaponFamily SelectedFamily = forge::WeaponFamily::Gauntlets;
	int32 SellConfirmUid = 0;  // Pieza que espera el segundo clic para venderse
	forge::InventoryFilter Filter = forge::InventoryFilter::All;
	forge::InventorySort Sort = forge::InventorySort::Kind;
	FString SelectedKey;       // Casilla elegida del inventario (EntryKey)
	int32 DiscardConfirm = 0;  // Unidades que esperan el segundo clic para tirarse
	std::string Supplement;  // Elegido en la estación; vacío = ninguno
};
} // namespace

namespace ForgeUi
{
TSharedRef<SWidget> MakeMenu(TWeakObjectPtr<APlayerController> Owner)
{
	return SNew(SForgeMenu).Owner(Owner);
}

TSharedRef<SWidget> MakeAbilityBar(TWeakObjectPtr<APlayerController> Owner)
{
	return SNew(SForgeAbilityBar).Owner(Owner);
}
} // namespace ForgeUi
