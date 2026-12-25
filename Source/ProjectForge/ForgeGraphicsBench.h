// Medida de los ajustes gráficos: recorre vistas fijas con cada combinación, saca una captura y apunta FPS y ms de
// tarjeta gráfica. Solo arranca desde la línea de comandos y cierra el juego al acabar:
//   UnrealEditor.exe ProjectForge.uproject -game -windowed -ResX=2560 -ResY=1440 -ForceRes -ForgeMedir=todo
// Sin -ForceRes, el motor encoge la ventana al tamaño del escritorio (1600x900 en uno de 1920x1080) y la medida no vale.
// «antes»: solo la imagen anterior (con los materiales de antes). «todo»: calidades, cada elemento apagado y el menú.
// Resultado en Saved/Metricas/Grafica/<modo>: un CSV y las capturas. Usa la ranura «Pruebas».
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "forge/Graphics.h"

#include "ForgeGraphicsBench.generated.h"

USTRUCT()
struct FForgeBenchView
{
	GENERATED_BODY()

	UPROPERTY(Config) FString Name;
	UPROPERTY(Config) FVector2D At = FVector2D::ZeroVector;  // Dónde se pone el personaje, en metros. En la mazmorra, hacia delante y a la derecha de la entrada
	UPROPERTY(Config) float Yaw = 0.f;                       // Hacia dónde mira la cámara
	UPROPERTY(Config) float Pitch = -8.f;
	UPROPERTY(Config) bool bDungeon = false;                 // Las de la mazmorra, al final de la lista
};

UCLASS(Config = Game)
class AForgeGraphicsBench : public AActor
{
	GENERATED_BODY()

public:
	AForgeGraphicsBench();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	static void StartFromCommandLine(UWorld* World);

	UPROPERTY(Config) TArray<FForgeBenchView> Views;
	UPROPERTY(Config) float LoadSeconds = 12.f;    // Al empezar: texturas y sombreadores
	UPROPERTY(Config) float SettleSeconds = 2.5f;  // Tras cada cambio
	UPROPERTY(Config) float MeasureSeconds = 3.f;
	UPROPERTY(Config) FString DungeonSeed = TEXT("7");

	FString Mode;

private:
	struct FSetup
	{
		FString Name;
		forge::GraphicsChoice Choice;
		bool bOriginal = false;
	};
	enum class EStep { Load, Settle, Measure, Shot, Menu, Finish };

	void Run(const TCHAR* Command);
	void PlaceHero();
	void UseSetup();
	void NextSetup();
	void Shoot(const FString& Name, bool bWithUi);
	void WriteRow();
	bool IsCompilingShaders() const;

	TArray<FSetup> Setups;
	int32 View = 0;
	int32 Setup = 0;
	int32 MenuShot = 0;
	EStep Step = EStep::Load;
	double StepStart = 0.0;
	double LastTime = 0.0;
	TArray<float> Frames;
	double GpuTotal = 0.0;
	FString Csv;
	FString Folder;
};
