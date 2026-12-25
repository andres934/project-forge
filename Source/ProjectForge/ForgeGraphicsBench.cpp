#include "ForgeGraphicsBench.h"

#include "ForgeGraphics.h"
#include "ForgeHUD.h"
#include "ForgePauseMenu.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RHI.h"
#include "ShaderCompiler.h"
#include "UnrealClient.h"

AForgeGraphicsBench::AForgeGraphicsBench()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;  // El menú de pausa también se captura
}

void AForgeGraphicsBench::StartFromCommandLine(UWorld* World)
{
	FString Wanted;
	if (!World || World->WorldType != EWorldType::Game || !FParse::Value(FCommandLine::Get(), TEXT("ForgeMedir="), Wanted))
	{
		return;
	}
	if (AForgeGraphicsBench* Bench = World->SpawnActorDeferred<AForgeGraphicsBench>(StaticClass(), FTransform::Identity))
	{
		Bench->Mode = Wanted;
		Bench->FinishSpawning(FTransform::Identity);
	}
}

void AForgeGraphicsBench::BeginPlay()
{
	Super::BeginPlay();
	if (Mode == TEXT("antes"))
	{
		Setups.Add({TEXT("antes"), forge::GraphicsChoice(), true});
	}
	else
	{
		const AForgeGraphics* Graphics = AForgeGraphics::Get(this);
		const forge::GraphicsConfig Cfg = Graphics ? Graphics->GetConfig() : forge::GraphicsConfig();
		const forge::GraphicsChoice High = forge::GraphicsChoice::preset(forge::GraphicsLevel::High, Cfg);
		forge::GraphicsChoice None = High;
		Setups.Add({TEXT("alta"), High});
		for (const forge::GraphicsElement Element : forge::graphicsByCost())
		{
			forge::GraphicsChoice Without = High;
			Without.set(Element, false);
			None.set(Element, false);
			Setups.Add({FString(TEXT("sin_")) + UTF8_TO_TCHAR(forge::graphicsInfo(Element).id), Without});
		}
		Setups.Add({TEXT("alta_otra_vez"), High});  // Si no repite la primera, la medida no es de fiar
		Setups.Add({TEXT("media"), forge::GraphicsChoice::preset(forge::GraphicsLevel::Medium, Cfg)});
		Setups.Add({TEXT("baja"), forge::GraphicsChoice::preset(forge::GraphicsLevel::Low, Cfg)});
		Setups.Add({TEXT("alta_sin_ninguno"), None});
	}
	Folder = FPaths::ProjectSavedDir() / TEXT("Metricas/Grafica") / Mode;
	IFileManager::Get().MakeDirectory(*Folder, true);
	Csv = TEXT("vista;ajuste;fps;fps_peor_1;ms_fotograma;ms_gpu\n");
	StepStart = FPlatformTime::Seconds();
}

bool AForgeGraphicsBench::IsCompilingShaders() const
{
	return GShaderCompilingManager && GShaderCompilingManager->IsCompiling();
}

void AForgeGraphicsBench::Run(const TCHAR* Command)
{
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->ConsoleCommand(Command, false);
	}
}

void AForgeGraphicsBench::PlaceHero()
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	APawn* Hero = PC ? PC->GetPawn() : nullptr;
	if (!Hero || !Views.IsValidIndex(View))
	{
		return;
	}
	const FForgeBenchView& V = Views[View];
	if (V.bDungeon && (View == 0 || !Views[View - 1].bDungeon))
	{
		Run(*(TEXT("ForgeSemilla ") + DungeonSeed));
		Run(TEXT("ForgeMazmorra 1"));
	}
	// En la mazmorra, todo respecto a la entrada y a hacia dónde deja mirando: cada semilla la pone en un sitio.
	const float Yaw = V.bDungeon ? Hero->GetActorRotation().Yaw + V.Yaw : V.Yaw;
	const FVector Shift(V.At.X * 100.f, V.At.Y * 100.f, 0.f);
	const FVector Where = V.bDungeon ? Hero->GetActorLocation() + FRotator(0.f, Yaw, 0.f).RotateVector(Shift) : Shift + FVector(0.f, 0.f, 150.f);
	Hero->SetActorLocation(Where, V.bDungeon, nullptr, ETeleportType::TeleportPhysics);
	Hero->SetActorRotation(FRotator(0.f, Yaw, 0.f));
	PC->SetControlRotation(FRotator(V.Pitch, Yaw, 0.f));
	Run(TEXT("ForgeEnemigos 0"));
	Run(TEXT("ForgeMunecos 0"));
}

void AForgeGraphicsBench::UseSetup()
{
	AForgeGraphics* Graphics = AForgeGraphics::Get(this);
	if (!Graphics || !Setups.IsValidIndex(Setup))
	{
		return;
	}
	const FSetup& Now = Setups[Setup];
	Graphics->SetChoice(Now.Choice, false);  // Sin guardar: los ajustes de Paola no cambian
	Graphics->SetOriginal(Now.bOriginal);
}

