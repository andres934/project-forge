#include "ForgeMenu.h"

#include "ForgeCharacter.h"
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
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "forge/Abilities.h"
#include "forge/Experience.h"
#include "forge/Inventory.h"

#include <string>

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
constexpr float SlotW = 86.f;   // Ranuras 1–4 más pequeñas que antes (118 × 46)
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

// ---------------------------------------------------------------- Arrastrar habilidades

class FForgeAbilityDragOp : public FDragDropOperation
{
public:
	DRAG_DROP_OPERATOR_TYPE(FForgeAbilityDragOp, FDragDropOperation)

	FString AbilityId;
	int32 FromSlot = -1;  // -1: viene de la lista de K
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
		const forge::AbilityDef* Def = forge::findAbility(TCHAR_TO_UTF8(*AbilityId));
		return SNew(SBorder)
			.BorderImage(White())
			.BorderBackgroundColor(FLinearColor(0.15f, 0.12f, 0.05f, 0.92f))
			.Padding(FMargin(8.f, 4.f))
			[
				SNew(STextBlock).Font(Font(10, true)).ColorAndOpacity(Gold).Text(Txt(Def ? Utf8(Def->name) : AbilityId))
			];
	}

	// Soltar una habilidad de la barra fuera de cualquier ranura la quita del acceso rápido.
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

// Zona que se puede arrastrar (una fila de la lista o una ranura) y, si DropSlot >= 0, que acepta habilidades.
class SForgeDragZone : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SForgeDragZone) : _DropSlot(-1), _FromSlot(-1) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
		SLATE_ATTRIBUTE(FString, AbilityId)
		SLATE_ARGUMENT(int32, DropSlot)
		SLATE_ARGUMENT(int32, FromSlot)
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, Owner)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		AbilityId = Args._AbilityId;
		DropSlot = Args._DropSlot;
		FromSlot = Args._FromSlot;
		Owner = Args._Owner;
		ChildSlot[Args._Content.Widget];
	}

	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override
	{
		const AForgeCharacter* Hero = HeroOf(Owner);
		if (Event.GetEffectingButton() == EKeys::LeftMouseButton && Hero && Hero->IsMenuOpen() && !AbilityId.Get().IsEmpty())
		{
			return FReply::Handled().DetectDrag(SharedThis(this), EKeys::LeftMouseButton);
		}
		return FReply::Unhandled();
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
		return FReply::Handled();  // Aunque no se pueda, no cuenta como soltar al vacío
	}

private:
	TAttribute<FString> AbilityId;
	int32 DropSlot = -1;
	int32 FromSlot = -1;
	TWeakObjectPtr<APlayerController> Owner;
};

