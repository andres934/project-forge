#include "ForgePauseMenu.h"

#include "ForgeCharacter.h"
#include "ForgeGraphics.h"
#include "ForgeUiStyle.h"

#include "Engine/Console.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWeakWidget.h"
#include "Widgets/Text/STextBlock.h"

using namespace ForgeUi;

namespace
{
FString Utf8(const char* S)
{
	return FString(UTF8_TO_TCHAR(S));
}

class FEscapeCatcher : public IInputProcessor
{
public:
	explicit FEscapeCatcher(FForgePause& InOwner) : Owner(InOwner) {}
	virtual void Tick(const float DeltaTime, FSlateApplication& App, TSharedRef<ICursor> Cursor) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication& App, const FKeyEvent& Event) override
	{
		// Con Mayús, Ctrl o Alt es un atajo del editor o de Windows
		return Event.GetKey() == EKeys::Escape && !Event.IsRepeat() && !Event.GetModifierKeys().AnyModifiersDown() && Owner.HandleEscape();
	}

private:
	FForgePause& Owner;
};

// Botón plano con el aspecto del menú lateral.
TSharedRef<SWidget> MakeButton(TAttribute<FText> Label, TFunction<void()> OnClick, TAttribute<bool> bLit = false, int32 Size = 13)
{
	return SNew(SButton)
		.ButtonStyle(FCoreStyle::Get(), "NoBorder")
		.ContentPadding(0.f)
		.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
		[
			SNew(SBorder).BorderImage(White()).HAlign(HAlign_Center).Padding(FMargin(14.f, 8.f))
			.BorderBackgroundColor_Lambda([bLit]() { return FSlateColor(bLit.Get() ? Gold : CardColor); })
			[
				SNew(STextBlock).Font(Font(Size, true)).Text(Label)
				.ColorAndOpacity_Lambda([bLit]() { return FSlateColor(bLit.Get() ? FLinearColor(0.05f, 0.05f, 0.05f) : TextMain); })
			]
		];
}
} // namespace

FForgePause::FForgePause(TWeakObjectPtr<APlayerController> InPC) : PC(InPC)
{
	if (FSlateApplication::IsInitialized())
	{
		Input = MakeShared<FEscapeCatcher>(*this);
		FSlateApplication::Get().RegisterInputPreProcessor(Input, 0);
	}
}

FForgePause::~FForgePause()
{
	if (Input.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(Input);
	}
	if (Root.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Root.ToSharedRef());
	}
}

bool FForgePause::HandleEscape()
{
	UGameViewportClient* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
	if (!PC.IsValid() || !Viewport || (Viewport->ViewportConsole && Viewport->ViewportConsole->ConsoleActive()))
	{
		return false;
	}
	if (bOpen)
	{
		if (bSettings) { ShowSettings(false); } else { Close(); }
		return true;
	}
	const TSharedPtr<SViewport> Screen = Viewport->GetGameViewportWidget();
	if (!Screen.IsValid() || !(Screen->HasAnyUserFocus().IsSet() || Screen->HasFocusedDescendants()))
	{
		return false;  // Se está escribiendo en otra ventana del editor
	}
	Open();
	return true;
}

void FForgePause::Open()
{
	APlayerController* Controller = PC.Get();
	if (bOpen || !Controller || !GEngine || !GEngine->GameViewport)
	{
		return;
	}
	if (AForgeCharacter* Hero = Cast<AForgeCharacter>(Controller->GetPawn()))
	{
		Hero->SetMenuTab(EForgeMenuTab::None);  // Dos menús a la vez se pelearían por el ratón
	}
	Controller->FlushPressedKeys();
	UGameplayStatics::SetGamePaused(Controller, true);
	bOpen = true;
	bSettings = false;
	if (!Root.IsValid())
	{
		Root = MakeWidget();
	}
	GEngine->GameViewport->AddViewportWidgetContent(Root.ToSharedRef(), 100);
	Controller->bShowMouseCursor = true;
	FInputModeUIOnly Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Controller->SetInputMode(Mode);
}

void FForgePause::Close()
{
	if (!bOpen)
	{
		return;
	}
	bOpen = false;
	if (Root.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Root.ToSharedRef());
	}
	if (APlayerController* Controller = PC.Get())
	{
		UGameplayStatics::SetGamePaused(Controller, false);
		Controller->bShowMouseCursor = false;
		Controller->SetInputMode(FInputModeGameOnly());
	}
}

void FForgePause::Quit()
{
	// La partida se guarda sola al cerrar, igual que con la ventana. Dentro del editor, solo termina la prueba.
	UKismetSystemLibrary::QuitGame(PC.Get(), PC.Get(), EQuitPreference::Quit, false);
}

TSharedRef<SWidget> FForgePause::MakeWidget()
{
	// A la izquierda y sin oscurecer el resto en los ajustes: así se ve al momento lo que cambia cada elemento.
	return SNew(SBorder).BorderImage(White()).Padding(0.f).HAlign(HAlign_Left).VAlign(VAlign_Fill)
		.BorderBackgroundColor_Lambda([this]() { return FSlateColor(FLinearColor(0.f, 0.f, 0.f, bSettings ? 0.f : 0.45f)); })
		[
			SNew(SBox).WidthOverride(560.f)
			[
				SNew(SBorder).BorderImage(White()).BorderBackgroundColor(PanelColor.CopyWithNewOpacity(0.97f)).Padding(FMargin(28.f, 24.f))
				[
					SNew(SWidgetSwitcher).WidgetIndex_Lambda([this]() { return bSettings ? 1 : 0; })
					+ SWidgetSwitcher::Slot()[MakeMainPage()]
					+ SWidgetSwitcher::Slot()[MakeSettingsPage()]
				]
			]
		];
}

