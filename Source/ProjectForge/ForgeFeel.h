// Sensación de combate en el mundo: dibuja los efectos del núcleo (forge::FxSystem) con mallas instanciadas, enciende
// los fogonazos y reproduce los sonidos propios. Hay uno por partida, creado por el modo de juego.
// Los assets los crea Tools/Editor/create_combat_fx.py; si faltan, el juego sigue igual pero sin efectos ni sonidos.
// Es puro aspecto: aquí no se decide ningún daño ni tiempo de combate.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "forge/Effects.h"
#include "forge/EnemySounds.h"
#include "forge/Feel.h"

#include <string>

#include "ForgeFeel.generated.h"

class UAudioComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USoundAttenuation;
class USoundConcurrency;
class USoundWave;
class UTexture2D;

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeFeel : public AActor
{
	GENERATED_BODY()

public:
	AForgeFeel();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// El de esta partida; nullptr al cargar o al cerrar.
	static AForgeFeel* Get(const UObject* Context);

	// Atajos que no hacen nada si aún no existe. Axis: hacia dónde va el golpe.
	static void Fx(const UObject* Context, const std::string& Id, const FVector& At, const FVector& Axis = FVector::UpVector, float Scale = 1.f);
	static UAudioComponent* Sound(const UObject* Context, const std::string& Id, const FVector& At, float Volume = 1.f, float Pitch = 1.f);
	// La voz de un cuerpo: va con él mientras suena.
	static UAudioComponent* Voice(const AActor* Speaker, const forge::SoundPlay& Line);
	// Rayos de un golpe: Reach, lo que salen por detrás del golpeado.
	static void Lightning(const UObject* Context, const FVector& At, const FVector& Axis, float Reach);
	static void Trail(const UObject* Context, const FVector& From, const FVector& To, float Width, float Life, const FLinearColor& Color, float Bright);
	static void Flash(const UObject* Context, AActor* Victim, float Strength, const FLinearColor& Color = FLinearColor::White);

	// Pisada en el suelo que haya debajo: sonido y polvo según el material. Size 1 = una persona corriendo.
	// Foot: lo que añade el pie de cada cuerpo (zarpa, pezuña, bota pesada…); por defecto, solo el suelo.
	void Step(const FVector& Above, const AActor* Walker, float Volume, float Size = 1.f, forge::FootKind Foot = forge::FootKind::Boot);
	bool FloorUnder(const FVector& Above, const AActor* Ignored, FVector& OutPoint, forge::Surface& OutSurface) const;

	bool HasVisuals() const { return LightQuads != nullptr && bVisuals; }
	UMaterialInterface* GetAuraMaterial() const { return AuraMaterial; }
	UTexture2D* GetVignette() const { return Vignette; }
	const forge::FeelConfig& GetTiers() const { return Tiers; }

	// Pruebas: un efecto congelado en su segundo t delante de la cámara.
	void Freeze(const std::string& Id, const FVector& At, const FVector& Axis, float Time);
	void SetVisuals(bool bOn);
	bool KnowsSound(const std::string& Id) const { return Waves.Contains(FString(UTF8_TO_TCHAR(Id.c_str()))); }
	int32 CountSounds() const;

	// ---- Ajustes (Config/DefaultGame.ini, sección [/Script/ProjectForge.ForgeFeel]) ----
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Efectos") float EffectScale = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Efectos") float Brightness = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Efectos") float LightStrength = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Efectos") float FlashStrength = 1.f;   // Destello blanco del golpeado
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Efectos") float TrailStrength = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Efectos") float AuraStrength = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Efectos") float VignetteStrength = 1.f;  // Borde rojo al recibir daño
	// Cuánto se libran los efectos de la cámara lenta (0 = nada, 1 = a velocidad normal): si no, el destello del remate tapa
	// al enemigo justo cuando sale despedido.
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Efectos") float SlowMotionEscape = 0.6f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Efectos") int32 MaxParticles = 700;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Camara") float CameraKick = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Camara") float FovPunch = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Sonido") float SoundVolume = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Sonido") float StepVolume = 1.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Sonido") float VoiceVolume = 1.f;  // Voces de los animales
	// Mallas de suelo instanciadas que suenan a piedra y cuyo nombre no lo dice (las losas de Megascans llevan un código).
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Sonido") TArray<FString> StoneFloorMeshes;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Sonido") float MediumImpact = 18.f;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Sonido") float HeavyImpact = 38.f;

private:
	UInstancedStaticMeshComponent* MakeQuads(UMaterialInterface* Material, int32 SortPriority);
	void LoadSounds();
	UAudioComponent* Play(const std::string& Id, const FVector& At, float Volume, float Pitch, USceneComponent* Carrier = nullptr);
	void FindPaintedGround();
	void Draw(float DeltaSeconds);
	void Fill(UInstancedStaticMeshComponent* Mesh, const forge::FxQuad* Quads, int32 Count, int32& LastCount);
	void LightUp(const forge::FxLight& Light, const FVector& At, float Scale);
	void Spawn(const std::string& Id, const FVector& At, const FVector& Axis, float Scale);

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> LightQuads;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> MatterQuads;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
	UPROPERTY() TObjectPtr<UMaterialInterface> AuraMaterial;
	UPROPERTY() TObjectPtr<UTexture2D> Vignette;
	UPROPERTY() TArray<TObjectPtr<USoundWave>> LoadedWaves;
	UPROPERTY() TMap<FString, TObjectPtr<USoundAttenuation>> Attenuations;
	UPROPERTY() TMap<FString, TObjectPtr<USoundConcurrency>> Concurrencies;

	struct FLightFade
	{
		float Strength = 0.f;
		float Life = 0.1f;
		float Age = 1.f;
	};
	struct FFlash
	{
		TWeakObjectPtr<AActor> Victim;
		TWeakObjectPtr<UMaterialInstanceDynamic> Paint;
		TArray<TWeakObjectPtr<UMeshComponent>> Meshes;
		float Strength = 1.f;
		float Age = 0.f;
	};
	void EndFlash(FFlash& Item);
	// Los materiales del destello se guardan aquí para que nadie los recoja mientras brillan.
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> FlashPaints;

	// Suelos pintados encima de otro y sin colisión (la tierra del pueblo, las losas de los caminos): el rayo de las
	// pisadas los atraviesa. Las losas van las primeras: están encima de la tierra.
	struct FPaintedGround
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		FTransform Where;
		FBox Local = FBox(ForceInit);
		bool bRound = false;
		forge::Surface Surface = forge::Surface::Grass;
	};
	TArray<FPaintedGround> PaintedGround;

	TArray<FLightFade> Fades;
	TArray<FFlash> Flashes;
	TMap<FString, TArray<int32>> Waves;  // Id del sonido y sus variantes en LoadedWaves
	forge::FxSystem System;
	forge::SoundPicker Picker;
	forge::FeelConfig Tiers;
	std::vector<forge::FxQuad> Quads;
	TArray<FTransform> Moves;
	int32 LastLight = 0;
	int32 LastMatter = 0;
	bool bVisuals = true;
	bool bFrozen = false;
};
