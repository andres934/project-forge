// Vecino del pueblo (GDD bloque 8; Paola, 23 dic): cuerpo del maniquí del personaje principal, se gira hacia quien se
// acerca, habla con E y enseña su nombre y su frase sobre la cabeza (AForgeHUD). Quién es y qué dice está en
// forge/Villagers.h. Comerciante, encargado del almacén y carpintero atienden un mostrador o un banco del mapa: se usan
// desde cualquiera de los dos. Los coloca Tools/Editor/place_villagers.py.
#pragma once

#include "CoreMinimal.h"
#include "ForgeInteractable.h"

#include "forge/Village.h"
#include "forge/Villagers.h"

#include "ForgeVillager.generated.h"

class AForgeCharacter;
class AForgeStation;
class UAnimSequence;
class UCapsuleComponent;
class USkeletalMeshComponent;
class UForgeVillagerAnim;
class UStaticMeshComponent;

UCLASS(Config = Game)
class PROJECTFORGE_API AForgeVillager : public AForgeInteractable
{
	GENERATED_BODY()

public:
	AForgeVillager();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	virtual FString GetInteractPrompt() const override;
	// Si atiende un mostrador o un banco, E lo usa a él: así solo hay un aviso.
	virtual bool CanInteract(const AActor* User) const override { return !Service.IsValid(); }
	virtual void Interact(AActor* User) override;

	// Dice lo que toque según la partida.
	void Talk(const AForgeCharacter& Hero);

	FString GetVillagerName() const;
	const FString& GetLine() const { return Line; }  // Vacía si no está hablando
	FVector GetNamePoint() const { return GetActorLocation() + FVector(0.f, 0.f, NameHeight); }

	// Lo que hace mientras nadie le habla (solo herrero y carpintero).
	bool IsWorking() const { return Routine && Routine->state() == forge::WorkState::Working; }
	int32 GetBlows() const { return Blows; }

	// ---- Lo rellena el script del mapa ----
	UPROPERTY(EditAnywhere, Category = "Forge|Vecino") FString VillagerId = TEXT("vigia");  // herrero | comerciante | almacen | carpintero | vigia

	UPROPERTY(Config, EditAnywhere, Category = "Forge|Vecino") FSoftObjectPath MeshPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Vecino") FSoftObjectPath IdleAnimPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Vecino") float LookDistance = 450.f;   // cm: desde aquí te mira
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Vecino") float TurnSpeed = 4.f;        // Rapidez al girarse (1/s)
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Vecino") float LineSeconds = 6.f;      // Lo que dura una frase
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Vecino") float NameDistance = 1200.f;  // cm: desde aquí se lee su nombre
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Vecino") float NameHeight = 205.f;

	// Trabajo a la vista. «vecino|animación|dónde se pone respecto a su estación (cm: x,y)».
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Vecino") TArray<FString> WorkPlaces;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Vecino") FSoftObjectPath WalkAnimPath;
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Vecino") float WalkSpeed = 120.f;    // cm/s hasta su puesto
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Vecino") float CalmSeconds = 3.f;    // Sin nadie cerca, antes de ponerse
	UPROPERTY(Config, EditAnywhere, Category = "Forge|Vecino") bool bWorks = true;

private:
	forge::VillagerRole GetRole() const;
	void FindWork();
	void TickWork(float DeltaSeconds, bool bDisturbed);
	void ShowTool(bool bShow);
	void FindService();
	forge::VillagerNews GatherNews(const AForgeCharacter& Hero, TArray<FVector>& OutZones) const;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Turn;  // Solo gira el cuerpo, no el actor
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Placeholder;  // Cilindro gris si falta el maniquí
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCapsuleComponent> Bulk;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> ToolPivot;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ToolHandle;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> ToolHead;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> LeftTool;  // Tenazas del herrero, con la pieza
	UPROPERTY(Transient) TObjectPtr<UForgeVillagerAnim> Anim;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> IdleAnim;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> WalkAnim;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> WorkAnim;
	TOptional<forge::WorkRoutine> Routine;
	TWeakObjectPtr<AForgeStation> WorkStation;
	FVector Home = FVector::ZeroVector;      // Donde atiende
	FVector WorkSpot = FVector::ZeroVector;  // Donde trabaja
	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Forge|Vecino") int32 Blows = 0;
	TWeakObjectPtr<AForgeInteractable> Service;
	FString Line;
	float LineLeft = 0.f;
	int32 Talks = 0;
	bool bLooksAtPoint = false;  // Mientras habla de una zona o de la grieta, mira hacia ella
	FVector LookPoint = FVector::ZeroVector;
};