void AForgeGraphicsBench::Shoot(const FString& Name, bool bWithUi)
{
	FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(Folder / Name + TEXT(".png")), bWithUi, false);
}

void AForgeGraphicsBench::WriteRow()
{
	if (Frames.IsEmpty())
	{
		return;
	}
	double Total = 0.0;
	for (const float Frame : Frames) Total += Frame;
	Frames.Sort(TGreater<float>());
	const int32 Worst = FMath::Max(1, Frames.Num() / 100);
	double WorstTotal = 0.0;
	for (int32 i = 0; i < Worst; ++i) WorstTotal += Frames[i];
	const FString Row = FString::Printf(TEXT("%s;%s;%.1f;%.1f;%.2f;%.2f\n"), *Views[View].Name, *Setups[Setup].Name, Frames.Num() / Total, Worst / WorstTotal,
		1000.0 * Total / Frames.Num(), GpuTotal / Frames.Num());
	Csv += Row;
	UE_LOG(LogTemp, Display, TEXT("[Medida] %s"), *Row);
	FFileHelper::SaveStringToFile(Csv, *(Folder / TEXT("medidas.csv")), FFileHelper::EEncodingOptions::ForceUTF8);  // Tras cada fila: si algo falla, no se pierde
}

void AForgeGraphicsBench::NextSetup()
{
	if (++Setup >= Setups.Num())
	{
		Setup = 0;
		if (++View >= Views.Num())
		{
			Step = Mode == TEXT("antes") ? EStep::Finish : EStep::Menu;
			return;
		}
		PlaceHero();
	}
	UseSetup();
	Step = EStep::Settle;
}

void AForgeGraphicsBench::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = FPlatformTime::Seconds();
	const float Frame = static_cast<float>(Now - LastTime);
	LastTime = Now;
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AForgeHUD* Hud = PC ? Cast<AForgeHUD>(PC->GetHUD()) : nullptr;
	if (!Hud || !PC->GetPawn())
	{
		return;
	}
	const double Elapsed = Now - StepStart;
	const EStep Before = Step;
	const int32 ShotBefore = MenuShot;

	switch (Step)
	{
	case EStep::Load:
		if (Elapsed >= LoadSeconds)
		{
			GEngine->bSmoothFrameRate = false;
			Run(TEXT("r.VSync 0"));
			Run(TEXT("t.MaxFPS 0"));
			Run(TEXT("ForgeArmadura bronce"));  // Pasa solo a la ranura «Pruebas»
			Hud->bShowHUD = false;
			PlaceHero();
			UseSetup();
			Step = EStep::Settle;
		}
		break;
	case EStep::Settle:
		if (IsCompilingShaders())
		{
			StepStart = Now;
		}
		else if (Elapsed >= SettleSeconds)
		{
			Frames.Reset();
			GpuTotal = 0.0;
			Step = EStep::Measure;
		}
		break;
	case EStep::Measure:
		Frames.Add(Frame);
		GpuTotal += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
		if (Elapsed >= MeasureSeconds)
		{
			WriteRow();
			Shoot(Views[View].Name + TEXT("_") + Setups[Setup].Name, false);
			Step = EStep::Shot;
		}
		break;
	case EStep::Shot:  // La captura sale en el fotograma siguiente
		if (Elapsed >= 0.4)
		{
			NextSetup();
		}
		break;
	case EStep::Menu:
	{
		FForgePause* Pause = Hud->GetPause();
		if (!Pause || Elapsed < 1.0)
		{
			break;
		}
		// Capturas del menú de pausa y de los ajustes, con calidad alta y media.
		AForgeGraphics* Graphics = AForgeGraphics::Get(this);
		switch (MenuShot++)
		{
		case 0: Run(TEXT("ForgeMazmorra 0")); View = 0; PlaceHero(); UseSetup(); break;
		case 1: Hud->bShowHUD = true; Pause->Open(); break;
		case 2: Shoot(TEXT("menu_pausa"), true); break;
		case 3: Pause->ShowSettings(true); break;
		case 4: Shoot(TEXT("menu_ajustes_alta"), true); break;
		case 5: Graphics->SetChoice(forge::GraphicsChoice::preset(forge::GraphicsLevel::Medium, Graphics->GetConfig()), false); break;
		case 6: Shoot(TEXT("menu_ajustes_media"), true); break;
		case 7: Pause->Close(); break;
		default: Step = EStep::Finish; break;
		}
		break;
	}
	case EStep::Finish:
		if (Elapsed >= 1.0)
		{
			UE_LOG(LogTemp, Display, TEXT("[Medida] Terminado: %s"), *Folder);
			SetActorTickEnabled(false);
			FPlatformMisc::RequestExit(false);
		}
		break;
	}
	if (Step != Before || MenuShot != ShotBefore)
	{
		StepStart = Now;
	}
}