// ---------------------------------------------------------------- Barra de habilidades 1–4 y R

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
		for (int32 i = 0; i < 4; ++i)
		{
			Row->AddSlot().AutoWidth().Padding(3.f, 0.f)[MakeSlot(i)];
		}
		Row->AddSlot().AutoWidth().Padding(3.f, 0.f)[MakeUltimate()];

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
		auto CooldownFraction = [this, DefAt]() -> float
		{
			const AForgeCharacter* Hero = HeroOf(Owner);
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
			.AbilityId_Lambda([DefAt]() { const forge::AbilityDef* Def = DefAt(); return Def ? Utf8(Def->id) : FString(); })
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
							SNew(STextBlock).Font(Font(8, true)).Text_Lambda([DefAt, Index]()
							{
								const forge::AbilityDef* Def = DefAt();
								return Txt(FString::Printf(TEXT("%d  %s"), Index + 1, Def ? *Utf8(Def->name) : TEXT("(vacia)")));
							})
							.ColorAndOpacity_Lambda([DefAt, CooldownFraction]() { return FSlateColor(!DefAt() ? TextDim : (CooldownFraction() > 0.f ? FLinearColor(0.6f, 0.6f, 0.6f) : TextMain)); })
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(Font(8)).Text_Lambda([this, DefAt]()
							{
								const AForgeCharacter* Hero = HeroOf(Owner);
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
		Zone->SetToolTipText(TAttribute<FText>::CreateLambda([this, DefAt]()
		{
			const AForgeCharacter* Hero = HeroOf(Owner);
			const forge::AbilityDef* Def = DefAt();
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
						+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[MakeTab(EForgeMenuTab::Progress, TEXT("Progreso"))]
						+ SHorizontalBox::Slot().FillWidth(1.f).Padding(2.f)[MakeTab(EForgeMenuTab::Skills, TEXT("Habilidades (K)"))]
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

	FString MakeSignature(const AForgeCharacter& Hero) const
	{
		FString S = FString::Printf(TEXT("%d|%d|%d|"), static_cast<int32>(Hero.GetMenuTab()), static_cast<int32>(SelectedFamily),
			static_cast<int32>(Hero.GetActiveFamily()));
		switch (Hero.GetMenuTab())
		{
		case EForgeMenuTab::Inventory:
			S += Hero.GetToolSummary();
			for (const forge::InventoryStack& Stack : forge::inventoryStacks(Hero.GetExpedition()))
			{
				S += FString::Printf(TEXT("%s:%d:%d;"), *Utf8(Stack.id), Stack.count, static_cast<int32>(Stack.state));
			}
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
				for (int32 i = 0; i < 4; ++i)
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

	TSharedRef<SWidget> BuildInventory(const AForgeCharacter& Hero)
	{
		const forge::InventoryConfig Config;
		const std::vector<forge::InventoryStack> Stacks = forge::inventoryStacks(Hero.GetExpedition(), Config);
		constexpr int32 Columns = 5;
		TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(3.f)).MinDesiredSlotWidth(80.f).MinDesiredSlotHeight(58.f);
		const int32 Cells = FMath::Max(Config.slots, static_cast<int32>(Stacks.size()));
		for (int32 i = 0; i < Cells; ++i)
		{
			const forge::InventoryStack* Stack = i < static_cast<int32>(Stacks.size()) ? &Stacks[static_cast<std::size_t>(i)] : nullptr;
			FLinearColor Edge = FLinearColor(0.2f, 0.2f, 0.2f, 0.6f);
			FString Tip;
			if (Stack)
			{
				Edge = Stack->state == forge::StackState::Secured ? Safe : Risk;
				Tip = FString::Printf(TEXT("%s x%d\n%s"), *Utf8(Stack->id), Stack->count,
					Stack->state == forge::StackState::Secured ? TEXT("A salvo en el pueblo (almacen)")
					: Stack->state == forge::StackState::Dungeon ? TEXT("Botin de la mazmorra: se asegura al salir con el boton")
																 : TEXT("Sin asegurar: si mueres se queda en tu bolsa. Llevalo al pueblo."));
			}
			TSharedRef<SWidget> Cell = SNew(SBorder)
				.BorderImage(White())
				.BorderBackgroundColor(Edge)
				.Padding(1.5f)
				[
					SNew(SBorder)
					.BorderImage(White())
					.BorderBackgroundColor(Stack ? CardColor : CardDim)
					.Padding(4.f)
					[
						SNew(SOverlay)
						+ SOverlay::Slot().VAlign(VAlign_Top)
						[
							SNew(STextBlock).Font(Font(8)).AutoWrapText(true).ColorAndOpacity(TextMain).Text(Txt(Stack ? Utf8(Stack->id) : FString()))
						]
						+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
						[
							SNew(STextBlock).Font(Font(10, true)).ColorAndOpacity(Gold).Text(Txt(Stack ? FString::FromInt(Stack->count) : FString()))
						]
					]
				];
			if (!Tip.IsEmpty())
			{
				Cell->SetToolTipText(Txt(Tip));
			}
			Grid->AddSlot(i % Columns, i / Columns)[Cell];
		}

		int32 AtRisk = 0;
		for (const forge::InventoryStack& S : Stacks)
		{
			AtRisk += S.state != forge::StackState::Secured ? S.count : 0;
		}
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
			[
				SNew(STextBlock).Font(Font(13, true)).ColorAndOpacity(Gold)
				.Text(Txt(FString::Printf(TEXT("INVENTARIO   %d / %d espacios"), FMath::Min(static_cast<int32>(Stacks.size()), Config.slots), Config.slots)))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
			[
				SNew(STextBlock).Font(Font(8)).AutoWrapText(true).ColorAndOpacity(TextDim)
				.Text(Txt(FString::Printf(TEXT("Borde naranja: sin asegurar (%d, se pierde en la bolsa si mueres). Borde verde: a salvo en el pueblo. "), AtRisk)))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
			[
				SNew(STextBlock).Font(Font(9)).AutoWrapText(true).ColorAndOpacity(TextMain).Text(Txt(TEXT("Herramientas:  ") + Hero.GetToolSummary()))
			]
			+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[Grid]];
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
					Tip += TEXT("\n\nArrastrala a una ranura de la barra 1-4.");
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
					? TEXT("Arrastra una activa a la barra 1-4. De ranura a ranura se intercambian; fuera de la barra se quita. Pasa el raton por encima para ver que hace.")
					: TEXT("En combate: puedes subir rangos, pero las ranuras solo se cambian fuera de combate.")))
			]
			+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SScrollBox) + SScrollBox::Slot()[List]];
	}

	TWeakObjectPtr<APlayerController> Owner;
	TSharedPtr<SBox> Body;
	FString LastSignature;
	EForgeMenuTab LastTab = EForgeMenuTab::None;
	forge::WeaponFamily SelectedFamily = forge::WeaponFamily::Gauntlets;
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