TSharedRef<SWidget> FForgePause::MakeMainPage()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 60.f, 0.f, 30.f)
		[
			SNew(STextBlock).Font(Font(28, true)).ColorAndOpacity(Gold).Text(Txt(TEXT("Pausa")))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)[MakeButton(Txt(TEXT("Continuar")), [this]() { Close(); }, false, 16)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)[MakeButton(Txt(TEXT("Ajustes gráficos")), [this]() { ShowSettings(true); }, false, 16)]
		+ SVerticalBox::Slot().AutoHeight()[MakeButton(Txt(TEXT("Salir del juego")), [this]() { Quit(); }, false, 16)];
}

TSharedRef<SWidget> FForgePause::MakeSettingsPage()
{
	const TWeakObjectPtr<AForgeGraphics> Graphics = AForgeGraphics::Get(PC.Get());
	const TSharedRef<SHorizontalBox> Levels = SNew(SHorizontalBox);
	for (const forge::GraphicsLevel Level : {forge::GraphicsLevel::Low, forge::GraphicsLevel::Medium, forge::GraphicsLevel::High})
	{
		Levels->AddSlot().FillWidth(1.f).Padding(0.f, 0.f, 6.f, 0.f)
		[
			MakeButton(Txt(Utf8(forge::graphicsLevelName(Level))),
				[Graphics, Level]() { if (Graphics.IsValid()) Graphics->SetChoice(forge::GraphicsChoice::preset(Level, Graphics->GetConfig()), true); },
				TAttribute<bool>::CreateLambda([Graphics, Level]() { return Graphics.IsValid() && Graphics->GetChoice().level(Graphics->GetConfig()) == Level; }))
		];
	}

	const TSharedRef<SScrollBox> List = SNew(SScrollBox);
	for (const forge::GraphicsElement Element : forge::graphicsByCost())
	{
		const forge::GraphicsInfo& Info = forge::graphicsInfo(Element);
		auto IsOn = [Graphics, Element]() { return Graphics.IsValid() && Graphics->GetChoice().on(Element); };
		List->AddSlot().Padding(0.f, 0.f, 0.f, 4.f)
		[
			SNew(SBorder).BorderImage(White()).BorderBackgroundColor(CardDim).Padding(FMargin(12.f, 7.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Font(11, true)).Text(Txt(Utf8(Info.name)))
						.ColorAndOpacity_Lambda([IsOn]() { return FSlateColor(IsOn() ? TextMain : TextDim); })
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(Font(8)).ColorAndOpacity(TextDim).AutoWrapText(true).Text(Txt(Utf8(Info.hint)))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f)
				[
					SNew(STextBlock).Font(Font(9)).ColorAndOpacity(TextDim).Text(Txt(Info.costMs < 0.05 ? FString(TEXT("casi nada")) : FString::Printf(TEXT("%.1f ms"), Info.costMs).Replace(TEXT("."), TEXT(","))))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(64.f)
					[
						MakeButton(TAttribute<FText>::CreateLambda([IsOn]() { return Txt(IsOn() ? TEXT("Sí") : TEXT("No")); }),
							[Graphics, Element]()
							{
								if (!Graphics.IsValid()) return;
								forge::GraphicsChoice Next = Graphics->GetChoice();
								Next.set(Element, !Next.on(Element));
								Graphics->SetChoice(Next, true);
							},
							TAttribute<bool>::CreateLambda(IsOn), 10)
					]
				]
			]
		];
	}

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(STextBlock).Font(Font(20, true)).ColorAndOpacity(Gold).Text(Txt(TEXT("Ajustes gráficos")))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(Font(13, true)).ColorAndOpacity(TextMain)
				.Text_Lambda([Graphics]() { return Txt(FString::Printf(TEXT("%.0f FPS"), Graphics.IsValid() ? Graphics->GetFps() : 0.f)); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 6.f)
		[
			SNew(STextBlock).Font(Font(11, true)).ColorAndOpacity(TextMain).Text_Lambda([Graphics]()
			{
				return Txt(TEXT("Calidad: ") + (Graphics.IsValid() ? Utf8(forge::graphicsLevelName(Graphics->GetChoice().level(Graphics->GetConfig()))) : FString()));
			})
		]
		+ SVerticalBox::Slot().AutoHeight()[Levels]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 6.f)
		[
			SNew(STextBlock).Font(Font(9)).ColorAndOpacity(TextDim).AutoWrapText(true)
			.Text(Txt(TEXT("Elementos, del que más consume al que menos. Los ms son lo que ahorra apagarlo en el PC de referencia.")))
		]
		+ SVerticalBox::Slot().FillHeight(1.f)[List]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f, 0.f, 0.f)[MakeButton(Txt(TEXT("Volver")), [this]() { ShowSettings(false); })];
}
