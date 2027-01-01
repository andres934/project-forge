// Interfaz común de todo lo que el jugador puede golpear y fijar: muñecos de pruebas y enemigos (hito 5).
// El personaje y el HUD trabajan con ella sin saber si es un muñeco o un enemigo con IA.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"

#include "forge/Combat.h"
#include "forge/Feel.h"

#include "ForgeCombatant.generated.h"

UINTERFACE(meta = (CannotImplementInterfaceInBlueprint))
class UForgeCombatant : public UInterface
{
	GENERATED_BODY()
};

class PROJECTFORGE_API IForgeCombatant
{
	GENERATED_BODY()

public:
	// Golpe del jugador ya resuelto por el núcleo: vida, ruptura y reacción.
	virtual void ReceiveHit(const forge::HitOutcome& Outcome, const FVector& FromDirection) = 0;
	// El jugador ha desviado su golpe con parry.
	virtual void ReceiveParry(double BreakImpact, const FVector& FromDirection) = 0;
	// Lanzamiento al aire o empujón de una habilidad (hito 6). Los muñecos fijos lo ignoran.
	// bKnockdown: es un remate; al caer se queda un momento en el suelo.
	virtual void ApplyKnock(const FVector& Velocity, bool bKnockdown = false) {}
	// Tiembla en la dirección del golpe mientras dura la micro-pausa (segundos reales).
	virtual void Shudder(float Seconds, const FVector& Direction) {}

	virtual double GetHealth() const = 0;
	virtual double GetMaxHealth() const = 0;
	virtual const forge::BreakMeter& GetBreak() const = 0;
	virtual int32 GetLevel() const = 0;
	virtual FString GetCombatantName() const = 0;
	virtual bool IsAlive() const { return true; }
	// Jefe (hito 14): barra grande arriba en vez de la pequeña; a ratos no se le puede dañar y otros enseña el núcleo.
	virtual bool IsBoss() const { return false; }
	virtual bool CanBeHurt() const { return true; }
	// Élite o jefe: romperlo merece cámara lenta aunque haya más enemigos alrededor.
	virtual bool IsNotable() const { return IsBoss(); }
	// Peleando contra el jugador ahora mismo.
	virtual bool IsFighting() const { return false; }
	// De qué está hecho: lo que suena y lo que salta al golpearle.
	virtual forge::HitMaterial GetHitMaterial() const { return forge::HitMaterial::Wood; }
	virtual bool IsWeakPointExposed() const { return false; }
	// Lo que sobresale su cuerpo hacia From (posición en el mundo) respecto a un enemigo normal: el jugador se planta y se
	// acerca a su borde. Un animal sobresale mucho por el morro y nada por el costado.
	virtual float GetBulk(const FVector& From) const { return 0.f; }
	// Altura, sobre sus pies, a la que golpearle desde From (cabeza o costado). 0 = según lo alto que sea.
	virtual float GetAimHeight(const FVector& From) const { return 0.f; }
	// Nombre del último ataque que ha soltado, para las métricas (vacío: solo se apunta si era imparable).
	virtual FString GetAttackLabel() const { return FString(); }

	// Aviso del ataque en curso, para el HUD.
	virtual bool IsTelegraphing() const = 0;
	virtual bool IsCurrentUnblockable() const = 0;
	virtual bool IsCurrentFast() const = 0;
	virtual float GetTelegraphFraction() const = 0;
	// Acaba de detectar al jugador (se dibuja un «!» encima).
	virtual bool IsAlerting() const { return false; }
	// Texto de depuración para el panel de pruebas (estado de la IA, ficha de ataque).
	virtual FString GetDebugState() const { return FString(); }
};
